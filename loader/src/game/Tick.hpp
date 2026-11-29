#pragma once

#include <cstdint>

// game thread, every client update while the player is in a world
namespace mammoth::game::tick {

using Listener = void (*)(std::uintptr_t local_player);

// register every listener before install()
void listen(Listener listener);

bool install();

}
