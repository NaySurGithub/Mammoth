#pragma once

#include <cstdint>

// the game's ClientInstance: lives as long as the game, known once a world was joined
namespace mammoth::game::client {

// game thread, from the local player's update
void remember(std::uintptr_t local_player);

// the local player of the last update; stale once the world is left, check tick::in_world() first
std::uintptr_t local_player();

// the ClientInstance of the last local player update, 0 before a world was joined
std::uintptr_t current();

// the player's updates stop while singleplayer is paused, and only the host can pause: hosting means a world is open
bool in_world();

enum class Session {
    None,
    // this client hosts the world
    Singleplayer,
    Realm,
    Server,
};

// what the client plays on right now; None outside a world
Session session();

// in a world with no menu or screen open over it
bool playing();

// false while no world was joined yet; a released mouse stays free until grab_cursor(), whatever the game does
bool grab_cursor();
bool release_cursor();

// switches the grab hook off and gives the mouse back to the game
void uninstall();

}
