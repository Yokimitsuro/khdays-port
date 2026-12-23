# A Days room drawn as a KH2 map: the map in the room's frame

Days built many of its rooms from KINGDOM HEARTS II's maps (`studio/data/kh2_rooms.txt`), but larger or a little
moved: Twilight Town's room 6 (the Sandlot, `wd_tt` #21 `tt_08_1`, collision #24) is tt08 1.2 times larger.
The port draws the KH2 map in the room's place ([KH2_MAPS.md](KH2_MAPS.md)) and makes the room's collision from the
map's, the map scaled, turned and moved onto Days's room: Days keeps its scale, and everything the game puts in the
room (its exits and arrival points, the players' starts, enemy spawners, chests, emblems, field pieces, examine
points, mission places) keeps its place on the floor plan. Only heights change: a place stands over the map's floor
as it stood over Days's. This page is how to do that for any room. (Until 2026-12-05 an Enhancements option drew the
maps at KH2's own size instead, moving the room's places onto them; it was retired.)

## 1. Measure the frame

The frame puts the map into the room: `p' = shift + Ry(yaw) Rx(pitch) Rz(roll) (scale * p)` (`days::MapFrame`,
days_collision_build.h), most often one scale, a turn about y and a shift. Measure it from above (CLAUDE.md,
"Placing a KH2 map in a Days room"): project both rooms' upright faces (the walls) onto the floor plan, the KH2 map's
and Days's room model's (the studio's `--room-model`), and find the scale, turn and translation that lay Days's walls on
the map's; the floors give the height. One plan fit is the method; show the overlay picture.

Measure the drawn room, not its collision. Days's collision walls stand inside its drawn ones by differing amounts
(0.2 to 0.65 in Twilight Town's room 1 and Beast's Castle's room 7), so a frame from them comes out wrong where the
rooms are not. Pair the upright edges of the two drawn models: room 1's corners gave one scale (1.2) and a shift in
round numbers (-5, 0, -15), which is how Days's makers placed it.

## 2. The settings

The room's collision settings (`tools/hd/kh2_models/graphics/mi/wd/wd_<code>#<member>/collision.kh2map.txt`, the HD
pack's `graphics/mi/wd/...`) take the line:

```
map_frame <sx> <sy> <sz> <yaw> <pitch> <roll> <x> <y> <z>
```

(the studio's Room places, "Map fit", writes it). The port finds the rooms whose collision that member is (a room
record's +3 in the world's entry 0) as it serves the world, collides with the map put in the room by it, and puts the
room's places on the map's ground (below). The map's drawing (its model settings, docs/KH2_MAPS.md) takes the same frame
from these settings; without one the map stands at the room's origin, unscaled (the log says so). A settings-only change
needs no rebuild. A room whose collision has something the map lacks (room 7's invisible fence, docs/KH2_MAPS.md) keeps
those faces of the game's with `keep <name> <x0> <z0> <x1> <z1>` (the faces naming it wholly in that box, the room's own
units), where Days has them as the exits are; `move_group <group> <from x y z> <to x y z> <turn>` moves one of the map's
groups, its faces here and its drawing in the model's settings (the same line in both: room 10's tt36 shutter,
docs/KH2_MAPS.md); `keep walls <box>` keeps the game's walls naming nothing (room 11's under Days's shutters, where tt37
has openings), `keep grounds` and `keep ceilings` its grounds and ceilings so, and a `keep` line ending `shift <x> <y>
<z>` shifts its faces on the map (a gate behind the map's wall; that gate's own copy then not kept: Beast's Castle's
room 2, docs/KH2_MAPS.md), and one with `except <x0> <z0> <x1> <z1>` (several allowed) keeps none wholly in that box
(Halloween Town room 0's wall across the clock house's steps, which Days never lets one climb); `stretch <at x> <by>`, the same line as the model's settings, stretches the map's faces as it
draws them (`days::MapStretch`). Days's own pass still runs for kept faces, so they stop everyone as in Days. A map
whose own exit is a wall where Days's gate is not names that wall the gate with `name <name> <x0> <z0> <x1> <z1>` (the
map's faces wholly in that box of the map, the room's units, named so and stopping everyone as a `wall` group's): Days's
gate faces are then not kept (room 8's exits, docs/KH2_MAPS.md). With `camera_passes` after the box the camera goes
through it, as in KH2, to the map's own wall for it behind (CH_'s): such a face is off in the camera's scope alone.
`move_part <box> <by x y z>` moves the map's walls wholly in that box (the map's, the room's units): a tree's, where the
model's settings move its drawing (room 8). The drawing's own line (`move_part <box> <from> <to> <turn> [scale x y z]
[tilt]`, without `tex`) moves every face wholly in its box, floors too, as the drawing moves its triangles, and the
stretches leave them (Beast's Castle's room 2: the plaza drawn 1.54 times as large, its stone floors with it, so its
steps are stone where it is drawn). KH2's walls for bodies and for the camera run on from one thing to the next, so a
part's cannot always go with it: `drop ... bodies` (after the heights) leaves out what stops those in a box, not what
stops attacks alone, and `fence <y0> <y1> <x> <z> <x> <z> ...` puts invisible walls of KH2's kind along a line. `hole
<x|z> <box> [<name>]` cuts an opening in the map's walls, the piece cut out that gate's wall when named (Beast's
Castle's room 0's secret passage).

A room played over a map rather than on it (Twilight Town's room 15, a boss's floor in the air) has no collision
settings: the map is only drawn, into the room's frame (`room_frame` in the map's model settings, docs/KH2_MAPS.md),
and the boss and its attacks keep the game's own places and heights. Such a map is placed by hand with a `map_frame`
line in the same model settings (the studio's Map fit writes it after `room_frame`), which puts the map in place of
`room_frame`.

### Heights

A point keeps its place on the floor plan; its height is kept over the ground: its height above the room's own
ground under it (the highest no higher than it + 0.25, else the nearest above), added to the map's ground there (of
the map's grounds the one nearest the room's, then the top of any lying on it within 0.25: the same floor of several;
`khdays::assets::days::RoomMove`, days_collision_build.h). So a thing standing on a slope steeper in one game than the
other stands on the map's slope. A point more than 2 over the room's ground (`kHangs`) hangs rather than stands: a
shadow glob on a wall, a flier, an emblem in the air. It keeps Days's height, as the walls about it do, whatever the
floor under it, unless that is under 2 over the map's ground, which it is then raised to. The 2 is a choice: of every
mission's places in the rooms made from KH2's maps (1,665, 2026-12-04), those whose floor the map has more than 0.35
higher or lower are all under 1.5 up (room `bb` 21's gate parts, 0.6 to 0.9 up, would be under the map's floor at
Days's height). The rule moved 54, at most 0.34. A shadow glob sticks to the face nearest it within 1.125 (a face
1.125 straight up first) and faces away from it (`Ov294_TickEnemyAi`), so its height must be the wall's. With no room
ground under the point, or no map ground within 4 units of the expected one (a pit, a roof), its height is kept. A
height given alone (a lift's top and bottom, 8.3) rises with its step's point. An arrival point (`pentKK_i`) stands no
higher than 0.06 over the floor (`kArrivalHeight`, `transform_collision`): Days sets each exit's level at 0.05 or 0.06,
standing on a level floor (rooms 3 and 7), but over coarse sloping collision up to 0.34 in the air (room 8's forest;
room 5's exit 15 0.18, room 0's 0.10, room 4's 0.09), where the player appeared in the air
(`Ov002_ResolveNamedPlacement` takes the marker's height as it is).

A place no rule puts right is put by hand: the collision settings' `place <x> <y> <z> <map x> <map y> <map z>` takes a
place read exactly at that point of the room (within 0.002: a step's 20.12 point) exactly to that point of the map
(the map's own frame, before `map_frame` puts it in the room: `kh2_collision.cpp` frames it as the map), in every mission, and the studio's editor back (`RoomMove::set_places`).
Room 5 has one, mission 160's chest 3, put on its roof's clear part where the maintainer chose: tt07 has pipes where
it stood. Mission 106's two shadow globs had one each until 2026-12-04, when tt07's own walls and floor there were put
on Days's instead (docs/KH2_MAPS.md, room 5). Room 1 has one (2026-12-06), mission 106's glob of group 0: a glob sticks
to the nearest face within 1.125 (`Ov294_TickEnemyAi`), and in Days's corner at (-4.0, 3.1, 3.3) that is the north
wall (0.61; the west 0.70), while tt03's corner is wider (0.90 and 0.82) and it took the west wall. Moved 0.29 north,
0.61 from tt03's north wall: the room's (-4.0, 3.1, 3.59), the map's (0.8333, 2.5833, 15.4917).

A wall of the map across a way the room keeps open is left out of the room's collision by `drop <x0> <z0> <x1> <z1>
[<y0> <y1>]`: the map's faces whose corners all lie in that box of the map (the room's units), between the heights when
they are said, are not taken, neither ID_'s nor the camera's CH_'s (the port's `kh2_collision.cpp`; the studio leaves them out of its map too,
`drop_kh2_faces`). Beast's Castle's ballroom leaves bb04's invisible ceiling out with it (docs/KH2_MAPS.md); Twilight
Town's room 8 dropped tt13's invisible wall at its north exit and walked past where KH2 ends; that wall is its exit 18
now (`name`).

**Shadow globs on walls** (2026-12-18). `Ov294_TickEnemyAi` (295's and 296's alike) asks for the face 1.125 straight up,
else for the walls within 1.125 of the glob, whose nearest of the first four met it hangs on, facing away from it. Cast
as an enemy, it took the invisible walls that stop bodies before the drawn ones, so the globs cast as an attack: KH1's and
KH2's faces that stop attacks are the solid ones. Their whole object tick does (`Ov294_BroadcastTransform` and 295's and
296's `CopyPoseBlockToTwoNodes`, scope `KHDAYS_KH2_CAST_GLOB`), since `Ov107_AiState_ResolveContacts` in it pushes the
glob off the walls within 1.125 before it hangs and after: hung as an attack and pushed as an enemy, one stood 0.7 off
its trunk and another, under a ledge, was pushed from under it onto its edge. Where the drawn wall is out of reach,
another face is nearer (a frame's side, an edge, a pillar) or one beside pushes it off, the glob is `place`d: the spot
nearest its own whose surface is drawn there, faces as Days's, holds its back's whole rim and leaves it unpushed. All 58
in the rooms made from KH1's and KH2's maps were compared with Days's own; 16 places are set, one of them for a glob
that stands on a floor. Wonderland's room 4 (four of its globs unlike Days's) waits for its map to be laid out.

Checked per room for every point the missions put there (steps, chests, emblems): on the map's ground, its height
over the ground as the room's, and its distance to the nearest wall against the room's own.

## 3. What is put on the map's ground, and where (the port)

Every place the game puts something in a room is room-local, in the frame of the slot the room is loaded in, 20.12
fixed point (one unit 4096); headings are in degrees in scripts and tables (`func_02020400(deg << 16, 360)`: 0 faces
-z, -90 +x), 65536ths in markers. The map stands in that frame, so only heights change (the floor plan, headings and
lengths are the game's); they are changed as they are read, and nothing of the game's is written back.

- **Exits, arrival points, markers, walls that open** (`rooms/kh2_collision.cpp`): the game's collision's markers are
  put on the map's ground (`days::transform_collision`; its faces' bounds and planes made again) before the room's
  collision is made from the map over it, so the exits (`gateKK` faces), `col_wallKK` walls and markers (`pentKK_i`,
  `shutter1` ...) that no new face takes are kept where Days has them. The exit path: a face whose slot 0 names a record of
  tag 1 gives the actor's landing point (`Ov022_ApplySurfaceReactions`, `Ov022_TrackWallPress`), the next room's
  `pentCC_<player>` marker places it (`Ov022_EndSceneForEachPlayer` -> `Ov002_WriteSessionMarker` ->
  `Ov002_ResolveNamedPlacement`).
- **The room's heights** (the room record's +0x10, `Ov002_GetSlotGround`; +0xc, `Ov002_GetPeerRecordValue`; +8,
  `Ov002_GetSlotFloor`): `Ov022_ActorUpdate` puts a player down to 2.0 under the first whenever one stands at or over
  that, `Ov002_ResolveCameraAgainstCollision` keeps the camera under the second, and `Ov022_SelectForcedState` kills a
  player (party members too) who stays under the third. Nothing else in the game reads them. They are read as the game
  has them: the map stands in the room at Days's heights. (While the maps could be drawn at KH2's size they moved with
  the room, until 2026-12-05: unmoved, room 10's 9.0s held the player 2 under tt36's floor once the room stood 8.8
  higher.)
- **Script steps** (`rooms/kh2_placements.cpp`, joined in `Game_RunActionScript` before both of its handler calls): a
  step that puts something at a point of a room made from a map has its literal operands put on the map's ground in
  place, once (each step's slots kept as read and as moved: run again, resumed or loaded again, it is moved once). The
  table `kLayouts` names, per command, where its room is (a room index, a slot, slot 0, the local player's), its
  points, the offsets (a point given from a marker or an anchor: kept, its place the room's as the map stands in it),
  its heading in degrees, its lengths (radii, spreads, half sizes, speeds) and absolute heights; only the points'
  heights and the absolute heights change. A room's move is that of the world the field's mission
  loads: its archive's step 2.25 (`Ov002_ScriptCmd_LoadWorldLinkResources`, operand 0 the world), the archive
  `mi/mi/%04d` of the field record's mission (`data_0204c240` +2, what `Ov002_ConstructGameplayScene` opens), read
  from the card once per mission. A fresh load's opening script spawns its rooms' pieces (4.14, 4.17: the examine
  prompts) before any world is loaded, the world's step in a later script (verified on a fresh load into wd_tt's
  room 6, mission 10001: world 0); with no world named, the world loaded last. Read from each handler:

  | Step | What | Room | Points | Heading | Lengths |
  | --- | --- | --- | --- | --- | --- |
  | 2.8 SubmitPathTask | a place to reach | room 3 (kept at `+0x1a`; on its first tick the node takes that room's slot into `+0x1c`, `Ov002_ResolveActorModelAndBones` via `Ov002_GetCtxTableByte`, and only the players in that slot are tested, `Ov002_NodeWalkPlayersPhase`; operand 1 is its event's registry slot) | 5-7 (tag 4 none) | | by kind 8: 9 (0, 2), 9-10 (1, 4), 9-11 (3) |
  | 2.11 PlaceSlot | a player placed | slot 0 (its named places slot 0's) | 2-4 (tag 1 none) | 5 | |
  | 2.12 MoveSlot | a player's start | room 1 while its area loads it, else the area's one room (below) | 3-5 (tag 2 none) | 6 | |
  | 2.32 CreateSpawner | an enemy spawner, its trigger | slot 1 | 5-7, 12-14 | | 8 spread, 11 near, 15 radius |
  | 2.54 AimRosterSlots | the players' aim | local | 0-2 | 3 | |
  | 2.82 WalkPath | a list of points | local | count 3, then 3 each | | |
  | 2.89 SpawnAtPoint | a sound's place | local | 2-4 | | |
  | 4.1, 4.3, 4.14, 4.19, 4.27 | field pieces, timed, placed, line, travel | room 2 | 4-6 | 7 | |
  | 4.10 SpawnActorElement | an actor piece (or a marker's + offset) | room 2 | 6-8 (tag 5 none) | 9 | |
  | 4.17 SpawnSpareEntry | an examine / talk point | room 2 | 12-14 | | 8 trigger radius, 9 hit |
  | 4.23 PublishSpawnRequest | a drop | room 2 | 3-5 | | |
  | 6.1, 6.5 (ov014) | pieces, markers | room 2 | 4-6 | 7 | |
  | 8.3 (ov016) | a lift | room 2 | 5-7 | 8 | 11 speed; 9, 10 its top and bottom y |
  | 8.5 | a follower | room 2 | | | 5 range |
  | 8.7, 8.9, 8.11 | breakable, kickable, hazard | room 2 | 4-6 | 7 | |
  | 10.1, 10.7 (ov015) | a pickup, a chest | room 2 | 5-7, 4-6 | 8, 7 | |
  | 10.3 | a trigger box | room 2 | 5-7 | | 9-11 |
  | 13.1, 13.6 (ov017) | a deposit, an item | room 2 | 6-8 | 9 | |
  | 17.1, 17.3 (ov021) | a prize box, an Organization emblem | room 2 | 4-6 | 7 | |

  A start's room (2.12's operand 1, the session marker's room) need not be loaded: at the scene's start
  (`Ov022_BeginScene` -> `Ov002_RefreshSessionMarkerDestinations`) a marker whose room is in no slot is moved to a
  loaded room owning the area's code (`Ov002_FindCodeOwner`), and the players are placed there. Of the game's 1250
  starts, 24 name a room their area doesn't load (mission 107's room 2 and room 10 areas name room 1), and each of those
  areas loads one room; the start is moved by that room's move (`StepFrame::marker`). Moved by room 1's until 2026-11-29:
  in room 2 the players came in by a wall, in room 10 (not moved) outside it, falling.
  Every point, length and height there is read with `ScriptVm_ReadOperandFx32` (a moved one is written as mode
  0x10); every heading, room, slot and count with `ScriptVm_ReadOperandInt`, which reads 0 for anything but mode 1, so
  those keep mode 1. "Local" is the local player's slot once the battle overlay (ov022) is loaded, slot 0 before: a
  mission's opening steps place the players before it is, and `QueryActiveStateOrDelegate` then reads another
  overlay's memory.
  A slot's move is known from the collision loaded there (its print: `kh2_collision::held_move`), so a scene's
  stage is moved as the field's room is; a room index not loaded falls back to the world's table.
- A slot or local
  step takes first the room the last `Ov002_LoadPeerIntoSlot` put in that slot (`runtime/rooms/slots.h`, set as the
  load is asked for), from the mission world's table: the collision comes only when the load is done, and an area's
  spawners run just after its 2.26 (tt mission 101 in room 4: three of its spawners left where Days had them until
  2026-11-26). 2.8 was taken as the local player's frame until 2026-11-27; that frame had no move when the step ran,
  so tasks stayed where Days had them (mission 101's on tt06's slope met only at its far right).
- **Chests** (`mi/mi/trbox`: rows +1 room, +6 degrees, +8 point) as `Ov002_ScriptSpawnTimedSet` spawns them, and
  **emblems** (`mi/mi/evi`: row +1 the room, `Ov002_SpawnSpot`'s group, +8 the point) as `Ov002_SpawnStateSpots`
  does: a moved copy passed (`prepare.py`).
- **The minimap** (`UI/btl/<lang>/map.p2`, its picture the room's own): its points are the room's, as the map stands
  in the room; `Ov002_CopyLinkItemPositions` puts the exits' points on the map's ground as the other icons are.
- **Gate parts** (the world's gate models, `wd` entry 1, keyed per world and shared between rooms: tt's 6 and 7 both
  use keys 0 and 1): the thorn that bars a room (`gate_lock2`, entry 45), a scripted fight's light wall (`lightwall`,
  46) and a shutter (a kind-4 part), each built by `Ov002_BuildModelSlot` for the room in its slot. A moved copy of
  the part's descriptor is passed (`khdays_kh2_gate_part`): its place put on the map's ground, its turn and scale the
  game's. The descriptors themselves stay as read. (A shutter is drawn as the map's own group while the game draws
  its part closed.)
- **Multiplayer exits** (Mission Mode: `Ov002_FindSharedPlayerExit` tests a player against the gate model's part 0
  and the link row's radius): the player's place and the part's are both the room's, so the test runs as the game's.

Not moved, and why (checked over every mission's steps, 2026-11-26: these are the commands with points the table
leaves; in the missions set in Twilight Town's moved rooms, none of 2.37, 10.4 and 13.2 carries a point):

- A field class's extents (4.0, 4.2, 4.13, 4.18, 4.26, 6.0, 8.6, 10.0, 10.6, 13.0, 17.0 ...): a class serves every
  room; the room's pieces keep the game's sizes. Lengths in the game's code (the players' scatter
  `data_ov002_0207ef80`, an examine point's 0xc00, a chest's 0xc00 / 0x800, ov014's height cap 0x46bd, a lift's node
  0x1800, a deposit's +0x2000, the scene camera's +0xccd) likewise.
- A cutscene's places and cameras (group 1, ov023): not moved; the map is drawn in the room's frame instead (below,
  "Cutscenes").
- 10.4's spot tables (ov015, variable-length rows of points, their room the 10.5 spot's): not moved yet.
- 13.2 (ov017: a placed piece moved to a point, its room the piece's own): not moved yet.
- 2.37 (`Ov002_ScriptBuildBindingPayload`: tagged values, tag 0 a point, handed to the entity bound to operand 0 by
  `Ov002_DriveBinding`): the points' room is the bound entity's, not named by the step; 139 steps in 27 missions, none
  in a moved room's.

## Cutscenes

A cutscene loads its own stage: 1.0 (`Ov023_CmdLoadActor`) puts a room of the world (`2:<member>`, the room's
collision member) in actor 0's group, the slot 0 its placements use (3629 of the game's 3705 placements). Its shots
place the room model itself (actors 13 and 14 at the stage's origin in most scenes), move and turn the whole stage
(mission 106's ending warps it to -23.147, -1.821, -24.092, turned -130 degrees), and set cameras in the stage's
frame (1.19 with no actor tracked 3176 times) and play camera animations (`ev/ecam.p2`). Moving all of that onto the
map was tried (2026-11-27) and given up: the stage's own pieces moved the map with them.

So a cutscene keeps every place of its own, and the KH2 map is drawn in the room's frame as in play: in
`kh2_map.cpp`'s `begin`, a map without its own `room_frame` is drawn by the `map_frame` of the collision settings
made from it (`kh2_collision::map_frame`), so the walls the camera sees are those the
player walks between. Some rooms were once drawn in cutscenes by a frame chosen apart (`cutscene_frame`, retired
2026-12-05), which left walls up to 1.13 units inside Days's where the two rooms' shapes differ. A cutscene's stage is the world archive's member its 1.0 names (`2:<member>`, the step's text read from the running
script's data: the machine's +0x124 depth, its entries from +4, 0x48 bytes each, +0xc the script's start), served the
game's own while the cutscene runs (`rom.cpp`); F12 says the camera as the game last committed it (`data_020475ac` the
eye, `b8` the up, `c4` the target). A cutscene is the event whose script machine loaded the stage
(`khdays_kh2_cutscene`: its root `data_ov023_0208a784[1]`, the machine at +0x4b88); an event that loads no stage (a
dialog in the field) leaves the map where gameplay has it; the cutscene is forgotten as its event ends. Its stage reads
the game's own collisions. Its 1.0 loads the group in its handler: `ParseSlotQuantityId` makes an archive handle of
`2:<member>` (the world archive kept in world slot 2), `Entity_LoadAndAttach` -> `Archive_LoadFile` reads that member
from the card at its own place and waits for it (the port's reads are synchronous: `CARDi_ReadRomSyncCore`'s hook). A
world's archive is kept twice, with KH2's maps' collisions and without (`rom.cpp`), and while the
cutscene runs every read of the stage's member (`khdays_kh2_stage_member`) is served the game's own, nothing else (the
field's rooms loaded during a cutscene keep KH2's). Choosing at a read from the archive's start (tried first) missed the
stage, read at its member's place, and gave the field's own load the game's collisions when it came during a cutscene.
The two keep one layout (`added.cpp`): each replaced collision member takes the larger of its two collisions' room in
both, the other padded (an LZ stream ends at its own size), so every other member stands at the same place in both. A
world model is named by its member's place (`khdays_origin_of_ram` gives `wd_tt@<place>`, `names.cpp` `file_data` finds
the member starting there, `kh2_map::claims` reads its settings by that name); with two layouts a cutscene's room
models, read from the other, were met at places the KH2 one does not have, not claimed, and drawn as Days's rooms (until
2026-11-27). The log says whether the two keep one layout when a world's archive is prepared. The stage held is then no
room of ours: Days's casts, spots, markers and falls work as Days's, under the map drawn in the room's frame.

Rooms may share a map and not its `map_frame` (Wonderland's room 1 and its small room 5 on aw00_02), so the frame is
that of the room the drawn model belongs to: the world's room table gives each room's collision member and its models
(`kh2_collision.cpp` `room_models`). Of rooms that share the model too, the cutscene's stage's is taken, else the one
the game took up last. Until 2026-12-22 the stage and the room last taken up were all that chose, and 16 scenes load no
stage at all: they load a room's model alone as an actor (0.27 with `2:<model member>`), four of them (EV_S 179 to 182,
the flashbacks) one world after another. EV_S 179 and 180 so drew room 1 in room 5's frame, 43 units off, and the
characters stood in the dark. Such a scene counts as a cutscene too (`khdays_kh2_script_step`), with no stage member.

Days builds many rooms of two models or more; one carries the map, the others are `hide`. A shot may hide the first
(1.6) and show another alone (EV_S 24, the station behind Xion; EV_S 182): that one then draws the map (`kh2_map.cpp`
`shown_half`), the two known by a frame both were drawn in. Until 2026-12-22 such a shot was black.

## 4. Collision rules that make a room behave as KH2's

See [KH2_MAPS.md](KH2_MAPS.md), "The collision": each cast takes the faces of who casts; a ground of KH2's kind WALL
facing up is a Days ground tagged `slide` (a landing on it held, a body on it pushed down its slope, but a jump
from it still possible: Days's own behaviour, not KH2's `dk::OctCollFile::calcOnPos`); a ledge may be caught only on
KH2's dangle faces (`nocatch` on every other ground: `Ov022_FindClimbTarget` refuses a ground of tag 3).

## 5. How the meshes are made

A KH1 map whose rooms are not Days's proportions is bent, cut and partly made new, and the settings that do it run to
thousands of numbers. They are generated: `tools/hd/kh1_rooms/make.py` makes all 49 files again from the player's own
files (KH1's maps in the HD mod, Days's rooms and collision in the extracted game) and compares them with the ones
under `tools/hd/kh2_models/graphics/`.

    cmake --build build/port/obj-release-x64 --target khdays-map-dump
    python tools/hd/kh1_rooms/make.py <a folder outside the repository>             # all, compared (about 80 s)
    python tools/hd/kh1_rooms/make.py <folder> town --write                         # one, put in the repository

| Name | Days's rooms | Scripts |
|---|---|---|
| `town` | Halloween Town 0, 4 | `nm/gen.py` (layout, drawing, collision), `anew.py` (ground, walls, grass), `edge.py`, `kcol.py` |
| `graveyard` | Halloween Town 5 | `nm5/gen5.py`, `strip5.py` (the strip and the wall that breaks) |
| `yards` | Halloween Town 1, 2, 3, 7 | `nmx/r1.py`, `r2.py`, `r3.py`, `r7.py`, `swap1.py` (room 1's wall that breaks), `rcol.py` (collision) |
| `crater` | Halloween Town 6, 9 | `nm6/gen6.py`, `col6.py` |
| `bizarre` | Wonderland 1, 5, 10 | `aw/aw_fit.py`, `aw_fit_mini.py` (the lines after each file's `# -- the fit` mark; the rest is by hand) |
| `lotus`, `tea` | Wonderland 3; 4 | `aw/lotus_fit.py`; `tea_fit.py`, `tea_glue.py` |
| `desert`, `urns` | Agrabah 3, 14; 4 | `al/cave_fit.py`, `lay_fit.py`; `urn_fit.py` |
| `cabin`, `deck` | Neverland 1; 0, 4, 6 | `pp/cabin_fit.py`; `deck_fit.py`, `deck_parts.py`, `ship4_fit.py` |

