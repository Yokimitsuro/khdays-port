// KH2's pictures on the card (host/render/gpu_atlas.h): each in a block of a layer of a texture array, BC3 or RGBA8,
// with the levels its file holds; read as KH2's HD build's card reads them (atlas_page). An includer that samples
// them defines ATLAS_SPACE (and ATLAS_SET, its Vulkan set) before any other resource: SDL numbers a stage's sampled
// textures first (docs/BUILD.md, "The tools"); without it the functions below draw white.
#ifndef G3D_ATLAS_HLSLI
#define G3D_ATLAS_HLSLI

// table entry (gpu_hd.c): w bit 0x100 an atlas page; x its layer | block x / 16 << 12 | block y / 16 << 19 | array
// << 26; y, z its size; w bits 9-12 its last level, 16-23 its alpha test's vertex alpha, 24 its glare marked
static const uint HD_ATLAS = 0x100u;
static const float ATLAS_SIDE = 2048.0f;

#if defined(ATLAS_SPACE)
// one plain sampler for both arrays: its filtering bilinear on the level asked for, the rest KH2's card's, below
[[vk::combinedImageSampler]] [[vk::binding(0, ATLAS_SET)]]
Texture2DArray<float4> atlas_bc3 : register(t0, ATLAS_SPACE);
[[vk::combinedImageSampler]] [[vk::binding(0, ATLAS_SET)]]
SamplerState atlas_bc3_s : register(s0, ATLAS_SPACE);
[[vk::combinedImageSampler]] [[vk::binding(1, ATLAS_SET)]]
Texture2DArray<float4> atlas_rgba : register(t1, ATLAS_SPACE);
[[vk::combinedImageSampler]] [[vk::binding(1, ATLAS_SET)]]
SamplerState atlas_rgba_s : register(s1, ATLAS_SPACE);

// a page's texel (x, y) of its largest level, 0..1
float4 atlas_texel(uint4 e, int x, int y)
{
    const int2 at = int2((int)((e.x >> 12) & 127u) * 16 + clamp(x, 0, (int)e.y - 1),
                         (int)((e.x >> 19) & 127u) * 16 + clamp(y, 0, (int)e.z - 1));
    const int4 where = int4(at, (int)(e.x & 0xfffu), 0);
    return (e.x >> 26) == 0u ? atlas_bc3.Load(where) : atlas_rgba.Load(where);
}

// One axis's place (its largest level's texels) for a bilinear read of a level whose half texel is `half`, as KH2's
// card reads it: RSXDeviceImpl::applyTexWrap (0x69e960) sets TEX_ADDRESS WRAP for a repeated picture (GS wrap 0, 3),
// CLAMP_TO_EDGE for a clamped one (1, 2). Clamped: held half a texel inside (the edge texel alone past it); mirrored
// (the DS's flip): folded, then so. Repeated: near an edge `a` the last texel's centre, `b` the first's, `f` how far
// to the first, the card's wrap; elsewhere a = b, f = 0.
void atlas_axis(float c, float size, uint repeat, uint flip, float half, out float a, out float b, out float f)
{
    f = 0.0f;
    if (repeat != 0u && flip != 0u) {
        const float m = c - floor(c / (2.0f * size)) * 2.0f * size;
        c = m >= size ? 2.0f * size - m : m;
    }
    if (repeat == 0u || flip != 0u) {
        a = b = size > 2.0f * half ? clamp(c, half, size - half) : 0.5f * size;
        return;
    }
    {
        const float w = c - floor(c / size) * size;
        a = w;
        b = w;
        if (2.0f * half < size && (w < half || w > size - half)) {
            a = size - half;
            b = half;
            f = (w < half ? w + half : w - (size - half)) / (2.0f * half);
        }
    }
}

float4 atlas_at(uint array, float3 at, float level)
{
    return array == 0u ? atlas_bc3.SampleLevel(atlas_bc3_s, at, level)
                       : atlas_rgba.SampleLevel(atlas_rgba_s, at, level);
}

