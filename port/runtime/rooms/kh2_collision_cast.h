/* The faces of a room made from a KINGDOM HEARTS II map (rooms/kh2_collision.cpp) each cast takes, by who casts, as
 * KH2 picks them (dk::OctCollFile::setSelectMask: its stop bits; the camera's own tree, CH_): docs/KH2_MAPS.md, "The
 * collision". The game's casts (Collision_RunRayCast ...) choose before they walk; a scope says who casts. C. */
#ifndef KHDAYS_KH2_COLLISION_CAST_H
#define KHDAYS_KH2_COLLISION_CAST_H

#ifdef __cplusplus
extern "C" {
#endif

#include "../core/window.h"

enum {
    KHDAYS_KH2_CAST_ENEMY = 0,  /* outside any scope: KH2's enemies' faces (0x20) */
    KHDAYS_KH2_CAST_PLAYER = 1, /* a party member, a scene's actor (0x10) */
    KHDAYS_KH2_CAST_ATTACK = 2, /* a shot, a thrown part (0x80) */
    KHDAYS_KH2_CAST_CAMERA = 3, /* CH_'s faces alone */
    KHDAYS_KH2_CAST_GAME = 4,   /* none of KH2's, the game's own alone (a gate's, a col_wall's): Days's casts beside
                                   KH2's body collision (kh2_body.cpp) */
    KHDAYS_KH2_CAST_CLOTH = 5   /* khdays_kh2_collision_face_stops alone: a cloth's floors, KH2's grounds of kind FLOOR
                                   a body stands on (no wall, ceiling, invisible wall nor the game's own) */
};

/* Who casts from now, the one before returned for khdays_kh2_collision_scope_end. Per thread. */
int khdays_kh2_collision_scope(int who);
void khdays_kh2_collision_scope_end(int previous);

/* The faces of the room `world` (a ModelGroup: GetTrackEntryBase's) or `model` (its blob) holds turned on and off for
 * the caster in scope (face flag 0x4000, which the walkers skip); nothing for a room of the game's own. The game's
 * pointers (prepare.py's hooks), or their references (the port's own casts). */
void khdays_kh2_collision_cast(void *world);
void khdays_kh2_collision_model(void *model);
void khdays_kh2_collision_cast_ref(KhdaysRef world);
void khdays_kh2_collision_model_ref(KhdaysRef model);

/* Whether `face` of the room `model` holds stops `who` as its room picks faces, the flags left as they are (another
 * thread's reading): 1 or 0; -1 a face the game alone turns on and off (its flag 0x4000 says), or a room of the game's
 * own. */
int khdays_kh2_collision_face_stops(KhdaysRef model, KhdaysRef face, int who);

/* The `fit` (scale, turn in radians, shift x y z) of the room `world` (a ModelGroup) holds, when it is one of ours
 * with one: 1; else 0. */
int khdays_kh2_collision_world_fit(KhdaysRef world, double out[5]);

#ifdef __cplusplus
}
#endif

#endif
