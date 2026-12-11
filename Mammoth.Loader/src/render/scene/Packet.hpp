#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

// what the window thread hands the render thread: one frame of world drawing
namespace mammoth::render::scene {

// the layout of shaders::kSource's VertexIn
struct Vertex {
    std::array<float, 3> position;
    // the normal of a triangle, the other end of a line
    std::array<float, 3> other;
    std::array<float, 2> uv;
    std::uint32_t color;
    // a line: side and thickness in pixels; a billboard: its offset
    std::array<float, 2> param;
    std::uint32_t kind;
};

static_assert(sizeof(Vertex) == 48);

enum class Kind : std::uint32_t {
    Triangle = 0,
    Line = 1,
    ScreenBillboard = 2,
    WorldBillboard = 3,
};

// hidden behind the terrain, seen through it, or past the game's render distance where it only shows sky
enum class Depth : std::uint8_t {
    Occluded = 0,
    XRay = 1,
    Far = 2,
};

// unlit keeps the color as given; lit takes the game's light: face shading in the classic renderer, the deferred
// lighting of vibrant visuals
enum class Shading : std::uint8_t {
    Unlit = 0,
    Lit = 1,
};

struct Material {
    float metalness = 0.0F;
    float emissive = 0.0F;
    float roughness = 1.0F;
    float subsurface = 0.0F;
};

inline constexpr std::array<float, 16> kIdentity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

struct Batch {
    // immediate geometry in the packet's buffers, or a mesh when mesh isn't 0
    std::uint32_t first_index = 0;
    std::uint32_t index_count = 0;
    std::uint32_t mesh = 0;
    std::uint32_t texture = 0;
    Depth depth = Depth::Occluded;
    Shading shading = Shading::Unlit;
    bool translucent = false;
    bool alpha_clip = false;
    bool fog = false;
    Material material;
    std::array<float, 4> tint = {1, 1, 1, 1};
    // row-major, row vectors, relative to the packet origin
    std::array<float, 16> model = kIdentity;
    // squared distance to the camera, to draw translucent batches back to front
    float distance = 0.0F;
};

struct Packet {
    // positions are relative to it, in floats; the render thread offsets them by the camera of its frame
    std::array<double, 3> origin{};
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<Batch> batches;
    // where the far layer fades into the sky, in blocks from the camera; 0 for four times the game's render distance
    float far_fog_end = 0.0F;
    bool has_far = false;
    // a packet nobody replaced for a while is stale: whatever drew it stopped
    std::chrono::steady_clock::time_point finished{};

    [[nodiscard]] bool empty() const {
        return batches.empty();
    }
};

using SharedPacket = std::shared_ptr<const Packet>;

// mesh data for the render thread to upload, in the same vertex layout
struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};

struct TextureData {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // rgba8, rows top to bottom
    std::vector<std::uint8_t> pixels;
};

}
