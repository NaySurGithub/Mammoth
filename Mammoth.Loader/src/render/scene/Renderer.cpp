#include "render/scene/Renderer.hpp"

#include "Log.hpp"
#include "render/scene/Shaders.hpp"

#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstring>
#include <format>
#include <map>
#include <mutex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mammoth::render::scene::renderer {
namespace {

using Microsoft::WRL::ComPtr;

// frames of work the gpu may still hold, like the overlay's
constexpr std::size_t kSlots = 6;
constexpr std::size_t kListsPerSlot = 4;
constexpr UINT kDescriptors = 512;
constexpr UINT64 kInitialUpload = 4ULL << 20;
constexpr UINT kDrawConstants = 28;
// root parameters
constexpr UINT kFrameParameter = 0;
constexpr UINT kDrawParameter = 1;
constexpr UINT kTextureParameter = 2;
constexpr UINT kFarParameter = 3;
// descriptor slots: a white texel for untextured draws, then the far layer, then textures
constexpr UINT kWhiteDescriptor = 0;
constexpr UINT kFarDescriptor = 1;
constexpr UINT kFirstTextureDescriptor = 2;

constexpr std::uint32_t kLit = 1;
constexpr std::uint32_t kTextured = 2;
constexpr std::uint32_t kAlphaClip = 4;
constexpr std::uint32_t kFog = 8;
constexpr std::uint32_t kLinear = 16;

struct alignas(256) FrameConstants {
    std::array<float, 16> view_projection;
    std::array<float, 16> stable_view_projection;
    std::array<float, 16> previous_view_projection;
    std::array<float, 4> origin_offset;
    std::array<float, 4> previous_origin_offset;
    std::array<float, 4> viewport;
    std::array<float, 4> camera_right;
    std::array<float, 4> camera_up;
    std::array<float, 4> fog_range;
    std::array<float, 4> light;
};

struct DrawConstants {
    std::array<float, 16> model;
    std::array<float, 4> tint;
    std::array<float, 4> material;
    std::array<std::uint32_t, 4> flags;
};

static_assert(sizeof(DrawConstants) == kDrawConstants * 4);

enum class Shader : std::uint8_t {
    Forward,
    GBuffer,
    Composite,
};

enum class DepthMode : std::uint8_t {
    TestWrite,
    Test,
    None,
    Equal,
};

struct PipelineKey {
    Shader shader;
    DepthMode depth;
    bool blend;
    UINT rtv_count;
    std::array<DXGI_FORMAT, 8> rtv_format;
    DXGI_FORMAT dsv_format;
    UINT samples;

