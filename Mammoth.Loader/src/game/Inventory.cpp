#include "game/Inventory.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/String.hpp"

#include <string_view>

namespace mammoth::game::inventory {
namespace {

constexpr std::size_t kMaxName = 96;

// msvc std::map, the root at the head's parent: {left, parent, right, color, isnil, key string, value}
constexpr std::uintptr_t kLeft = 0x0;
constexpr std::uintptr_t kParent = 0x8;
constexpr std::uintptr_t kRight = 0x10;
constexpr std::uintptr_t kIsNil = 0x19;
constexpr std::uintptr_t kKey = 0x20;
constexpr std::uintptr_t kValue = 0x40;
constexpr int kMaxDepth = 48;

// the value of a compound tag's key, a tree of std::string keys
std::uintptr_t find_tag(std::uintptr_t map, std::string_view key) {
    const auto head = memory::read<std::uintptr_t>(map);
    auto node = head && *head != 0 ? memory::read<std::uintptr_t>(*head + kParent) : std::nullopt;
    for (int depth = 0; depth < kMaxDepth && node && *node != 0 && *node != *head; ++depth) {
        if (memory::read<std::uint8_t>(*node + kIsNil).value_or(1) != 0) {
            return 0;
        }
        const std::string name = abi::read_string(*node + kKey, kMaxName);
        if (name == key) {
            return *node + kValue;
        }
        node = memory::read<std::uintptr_t>(*node + (key < name ? kLeft : kRight));
    }
    return 0;
}

// worn items keep how worn they are in their "Damage" tag
int damage_of(std::uintptr_t stack) {
    const auto& layout = offsets::get().ItemStack;
    const auto tag = memory::read<std::uintptr_t>(stack + layout.UserData);
    const std::uintptr_t value = tag && *tag != 0 ? find_tag(*tag + layout.TagMap, "Damage") : 0;
    return value != 0 ? memory::read<std::int32_t>(value + layout.IntTagValue).value_or(0) : 0;
}

}

std::optional<Item> item(std::uintptr_t player, int slot) {
    const auto& inventory = offsets::get().Inventory;
    const auto& layout = offsets::get().ItemStack;
    if (slot < 0 || slot >= kSlots || inventory.PlayerInventory == 0) {
        return std::nullopt;
    }
    const auto owner = memory::read<std::uintptr_t>(player + inventory.PlayerInventory);
    const auto container = owner && *owner != 0 ? memory::read<std::uintptr_t>(*owner + inventory.Container) : std::nullopt;
    const auto vtable = container && *container != 0 ? memory::read<std::uintptr_t>(*container) : std::nullopt;
    const auto get_item = vtable ? memory::read<std::uintptr_t>(*vtable + inventory.GetItem) : std::nullopt;
    if (!get_item || !Image::current().contains_code(*get_item)) {
        return std::nullopt;
    }
    const std::uintptr_t stack = reinterpret_cast<std::uintptr_t (*)(std::uintptr_t, int)>(*get_item)(*container, slot);
    const auto count = stack != 0 ? memory::read<std::uint8_t>(stack + layout.Count) : std::nullopt;
    const auto weak = stack != 0 ? memory::read<std::uintptr_t>(stack + layout.Item) : std::nullopt;
    const auto definition = weak && *weak != 0 ? memory::read<std::uintptr_t>(*weak) : std::nullopt;
    if (!count || *count == 0 || !definition || *definition == 0) {
        return std::nullopt;
    }
    Item found;
    found.name = abi::read_string(*definition + layout.ItemName, kMaxName);
    found.count = *count;
    found.aux = memory::read<std::int16_t>(stack + layout.Aux).value_or(0);
    found.max_damage = memory::read<std::int16_t>(*definition + layout.ItemMaxDamage).value_or(0);
    found.damage = found.max_damage > 0 ? damage_of(stack) : 0;
    found.block = memory::read<std::uintptr_t>(stack + layout.Block).value_or(0) != 0;
    return found;
}

}
