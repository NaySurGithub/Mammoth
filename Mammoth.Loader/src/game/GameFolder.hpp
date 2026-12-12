#pragma once

#include <filesystem>
#include <optional>

// the player's game data, where the game itself says it is: under Wine its AppData can be a link plugins can't follow
namespace mammoth::game::game_folder {

// game thread: minecraftpe, with options.txt and global_resource_packs.json
std::optional<std::filesystem::path> settings();

// game thread: global_resource_packs.json, the player's global packs
std::optional<std::filesystem::path> global_packs_list();

}