    bool operator<(const PipelineKey& other) const {
        return std::memcmp(this, &other, sizeof(PipelineKey)) < 0;
    }
};

struct Mesh {
    ComPtr<ID3D12Resource> vertices;
    ComPtr<ID3D12Resource> indices;
    UINT vertex_count = 0;
    UINT index_count = 0;
    MeshData pending;
    bool uploaded = false;
};

struct Texture {
    ComPtr<ID3D12Resource> resource;
    UINT descriptor = 0;
    TextureData pending;
    bool uploaded = false;
};

struct Slot {
    ComPtr<ID3D12CommandAllocator> allocator;
    std::array<ComPtr<ID3D12GraphicsCommandList>, kListsPerSlot> lists;
    std::size_t lists_used = 0;
    ComPtr<ID3D12Resource> upload;
    std::uint8_t* mapped = nullptr;
    UINT64 capacity = 0;
    UINT64 used = 0;
    UINT64 fence_value = 0;
    // released once the gpu is past this slot
    std::vector<ComPtr<ID3D12Resource>> garbage;
};

struct Offscreen {
    ComPtr<ID3D12Resource> color;
    ComPtr<ID3D12Resource> depth;
    ComPtr<ID3D12DescriptorHeap> rtv_heap;
    ComPtr<ID3D12DescriptorHeap> dsv_heap;
    UINT width = 0;
    UINT height = 0;
};

struct State {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3DBlob> vertex_shader;
    ComPtr<ID3DBlob> forward_shader;
    ComPtr<ID3DBlob> gbuffer_shader;
    ComPtr<ID3DBlob> fullscreen_shader;
    ComPtr<ID3DBlob> composite_shader;
    std::map<PipelineKey, ComPtr<ID3D12PipelineState>> pipelines;
    ComPtr<ID3D12DescriptorHeap> heap;
    UINT descriptor_size = 0;
    std::vector<UINT> free_descriptors;
    ComPtr<ID3D12Resource> white;
    bool white_uploaded = false;
    std::array<Slot, kSlots> slots;
    std::size_t slot_index = 0;
    bool in_round = false;
    ComPtr<ID3D12Fence> fence;
    HANDLE fence_event = nullptr;
    UINT64 fence_counter = 0;
    std::unordered_map<std::uint32_t, Mesh> meshes;
    std::unordered_map<std::uint32_t, Texture> textures;
    Offscreen layer;
    // the packet uploaded in this round, shared by its passes
    const Packet* uploaded_packet = nullptr;
    D3D12_VERTEX_BUFFER_VIEW packet_vertices{};
    D3D12_INDEX_BUFFER_VIEW packet_indices{};
    bool ready = false;
};

State state;

// requests from other threads
std::mutex pending_mutex;
std::vector<std::pair<std::uint32_t, MeshData>> pending_meshes;
std::vector<std::uint32_t> pending_mesh_deletes;
std::vector<std::pair<std::uint32_t, TextureData>> pending_textures;
std::vector<std::uint32_t> pending_texture_deletes;

bool compile(const char* entry, const char* target, ComPtr<ID3DBlob>& out) {
    ComPtr<ID3DBlob> errors;
    if (FAILED(D3DCompile(shaders::kSource, std::strlen(shaders::kSource), "scene", nullptr, nullptr, entry, target,
                          D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &out, &errors))) {
        log::error(std::format("scene: shader {} doesn't compile: {}", entry,
                               errors ? static_cast<const char*>(errors->GetBufferPointer()) : "no message"));
        return false;
    }
    return true;
}

bool create_root() {
    D3D12_DESCRIPTOR_RANGE ranges[2]{};
    for (UINT index = 0; index < 2; ++index) {
        ranges[index].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        ranges[index].NumDescriptors = 1;
        ranges[index].BaseShaderRegister = index;
        ranges[index].OffsetInDescriptorsFromTableStart = 0;
    }
    D3D12_ROOT_PARAMETER parameters[4]{};
    parameters[kFrameParameter].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    parameters[kFrameParameter].Descriptor.ShaderRegister = 0;
    parameters[kFrameParameter].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    parameters[kDrawParameter].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    parameters[kDrawParameter].Constants.ShaderRegister = 1;
    parameters[kDrawParameter].Constants.Num32BitValues = kDrawConstants;
    parameters[kDrawParameter].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    for (UINT index = 0; index < 2; ++index) {
        D3D12_ROOT_PARAMETER& table = parameters[kTextureParameter + index];
        table.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        table.DescriptorTable.NumDescriptorRanges = 1;
        table.DescriptorTable.pDescriptorRanges = &ranges[index];
        table.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    }
    D3D12_STATIC_SAMPLER_DESC sampler{};
    sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    sampler.MaxLOD = D3D12_FLOAT32_MAX;
    sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    D3D12_ROOT_SIGNATURE_DESC desc{};
    desc.NumParameters = 4;
    desc.pParameters = parameters;
    desc.NumStaticSamplers = 1;
    desc.pStaticSamplers = &sampler;
    desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    ComPtr<ID3DBlob> blob;
    ComPtr<ID3DBlob> errors;
    if (FAILED(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors))) {
        return false;
    }
    return SUCCEEDED(state.device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(),
                                                       IID_PPV_ARGS(&state.root)));
}

D3D12_CPU_DESCRIPTOR_HANDLE cpu_descriptor(UINT index) {
    D3D12_CPU_DESCRIPTOR_HANDLE handle = state.heap->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<SIZE_T>(index) * state.descriptor_size;
    return handle;
}

D3D12_GPU_DESCRIPTOR_HANDLE gpu_descriptor(UINT index) {
    D3D12_GPU_DESCRIPTOR_HANDLE handle = state.heap->GetGPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<UINT64>(index) * state.descriptor_size;
    return handle;
}

ComPtr<ID3D12Resource> create_buffer(UINT64 size, D3D12_HEAP_TYPE type, D3D12_RESOURCE_STATES initial) {
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = type;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = std::max<UINT64>(size, 256);
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> resource;
    if (FAILED(state.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, initial, nullptr,
                                                     IID_PPV_ARGS(&resource)))) {
        return nullptr;
    }
    return resource;
}

ComPtr<ID3D12Resource> create_texture_resource(UINT width, UINT height, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags,
                                               D3D12_RESOURCE_STATES initial, const D3D12_CLEAR_VALUE* clear) {
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = width;
    desc.Height = height;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.Flags = flags;
    ComPtr<ID3D12Resource> resource;
    if (FAILED(state.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, initial, clear,
                                                     IID_PPV_ARGS(&resource)))) {
        return nullptr;
    }
    return resource;
}

void wait_for(UINT64 value) {
    if (state.fence != nullptr && state.fence->GetCompletedValue() < value) {
        state.fence->SetEventOnCompletion(value, state.fence_event);
        WaitForSingleObject(state.fence_event, 1000);
    }
}

Slot& slot() {
    return state.slots[state.slot_index % kSlots];
}

// the first list of a round takes the next slot, once the gpu is done with it
bool begin_round() {
    if (state.in_round) {
        return true;
    }
    state.slot_index++;
    Slot& current = slot();
    wait_for(current.fence_value);
    current.garbage.clear();
    if (FAILED(current.allocator->Reset())) {
        return false;
    }
    current.lists_used = 0;
    current.used = 0;
    state.uploaded_packet = nullptr;
    state.in_round = true;
    return true;
}

