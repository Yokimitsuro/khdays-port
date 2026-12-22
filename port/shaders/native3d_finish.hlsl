// A KH2 map's and the models' batches finished by the card (docs/RENDERING.md, "Batches"): each triangle of each batch of the list
// (gfx/g3d.h KhdaysG3dBatch) placed, blended with its older frame, culled, clipped and put through the viewport as
// gfx/g3d_geometry.c khdays_g3d_batch_polygon and finish_mod_polygon do, into its slot of the list's polygon and
// vertex buffers after the list's own: polygon `poly_base` + slot, its corners from `vert_base` + 8 x slot (up to
// eight, the rest copies of the first). A triangle left out or culled has no corners (count 0).

#include "soft_double.hlsli"

ByteAddressBuffer meshes : register(t0, space0);  // every mesh's triangles (KhdaysG3dMeshTriangle, 160 bytes)
ByteAddressBuffer batches : register(t1, space0); // the list's KhdaysG3dBatch (440 bytes each)
ByteAddressBuffer bases : register(t2, space0);   // each batch's first slot and first triangle in `meshes`
ByteAddressBuffer posed : register(t3, space0);   // the list's posed triangles (a KHDAYS_G3D_POSED batch's)
RWByteAddressBuffer polys : register(u0, space1);
RWByteAddressBuffer verts : register(u1, space1);

cbuffer Finish : register(b0, space2) {
    uint batch_count, slot_count, poly_base, vert_base;
};

static const float MOD_FAR = 0.9999f; // (g3d_geometry.c)

struct Clip {
    float v[10]; // x, y, z, w, r, g, b, s, t, a (KhdaysG3dClipVertex)
};

static const uint POSED = 0xffffffffu; // (g3d.h KHDAYS_G3D_POSED)
// (g3d.h KHDAYS_G3D_BATCH_*)
static const uint BATCH_CLIP = 1u, BATCH_ALPHA = 2u, BATCH_PAIRED = 4u, BATCH_TRANSLUCENT = 8u;

// A word of the triangles at byte `at`: the posed ones' or the meshes'
uint word(bool from_posed, uint at)
{
    if (from_posed)
        return posed.Load(at);
    return meshes.Load(at);
}

float3 float3_at(bool from_posed, uint at)
{
    return asfloat(uint3(word(from_posed, at), word(from_posed, at + 4u), word(from_posed, at + 8u)));
}

