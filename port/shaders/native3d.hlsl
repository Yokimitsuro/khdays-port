// The 3D list drawn by the graphics card's own rasterizer (docs/RENDERING.md, "The native 3D"): each
// polygon a fan of triangles, its pixels coloured by gpu3d.c's rules (g3d_polygon.hlsli) and kept in seven
// targets that native3d_pack.hlsl turns into raster3d.hlsl's two:
//   0 RGBA8     the colour, each translucent pixel blended over what was there (rgb), and how much of the
//               first translucent colour drawn over an empty pixel still shows (a): the DS gives an empty
//               pixel (alpha 0) that colour whole, which the pack adds back from target 1
//   1 RGBA8     that first colour (rgb), and whether there is one (a)
//   2 RGBA8     the fog bit (r), where the pixel takes it (a)
//   3 RGBA8     the opaque polygon ID / 255 (r) and the edge bit (g), where an opaque pixel is drawn (a)
//   4 RGBA8     translucent (r), shown over the 2D (g), the alpha / 31 (a: the largest drawn)
//   5 R32_UINT  the depth, 24 bits, where the depth buffer takes it
//   6 RGBA8     the last clip volume owner's polygon ID / 255 (r) and fog bit (g) drawn here (a), for the pack
// A picture writes 1, 2, 3, 5 and 6 only when what finishes it reads them (gpu_native3d.c OUT_*). The stencil
// holds the ID of the last polygon drawn (bits 0-5), whether it was translucent (6) and the shadow masks'
// bit (7), which an enhanced shadow's receiver also sets where it is drawn (cleared after them). The host
// draws the polygons in the list's order (gpu_native3d.c).

#if defined(STAGE_VS)
ByteAddressBuffer polys : register(t0, space0);
ByteAddressBuffer verts : register(t1, space0);
ByteAddressBuffer vram : register(t2, space0);
ByteAddressBuffer hd : register(t3, space0);
#else
// KH2's pictures on the card first: SDL numbers a stage's sampled textures before its buffers
#define ATLAS_SPACE space2
#define ATLAS_SET 2
#include "g3d_atlas.hlsli"
ByteAddressBuffer polys : register(t2, space2);
ByteAddressBuffer verts : register(t3, space2);
ByteAddressBuffer vram : register(t4, space2); // the texture slots (512 KB), then the palette slots (96 KB)
ByteAddressBuffer hd : register(t5, space2);   // the replacements (host/render/gpu_hd.h)
ByteAddressBuffer previous3d : register(t6, space2);  // the 3D drawn the frame before (gpu_raster3d.c)
ByteAddressBuffer shadow_mask : register(t7, space2); // the enhanced shadows' masks (gpu_raster3d.c shadow_soft)
ByteAddressBuffer clip3d : register(t8, space2);     // each pixel's clip volumes (clip3d.hlsl)
#if defined(NATIVE3D_SEQUENCE)
ByteAddressBuffer sequences : register(t9, space2); // the list's native sequences (gpu_raster3d.c)
#define KSI_SHADER
#include "../gfx/sequence_image.h"
uint seq_word(uint program, uint at)
{
    return sequences.Load((program * KSI_WORDS + at) * 4u);
}
uint seq_hd_word(uint at)
{
    return hd.Load(at);
}
#include "kh2_sequence_sample.hlsli"
#endif
#define G3D_SCREEN_PICTURE
#endif

#include "native3d_params.hlsli"
#include "g3d_vram.hlsli"
#include "g3d_polygon.hlsli"

static const uint G3D_CLIP_OWNER = 0x40000000u; // KHDAYS_G3D_CLIP_OWNER: a clip volume's model's, drawn inside
static const uint G3D_UNCLIPPED = 0x61u | G3D_CLIP_OWNER; // HUD, sequence, marker and owners: never left out
static const uint G3D_SHADOW_RECEIVER = 0x10000u;      // gfx/character_shadow.h KHDAYS_G3D_SHADOW_RECEIVER
static const uint G3D_SHADOW_SPRITE = 0x100u;          // ... KHDAYS_G3D_SHADOW_SPRITE (a receiver's alone)

