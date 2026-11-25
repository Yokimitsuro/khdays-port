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

#ifdef __cplusplus
}
#endif

#endif
