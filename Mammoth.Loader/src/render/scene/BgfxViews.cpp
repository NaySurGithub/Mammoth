#include "render/scene/BgfxViews.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"

#include <cmath>
#include <cstdint>

namespace mammoth::render::scene::bgfx_views {
namespace {

namespace memory = game::memory;

constexpr std::uint16_t kInvalidHandle = 0xFFFF;
constexpr std::uintptr_t kResourceDescFormat = 0x20;
constexpr std::uintptr_t kResourceDescSamples = 0x24;
constexpr std::uintptr_t kResourceDescWidth = 0x10;
constexpr std::uintptr_t kResourceDescHeight = 0x18;
constexpr int kMaxViews = 256;

// the renderer, read from the global the instruction at the site stores it in: mov [rip + disp32], reg
std::optional<std::uintptr_t> renderer() {
    const auto& layout = offsets::get().Bgfx;
    if (layout.RendererStore.rva == 0 || !game::Image::current().matches(layout.RendererStore)) {
        return std::nullopt;
    }
    const std::uintptr_t site = game::Image::current().resolve(layout.RendererStore.rva);
    const auto displacement = memory::read<std::int32_t>(site + 3);
    if (!displacement) {
        return std::nullopt;
    }
    const auto context = memory::read<std::uintptr_t>(site + 7 + static_cast<std::intptr_t>(*displacement));
    return context && *context != 0 ? context : std::nullopt;
}

// the slot of a handle in one of the renderer's descriptor heaps
std::optional<std::uint64_t> slot_in(std::uintptr_t context, std::uintptr_t heap_field, D3D12_DESCRIPTOR_HEAP_TYPE type,
                                     D3D12_CPU_DESCRIPTOR_HANDLE handle) {
    const auto heap = memory::read<std::uintptr_t>(context + heap_field);
    if (!heap || *heap == 0) {
        return std::nullopt;
    }
    auto* descriptors = reinterpret_cast<ID3D12DescriptorHeap*>(*heap);
    const D3D12_DESCRIPTOR_HEAP_DESC desc = descriptors->GetDesc();
    if (desc.Type != type) {
        return std::nullopt;
    }
    ID3D12Device* device = nullptr;
    if (FAILED(descriptors->GetDevice(IID_PPV_ARGS(&device))) || device == nullptr) {
        return std::nullopt;
    }
    const UINT step = device->GetDescriptorHandleIncrementSize(type);
    device->Release();
    const SIZE_T start = descriptors->GetCPUDescriptorHandleForHeapStart().ptr;
    if (step == 0 || handle.ptr < start || (handle.ptr - start) % step != 0) {
        return std::nullopt;
    }
    const std::uint64_t slot = (handle.ptr - start) / step;
    return slot < desc.NumDescriptors ? std::optional(slot) : std::nullopt;
}

// the frame buffer a view belongs to, and which of its color attachments; attachment -1 for its depth
std::optional<std::pair<std::uint64_t, int>> frame_buffer_of(std::uintptr_t context, D3D12_CPU_DESCRIPTOR_HANDLE handle,
                                                             bool depth) {
    const auto& layout = offsets::get().Bgfx;
    if (depth) {
        const auto slot = slot_in(context, layout.DsvHeap, D3D12_DESCRIPTOR_HEAP_TYPE_DSV, handle);
        // slot 0 is the back buffer's own depth
        if (!slot || *slot < 1) {
            return std::nullopt;
        }
        return std::pair{*slot - 1, -1};
    }
    const auto slot = slot_in(context, layout.RtvHeap, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, handle);
    const auto first = static_cast<std::uint64_t>(layout.RtvFirstFrameBuffer);
    if (!slot || *slot < first) {
        return std::nullopt;
    }
    const std::uint64_t index = *slot - first;
    return std::pair{index / static_cast<std::uint64_t>(layout.FrameBufferAttachments),
                     static_cast<int>(index % static_cast<std::uint64_t>(layout.FrameBufferAttachments))};
}

std::optional<std::uintptr_t> frame_buffer_at(std::uintptr_t context, std::uint64_t index) {
    const auto& layout = offsets::get().Bgfx;
    if (index >= static_cast<std::uint64_t>(layout.FrameBufferCount)) {
        return std::nullopt;
    }
    return context + layout.FrameBuffers + index * static_cast<std::uint64_t>(layout.FrameBufferSize);
}

}

bool is_back_buffer(D3D12_CPU_DESCRIPTOR_HANDLE handle, bool depth) {
    const auto& layout = offsets::get().Bgfx;
    const auto context = renderer();
    if (!context) {
        return false;
    }
    const auto slot = depth ? slot_in(*context, layout.DsvHeap, D3D12_DESCRIPTOR_HEAP_TYPE_DSV, handle)
                            : slot_in(*context, layout.RtvHeap, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, handle);
    return slot && *slot < (depth ? 1U : static_cast<std::uint64_t>(layout.RtvFirstFrameBuffer));
}

std::optional<std::uint16_t> depth_texture(D3D12_CPU_DESCRIPTOR_HANDLE dsv) {
    const auto context = renderer();
    const auto owner = context ? frame_buffer_of(*context, dsv, true) : std::nullopt;
    const auto frame_buffer = owner ? frame_buffer_at(*context, owner->first) : std::nullopt;
    const auto texture =
        frame_buffer ? memory::read<std::uint16_t>(*frame_buffer + offsets::get().Bgfx.FrameBufferDepth) : std::nullopt;
    return texture && *texture != kInvalidHandle ? texture : std::nullopt;
}

std::optional<Texture> find(D3D12_CPU_DESCRIPTOR_HANDLE handle, bool depth) {
    const auto& layout = offsets::get().Bgfx;
    const auto context = renderer();
    if (!context || layout.TextureSize == 0) {
        return std::nullopt;
    }
    const auto owner = frame_buffer_of(*context, handle, depth);
    const auto frame_buffer = owner ? frame_buffer_at(*context, owner->first) : std::nullopt;
    if (!frame_buffer) {
        return std::nullopt;
    }
    const std::uintptr_t field =
        depth ? layout.FrameBufferDepth : layout.FrameBufferColor + static_cast<std::uintptr_t>(owner->second) * 2;
    const auto texture_handle = memory::read<std::uint16_t>(*frame_buffer + field);
    // the textures past the first ones sit in pages of their own, which render targets never need
    if (!texture_handle || *texture_handle == kInvalidHandle || *texture_handle >= layout.TextureInline) {
        return std::nullopt;
    }
    const std::uintptr_t texture = *context + layout.Textures +
        static_cast<std::uintptr_t>(*texture_handle) * static_cast<std::uintptr_t>(layout.TextureSize);
    const std::uintptr_t desc = texture + layout.TextureDesc;
    const auto resource_format = memory::read<std::uint32_t>(desc + kResourceDescFormat);
    const auto samples = memory::read<std::uint32_t>(desc + kResourceDescSamples);
    const auto width = memory::read<std::uint64_t>(desc + kResourceDescWidth);
    const auto height = memory::read<std::uint32_t>(desc + kResourceDescHeight);
    const auto view_format = memory::read<std::uint32_t>(texture + layout.TextureViewFormat);
    if (!resource_format || !samples || !width || !height || !view_format || *width == 0 || *width > 32768 ||
        *height == 0 || *height > 32768 || *samples == 0 || *samples > 16) {
        return std::nullopt;
    }
    Texture result;
    // a render target views its texture with the texture's own format; a typeless depth is resolved by Views
    result.format = static_cast<DXGI_FORMAT>(depth || *view_format == 0 ? *resource_format : *view_format);
    result.samples = *samples;
    result.width = static_cast<UINT>(*width);
    result.height = *height;
    return result;
}

std::optional<Matrices> matrices_for(D3D12_CPU_DESCRIPTOR_HANDLE dsv) {
    const auto& layout = offsets::get().Bgfx;
    const auto context = renderer();
    if (!context || layout.ViewSize == 0) {
        return std::nullopt;
    }
    const auto owner = frame_buffer_of(*context, dsv, true);
    const auto frame = memory::read<std::uintptr_t>(*context + layout.RenderingFrame);
    if (!owner || !frame || *frame == 0) {
        return std::nullopt;
    }
    for (int id = 0; id < kMaxViews; ++id) {
        const std::uintptr_t view =
            *frame + layout.FrameViews + static_cast<std::uintptr_t>(id) * static_cast<std::uintptr_t>(layout.ViewSize);
        const auto frame_buffer = memory::read<std::uint16_t>(view + layout.ViewFrameBuffer);
        if (!frame_buffer || *frame_buffer != owner->first) {
            continue;
        }
        Matrices matrices{};
        const auto current = memory::read<std::array<float, 16>>(view + layout.ViewMatrix);
        const auto projection = memory::read<std::array<float, 16>>(view + layout.ViewProjection);
        const auto previous = memory::read<std::array<float, 16>>(view + layout.ViewPreviousMatrix);
        const auto previous_projection = memory::read<std::array<float, 16>>(view + layout.ViewPreviousProjection);
        // a view that only clears or blits keeps an empty projection
        if (!current || !projection || !previous || !previous_projection || std::abs((*projection)[0]) < 1e-4F ||
            !std::isfinite((*projection)[0])) {
            continue;
        }
        matrices.view = *current;
        matrices.projection = *projection;
        matrices.previous_view = *previous;
        matrices.previous_projection = *previous_projection;
        return matrices;
    }
    return std::nullopt;
}

}
