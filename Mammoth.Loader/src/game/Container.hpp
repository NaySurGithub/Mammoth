#pragma once

#include "game/Inventory.hpp"
#include "game/World.hpp"

#include <optional>
#include <string>
#include <vector>

// the container screen open over the world, a chest, a furnace or the inventory: read and clicked on the game's tick
// of that screen, the only place it expects clicks
namespace mammoth::game::container {

// only if the screen's code matches this build
void install();
void uninstall();

// any thread: a container screen ticked lately
[[nodiscard]] bool open();

// the block the screen belongs to; nullopt for the inventory and entity containers like minecarts
std::optional<world::BlockPosition> block();

// a collection's slots as the last tick saw them, like container_items or inventory_items; empty when the screen
// has no such collection
std::vector<std::optional<inventory::Item>> items(const std::string& collection);

// the collections the screen had last tick
std::vector<std::string> collections();

// on the screen's next tick
void shift_click(std::string collection, int slot);
void swap(std::string from, int from_slot, std::string to, int to_slot);
void drop(std::string collection, int slot, bool whole_stack);

// window thread: closes it like the escape key
void close();

}
