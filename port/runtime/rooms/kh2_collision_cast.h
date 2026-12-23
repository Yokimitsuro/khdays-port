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
    KHDAYS_KH2_CAST_CLOTH = 5,  /* khdays_kh2_collision_face_stops alone: a cloth's floors, KH2's grounds of kind FLOOR
                                   a body stands on (no wall, ceiling, invisible wall nor the game's own) */
    KHDAYS_KH2_CAST_GLOB = 6,   /* a shadow glob's tick: an attack's faces, the enemies' scope inside it left out */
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

/* Days's wall test (Coll_TestSweptSphereFace) measures along x and z against a distance that has the height in it: its
 * own walls stand upright, but one leaning by `normal_y` is met off its place by that times its height. For a wall the
 * port built leaning (kh2_collision.cpp marks its plane's spare half) the heights a sweep starts and ends at are put
 * in too. All fx32, the normal fx16. */
void khdays_kh2_leaning_wall(int normal_y, int start_y, int end_y, int *start, int *end);

/* Whether `face` of the room `model` holds stops `who` as its room picks faces, the flags left as they are (another
 * thread's reading): 1 or 0; -1 a face the game alone turns on and off (its flag 0x4000 says), or a room of the game's
 * own. */
int khdays_kh2_collision_face_stops(KhdaysRef model, KhdaysRef face, int who);

/* The first of the camera's faces (CH_'s, and the game's own that are up) along a line `from` + `motion` (Days's world, fx32), from its front as
 * dk::Ray::intersectPolygon counts it: how far along (0 to 1), its normal, whether it is a ceiling. Days's wall cast
 * reads x and z alone (Coll_TestSweptSphereFace): it met a leaning wall where its plane crosses height 0, off its
 * place by its height. 1 met; 0 none; -1 a room of the game's own (its casts then). Game thread. */
int khdays_kh2_collision_camera_line(KhdaysRef world, const int from[3], const double motion[3], double *fraction,
                                     double normal[3], int *ceiling);

/* A KH1 room's camera eye `eye` (Days's world, fx32) pushed off the camera's own collision as KH1's camera sphere is
 * (sub_140196560, 40 of KH1's units, a figure's size): its rooms have no padded CH_, and the KH2 camera's line alone
 * left the eye in the walls beside it. 1 moved; 0 not moved or not a KH1 room. Game thread. */
int khdays_kh2_collision_camera_keep(KhdaysRef world, int eye[3]);

#ifdef __cplusplus
}
#endif

#endif