// room in the slot's upload buffer; a full one is replaced by a bigger one, kept alive with the slot
std::uint8_t* allocate(UINT64 size, UINT64 alignment, D3D12_GPU_VIRTUAL_ADDRESS& address, UINT64& offset) {
    Slot& current = slot();
    UINT64 start = (current.used + alignment - 1) / alignment * alignment;
    if (start + size > current.capacity) {
        UINT64 capacity = std::max<UINT64>(kInitialUpload, current.capacity);
        while (capacity < size + alignment) {
            capacity *= 2;
        }
        if (current.capacity != 0) {
            capacity *= 2;
            current.garbage.push_back(current.upload);
        }
        ComPtr<ID3D12Resource> buffer =
            create_buffer(capacity, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
        void* mapped = nullptr;
        if (buffer == nullptr || FAILED(buffer->Map(0, nullptr, &mapped))) {
            return nullptr;
        }
        current.upload = buffer;
        current.mapped = static_cast<std::uint8_t*>(mapped);
        current.capacity = capacity;
        start = 0;
    }
    current.used = start + size;
    offset = start;
    address = current.upload->GetGPUVirtualAddress() + start;
    return current.mapped + start;
}

ID3D12GraphicsCommandList* open_list() {
    if (!begin_round()) {
        return nullptr;
    }
    Slot& current = slot();
    if (current.lists_used >= kListsPerSlot) {
        return nullptr;
    }
    ComPtr<ID3D12GraphicsCommandList>& list = current.lists[current.lists_used];
    if (list == nullptr) {
        if (FAILED(state.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, current.allocator.Get(), nullptr,
                                                   IID_PPV_ARGS(&list)))) {
            return nullptr;
        }
    } else if (FAILED(list->Reset(current.allocator.Get(), nullptr))) {
        return nullptr;
    }
    current.lists_used++;
    return list.Get();
}

void transition(ID3D12GraphicsCommandList* list, ID3D12Resource* resource, D3D12_RESOURCE_STATES before,
                D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    list->ResourceBarrier(1, &barrier);
}

void upload_texture(ID3D12GraphicsCommandList* list, ID3D12Resource* resource, const TextureData& data) {
    const D3D12_RESOURCE_DESC desc = resource->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT rows = 0;
    UINT64 row_size = 0;
    UINT64 total = 0;
    state.device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, &rows, &row_size, &total);
    D3D12_GPU_VIRTUAL_ADDRESS address = 0;
    UINT64 offset = 0;
    std::uint8_t* target = allocate(total, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT, address, offset);
    if (target == nullptr) {
        return;
    }
    const std::size_t source_pitch = static_cast<std::size_t>(data.width) * 4;
    for (UINT row = 0; row < rows; ++row) {
        std::memcpy(target + static_cast<std::size_t>(row) * footprint.Footprint.RowPitch,
                    data.pixels.data() + row * source_pitch, source_pitch);
    }
    footprint.Offset = offset;
    D3D12_TEXTURE_COPY_LOCATION destination{};
    destination.pResource = resource;
    destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    D3D12_TEXTURE_COPY_LOCATION source{};
    source.pResource = slot().upload.Get();
    source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    source.PlacedFootprint = footprint;
    list->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
    transition(list, resource, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}

void write_srv(ID3D12Resource* resource, DXGI_FORMAT format, UINT descriptor) {
    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Format = format;
    view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.Texture2D.MipLevels = 1;
    state.device->CreateShaderResourceView(resource, &view, cpu_descriptor(descriptor));
}

