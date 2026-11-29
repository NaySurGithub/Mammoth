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
};

bool install(const Listeners& listeners);

// switches the hooks off; their trampolines are only freed with the module
void uninstall();

}
