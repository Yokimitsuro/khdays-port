/* KINGDOM HEARTS II's effects in place of Days's effect models: a model with a mod's
 * graphics/<file>/mdl/<model>.kh2fx.txt (kh2_effects_fit.h) is drawn as the KH2 effect its settings name for the
 * animation it plays (a PAX of the mods, under kh2fx/, with KH2's resident pictures kh2fx/texcommon.dpd), at the
 * model's place and size and facing the camera, restarted as the animation starts again, and played to its end
 * where the model was once the model is gone; a weapon's swing trail is KH2's trail on the KH2 weapon's bones, shown
 * while the game's would be (docs/KH2_MODELS.md, "KH2 effects"). Main thread, from
 * runtime/mods/models.cpp and the 3D lists' close. */
#ifndef KHDAYS_KH2_EFFECTS_H
#define KHDAYS_KH2_EFFECTS_H

#ifdef __cplusplus
extern "C" {
#endif

/* A model's draw begins (khdays_models_draw_begin): when `resource` has KH2 effects for the animation its render
 * object plays -- the settings' switch on, the effect readable -- the effect is run to the game's frame and drawn
 * at the matrices now, and 1 is returned: the model's own shapes are then left out. 0: the game's own drawn. */
int khdays_kh2_effects_begin(const void *resource, const void *render_obj);

/* A shape of the model whose draw khdays_kh2_effects_begin took is sent (khdays_models_shape: the game draws it,
 * its node shown and its material not clear), `list` its display list. A weapon's swing trail (its settings'
 * `trail`) is KH2's while the game's trail shows: KH2's trail on the weapon's bones runs while these come, and closes
 * once a frame has none. 1: the shape is left out; 0: the game's drawn (a shape of a weapon with no mod's model). */
int khdays_kh2_effects_shape(const void *list);

/* NNSi_G3dFuncSbc_NODEDESC of an outermost draw (models.cpp khdays_models_node): node `node` of the model `resource`
 * drawn as `render_obj` is placed by the matrices now. A character's (a model with a `<name>_R` root and a `<name>_tg`
 * node) nodes are kept, for effects placed on the nearest character's root (`root`). */
void khdays_kh2_effects_model_node(const void *resource, const void *render_obj, unsigned node);

/* A model's draw begins at `depth` (0 a draw of its own, more inside another's; models.cpp): a weapon's place and box
 * kept for `weapon game` trails; with KHDAYS_TRACE_KH2FX its name logged once a name and depth, to find what a
 * settings file must be named. */
void khdays_kh2_effects_trace_draw(const void *resource, int depth);

#ifdef __cplusplus
}
#endif

#endif