// KhdaysG3dBatchFrame at `at`, and triangle `tri`'s corners placed by it (khdays_g3d_batch_corners: a `kind` of
// BATCH_CLIP's as they are); false left out
bool place(uint at, uint tri, bool from_posed, uint kind, out Clip c[3])
{
    const bool as_they_are = (kind & BATCH_CLIP) != 0u;
    float m[16], view[12];
    [unroll] for (uint i = 0; i < 16; ++i)
        m[i] = asfloat(batches.Load(at + 4u * i));
    [unroll] for (uint j = 0; j < 12; ++j)
        view[j] = asfloat(batches.Load(at + 64u + 4u * j));
    const float3 light = asfloat(batches.Load3(at + 112u));
    const float limit = asfloat(batches.Load(at + 124u));
    const float3 tint = asfloat(batches.Load3(at + 128u));
    const float2 scroll = asfloat(batches.Load2(at + 140u));
    const float2 sides = asfloat(batches.Load2(at + 148u));
    const uint4 bits = batches.Load4(at + 156u); // shots, cull, tinted, specular
    const float most_at = asfloat(batches.Load(at + 172u));
    const float most = most_at > 0.0f ? most_at : 126.0f;
    const uint t_at = tri * 160u;
    uint past = 0xfu;
    c = (Clip[3])0;
    if ((word(from_posed, t_at + 148u) & bits.x) != 0u)
        return false;
    [unroll] for (uint k = 0; k < 3u; ++k) {
        const uint at_k = t_at + k * 48u;
        const float3 p = float3_at(from_posed, at_k);
        const float2 st = asfloat(uint2(word(from_posed, at_k + 12u), word(from_posed, at_k + 16u)));
        const float3 rgb = float3_at(from_posed, at_k + 20u);
        const float3 n = float3_at(from_posed, at_k + 36u);
        precise float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
        precise float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
        precise float z = m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14];
        precise float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
        if (as_they_are) {
            x = p.x;
            y = p.y;
            z = p.z;
            w = n.x;
        }
        if (bits.y != 0u)
            past &= (x > sides.x * w ? 1u : 0u) | (x < -sides.x * w ? 2u : 0u) | (y > sides.y * w ? 4u : 0u) |
                    (y < -sides.y * w ? 8u : 0u);
        else
            past = 0u;
        precise float3 lit = light * rgb;
        if (as_they_are)
            lit = rgb;
        c[k].v[0] = x;
        c[k].v[1] = y;
        c[k].v[2] = z;
        c[k].v[3] = w;
        c[k].v[4] = as_they_are || lit.x < limit ? lit.x : limit;
        c[k].v[5] = as_they_are || lit.y < limit ? lit.y : limit;
        c[k].v[6] = as_they_are || lit.z < limit ? lit.z : limit;
        precise float s = st.x + scroll.x;
        precise float t = st.y + scroll.y;
        if (as_they_are) {
            s = st.x;
            t = st.y;
        } else if (bits.w != 0u) {
            precise float nx = view[0] * n.x + view[4] * n.y + view[8] * n.z;
            precise float ny = view[1] * n.x + view[5] * n.y + view[9] * n.z;
            precise float nz = view[2] * n.x + view[6] * n.y + view[10] * n.z;
            precise float sum = nx * nx + ny * ny + nz * nz;
            const float length = sqrt_rn(sum);
            if (length > 0.0f) {
                precise float hx = 0.5f * nx, hy = 0.5f * ny;
                const float qx = div_rn(hx, length), qy = div_rn(hy, length);
                precise float ps = (0.5f + qx) * 16384.0f;
                precise float pt = (0.5f - qy) * 16384.0f;
                s = ps;
                t = pt;
            }
        }
        c[k].v[7] = s;
        c[k].v[8] = t;
        c[k].v[9] = (kind & BATCH_ALPHA) != 0u ? asfloat(word(from_posed, at_k + 32u)) : 1.0f;
    }
    if (past != 0u)
        return false;
    if (bits.z != 0u && !as_they_are) {
        [unroll] for (uint k2 = 0; k2 < 3u; ++k2) {
            [unroll] for (uint ch = 0; ch < 3u; ++ch) {
                precise float v = c[k2].v[4 + ch] * tint[ch];
                c[k2].v[4 + ch] = v > most ? most : v;
            }
        }
    }
    return true;
}

// clip_plane_f: the polygon `n` corners of `a` against one side into `b`, its new count; `made` set when it makes a
// corner, found from its edge's inside end (the same corner whichever way the polygon runs)
uint clip_side(Clip a[9], uint n, out Clip b[9], uint axis, float sign, float widen, inout bool made)
{
    uint m = 0;
    b = (Clip[9])0;
    [loop] for (uint i = 0; i < n; ++i) {
        const uint j = i + 1u == n ? 0u : i + 1u;
        precise float wa = axis == 0u ? a[i].v[3] * widen : a[i].v[3];
        precise float wb = axis == 0u ? a[j].v[3] * widen : a[j].v[3];
        precise float da = wa - sign * a[i].v[axis];
        precise float db = wb - sign * a[j].v[axis];
        if (da >= 0.0f && m < 9u)
            b[m++] = a[i];
        if ((da >= 0.0f) != (db >= 0.0f) && m < 9u) {
            const bool from_i = da >= 0.0f;
            const uint ii = from_i ? i : j, oo = from_i ? j : i;
            const Clip i0 = a[ii], o0 = a[oo];
            const float di = from_i ? da : db, dout = from_i ? db : da;
            precise float between = di - dout;
            const float f = div_rn(di, between);
            Clip c;
            [unroll] for (uint k = 0; k < 10u; ++k) {
                precise float v = i0.v[k] + (o0.v[k] - i0.v[k]) * f;
                c.v[k] = v;
            }
            // (finish_mod_polygon's order: x y z w r g b s t a, each from the inside end and the outside alike)
            b[m++] = c;
            made = true;
        }
    }
    return m;
}

