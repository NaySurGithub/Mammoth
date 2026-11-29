#include "game/Hitbox.hpp"

#include "game/Entity.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/Player.hpp"

#include <array>
#include <map>
#include <utility>

namespace mammoth::game::hitbox {
namespace {

constexpr std::uint32_t kShape = entity::type_hash("AABBShapeComponent");
// AABBShapeComponent: {min xyz, max xyz, width, height}
constexpr std::uintptr_t kSize = 24;

struct Override {
    std::uint64_t runtime_id;
    Size size;
    // what the entity had, put back when the override goes
    Size original;
};

// by actor
std::map<std::uintptr_t, Override> single;
// by type, "" for every entity but players
std::map<std::string, Size> by_type;
// the sizes the entities had before a rule touched them, by actor
std::map<std::uintptr_t, std::pair<std::uint64_t, Size>> originals;

std::optional<std::uintptr_t> shape(std::uintptr_t actor) {
    return entity::component(actor, kShape, static_cast<std::size_t>(offsets::get().Components.ShapeSize));
}

std::optional<Size> size_of(std::uintptr_t actor) {
    const auto found = shape(actor);
    const auto dims = found ? memory::read<std::array<float, 2>>(*found + kSize) : std::nullopt;
    return dims ? std::optional<Size>(Size{(*dims)[0], (*dims)[1]}) : std::nullopt;
}

// the size and a box of that size around the entity's feet, so it holds until the next tick rebuilds it
void apply(std::uintptr_t actor, const Size& size) {
    const auto found = shape(actor);
    const auto feet = entity::position(actor);
    if (!found || !feet) {
        return;
    }
    const float half = size.width * 0.5F;
    const std::array<float, 8> box{(*feet)[0] - half, (*feet)[1], (*feet)[2] - half, (*feet)[0] + half,
                                   (*feet)[1] + size.height, (*feet)[2] + half, size.width, size.height};
    memory::write(*found, box);
}

// "" holds for mobs: what has health and isn't a player, so no items, orbs or arrows
const Size* rule_for(std::uintptr_t actor, const std::string& type) {
    if (const auto found = by_type.find(type); found != by_type.end()) {
        return &found->second;
    }
    if (const auto every = by_type.find(""); every != by_type.end() && type != "minecraft:player" &&
        player::health(actor).has_value()) {
        return &every->second;
    }
    return nullptr;
}

}

bool set(std::uintptr_t actor, std::uint64_t runtime_id, std::optional<Size> size) {
    if (entity::runtime_id(actor) != runtime_id) {
        return false;
    }
    if (!size) {
        if (const auto found = single.find(actor); found != single.end()) {
            apply(actor, found->second.original);
            single.erase(found);
        }
        return true;
    }
    const auto own = single.contains(actor) ? std::optional<Size>(single.at(actor).original) : size_of(actor);
    if (!own) {
        return false;
    }
    single[actor] = {runtime_id, *size, *own};
    apply(actor, *size);
    return true;
}

void set_all(const std::string& type, std::optional<Size> size) {
    if (size) {
        by_type[type] = *size;
    } else {
        by_type.erase(type);
    }
}

void reset(std::uintptr_t local_player) {
    by_type.clear();
    update(local_player);
    for (const auto& [actor, override] : single) {
        if (entity::runtime_id(actor) == override.runtime_id) {
            apply(actor, override.original);
        }
    }
    single.clear();
}

void update(std::uintptr_t local_player) {
    if (single.empty() && by_type.empty() && originals.empty()) {
        return;
    }
    for (const std::uintptr_t actor : entity::actors(local_player)) {
        if (actor == local_player) {
            continue;
        }
        const auto runtime_id = entity::runtime_id(actor);
        if (!runtime_id) {
            continue;
        }
        if (const auto found = single.find(actor); found != single.end() && found->second.runtime_id == *runtime_id) {
            apply(actor, found->second.size);
            continue;
        }
        const Size* rule = rule_for(actor, entity::type(actor));
        auto original = originals.find(actor);
        // an actor reused by another entity starts over
        if (original != originals.end() && original->second.first != *runtime_id) {
            originals.erase(original);
            original = originals.end();
        }
        if (rule != nullptr) {
            if (original == originals.end()) {
                if (const auto own = size_of(actor)) {
                    originals.emplace(actor, std::pair{*runtime_id, *own});
                }
            }
            apply(actor, *rule);
        } else if (original != originals.end()) {
            apply(actor, original->second.second);
            originals.erase(original);
        }
    }
}

}
