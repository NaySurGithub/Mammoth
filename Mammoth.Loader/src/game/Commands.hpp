#pragma once

#include <cstdint>
#include <string_view>

// commands as the chat box runs them, from its / path; window thread
namespace mammoth::game::commands {

// the line with its /; false while the client can't hand out a pointer to itself, outside a world
bool run(std::uintptr_t local_player, std::string_view line);

}
