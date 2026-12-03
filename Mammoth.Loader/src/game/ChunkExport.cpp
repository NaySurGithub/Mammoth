#include "game/ChunkExport.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace mammoth::game::chunk_export {
namespace {

constexpr std::size_t kMaxSections = 64;
constexpr std::size_t kMaxSectionSize = 1024 * 1024;
constexpr std::uint8_t kSectionFormat = 9;

struct BinaryOutput {
    const std::uintptr_t* table;
    std::string bytes;
    bool failed = false;
};

struct Text {
    const char* data;
    std::size_t length;
};

// the game's binary output writes little endian primitives through this table
void write_bytes(BinaryOutput* output, const void* data, std::size_t size) noexcept {
    if (size == 0) {
        return;
    }
    if (data == nullptr || output->failed || size > kMaxSectionSize - output->bytes.size()) {
        output->failed = true;
        return;
    }
    try {
        output->bytes.append(static_cast<const char*>(data), size);
    } catch (...) {
        output->failed = true;
    }
}

template <typename T>
void write_number(BinaryOutput* output, T value) noexcept {
    write_bytes(output, &value, sizeof(value));
}

void write_text(BinaryOutput* output, const Text* value) noexcept {
    const auto length = static_cast<std::uint16_t>(value->length & 0x7FFF);
    write_number(output, length);
    write_bytes(output, value->data, length);
}

void write_long_text(BinaryOutput* output, const Text* value) noexcept {
    write_number(output, static_cast<std::uint32_t>(value->length));
    write_bytes(output, value->data, value->length);
}

BinaryOutput* borrowed_output(BinaryOutput* output, unsigned int) noexcept {
    return output;
}

const std::array kOutputTable{
    reinterpret_cast<std::uintptr_t>(&borrowed_output),
    reinterpret_cast<std::uintptr_t>(&write_text),
    reinterpret_cast<std::uintptr_t>(&write_long_text),
    reinterpret_cast<std::uintptr_t>(&write_number<float>),
    reinterpret_cast<std::uintptr_t>(&write_number<double>),
    reinterpret_cast<std::uintptr_t>(&write_number<std::uint8_t>),
    reinterpret_cast<std::uintptr_t>(&write_number<std::uint16_t>),
    reinterpret_cast<std::uintptr_t>(&write_number<std::uint32_t>),
    reinterpret_cast<std::uintptr_t>(&write_number<std::uint64_t>),
    reinterpret_cast<std::uintptr_t>(&write_bytes),
};

std::uintptr_t block_tag(std::uintptr_t, std::uintptr_t block) noexcept {
    return block + offsets::get().ChunkExport.BlockTag;
}

struct TagGetter {
    decltype(&block_tag) call;
    std::uintptr_t context;
};

std::optional<std::uintptr_t> method(std::uintptr_t object, std::uintptr_t slot) {
    const auto table = memory::read<std::uintptr_t>(object);
    const auto address = table ? memory::read<std::uintptr_t>(*table + slot) : std::nullopt;
    return address && Image::current().contains_code(*address) ? address : std::nullopt;
}

bool write_layer(BinaryOutput& output, std::uintptr_t layer) {
    const auto& layout = offsets::get().ChunkExport;
    const auto bits = method(layer, layout.LayerBits);
    const auto serialize = method(layer, layout.LayerWrite);
    if (!bits || !serialize) {
        return false;
    }
    const auto width = reinterpret_cast<std::uint8_t (*)(std::uintptr_t)>(*bits)(layer);
    if (width > 16) {
        return false;
    }
    write_number(&output, static_cast<std::uint8_t>(width << 1));
    const TagGetter tag{&block_tag, 0};
    reinterpret_cast<void (*)(std::uintptr_t, BinaryOutput*, const TagGetter*)>(*serialize)(layer, &output, &tag);
    return !output.failed;
}

std::uint32_t biome_id(std::uintptr_t, std::uintptr_t biome) noexcept {
    return memory::read<std::uint16_t>(biome + offsets::get().ChunkExport.BiomeId).value_or(0);
}

bool write_biomes(std::uintptr_t chunk, Chunk& result) {
    const auto& layout = offsets::get().ChunkExport;
    const auto format = memory::read<std::uint8_t>(chunk + layout.UseBiomes3d);
    const auto height_map = memory::read<std::array<char, 512>>(chunk + layout.HeightMap);
    if (!format || !height_map || *format > 1) {
        return false;
    }
    BinaryOutput output{kOutputTable.data(), {}};
    write_bytes(&output, height_map->data(), height_map->size());
    if (*format == 0) {
        const auto legacy = memory::read<std::array<char, 512>>(chunk + layout.Biomes2d);
        if (!legacy) {
            return false;
        }
        write_bytes(&output, legacy->data(), legacy->size());
    } else {
        const auto vector = memory::read<std::array<std::uintptr_t, 2>>(chunk + layout.Biomes3d);
        if (!vector || (*vector)[0] == 0 || (*vector)[1] <= (*vector)[0] ||
            ((*vector)[1] - (*vector)[0]) % sizeof(std::uintptr_t) != 0 ||
            ((*vector)[1] - (*vector)[0]) / sizeof(std::uintptr_t) > kMaxSections) {
            return false;
        }
        for (auto at = (*vector)[0]; at < (*vector)[1]; at += sizeof(std::uintptr_t)) {
            const auto layer = memory::read<std::uintptr_t>(at);
            if (!layer) {
                return false;
            }
            if (*layer == 0) {
                write_number(&output, static_cast<std::uint8_t>(255));
                continue;
            }
            const auto bits = method(*layer, layout.LayerBits);
            const auto serialize = method(*layer, layout.LayerWriteBiome);
            if (!bits || !serialize) {
                return false;
            }
            const auto width = reinterpret_cast<std::uint8_t (*)(std::uintptr_t)>(*bits)(*layer);
            if (width > 16) {
                return false;
            }
            write_number(&output, static_cast<std::uint8_t>((width << 1) | 1));
            const struct {
                decltype(&biome_id) call;
                std::uintptr_t context;
            } getter{&biome_id, 0};
            using Serialize = void (*)(std::uintptr_t, BinaryOutput*, const void*);
            reinterpret_cast<Serialize>(*serialize)(*layer, &output, &getter);
        }
    }
    result.volumetric_biomes = *format == 1;
    result.biomes = std::move(output.bytes);
    return !output.failed;
}

}

