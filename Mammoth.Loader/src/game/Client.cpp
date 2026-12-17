#include "game/Client.hpp"

#include "Log.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/Tick.hpp"
#include "game/abi/String.hpp"

#include <safetyhook.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <utility>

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

namespace {

using Clock = std::chrono::steady_clock;

// the start screen takes over a little after the level is gone
constexpr auto kSettle = std::chrono::seconds(2);
constexpr auto kLeaveTimeout = std::chrono::seconds(30);

struct Join {
    std::uintptr_t client;
    std::string host;
    int port;
    // a join from a world leaves it first: the game only connects cleanly from its menus
    std::optional<Clock::time_point> leaving;
    std::optional<Clock::time_point> left;
};

// game thread only
std::optional<Join> join;

std::optional<std::uintptr_t> client_function(std::uintptr_t client, std::uintptr_t slot) {
    const auto vtable = memory::read<std::uintptr_t>(client);
    const auto function = vtable ? memory::read<std::uintptr_t>(*vtable + slot) : std::nullopt;
    if (!function || !Image::current().contains_code(*function)) {
        return std::nullopt;
    }
    return function;
}

// a level is loaded, paused or behind a menu included
bool in_level(std::uintptr_t client) {
    const auto get_region = client_function(client, offsets::get().ClientInstance.GetRegion);
    return get_region && reinterpret_cast<std::uintptr_t (*)(std::uintptr_t)>(*get_region)(client) != 0;
}

bool leave_level(std::uintptr_t client) {
    const std::uintptr_t slot = offsets::get().ClientInstance.RequestLeaveGame;
    const auto request = slot != 0 ? client_function(client, slot) : std::nullopt;
    if (!request) {
        return false;
    }
    // as the pause menu's save and quit does
    reinterpret_cast<void (*)(std::uintptr_t, bool, bool)>(*request)(client, true, true);
    return true;
}

// the client's GameArguments, when it and the code it joins with are the expected ones
std::optional<std::uintptr_t> game_arguments(std::uintptr_t client) {
    const offsets::Table& table = offsets::get();
    const auto game =
        client != 0 ? memory::read<std::uintptr_t>(client + table.ClientInstance.MinecraftGame) : std::nullopt;
    const auto arguments =
        game && *game != 0 ? memory::read<std::uintptr_t>(*game + table.MinecraftGame.GameArguments) : std::nullopt;
    const auto vtable = arguments && *arguments != 0 ? memory::read<std::uintptr_t>(*arguments) : std::nullopt;
    if (!vtable || table.GameArguments.Vtable == 0 ||
        *vtable != Image::current().resolve(static_cast<std::uintptr_t>(table.GameArguments.Vtable)) ||
        !Image::current().matches(table.GameArguments.DeeplinkToServer)) {
        return std::nullopt;
    }
    return arguments;
}

bool join_server(std::uintptr_t client, const std::string& host, int port) {
    const auto arguments = game_arguments(client);
    if (!arguments) {
        return false;
    }
    const abi::String address(host);
    // not from a link: one from outside first asks the player about a server by ip
    reinterpret_cast<void (*)(std::uintptr_t, const abi::String*, int, bool)>(
        Image::current().resolve(offsets::get().GameArguments.DeeplinkToServer.rva))(*arguments, &address, port, false);
    return true;
}

}

bool queue_join(std::string_view host, int port, std::uintptr_t menu_client) {
    const std::uintptr_t known = instance.load(std::memory_order_relaxed);
    const std::uintptr_t client = known != 0 ? known : menu_client;
    if (!game_arguments(client)) {
        return false;
    }
    join = Join{.client = client, .host = std::string(host), .port = port, .leaving = {}, .left = {}};
    return true;
}

void flush_join() {
    if (!join) {
        return;
    }
    const Clock::time_point now = Clock::now();
    if (in_level(join->client)) {
        if (!join->leaving) {
            join->leaving = now;
            if (!leave_level(join->client)) {
                join.reset();
                log::warning("couldn't join a server: the world couldn't be left on this build");
            }
        } else if (now - *join->leaving > kLeaveTimeout) {
            join.reset();
            log::warning("couldn't join a server: the world wasn't left");
        }
        return;
    }
    if (join->leaving && !join->left) {
        join->left = now;
    }
    if (join->left && now - *join->left < kSettle) {
        return;
    }
    const Join request = *std::exchange(join, std::nullopt);
    if (!join_server(request.client, request.host, request.port)) {
        log::warning("couldn't join a server: GameArguments doesn't look as expected on this build");
    }
}

void uninstall() {
    freed = false;
    (void)grab_hook.disable();
}

}
