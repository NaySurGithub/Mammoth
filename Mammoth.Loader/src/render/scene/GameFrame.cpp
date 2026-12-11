#include "render/scene/GameFrame.hpp"

#include "Log.hpp"
#include "render/GameCamera.hpp"
#include "render/MethodHook.hpp"
#include "render/scene/BgfxViews.hpp"
#include "render/scene/Jitter.hpp"
#include "render/scene/Renderer.hpp"
#include "render/scene/Scene.hpp"
#include "render/scene/Views.hpp"

#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <vector>

namespace mammoth::render::scene::game_frame {
namespace {

using Microsoft::WRL::ComPtr;

// ID3D12GraphicsCommandList vtable indices
constexpr std::size_t kReset = 10;
constexpr std::size_t kSetRenderTargets = 46;
constexpr std::size_t kClearDepth = 47;
constexpr std::size_t kResourceBarrier = 26;
// more lists than this in a frame is not the game we know
constexpr std::size_t kMaxListsPerFrame = 256;
constexpr std::size_t kMaxEventsPerList = 512;
// the far terrain's own far plane, in blocks
constexpr float kFarPlane = 20000.0F;

enum class EventKind : std::uint8_t {
    Bind,
    ClearDepth,
};

struct Event {
    EventKind kind;
    UINT rtv_count = 0;
    std::array<D3D12_CPU_DESCRIPTOR_HANDLE, 8> rtv{};
    D3D12_CPU_DESCRIPTOR_HANDLE dsv{};
};

struct ListLog {
    std::vector<Event> events;
};

struct Frame {
    std::size_t list_count = 0;
    std::optional<renderer::View> view;
    std::optional<renderer::Targets> gbuffer;
    bool forward_done = false;
    int scene_depth_clears = 0;
    D3D12_CPU_DESCRIPTOR_HANDLE scene_dsv{};
    D3D12_CPU_DESCRIPTOR_HANDLE scene_rtv{};
    std::optional<std::uint16_t> gbuffer_depth;
};

MethodHook reset_hook;
MethodHook targets_hook;
MethodHook clear_depth_hook;
MethodHook barrier_hook;

std::mutex mutex;
// the render thread's frame state, taken without waiting there: detach waits for it instead
std::mutex render_mutex;
std::atomic<bool> detaching{false};
std::unordered_map<ID3D12GraphicsCommandList*, ListLog> logs;
Frame frame;
std::optional<renderer::View> previous_view;
bool warned_targets = false;

void push(ID3D12GraphicsCommandList* list, const Event& event) {
    std::lock_guard lock(mutex);
    ListLog& log = logs[list];
    if (log.events.size() < kMaxEventsPerList) {
        log.events.push_back(event);
    }
}

HRESULT STDMETHODCALLTYPE on_reset(ID3D12GraphicsCommandList* list, ID3D12CommandAllocator* allocator,
                                   ID3D12PipelineState* pipeline) {
    {
        std::lock_guard lock(mutex);
        logs[list].events.clear();
    }
    return reset_hook.call<HRESULT>(list, allocator, pipeline);
}

void STDMETHODCALLTYPE on_targets(ID3D12GraphicsCommandList* list, UINT count, const D3D12_CPU_DESCRIPTOR_HANDLE* rtvs,
                                  BOOL single, const D3D12_CPU_DESCRIPTOR_HANDLE* dsv) {
    Event event{EventKind::Bind};
    event.rtv_count = std::min<UINT>(count, 8);
    const UINT step = views::rtv_step();
    for (UINT index = 0; index < event.rtv_count && rtvs != nullptr; ++index) {
        event.rtv[index].ptr = single ? rtvs[0].ptr + static_cast<SIZE_T>(index) * step : rtvs[index].ptr;
    }
    event.dsv.ptr = dsv != nullptr ? dsv->ptr : 0;
    push(list, event);
    targets_hook.call<void>(list, count, rtvs, single, dsv);
}

void STDMETHODCALLTYPE on_clear_depth(ID3D12GraphicsCommandList* list, D3D12_CPU_DESCRIPTOR_HANDLE dsv,
                                      D3D12_CLEAR_FLAGS flags, FLOAT depth, UINT8 stencil, UINT rects,
                                      const D3D12_RECT* rect) {
    if ((flags & D3D12_CLEAR_FLAG_DEPTH) != 0) {
        Event event{EventKind::ClearDepth};
        event.dsv = dsv;
        push(list, event);
    }
    clear_depth_hook.call<void>(list, dsv, flags, depth, stencil, rects, rect);
}

// a screen sized target switched from being resolved or shown to being drawn: bgfx's back buffer color
void STDMETHODCALLTYPE on_barrier(ID3D12GraphicsCommandList* list, UINT count, const D3D12_RESOURCE_BARRIER* barriers) {
    for (UINT index = 0; index < count; ++index) {
        const D3D12_RESOURCE_BARRIER& barrier = barriers[index];
        if (barrier.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION ||
            barrier.Transition.StateAfter != D3D12_RESOURCE_STATE_RENDER_TARGET ||
            (barrier.Transition.StateBefore != D3D12_RESOURCE_STATE_RESOLVE_SOURCE &&
             barrier.Transition.StateBefore != D3D12_RESOURCE_STATE_PRESENT) ||
            barrier.Transition.pResource == nullptr) {
            continue;
        }
        const D3D12_RESOURCE_DESC desc = barrier.Transition.pResource->GetDesc();
        if (desc.Width == views::screen_width() && desc.Height == views::screen_height()) {
            views::set_back_buffer(desc.Format, desc.SampleDesc.Count, static_cast<UINT>(desc.Width), desc.Height);
        }
    }
    barrier_hook.call<void>(list, count, barriers);
}

std::array<float, 16> multiply(const std::array<float, 16>& a, const std::array<float, 16>& b) {
    std::array<float, 16> out{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float sum = 0.0F;
            for (int k = 0; k < 4; ++k) {
                sum += a[row * 4 + k] * b[k * 4 + column];
            }
            out[row * 4 + column] = sum;
        }
    }
    return out;
}

// bgfx's projection with D3D's 0 to 1 depth, whichever convention it came in: the near plane the game's own camera
// has tells them apart, -1 at the near plane is opengl's
std::optional<std::array<float, 16>> d3d_projection(std::array<float, 16> projection,
                                                    const game_camera::Snapshot& camera) {
    const float game_near =
        std::abs(camera.projection[10] - 1.0F) > 1e-6F ? camera.projection[14] / (camera.projection[10] - 1.0F) : 0.0F;
    if (!(game_near > 0.0F) || std::abs(projection[10]) < 1e-6F) {
        return std::nullopt;
    }
    const float as_d3d = projection[14] / projection[10];
    const float as_opengl = std::abs(projection[10] - 1.0F) > 1e-6F ? projection[14] / (projection[10] - 1.0F) : 0.0F;
    if (std::abs(as_d3d - game_near) <= game_near * 0.05F) {
        return projection;
    }
    if (std::abs(as_opengl - game_near) > game_near * 0.05F) {
        return std::nullopt;
    }
    for (int row = 0; row < 4; ++row) {
        projection[row * 4 + 2] = 0.5F * (projection[row * 4 + 2] + projection[row * 4 + 3]);
    }
    return projection;
}

// the frame's camera: bgfx's own matrices for the frame being submitted when they can be read, so nothing swims when
// the camera turns; the camera the game thread holds otherwise
renderer::View make_view(D3D12_CPU_DESCRIPTOR_HANDLE dsv, bool deferred) {
    renderer::View view;
    const auto camera = game_camera::read();
    if (!camera) {
        return view;
    }
    std::array<float, 16> rotation = camera->view;
    view.stable_view_projection = game_camera::d3d_view_projection(*camera);
    view.previous_view_projection = previous_view ? previous_view->stable_view_projection : view.stable_view_projection;
    if (const auto matrices = bgfx_views::matrices_for(dsv)) {
        const auto projection = d3d_projection(matrices->projection, *camera);
        const auto previous_projection = d3d_projection(matrices->previous_projection, *camera);
        if (projection && previous_projection) {
            rotation = matrices->view;
            view.stable_view_projection = multiply(matrices->view, *projection);
            view.previous_view_projection = multiply(matrices->previous_view, *previous_projection);
        }
    }
    view.view_projection = deferred
        ? jitter::apply(view.stable_view_projection, views::screen_width(), views::screen_height())
        : view.stable_view_projection;
    view.origin = {camera->origin[0], camera->origin[1], camera->origin[2]};
    view.previous_origin = previous_view ? previous_view->origin : view.origin;
    // the camera's axes in the world: the first two columns of the view's rotation
    view.right = {rotation[0], rotation[4], rotation[8]};
    view.up = {rotation[1], rotation[5], rotation[9]};
    view.game_far = game_camera::far_plane(*camera);
    view.far_view_projection = game_camera::d3d_view_projection(*camera, 1.0F, kFarPlane);
    return view;
}

const renderer::View& current_view(D3D12_CPU_DESCRIPTOR_HANDLE dsv, bool deferred) {
    if (!frame.view) {
        frame.view = make_view(dsv, deferred);
    }
    return *frame.view;
}

bool same(D3D12_CPU_DESCRIPTOR_HANDLE a, D3D12_CPU_DESCRIPTOR_HANDLE b) {
    return a.ptr == b.ptr;
}

// the views of a bind, with what the pipelines need to know about them
std::optional<renderer::Targets> targets_of(const Event& bind) {
    renderer::Targets targets;
    targets.rtv_count = bind.rtv_count;
    for (UINT index = 0; index < bind.rtv_count; ++index) {
        const auto view = views::resolve(bind.rtv[index], false);
        if (!view) {
            return std::nullopt;
        }
        if (index != 0 &&
            (view->width != targets.width || view->height != targets.height || view->samples != targets.samples)) {
            return std::nullopt;
        }
        targets.rtv[index] = bind.rtv[index];
        targets.rtv_format[index] = view->format;
        targets.samples = view->samples;
        targets.width = view->width;
        targets.height = view->height;
    }
    if (bind.dsv.ptr != 0) {
        const auto view = views::resolve(bind.dsv, true);
        if (!view || view->width != targets.width || view->height != targets.height ||
            view->samples != targets.samples) {
            return std::nullopt;
        }
        targets.dsv = bind.dsv;
        targets.dsv_format = view->format;
    }
    return targets;
}

// the paper doll in a menu has its own small G-buffer, the world can be upscaled from half resolution
std::optional<renderer::Targets> world_gbuffer(const Event& bind) {
    if (bind.rtv_count != 3 || bind.dsv.ptr == 0) {
        return std::nullopt;
    }
    const auto targets = targets_of(bind);
    if (!targets || targets->width * 2 < views::screen_width() || targets->height * 2 < views::screen_height() ||
        targets->rtv_format[0] != DXGI_FORMAT_R16G16B16A16_UINT ||
        targets->rtv_format[1] != DXGI_FORMAT_R8G8B8A8_UNORM ||
        targets->rtv_format[2] != DXGI_FORMAT_R16G16B16A16_FLOAT) {
        return std::nullopt;
    }
    return targets;
}

// an earlier single-channel mask and the normal buffer also use world depth, each with a separate depth view
bool is_lit_color(const Event& bind, const renderer::Targets& gbuffer) {
    if (bind.rtv_count != 1 || bind.dsv.ptr == 0) {
        return false;
    }
    const auto color = views::resolve(bind.rtv[0], false);
    if (!color || color->format != DXGI_FORMAT_R11G11B10_FLOAT || color->width != gbuffer.width ||
        color->height != gbuffer.height || color->samples != gbuffer.samples) {
        return false;
    }
    return same(bind.dsv, gbuffer.dsv) ||
        (frame.gbuffer_depth && bgfx_views::depth_texture(bind.dsv) == frame.gbuffer_depth);
}

// the depth the world is drawn against: in the first lists of a frame, the one bound with a single color target
void learn_scene(const std::vector<Event>& events) {
    if (frame.scene_dsv.ptr != 0) {
        return;
    }
    for (const Event& event : events) {
        if (event.kind != EventKind::Bind || event.dsv.ptr == 0 || event.rtv_count != 1) {
            continue;
        }
        const auto color = views::resolve(event.rtv[0], false);
        if (color && color->width == views::screen_width() && color->height == views::screen_height() &&
            views::resolve(event.dsv, true)) {
            frame.scene_dsv = event.dsv;
            frame.scene_rtv = event.rtv[0];
            return;
        }
    }
}

// where the classic renderer clears the world's depth a second time, the first person hand comes next
bool clears_for_hand(const std::vector<Event>& events) {
    for (const Event& event : events) {
        if (event.kind == EventKind::ClearDepth && same(event.dsv, frame.scene_dsv)) {
            if (++frame.scene_depth_clears == 2) {
                return true;
            }
        }
    }
    return false;
}

void add(std::vector<ID3D12CommandList*>& out, ID3D12CommandList* list) {
    if (list != nullptr) {
        out.push_back(list);
    }
}

void record_forward(std::vector<ID3D12CommandList*>& out, const SharedPacket& packet, const Event& bind,
                    bool deferred) {
    if (frame.forward_done) {
        return;
    }
    frame.forward_done = true;
    const auto targets = targets_of(bind);
    if (!targets) {
        if (!warned_targets) {
            warned_targets = true;
            log::warning("scene: the game's targets can't be read, nothing is drawn in the world");
        }
        return;
    }
    const renderer::View& view = current_view(bind.dsv, deferred);
    add(out, renderer::record_far(*targets, view, *packet, deferred));
    add(out, renderer::record(renderer::Pass::Forward, *targets, view, *packet, deferred));
}

void read_events(ID3D12CommandList* list, std::vector<Event>& events) {
    std::lock_guard lock(mutex);
    const auto found = logs.find(static_cast<ID3D12GraphicsCommandList*>(list));
    events.clear();
    if (found != logs.end()) {
        events = found->second.events;
    }
}

}

