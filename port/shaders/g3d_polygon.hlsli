// The 3D list's polygons and their colour as the 3D renderers draw them (raster3d.hlsl, native3d.hlsl):
// gfx/g3d.h's polygons and vertices, the replacement textures, gpu3d.c plot's colour. After
// g3d_vram.hlsli; the includer declares `polys`, `verts` (read by their bytes), `hd` (the replacements,
// host/render/gpu_hd.h: 4 words each, then their texels, RGBA8, red low) and, in its constant buffer,
// smooth, width and scale besides g3d_vram.hlsli's.

#include "g3d_list.hlsli"

static const uint G3D_MOD = 4u; // gfx/g3d.h KHDAYS_G3D_MOD: a mod's model's polygon
// gfx/g3d.h KHDAYS_G3D_EFFECT*: a KINGDOM HEARTS II effect's triangle, blended as the GS's ALPHA byte in its pltt
static const uint G3D_EFFECT = 0x1000000u;
static const uint G3D_EFFECT_DEPTH_WRITE = 0x2000000u;
static const uint G3D_EFFECT_DEPTH_ONLY = 0x4000000u;
static const uint G3D_EFFECT_NO_DEPTH_TEST = 0x8000000u;
// an effect's drawn whatever lies nearer: no clip volume leaves it out either (native3d.hlsl, raster3d.hlsl)
static const uint G3D_EFFECT_UNTESTED = 0x9000000u;
static const uint G3D_EFFECT_SCREEN = 0x200u; // its picture the 3D drawn the frame before (screen_color)
// gfx/g3d.h KHDAYS_G3D_MOD_FLASH: a mod's model in a colour's flash, F and the colour in its pltt
static const uint G3D_MOD_FLASH = 0x10000000u;
// gfx/g3d.h KHDAYS_G3D_SKY_DISTANCE: a sky's pixel at its distance (far_depth), tested less or equal
static const uint G3D_SKY = 0x10u;
// gfx/g3d.h KHDAYS_G3D_KH2_MAP: a KH2 map's polygon, passing at an equal depth as KH2's GEQUAL does
static const uint G3D_KH2_MAP = 0x800u;
static const uint G3D_EFFECT_WORLD = 0x800000u; // gfx/g3d.h KHDAYS_G3D_EFFECT_WORLD: a map's alpha pass
// gfx/g3d.h KHDAYS_G3D_KH2_SPOT: a KH2 map's piece seen through about the player (dk::SpotBlend). Its alpha's factor
// at target pixel `at`: KH2's mask (dk::mask_tm2, a disc over the spot's square) a half at its middle, whole at its
// edge and past it, smoothstep(0.25, 1, r) between, r the distance from the middle over the half side (kh2_spot).
// Never a sky's: its bit is in a sky's layer (KHDAYS_G3D_SKY_DISTANCE 0xfc has it)
static const uint G3D_KH2_SPOT = 0x1000u;
float kh2_spot_alpha(Polygon p, float2 at)
{
    if (((uint)p.flags & (G3D_KH2_SPOT | G3D_SKY)) != G3D_KH2_SPOT || kh2_spot.z <= 0.0f || kh2_spot.w <= 0.0f) {
        return 1.0f;
    }
    const float2 ds = float2(at.x / (float)scale + (float)origin_x, at.y / (float)scale);
    return 0.5f + 0.5f * smoothstep(0.25f, 1.0f, length((ds - kh2_spot.xy) / kh2_spot.zw));
}
bool sky_at_distance(Polygon p)
{
    return ((uint)p.flags & G3D_SKY) != 0u && (((uint)p.flags >> 8) & 0xffu) == 0xfcu;
}
// gfx/g3d.h KHDAYS_G3D_IS_KH2_MAP: a KH2 map's polygon, a sky only at its distance (a mod's sky's layer has the bit)
bool kh2_map_polygon(Polygon p)
{
    return ((uint)p.flags & G3D_SKY) != 0u ? sky_at_distance(p) : ((uint)p.flags & G3D_KH2_MAP) != 0u;
}
// gfx/g3d.h KHDAYS_G3D_KH2_FOG: polygon `p`'s colour (0..1) at distance `w` (the DS's 0x1000 one) fogged as KH2 fogs
// with the frame's fog (the includer's kh2_fog0: on, near, far, min; kh2_fog1: max, colour): F = 255 (far - w) /
// (far - near) between min and max, the colour F / 255 its own and the rest the fog's (kn::VU1Draw, the GS's FOG)
// (kh2_fog0.x 2: the whole world's: every polygon but the HUD's, a sky's, a sequence's, a marker's and the screen
// layer's, drawn orthographically). Never a KH2 effect's, a map's alpha pass aside: KH2 draws its sprites with PRIM 0x54
// and its effect models with 0x4b, 0x4c, 0x5b and 0x5c, no FGE in them (PS3 SHAPE_HEADER::send, op_md_all)
static const uint G3D_KH2_FOG = 0x80000000u;
// (never a Days effect's left out, gfx/g3d.h KHDAYS_G3D_UNFOGGED 0x2000: a sky's layer has the bit, and no fog either)
bool kh2_fog_applies(Polygon p)
{
    const uint f = (uint)p.flags;
    const bool effect = (f & (G3D_EFFECT | G3D_EFFECT_WORLD)) == G3D_EFFECT;
    // HUD 0x1, sky 0x10 (fogged only when marked: dk::Sky's sky 0 has none), sequence 0x20, marker 0x40,
    // orthographic 0x400 (gfx/g3d.h KHDAYS_G3D_ORTHOGRAPHIC: the field's panel, the room change's wipe)
    const bool world = kh2_fog0.x >= 2.0f && (f & 0x2471u) == 0u;
    return kh2_fog0.x != 0.0f && !effect && ((f & G3D_KH2_FOG) != 0u || world);
}
// The polygon's DS fog bit (POLYGON_ATTR bit 15), none where KH2's fog takes its place
uint ds_fog_bit(Polygon p)
{
    return kh2_fog_applies(p) ? 0u : (p.attr >> 15) & 1u;
}
float3 kh2_fogged(Polygon p, float3 rgb, float w)
{
    if (!kh2_fog_applies(p)) {
        return rgb;
    }
    float f = clamp(255.0f * (kh2_fog0.z - w) / max(kh2_fog0.z - kh2_fog0.y, 1.0f), kh2_fog0.w, kh2_fog1.x);
    if (kh2_fog0.y < 0.0f) {
        // a KH1 room's (its near negated): KH1's sub_1402A0760, F = a / w + b from 255 at near to b past far
        const float n = -kh2_fog0.y, d = max(kh2_fog0.z - n, 1.0f);
        const float a = n * kh2_fog0.z * (kh2_fog1.x - kh2_fog0.w) / d;
        const float b = ((n + kh2_fog0.z) * (kh2_fog0.w - kh2_fog1.x) / d + kh2_fog1.x + kh2_fog0.w) * 0.5f;
        f = w <= n ? 255.0f : (w >= kh2_fog0.z ? b : clamp(a / w + b, 0.0f, 255.0f));
    }
    return lerp(kh2_fog1.yzw, rgb, f / 255.0f);
}

