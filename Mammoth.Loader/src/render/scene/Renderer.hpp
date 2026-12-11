#pragma once

#include "render/scene/Packet.hpp"

#include <d3d12.h>

#include <array>
#include <cstdint>

// the scene's D3D12 side: pipelines, buffers, meshes and textures, recorded into command lists of its own that the
// game's queue runs between two of its passes; render thread only, apart from what says otherwise
namespace mammoth::render::scene::renderer {

// where a pass draws: the game's own views, so nothing is copied
struct Targets {
    UINT rtv_count = 0;
    std::array<D3D12_CPU_DESCRIPTOR_HANDLE, 8> rtv{};
    std::array<DXGI_FORMAT, 8> rtv_format{};
    D3D12_CPU_DESCRIPTOR_HANDLE dsv{};
    DXGI_FORMAT dsv_format = DXGI_FORMAT_UNKNOWN;
    UINT samples = 1;
    UINT width = 0;
    UINT height = 0;
};

// the camera of the frame being drawn
struct View {
    // row-major, row vectors, camera relative world to D3D clip space
    std::array<float, 16> view_projection{};
    std::array<float, 16> stable_view_projection{};
    std::array<float, 16> previous_view_projection{};
    // the same camera with a far plane past the game's, for terrain beyond its render distance
    std::array<float, 16> far_view_projection{};
    // where the game's own far plane is, in blocks
    float game_far = 0.0F;
    std::array<double, 3> origin{};
    std::array<double, 3> previous_origin{};
    std::array<float, 3> right{};
    std::array<float, 3> up{};
    float fog_start = 0.0F;
    float fog_end = 0.0F;
    float sky_light = 1.0F;
};

enum class Pass : std::uint8_t {
    // into the color the game sees: everything in the classic renderer, unlit and see-through in vibrant visuals
    Forward,
    // into vibrant visuals' G-buffer, lit by the game afterwards
    GBuffer,
};

bool init(ID3D12Device* device);
// waits for its work on the gpu, then frees everything
void shutdown();
[[nodiscard]] bool ready();

// whether a batch belongs in that pass of a frame drawn by vibrant visuals or not
[[nodiscard]] bool wants(Pass pass, const Batch& batch, bool deferred);

// records the packet's batches the filter keeps; null when there was nothing to draw
ID3D12CommandList* record(Pass pass, const Targets& targets, const View& view, const Packet& packet, bool deferred);

// the packet's far batches: drawn with a far plane of their own into an offscreen target, faded into the sky's color,
// then laid only where the game left the sky
ID3D12CommandList* record_far(const Targets& targets, const View& view, const Packet& packet, bool deferred);

// after the game's queue took the lists recorded since the last call
void submitted(ID3D12CommandQueue* queue);

// any thread: queued for the render thread, which uploads on its next record
void create_mesh(std::uint32_t id, MeshData data);
void destroy_mesh(std::uint32_t id);
void create_texture(std::uint32_t id, TextureData data);
void destroy_texture(std::uint32_t id);

}
