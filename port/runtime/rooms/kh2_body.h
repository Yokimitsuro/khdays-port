/* KH2's body collision in a room made from a KINGDOM HEARTS II map (kh2_body.cpp, docs/KH2_MAPS.md "The body"): the
 * moves of the game's movers there resolved as KH2's YS::OBJ::move_at_bg does, against the map's faces;
 * the game's own faces (gates, col_walls) and objects still met by Days's casts. Nothing for a room of the game's
 * own. The game's thread; host pointers (prepare.py's hooks). C. */
#ifndef KHDAYS_KH2_BODY_H
#define KHDAYS_KH2_BODY_H
#ifdef __cplusplus
extern "C" {
#endif

/* Mover_Step, its move `disp` made (the walk, the push, the slide): the move, its fall and its landing resolved,
 * `pos` the place it ends at, the mover's floor, flags and vertical speed written as Mover_Step's would be. 1 done,
 * 0 a room of the game's own (Mover_Step goes on). `collide` 0: the floor alone (a scene's actor). */
int khdays_kh2_mover_step(void *mover, void *disp, void *pos, int collide);

/* 1 when the game's actor at DS address `actor` (Ov022Actor: +0x66 its slot) is in a room made from a KH2 map (its
 * slot's world's collision one of ours), else 0: a model's `kh2_map_offset` (mods/model_kh2_motions.cpp). */
int khdays_kh2_actor_in_map(unsigned int actor);

#ifdef __cplusplus
}
#endif
#endif