// The depth past z / w 0.999 while a KH2 map is drawn (the includer's kh2_far): 0.999 to 0.9998 by the distance w (the
// DS's 0x1000 a unit) from 2^5 to 2^20 units, a pixel's own, for every polygon but the screen layer's (HUD 0x1, marker
// 0x40, orthographic 0x400), and always a sky's: KH2's HD build tests its map against its skies' depth
// (kn::send_VU1DRAW_CLEARZBUFFER clears nothing), so they sort by distance however far. By the distance's fourth root
// undone (2^-1.25 at 2^5 units, 2^-5 at 2^20): finer near than a log (docs/KH2_MAPS.md)
float far_ratio(float w)
{
    const float from = 0.42044821f, to = 0.03125f, at = sqrt(sqrt(4096.0f / max(w, 1.0f)));
    return 0.999f + 0.0008f * saturate((from - at) / (from - to));
}
uint polygon_depth(Polygon p, float z, float w, uint wbuffer)
{
    const uint f = (uint)p.flags;
    if (sky_at_distance(p)) {
        return depth_of(far_ratio(w), w, wbuffer);
    }
    // (HUD, marker, orthographic; a mod's sky keeps its layer's depth, bits 8-15 its layer)
    if (kh2_far != 0u && wbuffer == 0u && z > 0.999f && (f & (0x441u | G3D_SKY)) == 0u) {
        // the map's alpha pass a step nearer (an effect's bit alone: a shadow sprite's receiver ID has it): a step is
        // 0.03 units here, the 8 kh2_map/sender.h puts it nearer under 0.999 put a window half a unit before its
        // curtains
        const uint pass = G3D_EFFECT | G3D_EFFECT_WORLD;
        return depth_of(far_ratio(w), w, 0u) - ((f & pass) == pass ? 1u : 0u);
    }
    return depth_of(z, w, wbuffer);
}

