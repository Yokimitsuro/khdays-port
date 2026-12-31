// A map's packets sent to be drawn (draw.cpp's background, skies and pieces, objects.cpp's props).
#pragma once

#include "geometry.h"
#include "map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "../../mods/kh2_fx_draw.h"

extern "C" {
#include "../../core/session_log.h"
}

namespace khdays::kh2_map {

// The view's sides a point in clip space lies past, a bit each (models.cpp's past_sides)
inline unsigned past_sides(float x, float y, float w, float kx, float ky)
{
    return (x > kx * w ? 1u : 0u) | (x < -kx * w ? 2u : 0u) | (y > ky * w ? 4u : 0u) | (y < -ky * w ? 8u : 0u);
}

// A KH2 map reaches far past Days's far plane: the shaders give a pixel past z / w 0.999 its depth by its distance
// while a map is drawn (shaders/g3d_polygon.hlsli polygon_depth), the skies' too, as KH2's HD build sorts them.
// The packets' triangles sent through `m` (the room's units to the clip space): the opaque pass's as the port's
// polygons, those wholly past a side of the view counted, not made (`cull`), as a left out entry's are; the alpha
// pass's as KH2 effect triangles, blended as KH2 blends them, in the order sent.
struct Sender final {
    Mat m{};
    Mat view{}; // the background's model space to the view (a specular packet's normals turned by it)
    std::uint32_t attr = 0;
    std::array<float, 3> light{63.0F, 63.0F, 63.0F}; // the material's colour, 0..63 (khdays_g3d_light)
    bool cull = false;
    float kx = 1.0F, ky = 1.0F;
    double ticks = 0.0;        // KH2 ticks of game time: the scrolls'
    int sky = 0;               // a sky's (KHDAYS_G3D_SKY_DISTANCE; 0 not a sky)
    std::uint64_t key = 0;     // the alpha pass's effect key (a model's)
    float opacity = 1.0F;      // the alpha pass's corners' alpha times this (a `ride_object` fading)
    bool glow = false;         // its packets' glare drawn (the map's `glow`)
    std::uint32_t shots = 0;   // the `hide_shot` lines the camera is in now: their triangles left out
    std::uint32_t pending = 0; // left out, not yet counted (khdays_g3d_mod_skip)

    void skip(std::uint32_t n)
    {
        pending += n;
    }
    void flush_skips()
    {
        if (pending != 0)
            khdays_g3d_mod_skip(attr, pending);
        pending = 0;
    }
    // A triangle's corners in the clip space (`limit` the colour's most: 126, twice the GS's 0x80, KH2's MODULATE
    // for both passes: the HD build's TexColorScale.x 255 / 128, RSXDeviceImpl::flushContext); the view's sides
    // they all lie past
    unsigned place(const Packet &p, const Triangle &t, float limit, KhdaysG3dClipVertex (&v)[3]) const
    {
        const float ds = static_cast<float>(std::fmod(p.scroll_s * ticks, static_cast<double>(kTexels)));
        const float dt = static_cast<float>(std::fmod(p.scroll_t * ticks, static_cast<double>(kTexels)));
        unsigned past = 0xfu;
        for (std::size_t c = 0; c < 3; ++c) {
            const Corner &k = t.corners[c];
            KhdaysG3dClipVertex &o = v[c];
            o.x = m[0] * k.x + m[4] * k.y + m[8] * k.z + m[12];
            o.y = m[1] * k.x + m[5] * k.y + m[9] * k.z + m[13];
            o.z = m[2] * k.x + m[6] * k.y + m[10] * k.z + m[14];
            o.w = m[3] * k.x + m[7] * k.y + m[11] * k.z + m[15];
            past &= cull ? past_sides(o.x, o.y, o.w, kx, ky) : 0u;
            o.r = std::min(limit, light[0] * k.r);
            o.g = std::min(limit, light[1] * k.g);
            o.b = std::min(limit, light[2] * k.b);
            o.a = std::min(1.0F, k.a) * opacity;
            o.s = k.s + ds;
            o.t = k.t + dt;
            if (p.specular) {
                // the normal seen from the camera picks the picture's place, its used region's centre plus half
                // its size times the normal's x and y (kn::ModelSKL::drawNormal's SPECULARMATRIX row, the matrix
                // the view times the world: kn::ModelObj::draw); KH2's view y down, the room's up
                const float x = view[0] * k.nx + view[4] * k.ny + view[8] * k.nz;
                const float y = view[1] * k.nx + view[5] * k.ny + view[9] * k.nz;
                const float z = view[2] * k.nx + view[6] * k.ny + view[10] * k.nz;
                const float length = std::sqrt(x * x + y * y + z * z);
                if (length > 0.0F) {
                    o.s = (0.5F + 0.5F * x / length) * kTexels;
                    o.t = (0.5F - 0.5F * y / length) * kTexels;
                }
            }
        }
        return past;
    }

