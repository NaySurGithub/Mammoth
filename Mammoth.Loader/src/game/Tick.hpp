#pragma once

#include <cstdint>

// game thread, every client update while the player is in a world
namespace mammoth::game::tick {

// turn: the {pitch, yaw} the player turns by this update, in degrees; writable, null when the game passed none
using Listener = void (*)(std::uintptr_t local_player, float* turn);

// register every listener before install()
void listen(Listener listener);

// only if the update's code matches this build
void install();

// switches the hook off; its trampoline is only freed with the module, a thread may still be inside
void uninstall();

// any thread; the local player updated in the last second
bool in_world();

}
