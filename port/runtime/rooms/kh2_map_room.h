/* Where a cutscene draws its room (rooms/kh2_map.h), for what follows the room's collision (the cloth's
 * environment, mods/secondary/days_environment.cpp). C. */
#ifndef KHDAYS_KH2_MAP_ROOM_H
#define KHDAYS_KH2_MAP_ROOM_H

#ifdef __cplusplus
extern "C" {
#endif

/* Fills `out` (16 floats, column-major as khdays_g3d_matrices') with the turn and shift a running cutscene draws its
 * room (a KH2 map's room model) by, from where the room stands, and returns 1 when it drew it in the last game frame;
 * 0 otherwise, `out` untouched. The game's collision stays where the room stands. */
int khdays_kh2_map_cutscene_room(float out[16]);

#ifdef __cplusplus
}
#endif

#endif