// what other threads asked for since the last list
void apply_pending(ID3D12GraphicsCommandList* list) {
    std::vector<std::pair<std::uint32_t, MeshData>> meshes;
    std::vector<std::uint32_t> mesh_deletes;
    std::vector<std::pair<std::uint32_t, TextureData>> textures;
    std::vector<std::uint32_t> texture_deletes;
    {
        std::lock_guard lock(pending_mutex);
        meshes.swap(pending_meshes);
        mesh_deletes.swap(pending_mesh_deletes);
        textures.swap(pending_textures);
        texture_deletes.swap(pending_texture_deletes);
    }
    // ids are never reused, so a mesh made and freed between two lists is made first, then freed
    for (auto& [id, data] : meshes) {
        Mesh& mesh = state.meshes[id];
        if (mesh.vertices != nullptr) {
            slot().garbage.push_back(mesh.vertices);
            slot().garbage.push_back(mesh.indices);
        }
        mesh = {};
        mesh.pending = std::move(data);
    }
    for (auto& [id, data] : textures) {
        Texture& texture = state.textures[id];
        if (texture.resource != nullptr) {
            slot().garbage.push_back(texture.resource);
        } else if (!state.free_descriptors.empty()) {
            texture.descriptor = state.free_descriptors.back();
            state.free_descriptors.pop_back();
        } else {
            state.textures.erase(id);
            log::warning("scene: no room for another texture");
            continue;
        }
        texture.resource = nullptr;
        texture.uploaded = false;
        texture.pending = std::move(data);
    }
    for (const std::uint32_t id : mesh_deletes) {
        const auto found = state.meshes.find(id);
        if (found != state.meshes.end()) {
            slot().garbage.push_back(found->second.vertices);
            slot().garbage.push_back(found->second.indices);
            state.meshes.erase(found);
        }
    }
    for (const std::uint32_t id : texture_deletes) {
        const auto found = state.textures.find(id);
        if (found != state.textures.end()) {
            slot().garbage.push_back(found->second.resource);
            state.free_descriptors.push_back(found->second.descriptor);
            state.textures.erase(found);
        }
    }
    if (!state.white_uploaded && state.white != nullptr) {
        TextureData white{1, 1, {255, 255, 255, 255}};
        upload_texture(list, state.white.Get(), white);
        state.white_uploaded = true;
    }
    for (auto& [id, texture] : state.textures) {
        if (texture.uploaded || texture.pending.width == 0) {
            continue;
        }
        texture.resource =
            create_texture_resource(texture.pending.width, texture.pending.height, DXGI_FORMAT_R8G8B8A8_UNORM,
                                    D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
        if (texture.resource == nullptr) {
            continue;
        }
        upload_texture(list, texture.resource.Get(), texture.pending);
        write_srv(texture.resource.Get(), DXGI_FORMAT_R8G8B8A8_UNORM, texture.descriptor);
        texture.pending = {};
        texture.uploaded = true;
    }
    for (auto& [id, mesh] : state.meshes) {
        if (mesh.uploaded || mesh.pending.vertices.empty()) {
            continue;
        }
        const UINT64 vertex_bytes = mesh.pending.vertices.size() * sizeof(Vertex);
        const UINT64 index_bytes = mesh.pending.indices.size() * sizeof(std::uint32_t);
        mesh.vertices = create_buffer(vertex_bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COPY_DEST);
        mesh.indices = create_buffer(index_bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_GPU_VIRTUAL_ADDRESS address = 0;
        UINT64 vertex_offset = 0;
        UINT64 index_offset = 0;
        std::uint8_t* vertices = allocate(vertex_bytes, 16, address, vertex_offset);
        if (vertices == nullptr || mesh.vertices == nullptr || mesh.indices == nullptr) {
            continue;
        }
        std::memcpy(vertices, mesh.pending.vertices.data(), vertex_bytes);
        list->CopyBufferRegion(mesh.vertices.Get(), 0, slot().upload.Get(), vertex_offset, vertex_bytes);
        std::uint8_t* indices = allocate(index_bytes, 16, address, index_offset);
        if (indices == nullptr) {
            continue;
        }
        std::memcpy(indices, mesh.pending.indices.data(), index_bytes);
        list->CopyBufferRegion(mesh.indices.Get(), 0, slot().upload.Get(), index_offset, index_bytes);
        transition(list, mesh.vertices.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
                   D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
        transition(list, mesh.indices.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_INDEX_BUFFER);
        mesh.vertex_count = static_cast<UINT>(mesh.pending.vertices.size());
        mesh.index_count = static_cast<UINT>(mesh.pending.indices.size());
        mesh.pending = {};
        mesh.uploaded = true;
    }
}

ID3D12PipelineState* pipeline(const PipelineKey& key) {
    const auto found = state.pipelines.find(key);
    if (found != state.pipelines.end()) {
        return found->second.Get();
    }
    static constexpr D3D12_INPUT_ELEMENT_DESC kLayout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 32, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"BLENDINDICES", 0, DXGI_FORMAT_R32_UINT, 0, 44, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};
    desc.pRootSignature = state.root.Get();
    const bool fullscreen = key.shader == Shader::Composite;
    ID3DBlob* vertex = fullscreen ? state.fullscreen_shader.Get() : state.vertex_shader.Get();
    ID3DBlob* pixel = key.shader == Shader::GBuffer ? state.gbuffer_shader.Get()
        : fullscreen                                ? state.composite_shader.Get()
                                                    : state.forward_shader.Get();
    desc.VS = {vertex->GetBufferPointer(), vertex->GetBufferSize()};
    desc.PS = {pixel->GetBufferPointer(), pixel->GetBufferSize()};
    if (!fullscreen) {
        desc.InputLayout = {kLayout, static_cast<UINT>(std::size(kLayout))};
    }
    for (UINT index = 0; index < key.rtv_count; ++index) {
        D3D12_RENDER_TARGET_BLEND_DESC& blend = desc.BlendState.RenderTarget[index];
        blend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        if (key.blend && index == 0) {
            blend.BlendEnable = TRUE;
            blend.SrcBlend = D3D12_BLEND_SRC_ALPHA;
            blend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
            blend.BlendOp = D3D12_BLEND_OP_ADD;
            blend.SrcBlendAlpha = D3D12_BLEND_ZERO;
            blend.DestBlendAlpha = D3D12_BLEND_ONE;
            blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        }
        desc.RTVFormats[index] = key.rtv_format[index];
    }
    desc.BlendState.IndependentBlendEnable = TRUE;
    desc.SampleMask = UINT_MAX;
    desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    desc.RasterizerState.DepthClipEnable = TRUE;
    desc.RasterizerState.MultisampleEnable = key.samples > 1;
    desc.DepthStencilState.DepthEnable = key.depth != DepthMode::None;
    desc.DepthStencilState.DepthWriteMask =
        key.depth == DepthMode::TestWrite ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
    desc.DepthStencilState.DepthFunc =
        key.depth == DepthMode::Equal ? D3D12_COMPARISON_FUNC_EQUAL : D3D12_COMPARISON_FUNC_LESS_EQUAL;
    desc.DSVFormat = key.dsv_format;
    desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    desc.NumRenderTargets = key.rtv_count;
    desc.SampleDesc.Count = key.samples;
    ComPtr<ID3D12PipelineState> created;
    if (FAILED(state.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&created)))) {
        log::warning(std::format("scene: no pipeline for {} targets, format {}, depth {}, {} samples", key.rtv_count,
                                 static_cast<int>(key.rtv_format[0]), static_cast<int>(key.dsv_format), key.samples));
        state.pipelines[key] = nullptr;
        return nullptr;
    }
    state.pipelines[key] = created;
    return created.Get();
}

