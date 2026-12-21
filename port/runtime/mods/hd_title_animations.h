/* Plays KH1 and KH2 effects in place of Days' world titles. The HD World Title Animations mod holds the effects (copied
 * from the player's own games into kh2fx/), and kh2fx/titles.txt says which Days title each one replaces. See
 * docs/HD_TITLE_ANIMATIONS.md. It runs on the main thread, called from models.cpp when a model starts to draw and when
 * a 3D list is swapped. */
#ifndef KHDAYS_HD_TITLE_ANIMATIONS_H
#define KHDAYS_HD_TITLE_ANIMATIONS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Called when a model starts to draw. If it belongs to a title listed in kh2fx/titles.txt and its effect loaded, the
 * effect is played and drawn, and 1 is returned so the model's own shapes are skipped. Returns 0 when Days should draw
 * the model as usual, which includes titles with `keep` (Days still draws their model next to the effect). */
int khdays_hd_title_animations_begin(const void *resource);

/* Called from textures.c. Says whether the mod's replacement for the 3D texture `name` ("<file>/tex/<texture>@<picture>")
 * belongs to a title with `keep` in titles.txt. Those replacements are mostly blank pictures, which only look right
 * next to the title's effect. Returns 0 if it doesn't, 1 if it does and the effect loaded, 2 if it does but the effect
 * failed to load. */
int khdays_hd_title_animations_texture(const char *name);

/* Whether the HD World Title Animations setting is on. Replacement textures of a title are only used while it is. */
int khdays_hd_title_animations_active(void);

#ifdef __cplusplus
}
#endif

#endif
