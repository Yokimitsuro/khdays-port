// Animated overhead silhouettes: union coverage, including material and texture alpha, each in its KH2 texture's
// texels (gfx/character_shadow.h: 64, 128 or 256, after the tile index; the rest of its 256 square 0), sampled at their
// centres as KH2 draws its casters into it (kn::ModelObj::drawShadow_ 0x124178).
ByteAddressBuffer polys : register(t0, space0);
ByteAddressBuffer verts : register(t1, space0);
ByteAddressBuffer tiles : register(t2, space0);
ByteAddressBuffer vram : register(t3, space0);
ByteAddressBuffer hd : register(t4, space0);
RWByteAddressBuffer mask : register(u0, space1);
cbuffer Params : register(b0, space2) { uint groups, npolys, nverts, entries; };
#include "g3d_list.hlsli"
#include "g3d_texels.hlsli"
float edge(float2 a,float2 b,float2 p) { return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x); }
[numthreads(8,8,1)]
void cs_main(uint3 id : SV_DispatchThreadID) {
    if (id.x>=256u || id.y>=256u || id.z>=groups) return;
    const uint texels=tiles.Load((entries+id.z)*4u);
    float coverage=0;
    const float2 sample_at=(float2(id.xy)+0.5f)*128.0f/(float)texels; // (the casters drawn in a 128 square)
    const uint2 cell=min((uint2)sample_at/8u,15u);
    const uint tile=id.z*256u+cell.y*16u+cell.x;
    const uint begin=id.x<texels && id.y<texels ? tiles.Load(tile*4u) : 0u;
    const uint end=id.x<texels && id.y<texels ? tiles.Load((tile+1u)*4u) : 0u;
    for (uint i=begin;i<min(end,entries);++i) {
        const uint index=tiles.Load(i*4u);
        if (index>=npolys) continue;
        const Polygon p=polygon_at(index);
        if (p.first<0 || p.count<3 || p.first+p.count>(int)nverts) continue;
        const Vertex a=vertex_at(p.first);
        for (int t=1;t<p.count-1;++t) {
            const Vertex b=vertex_at(p.first+t), c=vertex_at(p.first+t+1);
            const float2 aa=float2(a.x,a.y), bb=float2(b.x,b.y), cc=float2(c.x,c.y);
            const float area=edge(aa,bb,cc);
            if (abs(area)<1e-8f) continue;
            const float3 bary=float3(edge(bb,cc,sample_at),edge(cc,aa,sample_at),edge(aa,bb,sample_at))/area;
            if (any(bary<0.0f)) continue;
            const float2 uv=(bary.x*float2(a.s,a.t)+bary.y*float2(b.s,b.t)+bary.z*float2(c.s,c.t))/16.0f;
            float alpha=saturate(dot(bary,float3(a.a,b.a,c.a)))*(float)((p.attr>>16)&31u)/31.0f;
            if (((p.tex>>26)&7u)!=0u) {
                if (p.replacement>=0) {
                    const uint4 e=hd.Load4((uint)p.replacement*16u);
                    const int sw=8<<((p.tex>>20)&7u), sh=8<<((p.tex>>23)&7u);
                    const int x=wrap_any((int)floor(uv.x*(float)e.y/(float)sw),(int)e.y,p.tex&0x10000u,p.tex&0x40000u);
                    const int y=wrap_any((int)floor(uv.y*(float)e.z/(float)sh),(int)e.z,p.tex&0x20000u,p.tex&0x80000u);
                    if ((e.w&0x100u)==0u) // (0x100: a KH2 picture on the card, g3d_atlas.hlsli; never a Days shadow's)
                        alpha*=(float)(hd.Load((e.x+(uint)y*e.y+(uint)x)*4u)>>24)/255.0f;
                } else alpha*=(float)((texel(p.tex,p.pltt,(int)floor(uv.x),(int)floor(uv.y))>>16)&31u)/31.0f;
            }
            coverage=max(coverage,alpha);
        }
    }
    mask.Store((id.z*65536u+id.y*256u+id.x)*4u,(uint)round(coverage*255.0f));
}
