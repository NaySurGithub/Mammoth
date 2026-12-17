#include "game/SessionPacks.hpp"

#include "Log.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/String.hpp"

#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string_view>
#include <system_error>

namespace mammoth::game::session_packs {
namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMaxPath = 4096;

std::vector<Pack> wanted;
bool dirty = false;
// the game has packs of ours on
bool applied = false;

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

// where the game reads the player's global packs from, resolved by the game itself
std::optional<fs::path> list_file() {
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
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

// gdk builds share packs between users in Users/Shared, older ones keep them next to minecraftpe
std::optional<fs::path> packs_folder(const fs::path& list) {
    const fs::path com_mojang = list.parent_path().parent_path();
    const fs::path users = com_mojang.parent_path().parent_path().parent_path();
    for (const fs::path& folder :
         {users / "Shared" / "games" / "com.mojang" / "resource_packs", com_mojang / "resource_packs"}) {
        std::error_code error;
        if (fs::is_directory(folder, error)) {
            return folder;
        }
    }
    return std::nullopt;
}

void install(const fs::path& folder, const Pack& pack) {
    const fs::path source(std::u8string(reinterpret_cast<const char8_t*>(pack.source.data()), pack.source.size()));
    const fs::path target = folder / ("mammoth-" + pack.uuid);
    std::error_code error;
    const bool known = fs::exists(target, error);
    fs::remove_all(target, error);
    fs::copy(source, target, fs::copy_options::recursive, error);
    if (error) {
        log::warning(std::format("couldn't install the resource pack {}: {}", pack.uuid, error.message()));
        return;
    }
    if (!known) {
        // the game lists the installed packs when it starts
        log::info(std::format("installed the resource pack {}: it shows from the game's next start", pack.uuid));
    }
}

std::string entry(const Pack& pack) {
    return std::format(R"({{"pack_id":"{}","version":[{},{},{}]}})", pack.uuid, pack.version[0], pack.version[1],
                       pack.version[2]);
}

// the player's list with ours first, the top of the stack
std::string compose(std::string_view player, const std::vector<Pack>& packs) {
    const auto trim = [](std::string_view text) {
        const std::size_t first = text.find_first_not_of(" \t\r\n");
        const std::size_t last = text.find_last_not_of(" \t\r\n");
        return first == std::string_view::npos ? std::string_view() : text.substr(first, last - first + 1);
    };
    player = trim(player);
    std::string_view theirs;
    if (player.size() >= 2 && player.front() == '[' && player.back() == ']') {
        theirs = trim(player.substr(1, player.size() - 2));
    }
    std::string list = "[";
    for (const Pack& pack : packs) {
        if (list.size() > 1) {
            list += ',';
        }
        list += entry(pack);
    }
    if (!theirs.empty()) {
        if (list.size() > 1) {
            list += ',';
        }
        list += theirs;
    }
    return list + "]";
}

bool write_file(const fs::path& file, std::string_view text) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    return static_cast<bool>(out);
}

// the game reads its list again with ours in it, then the player's list goes back on disk as it was
bool reload(std::uintptr_t client, const std::vector<Pack>& packs) {
    const offsets::Table& table = offsets::get();
    const offsets::Function& reload_packs = table.MinecraftGame.ReloadGlobalPacks;
    const auto game =
        client != 0 ? memory::read<std::uintptr_t>(client + table.ClientInstance.MinecraftGame) : std::nullopt;
    const auto list = list_file();
    if (!game || *game == 0 || !list || !Image::current().matches(reload_packs)) {
        return false;
    }
    std::error_code error;
    const bool existed = fs::exists(*list, error);
    std::string player;
    if (existed) {
        std::ifstream in(*list, std::ios::binary);
        player.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    if (!write_file(*list, compose(player, packs))) {
        return false;
    }
    // false: as at start, without the screen the settings open after
    reinterpret_cast<void (*)(std::uintptr_t, bool)>(Image::current().resolve(reload_packs.rva))(*game, false);
    if (existed) {
        write_file(*list, player);
    } else {
        fs::remove(*list, error);
    }
    return true;
}

}

void set(std::vector<Pack> packs) {
    wanted = std::move(packs);
    dirty = true;
}

void flush(std::uintptr_t client, bool in_world) {
    if (!dirty || client == 0 || in_world) {
        return;
    }
    dirty = false;
    if (wanted.empty() && !applied) {
        return;
    }
    const auto list = list_file();
    const auto folder = list ? packs_folder(*list) : std::nullopt;
    for (Pack& pack : wanted) {
        if (!pack.source.empty() && folder) {
            install(*folder, pack);
        } else if (!pack.source.empty()) {
            log::warning(std::format("couldn't install the resource pack {}: no resource packs folder", pack.uuid));
        }
        pack.source.clear();
    }
    if (!reload(client, wanted)) {
        log::warning("couldn't turn the plugins' resource packs on: the game's code isn't the expected one");
        return;
    }
    applied = !wanted.empty();
}

void uninstall(std::uintptr_t client, bool in_world) {
    wanted.clear();
    dirty = false;
    if (applied && client != 0 && !in_world && reload(client, {})) {
        applied = false;
    }
}

}