PipelineKey key_for(Shader shader, DepthMode depth, bool blend, const Targets& targets) {
    PipelineKey key{};
    key.shader = shader;
    key.depth = targets.dsv_format == DXGI_FORMAT_UNKNOWN ? DepthMode::None : depth;
    key.blend = blend;
    key.rtv_count = targets.rtv_count;
    key.rtv_format = targets.rtv_format;
    key.dsv_format = targets.dsv_format;
    key.samples = std::max<UINT>(targets.samples, 1);
    return key;
}

std::array<float, 4> offset(const std::array<double, 3>& from, const std::array<double, 3>& to) {
    return {static_cast<float>(from[0] - to[0]), static_cast<float>(from[1] - to[1]),
            static_cast<float>(from[2] - to[2]), 0.0F};
}

D3D12_GPU_VIRTUAL_ADDRESS frame_constants(const Targets& targets, const View& view,
                                          const std::array<double, 3>& origin) {
    FrameConstants constants{};
    constants.view_projection = view.view_projection;
    constants.stable_view_projection = view.stable_view_projection;
    constants.previous_view_projection = view.previous_view_projection;
    constants.origin_offset = offset(origin, view.origin);
    constants.previous_origin_offset = offset(origin, view.previous_origin);
    const float width = static_cast<float>(std::max<UINT>(targets.width, 1));
    const float height = static_cast<float>(std::max<UINT>(targets.height, 1));
    constants.viewport = {width, height, 1.0F / width, 1.0F / height};
    constants.camera_right = {view.right[0], view.right[1], view.right[2], 0.0F};
    constants.camera_up = {view.up[0], view.up[1], view.up[2], 0.0F};
    constants.fog_range = {view.fog_start, view.fog_end, 0.0F, 0.0F};
    constants.light = {view.sky_light, 0.0F, 0.0F, 0.0F};
    D3D12_GPU_VIRTUAL_ADDRESS address = 0;
    UINT64 unused = 0;
    std::uint8_t* target = allocate(sizeof(constants), 256, address, unused);
    if (target == nullptr) {
        return 0;
    }
    std::memcpy(target, &constants, sizeof(constants));
    return address;
}

bool upload_packet(const Packet& packet) {
    if (state.uploaded_packet == &packet) {
        return true;
    }
    const UINT64 vertex_bytes = packet.vertices.size() * sizeof(Vertex);
    const UINT64 index_bytes = packet.indices.size() * sizeof(std::uint32_t);
    D3D12_GPU_VIRTUAL_ADDRESS vertex_address = 0;
    D3D12_GPU_VIRTUAL_ADDRESS index_address = 0;
    UINT64 unused = 0;
    std::uint8_t* vertices = allocate(std::max<UINT64>(vertex_bytes, 16), 16, vertex_address, unused);
    std::uint8_t* indices = allocate(std::max<UINT64>(index_bytes, 16), 16, index_address, unused);
    if (vertices == nullptr || indices == nullptr) {
        return false;
    }
    if (vertex_bytes != 0) {
        std::memcpy(vertices, packet.vertices.data(), vertex_bytes);
    }
    if (index_bytes != 0) {
        std::memcpy(indices, packet.indices.data(), index_bytes);
    }
    state.packet_vertices = {vertex_address, static_cast<UINT>(std::max<UINT64>(vertex_bytes, 16)), sizeof(Vertex)};
    state.packet_indices = {index_address, static_cast<UINT>(std::max<UINT64>(index_bytes, 16)), DXGI_FORMAT_R32_UINT};
    state.uploaded_packet = &packet;
    return true;
}