bool attach(ID3D12Device* device) {
    if (!views::attach(device) || !renderer::init(device)) {
        return false;
    }
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator))) ||
        FAILED(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr,
                                         IID_PPV_ARGS(&list)))) {
        return false;
    }
    const bool hooked = reset_hook.attach(list.Get(), kReset, reinterpret_cast<void*>(&on_reset)) &&
        targets_hook.attach(list.Get(), kSetRenderTargets, reinterpret_cast<void*>(&on_targets)) &&
        clear_depth_hook.attach(list.Get(), kClearDepth, reinterpret_cast<void*>(&on_clear_depth)) &&
        barrier_hook.attach(list.Get(), kResourceBarrier, reinterpret_cast<void*>(&on_barrier));
    list->Close();
    if (!hooked) {
        log::warning("scene: the game's command lists can't be followed, nothing is drawn in the world");
        detach();
        return false;
    }
    return true;
}

void detach() {
    detaching = true;
    std::unique_lock frame_lock(render_mutex, std::defer_lock);
    for (int attempt = 0; attempt < 200 && !frame_lock.try_lock(); ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    reset_hook.reset();
    targets_hook.reset();
    clear_depth_hook.reset();
    barrier_hook.reset();
    views::detach();
    renderer::shutdown();
    std::lock_guard lock(mutex);
    logs.clear();
    frame = {};
    previous_view.reset();
    detaching = false;
}

void execute(ID3D12CommandQueue* queue, UINT count, ID3D12CommandList* const* lists, Execute original) {
    std::unique_lock frame_lock(render_mutex, std::try_to_lock);
    if (detaching.load() || !frame_lock.owns_lock()) {
        original(queue, count, lists);
        return;
    }
    const SharedPacket packet = latest();
    if (!renderer::ready() || packet == nullptr || frame.forward_done || count > kMaxListsPerFrame - frame.list_count) {
        original(queue, count, lists);
        return;
    }
    frame.list_count += count;
    std::vector<Event> events;
    std::optional<UINT> gbuffer_end;
    std::optional<Event> forward;
    UINT forward_at = 0;
    for (UINT index = 0; index < count; ++index) {
        if (lists[index]->GetType() != D3D12_COMMAND_LIST_TYPE_DIRECT) {
            continue;
        }
        read_events(lists[index], events);
        const auto bind = std::find_if(events.rbegin(), events.rend(), [](const Event& event) {
            return event.kind == EventKind::Bind;
        });
        if (!frame.gbuffer && bind != events.rend()) {
            frame.gbuffer = world_gbuffer(*bind);
            if (frame.gbuffer) {
                frame.gbuffer_depth = bgfx_views::depth_texture(bind->dsv);
                gbuffer_end = index + 1;
                continue;
            }
        }
        if (!frame.gbuffer) {
            learn_scene(events);
            // the classic renderer clears the world's depth before drawing the hand
            if (frame.scene_dsv.ptr != 0 && clears_for_hand(events)) {
                forward = Event{EventKind::Bind};
                forward->rtv_count = 1;
                forward->rtv[0] = frame.scene_rtv;
                forward->dsv = frame.scene_dsv;
                forward_at = index;
                break;
            }
            continue;
        }
        if (bind == events.rend()) {
            continue;
        }
        if (gbuffer_end == index && bind->rtv_count == 3 && same(bind->dsv, frame.gbuffer->dsv) &&
            same(bind->rtv[0], frame.gbuffer->rtv[0])) {
            gbuffer_end = index + 1;
        }
        // the HDR color is bound in several runs, interrupted by depth-only work. Keep the last one
        // with world depth, before the hand and post-processing take over
        if (is_lit_color(*bind, *frame.gbuffer)) {
            forward = *bind;
            forward_at = index + 1;
        }
    }
    if (!gbuffer_end && !forward) {
        original(queue, count, lists);
        return;
    }
    std::vector<ID3D12CommandList*> merged;
    merged.reserve(count + 3);
    UINT next = 0;
    if (gbuffer_end) {
        merged.insert(merged.end(), lists, lists + *gbuffer_end);
        next = *gbuffer_end;
        add(merged,
            renderer::record(renderer::Pass::GBuffer, *frame.gbuffer, current_view(frame.gbuffer->dsv, true), *packet,
                             true));
    }
    if (forward) {
        merged.insert(merged.end(), lists + next, lists + forward_at);
        next = forward_at;
        record_forward(merged, packet, *forward, frame.gbuffer.has_value());
    }
    merged.insert(merged.end(), lists + next, lists + count);
    original(queue, static_cast<UINT>(merged.size()), merged.data());
    if (merged.size() != count) {
        renderer::submitted(queue);
    }
}

void end_frame() {
    std::unique_lock frame_lock(render_mutex, std::try_to_lock);
    if (detaching.load() || !frame_lock.owns_lock()) {
        return;
    }
    if (frame.view) {
        previous_view = frame.view;
    }
    frame = {};
    views::new_frame();
}

}