// The depth buffer's test while a KH2 map is drawn (kh2_depth, gpu_native3d.c): the world's KH2's, z = F / (F - N) -
// F N / ((F - N) w), N and F its near and far planes (Axa::ViewProjectionMatrix 0x59ec80, kn::Projection::set
// 0xd9370; the area's near, kh2_map/draw.cpp kh2_near_of; docs/KH2_MAPS.md, "Depth"). 0: the DS's (the screen layer's:
// HUD 0x1, marker 0x40, orthographic 0x400), 1: KH2's, 2: a mod's sky's, behind the map
uint kh2_depth_kind(Polygon p)
{
    const uint f = (uint)p.flags;
    if (kh2_depth.y <= 0.0f) {
        return 0u;
    }
    if ((f & G3D_SKY) != 0u) {
        return sky_at_distance(p) ? 1u : 2u; // (bits 8-15 its layer: 0xfc, at its distance, has 0x400)
    }
    return (f & 0x441u) != 0u ? 0u : 1u;
}
// a mod's sky's: its z / w (0.9999 to 0.99995, its layers 2^-19.3 apart: g3d_geometry.c MOD_SKY_END) to the 134
// steps of 2^-24 before 1, each layer two of them, in order
float kh2_sky_depth(float z)
{
    return 1.0f - (1.0f - z) * 0.08f;
}
// a KH2 map's alpha pass (an effect's bit alone: a shadow sprite's receiver ID has it)
bool kh2_alpha_pass(Polygon p)
{
    const uint pass = G3D_EFFECT | G3D_EFFECT_WORLD;
    return ((uint)p.flags & pass) == pass && !sky_at_distance(p);
}
// KH2's depth at z / w `z` and distance `w`. A KH2 map's polygon (its alpha pass too, at the opaque pass's depth: one
// shader draws both, createParameterBG 0x697aa0), a sky at its distance and a mod's past 0.9999 (MOD_FAR) by w: z / w's
// rounding far out is several of the depth's steps, w's a thousandth of one. Another by z / w, exactly (z / w = A +
// C / w, KH2's a line in 1 / w: kh2_map_fog.h khdays_kh2_depth_line), so a depth moved by z alone stays moved (a PAX
// sprite's ZcrctPos)
float kh2_depth_at(Polygon p, float z, float w)
{
    if (z < 0.9999f - 1e-6f && !kh2_map_polygon(p) && !kh2_alpha_pass(p)) {
        return kh2_depth.z + kh2_depth.w * z;
    }
    return kh2_depth.y - kh2_depth.x / max(w, 1e-6f);
}
// Polygon `p`'s depth against a clip volume's (polygon_depth's measure): an effect's at the distance it is tested at
// (kh2_depth_at's, KH2's line in 1 / w turned back), as its pull toward the eye (ZcrctPos) moves z alone and past the
// eye takes z / w over 0.999, which polygon_depth has far out. Any other polygon's own `depth`.
uint clip_depth(Polygon p, uint depth, float z, float w)
{
    if (((uint)p.flags & G3D_EFFECT) == 0u || kh2_depth_kind(p) != 1u || kh2_alpha_pass(p)) {
        return depth;
    }
    const float tested = kh2_depth_at(p, z, w);
    return polygon_depth(p, (tested - kh2_depth.z) / kh2_depth.w, kh2_depth.x / max(kh2_depth.y - tested, 1e-9f), 0u);
}

struct Corner {
    float4 position : SV_Position;
    float4 shade : COLOR0;                     // the vertex colour (0-63 a channel), a mod's vertex alpha
    float2 st : TEXCOORD0;                     // the texture coordinates, 16ths of a texel
    float w : TEXCOORD1;                       // the DS's w, perspective-correct as its interpolation
    noperspective float z : TEXCOORD2;         // z over w, linear over the screen
    nointerpolation uint polygon : TEXCOORD3;  // its index in the list, which of its pixels drawn (bits 30-31)
    nointerpolation uint art : TEXCOORD4;      // pixel_art(p): smoothing leaves it sharp
    nointerpolation int4 texels : TEXCOORD5;   // polygon_texels(p)
};

