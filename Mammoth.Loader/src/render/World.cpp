#include "render/World.hpp"

#include "game/Client.hpp"
#include "game/Entity.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>

namespace mammoth::render::world {
namespace {

namespace memory = game::memory;

constexpr std::uint32_t kRenderPosition = game::entity::type_hash("RenderPositionComponent");
constexpr std::size_t kRenderPositionSize = 12;
// a render position this far from the tick position is stale, a respawn or a teleport
constexpr float kMaxRenderOffset = 4.0F;
// a point closer to the camera plane than this is behind it, or too close to draw
constexpr float kNear = 0.05F;

// a point relative to the camera origin maps to X = x . d + x[3], the same for Y and W; the screen is
// center + (X, -Y) / W
struct Camera {
    int frame = -1;
    bool valid = false;
    std::array<float, 3> origin{};
    std::array<float, 4> x{};
    std::array<float, 4> y{};
    std::array<float, 4> w{};
    ImVec2 center{};
};

struct Clip {
    float x;
    float y;
    float w;
};

Camera camera;

bool finite(const float* values, std::size_t count) {
    return std::all_of(values, values + count, [](float value) {
        return std::isfinite(value) && std::abs(value) < 1.0e5F;
    });
}

std::optional<std::uintptr_t> pointer(std::optional<std::uintptr_t> base, std::uintptr_t field) {
    return base && *base != 0 && field != 0 ? memory::read<std::uintptr_t>(*base + field) : std::nullopt;
}

// the frame's view and projection, so bobbing, third person, zoom and the sprint fov all line up
bool build(Camera& out) {
    const auto& layout = offsets::get().Camera;
    const std::uintptr_t player = game::client::in_world() ? game::client::local_player() : 0;
    const auto client = player != 0 ? memory::read<std::uintptr_t>(player + offsets::get().LocalPlayer.Client)
                                     : std::nullopt;
    const auto matrices = pointer(pointer(client, layout.ClientMatrices), layout.Matrices);
    const auto source = pointer(pointer(client, layout.ClientCamera), layout.Camera);
    const auto view = matrices ? memory::read<std::array<float, 16>>(*matrices + layout.View) : std::nullopt;
    auto projection = matrices ? memory::read<std::array<float, 16>>(*matrices + layout.Projection) : std::nullopt;
    const auto origin = source ? memory::read<std::array<float, 3>>(*source + layout.Origin) : std::nullopt;
    if (!view || !projection || !origin || !finite(view->data(), 16) || !finite(projection->data(), 16) ||
        !finite(origin->data(), 3)) {
        return false;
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
    // glm keeps matrices column-major: taken row by row, a point transforms as d * view * projection
    std::array<float, 16> combined{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float sum = 0.0F;
            for (int k = 0; k < 4; ++k) {
                sum += (*view)[row * 4 + k] * (*projection)[k * 4 + column];
            }
            combined[row * 4 + column] = sum;
        }
    }
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    for (int row = 0; row < 4; ++row) {
        out.x[row] = combined[row * 4 + 0] * display.x * 0.5F;
        out.y[row] = combined[row * 4 + 1] * display.y * 0.5F;
        out.w[row] = combined[row * 4 + 3];
    }
    out.origin = *origin;
    out.center = ImVec2(display.x * 0.5F, display.y * 0.5F);
    return true;
}

// once a frame, every draw of the frame shares it
bool ready() {
    if (camera.frame != ImGui::GetFrameCount()) {
        camera.frame = ImGui::GetFrameCount();
        camera.valid = build(camera);
    }
    return camera.valid;
}

Clip clip(const std::array<float, 3>& point) {
    const float dx = point[0] - camera.origin[0];
    const float dy = point[1] - camera.origin[1];
    const float dz = point[2] - camera.origin[2];
    return {camera.x[0] * dx + camera.x[1] * dy + camera.x[2] * dz + camera.x[3],
            camera.y[0] * dx + camera.y[1] * dy + camera.y[2] * dz + camera.y[3],
            camera.w[0] * dx + camera.w[1] * dy + camera.w[2] * dz + camera.w[3]};
}

ImVec2 screen(const Clip& point) {
    return {camera.center.x + point.x / point.w, camera.center.y - point.y / point.w};
}

std::array<float, 3> point(imgui_bridge::Reader& in) {
    const float x = in.number();
    const float y = in.number();
    const float z = in.number();
    return {x, y, z};
}

// corner index bits: 1 the high x, 2 the high y, 4 the high z
bool corners(const std::array<float, 3>& low, const std::array<float, 3>& high, std::array<ImVec2, 8>& out) {
    for (int index = 0; index < 8; ++index) {
        const Clip projected = clip({index & 1 ? high[0] : low[0], index & 2 ? high[1] : low[1],
                                     index & 4 ? high[2] : low[2]});
        // a corner behind the camera can't make a convex face: the box waits for the next frame
        if (projected.w < kNear) {
            return false;
        }
        out[index] = screen(projected);
    }
    return true;
}

void outline(ImDrawList* draw, const std::array<float, 3>& low, const std::array<float, 3>& high, ImU32 color,
             float thickness) {
    static constexpr int kEdges[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7},
                                          {7, 6}, {6, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    std::array<ImVec2, 8> at{};
    if (!corners(low, high, at)) {
        return;
    }
    for (const auto& edge : kEdges) {
        draw->AddLine(at[edge[0]], at[edge[1]], color, thickness);
    }
}

void filled(ImDrawList* draw, const std::array<float, 3>& low, const std::array<float, 3>& high, ImU32 color) {
    static constexpr int kFaces[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1},
                                         {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
    std::array<ImVec2, 8> at{};
    if (!corners(low, high, at)) {
        return;
    }
    // back faces wind the other way, and the anti-aliased fringe only suits one winding
    const ImDrawListFlags flags = draw->Flags;
    draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    for (const auto& face : kFaces) {
        draw->AddQuadFilled(at[face[0]], at[face[1]], at[face[2]], at[face[3]], color);
    }
    draw->Flags = flags;
}

void line(ImDrawList* draw, const std::array<float, 3>& from, const std::array<float, 3>& to, ImU32 color,
          float thickness) {
    Clip a = clip(from);
    Clip b = clip(to);
    if (a.w < kNear && b.w < kNear) {
        return;
    }
    // the end behind the camera is cut at the near plane, in clip space so the line stays straight
    if (a.w < kNear || b.w < kNear) {
        Clip& behind = a.w < kNear ? a : b;
        const Clip& front = a.w < kNear ? b : a;
        const float t = (kNear - front.w) / (behind.w - front.w);
        behind = {front.x + (behind.x - front.x) * t, front.y + (behind.y - front.y) * t, kNear};
    }
    draw->AddLine(screen(a), screen(b), color, thickness);
}

// the hitbox where the frame draws the actor, between two ticks, rather than where its last tick left it
bool drawn_bounds(std::uintptr_t actor, std::array<float, 3>& low, std::array<float, 3>& high) {
    const auto box = game::entity::bounds(actor);
    if (!box) {
        return false;
    }
    low = {(*box)[0], (*box)[1], (*box)[2]};
    high = {(*box)[3], (*box)[4], (*box)[5]};
    const auto drawn = game::entity::component(actor, kRenderPosition, kRenderPositionSize);
    const auto rendered = drawn ? memory::read<std::array<float, 3>>(*drawn) : std::nullopt;
    const auto ticked = game::entity::position(actor);
    if (!rendered || !ticked) {
        return true;
    }
    // the render position is the actor's origin, a player's eyes: the feet keep the box's bottom
    const auto state = game::entity::component(actor, game::entity::type_hash("StateVectorComponent"),
                                               static_cast<std::size_t>(offsets::get().Components.StateVectorSize));
    const auto origin = state ? memory::read<std::array<float, 3>>(*state) : std::nullopt;
    if (!origin) {
        return true;
    }
    std::array<float, 3> offset{};
    float squared = 0.0F;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        offset[axis] = (*rendered)[axis] - (*origin)[axis];
        squared += offset[axis] * offset[axis];
    }
    if (!std::isfinite(squared) || squared > kMaxRenderOffset * kMaxRenderOffset) {
        return true;
    }
    for (std::size_t axis = 0; axis < 3; ++axis) {
        low[axis] += offset[axis];
        high[axis] += offset[axis];
    }
    return true;
}

}

bool owns(int op) {
    return op >= static_cast<int>(Op::Project) && op <= static_cast<int>(Op::EntityBox);
}

bool call(int op, imgui_bridge::Reader& in, imgui_bridge::Writer& out) {
    switch (static_cast<Op>(op)) {
    case Op::Project: {
        const auto at = point(in);
        const Clip projected = ready() ? clip(at) : Clip{0, 0, 0};
        if (projected.w < kNear) {
            out.nullable_boolean(nullptr);
            return true;
        }
        out.vec2(screen(projected));
        return true;
    }
    case Op::Line: {
        ImDrawList* draw = imgui_bridge::draw_list(in.integer());
        const auto from = point(in);
        const auto to = point(in);
        const auto color = static_cast<ImU32>(in.integer());
        const float thickness = in.number();
        if (ready()) {
            line(draw, from, to, color, thickness);
        }
        return true;
    }
    case Op::Box:
    case Op::FilledBox: {
        ImDrawList* draw = imgui_bridge::draw_list(in.integer());
        const auto low = point(in);
        const auto high = point(in);
        const auto color = static_cast<ImU32>(in.integer());
        const float thickness = static_cast<Op>(op) == Op::Box ? in.number() : 0.0F;
        if (!ready()) {
            return true;
        }
        if (static_cast<Op>(op) == Op::Box) {
            outline(draw, low, high, color, thickness);
        } else {
            filled(draw, low, high, color);
        }
        return true;
    }
    case Op::Text: {
        ImDrawList* draw = imgui_bridge::draw_list(in.integer());
        const auto at = point(in);
        const std::string text = in.string();
        const auto color = static_cast<ImU32>(in.integer());
        const Clip projected = ready() ? clip(at) : Clip{0, 0, 0};
        if (projected.w >= kNear) {
            const ImVec2 size = ImGui::CalcTextSize(text.c_str());
            const ImVec2 center = screen(projected);
            draw->AddText(ImVec2(center.x - size.x * 0.5F, center.y - size.y), color, text.c_str());
        }
        return true;
    }
    case Op::EntityBox: {
        ImDrawList* draw = imgui_bridge::draw_list(in.integer());
        const auto actor = static_cast<std::uintptr_t>(in.integer());
        const auto runtime_id = static_cast<std::uint64_t>(in.integer());
        const auto color = static_cast<ImU32>(in.integer());
        const float thickness = in.number();
        const bool fill = in.boolean();
        std::array<float, 3> low{};
        std::array<float, 3> high{};
        // the actor of an old snapshot may be gone, or another entity now
        const bool same = game::entity::runtime_id(actor) == runtime_id;
        out.boolean(same && ready() && drawn_bounds(actor, low, high));
        if (same && camera.valid) {
            if (fill) {
                filled(draw, low, high, color);
            } else {
                outline(draw, low, high, color, thickness);
            }
        }
        return true;
    }
    }
    return false;
}

}
