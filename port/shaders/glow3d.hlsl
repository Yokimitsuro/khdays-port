// KINGDOM HEARTS II's glow (dk::Glow::update, the PS3 HD build) over the 3D just drawn (host/render/gpu_raster3d.c
// lay_glow): the pixels its glare marked (bit 30 of the colour: raster3d.hlsl, native3d_pack.hlsl; KH2's stencil 1)
// taken into a quarter-size picture (mode 0), blurred there by six rounds once across and once down (mode 1: a copy,
// then the source's sprite moved and stretched over it, read bilinearly, ALPHA 0x4000000064, half and half), and added
// back over the colour (mode 2: ALPHA 0x8000000068, Cs + Cd). docs/KH2_MAPS.md has the geometry.

[[vk::image_format("r32ui")]] RWTexture2D<uint> colour : register(u0, space1); // the 3D (raster3d.hlsl's colour)
[[vk::image_format("r32ui")]] RWTexture2D<uint> source : register(u1, space1); // a quarter's (read only here)
[[vk::image_format("r32ui")]] RWTexture2D<uint> target : register(u2, space1); // the quarter written

cbuffer Params : register(b0, space2) {
    uint width; // the colour's, texels
    uint height;
    uint qwidth; // the quarter's
    uint qheight;
    uint mode; // 0 take the marked pixels, 1 a blur's step, 2 add it back
    uint fine; // 1: the colour's channels in 8 bits, else the DS's 6
    uint axis; // mode 1: 0 across, 1 down
    uint unused;
    float at;   // mode 1: where the sprite starts along the axis, the quarter's texels
    float from; // its texture's start and end past the quarter's own (0 and its size)
    float to;
    float unused2;
};

float3 colour_rgb(uint c)
{
    const float most = fine != 0u ? 255.0f : 63.0f;
    const uint mask = fine != 0u ? 255u : 63u;
    return float3((float)(c & mask), (float)((c >> 8) & mask), (float)((c >> 16) & mask)) / most;
}

float3 unpack_rgb(uint c)
{
    return float3((float)(c & 255u), (float)((c >> 8) & 255u), (float)((c >> 16) & 255u)) / 255.0f;
}

uint pack_rgb(float3 rgb)
{
    const uint3 v = (uint3)round(saturate(rgb) * 255.0f);
    return v.x | (v.y << 8) | (v.z << 16);
}

float3 quarter_at(int2 q)
{
    return unpack_rgb(source[clamp(q, int2(0, 0), int2((int)qwidth - 1, (int)qheight - 1))]);
}

// the quarter read bilinearly at `t` (texel centres at whole numbers), clamped at its edges
float3 quarter_between(float2 t)
{
    const int2 q0 = (int2)floor(t);
    const float2 f = t - (float2)q0;
    return lerp(lerp(quarter_at(q0), quarter_at(q0 + int2(1, 0)), f.x),
                lerp(quarter_at(q0 + int2(0, 1)), quarter_at(q0 + int2(1, 1)), f.x), f.y);
}

float3 marked_at(int2 p)
{
    const uint c = colour[clamp(p, int2(0, 0), int2((int)width - 1, (int)height - 1))];
    return ((c >> 30) & 1u) != 0u ? colour_rgb(c) : float3(0.0f, 0.0f, 0.0f);
}

[numthreads(8, 8, 1)] void cs_main(uint3 id : SV_DispatchThreadID) {
    if (mode == 0u) {
        // KH2 copies the marked pixels (the rest cleared), then draws them a quarter the size, read bilinearly between
        // texels 4i - 1 and 4i (its sprite's UV starts at 0, its XY half a pixel in): those four averaged
        if (id.x >= qwidth || id.y >= qheight) {
            return;
        }
        const int2 p = (int2)id.xy * 4;
        const float3 sum =
            marked_at(p - int2(1, 1)) + marked_at(p - int2(0, 1)) + marked_at(p - int2(1, 0)) + marked_at(p);
        target[id.xy] = pack_rgb(sum * 0.25f);
        return;
    }
    if (mode == 1u) {
        // the source copied, then its sprite from `at` to `at` + n along the axis, its texture from `from` to n + `to`,
        // averaged over the pixels it covers (their centres inside it)
        if (id.x >= qwidth || id.y >= qheight) {
            return;
        }
        const float3 own = quarter_at((int2)id.xy);
        const float n = (float)(axis == 0u ? qwidth : qheight);
        const float p = (float)(axis == 0u ? id.x : id.y);
        if (p < at || p >= at + n) {
            target[id.xy] = pack_rgb(own);
            return;
        }
        const float t = from + (p - at) * (n + to - from) / n;
        const float3 moved = quarter_between(axis == 0u ? float2(t, (float)id.y) : float2((float)id.x, t));
        target[id.xy] = pack_rgb((moved + own) * 0.5f);
        return;
    }
    // mode 2: added over the colour, the quarter's UV from half a texel in to its size over the whole colour; the
    // colour's other bits kept
    if (id.x >= width || id.y >= height) {
        return;
    }
    const float2 t =
        (float2)id.xy * (float2((float)qwidth, (float)qheight) - 0.5f) / float2((float)width, (float)height);
    const float3 glow = quarter_between(t);
    const uint c = colour[id.xy];
    const float most = fine != 0u ? 255.0f : 63.0f;
    const uint3 rgb = (uint3)round(saturate(colour_rgb(c) + glow) * most);
    colour[id.xy] = (c & 0xff000000u) | rgb.x | (rgb.y << 8) | (rgb.z << 16);
}
