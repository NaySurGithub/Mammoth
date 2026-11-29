#pragma once

#include <cstdint>

// the game's ClientInstance: lives as long as the game, known once a world was joined
namespace mammoth::game::client {

// game thread, from the local player's update
void remember(std::uintptr_t local_player);

// the local player of the last update; stale once the world is left, check tick::in_world() first
std::uintptr_t local_player();

// false while no world was joined yet
bool grab_cursor();
bool release_cursor();

}
