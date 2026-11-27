# A Days room drawn as a KH2 map: fitting the room's own places

Days built many of its rooms from KINGDOM HEARTS II's maps (`studio/data/kh2_rooms.txt`), but larger or a little
moved: Twilight Town's room 6 (the Sandlot, `wd_tt` #21 `tt_08_1`, collision #24) is tt08 1.169 times larger, shifted
by about a third of a unit. When the port draws the KH2 map in the room's place at its own size
([KH2_MAPS.md](KH2_MAPS.md)), and the room's collision is made from the map's, everything the game puts in the room
must move onto the map: its exits and arrival points, the players' starts, enemy spawners, chests, emblems, field
pieces, examine points, mission places. This page is how to do that for any room; the map itself is never moved or
scaled.

## 1. Measure the fit

The fit is a similarity from the room's own frame to the map's: `p' = s Ry(turn) p + t` (a turn about y only, the
same scale on every axis). `tools/hd/kh2_room_fit.py` measures it by trimmed ICP between points sampled on the room's
collision and on the map's ID_ faces that stop the player (the groups shown):

```
python tools/hd/kh2_room_fit.py <map.map> <days collision> --groups <mask> --png compare.png [--points spawns.txt]
```

- `<map.map>`: the KH2 map as the HD tool installs it (`mods/HD PACK/kh2map/<name>.map`).
- `<days collision>`: the room's collision member as the game stores it, unpacked. `KHDAYS_ROOMS_DUMP=<folder>` writes
  each world archive the port serves (its members readable with the studio's Take out), or take it out with the studio.
- `--groups`: the map's groups the room shows (its settings' `groups`), so walls of hidden groups do not pull the fit.
- It prints the `fit` line, and on stderr the median distance between the two collisions after it (room 6: 0.21
  units) and the scale between them.
