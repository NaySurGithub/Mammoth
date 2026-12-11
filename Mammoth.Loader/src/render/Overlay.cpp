#include "render/Overlay.hpp"

#include "Log.hpp"
#include "render/MethodHook.hpp"
#include "render/scene/GameFrame.hpp"
#include "render/scene/Scene.hpp"
#include "render/scene/Views.hpp"

#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <imgui.h>
#include <imgui_impl_dx12.h>
#include <imgui_impl_win32.h>

#include <array>
#include <format>
#include <atomic>
#include <mutex>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

namespace mammoth::render::overlay {
namespace {

using Microsoft::WRL::ComPtr;

// vtable indices: IDXGISwapChain::Present, ResizeBuffers, IDXGISwapChain3::ResizeBuffers1,
// ID3D12CommandQueue::ExecuteCommandLists
constexpr std::size_t kPresent = 8;
constexpr std::size_t kResizeBuffers = 13;
constexpr std::size_t kResizeBuffers1 = 39;
constexpr std::size_t kExecuteCommandLists = 10;
constexpr UINT kSrvDescriptors = 64;
// overlay submissions in flight, apart from the swap chain's buffers: waiting on the previous frame's gpu work every
// frame costs frames under D3DMetal
constexpr std::size_t kInFlight = 6;

struct BackBuffer {
    ComPtr<ID3D12Resource> resource;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv{};
};

struct Submission {
    ComPtr<ID3D12CommandAllocator> allocator;
    UINT64 fence_value = 0;
};

// the last frame built on the window thread, drawn by the render thread until the next one
class Snapshot {
public:
    ~Snapshot() {
        clear();
    }

    void take(const ImDrawData* source) {
        clear();
        if (source == nullptr || !source->Valid) {
            return;
        }
        data_ = *source;
        data_.CmdLists.resize(0);
        for (const ImDrawList* list : source->CmdLists) {
            data_.CmdLists.push_back(list->CloneOutput());
        }
        valid_ = true;
    }

    void clear() {
        for (ImDrawList* list : data_.CmdLists) {
            IM_DELETE(list);
        }
        data_.CmdLists.resize(0);
        valid_ = false;
    }

    [[nodiscard]] ImDrawData* get() {
        return valid_ && data_.TotalVtxCount > 0 ? &data_ : nullptr;
    }

private:
    ImDrawData data_;
    bool valid_ = false;
};

struct State {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12DescriptorHeap> rtv_heap;
    ComPtr<ID3D12DescriptorHeap> srv_heap;
    ComPtr<ID3D12GraphicsCommandList> commands;
    ComPtr<ID3D12Fence> fence;
    HANDLE fence_event = nullptr;
    UINT64 fence_counter = 0;
    IDXGISwapChain3* swap_chain = nullptr;
    std::vector<BackBuffer> buffers;
    std::array<Submission, kInFlight> submissions;
    std::size_t submission_index = 0;
    UINT srv_next = 0;
    bool imgui_ready = false;
};

// guards everything ImGui and D3D12 between the window thread and the render thread
std::mutex mutex;
State state;
Snapshot snapshot;
Listeners listening{};
HWND game_window = nullptr;
UINT frame_message = 0;
std::atomic<bool> frame_pending{false};
std::atomic<bool> capture_mouse{false};
std::atomic<bool> capture_keyboard{false};
bool inside_frame = false;
std::atomic<bool> ready{false};

struct QueuedMessage {
    HWND window;
    UINT message;
    WPARAM wparam;
    LPARAM lparam;
};

// window thread only
std::vector<QueuedMessage> queued_input;
constexpr std::size_t kMaxQueuedInput = 256;
constexpr int kUninstallAttempts = 200;

MethodHook present_hook;
MethodHook resize_buffers_hook;
MethodHook resize_buffers1_hook;
MethodHook execute_command_lists_hook;
safetyhook::InlineHook raw_input_hook;

void wait_for(UINT64 value) {
    if (state.fence != nullptr && state.fence->GetCompletedValue() < value) {
        state.fence->SetEventOnCompletion(value, state.fence_event);
        WaitForSingleObject(state.fence_event, 1000);
    }
}

void release_buffers() {
    wait_for(state.fence_counter);
    state.buffers.clear();
    state.rtv_heap.Reset();
    state.swap_chain = nullptr;
}

bool create_buffers(IDXGISwapChain3* swap_chain) {
    DXGI_SWAP_CHAIN_DESC desc{};
    if (FAILED(swap_chain->GetDesc(&desc)) || desc.BufferCount == 0) {
        return false;
    }
    D3D12_DESCRIPTOR_HEAP_DESC heap{};
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    heap.NumDescriptors = desc.BufferCount;
    if (FAILED(state.device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&state.rtv_heap)))) {
        return false;
    }
    const UINT step = state.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = state.rtv_heap->GetCPUDescriptorHandleForHeapStart();
    state.buffers.resize(desc.BufferCount);
    for (UINT index = 0; index < desc.BufferCount; ++index) {
        BackBuffer& buffer = state.buffers[index];
        if (FAILED(swap_chain->GetBuffer(index, IID_PPV_ARGS(&buffer.resource)))) {
            return false;
        }
        buffer.rtv = rtv;
        state.device->CreateRenderTargetView(buffer.resource.Get(), nullptr, rtv);
        rtv.ptr += step;
    }
    state.swap_chain = swap_chain;
    return true;
}