// Level `level` of a page (its array, layer, block's corner and size) at `p`, bilinear, wrapped or clamped as the card:
// its up to four reads in a loop, one read in the code (the driver compiles the shader at a room's first draw).
float4 atlas_level(uint array, float layer, float2 origin, float2 size, float2 p, uint2 repeat, uint2 flip, float level)
{
    const float half = 0.5f * exp2(level);
    float au, bu, fu, av, bv, fv;
    atlas_axis(p.x, size.x, repeat.x, flip.x, half, au, bu, fu);
    atlas_axis(p.y, size.y, repeat.y, flip.y, half, av, bv, fv);
    float4 c = float4(0.0f, 0.0f, 0.0f, 0.0f);
    [loop] for (uint k = 0u; k < 4u; ++k) {
        const float w = ((k & 1u) != 0u ? fu : 1.0f - fu) * ((k & 2u) != 0u ? fv : 1.0f - fv);
        if (w > 0.0f) {
            const float2 at = float2((k & 1u) != 0u ? bu : au, (k & 2u) != 0u ? bv : av);
            c += w * atlas_at(array, float3((origin + at) / ATLAS_SIDE, layer), level);
        }
    }
    return c;
}

// Page `e` at (u, v), its largest level's texels; `g` (du/dx, dv/dx, du/dy, dv/dy) their change a pixel along the
// screen's x and y. As KH2's card reads it (RSXDeviceImpl::flushContext 0x69f578: trilinear, and for a map's pictures
// `samples` anisotropic -- the setting, `smooth` bits 8-12): up to `samples` taps along the pixel's longer span, each
// trilinear between the two levels its size gives, the level held at the page's last (its file's levels alone), each
// wrapped or clamped at the page's own edges (taken here: the card's address modes cannot see a page's block). 0..1,
// colour and alpha filtered each on their own.
float4 atlas_page(uint4 e, float2 uv, float4 g, uint2 repeat, uint2 flip, bool map, uint samples)
{
    const uint array = e.x >> 26;
    const float layer = (float)(e.x & 0xfffu);
    const float2 origin = float2((float)((e.x >> 12) & 127u), (float)((e.x >> 19) & 127u)) * 16.0f;
    const float2 size = float2((float)e.y, (float)e.z);
    const float last = (float)((e.w >> 9) & 15u);
    const float lx = length(g.xy), ly = length(g.zw);
    const float longer = max(lx, ly), shorter = min(lx, ly);
    const float2 along = lx >= ly ? g.xy : g.zw;
    const uint n = map && samples > 1u ? (uint)clamp(ceil(longer / max(shorter, 1e-6f)), 1.0f, (float)samples) : 1u;
    const float lod = clamp(log2(max(max(shorter, longer / (float)n), 1e-6f)), 0.0f, last);
    const float fine = floor(lod), t = lod - fine;
    float4 sum = float4(0.0f, 0.0f, 0.0f, 0.0f);
    [loop] for (uint j = 0u; j < 2u * n; ++j) { // each tap's two levels
        const float w = (j & 1u) != 0u ? t : 1.0f - t;
        if (w > 0.0f) {
            const float2 p = uv + along * (((float)(j >> 1) + 0.5f) / (float)n - 0.5f);
            sum += w * atlas_level(array, layer, origin, size, p, repeat, flip, fine + (float)(j & 1u));
        }
    }
    return sum / (float)n;
}
#else
float4 atlas_texel(uint4 e, int x, int y)
{
    return float4(1.0f, 1.0f, 1.0f, 1.0f);
}
float4 atlas_page(uint4 e, float2 uv, float4 g, uint2 repeat, uint2 flip, bool map, uint samples)
{
    return float4(1.0f, 1.0f, 1.0f, 1.0f);
}
#endif

// KH2's alpha test of a map's opaque pass (TEST 0x5010d): As, the filtered alpha (0..1, of 255) times the vertex alpha
// (of 128), greater than 16 of 128 -- or, with no vertex alpha in the key, any alpha.
bool atlas_passes(uint4 e, float alpha)
{
    const uint vertex = (e.w >> 16) & 255u;
    return vertex == 0u ? alpha > 0.0f : alpha * 255.0f * (float)vertex > 16.0f * 255.0f;
}

#endif
