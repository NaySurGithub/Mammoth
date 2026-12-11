#include "render/scene/Scene.hpp"

#include "Log.hpp"
#include "render/GameCamera.hpp"
#include "render/ImGuiBridge.hpp"
#include "render/Overlay.hpp"
#include "render/World.hpp"
#include "render/scene/Renderer.hpp"

#include <imgui.h>
#include <imgui_internal.h>
#include <stb_image.h>

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

namespace mammoth::render::scene {
namespace {

// same ops as Mammoth.API/src/mammoth/render/Scene.php, Mesh.php and Texture.php
enum class Op : int {
    Line = 1,
    Box = 2,
    FilledBox = 3,
    Triangle = 4,
    Quad = 5,
    Text = 6,
    Image = 7,
    EntityBox = 8,
    FarFog = 9,
    MeshCreate = 20,
    MeshDestroy = 21,
    MeshDraw = 22,
    TextureCreate = 30,
    TextureLoad = 31,
    TextureDestroy = 32,
};

// php's mesh vertex: position, normal, uv as floats, then the color as ImGui::Col32
constexpr std::size_t kMeshVertexBytes = 36;
constexpr std::size_t kMaxMeshVertices = 4U << 20;
constexpr std::size_t kMaxTextureSide = 4096;
constexpr std::size_t kMaxTextLength = 256;
constexpr std::uint32_t kFontTexture = 1;
constexpr std::uint32_t kFirstId = 16;
// the font is baked at this pixel size; text scale 1 draws it at its native size
constexpr float kFontPixels = 32.0F;
constexpr float kTextPixels = 16.0F;
// frames are built one per presented frame: an older packet means nothing draws anymore
constexpr auto kStale = std::chrono::milliseconds(250);

struct Font {
    bool tried = false;
    bool ready = false;
    std::unique_ptr<ImFontAtlas> atlas;
    ImFont* font = nullptr;
};

imgui_bridge::Writer writer;
std::string failure;
std::mutex packet_mutex;
SharedPacket published;
std::unique_ptr<Packet> building;
std::atomic<std::uint32_t> next_id{kFirstId};
std::unordered_set<std::uint32_t> meshes;
std::unordered_set<std::uint32_t> textures;
Font font;

Packet& packet() {
    if (building == nullptr) {
        throw std::runtime_error("the scene can only be drawn inside a RenderEvent");
    }
    return *building;
}

std::array<float, 3> relative(const std::array<double, 3>& point) {
    const Packet& current = packet();
    return {static_cast<float>(point[0] - current.origin[0]), static_cast<float>(point[1] - current.origin[1]),
            static_cast<float>(point[2] - current.origin[2])};
}

std::array<double, 3> point(imgui_bridge::Reader& in) {
    const double x = in.real();
    const double y = in.real();
    const double z = in.real();
    return {x, y, z};
}

Depth depth(imgui_bridge::Reader& in) {
    const std::int64_t mode = in.integer();
    if (mode == static_cast<int>(Depth::Far)) {
        packet().has_far = true;
        return Depth::Far;
    }
    return mode == static_cast<int>(Depth::XRay) ? Depth::XRay : Depth::Occluded;
}

Shading shading(imgui_bridge::Reader& in) {
    return in.integer() == static_cast<int>(Shading::Lit) ? Shading::Lit : Shading::Unlit;
}

bool translucent(std::uint32_t color) {
    return (color >> 24) < 255;
}

float distance_to(const std::array<float, 3>& center) {
    return center[0] * center[0] + center[1] * center[1] + center[2] * center[2];
}

// a batch for geometry about to be appended, merged into the last one when it draws the same way
Batch& batch_for(Depth depth, Shading shading, bool see_through, std::uint32_t texture, bool clip,
                 const std::array<float, 3>& center) {
    Packet& current = packet();
    const auto first = static_cast<std::uint32_t>(current.indices.size());
    if (!current.batches.empty() && !see_through) {
        Batch& last = current.batches.back();
        if (last.mesh == 0 && last.depth == depth && last.shading == shading && !last.translucent &&
            last.texture == texture && last.alpha_clip == clip && last.first_index + last.index_count == first) {
            return last;
        }
    }
    Batch& batch = current.batches.emplace_back();
    batch.first_index = first;
    batch.depth = depth;
    batch.shading = shading;
    batch.translucent = see_through;
    batch.texture = texture;
    batch.alpha_clip = clip;
    batch.distance = distance_to(center);
    return batch;
}

std::uint32_t add_vertex(const Vertex& vertex) {
    Packet& current = packet();
    current.vertices.push_back(vertex);
    return static_cast<std::uint32_t>(current.vertices.size() - 1);
}

void add_indices(Batch& batch, std::initializer_list<std::uint32_t> indices) {
    Packet& current = packet();
    current.indices.insert(current.indices.end(), indices);
    batch.index_count += static_cast<std::uint32_t>(indices.size());
}

std::array<float, 3> midpoint(const std::array<float, 3>& a, const std::array<float, 3>& b) {
    return {(a[0] + b[0]) * 0.5F, (a[1] + b[1]) * 0.5F, (a[2] + b[2]) * 0.5F};
}

void line(const std::array<double, 3>& from, const std::array<double, 3>& to, std::uint32_t color, float thickness,
          Depth mode) {
    const auto a = relative(from);
    const auto b = relative(to);
    Batch& batch = batch_for(mode, Shading::Unlit, translucent(color), 0, false, midpoint(a, b));
    const auto kind = static_cast<std::uint32_t>(Kind::Line);
    // the far end sees the line from the other side, so its sides swap to stay on the same edges
    const std::uint32_t first = add_vertex({a, b, {0, 0}, color, {-1.0F, thickness}, kind});
    add_vertex({a, b, {0, 0}, color, {1.0F, thickness}, kind});
    add_vertex({b, a, {1, 0}, color, {1.0F, thickness}, kind});
    add_vertex({b, a, {1, 0}, color, {-1.0F, thickness}, kind});
    add_indices(batch, {first, first + 1, first + 2, first + 1, first + 3, first + 2});
}

void box_lines(const std::array<double, 3>& low, const std::array<double, 3>& high, std::uint32_t color,
               float thickness, Depth mode) {
    static constexpr int kEdges[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7},
                                          {7, 6}, {6, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    const auto corner = [&](int index) {
        return std::array<double, 3>{index & 1 ? high[0] : low[0], index & 2 ? high[1] : low[1],
                                     index & 4 ? high[2] : low[2]};
    };
    for (const auto& edge : kEdges) {
        line(corner(edge[0]), corner(edge[1]), color, thickness, mode);
    }
}

void quad(const std::array<std::array<float, 3>, 4>& corners, const std::array<std::array<float, 2>, 4>& uvs,
          std::uint32_t color, std::uint32_t texture, Depth mode, Shading light, bool clip) {
    const std::array<float, 3> u{corners[1][0] - corners[0][0], corners[1][1] - corners[0][1],
                                 corners[1][2] - corners[0][2]};
    const std::array<float, 3> v{corners[3][0] - corners[0][0], corners[3][1] - corners[0][1],
                                 corners[3][2] - corners[0][2]};
    std::array<float, 3> normal{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    if (length > 1e-12F) {
        for (float& axis : normal) {
            axis /= length;
        }
    }
    const std::array<float, 3> center = midpoint(corners[0], corners[2]);
    Batch& batch = batch_for(mode, light, translucent(color), texture, clip, center);
    const auto kind = static_cast<std::uint32_t>(Kind::Triangle);
    const std::uint32_t first = add_vertex({corners[0], normal, uvs[0], color, {0, 0}, kind});
    add_vertex({corners[1], normal, uvs[1], color, {0, 0}, kind});
    add_vertex({corners[2], normal, uvs[2], color, {0, 0}, kind});
    add_vertex({corners[3], normal, uvs[3], color, {0, 0}, kind});
    add_indices(batch, {first, first + 1, first + 2, first, first + 2, first + 3});
}

void filled_box(const std::array<double, 3>& low, const std::array<double, 3>& high, std::uint32_t color, Depth mode,
                Shading light) {
    const auto l = relative(low);
    const auto h = relative(high);
    const auto c = [&](int index) {
        return std::array<float, 3>{index & 1 ? h[0] : l[0], index & 2 ? h[1] : l[1], index & 4 ? h[2] : l[2]};
    };
    // counter-clockwise seen from outside, so each face's normal points out
    static constexpr int kFaces[6][4] = {{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4},
                                         {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}};
    constexpr std::array<std::array<float, 2>, 4> kUvs = {{{0, 1}, {1, 1}, {1, 0}, {0, 0}}};
    for (const auto& face : kFaces) {
        quad({c(face[0]), c(face[1]), c(face[2]), c(face[3])}, kUvs, color, 0, mode, light, false);
    }
}

std::filesystem::path game_font() {
    wchar_t path[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, path, MAX_PATH) == 0) {
        return {};
    }
    return std::filesystem::path(path).parent_path() / "data" / "fonts" / "Mojangles.ttf";
}

// the game's own font, baked once into a texture of ours; ImGui's default font when the game has none
bool ensure_font() {
    if (font.tried) {
        return font.ready;
    }
    font.tried = true;
    font.atlas = std::make_unique<ImFontAtlas>();
    std::error_code error;
    const std::filesystem::path path = game_font();
    if (!path.empty() && std::filesystem::exists(path, error)) {
        font.font = font.atlas->AddFontFromFileTTF(path.string().c_str(), kFontPixels);
    }
    if (font.font == nullptr) {
        ImFontConfig config;
        config.SizePixels = kFontPixels;
        font.font = font.atlas->AddFontDefault(&config);
    }
    // ImGui bakes glyphs as they are asked for: every one text may use is baked before the atlas is uploaded
    if (font.font != nullptr) {
        if (ImFontBaked* baked = font.font->GetFontBaked(kFontPixels)) {
            for (ImWchar c = 32; c < 256; ++c) {
                baked->FindGlyph(c);
            }
        }
    }
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    font.atlas->GetTexDataAsRGBA32(&pixels, &width, &height);
    if (font.font == nullptr || pixels == nullptr || width <= 0 || height <= 0) {
        log::warning("scene: no font for world text");
        return false;
    }
    TextureData data;
    data.width = static_cast<std::uint32_t>(width);
    data.height = static_cast<std::uint32_t>(height);
    data.pixels.assign(pixels, pixels + static_cast<std::size_t>(width) * height * 4);
    renderer::create_texture(kFontTexture, std::move(data));
    font.ready = true;
    return true;
}

// screen sized text stays the same size at any distance like a name tag; world sized text is scale blocks tall
void text(const std::array<double, 3>& at, std::string_view content, std::uint32_t color, float scale, Depth mode,
          bool world_sized) {
    if (!ensure_font() || content.empty()) {
        return;
    }
    ImFontBaked* baked = font.font->GetFontBaked(kFontPixels);
    if (baked == nullptr) {
        return;
    }
    const float size = world_sized ? scale / kFontPixels : scale * kTextPixels / kFontPixels;
    // the text's code points, utf-8 decoded; only the baked ones are drawn
    std::vector<ImWchar> characters;
    for (const char* at = content.data(); at < content.data() + content.size();) {
        unsigned int code = 0;
        const int length = ImTextCharFromUtf8(&code, at, content.data() + content.size());
        if (length <= 0) {
            break;
        }
        at += length;
        characters.push_back(code < 256 ? static_cast<ImWchar>(code) : static_cast<ImWchar>('?'));
    }
    float width = 0.0F;
    for (const ImWchar c : characters) {
        if (const ImFontGlyph* glyph = baked->FindGlyph(c)) {
            width += glyph->AdvanceX;
        }
    }
    const auto anchor = relative(at);
    Batch& batch = batch_for(mode, Shading::Unlit, true, kFontTexture, true, anchor);
    const auto kind = static_cast<std::uint32_t>(world_sized ? Kind::WorldBillboard : Kind::ScreenBillboard);
    // centered on the point and standing on it, like the overlay's text
    float pen = -width * 0.5F;
    // glyphs are placed from the top of their line, which is Size tall: the line ends on the point
    const float top = baked->Size;
    const float sign = world_sized ? -1.0F : 1.0F;
    for (const ImWchar c : characters) {
        const ImFontGlyph* glyph = baked->FindGlyph(c);
        if (glyph == nullptr) {
            continue;
        }
        if (glyph->Visible) {
            const float x0 = (pen + glyph->X0) * size;
            const float x1 = (pen + glyph->X1) * size;
            // the screen grows down, the world up
            const float y0 = (glyph->Y0 - top) * size * sign;
            const float y1 = (glyph->Y1 - top) * size * sign;
            const std::uint32_t first = add_vertex({anchor, {0, 0, 0}, {glyph->U0, glyph->V0}, color, {x0, y0}, kind});
            add_vertex({anchor, {0, 0, 0}, {glyph->U1, glyph->V0}, color, {x1, y0}, kind});
            add_vertex({anchor, {0, 0, 0}, {glyph->U1, glyph->V1}, color, {x1, y1}, kind});
            add_vertex({anchor, {0, 0, 0}, {glyph->U0, glyph->V1}, color, {x0, y1}, kind});
            add_indices(batch, {first, first + 1, first + 2, first, first + 2, first + 3});
        }
        pen += glyph->AdvanceX;
    }
}

void image(const std::array<double, 3>& at, std::uint32_t texture, float width, float height, std::uint32_t color,
           Depth mode, bool world_sized) {
    if (!textures.contains(texture)) {
        throw std::runtime_error("unknown texture");
    }
    const auto anchor = relative(at);
    Batch& batch = batch_for(mode, Shading::Unlit, true, texture, true, anchor);
    const auto kind = static_cast<std::uint32_t>(world_sized ? Kind::WorldBillboard : Kind::ScreenBillboard);
    const float x = width * 0.5F;
    const float y = height * 0.5F;
    const float sign = world_sized ? 1.0F : -1.0F;
    const std::uint32_t first = add_vertex({anchor, {0, 0, 0}, {0, 0}, color, {-x, y * sign}, kind});
    add_vertex({anchor, {0, 0, 0}, {1, 0}, color, {x, y * sign}, kind});
    add_vertex({anchor, {0, 0, 0}, {1, 1}, color, {x, -y * sign}, kind});
    add_vertex({anchor, {0, 0, 0}, {0, 1}, color, {-x, -y * sign}, kind});
    add_indices(batch, {first, first + 1, first + 2, first, first + 2, first + 3});
}

std::uint32_t mesh_create(std::string_view vertex_bytes, std::string_view index_bytes) {
    if (vertex_bytes.size() % kMeshVertexBytes != 0 || index_bytes.size() % 4 != 0 || vertex_bytes.empty() ||
        index_bytes.empty()) {
        throw std::runtime_error("mesh data has the wrong size");
    }
    const std::size_t count = vertex_bytes.size() / kMeshVertexBytes;
    if (count > kMaxMeshVertices) {
        throw std::runtime_error("mesh has too many vertices");
    }
    MeshData data;
    data.vertices.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        const char* source = vertex_bytes.data() + index * kMeshVertexBytes;
        Vertex& vertex = data.vertices[index];
        std::memcpy(vertex.position.data(), source, 12);
        std::memcpy(vertex.other.data(), source + 12, 12);
        std::memcpy(vertex.uv.data(), source + 24, 8);
        std::memcpy(&vertex.color, source + 32, 4);
        vertex.param = {0, 0};
        vertex.kind = static_cast<std::uint32_t>(Kind::Triangle);
    }
    data.indices.resize(index_bytes.size() / 4);
    std::memcpy(data.indices.data(), index_bytes.data(), index_bytes.size());
    for (const std::uint32_t index : data.indices) {
        if (index >= count) {
            throw std::runtime_error("mesh index past its vertices");
        }
    }
    const std::uint32_t id = next_id++;
    renderer::create_mesh(id, std::move(data));
    meshes.insert(id);
    return id;
}

void mesh_draw(imgui_bridge::Reader& in) {
    const auto id = static_cast<std::uint32_t>(in.integer());
    if (!meshes.contains(id)) {
        throw std::runtime_error("unknown mesh");
    }
    const auto position = relative(point(in));
    std::array<float, 9> basis{};
    for (float& value : basis) {
        value = in.number();
    }
    const auto color = static_cast<std::uint32_t>(in.integer());
    const auto texture = static_cast<std::uint32_t>(in.integer());
    const Depth mode = depth(in);
    const Shading light = shading(in);
    Material material;
    material.metalness = in.number();
    material.emissive = in.number();
    material.roughness = in.number();
    material.subsurface = in.number();
    const bool see_through = in.boolean();
    if (texture != 0 && !textures.contains(texture)) {
        throw std::runtime_error("unknown texture");
    }
    Batch& batch = packet().batches.emplace_back();
    batch.mesh = id;
    batch.texture = texture;
    batch.depth = mode;
    batch.shading = light;
    batch.translucent = see_through || translucent(color);
    batch.alpha_clip = texture != 0;
    batch.material = material;
    batch.tint = {static_cast<float>(color & 0xFF) / 255.0F, static_cast<float>((color >> 8) & 0xFF) / 255.0F,
                  static_cast<float>((color >> 16) & 0xFF) / 255.0F, static_cast<float>(color >> 24) / 255.0F};
    // the basis rows are the mesh's x, y and z axes in the world, then its position
    batch.model = {basis[0], basis[1], basis[2], 0, basis[3],    basis[4],    basis[5],    0,
                   basis[6], basis[7], basis[8], 0, position[0], position[1], position[2], 1};
    batch.distance = distance_to(position);
}

std::uint32_t texture_from(std::uint32_t width, std::uint32_t height, const std::uint8_t* pixels) {
    if (width == 0 || height == 0 || width > kMaxTextureSide || height > kMaxTextureSide) {
        throw std::runtime_error("texture size out of range");
    }
    TextureData data;
    data.width = width;
    data.height = height;
    data.pixels.assign(pixels, pixels + static_cast<std::size_t>(width) * height * 4);
    const std::uint32_t id = next_id++;
    renderer::create_texture(id, std::move(data));
    textures.insert(id);
    return id;
}

void call(Op op, imgui_bridge::Reader& in, imgui_bridge::Writer& out) {
    switch (op) {
    case Op::Line: {
        const auto from = point(in);
        const auto to = point(in);
        const auto color = static_cast<std::uint32_t>(in.integer());
        const float thickness = in.number();
        line(from, to, color, thickness, depth(in));
        return;
    }
    case Op::Box: {
        const auto low = point(in);
        const auto high = point(in);
        const auto color = static_cast<std::uint32_t>(in.integer());
        const float thickness = in.number();
        box_lines(low, high, color, thickness, depth(in));
        return;
    }
    case Op::FilledBox: {
        const auto low = point(in);
        const auto high = point(in);
        const auto color = static_cast<std::uint32_t>(in.integer());
        const Depth mode = depth(in);
        filled_box(low, high, color, mode, shading(in));
        return;
    }
    case Op::Triangle:
    case Op::Quad: {
        const int corners = op == Op::Triangle ? 3 : 4;
        std::array<std::array<float, 3>, 4> at{};
        std::array<std::array<float, 2>, 4> uvs{};
        for (int index = 0; index < corners; ++index) {
            at[index] = relative(point(in));
            uvs[index][0] = in.number();
            uvs[index][1] = in.number();
        }
        if (corners == 3) {
            at[3] = at[2];
            uvs[3] = uvs[2];
        }
        const auto color = static_cast<std::uint32_t>(in.integer());
        const auto texture = static_cast<std::uint32_t>(in.integer());
        const Depth mode = depth(in);
        const Shading light = shading(in);
        if (texture != 0 && !textures.contains(texture)) {
            throw std::runtime_error("unknown texture");
        }
        quad(at, uvs, color, texture, mode, light, texture != 0);
        return;
    }
    case Op::Text: {
        const auto at = point(in);
        const std::string_view content = in.bytes();
        const auto color = static_cast<std::uint32_t>(in.integer());
        const float scale = in.number();
        const Depth mode = depth(in);
        const bool world_sized = in.boolean();
        text(at, content.substr(0, kMaxTextLength), color, scale, mode, world_sized);
        return;
    }
    case Op::Image: {
        const auto at = point(in);
        const auto texture = static_cast<std::uint32_t>(in.integer());
        const float width = in.number();
        const float height = in.number();
        const auto color = static_cast<std::uint32_t>(in.integer());
        const Depth mode = depth(in);
        image(at, texture, width, height, color, mode, in.boolean());
        return;
    }
    case Op::EntityBox: {
        const auto actor = static_cast<std::uintptr_t>(in.integer());
        const auto runtime_id = static_cast<std::uint64_t>(in.integer());
        const auto color = static_cast<std::uint32_t>(in.integer());
        const float thickness = in.number();
        const bool fill = in.boolean();
        const Depth mode = depth(in);
        std::array<float, 3> low{};
        std::array<float, 3> high{};
        const bool found = world::entity_bounds(actor, runtime_id, low, high);
        out.boolean(found);
        if (!found) {
            return;
        }
        const std::array<double, 3> l{low[0], low[1], low[2]};
        const std::array<double, 3> h{high[0], high[1], high[2]};
        if (fill) {
            filled_box(l, h, color, mode, Shading::Unlit);
        } else {
            box_lines(l, h, color, thickness, mode);
        }
        return;
    }
    case Op::FarFog: {
        const float distance = in.number();
        packet().far_fog_end = std::isfinite(distance) && distance > 0.0F ? distance : 0.0F;
        return;
    }
    case Op::MeshCreate: {
        const std::string_view vertices = in.bytes();
        out.integer(mesh_create(vertices, in.bytes()));
        return;
    }
    case Op::MeshDestroy: {
        const auto id = static_cast<std::uint32_t>(in.integer());
        if (meshes.erase(id) != 0) {
            renderer::destroy_mesh(id);
        }
        return;
    }
    case Op::MeshDraw:
        mesh_draw(in);
        return;
    case Op::TextureCreate: {
        const auto width = static_cast<std::uint32_t>(in.integer());
        const auto height = static_cast<std::uint32_t>(in.integer());
        const std::string_view pixels = in.bytes();
        if (pixels.size() != static_cast<std::size_t>(width) * height * 4) {
            throw std::runtime_error("texture pixels don't match its size");
        }
        out.integer(texture_from(width, height, reinterpret_cast<const std::uint8_t*>(pixels.data())));
        return;
    }
    case Op::TextureLoad: {
        const std::string path(in.bytes());
        int width = 0;
        int height = 0;
        int channels = 0;
        stbi_uc* pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
        if (pixels == nullptr) {
            throw std::runtime_error(std::format("can't read the image {}", path));
        }
        std::uint32_t id = 0;
        try {
            id = texture_from(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), pixels);
        } catch (...) {
            stbi_image_free(pixels);
            throw;
        }
        stbi_image_free(pixels);
        out.integer(id);
        out.integer(width);
        out.integer(height);
        return;
    }
    case Op::TextureDestroy: {
        const auto id = static_cast<std::uint32_t>(in.integer());
        if (textures.erase(id) != 0) {
            renderer::destroy_texture(id);
        }
        return;
    }
    }
    throw std::runtime_error("unknown scene call");
}

bool needs_frame(Op op) {
    return static_cast<int>(op) < static_cast<int>(Op::MeshCreate) || op == Op::MeshDraw;
}

}