void bind(ID3D12GraphicsCommandList* list, const Targets& targets, D3D12_GPU_VIRTUAL_ADDRESS frame) {
    ID3D12DescriptorHeap* heaps[] = {state.heap.Get()};
    list->SetDescriptorHeaps(1, heaps);
    list->SetGraphicsRootSignature(state.root.Get());
    list->SetGraphicsRootConstantBufferView(kFrameParameter, frame);
    list->SetGraphicsRootDescriptorTable(kTextureParameter, gpu_descriptor(kWhiteDescriptor));
    list->SetGraphicsRootDescriptorTable(kFarParameter, gpu_descriptor(kFarDescriptor));
    list->OMSetRenderTargets(targets.rtv_count, targets.rtv.data(), FALSE,
                             targets.dsv_format != DXGI_FORMAT_UNKNOWN ? &targets.dsv : nullptr);
    const D3D12_VIEWPORT viewport{0.0F, 0.0F, static_cast<float>(targets.width), static_cast<float>(targets.height),
                                  0.0F, 1.0F};
    const D3D12_RECT scissor{0, 0, static_cast<LONG>(targets.width), static_cast<LONG>(targets.height)};
    list->RSSetViewports(1, &viewport);
    list->RSSetScissorRects(1, &scissor);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}

void draw_batch(ID3D12GraphicsCommandList* list, const Batch& batch, std::uint32_t extra_flags) {
    DrawConstants constants{};
    constants.model = batch.model;
    constants.tint = batch.tint;
    constants.material = {batch.material.metalness, batch.material.emissive, batch.material.roughness,
                          batch.material.subsurface};
    std::uint32_t flags = extra_flags;
    if (batch.shading == Shading::Lit) {
        flags |= kLit;
    }
    if (batch.alpha_clip) {
        flags |= kAlphaClip;
    }
    if (batch.fog) {
        flags |= kFog;
    }
    D3D12_GPU_DESCRIPTOR_HANDLE texture = gpu_descriptor(kWhiteDescriptor);
    if (batch.texture != 0) {
        const auto found = state.textures.find(batch.texture);
        if (found == state.textures.end() || !found->second.uploaded) {
            return;
        }
        texture = gpu_descriptor(found->second.descriptor);
        flags |= kTextured;
    }
    constants.flags = {flags, 0, 0, 0};
    list->SetGraphicsRoot32BitConstants(kDrawParameter, kDrawConstants, &constants, 0);
    list->SetGraphicsRootDescriptorTable(kTextureParameter, texture);
    if (batch.mesh == 0) {
        list->DrawIndexedInstanced(batch.index_count, 1, batch.first_index, 0, 0);
        return;
    }
    const auto found = state.meshes.find(batch.mesh);
    if (found == state.meshes.end() || !found->second.uploaded) {
        return;
    }
    const Mesh& mesh = found->second;
    const D3D12_VERTEX_BUFFER_VIEW vertices{mesh.vertices->GetGPUVirtualAddress(),
                                            mesh.vertex_count * static_cast<UINT>(sizeof(Vertex)), sizeof(Vertex)};
    const D3D12_INDEX_BUFFER_VIEW indices{mesh.indices->GetGPUVirtualAddress(),
                                          mesh.index_count * static_cast<UINT>(sizeof(std::uint32_t)),
                                          DXGI_FORMAT_R32_UINT};
    list->IASetVertexBuffers(0, 1, &vertices);
    list->IASetIndexBuffer(&indices);
    list->DrawIndexedInstanced(mesh.index_count, 1, 0, 0, 0);
    list->IASetVertexBuffers(0, 1, &state.packet_vertices);
    list->IASetIndexBuffer(&state.packet_indices);
}

}

bool init(ID3D12Device* device) {
    if (state.ready) {
        return true;
    }
    state.device = device;
    if (!compile("vertex_main", "vs_5_0", state.vertex_shader) ||
        !compile("forward_main", "ps_5_0", state.forward_shader) ||
        !compile("gbuffer_main", "ps_5_0", state.gbuffer_shader) ||
        !compile("fullscreen_main", "vs_5_0", state.fullscreen_shader) ||
        !compile("composite_main", "ps_5_0", state.composite_shader) || !create_root()) {
        state = {};
        return false;
    }
    D3D12_DESCRIPTOR_HEAP_DESC heap{};
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heap.NumDescriptors = kDescriptors;
    heap.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (FAILED(device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&state.heap))) ||
        FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&state.fence)))) {
        state = {};
        return false;
    }
    state.descriptor_size = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    for (UINT index = kDescriptors; index > kFirstTextureDescriptor; --index) {
        state.free_descriptors.push_back(index - 1);
    }
    for (Slot& each : state.slots) {
        if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&each.allocator)))) {
            state = {};
            return false;
        }
    }
    state.white = create_texture_resource(1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_NONE,
                                          D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
    if (state.white == nullptr) {
        state = {};
        return false;
    }
    write_srv(state.white.Get(), DXGI_FORMAT_R8G8B8A8_UNORM, kWhiteDescriptor);
    write_srv(state.white.Get(), DXGI_FORMAT_R8G8B8A8_UNORM, kFarDescriptor);
    state.fence_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    state.ready = true;
    log::info("scene: renderer ready");
    return true;
}

