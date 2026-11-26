/* Whether KH2's maps stand in for Days's rooms (docs/KH2_MAPS.md, "On and off"): the Enhancements' KH2 maps on and no
 * multiplayer session (a copy without the maps would be in another room's shape), latched as a world's archive is
 * served, so that its draw, its collision and its places change together, from the next area. */
#ifndef KHDAYS_KH2_MAPS_SWITCH_H
#define KHDAYS_KH2_MAPS_SWITCH_H
#ifdef __cplusplus
extern "C" {
#endif

/* The setting on and no multiplayer session now: what the next world's archive is served with. */
int khdays_kh2_maps_wanted(void);

/* What the world's archive last served held (core/rom.cpp): the map drawn and its places moved while this is 1. */
int khdays_kh2_maps_live(void);
void khdays_kh2_maps_served(int on);

#ifdef __cplusplus
}
#endif
#endif