    // The packet as a batch (g3d.h KhdaysG3dBatch: what send makes, its triangles finished by the card); false when
    // it cannot be (then send it). `first` its first triangle in mesh `mesh`.
    bool send_batch(std::uint32_t mesh, std::uint32_t first, const Packet &p)
    {
        if (mesh == 0 || p.triangles.empty() || !khdays_g3d_batches_on())
            return false;
        KhdaysG3dBatchFrame f{};
        std::memcpy(f.m, m.data(), sizeof(f.m));
        for (int c = 0; c < 3; ++c)
            for (int r = 0; r < 3; ++r)
                f.view[c * 4 + r] = view[static_cast<std::size_t>(c * 4 + r)];
        f.light[0] = light[0];
        f.light[1] = light[1];
        f.light[2] = light[2];
        f.limit = 126.0F;
        f.ds = static_cast<float>(std::fmod(p.scroll_s * ticks, static_cast<double>(kTexels)));
        f.dt = static_cast<float>(std::fmod(p.scroll_t * ticks, static_cast<double>(kTexels)));
        f.kx = kx;
        f.ky = ky;
        f.shots = shots;
        f.cull = cull ? 1U : 0U;
        f.specular = p.specular ? 1U : 0U;
        if (checking_batches())
            check_batch(f, p);
        flush_skips();
        const std::uint32_t tex = p.replacement >= 0 ? (7u << 26) | (7u << 23) | (7u << 20) |
                                                           (p.repeat_t ? 1u << 17 : 0u) | (p.repeat_s ? 1u << 16 : 0u)
                                                     : 0u;
        if (khdays_g3d_mod_batch(mesh, first, static_cast<std::uint32_t>(p.triangles.size()), attr, tex, p.replacement,
                                 p.glow, glow ? 1 : 0, &f) == 0)
            return false;
        khdays::kh2_fx::count_sent("kh2 map (batched)", static_cast<unsigned>(p.triangles.size()), 0);
        return true;
    }

    // KHDAYS_CHECK_BATCHES: each triangle placed by khdays_g3d_batch_place as place() places it, said when not
    static bool checking_batches()
    {
        static const bool on = std::getenv("KHDAYS_CHECK_BATCHES") != nullptr;
        return on;
    }
    void check_batch(const KhdaysG3dBatchFrame &f, const Packet &p) const
    {
        static unsigned checked = 0, differ = 0;
        float tint[3] = {1.0F, 1.0F, 1.0F};
        const bool tinted = khdays_g3d_tint(tint) != 0;
        KhdaysG3dBatchFrame g = f;
        g.tinted = tinted ? 1U : 0U;
        std::memcpy(g.tint, tint, sizeof(tint));
        for (const Triangle &t : p.triangles) {
            KhdaysG3dClipVertex want[3], got[3];
            bool sent = (t.shots & shots) == 0 && place(p, t, 126.0F, want) == 0;
            for (KhdaysG3dClipVertex &o : want) {
                o.a = 1.0F;
                if (tinted) { // (khdays_g3d_mod_polygon's, a KH2 map's most 126)
                    o.r = o.r * tint[0] > 126.0F ? 126.0F : o.r * tint[0];
                    o.g = o.g * tint[1] > 126.0F ? 126.0F : o.g * tint[1];
                    o.b = o.b * tint[2] > 126.0F ? 126.0F : o.b * tint[2];
                }
            }
            KhdaysG3dMeshTriangle mt{};
            for (std::size_t c = 0; c < 3; ++c) {
                const Corner &k = t.corners[c];
                mt.corners[c] = {k.x, k.y, k.z, k.s, k.t, k.r, k.g, k.b, k.a, k.nx, k.ny, k.nz};
            }
            mt.shots = t.shots;
            const bool made = khdays_g3d_batch_place(&g, &mt, got) != 0;
            ++checked;
            if (made != sent || (sent && std::memcmp(want, got, sizeof(want)) != 0)) {
                if (differ++ < 20)
                    khdays_log("kh2 map: a batch's triangle differs from the polygon sent (%s, %s)",
                               made ? "made" : "left out", sent ? "sent" : "left out");
            }
            if (checked % 2000000U == 0U)
                khdays_log("kh2 map: batches checked, %u triangles, %u differ", checked, differ);
        }
    }

