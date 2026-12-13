// The corners of a run of a KH2 map's batch slots (native3d_finish.hlsl made their polygons and vertices), drawn
// as native3d.hlsl draws the list's: eighteen a slot, its fan's six triangles, those past its count none. A draw
// takes the slots with a corner past z / w 0.999 (their depth the shader's: gpu_native3d.c far_pixels), those
// without, or all, as its pipeline's depth wants (`which`: 2, 1, 3).
#define NATIVE3D_BATCH
#include "native3d.hlsl"

#if defined(STAGE_VS)
cbuffer Run : register(b1, space1) {
    uint first_slot, pixels, which, far_on, poly_base, vert_base, unused_run0, unused_run1;
};

Corner vs_main(uint id : SV_VertexID)
{
    const uint slot = first_slot + id / 18u, k = id % 18u, tri = k / 3u, corner = k % 3u;
    const uint index = poly_base + slot;
    const Polygon p = polygon_at(index);
    bool kept = p.count >= 3 && (int)tri < p.count - 2;
    if (kept && which != 3u) {
        bool far = false;
        for (int i = 0; i < p.count && far_on != 0u; ++i)
            far = far || vertex_at(p.first + i).z > 0.999f;
        kept = far == (which == 2u);
    }
    if (!kept) {
        Corner none = (Corner)0;
        none.position = float4(0.0f, 0.0f, 0.0f, 1.0f); // (all three alike: no pixels)
        return none;
    }
    const uint v = corner == 0u ? (uint)p.first : (uint)p.first + tri + corner;
    return corner_of(uint2(v, index | pixels << 30));
}
#endif
