#pragma once

#include "php/Sapi.h"
#include "render/scene/Packet.hpp"

#include <cstddef>

// drawing in the world with depth: php builds a packet on the window thread during a RenderEvent, the render thread
// draws the last finished one inside the game's own frame, see GameFrame
namespace mammoth::render::scene {

// window thread, around the overlay frame plugins draw in
void begin_frame();
void end_frame();

// any thread: the last finished packet, null before the first
SharedPacket latest();

// mammoth\native\scene: null on success, otherwise the error to throw; window thread
const char* run(int op, const MammothValue* arguments, std::size_t count, const MammothValue** results,
                std::size_t* result_count);

// window thread: frees every mesh and texture plugins made, when Mammoth reloads
void reset();

}