void allocate_srv(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* cpu, D3D12_GPU_DESCRIPTOR_HANDLE* gpu) {
    const UINT step = state.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    const UINT index = state.srv_next < kSrvDescriptors ? state.srv_next++ : kSrvDescriptors - 1;
    *cpu = state.srv_heap->GetCPUDescriptorHandleForHeapStart();
    *gpu = state.srv_heap->GetGPUDescriptorHandleForHeapStart();
    cpu->ptr += static_cast<SIZE_T>(index) * step;
    gpu->ptr += static_cast<UINT64>(index) * step;
}

void free_srv(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE, D3D12_GPU_DESCRIPTOR_HANDLE) {
}

bool init_imgui(IDXGISwapChain3* swap_chain) {
    DXGI_SWAP_CHAIN_DESC desc{};
    if (FAILED(swap_chain->GetDevice(IID_PPV_ARGS(&state.device))) || FAILED(swap_chain->GetDesc(&desc)) ||
        !create_buffers(swap_chain)) {
        return false;
    }
    for (Submission& submission : state.submissions) {
        if (FAILED(state.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                        IID_PPV_ARGS(&submission.allocator)))) {
            return false;
        }
    }
    D3D12_DESCRIPTOR_HEAP_DESC heap{};
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heap.NumDescriptors = kSrvDescriptors;
    heap.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (FAILED(state.device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&state.srv_heap))) ||
        FAILED(state.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, state.submissions[0].allocator.Get(),
                                               nullptr, IID_PPV_ARGS(&state.commands))) ||
        FAILED(state.commands->Close()) ||
        FAILED(state.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&state.fence)))) {
        return false;
    }
    state.fence_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    // a plugin missing an End() gets a warning in the overlay, never an assert
    io.ConfigErrorRecovery = true;
    io.ConfigErrorRecoveryEnableAssert = false;
    ImGui::StyleColorsDark();

    ImGui_ImplDX12_InitInfo info;
    info.Device = state.device.Get();
    info.CommandQueue = state.queue.Get();
    info.NumFramesInFlight = static_cast<int>(kInFlight);
    info.RTVFormat = desc.BufferDesc.Format;
    info.SrvDescriptorHeap = state.srv_heap.Get();
    info.SrvDescriptorAllocFn = allocate_srv;
    info.SrvDescriptorFreeFn = free_srv;
    if (!ImGui_ImplWin32_Init(game_window) || !ImGui_ImplDX12_Init(&info)) {
        return false;
    }
    state.imgui_ready = true;
    ready = true;
    // drawing in the world with depth is a bonus: the overlay works without it
    if (!scene::game_frame::attach(state.device.Get())) {
        log::warning("scene: drawing in the world with depth is off on this machine");
    }
    log::info(std::format("ImGui overlay ready, drawn on thread {} and built on the window's thread {}",
                          GetCurrentThreadId(), GetWindowThreadProcessId(game_window, nullptr)));
    return true;
}

