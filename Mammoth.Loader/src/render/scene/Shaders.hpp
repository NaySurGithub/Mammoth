#pragma once

// hlsl of the scene renderer, compiled at startup with D3DCompile like the ImGui backend
namespace mammoth::render::scene::shaders {

inline constexpr const char* kSource = R"hlsl(
cbuffer FrameConstants : register(b0) {
    row_major float4x4 view_projection;          // jittered when the game jitters, for the position
    row_major float4x4 view_projection_stable;   // never jittered, for motion vectors
    row_major float4x4 previous_view_projection;
    float4 origin_offset;                        // packet origin minus this frame's camera origin
    float4 previous_origin_offset;               // packet origin minus last frame's camera origin
    float4 viewport;                             // width, height, 1 / width, 1 / height
    float4 camera_right;
    float4 camera_up;
    float4 fog_range;                            // start, end, -, -
    float4 light;                                // sky light 0..1, -, -, -
};

cbuffer DrawConstants : register(b1) {
    row_major float4x4 model;                    // relative to the packet origin
    float4 tint;
    float4 material;                             // metalness, emissive, roughness, subsurface
    uint4 flags;                                 // x: 1 lit, 2 textured, 4 alpha clip, 8 fog, 16 to linear
};

Texture2D color_texture : register(t0);
Texture2D far_color : register(t1);
SamplerState point_sampler : register(s0);

struct VertexIn {
    float3 position : POSITION;
    float3 other : NORMAL;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
    float2 param : TEXCOORD1;
    uint kind : BLENDINDICES;
};

struct VertexOut {
    float4 position : SV_Position;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
    float3 normal : NORMAL;
    float3 relative : TEXCOORD1;                 // camera relative, world axes
    float3 previous : TEXCOORD2;                 // camera relative to last frame's camera
};

static const uint kTriangle = 0;
static const uint kLine = 1;
static const uint kScreenBillboard = 2;
static const uint kWorldBillboard = 3;

float4 project(float3 relative) {
    return mul(float4(relative, 1.0), view_projection);
}

VertexOut vertex_main(VertexIn input) {
    VertexOut output;
    float3 local = mul(float4(input.position, 1.0), model).xyz;
    float3 relative = local + origin_offset.xyz;
    float4 clip;
    float3 normal = float3(0.0, 1.0, 0.0);
    if (input.kind == kLine) {
        float3 other = mul(float4(input.other, 1.0), model).xyz + origin_offset.xyz;
        float4 a = project(relative);
        float4 b = project(other);
        // a line behind the camera is cut at the near plane, so its screen direction stays meaningful
        float near_w = 0.01;
        if (a.w < near_w) {
            float t = (near_w - a.w) / (b.w - a.w);
            a = lerp(a, b, saturate(t));
            relative = lerp(relative, other, saturate(t));
        }
        if (b.w < near_w) {
            float t = (near_w - b.w) / (a.w - b.w);
            b = lerp(b, a, saturate(t));
        }
        float2 screen_a = a.xy / max(a.w, 1e-5) * viewport.xy;
        float2 screen_b = b.xy / max(b.w, 1e-5) * viewport.xy;
        float2 direction = screen_b - screen_a;
        float span = length(direction);
        direction = span > 1e-4 ? direction / span : float2(1.0, 0.0);
        float2 across = float2(-direction.y, direction.x);
        clip = a;
        clip.xy += across * input.param.x * input.param.y * viewport.zw * a.w;
    } else if (input.kind == kScreenBillboard) {
        clip = project(relative);
        clip.xy += float2(input.param.x, -input.param.y) * 2.0 * viewport.zw * clip.w;
    } else if (input.kind == kWorldBillboard) {
        relative += camera_right.xyz * input.param.x + camera_up.xyz * input.param.y;
        clip = project(relative);
    } else {
        clip = project(relative);
        normal = normalize(mul(float4(input.other, 0.0), model).xyz);
    }
    output.position = clip;
    output.color = input.color * tint;
    output.uv = input.uv;
    output.normal = normal;
    output.relative = relative;
    output.previous = local + previous_origin_offset.xyz;
    return output;
}

float4 surface(VertexOut input) {
    float4 color = input.color;
    if (flags.x & 2) {
        color *= color_texture.Sample(point_sampler, input.uv);
    }
    if ((flags.x & 4) && color.a < 0.1) {
        discard;
    }
    return color;
}

// the shade minecraft gives each face direction in the classic renderer
float face_shade(float3 normal) {
    float3 n = abs(normal);
    float shade = n.x * 0.6 + n.z * 0.8 + n.y * (normal.y > 0.0 ? 1.0 : 0.5);
    return shade / max(n.x + n.y + n.z, 1e-4);
}

float4 apply_fog(float4 color, float3 relative) {
    if ((flags.x & 8) == 0) {
        return color;
    }
    float distance = length(relative);
    float amount = saturate((distance - fog_range.x) / max(fog_range.y - fog_range.x, 1e-3));
    // the deferred sky is shaded per pixel, fading the far layer reveals the actual sky behind it
    color.a *= 1.0 - amount;
    return color;
}

float4 forward_main(VertexOut input) : SV_Target0 {
    float4 color = surface(input);
    if (flags.x & 1) {
        color.rgb *= face_shade(input.normal);
    }
    color = apply_fog(color, input.relative);
    if (flags.x & 16) {
        color.rgb = pow(abs(color.rgb), 2.2);
    }
    return color;
}

struct GBufferOut {
    uint4 emissive_ambient_roughness : SV_Target0;
    float4 color_metalness_subsurface : SV_Target1;
    float4 normal_motion : SV_Target2;
};

// the packing of the game's own geometry prepass, so its deferred lighting reads ours alike
GBufferOut gbuffer_main(VertexOut input) {
    float4 color = surface(input);
    GBufferOut output;
    float metal = saturate(material.x);
    float emissive = saturate(material.y);
    float roughness = saturate(material.z);
    float subsurface = saturate(material.w);
    output.color_metalness_subsurface.rgb = color.rgb;
    output.color_metalness_subsurface.a = subsurface < metal ? metal * (127.0 / 255.0) + (128.0 / 255.0)
                                                             : (127.0 / 255.0) - subsurface * (127.0 / 255.0);

    float3 n = normalize(input.normal);
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    float2 octahedral = n.z < 0.0 ? (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0)
                                  : n.xy;
    float3 current = mul(float4(input.relative, 1.0), view_projection_stable).xyw;
    float3 previous = mul(float4(input.previous, 1.0), previous_view_projection).xyw;
    float2 current_uv = current.xy / current.z * 0.5 + 0.5;
    float2 previous_uv = previous.xy / previous.z * 0.5 + 0.5;
    output.normal_motion = float4(octahedral, current_uv - previous_uv);

    output.emissive_ambient_roughness.x = (uint(roughness * 255.0) << 8) | uint(emissive * 255.0);
    // no baked block light: the game's own block lighting pass lights the pixel like the blocks around it
    output.emissive_ambient_roughness.y = 0;
    output.emissive_ambient_roughness.z = 1;
    float3 g = normalize(input.normal);
    int sign_bit = any(g < -0.5) ? 1 : 0;
    int3 axis = int3(abs(g) >= 0.99);
    uint code = (uint(axis.z + axis.y) << 1) | uint(axis.z + axis.x);
    code |= sign_bit && any(axis) ? 4u : 0u;
    uint sky = uint(saturate(light.x) * 255.0);
    output.emissive_ambient_roughness.w = (code << 9) | sky;
    return output;
}

struct FullscreenOut {
    float4 position : SV_Position;
};

// a triangle over the whole target at the far plane, where only the sky left the depth cleared
FullscreenOut fullscreen_main(uint id : SV_VertexID) {
    FullscreenOut output;
    float2 corner = float2((id << 1) & 2, id & 2);
    output.position = float4(corner * float2(2.0, -2.0) + float2(-1.0, 1.0), 1.0, 1.0);
    return output;
}

float4 composite_main(FullscreenOut input) : SV_Target0 {
    uint width;
    uint height;
    far_color.GetDimensions(width, height);
    float4 color = far_color.Load(int3(input.position.xy * viewport.zw * float2(width, height), 0));
    if (color.a <= 0.0) {
        discard;
    }
    if (flags.x & 16) {
        color.rgb = pow(abs(color.rgb), 2.2);
    }
    return color;
}
)hlsl";

}
