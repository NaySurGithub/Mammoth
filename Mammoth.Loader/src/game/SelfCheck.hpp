#pragma once

#include <cstdint>
#include <string>
#include <vector>

// a game update moves fields and vtable slots no signature can find: they are checked on the first world, with reads
// only, and what looks wrong is logged and handed to the app
namespace mammoth::game::self_check {

// the player's update; checks once per injection
void update(std::uintptr_t local_player);

// what failed, empty until the check ran or when all held
std::vector<std::string> failures();

}
