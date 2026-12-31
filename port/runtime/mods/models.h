/* A mod's models drawn instead of the game's: mods/<Mod>/graphics/<name>.gltf (or .glb, .fbx, .mdlx), named as
 * the dump names the game's, while HD graphics are on. The game draws as always; the port takes each
 * node's matrix, leaves out the model's shapes and draws the mod's meshes on their own skeleton,
 * joints following nodes by name or <model>.bones.txt (docs/RENDERING.md, "Mods' graphics"). */
#ifndef KHDAYS_MODELS_H
#define KHDAYS_MODELS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* NNSi_G3dDrawInternal's start: the render object's joint animation (its NNSG3dAnmObj's reference, 0 none),
 * for the draw that follows (a mod's character's own skeleton plays its clip for it). */
void khdays_models_draw_animation(unsigned animation);

/* NNSi_G3dDrawInternal's start, for `model` (its NNSG3dResMdl) and `render_obj` (its NNSG3dRenderObj:
 * the joint animations it plays, anmJnt at +0x10), and its end. */
void khdays_models_draw_begin(const void *model, const void *render_obj);
void khdays_models_draw_end(void);

/* How fast the replaced rooms' textures scroll from now on: 1 as their files have it, 0 not at all (a KH2 enemy's
 * script: 1:326). */
void khdays_models_room_scroll(float ratio);

/* NNSi_G3dFuncSbc_NODEDESC: node `node`'s matrix is the current one (`sent`:
 * it was sent, not only computed). */
void khdays_models_node(unsigned node, int sent);

/* NNSi_G3dFuncSbc_NODEDESC, node `node`'s matrix made, before its callback reads it: a mod's character's
 * weapon node is put on its own skeleton's weapon bone. */
void khdays_models_node_placed(unsigned node, int sent);

/* NNS_G3dGetResultMtx: a replaced model's node `node` of `render_obj` as the model's joint carries it, into
 * `position` (an MtxFx43) and `direction` (an MtxFx33), either of them null; 0 when it is drawn as the game's. */
int khdays_models_result_matrix(const void *render_obj, unsigned node, int *position, int *direction);

/* Obj_CaptureSelectedJointMtx: node `node`'s matrix was saved at `matrix` (an
 * MtxFx43) for what the game attaches to it; a KH2 model's `weapon` line puts
 * it on a KH2 bone at the draw's end. */
void khdays_models_joint_saved(void *matrix, unsigned node);
void khdays_models_joint_saved_at(unsigned matrix, unsigned node);

/* Mover_ResolveFloor: the mover `mover` (its owner at +0) was put on its floor;
 * its owner's KH2 model's feet are put on that floor (IKAdjust). */
void khdays_models_actor_ground(void *mover);

/* Ov022_EnterActorState: the battle actor `actor` (a DS address) enters state `state`; its KH2 model plays
 * motions.txt's `air` lines in state 5 (damage in the air) and `land` on landing straight out of it. */
void khdays_models_actor_state(int actor, int state);

/* NNSi_G3dFuncSbcSHP, the shape's display list `list` (`size` bytes): whether
 * it is left unsent (the draw's model is replaced). One left unsent still has
 * its matrix commands run (MTX_RESTORE, MTX_SCALE, ...): the nodes after it
 * are placed on the matrix it leaves (a model with a position scale, 051's,
 * scales the matrix in its lists). */
int khdays_models_shape(const void *list, unsigned int size);

/* A mod's model (`path`: glTF, GLB or FBX) drawn at a place of the port's, not instead of a game's model (a
 * prize's box, ui/prize_effects.cpp): `place` its model-to-view matrix (column-major, the position matrix's
 * units), `attr` the polygons' POLYGON_ATTR (alpha, id; no lights: drawn in its own colours). Whether it
 * was drawn (else it cannot be read, named once in the log). */
int khdays_models_draw_placed(const char *path, const float place[16], unsigned int attr);

/* A KH2 model (.mdlx) drawn so at a place of the port's in a pose of the port's: `bones` its bones' model-space
 * matrices (KH2's centimetres, column-major, 16 floats each, as kh2::MotionPlayer::joints gives them), `count` of
 * them -- a KH2 enemy (runtime/kh2_enemies/shell/draw.cpp); `projection` the view to the clip space (NULL: the draw's
 * now; given when no game draw sets it, as the 3D list closes); `hidden_parts` its subparts' parts left undrawn
 * (bit n part n: KH2's kn::ModelSKL::hidePart, the Prison Keeper's faces, the Hydra's heads). */
