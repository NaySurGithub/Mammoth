#include "game/World.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/String.hpp"

namespace mammoth::game::world {
namespace {

constexpr std::size_t kMaxNameLength = 128;

std::optional<std::uintptr_t> virtual_function(std::uintptr_t object, std::uintptr_t slot) {
    const auto vtable = memory::read<std::uintptr_t>(object);
    const auto function = vtable ? memory::read<std::uintptr_t>(*vtable + slot) : std::nullopt;
    if (!function || !Image::current().contains_code(*function)) {
        return std::nullopt;
    }
    return function;
}

}

std::uintptr_t region(std::uintptr_t local_player) {
    const auto client = memory::read<std::uintptr_t>(local_player + offsets::get().LocalPlayer.Client);
    const auto get_region = client ? virtual_function(*client, offsets::get().ClientInstance.GetRegion) : std::nullopt;
    if (!get_region) {
        return 0;
    }
    return reinterpret_cast<std::uintptr_t (*)(std::uintptr_t)>(*get_region)(*client);
}

std::string name_of(std::uintptr_t block) {
    const auto type = block != 0 ? memory::read<std::uintptr_t>(block + offsets::get().Block.Type) : std::nullopt;
    if (!type || *type == 0) {
        return {};
    }
    return abi::read_hashed_string(*type + offsets::get().BlockType.FullName, offsets::get().HashedString.Index,
                                   kMaxNameLength);
}

std::uintptr_t chunk_address(std::uintptr_t source, const ChunkPosition& position) {
    const auto& layout = offsets::get().BlockSource;
    const auto lookup = source != 0 ? virtual_function(source, layout.ChunkLookup) : std::nullopt;
    if (!lookup || !Image::current().matches(layout.ChunkLookupCaller)) {
        return 0;
    }
    using FindChunk = std::uintptr_t (*)(std::uintptr_t source, const ChunkPosition* position);
    return reinterpret_cast<FindChunk>(*lookup)(source, &position);
}

std::optional<std::vector<bool>> chunks_present(std::uintptr_t source, const std::vector<ChunkPosition>& positions) {
    const auto& layout = offsets::get().BlockSource;
    const auto lookup = source != 0 ? virtual_function(source, layout.ChunkLookup) : std::nullopt;
    if (!lookup || !Image::current().matches(layout.ChunkLookupCaller)) {
        return std::nullopt;
    }
    using FindChunk = std::uintptr_t (*)(std::uintptr_t source, const ChunkPosition* position);
    const auto find = reinterpret_cast<FindChunk>(*lookup);
    std::vector<bool> result;
    result.reserve(positions.size());
    for (const auto& position : positions) {
        result.push_back(find(source, &position) != 0);
    }
    return result;
}

std::string block_name(std::uintptr_t local_player, const BlockPosition& position) {
    return block_name_in(region(local_player), position);
}

std::string block_name_in(std::uintptr_t source, const BlockPosition& position) {
    const auto get_block = source != 0 ? virtual_function(source, offsets::get().BlockSource.GetBlock) : std::nullopt;
    if (!get_block) {
        return {};
    }
    using GetBlock = std::uintptr_t (*)(std::uintptr_t region, const BlockPosition* position);
    return name_of(reinterpret_cast<GetBlock>(*get_block)(source, &position));
}

}