// The texels polygon `p` maps: its vertices' coordinates bound what any of
// its pixels reads (an interpolation stays between them). x, y the first
// texel in s and t, z, w the last.
int4 polygon_texels(Polygon p)
{
    float s0 = 1e30f, s1 = -1e30f, t0 = 1e30f, t1 = -1e30f;
    for (int i = 0; i < p.count; ++i) {
        const Vertex v = vertex_at(p.first + i);
        s0 = min(s0, v.s);
        s1 = max(s1, v.s);
        t0 = min(t0, v.t);
        t1 = max(t1, v.t);
    }
    {
        const int a = (int)floor(s0 / 16.0f), b = (int)floor(t0 / 16.0f);
        return int4(a, b, max(a, (int)ceil(s1 / 16.0f) - 1), max(b, (int)ceil(t1 / 16.0f) - 1));
    }
}

// Whether polygon p shows its texture at its own size or smaller in screen space (an orthographic
// projection): the game's 2D drawn with the 3D engine, the HUD, the day cards, the noise over Sora's
// memories. Smoothing leaves those sharp, as the 2D layers are; a magnified texture (the title's
// logo) is still smoothed. With screen space stretched this frame, in the DS's own pixels.
bool pixel_art(Polygon p)
{
    float screen = 0.0f, texels = 0.0f;
    for (int i = 0; i < p.count; ++i) {
        const Vertex a = vertex_at(p.first + i), b = vertex_at(p.first + (i + 1) % p.count);
        if (a.w != 4096.0f) {
            return false;
        }
        screen += a.x * b.y - b.x * a.y;
        texels += (a.s * b.t - b.s * a.t) / 256.0f;
    }
    {
        const float stretch = (smooth & 2u) != 0u ? (float)width / (float)scale / 256.0f : 1.0f;
        return p.count > 0 && abs(screen) <= 1.25f * stretch * abs(texels);
    }
}

// ---- Replacement textures (runtime/mods/textures.h): HD from mods ----

#include "g3d_atlas.hlsli"

// A coordinate wrapped as `wrap` wraps a texel's, kept fractional: in [0, size).
float wrapf(float c, float size, uint repeat, uint flip)
{
    if (repeat == 0u) {
        return clamp(c, 0.0f, size - 0.001f);
    }
    if (flip != 0u) {
        const float period = c - floor(c / (2.0f * size)) * 2.0f * size;
        return min(period >= size ? 2.0f * size - period : period, size - 0.001f);
    }
    return c - floor(c / size) * size;
}

// One of the replacement's texels: 6-bit RGB in xyz, alpha 0-31 in w.
int4 hd_at(uint4 e, int x, int y)
{
    const uint c = hd.Load((e.x + (uint)y * e.y + (uint)x) * 4u);
    const uint cut = fine != 0u ? 0u : 2u;
    return int4((int)((c & 255u) >> cut), (int)(((c >> 8) & 255u) >> cut), (int)(((c >> 16) & 255u) >> cut),
                (int)((c >> 24) >> 3));
}

// The same for any entry, an atlas page's too (its largest level's texel).
int4 hd_nearest(uint4 e, int x, int y)
{
    if ((e.w & HD_ATLAS) != 0u) {
        const int4 c = (int4)round(atlas_texel(e, x, y) * 255.0f);
        const int cut = fine != 0u ? 0 : 2;
        return int4(c.x >> cut, c.y >> cut, c.z >> cut, c.w >> 3);
    }
    return hd_at(e, x, y);
}

// A still picture's smaller copies follow its texels, each half the one before
// (host/render/gpu_hd.c SMALLER): level `level`'s first texel, width and height, with
// the entry's info, as an entry.
static const uint HD_SMALLER = 8u;
// runtime/mods/textures.h KHDAYS_REPLACEMENT_KH2: a KH2 picture, read smoothed whatever the setting
static const uint HD_KH2 = 0x80u;

uint4 hd_level(uint4 e, int level)
{
    uint first = e.x, w = e.y, h = e.z;
    for (int k = 0; k < level && (w > 1u || h > 1u); ++k) {
        first += w * h;
        w = max(w >> 1, 1u);
        h = max(h >> 1, 1u);
    }
    return uint4(first, w, h, e.w);
}

// The last level: a texel.
int hd_levels(uint4 e)
{
    if ((e.w & HD_SMALLER) == 0u) {
        return 0;
    }
    return (int)firstbithigh(max(e.y, e.z));
}

