// A clip volume's inside as the surface where nothing wrote a depth on it (raster3d.hlsl cs_main's end), after
// native3d_pack.hlsl (gpu_native3d.c, with clip volumes alone): where two or more of a volume's triangles cover a
// pixel (clip3d.hlsl) and its depth is still the rear plane's, behind the volume's nearest, the pixel takes that
// nearest depth, the polygon ID of the last clip volume owner's polygon drawn there and its fog bit with the pixel's
// (the rear plane's ID and fog bit where none was: native3d.hlsl's owner target).

ByteAddressBuffer vram : register(t0, space0);
ByteAddressBuffer clip3d : register(t1, space0); // each pixel's clip volumes' nearest depth and count

[[vk::image_format("rgba8")]] RWTexture2D<unorm float4> owner : register(u0, space1); // read only here
[[vk::image_format("r32ui")]] RWTexture2D<uint> out_attr : register(u1, space1);

#include "native3d_params.hlsli"
#include "g3d_vram.hlsli"

[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= width || id.y >= height) {
        return;
    }
    const uint2 c = clip3d.Load2((id.y * width + id.x) * 8u);
    const uint a = out_attr[id.xy], depth = a & 0xffffffu;
    if (c.y < 2u || depth <= c.x) {
        return;
    }
    const RearPlane r = rear_plane_at((int)id.x / (int)scale + origin_x, id.y / scale);
    if (depth != r.depth) {
        return;
    }
    const float4 o = owner[id.xy];
    const uint polygon_id = o.a > 0.0f ? (uint)round(o.r * 255.0f) : (clear_color >> 24) & 63u;
    const uint fog = (a >> 31) & (o.a > 0.0f ? (uint)round(o.g) : r.fog);
    out_attr[id.xy] = c.x | (polygon_id << 24) | (a & (1u << 30)) | (fog << 31);
}
