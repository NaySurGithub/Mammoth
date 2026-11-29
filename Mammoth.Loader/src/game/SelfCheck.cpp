#include "game/SelfCheck.hpp"

#include "Log.hpp"
#include "game/Entity.hpp"
#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/Player.hpp"

#include <array>
#include <cmath>
#include <format>
#include <functional>
#include <mutex>
#include <optional>
#include <utility>

namespace mammoth::game::self_check {
namespace {

// the camera's eye sits by the player, a few blocks off at most in third person
constexpr float kMaxCameraDistance = 8.0F;

bool checked = false;
std::mutex mutex;
std::vector<std::string> failed;

std::optional<std::uintptr_t> pointer(std::optional<std::uintptr_t> base, std::uintptr_t field) {
    return base && *base != 0 && field != 0 ? memory::read<std::uintptr_t>(*base + field) : std::nullopt;
}

// the object's vtable has code in that slot
bool slot_is_code(std::optional<std::uintptr_t> object, std::uintptr_t slot) {
    const auto vtable = object && *object != 0 ? memory::read<std::uintptr_t>(*object) : std::nullopt;
    const auto function = vtable ? memory::read<std::uintptr_t>(*vtable + slot) : std::nullopt;
    return function && Image::current().contains_code(*function);
}

bool camera_by_player(std::uintptr_t player) {
    const auto& layout = offsets::get().Camera;
    const auto client = memory::read<std::uintptr_t>(player + offsets::get().LocalPlayer.Client);
    const auto source = pointer(pointer(client, layout.ClientCamera), layout.Camera);
    const auto origin = source ? memory::read<std::array<float, 3>>(*source + layout.Origin) : std::nullopt;
    const auto feet = entity::position(player);
    if (!origin || !feet) {
        return false;
    }
    float squared = 0.0F;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const float delta = (*origin)[axis] - (*feet)[axis];
        squared += delta * delta;
    }
    return std::isfinite(squared) && squared < kMaxCameraDistance * kMaxCameraDistance;
}

}

void update(std::uintptr_t player) {
    if (std::exchange(checked, true)) {
        return;
    }
    const auto& table = offsets::get();
    const auto client = memory::read<std::uintptr_t>(player + table.LocalPlayer.Client);
    const auto mode = memory::read<std::uintptr_t>(player + table.Player.GameMode);
    const auto inventory = memory::read<std::uintptr_t>(player + table.Inventory.PlayerInventory);
    const auto level = memory::read<std::uintptr_t>(player + table.PlayerList.Level);
    const std::pair<const char*, std::function<bool()>> checks[] = {
        {"the client (cursor, chat, screens)", [&] { return slot_is_code(client, table.ClientInstance.GrabCursor); }},
        {"the game mode (attack, use, place, break)",
         [&] {
             return mode && memory::read<std::uintptr_t>(*mode + table.GameMode.Owner) == player &&
                    slot_is_code(mode, table.GameMode.BuildBlockSlot);
         }},
        {"the player's components (position, motion, rotation)",
         [&] { return player::position(player).has_value() && player::rotation(player).has_value(); }},
        {"health and food", [&] { return player::health(player).value_or(player::Attribute{0, 0}).max > 0; }},
        {"the inventory", [&] { return slot_is_code(pointer(inventory, table.Inventory.Container), table.Inventory.GetItem); }},
        {"the level (aim, player list)", [&] { return slot_is_code(level, table.Level.GetHitResult); }},
        {"the camera (drawing in the world)", [&] { return camera_by_player(player); }},
        {"the arm swing", [&] { return slot_is_code(player, table.Player.Swing); }},
        {"the name tag", [&] { return !player::name(player).empty(); }},
        {"the dimension", [&] { return player::dimension(player).value_or(-1) >= 0; }},
        {"the worn armor",
         [&] {
             constexpr std::uint32_t kEquipment = entity::type_hash("ActorEquipmentComponent");
             const auto equipment = entity::component(player, kEquipment, static_cast<std::size_t>(table.Equipment.Size));
             return slot_is_code(pointer(equipment, table.Equipment.Armor), table.Inventory.GetItem);
         }},
    };
    std::vector<std::string> wrong;
    for (const auto& [name, check] : checks) {
        if (!check()) {
            wrong.emplace_back(name);
            log::warning(std::format("self check: {} looks wrong on this build, its offsets need a look", name));
        }
    }
    if (wrong.empty()) {
        log::info(std::format("self check: every offset holds on {}", table.build));
    }
    std::lock_guard lock(mutex);
    failed = std::move(wrong);
}

std::vector<std::string> failures() {
    std::lock_guard lock(mutex);
    return failed;
}

}
