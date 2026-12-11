#pragma once

#include <d3d12.h>

#include <array>
#include <cstdint>
#include <optional>

// the game's render targets as bgfx keeps them: its renderer holds every texture and frame buffer, and computes each
// frame buffer's views from its index, so a view can be traced back to its texture without having seen it made
namespace mammoth::render::scene::bgfx_views {

struct Texture {
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    UINT samples = 1;
    UINT width = 0;
    UINT height = 0;
};

// any thread, fault safe; empty when the handle isn't one of bgfx's frame buffer views or its layout moved
std::optional<Texture> find(D3D12_CPU_DESCRIPTOR_HANDLE handle, bool depth);

// whether the view is one of bgfx's back buffer views rather than a frame buffer's: the classic renderer draws the
// world straight into them
bool is_back_buffer(D3D12_CPU_DESCRIPTOR_HANDLE handle, bool depth);

// the texture behind a frame buffer's depth view: frame buffers that share a depth texture each have their own view
std::optional<std::uint16_t> depth_texture(D3D12_CPU_DESCRIPTOR_HANDLE dsv);

// the matrices bgfx draws a frame buffer's first view with, in the frame the render thread is submitting: row-major,
// row vectors, camera relative
struct Matrices {
    std::array<float, 16> view;
    std::array<float, 16> projection;
    std::array<float, 16> previous_view;
    std::array<float, 16> previous_projection;
};

// render thread, between the game's submit and its Present; empty when the frame buffer has no view this frame
std::optional<Matrices> matrices_for(D3D12_CPU_DESCRIPTOR_HANDLE dsv);

}
