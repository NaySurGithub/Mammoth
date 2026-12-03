#pragma once

#include "game/World.hpp"

#include <cstdint>

// what the local player does to blocks and entities; listeners run on the thread the game acts on, and true cancels
namespace mammoth::game::game_mode {

struct Listeners {
    // right click on a block, to use it or place against it
    bool (*interact)(const world::BlockPosition& position, int face);
    // starts breaking a block, also when holding attack moves on to the next one
    bool (*break_block)(const world::BlockPosition& position, int face);
    // left click on an entity
    bool (*attack)(std::uintptr_t target);
    // the client places a block, inside interact: placed is the new block's cell, block the Block it puts there
    bool (*place)(const world::BlockPosition& placed, std::uintptr_t block, const world::BlockPosition& against,
                  int face);
    bool (*watch_blocks)();
    void (*block_changed)(std::uintptr_t region, const world::BlockPosition& position, std::uintptr_t block);
};

// each hook goes in only if its code matches this build
void install(const Listeners& listeners);

// game thread: the client region owns this dimension's live blocks
void prepare(std::uintptr_t region);
[[nodiscard]] std::uintptr_t region();

// game thread: inside an interact whose placement a plugin cancelled; its packet to the server has to go too
bool placement_cancelled();

// switches the hooks off; their trampolines are only freed with the module
void uninstall();

}
