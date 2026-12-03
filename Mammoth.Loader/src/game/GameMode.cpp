#include "game/GameMode.hpp"

#include "game/Hook.hpp"
#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"

#include <safetyhook.hpp>

#include <windows.h>

#include <atomic>
#include <mutex>

namespace mammoth::game::game_mode {
namespace {

safetyhook::InlineHook interact_hook;
safetyhook::InlineHook break_hook;
safetyhook::InlineHook continue_hook;
safetyhook::InlineHook attack_hook;
safetyhook::InlineHook set_block_hook;
Listeners listening{};
std::atomic<std::uintptr_t> client_region{0};

// the block each thread breaks: holding attack only calls continue, and continue only matters when the block
// changes; singleplayer's server runs this code too, on its own thread
struct Breaking {
    DWORD thread = 0;
    world::BlockPosition position{};
};
std::mutex breaking_mutex;
Breaking breaking;

// the interact running on the game thread, which a setBlock inside it belongs to
struct Interacting {
    DWORD thread = 0;
    world::BlockPosition position{};
    int face = 0;
    bool cancelled = false;
};
Interacting interacting;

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
    if (position == nullptr) {
        return interact_hook.call<std::uintptr_t>(game_mode, position, face, fourth, fifth);
    }
    if (listening.interact(*position, static_cast<int>(face & 0xFF))) {
        return 0;
    }
    const Interacting outer = interacting;
    interacting = {GetCurrentThreadId(), *position, static_cast<int>(face & 0xFF), false};
    const std::uintptr_t result = interact_hook.call<std::uintptr_t>(game_mode, position, face, fourth, fifth);
    const bool cancelled = interacting.cancelled;
    interacting = outer;
    return cancelled ? 0 : result;
}

std::uintptr_t on_set_block(std::uintptr_t region, const world::BlockPosition* position, std::uintptr_t block,
                            std::uintptr_t flags, std::uintptr_t message, std::uintptr_t context) {
    // only the client predicting a block inside an interact is a placement, everything else is the world changing
    if (position != nullptr && interacting.thread == GetCurrentThreadId() && !interacting.cancelled &&
        listening.place(*position, block, interacting.position, interacting.face)) {
        interacting.cancelled = true;
        return 0;
    }
    const auto result = set_block_hook.call<std::uintptr_t>(region, position, block, flags, message, context);
    if ((result & 0xFF) != 0 && position != nullptr && region == client_region.load(std::memory_order_relaxed) &&
        listening.watch_blocks()) {
        listening.block_changed(region, *position, block);
    }
    return result;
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

}

void install(const Listeners& listeners) {
    listening = listeners;
    hook::inline_at(interact_hook, offsets::get().GameMode.BuildBlock, reinterpret_cast<void*>(&on_build));
    hook::inline_at(break_hook, offsets::get().GameMode.StartDestroyBlock, reinterpret_cast<void*>(&on_start_destroy));
    hook::inline_at(continue_hook, offsets::get().GameMode.ContinueDestroyBlock,
                    reinterpret_cast<void*>(&on_continue_destroy));
    hook::inline_at(attack_hook, offsets::get().GameMode.Attack, reinterpret_cast<void*>(&on_attack));
}

std::uintptr_t region() {
    return client_region.load(std::memory_order_relaxed);
}

void prepare(std::uintptr_t region) {
    client_region.store(region, std::memory_order_relaxed);
    if (set_block_hook) {
        return;
    }
    const auto vtable = region != 0 ? memory::read<std::uintptr_t>(region) : std::nullopt;
    const auto set_block =
        vtable ? memory::read<std::uintptr_t>(*vtable + offsets::get().BlockSource.SetBlock) : std::nullopt;
    if (!set_block || !Image::current().contains_code(*set_block)) {
        return;
    }
    auto created =
        safetyhook::InlineHook::create(reinterpret_cast<void*>(*set_block), reinterpret_cast<void*>(&on_set_block));
    if (created) {
        set_block_hook = std::move(*created);
    }
}

bool placement_cancelled() {
    return interacting.thread == GetCurrentThreadId() && interacting.cancelled;
}

void uninstall() {
    (void)interact_hook.disable();
    (void)break_hook.disable();
    (void)continue_hook.disable();
    (void)attack_hook.disable();
    (void)set_block_hook.disable();
}

}
