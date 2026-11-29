#include "game/Inventory.hpp"

#include "game/Entity.hpp"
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

// the stack's "ench" list: a compound per enchantment, its short "id" and "lvl"
std::vector<std::pair<int, int>> enchantments_of(std::uintptr_t stack) {
    constexpr std::size_t kMaxEnchantments = 32;
    const auto& layout = offsets::get().ItemStack;
    std::vector<std::pair<int, int>> found;
    const auto tag = memory::read<std::uintptr_t>(stack + layout.UserData);
    const std::uintptr_t list = tag && *tag != 0 ? find_tag(*tag + layout.TagMap, "ench") : 0;
    const auto begin = list != 0 ? memory::read<std::uintptr_t>(list + layout.ListTagItems) : std::nullopt;
    const auto end = list != 0 ? memory::read<std::uintptr_t>(list + layout.ListTagItems + sizeof(std::uintptr_t))
                               : std::nullopt;
    if (!begin || !end || *end < *begin) {
        return found;
    }
    for (std::uintptr_t at = *begin; at < *end && found.size() < kMaxEnchantments; at += sizeof(std::uintptr_t)) {
        const auto compound = memory::read<std::uintptr_t>(at);
        if (!compound || *compound == 0) {
            continue;
        }
        const std::uintptr_t id = find_tag(*compound + layout.TagMap, "id");
        const std::uintptr_t level = find_tag(*compound + layout.TagMap, "lvl");
        if (id != 0 && level != 0) {
            found.emplace_back(memory::read<std::int16_t>(id + layout.ShortTagValue).value_or(0),
                               memory::read<std::int16_t>(level + layout.ShortTagValue).value_or(0));
        }
    }
    return found;
}

}

std::optional<Item> item(std::uintptr_t player, int slot) {
    const auto& inventory = offsets::get().Inventory;
    if (slot < 0 || slot >= kSlots || inventory.PlayerInventory == 0) {
        return std::nullopt;
    }
    const auto owner = memory::read<std::uintptr_t>(player + inventory.PlayerInventory);
    const auto container = owner && *owner != 0 ? memory::read<std::uintptr_t>(*owner + inventory.Container) : std::nullopt;
    return container ? item_in(*container, slot) : std::nullopt;
}

std::optional<Item> armor(std::uintptr_t player, int slot) {
    constexpr std::uint32_t kEquipment = entity::type_hash("ActorEquipmentComponent");
    const auto& layout = offsets::get().Equipment;
    const auto equipment = entity::component(player, kEquipment, static_cast<std::size_t>(layout.Size));
    const auto container = equipment ? memory::read<std::uintptr_t>(*equipment + layout.Armor) : std::nullopt;
    return container && slot >= 0 && slot < kArmorSlots ? item_in(*container, slot) : std::nullopt;
}

std::optional<Item> item_in(std::uintptr_t container, int slot) {
    const auto& inventory = offsets::get().Inventory;
    const auto vtable = container != 0 ? memory::read<std::uintptr_t>(container) : std::nullopt;
    const auto get_item = vtable ? memory::read<std::uintptr_t>(*vtable + inventory.GetItem) : std::nullopt;
    if (!get_item || !Image::current().contains_code(*get_item)) {
        return std::nullopt;
    }
    const std::uintptr_t stack = reinterpret_cast<std::uintptr_t (*)(std::uintptr_t, int)>(*get_item)(container, slot);
    return item_at(stack);
}

std::optional<Item> item_at(std::uintptr_t stack) {
    const auto& layout = offsets::get().ItemStack;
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
    found.enchantments = enchantments_of(stack);
    return found;
}

void select(std::uintptr_t player, int slot) {
    constexpr int kHotbar = 9;
    const offsets::Function& function = offsets::get().PlayerInventory.SelectSlot;
    const auto owner = memory::read<std::uintptr_t>(player + offsets::get().Inventory.PlayerInventory);
    const auto client = memory::read<std::uintptr_t>(player + offsets::get().LocalPlayer.Client);
    const auto vtable = client && *client != 0 ? memory::read<std::uintptr_t>(*client) : std::nullopt;
    const auto sync = vtable ? memory::read<std::uintptr_t>(*vtable + offsets::get().ClientInstance.SyncSelectedSlot)
                             : std::nullopt;
    if (slot < 0 || slot >= kHotbar || !owner || *owner == 0 || !sync || !Image::current().contains_code(*sync) ||
        !Image::current().matches(function)) {
        return;
    }
    reinterpret_cast<void (*)(std::uintptr_t, int, int)>(Image::current().resolve(function.rva))(*owner, slot, 0);
    // the scroll handler tells the server through the client, the inventory alone keeps it local
    reinterpret_cast<void (*)(std::uintptr_t, int)>(*sync)(*client, 0);
}

void drop(std::uintptr_t player) {
    const offsets::Function& function = offsets::get().ClientInstance.DropSelectedItem;
    const auto client = memory::read<std::uintptr_t>(player + offsets::get().LocalPlayer.Client);
    if (client && *client != 0 && Image::current().matches(function)) {
        reinterpret_cast<void (*)(std::uintptr_t)>(Image::current().resolve(function.rva))(*client);
    }
}

}
