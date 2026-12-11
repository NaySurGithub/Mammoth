#include "render/scene/Jitter.hpp"

#include "game/Hook.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"

#include <atomic>
#include <cmath>

namespace mammoth::render::scene::jitter {
namespace {

// the game's table: halton bases 2 and 3 from the first index, minus a half, in render pixels
constexpr int kSteps = 16;

safetyhook::MidHook step_hook;
std::atomic<std::uintptr_t> jitter_state{0};

float halton(int index, int base) {
    float fraction = 1.0F;
    float result = 0.0F;
    while (index > 0) {
        fraction /= static_cast<float>(base);
        result += fraction * static_cast<float>(index % base);
        index /= base;
    }
    return result;
}

void on_step(safetyhook::Context& context) {
    jitter_state.store(context.rax, std::memory_order_relaxed);
}

}

bool install() {
    const auto& layout = offsets::get().Jitter;
    return layout.Step.rva != 0 && game::hook::mid_at(step_hook, layout.Step, &on_step);
}

void uninstall() {
    (void)step_hook.disable();
    jitter_state = 0;
}

std::array<float, 16> apply(const std::array<float, 16>& view_projection, std::uint32_t screen_width,
                            std::uint32_t screen_height) {
    const auto& layout = offsets::get().Jitter;
    const std::uintptr_t state = jitter_state.load(std::memory_order_relaxed);
    if (state == 0 || screen_width == 0 || screen_height == 0) {
        return view_projection;
    }
    const auto index = game::memory::read<std::uint32_t>(state + layout.Index);
    const auto scale = game::memory::read<float>(state + layout.Scale);
    // the offsets only shake the camera while the frame is drawn smaller than the screen and upscaled
    if (!index || !scale || !std::isfinite(*scale) || *scale >= 0.999F || *scale <= 0.1F) {
        return view_projection;
    }
    // the builder steps after building a frame, the render thread draws the one built before
    const int step = static_cast<int>((*index + kSteps - 1) % kSteps);
    const float jitter_x = halton(step + 1, 2) - 0.5F;
    const float jitter_y = halton(step + 1, 3) - 0.5F;
    const float width = static_cast<float>(screen_width) * *scale;
    const float height = static_cast<float>(screen_height) * *scale;
    // the game adds x / width to the projection's z column and takes y / height off it: on screen, -x and +y
    const float offset_x = -jitter_x / width;
    const float offset_y = jitter_y / height;
    std::array<float, 16> shaken = view_projection;
    for (int row = 0; row < 4; ++row) {
        shaken[row * 4 + 0] += offset_x * view_projection[row * 4 + 3];
        shaken[row * 4 + 1] += offset_y * view_projection[row * 4 + 3];
    }
    return shaken;
}

}