std::optional<Chunk> capture(std::uintptr_t source, const world::ChunkPosition& position) {
    const auto& layout = offsets::get().ChunkExport;
    const auto& image = Image::current();
    if (!image.matches(layout.ReadSections) || !image.matches(layout.WriteSection) ||
        !image.matches(layout.BiomeStorageEvidence)) {
        return std::nullopt;
    }

    const auto chunk = world::chunk_address(source, position);
    if (chunk == 0) {
        return std::nullopt;
    }
    const auto sections = memory::read<std::array<std::uintptr_t, 2>>(chunk + layout.Sections);
    if (!sections || (*sections)[0] == 0 || (*sections)[1] < (*sections)[0] || layout.SectionStride == 0) {
        return std::nullopt;
    }
    const auto size = (*sections)[1] - (*sections)[0];
    if (size % layout.SectionStride != 0 || size / layout.SectionStride > kMaxSections) {
        return std::nullopt;
    }

    Chunk result{};
    const auto finalized = memory::read<std::uint32_t>(chunk + layout.Finalized);
    if (!finalized || !write_biomes(chunk, result)) {
        return std::nullopt;
    }
    result.finalized = *finalized;
    for (auto section = (*sections)[0]; section < (*sections)[1]; section += layout.SectionStride) {
        const auto layers = memory::read<std::array<std::uintptr_t, 2>>(section + layout.Layers);
        const auto y = memory::read<std::int8_t>(section + layout.SectionY);
        if (!layers || !y) {
            return std::nullopt;
        }
        if ((*layers)[0] == 0) {
            if ((*layers)[1] != 0) {
                return std::nullopt;
            }
            continue;
        }
        BinaryOutput output{kOutputTable.data(), {}};
        write_number(&output, kSectionFormat);
        write_number(&output, static_cast<std::uint8_t>((*layers)[1] != 0 ? 2 : 1));
        write_number(&output, *y);
        for (auto layer : *layers) {
            if (layer != 0 && !write_layer(output, layer)) {
                return std::nullopt;
            }
        }
        result.sections.push_back({*y, std::move(output.bytes)});
    }
    return result;
}

}
