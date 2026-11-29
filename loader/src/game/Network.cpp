#include "game/Network.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/String.hpp"

#include <safetyhook.hpp>

#include <windows.h>

#include <atomic>

namespace mammoth::game::network {
namespace {

safetyhook::InlineHook send_hook;
safetyhook::MidHook receive_hook;
safetyhook::MidHook dispatch_hook;
SendListener send_listener = nullptr;
ReceiveListener receive_listener = nullptr;
// the thread whose current packet is dropped: set on its bytes, read where its handler would run, both on that
// thread and in that order; singleplayer's server receives on a thread of its own
std::atomic<DWORD> dropping{0};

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
    }
}

}

bool install(SendListener on_send_packet, ReceiveListener on_receive_packet) {
    send_listener = on_send_packet;
    receive_listener = on_receive_packet;
    const Image& image = Image::current();

    auto send = safetyhook::InlineHook::create(
        reinterpret_cast<void*>(image.resolve(offsets::NetworkSystem::SendInternal.rva)), &on_send);
    auto receive = safetyhook::MidHook::create(
        reinterpret_cast<void*>(image.resolve(offsets::NetworkSystem::ReceiveBuffer.rva)), &on_receive);
    auto dispatch = safetyhook::MidHook::create(
        reinterpret_cast<void*>(image.resolve(offsets::NetworkSystem::DispatchCheck.rva)), &on_dispatch);
    if (!send || !receive || !dispatch) {
        return false;
    }
    send_hook = std::move(*send);
    receive_hook = std::move(*receive);
    dispatch_hook = std::move(*dispatch);
    return true;
}

void uninstall() {
    (void)send_hook.disable();
    (void)receive_hook.disable();
    (void)dispatch_hook.disable();
}

}
