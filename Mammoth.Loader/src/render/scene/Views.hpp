#pragma once

#include <d3d12.h>

#include <optional>

// what the game's render target and depth views point at: a pipeline must match their formats and sample count
namespace mammoth::render::scene::views {

struct View {
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    UINT samples = 1;
    UINT width = 0;
    UINT height = 0;
};

// render thread: views made from now on are seen as they are made, older ones are read from bgfx's own tables
bool attach(ID3D12Device* device);
void detach();

// any thread
std::optional<View> resolve(D3D12_CPU_DESCRIPTOR_HANDLE handle, bool depth);
UINT rtv_step();

// render thread: the color target bgfx's back buffer views draw to, seen as the game switches it to drawing; it is
// multisampled when the game's anti-aliasing is on, and resolved into the swap chain at the end of the frame
void set_back_buffer(DXGI_FORMAT format, UINT samples, UINT width, UINT height);

// render thread, between frames: what was read from bgfx is read again, a changed graphics mode remakes its targets
void new_frame();

// render thread, at Present: the swap chain's size, which the world's targets share
void set_screen(UINT width, UINT height);
UINT screen_width();
UINT screen_height();

}
