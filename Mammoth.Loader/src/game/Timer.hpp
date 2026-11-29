#pragma once

#include <cstdint>

// how fast the client simulates, through the time scale a server can set with a level event
namespace mammoth::game::timer {

// 1 is the game's own speed
void set(float scale);
[[nodiscard]] float get();

// the player's update: the scale is sent again now and then, a server's own or a new world would undo it
void update();

// back to 1 before Mammoth goes
void uninstall();

}
