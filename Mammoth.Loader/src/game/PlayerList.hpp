#pragma once

#include <cstdint>
#include <string>
#include <vector>

// who is in the world, as the pause menu and the tab list show them; window thread
namespace mammoth::game::player_list {

std::vector<std::string> names(std::uintptr_t local_player);

}
