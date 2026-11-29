#include "game/GameMode.hpp"

#include "game/Image.hpp"
#include "game/Offsets.hpp"

#include <safetyhook.hpp>

#include <windows.h>

#include <mutex>

namespace mammoth::game::game_mode {
namespace {

safetyhook::InlineHook interact_hook;
safetyhook::InlineHook break_hook;
safetyhook::InlineHook continue_hook;
safetyhook::InlineHook attack_hook;
Listeners listening{};

// the block each thread breaks: holding attack only calls continue, and continue only matters when the block
// changes; singleplayer's server runs this code too, on its own thread
struct Breaking {
    DWORD thread = 0;
    world::BlockPosition position{};
};
std::mutex breaking_mutex;
Breaking breaking;

bool moved_on(const world::BlockPosition& position) {
    std::lock_guard lock(breaking_mutex);
    const DWORD thread = GetCurrentThreadId();
    const bool same = breaking.thread == thread && breaking.position.x == position.x &&
        breaking.position.y == position.y && breaking.position.z == position.z;
    breaking = {thread, position};
    return !same;
}

// arguments past the ones read are passed through untouched, as raw registers and stack slots
std::uintptr_t on_build(std::uintptr_t game_mode, const world::BlockPosition* position, std::uintptr_t face,
                        std::uintptr_t fourth, std::uintptr_t fifth) {
    if (position != nullptr && listening.interact(*position, static_cast<int>(face & 0xFF))) {
        return 0;
    }
    return interact_hook.call<std::uintptr_t>(game_mode, position, face, fourth, fifth);
}

std::uintptr_t on_start_destroy(std::uintptr_t game_mode, const world::BlockPosition* position, std::uintptr_t face,
                                std::uintptr_t destroyed) {
    if (position != nullptr) {
        (void)moved_on(*position);
        if (listening.break_block(*position, static_cast<int>(face & 0xFF))) {
            return 0;
        }
    }
    return break_hook.call<std::uintptr_t>(game_mode, position, face, destroyed);
}

std::uintptr_t on_continue_destroy(std::uintptr_t game_mode, const world::BlockPosition* position, std::uintptr_t face,
                                   std::uintptr_t hit, std::uintptr_t destroyed) {
    if (position != nullptr && moved_on(*position) && listening.break_block(*position, static_cast<int>(face & 0xFF))) {
        return 0;
    }
    return continue_hook.call<std::uintptr_t>(game_mode, position, face, hit, destroyed);
}

std::uintptr_t on_attack(std::uintptr_t game_mode, std::uintptr_t target, std::uintptr_t third, std::uintptr_t fourth) {
    if (target != 0 && listening.attack(target)) {
        return 0;
    }
    return attack_hook.call<std::uintptr_t>(game_mode, target, third, fourth);
}

template <typename Function>
bool hook(safetyhook::InlineHook& hook, const offsets::Function& site, Function replacement) {
    auto created = safetyhook::InlineHook::create(reinterpret_cast<void*>(Image::current().resolve(site.rva)),
                                                  reinterpret_cast<void*>(replacement));
    if (!created) {
        return false;
    }
    hook = std::move(*created);
    return true;
}

}

bool install(const Listeners& listeners) {
    listening = listeners;
    return hook(interact_hook, offsets::GameMode::BuildBlock, &on_build) &&
        hook(break_hook, offsets::GameMode::StartDestroyBlock, &on_start_destroy) &&
        hook(continue_hook, offsets::GameMode::ContinueDestroyBlock, &on_continue_destroy) &&
        hook(attack_hook, offsets::GameMode::Attack, &on_attack);
}

void uninstall() {
    (void)interact_hook.disable();
    (void)break_hook.disable();
    (void)continue_hook.disable();
    (void)attack_hook.disable();
}

}