void shutdown() {
    if (!state.ready) {
        return;
    }
    wait_for(state.fence_counter);
    if (state.fence_event != nullptr) {
        CloseHandle(state.fence_event);
    }
    state = {};
    std::lock_guard lock(pending_mutex);
    pending_meshes.clear();
    pending_mesh_deletes.clear();
    pending_textures.clear();
    pending_texture_deletes.clear();
}

bool ready() {
    return state.ready;
}

bool wants(Pass pass, const Batch& batch, bool deferred) {
    if (batch.depth == Depth::Far) {
        return false;
    }
    // the deferred lighting only takes opaque geometry the terrain can hide
    const bool lit_by_game =
        deferred && batch.shading == Shading::Lit && batch.depth == Depth::Occluded && !batch.translucent;
    return pass == Pass::GBuffer ? lit_by_game : !lit_by_game;
}

ID3D12CommandList* record(Pass pass, const Targets& targets, const View& view, const Packet& packet, bool deferred) {
    if (!state.ready || targets.rtv_count == 0 || targets.width == 0) {
        return nullptr;
    }
    std::vector<const Batch*> opaque;
    std::vector<const Batch*> blended;
    std::vector<const Batch*> xray;
    for (const Batch& batch : packet.batches) {
        if (!wants(pass, batch, deferred)) {
            continue;
        }
        if (batch.depth == Depth::XRay) {
            xray.push_back(&batch);
        } else if (batch.translucent) {
            blended.push_back(&batch);
        } else {
            opaque.push_back(&batch);
        }
    }
    if (opaque.empty() && blended.empty() && xray.empty()) {
        return nullptr;
    }
    ID3D12GraphicsCommandList* list = open_list();
    if (list == nullptr) {
        return nullptr;
    }
    apply_pending(list);
    const D3D12_GPU_VIRTUAL_ADDRESS frame = frame_constants(targets, view, packet.origin);
    if (frame == 0 || !upload_packet(packet)) {
        list->Close();
        return list;
    }
    bind(list, targets, frame);
    list->IASetVertexBuffers(0, 1, &state.packet_vertices);
    list->IASetIndexBuffer(&state.packet_indices);
    const auto by_distance = [](const Batch* a, const Batch* b) {
        return a->distance > b->distance;
    };
    std::stable_sort(blended.begin(), blended.end(), by_distance);
    std::stable_partition(xray.begin(), xray.end(), [](const Batch* batch) {
        return !batch->translucent;
    });
    // the colors are given in srgb, a deferred frame blends in linear light
    const std::uint32_t extra = deferred && pass == Pass::Forward ? kLinear : 0;
    const Shader shader = pass == Pass::GBuffer ? Shader::GBuffer : Shader::Forward;
    ID3D12PipelineState* current = nullptr;
    const auto draw_all = [&](const std::vector<const Batch*>& batches, DepthMode depth, bool blend) {
        ID3D12PipelineState* wanted = pipeline(key_for(shader, depth, blend, targets));
        if (wanted == nullptr) {
            return;
        }
        if (wanted != current) {
            list->SetPipelineState(wanted);
            current = wanted;
        }
        for (const Batch* batch : batches) {
            draw_batch(list, *batch, extra);
        }
    };
    draw_all(opaque, DepthMode::TestWrite, false);
    draw_all(blended, DepthMode::Test, true);
    std::vector<const Batch*> xray_opaque;
    std::vector<const Batch*> xray_blended;
    for (const Batch* batch : xray) {
        (batch->translucent ? xray_blended : xray_opaque).push_back(batch);
    }
    draw_all(xray_opaque, DepthMode::None, false);
    draw_all(xray_blended, DepthMode::None, true);
    list->Close();
    return list;
}

