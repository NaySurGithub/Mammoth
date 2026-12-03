#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mammoth::render::camera {

enum class Ease : std::int64_t {
    Linear,
    Smooth,
    In,
    Out
};

struct Shot {
    std::array<float, 3> eye;
    float pitch;
    float yaw;
    float fov;
    float seconds;
    Ease ease;
};

constexpr std::size_t kMaxShots = 256;

void install();
bool uninstall();

bool play(std::uintptr_t player, std::vector<Shot> shots);
bool active();
void clear();

}
