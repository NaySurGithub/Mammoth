#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// an Actor of the game, read through its entt components; game thread
namespace mammoth::game::entity {

// the game keys component storages by fnv-1a of the component's type name
constexpr std::uint32_t type_hash(std::string_view name) {
    std::uint32_t hash = 2166136261U;
    for (const char character : name) {
        hash = (hash ^ static_cast<std::uint8_t>(character)) * 16777619U;
    }
    return hash;
}

// where the actor's component of that type lives; size is the component's, the stride of its storage
std::optional<std::uintptr_t> component(std::uintptr_t actor, std::uint32_t hash, std::size_t size);

// for tag components, which have no data, only a place in their storage
bool has_component(std::uintptr_t actor, std::uint32_t hash);

// minecraft:zombie, minecraft:player...
std::string type(std::uintptr_t actor);

// the id the server knows the entity by, the one packets carry
std::optional<std::uint64_t> runtime_id(std::uintptr_t actor);

// feet position
std::optional<std::array<float, 3>> position(std::uintptr_t actor);

}