    void send(const Packet &p) // the opaque pass's: solid, its picture cut as KH2's alpha test cuts it
    {
        const std::uint32_t tex = p.replacement >= 0 ? (7u << 26) | (7u << 23) | (7u << 20) |
                                                           (p.repeat_t ? 1u << 17 : 0u) | (p.repeat_s ? 1u << 16 : 0u)
                                                     : 0u;
        unsigned sent = 0, left_out = 0;
        for (const Triangle &t : p.triangles) {
            KhdaysG3dClipVertex v[3];
            if ((t.shots & shots) != 0 || place(p, t, 126.0F, v) != 0) {
                ++pending;
                ++left_out;
                continue;
            }
            ++sent;
            for (KhdaysG3dClipVertex &o : v)
                o.a = 1.0F;
            flush_skips();
            const std::uint32_t a = (attr & ~0xc0u) | (t.two_sided ? 0xc0u : 0x80u);
            khdays_g3d_mod_glow(glow ? (t.bright ? KHDAYS_G3D_GLOW : p.glow) : 0);
            khdays_g3d_mod_polygon(v, 3, a, tex, p.replacement, 0, sky);
        }
        khdays_g3d_mod_glow(0);
        khdays::kh2_fx::count_sent(sky != 0 ? "kh2 map's sky" : "kh2 map", sent, left_out);
    }

    // The eye's z in the clip space (its x, y and w there are 0); without one (orthographic) 0
    float eye_depth() const
    {
        const std::array<double, 4> x{m[0], m[4], m[8], m[12]}, y{m[1], m[5], m[9], m[13]}, w{m[3], m[7], m[11], m[15]};
        const std::array<double, 4> z{m[2], m[6], m[10], m[14]};
        const auto det = [&](std::size_t a, std::size_t b, std::size_t c) {
            return x[a] * (y[b] * w[c] - y[c] * w[b]) - x[b] * (y[a] * w[c] - y[c] * w[a]) +
                   x[c] * (y[a] * w[b] - y[b] * w[a]);
        };
        const double all = det(0, 1, 2);
        if (std::fabs(all) < 1e-12)
            return 0.0F;
        return static_cast<float>(z[3] - (z[0] * det(3, 1, 2) + z[1] * det(0, 3, 2) + z[2] * det(0, 1, 3)) / all);
    }

    // The alpha pass's, after everything opaque in the order sent; a sky's tested at its distance against the sky's
    // opaque pass (KHDAYS_G3D_EFFECT_SKY). (An effect triangle's picture repeats, whatever the packet's wrap.)
    // (`extra`: KHDAYS_G3D_EFFECT_ flags of its own)
    void send_alpha(const Packet &p, std::uint32_t extra = 0) const
    {
        unsigned sent = 0, left_out = 0;
        const float eye_z = p.nearer > 0.0F ? eye_depth() : 0.0F;
        for (std::size_t i = 0; i < p.triangles.size(); ++i) {
            const Triangle &t = p.triangles[i];
            KhdaysG3dClipVertex v[3];
            if ((t.shots & shots) != 0 || place(p, t, 126.0F, v) != 0) {
                ++left_out;
                continue;
            }
            for (KhdaysG3dClipVertex &c : v) { // (toward the eye, which is at x, y and w 0)
                c.x *= 1.0F - p.nearer, c.y *= 1.0F - p.nearer, c.w *= 1.0F - p.nearer;
                c.z += (eye_z - c.z) * p.nearer;
            }
            // one side only as the port's polygons (g3d_geometry.c finish_mod_polygon): an effect's shows both
            const double det = static_cast<double>(v[0].x) *
                                   (static_cast<double>(v[1].y) * v[2].w - static_cast<double>(v[2].y) * v[1].w) -
                               static_cast<double>(v[1].x) *
                                   (static_cast<double>(v[0].y) * v[2].w - static_cast<double>(v[2].y) * v[0].w) +
                               static_cast<double>(v[2].x) *
                                   (static_cast<double>(v[0].y) * v[1].w - static_cast<double>(v[1].y) * v[0].w);
            if (!t.two_sided && det < 0.0)
                continue;
            khdays::kh2_fx::send_triangle(v, key, p.first + static_cast<std::uint32_t>(i), p.replacement, p.gs_alpha,
                                          KHDAYS_G3D_EFFECT_WORLD | (sky != 0 ? KHDAYS_G3D_EFFECT_SKY : 0) | extra,
                                          0.0F);
            ++sent;
        }
        khdays::kh2_fx::send_flush();
        khdays::kh2_fx::count_sent(sky != 0 ? "kh2 map's sky (alpha)" : "kh2 map (alpha)", sent, left_out);
    }
};

} // namespace khdays::kh2_map
