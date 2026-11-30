/* The game's own places of a room drawn as a KINGDOM HEARTS II map, moved onto the map (docs/KH2_MAP_ROOMS.md):
 * Days built many rooms from KH2's maps larger or a little moved, so the room's collision settings carry the
 * similarity from the room's frame to the map's (`fit`, rooms/kh2_collision.cpp), and everything the game puts in
 * that room -- its starts, spawners, chests, field pieces, emblems, tasks -- is moved by it as it is read. C. */
#ifndef KHDAYS_KH2_PLACEMENTS_H
#define KHDAYS_KH2_PLACEMENTS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Ov002_LoadWorldLinkResources (prepare.py): the world the field now holds (data_ov002_0207f0a4's index). */
void khdays_kh2_world_loaded(int world);

/* Whether room `room` of the world held is moved. */
int khdays_kh2_room_fitted(int room);

/* A point (20.12, x y z) of room `room` moved onto its map; `degrees` (may be null) a heading in degrees turned, and
 * `facing` (may be null) one in 65536ths of a turn. Nothing for a room not moved. */
void khdays_kh2_room_place(int room, int *xyz, int *degrees, int *facing);
/* A length (20.12: a radius, a spread) of room `room` scaled. */
int khdays_kh2_room_length(int room, int length);
/* A height of room `room`'s record (+0x10, Ov002_GetSlotGround, the players' cap; +0xc, Ov002_GetPeerRecordValue, the
 * camera's ceiling; +8, Ov002_GetSlotFloor, the floor they die under) moved with the room; as it is in a cutscene. */
int khdays_kh2_room_height(int room, int height);
/* The other way: a point on the map back in the room's own frame (what its minimap picture draws). */
void khdays_kh2_room_unplace(int room, int *xyz);

/* Ov002_BuildModelSlot (prepare.py): a gate part's descriptor (0x1c bytes: its turn, place, scale) for the room in
 * `slot` copied into `out`, moved onto the room's map (the thorn barring a room, a fight's light wall, a shutter). */
void khdays_kh2_gate_part(int slot, const void *desc, void *out);

/* The room loaded in slot `slot` (rooms/slots.c), -1 none. */
int khdays_kh2_slot_room(int slot);
/* The local player's room (slot 0's before the battle overlay is loaded), -1 none. */
int khdays_kh2_local_room(void);

/* Game_RunActionScript (prepare.py), before a step's handler: a step that puts something at a point of a moved room
 * has its literal point, heading and lengths moved in place, once (the step's words keep the moved values). */
void khdays_kh2_script_step(void *machine, void *step);
/* Whether a cutscene runs: the running event loaded its own stage (1.0 for actor 0). Its places are the room's own
 * (not moved), and the KH2 maps are drawn in the room's frame (rooms/kh2_map.cpp). */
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
// Room `room` of world `code` (wd_<code>) is drawn as a map: its places moved by `move` (the world's merge,
// rooms/added.cpp, from its collision settings: its fit and pins, its grounds).
void fit_room(const std::string &code, int room, std::shared_ptr<const khdays::assets::days::RoomMove> move,
              bool framed = false);
} // namespace khdays::kh2_placements
#endif

#endif
