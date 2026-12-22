/* The fog of the KINGDOM HEARTS II map drawn in the frame just built (rooms/kh2_map.h), for the frame package
 * (runtime/display/frame_package.h kh2_fog). C. */
#ifndef KHDAYS_KH2_MAP_FOG_H
#define KHDAYS_KH2_MAP_FOG_H

#ifdef __cplusplus
extern "C" {
#endif

/* Fills `out` as frame_package.h's kh2_fog says and returns 1 when a map drawn in the last game frame has its fog on
 * (its map colours' entry, dk::Fog); 0 otherwise, `out` untouched. */
int khdays_kh2_map_fog(float out[8]);

/* 1 when a map drawn in the last game frame glows (its settings' `glow`: its area's, YS::AREAINFO::IsGlow). */
int khdays_kh2_map_glow(void);

/* Fills `out` as frame_package.h's kh2_spot says and returns 1 when a map drawn in the last game frame drew a piece
 * seen through about the player (dk::SpotBlend); 0 otherwise, `out` untouched. */
int khdays_kh2_map_spot(float out[4]);

/* Fills `out` as frame_package.h's kh2_depth says and returns 1 when a map was drawn in the last game frame with a
 * view of depth, 2 when that map is a KH1 room (its depth the rasterizer's: kh2_depth_rasterized); 0 otherwise, `out`
 * untouched. */
int khdays_kh2_map_depth(float out[4]);

/* KH2's depth (Axa::ViewProjectionMatrix 0x59ec80: F / (F - N) - F N / ((F - N) w)) for the clip space of `m` (column
 * major, as the map is sent), its planes `near` and `far` in the list's w (the clip w x 4096): `out` = F N / (F - N),
 * F / (F - N), then c0, c1 with KH2's depth c0 + c1 z / w, exact where z / w = A + C / w as a perspective makes it
 * (z's row A times w's plus C). 1, or 0 (`out` zeros) for a view without that. */
static inline int khdays_kh2_depth_line(const float m[16], float near, float far, float out[4])
{
    const double w2 = (double)m[3] * m[3] + (double)m[7] * m[7] + (double)m[11] * m[11];
    const double a = w2 > 0.0 ? ((double)m[2] * m[3] + (double)m[6] * m[7] + (double)m[10] * m[11]) / w2 : 0.0;
    const double off = (double)m[2] - a * m[3], off2 = (double)m[6] - a * m[7], off3 = (double)m[10] - a * m[11];
    const double c = ((double)m[14] - a * m[15]) * 4096.0; /* z / w = A + C / (the list's w) */
    const double n = near, f = far, k = f * n / (f - n);
    out[0] = out[1] = out[2] = out[3] = 0.0f;
    if (w2 <= 0.0 || !(n > 0.0) || !(f > n) || !(c < 0.0) || off * off + off2 * off2 + off3 * off3 > 1e-10 * w2) {
        return 0;
    }
    out[0] = (float)k;
    out[1] = (float)(f / (f - n));
    out[3] = (float)(-k / c);
    out[2] = (float)(f / (f - n) + k / c * a);
    return 1;
}

#ifdef __cplusplus
}
#endif

#endif
