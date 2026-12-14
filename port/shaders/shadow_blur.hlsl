// KH2's soft shadow texture (kn::VU1Draw::shadowTextureSoft, its packets made by __sti___11_vu1draw_cpp): the caster's
// texture copied, then, inside a border of one texel, three sprites of it at half alpha shifted by (0, -4), (-3, 2)
// and (3, 2) sixteenths of a texel and one unshifted at full, each kept where its alpha is over 0 (TEST); the HD
// layer's blend writes the source alpha (BlendDesc's alpha ADD ONE ZERO), so the last kept is the texel's. `light`:
// none (g_ShadowLight). The texture's texels after the tile index (shadow_mask.hlsl).
ByteAddressBuffer source : register(t0, space0);
ByteAddressBuffer tiles : register(t1, space0);
RWByteAddressBuffer blurred : register(u0, space1);
cbuffer Params : register(b0, space2) { uint groups, light, unused0, entries; };
float sample_mask(uint group,float2 at) {
    const int2 q=(int2)floor(at); const float2 f=frac(at);
    float value=0;
    for (int k=0;k<4;++k) {
        const int2 a=q+int2(k&1,k>>1);
        if (any(a<0) || any(a>=256)) continue;
        value+=(float)source.Load((group*65536u+(uint)a.y*256u+(uint)a.x)*4u)*
               ((k&1)!=0?f.x:1-f.x)*((k>>1)!=0?f.y:1-f.y);
    }
    return value;
}
[numthreads(8,8,1)]
void cs_main(uint3 id : SV_DispatchThreadID) {
    if (id.x>=256u || id.y>=256u || id.z>=groups) return;
    const uint at=(id.z*65536u+id.y*256u+id.x)*4u, texels=tiles.Load((entries+id.z)*4u);
    const uint own=source.Load(at);
    float value=(float)own;
    if (light==0u && id.x>=1u && id.y>=1u && id.x+2u<=texels && id.y+2u<=texels) {
        const float2 shifts[3]={float2(0,-4),float2(-3,2),float2(3,2)};
        for (int i=0;i<3;++i) {
            const float shifted=sample_mask(id.z,float2(id.xy)-shifts[i]/16.0f);
            if (shifted>0.0f) value=shifted*0.5f;
        }
        if (own!=0u) value=(float)own;
    }
    blurred.Store(at,(uint)round(value));
}
