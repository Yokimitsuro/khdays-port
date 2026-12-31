// A clip volume's inside (raster3d.hlsl lay_clip_inside), drawn over the native 3D's rear plane before the list's
// polygons (gpu_native3d.c): where two or more of a volume's triangles cover a pixel (clip3d.hlsl) nearer than the
// rear plane, the coat's inside, black, as an opaque pixel leaves the targets (native3d.hlsl), its fog bit set; its
// depth, polygon ID and edge the rear plane's (the pipeline writes neither). With native3d_rear.hlsl's triangle.

ByteAddressBuffer polys : register(t0, space2); // native3d.hlsl's, bound for the whole pass
ByteAddressBuffer verts : register(t1, space2);
ByteAddressBuffer vram : register(t2, space2);
ByteAddressBuffer hd : register(t3, space2);
ByteAddressBuffer previous3d : register(t4, space2);
ByteAddressBuffer shadow_mask : register(t5, space2);
ByteAddressBuffer clip3d : register(t6, space2);

#include "native3d_params.hlsli"
#include "g3d_vram.hlsli"

struct Targets {
    float4 colour : SV_Target0;
    float4 first : SV_Target1;
    float4 fog : SV_Target2;
    float4 opaque : SV_Target3;
    float4 flags : SV_Target4;
    float depth24 : SV_Target5;
    float4 owner : SV_Target6;
};

Targets ps_main(float4 at : SV_Position)
{
    const uint2 c = clip3d.Load2(((uint)at.y * width + (uint)at.x) * 8u);
    const RearPlane r = rear_plane_at((int)at.x / (int)scale + origin_x, (uint)at.y / scale);
    Targets o = (Targets)0;
    if (c.y < 2u || r.depth <= c.x) {
        discard;
    }
    o.colour = float4(0.0f, 0.0f, 0.0f, 0.0f);
    o.first = float4(0.0f, 0.0f, 0.0f, 1.0f);
    o.fog = float4(1.0f, 0.0f, 0.0f, 1.0f);
    o.flags = float4(0.0f, 0.0f, 0.0f, 1.0f);
    return o;
}
