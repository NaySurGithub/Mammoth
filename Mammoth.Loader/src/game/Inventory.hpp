#pragma once

#include <cstdint>
#include <optional>
#include <string>

// the local player's inventory: 9 hotbar slots, then the 27 above; window thread
namespace mammoth::game::inventory {

inline constexpr int kSlots = 36;

struct Item {
    // the item's identifier, minecraft:diamond_sword
    std::string name;
    int count = 0;
    int aux = 0;
    int damage = 0;
    // 0 for an item that doesn't wear out
    int max_damage = 0;
    bool block = false;
};

// nullopt for an empty slot or one the client couldn't read
std::optional<Item> item(std::uintptr_t player, int slot);

}
