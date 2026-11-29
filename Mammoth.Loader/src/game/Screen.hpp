#pragma once

#include <string>

// the screen over the world: every screen the game draws hands over its root control, named like inventory_screen
namespace mammoth::game::screen {

// only if the render's code matches this build
void install();
void uninstall();

// any thread: the screen drawn over the hud lately, empty while only the hud is
std::string current();

}