// Level `l` (an entry from hd_level) of polygon `p`'s replacement at (u, v),
// its own texels: the four around it, alpha-weighted (as smoothed_texel), only
// the polygon's own texels (`b`: polygon_texels) when they lie within one period of
// the texture. Colour 0-255 or 0-63 (fine) in xyz, alpha 0-31 in w.
// A KH2 map's takes only the level's texels wholly within its own when there are any: its pages hold many
// pictures side by side, and a smaller copy's texel across two showed the neighbour's colour far away.
float4 hd_blend(Polygon p, uint4 l, float u, float v, float ss, float ts, int4 b)
{
    const uint rs = (p.tex >> 16) & 1u, rt = (p.tex >> 17) & 1u, fs = (p.tex >> 18) & 1u, ft = (p.tex >> 19) & 1u;
    const float fu = u - 0.5f, fv = v - 0.5f;
    const int x0 = (int)floor(fu), y0 = (int)floor(fv);
    const float du = fu - (float)x0, dv = fv - (float)y0;
    const bool inside = b.x >= 0 && b.y >= 0 && b.z < (int)ss && b.w < (int)ts;
    int ulo = inside ? (int)floor((float)b.x * (float)l.y / ss) : -100000;
    int uhi = inside ? (int)ceil((float)(b.z + 1) * (float)l.y / ss) - 1 : 100000;
    int vlo = inside ? (int)floor((float)b.y * (float)l.z / ts) : -100000;
    int vhi = inside ? (int)ceil((float)(b.w + 1) * (float)l.z / ts) - 1 : 100000;
    if (inside && kh2_map_polygon(p)) {
        const int u0 = (int)ceil((float)b.x * (float)l.y / ss), u1 = (int)floor((float)(b.z + 1) * (float)l.y / ss) - 1;
        const int v0 = (int)ceil((float)b.y * (float)l.z / ts), v1 = (int)floor((float)(b.w + 1) * (float)l.z / ts) - 1;
        if (u0 <= u1) {
            ulo = u0;
            uhi = u1;
        }
        if (v0 <= v1) {
            vlo = v0;
            vhi = v1;
        }
    }
    float3 color = float3(0.0f, 0.0f, 0.0f);
    float alpha = 0.0f;
    for (int k = 0; k < 4; ++k) {
        const int kx = k & 1, ky = k >> 1;
        const int ux = clamp(x0 + kx, ulo, max(ulo, uhi)), vy = clamp(y0 + ky, vlo, max(vlo, vhi));
        const int4 c = hd_at(l, wrap_any(ux, (int)l.y, rs, fs), wrap_any(vy, (int)l.z, rt, ft));
        const float a = (float)c.w * (kx != 0 ? du : 1.0f - du) * (ky != 0 ? dv : 1.0f - dv);
        color += a * float3((float)c.x, (float)c.y, (float)c.z);
        alpha += a;
    }
    return float4(alpha > 0.0f ? color / alpha : float3(0.0f, 0.0f, 0.0f), alpha);
}

// An atlas page's polygon `p` reads at (s, t) (the original's texels; `grad` their change a pixel along x and y),
// 0..1: the page's own texels and levels, read as KH2's card reads them (g3d_atlas.hlsli atlas_page) -- a KH2 map's
// (its opaque pass or its alpha pass, KH2's BG shaders) anisotropically. No hold on the polygon's own texels: KH2 has
// none.
float4 atlas_read(Polygon p, uint4 e, float s, float t, float4 grad)
{
    const float ss = (float)(8u << ((p.tex >> 20) & 7u)), ts = (float)(8u << ((p.tex >> 23) & 7u));
    const uint2 repeat = uint2((p.tex >> 16) & 1u, (p.tex >> 17) & 1u);
    const uint2 flip = uint2((p.tex >> 18) & 1u, (p.tex >> 19) & 1u);
    const float2 k = float2((float)e.y / ss, (float)e.z / ts);
    return atlas_page(e, float2(s, t) * k, grad * float4(k, k), repeat, flip, kh2_map_polygon(p), (smooth >> 8) & 31u);
}

