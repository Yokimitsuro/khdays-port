// KINGDOM HEARTS II's glow (dk::Glow::update) over the 3D just drawn (host/render/gpu_raster3d.c lay_glow): the pixels
// its glare marked (bit 30 of the colour: raster3d.hlsl, native3d_pack.hlsl; KH2's stencil 1) taken into a quarter of
// the size (mode 0), blurred there by six rounds of a copy laid half over itself shifted (mode 1, once across and
// once down each round: KH2's sprites shifted 1, 2 and 3 texels, blended ALPHA 0x4000000064, half and half), and
// added back over the colour (mode 2: ALPHA 0x8000000068, Cs + Cd), read between the quarter's texels.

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
    int shift_x; // mode 1: the shift, the quarter's texels
    int shift_y;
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

[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    if (mode == 0u) {
        // the marked pixels of a 4 x 4 square, the rest none (KH2 clears the target, copies the stencil's, scales)
        if (id.x >= qwidth || id.y >= qheight) {
            return;
        }
        float3 sum = float3(0.0f, 0.0f, 0.0f);
        for (uint k = 0u; k < 16u; ++k) {
            const uint2 at = min(id.xy * 4u + uint2(k & 3u, k >> 2), uint2(width - 1u, height - 1u));
            const uint c = colour[at];
            if (((c >> 30) & 1u) != 0u) {
                sum += colour_rgb(c);
            }
        }
        target[id.xy] = pack_rgb(sum / 16.0f);
        return;
    }
    if (mode == 1u) {
        if (id.x >= qwidth || id.y >= qheight) {
            return;
        }
        const int2 at = (int2)id.xy;
        target[id.xy] = pack_rgb((quarter_at(at) + quarter_at(at + int2(shift_x, shift_y))) * 0.5f);
        return;
    }
    // mode 2: added over the colour, the quarter read between its texels; the colour's other bits kept
    if (id.x >= width || id.y >= height) {
        return;
    }
    const float2 q = (float2(id.xy) + 0.5f) / 4.0f - 0.5f;
    const int2 q0 = (int2)floor(q);
    const float2 f = q - (float2)q0;
    const float3 glow = lerp(lerp(quarter_at(q0), quarter_at(q0 + int2(1, 0)), f.x),
                             lerp(quarter_at(q0 + int2(0, 1)), quarter_at(q0 + int2(1, 1)), f.x), f.y);
    const uint c = colour[id.xy];
    const float most = fine != 0u ? 255.0f : 63.0f;
    const uint3 rgb = (uint3)round(saturate(colour_rgb(c) + glow) * most);
    colour[id.xy] = (c & 0xff000000u) | rgb.x | (rgb.y << 8) | (rgb.z << 16);
}
