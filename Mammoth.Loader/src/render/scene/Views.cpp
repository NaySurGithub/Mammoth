#include "render/scene/Views.hpp"

#include "render/MethodHook.hpp"
#include "render/scene/BgfxViews.hpp"

#include <atomic>
#include <mutex>
#include <unordered_map>

namespace mammoth::render::scene::views {
namespace {

// ID3D12Device vtable indices
constexpr std::size_t kCreateRenderTargetView = 20;
constexpr std::size_t kCreateDepthStencilView = 21;

MethodHook rtv_hook;
MethodHook dsv_hook;
std::mutex mutex;
std::unordered_map<SIZE_T, View> seen;
// read from bgfx's tables this frame
std::unordered_map<SIZE_T, View> read_this_frame;
std::atomic<UINT> step{0};
std::mutex back_buffer_mutex;
std::optional<View> back_buffer;
std::atomic<UINT> width{0};
std::atomic<UINT> height{0};

// a depth texture made typeless so it can also be sampled: the view the game makes from it
DXGI_FORMAT depth_format(DXGI_FORMAT format) {
    switch (format) {
    case DXGI_FORMAT_R24G8_TYPELESS:
    case DXGI_FORMAT_R24_UNORM_X8_TYPELESS:
        return DXGI_FORMAT_D24_UNORM_S8_UINT;
    case DXGI_FORMAT_R32_TYPELESS:
    case DXGI_FORMAT_R32_FLOAT:
        return DXGI_FORMAT_D32_FLOAT;
    case DXGI_FORMAT_R32G8X24_TYPELESS:
    case DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS:
        return DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
    case DXGI_FORMAT_R16_TYPELESS:
    case DXGI_FORMAT_R16_UNORM:
        return DXGI_FORMAT_D16_UNORM;
    default:
        return format;
    }
}

View describe(ID3D12Resource* resource, DXGI_FORMAT view_format, bool depth) {
    const D3D12_RESOURCE_DESC desc = resource->GetDesc();
    View view;
    view.format = view_format != DXGI_FORMAT_UNKNOWN ? view_format : desc.Format;
    if (depth) {
        view.format = depth_format(view.format);
    }
    view.samples = desc.SampleDesc.Count;
    view.width = static_cast<UINT>(desc.Width);
    view.height = desc.Height;
    return view;
}

void STDMETHODCALLTYPE on_rtv(ID3D12Device* device, ID3D12Resource* resource, const D3D12_RENDER_TARGET_VIEW_DESC* desc,
                              D3D12_CPU_DESCRIPTOR_HANDLE handle) {
    if (resource != nullptr) {
        const View view = describe(resource, desc != nullptr ? desc->Format : DXGI_FORMAT_UNKNOWN, false);
        std::lock_guard lock(mutex);
        seen[handle.ptr] = view;
    }
    rtv_hook.call<void>(device, resource, desc, handle);
}

void STDMETHODCALLTYPE on_dsv(ID3D12Device* device, ID3D12Resource* resource, const D3D12_DEPTH_STENCIL_VIEW_DESC* desc,
                              D3D12_CPU_DESCRIPTOR_HANDLE handle) {
    if (resource != nullptr) {
        const View view = describe(resource, desc != nullptr ? desc->Format : DXGI_FORMAT_UNKNOWN, true);
        std::lock_guard lock(mutex);
        seen[handle.ptr] = view;
    }
    dsv_hook.call<void>(device, resource, desc, handle);
}

}

bool attach(ID3D12Device* device) {
    step = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    return rtv_hook.attach(device, kCreateRenderTargetView, reinterpret_cast<void*>(&on_rtv)) &&
        dsv_hook.attach(device, kCreateDepthStencilView, reinterpret_cast<void*>(&on_dsv));
}

void detach() {
    rtv_hook.reset();
    dsv_hook.reset();
    std::lock_guard lock(mutex);
    seen.clear();
    read_this_frame.clear();
}

std::optional<View> resolve(D3D12_CPU_DESCRIPTOR_HANDLE handle, bool depth) {
    {
        std::lock_guard lock(mutex);
        const auto found = seen.find(handle.ptr);
        if (found != seen.end()) {
            return found->second;
        }
        const auto read = read_this_frame.find(handle.ptr);
        if (read != read_this_frame.end()) {
            return read->second;
        }
    }
    // the back buffer's views: the target the game switches to drawing, and bgfx's back buffer depth beside it
    if (bgfx_views::is_back_buffer(handle, depth)) {
        std::lock_guard lock(back_buffer_mutex);
        if (!back_buffer) {
            return std::nullopt;
        }
        View view = *back_buffer;
        if (depth) {
            view.format = DXGI_FORMAT_D24_UNORM_S8_UINT;
        }
        return view;
    }
    // made before Mammoth came in: bgfx still knows the texture behind it
    const auto texture = bgfx_views::find(handle, depth);
    if (!texture) {
        return std::nullopt;
    }
    View view;
    view.format = depth ? depth_format(texture->format) : texture->format;
    view.samples = texture->samples;
    view.width = texture->width;
    view.height = texture->height;
    std::lock_guard lock(mutex);
    read_this_frame[handle.ptr] = view;
    return view;
}

void new_frame() {
    std::lock_guard lock(mutex);
    read_this_frame.clear();
}

void set_back_buffer(DXGI_FORMAT format, UINT samples, UINT width, UINT height) {
    std::lock_guard lock(back_buffer_mutex);
    back_buffer = View{format, samples, width, height};
}

UINT rtv_step() {
    return step.load(std::memory_order_relaxed);
}

void set_screen(UINT screen_width, UINT screen_height) {
    width = screen_width;
    height = screen_height;
}

UINT screen_width() {
    return width.load(std::memory_order_relaxed);
}

UINT screen_height() {
    return height.load(std::memory_order_relaxed);
}

}