#if defined(STAGE_VS)
// A triangle's corner (`c`: a vertex, its polygon with which of its pixels the draw takes: 0 all, 1 the
// opaque ones, 2 the translucent ones). The DS's coordinates are the target's at N x, from
// column origin_x: the clip space's, w the DS's own, so the card interpolates colours and coordinates as
// the DS does.
Corner corner_of(uint2 c)
{
    const Vertex v = vertex_at((int)c.x);
    const Polygon p = polygon_at(c.y & 0x3fffffffu);
    const bool smoothing = ((smooth & 1u) != 0u || ((uint)p.flags & G3D_EFFECT) != 0u) && ((p.tex >> 26) & 7u) != 0u;
    Corner o;
    // the depth as the DS's Z buffer has it, over 2^24: z * 2^23 + 0x7ffe00 (depth_of), for native3d_z.hlsl; while a
    // KH2 map is drawn, KH2's (kh2_depth_kind): F (w - N) / (F - N) over w, linear over the screen as the DS's
    const uint kind = kh2_depth_kind(p);
    float depth = clamp(v.z * 0.5f + 8388096.0f / 16777216.0f, 0.0f, 1.0f) * v.w;
    if (kind == 1u) {
        depth = kh2_depth_at(p, v.z, v.w) * v.w; // (each corner KH2's, its pixels' between them as the GS's Z)
    } else if (kind == 2u) {
        depth = kh2_sky_depth(v.z) * v.w;
    }
    o.position = float4((v.x * to_clip.x + to_clip.y) * v.w, (v.y * to_clip.z + to_clip.w) * v.w, depth, v.w);
    o.shade = float4(v.r, v.g, v.b, v.a);
    o.st = float2(v.s, v.t);
    o.w = v.w;
    o.z = v.z;
    o.polygon = c.y;
    o.art = smoothing && p.replacement < 0 && pixel_art(p) ? 1u : 0u;
    // (a replacement's bounds whatever the setting: a KH2 picture is smoothed anyway, hd_texel)
    o.texels = smoothing || (p.replacement >= 0 && ((p.tex >> 26) & 7u) != 0u) ? polygon_texels(p) : int4(0, 0, 0, 0);
    return o;
}

#if !defined(NATIVE3D_BATCH) // (native3d_batch.hlsl's own)
Corner vs_main(uint2 c : TEXCOORD0)
{
    return corner_of(c);
}
#endif
#endif

// Whether the target's pixel at `at` (its centre) is on polygon p's edge as raster3d.hlsl's cover()
// finds it: the first or last of its row in the polygon, or in the polygon's first or last row.
uint edge_at(Polygon p, float2 at)
{
    const float n = (float)scale;
    const int x = (int)floor(at.x), y = (int)floor(at.y);
    int y0 = (int)ceil(p.ymin * n - 0.5f), y1 = (int)ceil(p.ymax * n - 0.5f) - 1;
    float xl = 1e9f, xr = -1e9f;
    if (y1 < y0) {
        return 1u; // flatter than a pixel row: one row, all edge
    }
    if (y == max(y0, 0) || y == min(y1, (int)height - 1)) {
        return 1u;
    }
    {
        const float cy = (float)y + 0.5f;
        for (int i = 0; i < p.count; ++i) {
            const Vertex va = vertex_at(p.first + i), vb = vertex_at(p.first + (i + 1) % p.count);
            const float ay = va.y * n, by = vb.y * n;
            const float ax = (va.x - (float)origin_x) * n, bx = (vb.x - (float)origin_x) * n;
            if (ay == by || cy < min(ay, by) || cy > max(ay, by)) {
                continue;
            }
            {
                const float ex = ax + (bx - ax) * ((cy - ay) / (by - ay));
                xl = min(xl, ex);
                xr = max(xr, ex);
            }
        }
    }
    {
        const int x0 = (int)ceil(xl - 0.5f);
        const int x1 = max((int)ceil(xr - 0.5f) - 1, x0);
        return x == x0 || x == x1 ? 1u : 0u;
    }
}

struct Targets {
    float4 colour : SV_Target0;
    float4 first : SV_Target1;
    float4 fog : SV_Target2;
    float4 opaque : SV_Target3;
    float4 flags : SV_Target4;
    float depth24 : SV_Target5; // a whole number of 24 bits, exact in a float (gpu_native3d.c formats)
    float4 owner : SV_Target6;
#if !defined(NATIVE3D_RASTER_DEPTH)
    float depth : SV_Depth;
#endif
};