ID3D12CommandList* record_far(const Targets& targets, const View& view, const Packet& packet, bool deferred) {
    if (!state.ready || !packet.has_far || targets.rtv_count == 0 || targets.width == 0 ||
        targets.dsv_format == DXGI_FORMAT_UNKNOWN) {
        return nullptr;
    }
    ID3D12GraphicsCommandList* list = open_list();
    if (list == nullptr) {
        return nullptr;
    }
    apply_pending(list);
    Offscreen& layer = state.layer;
    if (layer.width != targets.width || layer.height != targets.height || layer.color == nullptr) {
        if (layer.color != nullptr) {
            slot().garbage.push_back(layer.color);
            slot().garbage.push_back(layer.depth);
        }
        D3D12_CLEAR_VALUE clear_color{};
        clear_color.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        D3D12_CLEAR_VALUE clear_depth{};
        clear_depth.Format = DXGI_FORMAT_D32_FLOAT;
        clear_depth.DepthStencil.Depth = 1.0F;
        layer.color = create_texture_resource(targets.width, targets.height, DXGI_FORMAT_R8G8B8A8_UNORM,
                                              D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
                                              D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear_color);
        layer.depth = create_texture_resource(targets.width, targets.height, DXGI_FORMAT_D32_FLOAT,
                                              D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL, D3D12_RESOURCE_STATE_DEPTH_WRITE,
                                              &clear_depth);
        if (layer.rtv_heap == nullptr) {
            D3D12_DESCRIPTOR_HEAP_DESC heap{};
            heap.NumDescriptors = 1;
            heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
            state.device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&layer.rtv_heap));
            heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
            state.device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&layer.dsv_heap));
        }
        if (layer.color == nullptr || layer.depth == nullptr || layer.rtv_heap == nullptr ||
            layer.dsv_heap == nullptr) {
            layer = {};
            list->Close();
            return list;
        }
        state.device->CreateRenderTargetView(layer.color.Get(), nullptr,
                                             layer.rtv_heap->GetCPUDescriptorHandleForHeapStart());
        state.device->CreateDepthStencilView(layer.depth.Get(), nullptr,
                                             layer.dsv_heap->GetCPUDescriptorHandleForHeapStart());
        write_srv(layer.color.Get(), DXGI_FORMAT_R8G8B8A8_UNORM, kFarDescriptor);
        layer.width = targets.width;
        layer.height = targets.height;
    }
    Targets offscreen{};
    offscreen.rtv_count = 1;
    offscreen.rtv[0] = layer.rtv_heap->GetCPUDescriptorHandleForHeapStart();
    offscreen.rtv_format[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    offscreen.dsv = layer.dsv_heap->GetCPUDescriptorHandleForHeapStart();
    offscreen.dsv_format = DXGI_FORMAT_D32_FLOAT;
    offscreen.samples = 1;
    offscreen.width = targets.width;
    offscreen.height = targets.height;
    View far_view = view;
    far_view.view_projection = view.far_view_projection;
    far_view.fog_start = std::max(view.game_far * 0.75F, 16.0F);
    far_view.fog_end =
        std::max(packet.far_fog_end > 0.0F ? packet.far_fog_end : view.game_far * 4.0F, far_view.fog_start + 16.0F);
    const D3D12_GPU_VIRTUAL_ADDRESS frame = frame_constants(offscreen, far_view, packet.origin);
    ID3D12PipelineState* terrain = pipeline(key_for(Shader::Forward, DepthMode::TestWrite, false, offscreen));
    ID3D12PipelineState* composite = pipeline(key_for(Shader::Composite, DepthMode::Equal, true, targets));
    if (frame == 0 || terrain == nullptr || composite == nullptr || !upload_packet(packet)) {
        list->Close();
        return list;
    }
    transition(list, layer.color.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    constexpr float kClear[4] = {0.0F, 0.0F, 0.0F, 0.0F};
    list->ClearRenderTargetView(offscreen.rtv[0], kClear, 0, nullptr);
    list->ClearDepthStencilView(offscreen.dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0F, 0, 0, nullptr);
    bind(list, offscreen, frame);
    list->SetPipelineState(terrain);
    list->IASetVertexBuffers(0, 1, &state.packet_vertices);
    list->IASetIndexBuffer(&state.packet_indices);
    for (const Batch& batch : packet.batches) {
        if (batch.depth == Depth::Far) {
            Batch faded = batch;
            faded.fog = true;
            draw_batch(list, faded, 0);
        }
    }
    transition(list, layer.color.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    bind(list, targets, frame);
    list->SetPipelineState(composite);
    list->SetGraphicsRootDescriptorTable(kFarParameter, gpu_descriptor(kFarDescriptor));
    // the layer was drawn in srgb, a deferred frame takes linear light
    DrawConstants constants{};
    constants.flags = {deferred ? kLinear : 0U, 0, 0, 0};
    list->SetGraphicsRoot32BitConstants(kDrawParameter, kDrawConstants, &constants, 0);
    list->DrawInstanced(3, 1, 0, 0);
    list->Close();
    return list;
}

void submitted(ID3D12CommandQueue* queue) {
    if (!state.in_round) {
        return;
    }
    queue->Signal(state.fence.Get(), ++state.fence_counter);
    slot().fence_value = state.fence_counter;
    state.in_round = false;
}

void create_mesh(std::uint32_t id, MeshData data) {
    std::lock_guard lock(pending_mutex);
    pending_meshes.emplace_back(id, std::move(data));
}

void destroy_mesh(std::uint32_t id) {
    std::lock_guard lock(pending_mutex);
    pending_mesh_deletes.push_back(id);
}

void create_texture(std::uint32_t id, TextureData data) {
    std::lock_guard lock(pending_mutex);
    pending_textures.emplace_back(id, std::move(data));
}

void destroy_texture(std::uint32_t id) {
    std::lock_guard lock(pending_mutex);
    pending_texture_deletes.push_back(id);
}

}
