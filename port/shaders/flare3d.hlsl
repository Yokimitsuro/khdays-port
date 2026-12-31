// KH2's lens flare test (pppKeLnsLpTOtFunc 0x5ac258; host/render/gpu_raster3d.c test_flares): a rectangle about the
// flare's source drawn at its depth against what the 3D drew, its pixels the depth test passes counted with all
// of them on the picture. One group a test (gfx/g3d.h KhdaysG3dFlare), every pixel of its rectangle.

[[vk::image_format("r32ui")]] RWTexture2D<uint> attr : register(u0, space1); // raster3d.hlsl's (read only here)
RWStructuredBuffer<uint> counts : register(u1, space1);                     // per test: passed, on the picture

cbuffer Params : register(b0, space2) {
    float4 rect[8];   // x0, y0, x1, y1 in the target's pixels
    float4 depth[8];  // the source's z / w and w (g3d_vram.hlsli depth_of's)
    uint width;       // the target's pixels
    uint height;
    uint wbuffer;     // the list's w-buffer bit (SwapBuffers)
    uint kh2_far;     // a KH2 map's far range (raster3d.hlsl's: past z 0.999 by the distance)
};

groupshared uint passed, total;

// g3d_vram.hlsli depth_of and g3d_polygon.hlsli far_ratio, as a vertex there would be given its depth
uint depth_at(float z, float w)
{
    if (wbuffer != 0u) {
        return w < 0.0f ? 0u : w > 16777215.0f ? 0xffffffu : (uint)w;
    }
    if (kh2_far != 0u && z > 0.999f) {
        const float from = 0.42044821f, to = 0.03125f, at = sqrt(sqrt(4096.0f / max(w, 1.0f)));
        z = 0.999f + 0.0008f * saturate((from - at) / (from - to));
    }
    {
        const float scaled = floor(z * 8388608.0f);
        if (scaled < -8388096.0f) return 0u;
        if (scaled > 8389119.0f) return 0xffffffu;
        return (uint)((int)scaled + 8388096);
    }
}

[numthreads(8, 8, 1)]
void cs_main(uint3 group : SV_GroupID, uint3 local : SV_GroupThreadID)
{
    const uint t = group.x;
    const int x0 = max((int)ceil(rect[t].x - 0.5f), 0), y0 = max((int)ceil(rect[t].y - 0.5f), 0);
    const int x1 = min((int)ceil(rect[t].z - 0.5f), (int)width), y1 = min((int)ceil(rect[t].w - 0.5f), (int)height);
    const uint d = depth_at(depth[t].x, depth[t].y);
    uint mine = 0u, seen = 0u;
    if (local.x == 0u && local.y == 0u) {
        passed = 0u;
        total = 0u;
    }
    GroupMemoryBarrierWithGroupSync();
    for (int y = y0 + (int)local.y; y < y1; y += 8) {
        for (int x = x0 + (int)local.x; x < x1; x += 8) {
            ++mine;
            seen += d < (attr[uint2((uint)x, (uint)y)] & 0xffffffu) ? 1u : 0u; // the DS's test: nearer
        }
    }
    InterlockedAdd(passed, seen);
    InterlockedAdd(total, mine);
    GroupMemoryBarrierWithGroupSync();
    if (local.x == 0u && local.y == 0u) {
        counts[t * 2u] = passed;
        counts[t * 2u + 1u] = total;
    }
}