int khdays_models_draw_posed(const char *path, const float place[16], const float *projection, unsigned int attr,
                             const float *bones, size_t count, unsigned int hidden_parts);

/* That model's size at rest (its own units): its lowest and highest corners. Whether it can be read. */
int khdays_models_placed_bounds(const char *path, float low[3], float high[3]);

/* A point on a joint of the mod's model last drawn for the game's model `model` (its name, <file>/mdl/<model>):
 * `along` times the joint's own length (a KH2 bone's, the file's) along its x, plus `offset` (metres, the joint's
 * axes), where that draw placed the joint, in the world (`at`); `frame_of_joint` the joint's own frame there (its
 * rest frame, metres, to the world), `camera` the world to the view and `projection` the view to the clip space
 * (column-major) at that draw, `metre` how long one metre became in the world (whichever way), `frame` the
 * game's frame of that draw (game_link.h). 0 when no such model has been drawn since it was first asked for (the
 * first ask starts watching it), or it has no joint of that name. KH2's effects on a weapon (kh2_effects.cpp) follow
 * its bones with it. */
int khdays_models_joint_point(const char *model, const char *joint, float along, const float offset[3], float at[3],
                              float frame_of_joint[16], float camera[16], float projection[16], float *metre,
                              unsigned *frame);

/* The joint carrying the game's node `node` (its name) of a mod's model drawn for a body, as khdays_models_joint_point
 * gives a joint (`frame_of_joint`, `camera`, `projection`, `metre`): the body `*body` (the game's render object), or
 * with `*body` null the one whose joint is nearest `near` (the world) within `within`, put in `*body`; drawn in the
 * game's frame `since` or later. 0: none (the first ask starts watching that node). A KH2 effect on a character
 * (kh2_effects.cpp, `body`). */
int khdays_models_body_node(const char *node, const float near[3], float within, unsigned since, const void **body,
                            float frame_of_joint[16], float camera[16], float projection[16], float *metre);

/* The blade of a KH2 keyblade held by the body a weapon model named `model` (<file>/mdl/<model>) goes with (its game
 * file's or folder's, model_parts.h holder_for): the body's `weapon_motions` bone as it holds its weapon now
 * (HeldWeapon::blade), whatever weapon the game draws there, in the world as khdays_models_joint_point gives a joint.
 * KH2's keyblade appearing on a keyblade with no KH2 model (kh2_effects.cpp). 0: no such body has held one. */
int khdays_models_held_blade(const char *model, float blade[16], float camera[16], float projection[16], float *metre,
                             unsigned *frame);

/* The node `node` of a `weapon_model` line (motions.txt) as the port last placed it on the KH2 weapon or hand, in the
 * world: its frame with the game's own scale of it kept (the boss Riku's energy sword growing as he attacks), the
 * camera and projection of that draw, and the game's frame it was placed in. 0: none placed in the latest frame drawn
 * (its weapon or body hidden). A KH2 effect drawn along
 * it (kh2_effects.cpp, `node`). */
int khdays_models_weapon_model_node(const char *node, float world[16], float camera[16], float projection[16],
                                    unsigned *frame);

/* The mod's model drawn for the game's model `model` (<file>/mdl/<model>) in a flash from now: wholly the colour `rgb`
 * (red in the low byte) at first, its own colour coming back over `frames` of KH2's frames (60 a second), as KH2's
 * object fog (YS::OBJ::set_fog: a weapon appearing, YS::WEAPON::appear). */
void khdays_models_flash(const char *model, unsigned rgb, float frames);

/* The field's dialogue, for KH2 faces (motions.txt's `face` lines): Ov002_SceneApplyPanelRequest shows a
 * panel with `portrait` (its pReq[5], -1 none; Ov002_SceneClosePanelStep: -1, the panel gone), and the
 * crawl typed a letter (text.c). */
void khdays_models_dialogue_speaker(int portrait);
void khdays_models_dialogue_typed(void);

#ifdef __cplusplus
}
#endif

#endif