// (8 x 8 a group, as gpu_native3d.c make_compute makes every compute pipeline: 64 slots a group)
[numthreads(8, 8, 1)] void cs_main(uint3 group : SV_GroupID, uint index : SV_GroupIndex)
{
    const uint slot = group.x * 64u + index;
    if (slot >= slot_count)
        return;
    // the batch whose slots hold it: the last whose first slot is at most `slot`
    uint lo = 0, hi = batch_count;
    while (hi - lo > 1u) {
        const uint mid = (lo + hi) / 2u;
        if (bases.Load(mid * 8u) <= slot)
            lo = mid;
        else
            hi = mid;
    }
    const uint b = lo * 440u, i = slot - bases.Load(lo * 8u);
    const bool from_posed = batches.Load(b) == POSED;
    // its triangle, and the older frame's (a map's the same; a model's posed beside, from older_first)
    const uint tri = from_posed ? batches.Load(b + 4u) + i : bases.Load(lo * 8u + 4u) + i;
    const uint kind = batches.Load(b + 428u);
    const uint older_tri = (kind & BATCH_PAIRED) != 0u ? word(true, tri * 160u + 152u)
                           : from_posed                ? batches.Load(b + 424u) + i
                                                       : tri;
    const uint4 head = batches.Load4(b + 12u); // attr, tex, pltt, replacement
    const uint4 more = batches.Load4(b + 28u); // flags, glow, glow on, has older
    const float t = asfloat(batches.Load(b + 44u));
    const uint vp = batches.Load(b + 416u);
    const float widen = (float)(int)batches.Load(b + 420u) / 4096.0f;
    const uint p_at = (poly_base + slot) * 44u, v_first = vert_base + slot * 8u;
    Clip a[9], c3[3], o3[3];
    a = (Clip[9])0;
    uint count = 0;
    bool shown = place(b + 48u, tri, from_posed, kind, c3);
    if (shown && more.w != 0u && older_tri != POSED && place(b + 224u, older_tri, from_posed, kind, o3)) {
        // g3d_interp.c blend, in doubles as there: place, colour and alpha; the texture coordinates the newer's
        const Dbl at = d_from(t);
        [loop] for (uint k = 0; k < 3u; ++k)
            [loop] for (uint w = 0; w < 10u; ++w)
                if (w != 7u && w != 8u) {
                    const Dbl older = d_from(o3[k].v[w]);
                    c3[k].v[w] = d_to_float(d_add(older, d_mul(d_add(d_from(c3[k].v[w]), d_neg(older)), at)));
                }
    }
    const uint tri_bits = word(from_posed, tri * 160u + 144u);
    const uint attr = (head.x & ~0xc0u) | ((tri_bits & 1u) != 0u ? 0xc0u : 0x80u);
    const uint glow = (tri_bits & 2u) != 0u ? 0x200000u : more.y;
    const uint flags = more.x | (more.z != 0u ? glow & 0x600000u : 0u);
    if (shown) {
        // facing: the winding of the corners on screen (finish_mod_polygon's, in doubles as there)
        Dbl x[3], y[3], w[3];
        for (uint k = 0; k < 3u; ++k) {
            x[k] = d_from(c3[k].v[0]);
            y[k] = d_from(c3[k].v[1]);
            w[k] = d_from(c3[k].v[3]);
        }
        const Dbl t0 = d_add(d_mul(y[1], w[2]), d_neg(d_mul(y[2], w[1])));
        const Dbl t1 = d_add(d_mul(y[0], w[2]), d_neg(d_mul(y[2], w[0])));
        const Dbl t2 = d_add(d_mul(y[0], w[1]), d_neg(d_mul(y[1], w[0])));
        const Dbl det = d_add(d_add(d_mul(x[0], t0), d_neg(d_mul(x[1], t1))), d_mul(x[2], t2));
        const bool front = !d_is_zero(det) && det.s == 0u;
        shown = !(!d_is_zero(det) && ((front && (attr & 0x80u) == 0u) || (!front && (attr & 0x40u) == 0u)));
    }
    if (shown) {
        Clip b9[9];
        a[0] = c3[0];
        a[1] = c3[1];
        a[2] = c3[2];
        count = 3u;
        bool made = false;
        // every side but the far one: x by the widened view, y, then z's near side
        count = clip_side(a, count, b9, 0u, 1.0f, widen, made);
        count = clip_side(b9, count, a, 0u, -1.0f, widen, made);
        if (count > 0u) {
            count = clip_side(a, count, b9, 1u, 1.0f, widen, made);
            count = clip_side(b9, count, a, 1u, -1.0f, widen, made);
        }
        if (count > 0u) {
            count = clip_side(a, count, b9, 2u, -1.0f, widen, made); // (z: a copy, then its near side)
            a = b9;
        }
        if (count < 3u || count > 8u)
            count = 0u;
        // g3d_geometry.c start_least: a clipped polygon starts at its least corner (x, then y, z, w)
        if (made && count > 0u) {
            uint least = 0u;
            [loop] for (uint k = 1u; k < count; ++k) {
                const float4 p = float4(a[k].v[0], a[k].v[1], a[k].v[2], a[k].v[3]);
                const float4 q = float4(a[least].v[0], a[least].v[1], a[least].v[2], a[least].v[3]);
                const bool zw = p.z < q.z || (p.z == q.z && p.w < q.w);
                if (p.x < q.x || (p.x == q.x && (p.y < q.y || (p.y == q.y && zw))))
                    least = k;
            }
            if (least != 0u) {
                [loop] for (uint k = 0u; k < count; ++k)
                    b9[k] = a[(least + k) % count];
                a = b9;
            }
        }
    }
    float ymin = 1e9f, ymax = -1e9f;
    const float x1 = (float)(vp & 0xffu), y1 = (float)((vp >> 8) & 0xffu);
    const float vw = (float)(((vp >> 16) & 0xffu) - (vp & 0xffu) + 1u);
    const float vh = (float)(((vp >> 24) & 0xffu) - ((vp >> 8) & 0xffu) + 1u);
    [loop] for (uint k = 0; k < 8u; ++k) {
        const Clip q = a[k < count ? k : 0u];
        precise float z = q.v[2] > q.v[3] * MOD_FAR ? q.v[3] * MOD_FAR : q.v[2];
        precise float w = q.v[3] != 0.0f ? q.v[3] : 1.0f / 4096.0f;
        precise float nx = (q.v[0] + w) * vw, ny = (q.v[1] + w) * vh, w2 = 2.0f * w;
        const float fx = div_rn(nx, w2), fy = div_rn(ny, w2), fz = div_rn(z, w);
        precise float x = fx + x1;
        precise float y = 192.0f - (fy + y1);
        if (k < count) {
            ymin = min(ymin, y);
            ymax = max(ymax, y);
        }
        const uint at = (v_first + k) * 40u;
        precise float w4 = w * 4096.0f;
        verts.Store4(at, asuint(float4(x, y, fz, w4)));
        verts.Store4(at + 16u, asuint(float4(q.v[4], q.v[5], q.v[6], q.v[7])));
        verts.Store2(at + 32u, asuint(float2(q.v[8], q.v[9])));
    }
    polys.Store4(p_at, uint4(attr, head.y, head.z, v_first));
    const uint translucent = (kind & BATCH_TRANSLUCENT) != 0u ? 1u : 0u;
    polys.Store4(p_at + 16u, uint4(count, asuint(ymin), asuint(ymax), translucent));
    polys.Store3(p_at + 32u, uint3(flags, head.w, batches.Load(b + 432u)));
}