- It needs the studio built or installed (its room export), Python's numpy, scipy and Pillow, and the HD mod made with KH1
  (`tools/hd/kh2_models.py --kh1`); `--help` lists the options for another mod, game or studio folder.
- It needs the graphics dump, where the studio's export finds each room's model and pictures: once,
  `khdays-native --dump-graphics <the repository>/saves/dump/graphics` (every graphic, without starting the game). The
  dump made while playing ("Dump graphics") has only what was shown. The studio leaves out what the dump lacks and
  goes on; `make.py` takes all its exports first and stops there, naming what is missing.
- The files do not depend on numpy's and scipy's versions or on the processor (`steady.py`, which Python loads by
  `sitecustomize.py` in every process `make.py` starts). Those give last digits of their own, and Qhull cuts four
  corners on one circle either way: until 2026-12-23 that chose between even choices, and eight of Halloween Town's files
  came out otherwise elsewhere. Now such answers are rounded, an even cut goes by one rule, and a mesh keeps the cut it
  has in the settings where that is as good. Checked: all 49 files the same with numpy 2.5.4 and scipy 1.18.1, with
  2.2.2 and 1.16.3, with the processor's newer instructions off, and with noise put on every last digit.
- The work folder holds the games' own meshes: never commit anything of it. `khdays-map-dump` writes them there with the
  port's own code (`port/tools/map_dump.cpp`), so a change to how the port draws a setting can change what is made.
- Change a room in its script, not in the file it writes, then `--write`, and install the settings.
- `town` keeps the light of the points already in its settings (`nm/anew.py` `kept`): it was taken from KH1's mesh bent by
  an earlier layout, and today's gives colours up to a few hundredths off. `--new-light` takes it afresh.
- The other rooms' settings (a `map_frame` and a few lines) are by hand, as are the pumpkin bombs' and the props'.

## 6. Checking a room

1. Measure the frame from above (step 1) and look at the overlay: walls on walls, exits in the map's ways out,
   markers on its floor; the studio's Room places shows the room's places on the map put in the room.
2. Add the `map_frame` line to the room's settings, install them into the HD pack.
3. `KHDAYS_LOG=1`: the session log says `kh2 placements: wd_<code> held; its rooms <n> put on their maps' grounds ...`
   as the world is held, `kh2 collision: wd_<code> #<member> held ...` as the room is, and `kh2 placements: step
   <g>.<c> put on its room's map's ground` for the first steps moved; `KHDAYS_TRACE_KH2_PLACES` each step of the table
   left as it is, and why (no move known for its room, the world its mission loads, its room reckoned by the script).
4. In game: walk out through each exit and back; start a mission set in the room (its start, spawners, chests,
   emblems, examine points).
