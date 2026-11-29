#include "game/Network.hpp"

#include "game/Hook.hpp"
#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/SharedCount.hpp"
#include "game/abi/String.hpp"

#include <safetyhook.hpp>

#include <windows.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>

namespace mammoth::game::network {
namespace {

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

void on_receive(safetyhook::Context& context) {
    const auto* data = reinterpret_cast<const char*>(context.rax);
    const auto size = static_cast<std::size_t>(context.rdi);
    const DWORD thread = GetCurrentThreadId();
    const bool drop = data != nullptr && size != 0 && receive_listener(Packet{packet_id({data, size}), {data, size}});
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
    if (!client_source_known || client_handler == 0 || layout.HandlerSlot == 0 ||
        !Image::current().matches(offsets::get().MinecraftPackets.CreatePacket)) {
        return false;
    }
    const auto vtable = memory::read<std::uintptr_t>(client_handler);
    const auto handle = vtable ? memory::read<std::uintptr_t>(*vtable + layout.HandlerSlot) : std::nullopt;
    if (!handle || !Image::current().contains_code(*handle)) {
        return false;
    }
    using CreatePacket = void (*)(SharedPacket* out, int id);
    SharedPacket created;
    reinterpret_cast<CreatePacket>(Image::current().resolve(offsets::get().MinecraftPackets.CreatePacket.rva))(
        &created, layout.Id);
    if (created.packet == nullptr) {
        return false;
    }
    const auto packet = reinterpret_cast<std::uintptr_t>(created.packet);
    const auto id = static_cast<std::int32_t>(event);
    const bool written = memory::write(packet + layout.EventId, id) && memory::write(packet + layout.Position, position);
    if (written) {
        using Handle = void (*)(std::uintptr_t handler, const void* source, std::uintptr_t packet);
        reinterpret_cast<Handle>(*handle)(client_handler, client_source.data(), packet);
    }
    if (created.count != nullptr) {
        created.count->release();
    }
    return written;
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