// render thread
void draw(IDXGISwapChain3* swap_chain) {
    if (!state.imgui_ready && (state.queue == nullptr || !init_imgui(swap_chain))) {
        return;
    }
    if (swap_chain != state.swap_chain) {
        release_buffers();
        if (!create_buffers(swap_chain)) {
            return;
        }
    }
    ImDrawData* data = snapshot.get();
    if (data == nullptr) {
        return;
    }
    BackBuffer& buffer = state.buffers[swap_chain->GetCurrentBackBufferIndex() % state.buffers.size()];
    Submission& submission = state.submissions[state.submission_index++ % kInFlight];
    wait_for(submission.fence_value);
    submission.allocator->Reset();

    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = buffer.resource.Get();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;

    ID3D12DescriptorHeap* heaps[] = {state.srv_heap.Get()};
    state.commands->Reset(submission.allocator.Get(), nullptr);
    state.commands->ResourceBarrier(1, &barrier);
    state.commands->OMSetRenderTargets(1, &buffer.rtv, FALSE, nullptr);
    state.commands->SetDescriptorHeaps(1, heaps);
    ImGui_ImplDX12_RenderDrawData(data, state.commands.Get());
    std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
    state.commands->ResourceBarrier(1, &barrier);
    state.commands->Close();

    ID3D12CommandList* lists[] = {state.commands.Get()};
    execute_command_lists_hook.call<void>(state.queue.Get(), 1U, lists);
    state.queue->Signal(state.fence.Get(), ++state.fence_counter);
    submission.fence_value = state.fence_counter;
}

HRESULT STDMETHODCALLTYPE on_present(IDXGISwapChain3* swap_chain, UINT interval, UINT flags) {
    const bool wanted = listening.wanted();
    DXGI_SWAP_CHAIN_DESC desc{};
    if (SUCCEEDED(swap_chain->GetDesc(&desc))) {
        scene::views::set_screen(desc.BufferDesc.Width, desc.BufferDesc.Height);
    }
    scene::game_frame::end_frame();
    if (wanted) {
        std::lock_guard lock(mutex);
        draw(swap_chain);
    }
    const HRESULT result = present_hook.call<HRESULT>(swap_chain, interval, flags);
    // one frame built per presented frame, never a queue of them
    if (wanted && state.imgui_ready && !frame_pending.exchange(true)) {
        PostMessageW(game_window, frame_message, 0, 0);
    }
    return result;
}

HRESULT STDMETHODCALLTYPE on_resize_buffers(IDXGISwapChain3* swap_chain, UINT count, UINT width, UINT height,
                                            DXGI_FORMAT format, UINT flags) {
    {
        std::lock_guard lock(mutex);
        release_buffers();
    }
    return resize_buffers_hook.call<HRESULT>(swap_chain, count, width, height, format, flags);
}

HRESULT STDMETHODCALLTYPE on_resize_buffers1(IDXGISwapChain3* swap_chain, UINT count, UINT width, UINT height,
                                             DXGI_FORMAT format, UINT flags, const UINT* node_masks,
                                             IUnknown* const* queues) {
    {
        std::lock_guard lock(mutex);
        release_buffers();
    }
    return resize_buffers1_hook.call<HRESULT>(swap_chain, count, width, height, format, flags, node_masks, queues);
}