// Polygon `p`'s replacement at (s, t), the original's texels: the same place of the original's
// mapping at the replacement's resolution, nearest or smoothed; a smaller copy where a pixel spans more
// than one texel (`grad`: the texels' change a pixel along x, then y). Colours in 8 bits when `fine`, else cut to the
// DS's 6. A KH2 effect's, model's or map's picture (HD_KH2) is read smoothed whatever the setting: KH2's HD build
// filters them all; an atlas page (KH2's on the card) by the card's filtering, a map's opaque pass tested as KH2's.
int4 hd_texel(Polygon p, float s, float t, float4 grad, int4 bounds)
{
    const uint r4 = (uint)p.replacement * 4u;
    const uint4 e = hd.Load4(r4 * 4u);
    if ((e.w & HD_ATLAS) != 0u) {
        const float4 c = atlas_read(p, e, s, t, grad);
        const bool tested = kh2_map_polygon(p) && ((uint)p.flags & G3D_EFFECT) == 0u;
        if (tested ? !atlas_passes(e, c.a) : c.a <= 0.0f) {
            return int4(0, 0, 0, 0);
        }
        const int3 rgb = (int3)round(c.rgb * 255.0f) >> (fine != 0u ? 0 : 2);
        return int4(rgb, tested ? 31 : (int)round(c.a * 31.0f));
    }
    const float footprint = max(length(grad.xy), length(grad.zw));
    const float ss = (float)(8 << ((p.tex >> 20) & 7u)), ts = (float)(8 << ((p.tex >> 23) & 7u));
    const uint rs = (p.tex >> 16) & 1u, rt = (p.tex >> 17) & 1u, fs = (p.tex >> 18) & 1u, ft = (p.tex >> 19) & 1u;
    const float ws = wrapf(s, ss, rs, fs), wt = wrapf(t, ts, rt, ft);
    // the level: log2 of the replacement's texels to a pixel
    const int last = hd_levels(e);
    const float texels = footprint * max((float)e.y / ss, (float)e.z / ts);
    const float lod = last > 0 && texels > 1.0f ? min(log2(texels), (float)last) : 0.0f;
    if ((smooth & 1u) == 0u && ((uint)p.flags & G3D_EFFECT) == 0u && (e.w & HD_KH2) == 0u) {
        const uint4 l = hd_level(e, (int)round(lod));
        const float u = ws * (float)l.y / ss, v = wt * (float)l.z / ts;
        return hd_at(l, clamp((int)floor(u), 0, (int)l.y - 1), clamp((int)floor(v), 0, (int)l.z - 1));
    }
    {
        const int l0 = (int)floor(lod);
        const float f = lod - (float)l0;
        const uint4 a = hd_level(e, l0);
        float4 c = hd_blend(p, a, ws * (float)a.y / ss, wt * (float)a.z / ts, ss, ts, bounds);
        if (f > 0.0f && l0 < last) {
            const uint4 b = hd_level(e, l0 + 1);
            const float4 d = hd_blend(p, b, ws * (float)b.y / ss, wt * (float)b.z / ts, ss, ts, bounds);
            const float wa = c.w * (1.0f - f), wb = d.w * f;
            c = float4(wa + wb > 0.0f ? (c.xyz * wa + d.xyz * wb) / (wa + wb) : c.xyz, wa + wb);
        }
        // a KH2 map's opaque pass tests the filtered alpha and draws what passes solid (TEST 0x5010d, ALPHA 0x2a):
        // its texels hold the test's answer (kh2_map/pictures.cpp texture), so the edge lies halfway between them
        const bool tested = kh2_map_polygon(p) && ((uint)p.flags & G3D_EFFECT) == 0u;
        if (tested ? c.w < 15.5f : c.w <= 0.0f) {
            return int4(0, 0, 0, 0);
        }
        return int4((int3)min(round(c.xyz), fine != 0u ? 255.0f : 63.0f), tested ? 31 : (int)min(round(c.w), 31.0f));
    }
}

// The polygon's alpha at a pixel (gpu3d.c plot): wire-frame polygons (alpha 0) solid on their edges only,
// a mod's model's vertex alpha (`vertex_alpha`, the vertices' there) blended across the polygon. 0: the
// pixel is not drawn.
int polygon_alpha(Polygon p, float vertex_alpha, uint edge)
{
    const int alpha = (int)((p.attr >> 16) & 31u);
    if (alpha == 0) {
        return edge != 0u ? 31 : 0;
    }
    if (((uint)p.flags & G3D_MOD) != 0u) {
        return (int)((float)alpha * saturate(vertex_alpha) + 0.5f);
    }
    return alpha;
}

