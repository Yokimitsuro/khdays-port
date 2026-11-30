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

/* The Enhancements' KH2 scaled maps: the maps at KH2's scale, the rooms' places moved onto them; else each map put in its
 * room by its frame, the room's places as they are. What the next world's archive is served with. */
int khdays_kh2_maps_scaled_wanted(void);

/* What the world's archive last served held (core/rom.cpp): the map drawn while this is 1. */
int khdays_kh2_maps_live(void);
/* ... and scaled (its places moved onto the map) while this is 1; framed while it is 0 with the map drawn. */
int khdays_kh2_maps_scaled(void);
/* `mode`: 0 Days's own rooms, 1 the maps scaled, 2 the maps framed. */
void khdays_kh2_maps_served(int mode);

#ifdef __cplusplus
}
#endif
#endif
