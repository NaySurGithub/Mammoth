#include "render/GameCamera.hpp"

#include "game/Client.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mammoth::render::game_camera {
namespace {

namespace memory = game::memory;

bool finite(const float* values, std::size_t count) {
    return std::all_of(values, values + count, [](float value) {
        return std::isfinite(value) && std::abs(value) < 1.0e5F;
    });
}

std::optional<std::uintptr_t> pointer(std::optional<std::uintptr_t> base, std::uintptr_t field) {
    return base && *base != 0 && field != 0 ? memory::read<std::uintptr_t>(*base + field) : std::nullopt;
}

}

std::optional<Snapshot> read() {
    const auto& layout = offsets::get().Camera;
    const std::uintptr_t player = game::client::in_world() ? game::client::local_player() : 0;
    const auto client =
        player != 0 ? memory::read<std::uintptr_t>(player + offsets::get().LocalPlayer.Client) : std::nullopt;
    const auto matrices = pointer(pointer(client, layout.ClientMatrices), layout.Matrices);
    const auto source = pointer(pointer(client, layout.ClientCamera), layout.Camera);
    const auto view = matrices ? memory::read<std::array<float, 16>>(*matrices + layout.View) : std::nullopt;
    auto projection = matrices ? memory::read<std::array<float, 16>>(*matrices + layout.Projection) : std::nullopt;
    const auto origin = source ? memory::read<std::array<float, 3>>(*source + layout.Origin) : std::nullopt;
    if (!view || !projection || !origin || !finite(view->data(), 16) || !finite(projection->data(), 16) ||
        !finite(origin->data(), 3)) {
        return std::nullopt;
    }
    // the live projection carries this frame's fov; only its x and y scale, and only while the aspect agrees
    const auto live = source && layout.LiveProjection != 0
        ? memory::read<std::array<float, 16>>(*source + layout.LiveProjection)
        : std::nullopt;
    if (live && (*live)[0] > 0.01F && (*live)[5] > 0.01F && (*live)[0] < 1000.0F && (*live)[5] < 1000.0F &&
        (*projection)[0] > 0.01F && (*projection)[5] > 0.01F) {
        const float ratio = (*live)[5] / (*live)[0];
        if (std::abs((*projection)[5] / (*projection)[0] - ratio) < ratio * 0.01F) {
            (*projection)[0] = (*live)[0];
            (*projection)[5] = (*live)[5];
        }
    }
    return Snapshot{*view, *projection, *origin};
}

std::array<float, 16> d3d_view_projection(const Snapshot& camera, float near_plane, float far_plane) {
    Snapshot moved = camera;
    // glm's perspective keeps the depth terms in column 2 row 2 and column 3 row 2
    moved.projection[10] = -(far_plane + near_plane) / (far_plane - near_plane);
    moved.projection[14] = -2.0F * far_plane * near_plane / (far_plane - near_plane);
    return d3d_view_projection(moved);
}

float far_plane(const Snapshot& camera) {
    const float a = camera.projection[10];
    const float b = camera.projection[14];
    // -(f + n) / (f - n) and -2fn / (f - n): their ratio past a + 1 is f
    const float distance = std::abs(a + 1.0F) > 1e-6F ? b / (a + 1.0F) : 0.0F;
    return std::isfinite(distance) && distance > 0.0F ? distance : 0.0F;
}

std::array<float, 16> d3d_view_projection(const Snapshot& camera) {
    std::array<float, 16> combined{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float sum = 0.0F;
            for (int k = 0; k < 4; ++k) {
                sum += camera.view[row * 4 + k] * camera.projection[k * 4 + column];
            }
            combined[row * 4 + column] = sum;
        }
    }
    // z' = (z + w) / 2, so near lands on 0 and far on 1 like the game's own depth
    for (int row = 0; row < 4; ++row) {
        combined[row * 4 + 2] = 0.5F * (combined[row * 4 + 2] + combined[row * 4 + 3]);
    }
    return combined;
}

}
