#pragma once

#include <cstdint>
#include <optional>
#include <string>

// entities' hitboxes, sized by plugins: the client hits and picks with the bigger box, the server keeps its own.
// the game rebuilds a box from its size every tick, so the sizes are written again every update
namespace mammoth::game::hitbox {

struct Size {
    float width;
    float height;
};

// one entity, by its actor and the runtime id that proves it is still the same; nullopt gives back its own
bool set(std::uintptr_t actor, std::uint64_t runtime_id, std::optional<Size> size);

// every entity of the type, or every mob when the type is empty: what has health and isn't a player; nullopt gives
// back their own
void set_all(const std::string& type, std::optional<Size> size);

// every entity back to its own size
void reset(std::uintptr_t local_player);

// the player's update: the sizes asked for, on every entity around
void update(std::uintptr_t local_player);

}
