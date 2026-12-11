#pragma once

#include "php/Sapi.h"
#include "render/ImGuiBridge.hpp"

#include <imgui.h>

#include <array>
#include <cstdint>

// drawing in the world: points projected through the game's own camera, drawn with ImGui; window thread, in a frame
namespace mammoth::render::world {

// the ops past the generated ImGui ones, Mammoth.API/src/mammoth/render/World.php
enum class Op : int {
    Project = 10000,
    Line = 10001,
    Box = 10002,
    FilledBox = 10003,
    Text = 10004,
    EntityBox = 10005,
};

[[nodiscard]] bool owns(int op);

// false when the camera can't be read: outside a world, or its layout moved
bool call(int op, imgui_bridge::Reader& in, imgui_bridge::Writer& out);

// the hitbox where this frame draws the actor, between two ticks; false when the actor is gone or another entity now
bool entity_bounds(std::uintptr_t actor, std::uint64_t runtime_id, std::array<float, 3>& low,
                   std::array<float, 3>& high);
}