- `--png`: a top view to check by eye: the map's floors (and walls facing up) light grey, its upright walls dark
  lines, the room moved onto it in red (its walls darker, its exits -- faces naming a `gateNN` record -- thick
  orange), its markers blue, extra `--points` (`x y z [label]` lines in the room's units) green. Check that the red
  walls lie on the black ones, that each orange exit stands where the map's way out is, reachable from its floor, and
  that the markers (`pentKK_i`, the places a character entering through gate KK appears) stand on its floor.

A fit far from a similarity (a room rebuilt in parts) shows as a large median distance and red walls off the black
ones; such a room would need its own pieces fitted, which the settings do not hold yet.

The tool starts each try from the room's own place and only varies the scale, so it finds a fit only near there: right
for a room Days built in the map's place (corners of the two lying on each other), not for one Days rebuilt elsewhere
or larger (Twilight Town's room 1: 1.2 times tt03, no corner on the map's). Such a room is fitted by hand from
landmarks both have (a shutter, the exits, the arrival points' floors: docs/KH2_MAPS.md), then checked the same way.

## 2. The settings

The room's collision settings (`tools/hd/kh2_models/graphics/mi/wd/wd_<code>#<member>/collision.kh2map.txt`, the HD
pack's `graphics/mi/wd/...`) take the line:

```
fit <scale> <turn degrees> <x> <y> <z>
```

Nothing else is needed: the port finds the rooms whose collision that member is (a room record's +3 in the world's
entry 0) as it serves the world, and moves everything below. A settings-only change needs no rebuild. A room whose
collision has something the map lacks (room 7's invisible fence, docs/KH2_MAPS.md) keeps those faces of the game's
with `keep <name> <x0> <z0> <x1> <z1>` (the faces naming it wholly in that box, the room's own units), moved by the
fit as the exits are.

A room played over a map rather than on it (Twilight Town's room 15, a boss's floor in the air) is not fitted at all:
its collision settings are left out and the map is drawn into the room's frame (`room_frame` in the map's model
settings, docs/KH2_MAPS.md). A boss and its attacks keep places and heights of the game's own that no fit reaches.

### Pins and heights

One similarity is exact only where Days kept the map's proportions. Days rebuilt rooms by hand (room 1's west plaza a
unit off tt03's by the best fit, its middle 0.6), so things land inside the room but off their places. Pins bend the
floor plan where the fit misses:

```
pin <x> <z> <map x> <map z>
```

a point of the room's floor plan and where it is on the map, both in the room's units (the map's ID_ x 0.01). The
port (`khdays::assets::days::RoomMove`, days_collision_build.h) moves (x, z) by the fit, then by a thin-plate spline
over what the fit misses at each pin: exact at every pin, smooth between, the fit's own affine part beyond. With fewer
than three pins (or all in a line) the misses' mean shifts the whole plan. Facings turn and lengths scale by the plan's
own turn and scale at the point (its Jacobian); the minimap takes a point back by Newton's steps on it.

A point's height is kept over the ground: its height above the room's own ground under it (the highest no higher than
it + 0.25, else the nearest above), added to the map's ground under its new place (of the map's grounds the one
nearest where the fit puts the room's, then the top of any lying on it within 0.25: the same floor of several). So a
thing standing on a slope steeper in one game than the other stands on the map's slope, and a flier keeps its height
above the ground rather than being snapped to it. With no room ground under the point, or no map ground within 4
units of the expected one (a pit, a roof), the fit's height is kept. Every moved room gets this, pinned or not. A
height given alone (a lift's top and bottom, 8.3) rises with its step's point.

How the pins are found (the studio's Room places, "Find pins", or `khdays-studio --room-pins <world> <room> find`; studio/core/rooms/kh2_room_move.h): over a 2-unit grid
of the room's floor, the room's walls within 4 units (after the fit and the pins so far) aligned to the map's by
translation (2D, point to line, pairs within 1.2). A spot became a pin only where the alignment held in both
directions, its walls lay within 0.08 of the map's, it agreed (0.3) with its neighbours, it bent the floor no more
than 1.3 (the ratio of the plan's stretch across its two axes, over the whole floor) and it made the walls match
better overall; then each pin corrected by the same rules, in rounds. A wall Days built differently from the map
(room 1's upper alley, narrower) matches nothing and gets no pin. Room 6's fit was not improved by any pin: it keeps
the fit alone.

Checked per room for every point the missions put there (steps, chests, emblems): on the map's ground, its height
over the ground as the room's, and its distance to the nearest wall against the room's own (room 1's chests 1.44 to
2.13 from their walls where Days has 1.54 to 2.20; the fit alone gave 0.72 to 2.95).

## 3. What moves, and where (the port)

Every place the game puts something in a room is room-local, in the frame of the slot the room is loaded in, 20.12
fixed point (one unit 4096); headings are in degrees in scripts and tables (`func_02020400(deg << 16, 360)`: 0 faces
-z, -90 +x), 65536ths in markers. All of it is moved as it is read; nothing of the game's is written back.

- **Exits, arrival points, markers, walls that open** (`rooms/kh2_collision.cpp`): the game's collision is moved by
  the fit (`days::transform_collision`: faces, bounds, planes, markers and their facings) before the room's collision
  is made from the map over it, so the exits (`gateKK` faces), `col_wallKK` walls and markers (`pentKK_i`, `shutter1`
  ...) that no new face takes are kept where they now belong. The exit path: a face whose slot 0 names a record of
  tag 1 gives the actor's landing point (`Ov022_ApplySurfaceReactions`, `Ov022_TrackWallPress`), the next room's
  `pentCC_<player>` marker places it (`Ov022_EndSceneForEachPlayer` -> `Ov002_WriteSessionMarker` ->
  `Ov002_ResolveNamedPlacement`).
- **Script steps** (`rooms/kh2_placements.cpp`, joined in `Game_RunActionScript` before both of its handler calls): a
  step that puts something at a point of a moved room has its literal operands moved in place, once (each step's
  slots kept as read and as moved: run again, resumed or loaded again, it is moved once). The table `kLayouts` names,
  per command, where its room is (a room index, a slot, slot 0, the local player's), its points, the offsets that
  are only scaled and turned (a point given from a marker or an anchor), its heading in degrees, its lengths (radii,
  spreads, half sizes, speeds: scaled) and absolute heights. A room's fit is that of the world the field's mission
  loads: its archive's step 2.25 (`Ov002_ScriptCmd_LoadWorldLinkResources`, operand 0 the world), the archive
  `mi/mi/%04d` of the field record's mission (`data_0204c240` +2, what `Ov002_ConstructGameplayScene` opens), read
  from the card once per mission. A fresh load's opening script spawns its rooms' pieces (4.14, 4.17: the examine
  prompts) before any world is loaded, the world's step in a later script (verified on a fresh load into wd_tt's
  room 6, mission 10001: world 0); with no world named, the world loaded last. Read from each handler:

  | Step | What | Room | Points | Heading | Lengths |
  | --- | --- | --- | --- | --- | --- |
  | 2.8 SubmitPathTask | a place to reach | local (the players are tested where they are: its node's room `+0x1c` is -1, `Ov002_CreateTaskNodePath`; operand 1 is its event's registry slot, 3 a value kept at `+0x1a`) | 5-7 (tag 4 none) | | by kind 8: 9 (0, 2), 9-10 (1, 4), 9-11 (3) |
  | 2.11 PlaceSlot | a player placed | slot 0 (its named places slot 0's) | 2-4 (tag 1 none) | 5 | |
  | 2.12 MoveSlot | a player's start | room 1 | 3-5 (tag 2 none) | 6 | |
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
  | 1.2 (ov023) | a scene's actor placed | slot 0 (operand 1 a draw mode) | 3-5 (tag 2 none: else an offset) | 6 | |
  | 1.37, 1.53 | an anchor, an actor warped | slot 0 | 3-5 (tag 2 none) | 6 | |

  Every point, length and height there is read with `ScriptVm_ReadOperandFx32` (a moved one is written as mode
  0x10); every heading, room, slot and count with `ScriptVm_ReadOperandInt`, which reads 0 for anything but mode 1, so
  those keep mode 1. "Local" is the local player's slot once the battle overlay (ov022) is loaded, slot 0 before: a
  mission's opening steps place the players before it is, and `QueryActiveStateOrDelegate` then reads another
  overlay's memory.
  A slot's move is known from the collision loaded there (its print: `kh2_collision::held_move`), so a scene's
  stage is moved as the field's room is; a room index not loaded falls back to the world's table.
- **Chests** (`mi/mi/trbox`: rows +1 room, +6 degrees, +8 point) as `Ov002_ScriptSpawnTimedSet` spawns them, and
  **emblems** (`mi/mi/evi`: row +1 the room, `Ov002_SpawnSpot`'s group, +8 the point) as `Ov002_SpawnStateSpots`
  does: a moved copy passed (`prepare.py`).
- **The minimap** (`UI/btl/<lang>/map.p2`, its picture the room's own): `Ov002_ScreenToCell` takes a point back into
  the room's frame (`khdays_kh2_room_unplace`) for the local player's room, and `Ov002_CopyLinkItemPositions` moves
  the exits' points (the room's frame) onto the map first, as the other icons are.
- **Gate parts** (the world's gate models, `wd` entry 1, keyed per world and shared between rooms: tt's 6 and 7 both
  use keys 0 and 1): the thorn that bars a room (`gate_lock2`, entry 45), a scripted fight's light wall (`lightwall`,
  46) and a shutter (a kind-4 part), each built by `Ov002_BuildModelSlot` for the room in its slot. A moved copy of
  the part's descriptor is passed (`khdays_kh2_gate_part`): its place moved, its turn turned and its scale scaled by
  the room's fit. The descriptors themselves stay as read, so the multiplayer exit test below still reads them in the
  room's own frame. (A shutter is drawn as the map's own group while the game draws its part closed.)
- **Multiplayer exits** (Mission Mode: `Ov002_FindSharedPlayerExit` tests a player against the gate model's part 0
  and the link row's radius): the player's place is taken back into the room's frame for the test.

Not moved, and why (checked over every mission's steps, 2026-11-26: these are the commands with points the table
leaves; in the missions set in Twilight Town's moved rooms, none of 2.37, 10.4 and 13.2 carries a point):

- A field class's extents (4.0, 4.2, 4.13, 4.18, 4.26, 6.0, 8.6, 10.0, 10.6, 13.0, 17.0 ...): a class serves every
  room; the room's pieces keep the game's sizes. Lengths in the game's code (the players' scatter
  `data_ov002_0207ef80`, an examine point's 0xc00, a chest's 0xc00 / 0x800, ov014's height cap 0x46bd, a lift's node
  0x1800, a deposit's +0x2000, the scene camera's +0xccd) likewise.
- Scene cameras (1.19, 1.47) and relative placements (1.50, 1.12): their points are offsets from actors (the
  characters keep their size, so the camera keeps its distance); a camera given in the stage's own frame (target 0x40)
  is not moved yet. `ev/ecam.p2` camera animations likewise.
- 10.4's spot tables (ov015, variable-length rows of points, their room the 10.5 spot's): not moved yet.
- 13.2 (ov017: a placed piece moved to a point, its room the piece's own): not moved yet.
- 2.37 (`Ov002_ScriptBuildBindingPayload`: tagged values, tag 0 a point, handed to the entity bound to operand 0 by
  `Ov002_DriveBinding`): the points' room is the bound entity's, not named by the step; 139 steps in 27 missions, none
  in a moved room's.

## 4. Collision rules that make a room behave as KH2's

See [KH2_MAPS.md](KH2_MAPS.md), "The collision": each cast takes the faces of who casts; a ground of KH2's kind WALL
facing up is a Days ground tagged `slide` (a landing on it held, a body on it pushed down its slope, but a jump
from it still possible: Days's own behaviour, not KH2's `dk::OctCollFile::calcOnPos`); a ledge may be caught only on
KH2's dangle faces (`nocatch` on every other ground: `Ov022_FindClimbTarget` refuses a ground of tag 3).

## 5. Checking a room

1. Run the fit tool with `--png` and look: walls on walls, exits in the map's ways out, markers on its floor.
2. Add the `fit` line to the room's settings (and `pin`s where its walls still miss the map's), install them into the
   HD pack.
3. `KHDAYS_LOG=1`: the session log says `kh2 placements: wd_<code> held; its rooms <n> (x <scale>, <k> pins) moved ...` as the
   world is held, `kh2 collision: wd_<code> #<member> held ...` as the room is, and `kh2 placements: step <g>.<c>
   moved onto its room's map` for the first steps moved; `KHDAYS_TRACE_KH2_PLACES` each step of the table left as it
   is, and why (no fit for its room, the world its mission loads, its room reckoned by the script).
4. In game: walk out through each exit and back; start a mission set in the room (its start, spawners, chests,
   emblems, examine points).
