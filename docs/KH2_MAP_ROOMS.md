# A Days room drawn as a KH2 map: fitting the room's own places

Days built many of its rooms from KINGDOM HEARTS II's maps (`studio/data/kh2_rooms.txt`), but larger or a little
moved: Twilight Town's room 6 (the Sandlot, `wd_tt` #21 `tt_08_1`, collision #24) is tt08 1.2 times larger.
When the port draws the KH2 map in the room's place at its own size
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
or larger (Twilight Town's room 1: 1.2 times tt03, no corner on the map's). Such a room is fitted from its drawn model.

Measure the drawn room before the collision. Days's collision walls stand inside its drawn ones by differing amounts
(0.2 to 0.65 in Twilight Town's room 1 and Beast's Castle's room 7), so a fit on them comes out bent where the rooms are
not. Pair the upright edges of the two drawn models from above: room 1's corners then gave one scale (1.2) and a shift in
round numbers (-5, 0, -15), which is how Days's makers placed it, where the collision had asked for 18 pins.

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
fit as the exits are; `map_frame <sx> <sy> <sz> <yaw> <pitch> <roll> <x> <y> <z>` puts the map in Days's room while the
port's KH2 scaled maps are off (docs/KH2_MAPS.md, "On and off"; the studio's Map fit writes it), its cutscene frame
undone when not given; `move_group <group> <from x y z> <to x y z> <turn>` moves one of the map's groups, its faces here
and its drawing in the model's settings (the same line in both: room 10's tt36 shutter, docs/KH2_MAPS.md); `keep
walls <box>` keeps the game's walls naming nothing (room 11's under Days's shutters, where
tt37 has openings), `keep grounds` and `keep ceilings` its grounds and ceilings so, and a `keep` line ending `shift <x>
<y> <z>` shifts its faces on the map after the move (a gate behind the map's wall; that gate's own copy then not kept:
Beast's Castle's room 2, docs/KH2_MAPS.md); `stretch <at x> <by>`, the same line as the model's settings, stretches
the map's faces as it draws them (`days::MapStretch`). Days's own pass still runs for kept faces, so they stop everyone as in Days. A map whose own exit is a wall where Days's gate is not names that wall the gate with `name
<name> <x0> <z0> <x1> <z1>` (the map's faces wholly in that box of the map, the room's units, named so and stopping
everyone as a `wall` group's): Days's gate faces are then not kept (room 8's exits, docs/KH2_MAPS.md). With `camera_passes` after the box the camera
goes through it, as in KH2, to the map's own wall for it behind (CH_'s): such a face is off in the camera's scope alone.
`move_part <box> <by x y z>` moves the map's walls wholly in that box (the map's, the room's units): a tree's, where the
model's settings move its drawing (room 8). KH2's walls for bodies and for the camera run on from one thing to the next,
so a part's cannot always go with it: `drop ... bodies` (after the heights) leaves out what stops those in a box, not
what stops attacks alone, and `fence <y0> <y1> <x> <z> <x> <z> ...` puts invisible walls of KH2's kind along a line.
`hole <x|z> <box> [<name>]` cuts an opening in the map's walls, the piece cut out that gate's wall when named
(Beast's Castle's room 0's secret passage).

A room played over a map rather than on it (Twilight Town's room 15, a boss's floor in the air) is not fitted at all:
its collision settings are left out and the map is drawn into the room's frame (`room_frame` in the map's model
settings, docs/KH2_MAPS.md). A boss and its attacks keep places and heights of the game's own that no fit reaches.
Such a map is placed by hand with a `map_frame` line in the same model settings (the studio's Map fit writes it after
`room_frame`), which puts the map in place of `room_frame` whether KH2 scaled maps are on or off: the room is never
moved, so there is only the one frame.

### Pins and heights

One similarity is exact only where Days kept the map's proportions. Where a room was rebuilt by hand, things land inside
it but off their places (check the drawn room first, step 1: room 1's pins were only its collision's). Pins bend the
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
it + 0.25, else the nearest above), scaled by the fit's scale, added to the map's ground under its new place (of the
map's grounds the one nearest where the fit puts the room's, then the top of any lying on it within 0.25: the same
floor of several). So a thing standing on a slope steeper in one game than the other stands on the map's slope. A point
more than 2 over the room's ground (`kHangs`) hangs rather than stands: a shadow glob on a wall, a flier, an emblem in
the air. It keeps the fit's height (Days's own in a room with `map_frame`), as the walls about it do, whatever the floor
under it, unless that is under 2 by the fit's scale over the map's ground, which it is then raised to. The 2 is a
choice: of every mission's places in the rooms made from KH2's maps (1,665, 2026-12-04), those whose floor the map has
more than 0.35 higher or lower are all under 1.5 up (room `bb` 21's gate parts, 0.6 to 0.9 up, would be under the map's
floor at Days's height). The rule moved 54, at most 0.34. A shadow glob sticks to the face nearest it within 1.125 (a
face 1.125 straight up first) and faces away from it (`Ov294_TickEnemyAi`), so its height must be the wall's. With no
room ground under the point, or no map ground within 4
units of the expected one (a pit, a roof), the fit's height is kept. Every moved room gets this, pinned or not. A
height given alone (a lift's top and bottom, 8.3) rises with its step's point. An arrival point (`pentKK_i`) stands no
higher than 0.06 over the floor (`kArrivalHeight`, `transform_collision`): Days sets each exit's level at 0.05 or 0.06,
standing on a level floor (rooms 3 and 7), but over coarse sloping collision up to 0.34 in the air (room 8's forest;
room 5's exit 15 0.18, room 0's 0.10, room 4's 0.09), where the player appeared in the air
(`Ov002_ResolveNamedPlacement` takes the marker's height as it is).

A place no rule puts right is put by hand: the collision settings' `place <x> <y> <z> <map x> <map y> <map z>` takes a
place read exactly at that point of the room (within 0.002: a step's 20.12 point) exactly to that point of the map,
in every mission, and the studio's editor back (`RoomMove::set_places`). Room 5 has one, mission 160's chest 3, put on
its roof's clear part where the maintainer chose: tt07 has pipes where it stood. Mission 106's two shadow globs had one each
until 2026-12-04, when tt07's own walls and floor there were put on Days's instead (docs/KH2_MAPS.md, room 5).

A place's lengths (radii, spreads, a spawner's layout) grow by the floor plan's own scale at its point
(`RoomMove::scale_at`, the root of its Jacobian's determinant), which a room squeezed one way and widened the other
by its pins leaves too large for the room's depth. `grow <x> <y> <z> <factor>` gives a step read exactly at
that point its own factor (`RoomMove::length_scale`; the port's `kh2_placements.cpp`, the studio's Room places, which
lays a spawner's enemies about its moved point by those lengths as the game does). No room needs it now: room 9, whose
Dire Plants' circle took 0.55, is as deep as Days's since 2026-12-04.

A wall of the map across a way the room keeps open is left out of the room's collision by `drop <x0> <z0> <x1> <z1>
[<y0> <y1>]`: the map's faces whose corners all lie in that box of the map (the room's units), between the heights when
they are said, are not taken, neither ID_'s nor the camera's CH_'s (the port's `kh2_collision.cpp`; the studio leaves them out of its map too,
`drop_kh2_faces`). Beast's Castle's ballroom leaves bb04's invisible ceiling out with it (docs/KH2_MAPS.md); Twilight
Town's room 8 dropped tt13's invisible wall at its north exit and walked past where KH2 ends; that wall is its exit 18
now (`name`).

How the pins are found (the studio's Room places, "Find pins", or `khdays-studio --room-pins <world> <room> find`; studio/core/rooms/kh2_room_move.h): over a 2-unit grid
of the room's floor, the room's walls within 4 units (after the fit and the pins so far) aligned to the map's by
translation (2D, point to line, pairs within 1.2). A spot became a pin only where the alignment held in both
directions, its walls lay within 0.08 of the map's, it agreed (0.3) with its neighbours, it bent the floor no more
than 1.3 (the ratio of the plan's stretch across its two axes, over the whole floor) and it made the walls match
better overall; then each pin corrected by the same rules, in rounds. A wall Days built differently from the map
(room 1's upper alley, narrower) matches nothing and gets no pin. With fewer than three pins the plan cannot bend (one
pin shifts the whole room by its miss), so the search first anchors the floor's four corners where the fit puts them:
in a room the fit puts right as a whole (room 2), each pin then bends the plan about itself alone. The walls compared
lie from a unit under the room's lowest floor to three over its highest (PinSearch::heights, else given): a room on
several levels has its walls compared on each; a tall one is slow (room 4, -7 to 8.6), so a band can be given. Room 6's fit was not improved by any pin: it keeps
the fit alone.

Checked per room for every point the missions put there (steps, chests, emblems): on the map's ground, its height
over the ground as the room's, and its distance to the nearest wall against the room's own (room 1's chests, pinned, 1.44 to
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
- **The room's heights** (the room record's +0x10, `Ov002_GetSlotGround`; +0xc, `Ov002_GetPeerRecordValue`; +8,
  `Ov002_GetSlotFloor`; all hooked to `khdays_kh2_room_height`): `Ov022_ActorUpdate` puts a player down to 2.0 under
  the first whenever one stands at or over that, `Ov002_ResolveCameraAgainstCollision` keeps the camera under the
  second, and `Ov022_SelectForcedState` kills a player (party members too) who stays under the third, so all three
  move up and down with the room by its fit (the room's own in a cutscene). Nothing else in the game reads them;
  enemies, prizes and pieces keep no height of the room's. Unmoved, room 10's 9.0s held the player at 7.0,
  two under tt36's floor once the room stood 8.8 higher (it fell out of the map), and the camera under the floor
  (2026-11-30).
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
  areas loads one room; the start is moved by that room's fit (`StepFrame::marker`). Moved by room 1's until 2026-11-29:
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
  2026-11-26). 2.8 was taken as the local player's frame until 2026-11-27; that frame had no fit when the step ran,
  so tasks stayed where Days had them (mission 101's on tt06's slope met only at its far right).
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

So a cutscene keeps every place of its own, and the KH2 map is drawn in the room's frame while it runs: in
`kh2_map.cpp`'s `begin`, a map without its own `room_frame` is drawn by its room's cutscene frame undone
(`kh2_collision::cutscene_frame`: the collision settings' `cutscene_frame <scale> <turn degrees> <x> <y> <z>` of the
room made from that map, else its fit; rooms sharing a map share it). A map is not bent as the pins bend the room's
places, so the fit alone draws a map's walls inside Days's room where the pins correct it (tt03 up to 0.91 units, tt06
0.97): the camera, placed in Days's room, goes behind them. Each moved room's `cutscene_frame` was chosen (2026-11-27, a
scratch tool) so that no wall both rooms have is drawn inside Days's -- a Days wall point's match on the map by the
room's pinned move, its inside the side Days's floor is on (a wall's winding front, the same in every room where the
floor tells: 161 to 0) -- at the least enlargement: the worst left 0.16 (tt02: drawn by its exact `map_frame` since 2026-12-04), 0.18 (tt03: the same), 0.25 (tt04, rooms 2 and 3
together: by their exact `map_frame` too), 0.59 (tt06: the same), 0.55 (tt07: the same), 0.30 (tt08, rooms 6 and 7: the same), 1.13 (tt13, room 8: by its exact `map_frame` too), 0.30 (tt37, room 11) and 0.32 (tt36, room 10: both by their exact `map_frame` now) units inside, where the two rooms' shapes differ more than one scale, turn and place can take; most walls stand
0.07 to 0.47 outside. Its y puts the map's floor at or just under Days's, where the cutscene's characters stand (the
fit's drew tt03's 0.02, tt08's 0.04 above: the feet sank). The
feet are those of Twilight Town's own events (`ev/EV_TT.p2`): another world's events name their own world's members. A
cutscene's stage is the world archive's member its 1.0 names (`2:<member>`, the step's text read from the running
script's data: the machine's +0x124 depth, its entries from +4, 0x48 bytes each, +0xc the script's start), served the
game's own while the cutscene runs (`rom.cpp`); F12 says the camera as the game last committed it (`data_020475ac` the
eye, `b8` the up, `c4` the target). A cutscene is the event whose script machine loaded the stage
(`khdays_kh2_cutscene`: its root `data_ov023_0208a784[1]`, the machine at +0x4b88); an event that loads no stage (a
dialog in the field) leaves the map where gameplay has it; the cutscene is forgotten as its event ends. Its stage reads
the game's own collisions. Its 1.0 loads the group in its handler: `ParseSlotQuantityId` makes an archive handle of
`2:<member>` (the world archive kept in world slot 2), `Entity_LoadAndAttach` -> `Archive_LoadFile` reads that member
from the card at its own place and waits for it (the port's reads are synchronous: `CARDi_ReadRomSyncCore`'s hook). A
world's archive is kept twice, with KH2's maps' collisions and without (`rom.cpp`), and every read between the stage's
1.0 and the next step met (`khdays_kh2_stage_loading`) is served the game's own: the stage's member, nothing else (the
field's rooms loaded during a cutscene keep KH2's). Choosing at a read from the archive's start (tried first) missed the
stage, read at its member's place, and gave the field's own load the game's collisions when it came during a cutscene.
The two keep one layout (`added.cpp`): each replaced collision member takes the larger of its two collisions' room in
both, the other padded (an LZ stream ends at its own size), so every other member stands at the same place in both. A
world model is named by its member's place (`khdays_origin_of_ram` gives `wd_tt@<place>`, `names.cpp` `file_data` finds
the member starting there, `kh2_map::claims` reads its settings by that name); with two layouts a cutscene's room
models, read from the other, were met at places the KH2 one does not have, not claimed, and drawn as Days's rooms (until
2026-11-27). The log says whether the two keep one layout when a world's archive is prepared. The stage held is then no
room of ours: Days's casts, spots, markers and falls work as Days's, under the map drawn in the room's frame.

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
