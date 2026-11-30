/* KINGDOM HEARTS II's world titles in place of Days's own: the effects the HD World Title Animations mod copies from the
 * player's own KH2 (mods/<mod>/kh2fx/<world>_event_<n>.pax, KH2's event/effect/, with kh2fx/texcommon.dpd and their
 * HD pictures kh2fx/<file's stem>/-<n>.dds) played as KH2 plays them (assets/kh2_effect.h) where the game draws the
 * title's models, laid over the screen (hd_title_animations_fit.h). The mod's kh2fx/titles.txt says which models of which of
 * Days's files each effect replaces (docs/HD_TITLE_ANIMATIONS.md). Main thread, from models.cpp's draw begin and the 3D lists'
 * SwapBuffers. */
#ifndef KHDAYS_HD_TITLE_ANIMATIONS_H
#define KHDAYS_HD_TITLE_ANIMATIONS_H

#ifdef __cplusplus
extern "C" {
#endif

/* A model's draw begins: when `resource` is a model of a title kh2fx/titles.txt lists, and its effect is read, the
 * title's effect is run to the game's frame and drawn, and 1 is returned: the model's own shapes are then left out.
 * 0: the game's own drawn. */
int khdays_hd_title_animations_begin(const void *resource);

#ifdef __cplusplus
}
#endif

#endif
