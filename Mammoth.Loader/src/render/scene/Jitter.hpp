#pragma once

#include <array>
#include <cstdint>

// vibrant visuals with an upscaler shakes its camera by a sub-pixel offset every frame, which the upscaler then
// averages: geometry drawn into its G-buffer has to shake the same way, or it shimmers
namespace mammoth::render::scene::jitter {

// game thread hook on the frame builder, where it steps through its offsets
bool install();
void uninstall();

// render thread: the view projection shaken like the frame being drawn, untouched without an upscaler
std::array<float, 16> apply(const std::array<float, 16>& view_projection, std::uint32_t screen_width,
                            std::uint32_t screen_height);

}
