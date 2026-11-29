#pragma once

#include <cstdint>
#include <string_view>

// local only, the server never sees these lines
namespace mammoth::game::chat {

// any thread; shown on the next flush
void queue(std::string_view text);

// game thread, while in a world; lines stay queued until the hud is up
void flush(std::uintptr_t local_player);

}