void begin_frame() {
    building = std::make_unique<Packet>();
    if (const auto camera = game_camera::read()) {
        building->origin = {camera->origin[0], camera->origin[1], camera->origin[2]};
    }
}

void end_frame() {
    if (building == nullptr) {
        return;
    }
    building->finished = std::chrono::steady_clock::now();
    SharedPacket finished(std::move(building));
    std::lock_guard lock(packet_mutex);
    published = finished->empty() ? nullptr : std::move(finished);
}

SharedPacket latest() {
    std::lock_guard lock(packet_mutex);
    if (published != nullptr && std::chrono::steady_clock::now() - published->finished > kStale) {
        return nullptr;
    }
    return published;
}

const char* run(int op, const MammothValue* arguments, std::size_t count, const MammothValue** results,
                std::size_t* result_count) {
    writer.clear();
    imgui_bridge::Reader reader(arguments, count);
    try {
        if (needs_frame(static_cast<Op>(op)) && !overlay::building()) {
            return "the scene can only be drawn inside a RenderEvent";
        }
        call(static_cast<Op>(op), reader, writer);
    } catch (const std::exception& error) {
        failure = error.what();
        return failure.c_str();
    }
    *results = writer.values().data();
    *result_count = writer.values().size();
    return nullptr;
}

void reset() {
    for (const std::uint32_t id : meshes) {
        renderer::destroy_mesh(id);
    }
    for (const std::uint32_t id : textures) {
        renderer::destroy_texture(id);
    }
    meshes.clear();
    textures.clear();
    building.reset();
    std::lock_guard lock(packet_mutex);
    published = nullptr;
}

}
