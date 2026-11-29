#pragma once

#include "php/Sapi.h"

#include <cstddef>

// php's calls on the local player; the ops are LocalPlayer's, Mammoth.API/src/mammoth/player/LocalPlayer.php
namespace mammoth::api::player {

enum class Op : int {
    Address = 0,
    Position = 1,
    SetPosition = 2,
    Motion = 3,
    SetMotion = 4,
    Rotation = 5,
    SetRotation = 6,
    OnGround = 7,
    Jump = 8,
    Sneaking = 9,
    Sprinting = 10,
    HoldSneak = 11,
    HoldSprint = 12,
    Swing = 13,
    Health = 14,
    Hunger = 15,
    GameType = 16,
    Name = 17,
    Attack = 18,
    UseItemOn = 19,
    UseItem = 20,
    PlaceBlock = 21,
    BreakBlock = 22,
    StopBreaking = 23,
    SelectedSlot = 24,
    // mammoth\unsafe: where one of the player's components lives, by type name and size
    Component = 25,
    // the entities within a radius, nearest first, 23 values each: type, runtime id, x, y, z, name tag, address,
    // health, max health, the hitbox's min and max xyz, motion xyz, pitch, yaw, on ground, sneaking, sprinting
    NearbyEntities = 26,
};

// window thread; null on success, otherwise why the call failed
const char* run(int op, const MammothValue* arguments, std::size_t count, const MammothValue** results,
                std::size_t* result_count);

}