// the game's direct queue, which the overlay has to submit on
void STDMETHODCALLTYPE on_execute_command_lists(ID3D12CommandQueue* queue, UINT count,
                                                ID3D12CommandList* const* lists) {
    if (state.queue == nullptr && queue->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
        std::lock_guard lock(mutex);
        if (state.queue == nullptr) {
            state.queue = queue;
        }
    }
    if (queue != state.queue.Get()) {
        execute_command_lists_hook.call<void>(queue, count, lists);
        return;
    }
    scene::game_frame::execute(queue, count, lists,
                               [](ID3D12CommandQueue* target, UINT total, ID3D12CommandList* const* all) {
                                   execute_command_lists_hook.call<void>(target, total, all);
                               });
}

// the game reads the mouse through raw input: while ImGui has it, the game gets no movement nor clicks
UINT WINAPI on_get_raw_input_data(HRAWINPUT input, UINT command, LPVOID data, PUINT size, UINT header_size) {
    const UINT result = raw_input_hook.stdcall<UINT>(input, command, data, size, header_size);
    if (command != RID_INPUT || data == nullptr || result == static_cast<UINT>(-1) || result < sizeof(RAWINPUTHEADER)) {
        return result;
    }
    auto* raw = static_cast<RAWINPUT*>(data);
    if (raw->header.dwType == RIM_TYPEMOUSE && capture_mouse.load(std::memory_order_relaxed)) {
        constexpr USHORT releases = RI_MOUSE_LEFT_BUTTON_UP | RI_MOUSE_RIGHT_BUTTON_UP | RI_MOUSE_MIDDLE_BUTTON_UP |
            RI_MOUSE_BUTTON_4_UP | RI_MOUSE_BUTTON_5_UP;
        raw->data.mouse.lLastX = 0;
        raw->data.mouse.lLastY = 0;
        raw->data.mouse.usButtonFlags &= releases;
        raw->data.mouse.usButtonData = 0;
    } else if (raw->header.dwType == RIM_TYPEKEYBOARD && capture_keyboard.load(std::memory_order_relaxed) &&
               (raw->data.keyboard.Flags & RI_KEY_BREAK) == 0) {
        raw->data.keyboard.VKey = 0xFF;
        raw->data.keyboard.MakeCode = 0;
        raw->data.keyboard.Message = 0;
    }
    return result;
}

LRESULT CALLBACK probe_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    return DefWindowProcW(window, message, wparam, lparam);
}

// a swap chain and queue of our own, only to reach the shared vtables
bool hook_d3d12() {
    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = probe_procedure;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.lpszClassName = L"MammothProbe";
    RegisterClassExW(&window_class);
    HWND probe = CreateWindowExW(0, window_class.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 16, 16, nullptr,
                                 nullptr, window_class.hInstance, nullptr);

    ComPtr<IDXGIFactory2> factory;
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<IDXGISwapChain1> swap_chain;
    D3D12_COMMAND_QUEUE_DESC queue_desc{};
    queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    DXGI_SWAP_CHAIN_DESC1 swap_desc{};
    swap_desc.Width = 16;
    swap_desc.Height = 16;
    swap_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swap_desc.SampleDesc.Count = 1;
    swap_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_desc.BufferCount = 2;
    swap_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    bool hooked = false;
    if (probe != nullptr && SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))) &&
        SUCCEEDED(device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&queue))) &&
        SUCCEEDED(factory->CreateSwapChainForHwnd(queue.Get(), probe, &swap_desc, nullptr, nullptr, &swap_chain))) {
        hooked = present_hook.attach(swap_chain.Get(), kPresent, reinterpret_cast<void*>(&on_present)) &&
            resize_buffers_hook.attach(swap_chain.Get(), kResizeBuffers, reinterpret_cast<void*>(&on_resize_buffers)) &&
            resize_buffers1_hook.attach(swap_chain.Get(), kResizeBuffers1,
                                        reinterpret_cast<void*>(&on_resize_buffers1)) &&
            execute_command_lists_hook.attach(queue.Get(), kExecuteCommandLists,
                                              reinterpret_cast<void*>(&on_execute_command_lists));
    }
    swap_chain.Reset();
    queue.Reset();
    device.Reset();
    factory.Reset();
    if (probe != nullptr) {
        DestroyWindow(probe);
    }
    UnregisterClassW(window_class.lpszClassName, window_class.hInstance);
    return hooked;
}

}

