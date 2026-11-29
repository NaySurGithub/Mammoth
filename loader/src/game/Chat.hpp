#pragma once

#include <cstdint>
#include <string_view>

namespace mammoth::game::chat {

// local only, the server never sees it; game thread; false until the hud is up
bool show(std::uintptr_t local_player, std::string_view text);

}