// The colour polygon `p` gives a pixel, before the alpha test (gpu3d.c plot): its vertex colour there
// (`shade`, 0-63 a channel) and texel at (s, t) (texels) by the polygon's mode. `grad`: the texels' change a
// pixel along x and y (a replacement's smaller copies, hd_texel); `art`: pixel_art(p), `texels`: polygon_texels(p),
// needed only with smoothing. RGB at the pass's precision, alpha 0-31.
int4 polygon_color(Polygon p, int alpha, float3 shade, float s, float t, float4 grad, bool art, int4 texels)
{
    const uint mode = (p.attr >> 4) & 3u;
    // the vertex colour, 6 bits as the DS's (or scaled to 8 when fine)
    const float vscale = fine != 0u ? 255.0f / 63.0f : 1.0f;
    const int cmax = fine != 0u ? 255 : 63;
    precise float rf = shade.x * vscale + 0.5f;
    precise float gf = shade.y * vscale + 0.5f;
    precise float bf = shade.z * vscale + 0.5f;
    // a KH2 map's to twice the full one: KH2's MODULATE, the picture times the colour over 0x80 (the HD build's
    // TexColorScale.x 255 / 128 for every 3D draw, RSXDeviceImpl::flushContext), the result held to the full one; a
    // KH2 sky's too, at its distance, as dk::OctDrawFile::drawSkyObject keeps it on
    const int vmax = kh2_map_polygon(p) ? 2 * cmax : cmax;
    const int rw = clamp((int)rf, 0, vmax), gw = clamp((int)gf, 0, vmax), bw = clamp((int)bf, 0, vmax);
    const int rv = min(rw, cmax), gv = min(gw, cmax), bv = min(bw, cmax);
    int r, gg, b, a;
    {
        const uint format = (p.tex >> 26) & 7u;
        int rt = cmax, gt = cmax, bt = cmax, at6 = 63, at5 = 31;
        // the modulation's divisor (256 or 64) as a shift: every product divided is positive, and a division by a
        // value only known at run time is many instructions on a phone's card
        const int unit_shift = fine != 0u ? 8 : 6;
        const int av6 = expand_alpha(alpha);
        const bool textured = format != 0u && (disp3dcnt & 1u) != 0u;
        if (textured) {
            if (p.replacement >= 0) {
                const int4 c = hd_texel(p, s, t, grad, texels);
                rt = c.x;
                gt = c.y;
                bt = c.z;
                at5 = c.w;
            } else {
                const uint tx = (smooth & 1u) != 0u && !art ? smoothed_texel(p.tex, p.pltt, s, t, texels)
                                                            : texel(p.tex, p.pltt, (int)floor(s), (int)floor(t));
                at5 = (int)((tx >> 16) & 31u);
                rt = channel5((int)(tx & 31u));
                gt = channel5((int)((tx >> 5) & 31u));
                bt = channel5((int)((tx >> 10) & 31u));
            }
            at6 = expand_alpha(at5);
        }
        if (mode == 1u && textured) {  // decal
            if (at5 == 0) { r = rv; gg = gv; b = bv; }
            else if (at5 == 31) { r = rt; gg = gt; b = bt; }
            else if (fine != 0u) {
                r = (rt * at5 + rv * (31 - at5)) / 31;
                gg = (gt * at5 + gv * (31 - at5)) / 31;
                b = (bt * at5 + bv * (31 - at5)) / 31;
            } else {
                r = (rt * at5 + rv * (63 - at5)) / 64;
                gg = (gt * at5 + gv * (63 - at5)) / 64;
                b = (bt * at5 + bv * (63 - at5)) / 64;
            }
            a = av6;
        } else if (mode == 2u) {  // toon / highlight: the red component indexes the table
            const uint t16 = toon_entry((uint)(rv >> 1));
            const int rs = channel5((int)(t16 & 31u)), gs = channel5((int)((t16 >> 5) & 31u)),
                      bs = channel5((int)((t16 >> 10) & 31u));
            r = ((rt + 1) * (rs + 1) - 1) >> unit_shift;
            gg = ((gt + 1) * (gs + 1) - 1) >> unit_shift;
            b = ((bt + 1) * (bs + 1) - 1) >> unit_shift;
            if ((disp3dcnt & 2u) != 0u) {
                r = min(r + rs, cmax);
                gg = min(gg + gs, cmax);
                b = min(b + bs, cmax);
            }
            a = ((at6 + 1) * (av6 + 1) - 1) / 64;
        } else {  // modulation (and shadow)
            r = min(((rt + 1) * (rw + 1) - 1) >> unit_shift, cmax);
            gg = min(((gt + 1) * (gw + 1) - 1) >> unit_shift, cmax);
            b = min(((bt + 1) * (bw + 1) - 1) >> unit_shift, cmax);
            a = ((at6 + 1) * (av6 + 1) - 1) / 64;
        }
        a >>= 1;  // back to 5 bits
    }
    // a mod's model in a colour's flash: the PS2 GS's fog, (F x the colour + (255 - F) x the fog's) >> 8
    if (((uint)p.flags & G3D_MOD_FLASH) != 0u) {
        const int f = (int)(p.pltt & 255u);
        const int fr = (int)((p.pltt >> 8) & 255u) * cmax / 255, fg = (int)((p.pltt >> 16) & 255u) * cmax / 255,
                  fb = (int)(p.pltt >> 24) * cmax / 255;
        r = (r * f + fr * (255 - f)) >> 8;
        gg = (gg * f + fg * (255 - f)) >> 8;
        b = (b * f + fb * (255 - f)) >> 8;
    }
    return int4(r, gg, b, a);
}

