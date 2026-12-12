#include "game/GameFolder.hpp"

#include "game/Image.hpp"
#include "game/Offsets.hpp"
#include "game/abi/String.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace mammoth::game::game_folder {
namespace {

constexpr std::size_t kMaxPath = 4096;

// a std::string the game wrote: copied, then its buffer freed by the game's own allocator
std::string take_game_string(std::byte* raw) {
    std::string text = abi::read_string(reinterpret_cast<std::uintptr_t>(raw), kMaxPath);
    const auto capacity = *reinterpret_cast<std::size_t*>(raw + 24);
    if (capacity < 16) {
        return text;
    }
    auto* buffer = *reinterpret_cast<std::byte**>(raw);
    // msvc's big allocations keep their real start just before the aligned buffer
    if (capacity + 1 >= 0x1000) {
        buffer = *reinterpret_cast<std::byte**>(buffer - 8);
    }
    reinterpret_cast<void (*)(void*)>(Image::current().resolve(offsets::get().Allocator.Delete.rva))(buffer);
    return text;
}

}

std::optional<std::filesystem::path> global_packs_list() {
    const offsets::Function& path_of = offsets::get().GlobalResourcePacks.Path;
    if (!Image::current().matches(path_of) || offsets::get().Allocator.Delete.rva == 0) {
        return std::nullopt;
    }
    alignas(16) std::byte raw[32] = {};
    reinterpret_cast<void (*)(void*)>(Image::current().resolve(path_of.rva))(raw);
    const std::string text = take_game_string(raw);
    if (text.empty()) {
        return std::nullopt;
    }
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

std::optional<std::filesystem::path> settings() {
    const auto list = global_packs_list();
    return list ? std::optional(list->parent_path()) : std::nullopt;
}

}