bool install(HWND window, const Listeners& listeners) {
    game_window = window;
    listening = listeners;
    frame_message = RegisterWindowMessageW(L"Mammoth.Frame");
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        auto created =
            safetyhook::InlineHook::create(reinterpret_cast<void*>(GetProcAddress(user32, "GetRawInputData")),
                                           reinterpret_cast<void*>(&on_get_raw_input_data));
        if (created) {
            raw_input_hook = std::move(*created);
        }
    }
    return hook_d3d12();
}

bool is_frame_message(UINT message) {
    return frame_message != 0 && message == frame_message;
}

// under D3DMetal the gpu needs this thread to make progress, and the render thread can hold the lock while it waits
// on the gpu: so this thread never waits for the lock, it queues input and skips the frame instead
void replay_queued_input() {
    for (const QueuedMessage& queued : queued_input) {
        ImGui_ImplWin32_WndProcHandler(queued.window, queued.message, queued.wparam, queued.lparam);
    }
    queued_input.clear();
}

void build_frame() {
    frame_pending = false;
    std::unique_lock lock(mutex, std::try_to_lock);
    if (!lock.owns_lock()) {
        return;
    }
    if (!state.imgui_ready || !listening.wanted()) {
        // an empty frame: the world stops showing what plugins drew once nothing draws anymore
        scene::begin_frame();
        scene::end_frame();
        snapshot.clear();
        queued_input.clear();
        capture_mouse = false;
        capture_keyboard = false;
        return;
    }
    replay_queued_input();
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    inside_frame = true;
    scene::begin_frame();
    listening.frame();
    scene::end_frame();
    inside_frame = false;
    ImGui::Render();
    snapshot.take(ImGui::GetDrawData());
    const ImGuiIO& io = ImGui::GetIO();
    capture_mouse = io.WantCaptureMouse;
    capture_keyboard = io.WantCaptureKeyboard || io.WantTextInput;
}

bool handle_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (!ready.load(std::memory_order_acquire)) {
        return false;
    }
    {
        std::unique_lock lock(mutex, std::try_to_lock);
        if (lock.owns_lock()) {
            replay_queued_input();
            ImGui_ImplWin32_WndProcHandler(window, message, wparam, lparam);
        } else if (queued_input.size() < kMaxQueuedInput) {
            queued_input.push_back({window, message, wparam, lparam});
        }
    }
    const bool mouse = message >= WM_MOUSEFIRST && message <= WM_MOUSELAST;
    const bool keyboard = message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_CHAR;
    // releases always reach the game, or a button stays stuck down
    const bool release =
        message == WM_LBUTTONUP || message == WM_RBUTTONUP || message == WM_MBUTTONUP || message == WM_XBUTTONUP;
    return (mouse && !release && capture_mouse.load()) || (keyboard && capture_keyboard.load());
}

bool building() {
    return inside_frame;
}

bool uninstall() {
    present_hook.reset();
    resize_buffers_hook.reset();
    resize_buffers1_hook.reset();
    execute_command_lists_hook.reset();
    (void)raw_input_hook.disable();
    ready = false;
    // the render thread may still be drawing, and waiting on it for good could freeze the game like above
    std::unique_lock lock(mutex, std::defer_lock);
    for (int attempt = 0; attempt < kUninstallAttempts && !lock.try_lock(); ++attempt) {
        Sleep(10);
    }
    if (!lock.owns_lock()) {
        return false;
    }
    snapshot.clear();
    queued_input.clear();
    scene::game_frame::detach();
    if (state.imgui_ready) {
        wait_for(state.fence_counter);
        ImGui_ImplDX12_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }
    if (state.fence_event != nullptr) {
        CloseHandle(state.fence_event);
    }
    state = {};
    return true;
}

}