// A KH2 effect's picture at (s, t) as the GS reads it (TEX1's LINEAR, as KINGDOM HEARTS II's PC build does its
// effects' HD pictures, which hold no smaller copies): the picture at its full size, the four texels around the place
// mixed by their distances alone -- colour and alpha as they are, a clear texel's colour counted as any other's --
// within the polygon's own texels (`b`: polygon_texels) when they lie within one period; 8-bit colour and alpha,
// 0..1. hd_texel weights the colours by their alpha and reads smaller copies far away, which a Days picture wants:
// on an added effect that gave a halo its core's colour (Final Xemnas's lasers' red rims came out as their beige
// cores)
float4 effect_texel(Polygon p, float s, float t, float4 grad, int4 b)
{
    const uint4 e = hd.Load4((uint)p.replacement * 16u);
    if ((e.w & HD_ATLAS) != 0u) {
        return atlas_read(p, e, s, t, grad); // (KH2's card's filtering)
    }
    const float ss = (float)(8 << ((p.tex >> 20) & 7u)), ts = (float)(8 << ((p.tex >> 23) & 7u));
    const uint rs = (p.tex >> 16) & 1u, rt = (p.tex >> 17) & 1u, fs = (p.tex >> 18) & 1u, ft = (p.tex >> 19) & 1u;
    const float fu = wrapf(s, ss, rs, fs) * (float)e.y / ss - 0.5f, fv = wrapf(t, ts, rt, ft) * (float)e.z / ts - 0.5f;
    const int x0 = (int)floor(fu), y0 = (int)floor(fv);
    const float du = fu - (float)x0, dv = fv - (float)y0;
    const bool inside = b.x >= 0 && b.y >= 0 && b.z < (int)ss && b.w < (int)ts;
    const int ulo = inside ? (int)floor((float)b.x * (float)e.y / ss) : -100000;
    const int uhi = inside ? (int)ceil((float)(b.z + 1) * (float)e.y / ss) - 1 : 100000;
    const int vlo = inside ? (int)floor((float)b.y * (float)e.z / ts) : -100000;
    const int vhi = inside ? (int)ceil((float)(b.w + 1) * (float)e.z / ts) - 1 : 100000;
    float4 c = float4(0.0f, 0.0f, 0.0f, 0.0f);
    for (int k = 0; k < 4; ++k) {
        const int kx = k & 1, ky = k >> 1;
        const int x = wrap_any(clamp(x0 + kx, ulo, max(ulo, uhi)), (int)e.y, rs, fs);
        const int y = wrap_any(clamp(y0 + ky, vlo, max(vlo, vhi)), (int)e.z, rt, ft);
        const uint w = hd.Load((e.x + (uint)y * e.y + (uint)x) * 4u);
        const float4 texel = float4((float)(w & 255u), (float)((w >> 8) & 255u), (float)((w >> 16) & 255u),
                                    (float)(w >> 24)) / 255.0f;
        c += texel * ((kx != 0 ? du : 1.0f - du) * (ky != 0 ? dv : 1.0f - dv));
    }
    return c;
}

// gfx/g3d.h KHDAYS_G3D_GLOW, KHDAYS_G3D_GLOW_TEXELS: whether polygon p's pixel at (s, t) glows -- all of it, or where
// its replacement's texel (the nearest of its largest picture) has the alpha 255 (kh2_map/pictures.cpp marks KH2's
// glare so); none for a shadow's (its receiver in these bits: character_shadow.h)
static const uint G3D_GLOW = 0x200000u;
static const uint G3D_GLOW_TEXELS = 0x400000u;
uint glow_at(Polygon p, float s, float t)
{
    const uint f = (uint)p.flags;
    if ((f & 0x10000u) != 0u || (f & (G3D_GLOW | G3D_GLOW_TEXELS)) == 0u) {
        return 0u;
    }
    if ((f & G3D_GLOW) != 0u) {
        return 1u;
    }
    if (p.replacement < 0) {
        return 0u;
    }
    const uint4 e = hd.Load4((uint)p.replacement * 16u);
    const float ss = (float)(8 << ((p.tex >> 20) & 7u)), ts = (float)(8 << ((p.tex >> 23) & 7u));
    const uint rs = (p.tex >> 16) & 1u, rt = (p.tex >> 17) & 1u, fs = (p.tex >> 18) & 1u, ft = (p.tex >> 19) & 1u;
    const int x = clamp((int)floor(wrapf(s, ss, rs, fs) * (float)e.y / ss), 0, (int)e.y - 1);
    const int y = clamp((int)floor(wrapf(t, ts, rt, ft) * (float)e.z / ts), 0, (int)e.z - 1);
    if ((e.w & HD_ATLAS) != 0u) {
        // marked as kn::send_BG_KICK marks: the texel's alpha over 0x80, where the opaque pass draws it
        const float a = atlas_texel(e, x, y).a;
        return a * 255.0f > 128.5f && atlas_passes(e, a) ? 1u : 0u;
    }
    return (hd.Load((e.x + (uint)y * e.y + (uint)x) * 4u) >> 24) == 255u ? 1u : 0u;
}

