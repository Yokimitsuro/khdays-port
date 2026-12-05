/* The game's own places of a room drawn as a KINGDOM HEARTS II map, put on the map's ground (docs/KH2_MAP_ROOMS.md):
 * each map stands in its room by its frame (`map_frame`, rooms/kh2_collision.cpp), and everything the game puts in
 * that room -- its starts, spawners, chests, field pieces, emblems, tasks -- keeps its place on the floor plan, its
 * height over the room's ground put over the map's ground there, as it is read. C. */
#ifndef KHDAYS_KH2_PLACEMENTS_H
#define KHDAYS_KH2_PLACEMENTS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Ov002_LoadWorldLinkResources (prepare.py): the world the field now holds (data_ov002_0207f0a4's index). */
void khdays_kh2_world_loaded(int world);

/* A point (20.12, x y z) of room `room` put on its map's ground. Nothing for a room not drawn as a map. */
void khdays_kh2_room_place(int room, int *xyz);

/* Ov002_BuildModelSlot (prepare.py): a gate part's descriptor (0x1c bytes: its turn, place, scale) for the room in
 * `slot` copied into `out`, put on the room's map's ground (the thorn barring a room, a fight's light wall, a
 * shutter). */
void khdays_kh2_gate_part(int slot, const void *desc, void *out);

/* The room loaded in slot `slot` (rooms/slots.c), -1 none. */
int khdays_kh2_slot_room(int slot);

/* Game_RunActionScript (prepare.py), before a step's handler: a step that puts something at a point of a room drawn as
 * a map has its literal points and heights put on the map's ground in place, once (the step's words keep them). */
void khdays_kh2_script_step(void *machine, void *step);
/* Whether a cutscene runs: the running event loaded its own stage (1.0 for actor 0). Its places are the room's own
 * (not put on the map's ground; the game's own collision). */
int khdays_kh2_cutscene(void);
/* Whether a cutscene's stage is being loaded now (its 1.0 for actor 0 running): the card's reads are the stage's, and
 * a world's archive is read with the game's own collisions (core/rom.cpp). */
int khdays_kh2_stage_loading(void);
/* The world archive's member a cutscene's stage is (its 1.0's `2:<member>`), -1 none. */
int khdays_kh2_stage_member(void);
/* F12: the camera as the game last committed it, and the scene's state, said in the session log. */
void khdays_kh2_mark(void);

#ifdef __cplusplus
}

#include <memory>
#include <string>

#include "khdays/assets/days_collision_build.h"

namespace khdays::kh2_placements {
// Room `room` of world `code` (wd_<code>) is drawn as a map: its places' heights put on the map's ground by `move`
// (the world's merge, rooms/added.cpp, from its collision settings: its grounds, its `place`s).
void fit_room(const std::string &code, int room, std::shared_ptr<const khdays::assets::days::RoomMove> move);
} // namespace khdays::kh2_placements
#endif

#endif