#if !defined(STAGE_VS)
// The depth buffer's test depth of a pixel of `p` at DS depth `depth` (polygon_depth), z / w `z` and distance `w`;
// `equal`: the DS's "equal", passing within 0x200 nearer (tested as less or equal, so 0x200 nearer). While a KH2 map
// is drawn KH2's (kh2_depth_kind), the 0x200 of z its scale's; a sky's (at its distance, past KH2's far plane too) kept
// before the clear depth (0xffffff), behind everything else
float test_depth(Polygon p, uint depth, float z, float w, bool equal)
{
    const uint kind = kh2_depth_kind(p);
    if (kind == 1u) {
        const float t = kh2_depth_at(p, z, w) - (equal ? kh2_depth.w / 16384.0f : 0.0f);
        return clamp(t, 0.0f, 1.0f - 2.0f / 16777216.0f);
    }
    if (kind == 2u) {
        return saturate(kh2_sky_depth(z));
    }
    return (float)(equal ? max((int)depth - 0x200, 0) : (int)depth) / 16777216.0f;
}

// One pixel of a polygon (raster3d.hlsl plot): its depth (the depth buffer's test is the DS's, the
// stencil's its polygon ID and shadow rules), its colour and what it leaves in each target. The
// blending is the targets' (gpu_raster3d.c polygon_pipeline). Each kind of polygon its own small shader, as
// KH2 has one for each kind it draws (Axa::GX::GXDevice::RSXDeviceImpl::createShaders 0x69b8b8): a KH2 effect's
// (native3d_effect.hlsl), an enhanced shadow's receiver's (native3d_receiver.hlsl), a native sequence's
// (native3d_sequence.hlsl), the rest here.
Targets ps_main(Corner i)
{
    const float2 st = i.st / 16.0f;
    const Polygon p = polygon_at(i.polygon & 0x3fffffffu);
    const uint depth = polygon_depth(p, i.z, i.w, (swap_params >> 1) & 1u);
    Targets o = (Targets)0;
    if (clip_count != 0u && ((uint)p.flags & G3D_UNCLIPPED) == 0u &&
        ((uint)p.flags & G3D_EFFECT_UNTESTED) != G3D_EFFECT_UNTESTED) {
        // inside a clip volume or behind it (its far wall, the coat's inside, covers it): raster3d.hlsl cs_main
        const uint2 c = clip3d.Load2(((uint)i.position.y * width + (uint)i.position.x) * 8u);
        if (c.y >= 2u && clip_depth(p, depth, i.z, i.w) > c.x) {
            discard;
        }
    }
#if defined(NATIVE3D_EFFECT)
    {
        const float4 grad = float4(ddx(st), ddy(st)); // the texels' change a pixel along x, then y
        // a KH2 effect's: its colour premultiplied into the colour target alone, the pipeline blending as its GS
        // byte says (gpu_native3d.c effect_blend); a depth-only one passes whatever its alpha (AFAIL ZB_ONLY)
#if !defined(NATIVE3D_RASTER_DEPTH)
        o.depth = test_depth(p, depth, i.z, i.w, false);
#endif
        o.depth24 = (float)depth;
        if (((uint)p.flags & G3D_EFFECT_DEPTH_ONLY) == 0u) {
            float4 c = ((uint)p.flags & G3D_EFFECT_SCREEN) != 0u
                           ? screen_color(i.shade.xyz, i.shade.w, st.x, st.y)
                           : effect_color(p, i.shade.xyz, i.shade.w, st.x, st.y, grad, i.texels);
            c.a *= kh2_spot_alpha(p, i.position.xy);
            if (c.a <= 0.0f) {
                discard; // ATST GREATER, AREF 0
            }
            o.colour = float4(kh2_fogged(p, c.rgb, i.w) * c.a, c.a);
        }
        return o;
    }
#elif defined(NATIVE3D_SEQUENCE)
    {
        // a native sequence's quads (raster3d.hlsl plot_sequence): each blended over or added to those before, all of
        // them together one colour to add and one share of the scene to keep, which the targets' blend takes
        const uint program = p.pltt / 4u;
        if (program >= KSI_3D_PROGRAMS || seq_word(program, KSI_OUTPUT) != p.pltt ||
            seq_word(program, KSI_COUNT) > KSI_MAX_QUADS) {
            discard;
        }
        const float opacity = (float)((p.attr >> 16) & 31u) / 31.0f * saturate(i.shade.w);
        const float2 sample_at =
            i.st / 128.0f * float2(seq_word(program, KSI_WIDTH), seq_word(program, KSI_HEIGHT));
        float3 over = 0.0f, added = 0.0f; // (none is over an added one: sequence_drawable)
        float kept = 1.0f, bare = 1.0f;   // the scene's share left, and an empty pixel's
        uint mask = 0u;
        bool touched = false;
        for (uint q = 0u; q < seq_word(program, KSI_COUNT); ++q) {
            float4 src;
            uint how;
            if (!seq_sample(program, q, sample_at, mask, src, how)) {
                continue;
            }
            src.a *= opacity;
            if (src.a <= 0.0f || (how != 0u && all(src.rgb <= 0.0f))) {
                continue;
            }
            const float a = src.a / 255.0f;
            if (how == 0u) {
                over = over * (1.0f - a) + src.rgb / 255.0f * a;
                kept *= 1.0f - a;
            } else {
                added += src.rgb / 255.0f * a;
            }
            bare *= 1.0f - a;
            touched = true;
        }
        if (!touched) {
            discard;
        }
        o.depth = test_depth(p, depth, i.z, i.w, false);
        o.depth24 = (float)depth;
        o.colour = float4(over + added, 1.0f - kept);
        // on an empty pixel the quads' own colour whole (the pack adds this by the share left)
        o.first = float4(kept < 1.0f ? over / (1.0f - kept) : float3(0.0f, 0.0f, 0.0f), 1.0f);
        o.fog = float4(0.0f, 0.0f, 0.0f, ds_fog_bit(p) == 0u ? 1.0f : 0.0f);
        o.flags = float4(1.0f, (float)(((uint)p.flags >> 3) & 1u), 0.0f, 1.0f - bare);
        return o;
    }
#elif defined(NATIVE3D_RECEIVER)
    {
        // an enhanced shadow's receiver (raster3d.hlsl plot): its mask's cover between the four nearest texels times
        // its alpha, the colour there mixed towards its shade by that, as the card's blend does; where it may fall
        // (its receiver's ID, no translucent pixel, no receiver there yet) is the stencil's (gpu_native3d.c)
        const float2 uv = st - 0.5f;
        const int2 q = (int2)floor(uv);
        const float2 f = frac(uv);
        const uint base = p.shadow * 65536u; // (KH2's texture in its 256 square, the rest 0: character_shadow.h)
        float coverage = 0.0f;
        for (int k = 0; k < 4; ++k) {
            const int2 a = q + int2(k & 1, k >> 1);
            if (any(a < 0) || any(a >= 256)) {
                continue;
            }
            coverage += (float)shadow_mask.Load((base + (uint)a.y * 256u + (uint)a.x) * 4u) *
                        ((k & 1) != 0 ? f.x : 1.0f - f.x) * ((k >> 1) != 0 ? f.y : 1.0f - f.y) / 255.0f;
        }
        {
            // (its vertices' alpha: a KH2 shadow's, to 2 with a map's own over 0x80, character_shadow.c
            // add_receivers; the whole held at 1 as the GS's blend clamps it)
            float shadow_alpha = saturate(coverage * (float)((p.attr >> 16) & 31u) / 31.0f * i.shade.w);
            const float vscale = fine != 0u ? 255.0f / 63.0f : 1.0f;
            float3 shade = i.shade.xyz * vscale;
            if (((uint)p.flags & G3D_SHADOW_SPRITE) != 0u && ((p.tex >> 26) & 7u) != 0u) {
                int4 tint;
                if (p.replacement >= 0) {
                    const uint4 e = hd.Load4((uint)p.replacement * 16u);
                    tint = hd_nearest(e, (int)(e.y / 2u), (int)(e.z / 2u));
                } else {
                    const int ss = 8 << (int)((p.tex >> 20) & 7u), ts = 8 << (int)((p.tex >> 23) & 7u);
                    const uint tex = texel(p.tex, p.pltt, ss / 2, ts / 2);
                    tint = int4(channel5((int)(tex & 31u)), channel5((int)((tex >> 5) & 31u)),
                                channel5((int)((tex >> 10) & 31u)), (int)((tex >> 16) & 31u));
                }
                shadow_alpha *= (float)tint.a / 31.0f;
                shade = floor(((shade + 1.0f) * (float3(tint.rgb) + 1.0f) - 1.0f) / (fine != 0u ? 256.0f : 64.0f));
            }
            if (shadow_alpha <= 0.0f) {
                discard;
            }
#if !defined(NATIVE3D_RASTER_DEPTH)
            // within 0x200 above, its own surface's or a KH2 map's alpha pass's (attr 0x4000 clear: less or equal),
            // as raster3d.hlsl plot: the same plane drawn again is not the same depth to the last bit
            o.depth = test_depth(p, depth, i.z, i.w, true);
#endif
            o.depth24 = (float)depth;
            o.colour = float4(shade / (fine != 0u ? 255.0f : 63.0f) * shadow_alpha, shadow_alpha);
        }
        return o;
    }
#else
    const float4 grad = float4(ddx(st), ddy(st)); // the texels' change a pixel along x, then y
    const uint pixels = i.polygon >> 30;
    const uint mode = (p.attr >> 4) & 3u, id = (p.attr >> 24) & 63u;
    const bool edges = (disp3dcnt & 0x20u) != 0u || ((p.attr >> 16) & 31u) == 0u;
    const uint edge = edges ? edge_at(p, i.position.xy) : 0u;
    const int alpha = polygon_alpha(p, i.shade.w, edge);
    if (alpha == 0) {
        discard;
    }
    // the depth test "equal" passes within 0x200 above: tested as less or equal, 0x200 nearer
#if !defined(NATIVE3D_RASTER_DEPTH)
    o.depth = test_depth(p, depth, i.z, i.w, (p.attr & 0x4000u) != 0u);
#endif
    o.depth24 = (float)depth;
    if (mode == 3u && id == 0u) {
        return o; // a shadow mask: only its depth test counts (it writes no target)
    }
    {
        int4 c = polygon_color(p, alpha, i.shade.xyz, st.x, st.y, grad, i.art != 0u, i.texels);
        c.w = (int)round((float)c.w * kh2_spot_alpha(p, i.position.xy)); // (KH2's spot: translucent about the player)
        const bool opaque = c.w == 31 && mode != 3u;
        const float3 rgb = kh2_fogged(p, (float3)c.xyz / (fine != 0u ? 255.0f : 63.0f), i.w);
        // the DS's blend: (colour (a + 1) + what was there (31 - a)) / 32; an opaque pixel replaces
        const float s = opaque || (disp3dcnt & 8u) == 0u ? 1.0f : (float)(c.w + 1) / 32.0f;
        const uint fog = ds_fog_bit(p);
        if ((disp3dcnt & 4u) != 0u ? c.w <= (int)(alpha_ref & 31u) : c.w == 0) {
            discard; // the alpha test
        }
        if ((pixels == 1u && !opaque) || (pixels == 2u && opaque)) {
            discard; // the other draw's
        }
        o.colour = float4(rgb * s, s);
        o.first = float4(rgb, 1.0f);
        // an opaque pixel takes its polygon's fog bit, a translucent one only clears it
        o.fog = float4((float)fog, 0.0f, 0.0f, opaque || fog == 0u ? 1.0f : 0.0f);
        o.opaque = float4((float)id / 255.0f, (float)edge, 0.0f, opaque ? 1.0f : 0.0f);
        o.flags = float4(opaque ? 0.0f : 1.0f, (float)(((uint)p.flags >> 3) & 1u), (float)glow_at(p, st.x, st.y),
                         (float)c.w / 31.0f); // (b: KH2's glare marks it; replaced as drawn, the alpha alone MAX)
        // a clip volume's owner drawn here: its ID and fog bit, which a volume's inside takes where nothing wrote a
        // depth on it (native3d_pack.hlsl)
        o.owner = float4((float)id / 255.0f, (float)fog, 0.0f, ((uint)p.flags & G3D_CLIP_OWNER) != 0u ? 1.0f : 0.0f);
    }
    return o;
#endif
}
#endif