// A KH2 effect's pixel before its blend (the GS's MODULATE): its picture's texel (a replacement: effect_texel) times
// the vertex colour as a factor (`shade`: 63 the GS's 0x80, 1, up to twice that), its alpha the texel's times the
// vertex's. Without a picture (TME off) the vertex colour is the colour itself, 0x80 of 0xff: half the factor's.
// Colour and alpha 0..1.
float4 effect_color(Polygon p, float3 shade, float valpha, float s, float t, float4 grad, int4 texels)
{
    float3 rgb = float3(128.0f, 128.0f, 128.0f) / 255.0f;
    float a = 1.0f;
    if (((p.tex >> 26) & 7u) != 0u && p.replacement >= 0) {
        const float4 c = effect_texel(p, s, t, grad, texels);
        rgb = c.rgb;
        a = c.a;
    }
    return float4(saturate(rgb * shade / 63.0f), saturate(a * valpha));
}

#if defined(G3D_SCREEN_PICTURE)
// A KH2 screen distortion's pixel (KHDAYS_G3D_EFFECT_SCREEN): the 3D drawn the frame before (`previous3d`, its texels
// as raster3d.hlsl packs them, a word each; `smooth` bit 2 when it is the frame before's) at the DS pixel (x, y) its
// coordinates give, between its four nearest texels by their coverage, times the vertex colour as a factor; its alpha
// the vertex's times that coverage, so an empty 3D pixel (the 2D behind it) has nothing drawn over it.
float4 screen_color(float3 shade, float valpha, float x, float y)
{
    if ((smooth & 4u) == 0u) {
        return float4(0.0f, 0.0f, 0.0f, 0.0f);
    }
    const float2 at = float2((x - (float)origin_x) * (float)scale, y * (float)scale) - 0.5f;
    const float2 base = floor(at), f = at - base;
    const float cmax = fine != 0u ? 255.0f : 63.0f;
    float3 rgb = float3(0.0f, 0.0f, 0.0f);
    float cover = 0.0f;
    for (int k = 0; k < 4; ++k) {
        const int2 q = clamp((int2)base + int2(k & 1, k >> 1), int2(0, 0), int2((int)width - 1, (int)height - 1));
        const uint c = previous3d.Load(((uint)q.y * width + (uint)q.x) * 4u);
        const float share = ((k & 1) != 0 ? f.x : 1.0f - f.x) * ((k >> 1) != 0 ? f.y : 1.0f - f.y);
        const float a = (float)((c >> 24) & 31u) / 31.0f * share;
        rgb += float3((float)(c & 0xffu), (float)((c >> 8) & 0xffu), (float)((c >> 16) & 0xffu)) / cmax * a;
        cover += a;
    }
    if (cover <= 0.0f) {
        return float4(0.0f, 0.0f, 0.0f, 0.0f);
    }
    return float4(saturate(rgb / cover * shade / 63.0f), saturate(cover * valpha));
}
#else
// a stage without the picture (native3d.hlsl's vertex shader, which never colours a pixel)
float4 screen_color(float3 shade, float valpha, float x, float y)
{
    return float4(0.0f, 0.0f, 0.0f, 0.0f);
}
#endif

// The GS's blend of an effect's pixel (`alpha` its ALPHA byte): (A - B) * C + D, A, B and D the source colour,
// the colour there or 0, C the source alpha, the colour there's alpha or FIX (0 here: no effect sets it).
float3 gs_blend(uint alpha, float3 cs, float as_, float3 cd, float ad)
{
    const uint A = alpha & 3u, B = (alpha >> 2) & 3u, C = (alpha >> 4) & 3u, D = (alpha >> 6) & 3u;
    const float3 none = float3(0.0f, 0.0f, 0.0f);
    const float3 a = A == 0u ? cs : (A == 1u ? cd : none);
    const float3 b = B == 0u ? cs : (B == 1u ? cd : none);
    const float3 d = D == 0u ? cs : (D == 1u ? cd : none);
    const float c = C == 0u ? as_ : (C == 1u ? ad : 0.0f);
    return saturate((a - b) * c + d);
}
