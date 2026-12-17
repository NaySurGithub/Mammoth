#pragma once

#include <string>
#include <utility>
#include <vector>

// the keyboard and mouse controls the player set in the game's settings
namespace mammoth::game::key_bindings {

// game thread: each action of options.txt (forward, jump, hotbar.1...) with its keys, virtual key codes, mouse buttons
// below 0; none when unbound. Empty when the file can't be found
std::vector<std::pair<std::string, std::vector<int>>> read();

}
