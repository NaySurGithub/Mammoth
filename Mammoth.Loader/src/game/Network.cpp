#include "game/Network.hpp"

#include "game/Hook.hpp"
#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/SharedCount.hpp"
#include "game/abi/String.hpp"

#include <mutex>
#include <safetyhook.hpp>

#include <windows.h>

#include <array>
#include <chrono>
#include <string>
#include <utility>
#include <atomic>
#include <cstdint>
#include <cstring>

namespace mammoth::game::network {
namespace {

constexpr int kTextPacket = 0x09;
// a world's day goes 20 ticks a second
constexpr std::int64_t kTicksPerSecond = 20;

// NetworkIdentifier's size; the send copies it, so a copy taken from an earlier send stays usable
constexpr std::size_t kIdentifierSize = 0xB0;

struct SharedPacket {
    void* packet = nullptr;
    abi::SharedCount* count = nullptr;
};

safetyhook::InlineHook send_hook;
safetyhook::MidHook receive_hook;
safetyhook::MidHook dispatch_hook;
SendListener send_listener = nullptr;
ReceiveListener receive_listener = nullptr;
bool (*client_thread)() = nullptr;
// where the client's own packets went last: the network system and the server's identifier
void* route_system = nullptr;
std::array<std::byte, kIdentifierSize> route_identifier{};
// the thread whose current packet is dropped: set on its bytes, read where its handler would run, both on that
// thread and in that order; singleplayer's server receives on a thread of its own
std::atomic<DWORD> dropping{0};
// the client's packet handler and the server's identifier, as the last packet the client handled had them; client
// thread only. the handler changes with the world, the next packet brings the new one
std::uintptr_t client_handler = 0;
std::array<std::byte, kIdentifierSize> client_source{};
bool client_source_known = false;
// the client's own last chat line, the serialized TextPacket it went out as and its text: a template for chat(),
// since the packet's layout changes between versions and the game builds it from the chat box only
std::string chat_template;
std::string chat_text;
std::string pending_chat_text;
// the world's time from the last SetTimePacket, and when it came; the client thread only
std::optional<std::int64_t> world_time;
std::chrono::steady_clock::time_point world_time_at{};

void varint(std::string& out, std::uint64_t value) {
    do {
        auto byte = static_cast<char>(value & 0x7F);
        value >>= 7;
        if (value != 0) {
            byte = static_cast<char>(byte | 0x80);
        }
        out.push_back(byte);
    } while (value != 0);
}

// a protocol string: its length as a varint, then its bytes
std::string encoded(std::string_view text) {
    std::string out;
    varint(out, text.size());
    out.append(text);
    return out;
}

// the varint at the start of the body, after the header varint; nullopt when cut short
std::optional<std::uint64_t> body_varint(std::string_view buffer) {
    std::size_t at = 0;
    while (at < buffer.size() && (static_cast<unsigned char>(buffer[at]) & 0x80) != 0) {
        ++at;
    }
    ++at;
    std::uint64_t value = 0;
    for (int shift = 0; at < buffer.size() && shift < 64; ++at, shift += 7) {
        value |= static_cast<std::uint64_t>(buffer[at] & 0x7F) << shift;
        if ((buffer[at] & 0x80) == 0) {
            return value;
        }
    }
    return std::nullopt;
}

// low 10 bits of the header varint, the rest are sub-client ids
int packet_id(std::string_view buffer) {
    std::uint32_t header = 0;
    for (std::size_t index = 0, shift = 0; index < buffer.size() && shift < 35; ++index, shift += 7) {
        header |= static_cast<std::uint32_t>(buffer[index] & 0x7F) << shift;
        if ((buffer[index] & 0x80) == 0) {
            break;
        }
    }
    return static_cast<int>(header & 0x3FF);
}

void on_send(void* system, const void* identifier, const void* packet, const abi::String* buffer) {
    if (buffer == nullptr) {
        send_hook.call<void>(system, identifier, packet, buffer);
        return;
    }
    if (client_thread()) {
        route_system = system;
        std::memcpy(route_identifier.data(), identifier, route_identifier.size());
    }
    const std::string_view bytes = buffer->view();
    if (client_thread() && packet_id(bytes) == kTextPacket && !pending_chat_text.empty() &&
        bytes.find(encoded(pending_chat_text)) != std::string_view::npos) {
        chat_template = bytes;
        chat_text = std::exchange(pending_chat_text, {});
    }
    std::optional<std::string> replacement;
    if (send_listener(Packet{packet_id(bytes), bytes}, replacement)) {
        return;
    }
    if (!replacement) {
        send_hook.call<void>(system, identifier, packet, buffer);
        return;
    }
    const abi::String replaced(*replacement);
    send_hook.call<void>(system, identifier, packet, &replaced);
}

std::mutex packs_mutex;
std::optional<std::vector<ResourcePack>> packs;

// the first fields of ResourcePackStack in 26.60: required, then the texture pack list
std::optional<std::uint32_t> read_unsigned(std::string_view& bytes) {
    std::uint32_t result = 0;
    for (unsigned shift = 0; shift < 35 && !bytes.empty(); shift += 7) {
        const auto byte = static_cast<unsigned char>(bytes.front());
        bytes.remove_prefix(1);
        if (shift == 28 && byte > 15) {
            break;
        }
        result |= static_cast<std::uint32_t>(byte & 127) << shift;
        if ((byte & 128) == 0) {
            return result;
        }
    }
    return std::nullopt;
}

std::optional<std::string_view> read_pack_string(std::string_view& bytes) {
    const auto length = read_unsigned(bytes);
    if (!length || *length > 256 || *length > bytes.size()) {
        return std::nullopt;
    }
    const auto value = bytes.substr(0, *length);
    bytes.remove_prefix(*length);
    return value;
}

std::optional<std::vector<ResourcePack>> read_resource_stack(std::string_view bytes) {
    if (!read_unsigned(bytes) || bytes.empty() || (bytes.front() != 0 && bytes.front() != 1)) {
        return std::nullopt;
    }
    bytes.remove_prefix(1);
    const auto count = read_unsigned(bytes);
    if (!count || *count > 512) {
        return std::nullopt;
    }

    std::vector<ResourcePack> result;
    result.reserve(*count);
    for (std::uint32_t index = 0; index < *count; ++index) {
        const auto id = read_pack_string(bytes);
        const auto version = read_pack_string(bytes);
        const auto subpack = read_pack_string(bytes);
        if (!id || id->size() != 36 || !version || version->empty() || !subpack || id->contains('\0') ||
            version->contains('\0') || subpack->contains('\0')) {
            return std::nullopt;
        }
        result.push_back({std::string(*id), std::string(*version), std::string(*subpack)});
    }
    return result;
}

void watch_resource_stack(int id, std::string_view bytes) {
    constexpr int kDisconnect = 5;
    constexpr int kResourcePacksInfo = 6;
    constexpr int kResourcePackStack = 7;
    if (id == kResourcePackStack) {
        auto updated = read_resource_stack(bytes);
        const std::lock_guard lock(packs_mutex);
        packs = std::move(updated);
    } else if (id == kResourcePacksInfo || id == kDisconnect) {
        const std::lock_guard lock(packs_mutex);
        packs.reset();
    }
}

void on_receive(safetyhook::Context& context) {
    const auto* data = reinterpret_cast<const char*>(context.rax);
    const auto size = static_cast<std::size_t>(context.rdi);
    const DWORD thread = GetCurrentThreadId();
    if (data != nullptr && size != 0 && client_thread() && packet_id({data, size}) == offsets::get().SetTimePacket.Id) {
        if (const auto zigzag = body_varint({data, size})) {
            world_time = static_cast<std::int64_t>(*zigzag >> 1) ^ -static_cast<std::int64_t>(*zigzag & 1);
            world_time_at = std::chrono::steady_clock::now();
        }
    }
    const std::string_view bytes = data != nullptr ? std::string_view(data, size) : std::string_view{};
    const int id = bytes.empty() ? -1 : packet_id(bytes);
    const bool drop = id >= 0 && receive_listener(Packet{id, bytes});
    if (!drop && id >= 0) {
        watch_resource_stack(id, bytes);
    }
    if (drop) {
        dropping.store(thread, std::memory_order_relaxed);
        return;
    }
    DWORD expected = thread;
    dropping.compare_exchange_strong(expected, 0, std::memory_order_relaxed);
}

void on_dispatch(safetyhook::Context& context) {
    DWORD expected = GetCurrentThreadId();
    if (dropping.compare_exchange_strong(expected, 0, std::memory_order_relaxed)) {
        context.rcx = 0;
        return;
    }
    // the receive loop keeps the handler it hands every packet to, and the sender's identifier, in its frame
    const auto& frame = offsets::get().ReceiveFrame;
    if (context.rcx == 0 || frame.Handler == 0 || !client_thread()) {
        return;
    }
    // the frame is this thread's own stack, readable as is; the identifier is copied once per handler, every packet
    // goes through here
    const auto handler = *reinterpret_cast<const std::uintptr_t*>(context.rbp + frame.Handler);
    const auto source = *reinterpret_cast<const std::uintptr_t*>(context.rbp + frame.Source);
    if (handler == 0 || source == 0 || (handler == client_handler && client_source_known)) {
        return;
    }
    client_source_known = memory::read(source, client_source.data(), client_source.size());
    client_handler = client_source_known ? handler : 0;
}

}

std::optional<std::vector<ResourcePack>> resource_packs() {
    const std::lock_guard lock(packs_mutex);
    return packs;
}

void install(SendListener on_send_packet, ReceiveListener on_receive_packet, bool (*is_client_thread)()) {
    send_listener = on_send_packet;
    receive_listener = on_receive_packet;
    client_thread = is_client_thread;
    hook::inline_at(send_hook, offsets::get().NetworkSystem.SendInternal, reinterpret_cast<void*>(&on_send));
    // a dropped packet is decided on its bytes and done where its handler runs: one without the other is no use
    if (Image::current().matches(offsets::get().NetworkSystem.ReceiveBuffer) &&
        Image::current().matches(offsets::get().NetworkSystem.DispatchCheck)) {
        hook::mid_at(receive_hook, offsets::get().NetworkSystem.ReceiveBuffer, &on_receive);
        hook::mid_at(dispatch_hook, offsets::get().NetworkSystem.DispatchCheck, &on_dispatch);
    }
}

bool deliver_level_event(int event, const std::array<float, 3>& position) {
    const auto& layout = offsets::get().LevelEventPacket;
    const auto& packets = offsets::get().MinecraftPackets;
    if (!client_source_known || client_handler == 0 || !Image::current().matches(packets.CreatePacket)) {
        return false;
    }
    using CreatePacket = void (*)(SharedPacket* out, int id);
    SharedPacket created;
    reinterpret_cast<CreatePacket>(Image::current().resolve(packets.CreatePacket.rva))(&created, layout.Id);
    if (created.packet == nullptr) {
        return false;
    }
    // the way the receive loop hands a packet over: the packet's own dispatcher, given the source, the client's
    // handler and the shared_ptr
    const auto packet = reinterpret_cast<std::uintptr_t>(created.packet);
    const auto dispatcher = memory::read<std::uintptr_t>(packet + packets.Dispatcher);
    const auto vtable = dispatcher && *dispatcher != 0 ? memory::read<std::uintptr_t>(*dispatcher) : std::nullopt;
    const auto handle = vtable ? memory::read<std::uintptr_t>(*vtable + packets.DispatchSlot) : std::nullopt;
    const auto id = static_cast<std::int32_t>(event);
    const bool ready = handle && Image::current().contains_code(*handle) &&
        memory::write(packet + layout.EventId, id) && memory::write(packet + layout.Position, position);
    if (ready) {
        using Handle =
            void (*)(std::uintptr_t dispatcher, const void* source, std::uintptr_t handler, SharedPacket* packet);
        reinterpret_cast<Handle>(*handle)(*dispatcher, client_source.data(), client_handler, &created);
    }
    if (created.count != nullptr) {
        created.count->release();
    }
    return ready;
}

void note_chat(std::string_view text) {
    pending_chat_text = text;
}

bool chat(std::string_view text) {
    const std::string from = encoded(chat_text);
    if (chat_template.empty() || chat_text.empty() || text.empty()) {
        return false;
    }
    // the text can appear twice, as the message and as its filtered copy
    std::string packet = chat_template;
    const std::string to = encoded(text);
    for (std::size_t at = 0; (at = packet.find(from, at)) != std::string::npos; at += to.size()) {
        packet.replace(at, from.size(), to);
    }
    return send(packet);
}

std::optional<std::int64_t> time() {
    if (!world_time) {
        return std::nullopt;
    }
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - world_time_at);
    return *world_time + elapsed.count() * kTicksPerSecond / 1000;
}

// a fresh packet of the right id carries the send, since the game reads its reliability and observers watch it;
// the original function goes past every listener, so a plugin never sees its own packets come back
bool send(std::string_view buffer) {
    if (route_system == nullptr || buffer.empty() || !send_hook ||
        !Image::current().matches(offsets::get().MinecraftPackets.CreatePacket)) {
        return false;
    }
    using CreatePacket = void (*)(SharedPacket* out, int id);
    SharedPacket created;
    reinterpret_cast<CreatePacket>(Image::current().resolve(offsets::get().MinecraftPackets.CreatePacket.rva))(
        &created, packet_id(buffer));
    if (created.packet == nullptr) {
        return false;
    }
    const abi::String bytes(buffer);
    send_hook.call<void>(route_system, route_identifier.data(), created.packet, &bytes);
    if (created.count != nullptr) {
        created.count->release();
    }
    return true;
}

void uninstall() {
    (void)send_hook.disable();
    (void)receive_hook.disable();
    (void)dispatch_hook.disable();
}

}
