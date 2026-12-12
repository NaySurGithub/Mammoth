#include "game/Client.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/Tick.hpp"

#include <safetyhook.hpp>

#include <atomic>

namespace mammoth::game::client {
namespace {

std::atomic<std::uintptr_t> instance{0};
std::atomic<std::uintptr_t> player{0};
// a plugin freed the mouse: the game grabs it back every frame while you play, those grabs are ignored until a plugin
// grabs it itself
std::atomic<bool> freed{false};
safetyhook::InlineHook grab_hook;

void on_grab(std::uintptr_t client) {
    if (freed.load(std::memory_order_relaxed)) {
        return;
    }
    grab_hook.call<void>(client);
}

void hook_grab(std::uintptr_t client) {
    const auto vtable = memory::read<std::uintptr_t>(client);
    const auto function =
        vtable ? memory::read<std::uintptr_t>(*vtable + offsets::get().ClientInstance.GrabCursor) : std::nullopt;
    if (!function || !Image::current().contains_code(*function)) {
        return;
    }
    auto created =
        safetyhook::InlineHook::create(reinterpret_cast<void*>(*function), reinterpret_cast<void*>(&on_grab));
    if (created) {
        grab_hook = std::move(*created);
    }
}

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

std::uintptr_t current() {
    return instance.load(std::memory_order_relaxed);
}

void remember(std::uintptr_t local_player) {
    player.store(local_player, std::memory_order_relaxed);
    if (const auto client = memory::read<std::uintptr_t>(local_player + offsets::get().LocalPlayer.Client)) {
        instance.store(*client, std::memory_order_relaxed);
        if (!grab_hook) {
            hook_grab(*client);
        }
    }
}

bool playing() {
    const std::uintptr_t client = instance.load(std::memory_order_relaxed);
    const auto vtable = memory::read<std::uintptr_t>(client);
    const auto function =
        vtable ? memory::read<std::uintptr_t>(*vtable + offsets::get().ClientInstance.IsPlaying) : std::nullopt;
    if (!function || !Image::current().contains_code(*function)) {
        return false;
    }
    return reinterpret_cast<bool (*)(std::uintptr_t)>(*function)(client);
}

bool in_world() {
    // memory reads only: calling into the game from here can hang it
    return tick::in_world() || session() == Session::Singleplayer;
}

Session session() {
    const offsets::Table& table = offsets::get();
    const std::uintptr_t client = instance.load(std::memory_order_relaxed);
    const auto game =
        client != 0 ? memory::read<std::uintptr_t>(client + table.ClientInstance.MinecraftGame) : std::nullopt;
    const auto service =
        game ? memory::read<std::uintptr_t>(*game + table.MinecraftGame.MultiplayerServiceManager) : std::nullopt;
    if (!service || *service == 0) {
        return Session::None;
    }
    if ((memory::read<std::uint8_t>(*service + table.MultiplayerServiceManager.Hosting).value_or(0) & 1) != 0) {
        return Session::Singleplayer;
    }
    const auto realm = memory::read<std::uintptr_t>(*service + table.MultiplayerServiceManager.Realm);
    const auto realm_id = realm && *realm != 0
        ? memory::read<std::int32_t>(*realm + table.MultiplayerServiceManager.RealmId)
        : std::nullopt;
    return realm_id.value_or(0) != 0 ? Session::Realm : Session::Server;
}

bool grab_cursor() {
    freed = false;
    const std::uintptr_t client = instance.load(std::memory_order_relaxed);
    if (grab_hook && client != 0) {
        grab_hook.call<void>(client);
        return true;
    }
    return call(offsets::get().ClientInstance.GrabCursor);
}

bool release_cursor() {
    if (!call(offsets::get().ClientInstance.ReleaseCursor)) {
        return false;
    }
    freed = true;
    return true;
}

void uninstall() {
    freed = false;
    (void)grab_hook.disable();
}

}
