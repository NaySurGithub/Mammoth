#pragma once

#include <cstdint>
#include <optional>
#include <vector>
#include <string>

// the world around the local player; game thread
namespace mammoth::game::world {

struct BlockPosition {
    int x;
    int y;
    int z;
};

// the local player's dimension, 0 when unreadable
std::uintptr_t region(std::uintptr_t local_player);

// the block's name as the game keeps it; empty when unreadable
std::string name_of(std::uintptr_t block);

// empty when the chunk isn't loaded or unreadable
struct ChunkPosition {
    int x;
    int z;
};

std::uintptr_t chunk_address(std::uintptr_t source, const ChunkPosition& position);
std::optional<std::vector<bool>> chunks_present(std::uintptr_t source, const std::vector<ChunkPosition>& positions);

std::string block_name(std::uintptr_t local_player, const BlockPosition& position);

// the same, in a region already known
std::string block_name_in(std::uintptr_t region, const BlockPosition& position);

}
