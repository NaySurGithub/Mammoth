#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

// an Actor of the game, read through its entt components; game thread
namespace mammoth::game::entity {

// minecraft:zombie, minecraft:player...
std::string type(std::uintptr_t actor);

// the id the server knows the entity by, the one packets carry
std::optional<std::uint64_t> runtime_id(std::uintptr_t actor);

// feet position
std::optional<std::array<float, 3>> position(std::uintptr_t actor);

}
