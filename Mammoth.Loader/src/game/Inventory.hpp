#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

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
    // {id, level}, in the order the item lists them
    std::vector<std::pair<int, int>> enchantments;
};

// nullopt for an empty slot or one the client couldn't read
std::optional<Item> item(std::uintptr_t player, int slot);

// the player's update: holds another hotbar slot and tells the server, like scrolling to it
void select(std::uintptr_t player, int slot);

// the player's update: drops one of the held stack, like the drop key
void drop(std::uintptr_t player);

}
