/* KH2's body collision in a room made from a KINGDOM HEARTS II map (kh2_body.cpp, docs/KH2_MAPS.md "The body"): the
 * moves of the game's movers and enemies there resolved as KH2's YS::OBJ::move_at_bg does, against the map's faces;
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
/* Ov107_AiState_IntegrateVelocity, its tick's move made: the enemy's sweep and ground (its +0xfc move clipped, its
 * contacts written). 1 done, 0 a room of the game's own. */
int khdays_kh2_enemy_step(void *self);
/* After Ov107_AiState_ResolveContacts: KH2's faces push the enemy out where it stands, and its ground is written. */
void khdays_kh2_enemy_contacts(void *self);

#ifdef __cplusplus
}
#endif
#endif
