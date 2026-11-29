#include "game/PlayerList.hpp"

#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/String.hpp"

namespace mammoth::game::player_list {
namespace {

constexpr std::size_t kMaxEntries = 512;
constexpr std::size_t kMaxName = 64;
// msvc unordered_map: its list after the traits, circular through the head; a node is {next, prev, pair}
constexpr std::uintptr_t kListHead = 0x8;
constexpr std::uintptr_t kNodePair = 0x10;

}

std::vector<std::string> names(std::uintptr_t local_player) {
    const auto& layout = offsets::get().PlayerList;
    std::vector<std::string> found;
    const auto level = layout.Level != 0 ? memory::read<std::uintptr_t>(local_player + layout.Level) : std::nullopt;
    // the level holds its PlayerListManager, which starts with the unordered_map<UUID, PlayerListEntry>
    const auto map = level && *level != 0 && layout.Manager != 0 ? memory::read<std::uintptr_t>(*level + layout.Manager)
                                                                 : std::nullopt;
    const auto head = map && *map != 0 ? memory::read<std::uintptr_t>(*map + kListHead) : std::nullopt;
    auto node = head && *head != 0 ? memory::read<std::uintptr_t>(*head) : std::nullopt;
    while (node && *node != 0 && *node != *head && found.size() < kMaxEntries) {
        std::string name = abi::read_string(*node + kNodePair + layout.EntryName, kMaxName);
        if (!name.empty()) {
            found.push_back(std::move(name));
        }
        node = memory::read<std::uintptr_t>(*node);
    }
    return found;
}

}
