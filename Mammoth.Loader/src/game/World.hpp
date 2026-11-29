#pragma once

#include <cstdint>
#include <string>

// the world around the local player; game thread
namespace mammoth::game::world {

struct BlockPosition {
    int x;
    int y;
    int z;
};

// minecraft:stone, minecraft:air...; empty when the chunk isn't loaded or unreadable
std::string block_name(std::uintptr_t local_player, const BlockPosition& position);

}
