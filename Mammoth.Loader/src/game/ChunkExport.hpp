#pragma once

#include <optional>
#include <string>
#include <vector>

#include "game/World.hpp"

namespace mammoth::game::chunk_export {

struct Section {
    int y;
    std::string bytes;
};

struct Chunk {
    bool volumetric_biomes;
    std::string biomes;
    std::uint32_t finalized;
    std::vector<Section> sections;
};

std::optional<Chunk> capture(std::uintptr_t source, const world::ChunkPosition& position);

}
