#pragma once

#include <array>
#include <optional>

// the camera the game draws the world with: bobbing, third person, zoom and the sprint fov included
namespace mammoth::render::game_camera {

struct Snapshot {
    // glm, column-major: a camera relative point transforms as d * view * projection, read row by row
    std::array<float, 16> view;
    // opengl style, clip z from -w to w
    std::array<float, 16> projection;
    // the world position everything is drawn relative to
    std::array<float, 3> origin;
};

// any thread, fault safe; empty outside a world or when the camera's layout moved
std::optional<Snapshot> read();

// view * projection, row vectors, with clip z remapped to D3D's 0 to w
std::array<float, 16> d3d_view_projection(const Snapshot& camera);

// the same with the near and far planes moved, in blocks
std::array<float, 16> d3d_view_projection(const Snapshot& camera, float near_plane, float far_plane);

// where the projection's far plane is, in blocks; 0 when it can't tell
float far_plane(const Snapshot& camera);

}
