#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// global resource packs plugins turn on for this session only: the player's list on disk stays as it is, so a game
// started without Mammoth never shows them
namespace mammoth::game::session_packs {

struct Pack {
    std::string uuid;
    std::array<int, 3> version;
    // a pack folder to copy into the game's resource packs first, empty when it is installed already
    std::string source;
};

// game thread: the packs above the player's own from now on, applied by flush
void set(std::vector<Pack> packs);

// game thread, every tick: copies and reloads once the game's client is known
void flush(std::uintptr_t client);

// game thread: gives the player their own global packs back
void uninstall(std::uintptr_t client);

}
