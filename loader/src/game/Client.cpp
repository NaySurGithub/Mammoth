#include "game/Client.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"

#include <atomic>

namespace mammoth::game::client {
namespace {

std::atomic<std::uintptr_t> instance{0};
std::atomic<std::uintptr_t> player{0};

bool call(std::uintptr_t slot) {
    const std::uintptr_t client = instance.load(std::memory_order_relaxed);
    const auto vtable = memory::read<std::uintptr_t>(client);
    const auto function = vtable ? memory::read<std::uintptr_t>(*vtable + slot) : std::nullopt;
    if (!function || !Image::current().contains_code(*function)) {
        return false;
    }
    reinterpret_cast<void (*)(std::uintptr_t)>(*function)(client);
    return true;
}

}

std::uintptr_t local_player() {
    return player.load(std::memory_order_relaxed);
}

void remember(std::uintptr_t local_player) {
    player.store(local_player, std::memory_order_relaxed);
    if (const auto client = memory::read<std::uintptr_t>(local_player + offsets::LocalPlayer::Client)) {
        instance.store(*client, std::memory_order_relaxed);
    }
}

bool grab_cursor() {
    return call(offsets::ClientInstance::GrabCursor);
}

bool release_cursor() {
    return call(offsets::ClientInstance::ReleaseCursor);
}

}
