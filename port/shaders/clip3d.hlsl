// The clip volumes each pixel of the native 3D's targets shows (KHDAYS_G3D_CLIP, the list's first `clip_count`
// polygons; docs/RENDERING.md "Clip volumes"), as raster3d.hlsl counts them: how many of their triangles cover it,
// each grown a target pixel (g3d_cover.hlsli), and their nearest depth, two words a pixel for native3d.hlsl,
// native3d_inside.hlsl and native3d_pack.hlsl. A HUD's clip polygon is not counted.

ByteAddressBuffer polys : register(t0, space0);
ByteAddressBuffer verts : register(t1, space0);
ByteAddressBuffer vram : register(t2, space0);
ByteAddressBuffer hd : register(t3, space0);
RWByteAddressBuffer clips_out : register(u0, space1);

#include "native3d_params.hlsli"
#include "g3d_vram.hlsli"
#include "g3d_polygon.hlsli"
#include "g3d_cover.hlsli"

[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= width || id.y >= height) {
        return;
    }
    {
        const uint wbuffer = (swap_params >> 1) & 1u;
        uint clip_near = 0xffffffffu, clips = 0u;
        for (uint i = 0u; i < clip_count; ++i) {
            const Polygon p = polygon_at(i);
            Attrs at;
            uint edge;
            if (cover(p, (int)id.x, (int)id.y, at, edge, 1.0f) && ((uint)p.flags & 1u) == 0u) {
                clip_near = min(clip_near, polygon_depth(p, at.z, 1.0f / at.iw, wbuffer));
                ++clips;
            }
        }
        clips_out.Store2((id.y * width + id.x) * 8u, uint2(clip_near, clips));
    }
}
