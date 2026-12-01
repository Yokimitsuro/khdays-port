# KINGDOM HEARTS II's maps in Days's rooms

The port reads a KINGDOM HEARTS II map (`map/<name>.map` of the player's 1.5+2.5 ReMIX) as the game runs and draws
it where a Days room model would be (`port/runtime/rooms/kh2_map.cpp`), read with the format library
(`assets/src/kh2_map.cpp`) -- not converted to another format first. What follows is KH2's own reading of the
files, from the PS3 build (`EBOOT.ELF`, its names), checked on tt08; what the port does not play yet is listed last.

## In the HD pack

`tools/hd/kh2_models.py`'s `MAPS` copies each map, its HD pictures and its area into the mod's `kh2map/`:
`kh2map/<name>.map`, `kh2map/<name>/-<n>.dds`, `kh2map/<name>.ard` (`installer/hd_inputs.txt` lists them). A room
model that a map takes the place of has settings beside the mod's other models,
`graphics/<file>/mdl/<model>.kh2map.txt`:

```
map kh2map/tt08.map   # the map drawn in this model's place, from the mods' root
groups 67             # its groups shown (hexadecimal, bit n group n: the area's BgFlag); all when not said
program 72            # (without `groups`) its groups the BgFlag the area's map program sets (kh2map/<name>.ard)
hide                  # (instead of map) nothing drawn in this model's place: another of the room's models has it
room_frame 0.855548 -0.158 0.3582 -0.0450 0.2865   # (with map) the room left where the game has it, the map drawn
                      # into its frame by this fit (the room's onto the map's) undone
map_frame 1.1 1.1 1.2 0 0 0 0.4 0 -0.3   # (with room_frame) the map put by this frame in its place, in every mode
                      # (scale x y z, yaw pitch roll degrees, place: days::MapFrame; the studio's Map fit saves it)
hide_faces -4.1 31.45 -19.35 4.1 35.1 -18.85 0 0 -1  # the background's triangles wholly in this box (the map's
                      # units), facing within 60 degrees of the direction when one is given, not drawn in this
                      # model's place: taken out as the map loads (room 14's black box's south wall, inside)
group 3 unscrolled    # (with `map`, the map whose group it is) while that map is drawn, this model is left out and
                      # the map's group 3 shown
                      # while the game draws a shape of it not wholly see-through (`unscrolled`: and its texture
                      # matrix moves its picture less than a texel); drawn as the game's when no map is (the same
                      # model in Days's own rooms)
```

A `group` model names the map its group is of (`map`): the link holds for that map alone, another map's group of
the same number being its own (tt02's group 3 holds its effects; linked to the shutter for every map, it was hidden
in room 0 and its effects never started). A `group` model's settings are read when the game first draws it, so its group must be left out of the map's
`groups`: otherwise it shows until the game first draws the model. Being in the game's draw is not enough: Days keeps
a gate's parts in the draw every frame, their own animation showing or hiding them (`Ov002_BuildModelSlot`: a
kind-4 part's animation 0 while its link row enables the gate, 2 otherwise; `Ov002_ConfigureGateFromPeerRow`), so
the group is shown only in a frame the game drew one of the model's shapes at an alpha above 0, read as each shape
is drawn (`kh2_map::shape`: by the end of the draw the texture matrix is no longer the shape's). Twilight Town's shutter (`wd_tt` entry 7: a BMD0 and a BTA0, nothing else) is never hidden: its
BTA0's animations scroll its material `m127`'s texture -- `shutter_open2` (0) held at 0.5, `shutter_dummy` (1),
`shutter_close` (2) at 0, `shutter_open` (3) from 0 to 0.5 over 61 frames -- so open, it shows its picture's clear
half; `unscrolled` reads that from the texture matrix the game left (`khdays_g3d_texture_matrix`). The session log
says each time such a group is shown or hidden.

Twilight Town's room 6 (the Sandlot: room models `wd_tt#21` `tt_08_1`, `#22` `tt_08_2`, `#23` `tt_08_gateopen`,
collision `#24`) is drawn as tt08: Days built the room from it at its own place (`studio/data/kh2_rooms.txt`), so
the map is drawn at KH2's units times 0.01, unturned, in tt_08_1's place; groups 0x67 (the area's 0x6f without
group 3). tt08's group 3 is the barred shutter (x -21.0..-18.0, z -15.9, its frame group 0's), shown while Days
draws its own closed (`#7`, gate 0's kind-4 part; room 6's link row 0 has flags 0005, the gate enabled). The two maps do not line up exactly: Days's shutter, the same doorway,
stands at x -25.2..-21.6, z -19.0: Days built the room 1.169 times the map, and its own places move onto the map by the collision settings' `fit` ([KH2_MAP_ROOMS.md](KH2_MAP_ROOMS.md)). Exit 1 (west,
`gate01`) is closed by its own exit face (a light wall's or thorn's: a gate not enabled, `Ov002_ConfigureGateFromPeerRow`
clears its name's `bEnabled`, and the face blocks); no `col_wall` names it. tt08's doorway there is 1.3 times Days's
fitted (6.43 against 4.92 units along the face), so the fit alone left 1.5 units open past the face's south end. Pins
(2026-11-27) put the face's jambs and the corners beside them on tt08's doorway walls along its line, and hold exit
0's face, the west wall and the floor about them where the fit has them (the room's other places move 0.16 at most);
room 7 (`#27`) takes the same pins.

Room 7 (`wd_tt#25` `tt_08_D_1`, `#26` `tt_08_D_2`, collision `#27`) is the Sandlot again, with both exits off: its
link rows (keys 0 and 1) have flags 0. Its collision's markers are room 6's, at the same places, so it takes room 6's
settings and `fit` (the fit tool measures `#27` within 0.02 units of it). `tt_08_D_2` is `tt_08_2` with a closed
shutter set back in the doorway (`tt08_81` to `tt08_85`, z -21.2), and the doorway is walled off in its collision. The
studio shows no shutter because `#7` is not in room 7's object list. The game still draws one: `Ov002_StepPeerObjectLoading`
runs every link row, and `Ov002_ConfigureGateFromPeerRow` builds gate 0's kind-4 part with animation 2 (closed) and
keeps `col_wall00` on (`Ov002_SetWidgetHidden`'s flag 1 clears the face's 0x4000) when the row's flags turn the gate
off. So the same `#7` link shows tt08's group 3, and its wall blocks. Room 7's collision also has an invisible fence
(six `nohit` walls, x -27.53..-15.22, z -11.35..6.34) that closes off the west pocket with exit `gate01` and its
arrival points. Nothing is drawn there and tt08 has nothing in its place, so the settings `keep` it.

Room 15 (`wd_tt#47` `tt_95_1`, `#48` `tt_95_2`, `#50` `tt_95_3`, collision `#49`) is a boss's floor in the air over
the Sandlot: its collision is one ground at y 15.9 (70 by 65 units) ringed by walls (y 14.6..60); `tt_95_2` draws
Days's sky and hexagon pieces (`tt08_141`, `tt08_142`), `tt_95_3` the town far off. `tt_95_1` is the Sandlot below,
in room 6's own frame (its meshes `tt_08_2`'s to 0.01 units), and tt08 is drawn in its place (no gate here: groups
0x67, the doorway open as `tt_95_1` draws it); the other two are hidden. Unlike rooms 6 and 7 the room is not moved
onto the map: the boss and its attacks keep heights and places of the game's own (moving the collision and the
script's places by the fit left the boss above the floor, the floor's effects above the player, and the boss's body
apart from where it was drawn). So the room stays where the game has it, and the map is drawn into its frame
instead (`room_frame`, room 6's fit undone: the map 1.169 times its size, `begin()`'s position matrix times the fit's
inverse, so its draws, skies, effects, lights and feet all follow).

Room 14 (`wd_tt#42` `tt_08_event1`, `#43` `tt_08_event2`, collision `#44`) is the clock tower's top, where the
characters sit on its lip. It is drawn the same way (`room_frame`, the room untouched), but with a fit of its own,
taken from the drawn lip (`tt_08_event1`'s `tt08_63`), not the collision: Days built the tower 1.2 times tt08's at the
same origin, unturned (the lip's top 37.80 against 31.50, its rim 38.16 against 31.80, its front edge z -20.64
against -17.20, half widths 7.26 and 7.50 against 6.05 and 6.25, back edge -32.16 against -26.80), so `room_frame
0.833333 0 0 0 0` puts tt08's lip on Days's. (Room 6's fit, measured on the ground, would leave it 0.9 units low: Days
did not build the town and its tower at one scale.) `#43` (the town below, trains, bells, sky) is hidden.

Room 13 (`wd_tt#40` `tt_18`, collision `#41`) is a room only the cutscenes use, drawn the same way as tt18 (`kh2_fifth`,
with its area file) over Days's collision, which is left whole. Days built `tt_18` from tt18's room at tt18's own place
and scale: its drawn corners lie on tt18's (a median 0.0005 units apart, 91% within 0.05; the furthest, 0.25, are
details Days simplified: the chandelier, the fireplace's corner, the pictures' rims), so `room_frame 1 0 0 0 0`. tt18
fakes its floor's and ceiling's reflections with copies of the room under y 0 and over y 6 (the map runs from -6 to
12); only the room between them was compared. Its area's programs set BgFlag 0x7d (groups 0 and 2 to 6) or 0x7b
(group 1 for 2): groups 1 and 2 are the centre table's two chairs in two places, both left out (`groups 79`, the
maintainer's choice). tt18 does not glow (world 2 area 18, flags 0x2).

Room 12 (`wd_tt#38` `tt_23`, collision `#39`, one flat ground) is another room only the cutscenes use, drawn the same
way as tt23 (`kh2_first`, with its area file) over Days's collision. Days rebuilt it 1.139 times tt23 and turned it 27
degrees: `room_frame 0.877948 27.0324 -0.0066 0 -0.0025` puts `tt_23`'s drawn corners on tt23's (groups 0, 3 and 5)
a median 0.014 units apart, 97% within 0.2. The turn is the room's: the pod alone is near round and matches at many
turns, but over the whole room every turn outside 27's neighbourhood is at least 0.04; from above, Days's outer wall,
a coarser polygon than tt23's, has its corners on tt23's. Groups 3 and 5 are the pod's two halves closed, group 4 group
3's half opened (the same 1,800 triangles spread out), groups 1 and 2 the door at z 17.2 in two states; the area's
first program, BgFlag 0x2d (groups 0, 2, 3, 5), shows the pod closed and is kept (the maintainer's choice: the closed
pod alone). tt23 does not glow (world 2 area 23, flags 0x0).

Room 0 (`wd_tt#2` `tt_02`, collision `#3`), the Usual Spot, is drawn as tt02 (`kh2_first`'s `map/tt02.map`, its
area `ard/us/tt02.ard`) and collides as it, like room 6. Most of the area's map programs set BgFlag 0x1b (groups 0,
1, 3, 4); group 1 is a piece hanging in the doorway (36 triangles drawn, six collision faces across it at x
4.9..5.55), group 2 another in the same place, shown by one program only. The room's one exit, `gate06`, is a wall the
player presses (no `nohit`), and the fit lands it at x 4.90 across that doorway, between the map's jambs (z -3.3 and
1.5): group 1's faces would stand in front of it, so the collision takes groups 0x19 (group 1 drawn, not colliding).
Days built the room 0.932 times tt02 (`fit 1.072769 -0.141 0.0665 -0.0063 -0.1369`, median 0.18 units). tt02 glows
(its `arif` record, world 2 area 2, flags 0x13). Its 15 PAX elements are all group 3's.

Room 1 (`wd_tt#4` `tt_03`, `#5` `tt_03_gateopen` hidden, collision `#6`), the Back Alley, is drawn and collides as tt03
(`kh2_first`), groups 0x7 (the area's most common BgFlag; 0x1f in four programs) with group 3, tt03's shutter (76
triangles), linked to Days's shutter: here gate 25's kind-4 part (`shutter1` at 6.33, 1.80, -37.26), its `col_wall`
tt03's group 3 wall. One Days shutter model stands for tt08's group 3 in rooms 6 and 7, tt03's in room 1 and tt07's in
room 5: a `group` model may name several maps, each `map` line followed by its `group` line. Days rebuilt this alley 1.2
times tt03, unturned, so not one corner lies on tt03's and no fit of the whole collision holds (`kh2_room_fit.py`'s best
0.8 units off, its search starting from the room's own place). The fit is set by hand (`fit 0.833333 0 4.85 -0.04
11.85`) from the shutter: Days's doorway lies on tt03's group 3 (0.03 and 0.09 units off its line, 1 degree turned), and
checked: the alley's walls on tt03's, gate09 at its passage east, gate08 at its alley north-west, the arrival points on
its floors (0.05 on 0.0, the top's 1.85 on 1.5), nothing of tt03's between each arrival point and its exit. tt03 glows
(area 3, flags 0x10).

Room 2 (`wd_tt#8` `tt_04_1`, `#9` `tt_04_2` -- its sky and far backdrop -- hidden, collision `#10`), Station Heights,
is drawn and collides as tt04 (`kh2_first`), groups 0xfffc0000407: the area's most common BgFlag (13 of `tt04.ard`'s
31 map programs; a program is a u16 id and a u16 size counting its own header, its commands a u16 code, a u16 count of
32-bit words and the words). tt04's group 0 is the room with all its floors and walls; 30-43 its buildings, drawn alone
(no collision); 1, 2, 3 a triangle each; 20, 21 and 62 invisible walls some programs raise for a fight (16 faces about
the middle, 6 longer), left out. Days built the room 1.182 times tt04, in its place (fit 0.846228, -0.107 degrees, the
shift under 0.1: `kh2_room_fit.py`, median 0.247), and bent it with 35 pins where its walls stand a little apart
(docs/KH2_MAP_ROOMS.md). tt04 glows (area 4, flags 0x10). Its exits (10, 11, 12) have thorns and no shutter.

Room 3 (`wd_tt#11` `tt_04_boss_1`, `#12` `tt_04_boss_2` hidden, collision `#13`) is Station Heights for mission 102's
Guardian: its models are room 2's (the same extents, 30 triangles fewer), so it is drawn as tt04 the same way and its
collision made from tt04 with room 2's fit and pins (its walls through them on tt04's: median 0.094, 71% within
0.25). What differs is the fight: three `nohit` walls of Days's own close the plaza (across the north-west passage,
the north-east pocket and the south-west exit's way), kept beside tt04's (`keep nohit`); tt04's own fight walls (groups
20, 21, 62) stand elsewhere and stay out. Days's floor at -12.4 under all of it is left out.

Room 4 (`wd_tt#14` `tt_06_1` -- its sky and backdrop -- hidden, `#15` `tt_06_2`, collision `#16`), Tram Common, is
drawn and collides as tt06 (`kh2_first`), groups 0x557 (the area's most common BgFlag, five programs: 0 the room, 4 the
panel closing the raised north way at z -37, 8 its pieces about the room). Group 5, what stands behind that panel, is
shown only by the one program that leaves group 4 out (closed or open, not both). `kh2_room_fit.py` finds no fit from
the room's own place (0.85 units off): Days built it 1.2 times tt06, unturned, elsewhere. The fit is set by hand from the
lower plaza's divider (Days's x 13.9..27.0 at z 14.75 on tt06's 4.0..15.0 at 12.25) and the floors (-6.5 on -5.5):
`fit 0.833333 0 -7.58 -0.08 -0.04`; the east exit and the raised north exit land on tt06's, every wall of the street,
the plazas and the south bay on tt06's. 39 pins over the walls between -6.5 and 3 (the search's band: room 4's floors
run from -7 to 8.6) bring the median to 0.049. tt06 glows (area 6, flags 0x10). Its exits (2, 3, 4, 5) have thorns, no
shutter.

Room 5 (`wd_tt#17` `tt_07_1` -- its sky and backdrop -- and `#19` `tt_07_gateopen` hidden, `#18` `tt_07_2`, collision
`#20`), the town's largest street, is drawn and collides as tt07 (`kh2_first`), groups 0x3f17: one of `tt07.ard`'s
programs (the commonest, 0x3f0f, has the shutter, 3, in 4's place). Groups 0 and 8 to 13 are the town (in every
program), 4 a stall Days built too (its meshes on the same ground), 1 and 2 a triangle each; left out 5 (inside the
stall, one program), 6 (a triangle drawn, but 358 collision faces: invisible walls KH2's events put up across ground
Days walks), 7 (small pieces on walls, only in the event programs), 15 to 59 (in no program) and the fight walls 61 to
63. Group 3, tt07's shutter (76 triangles), is linked to Days's shutter (gate 14's kind-4 part) and named the room's
`col_wall`. Days built the room 1.2 times tt07, unturned and in place (`kh2_room_fit.py`: `fit 0.833292 -0.006
-0.0023 -0.0320 0.0013`, median 0.18), on every level KH2's: the street at 0, the low south passage at -5, its stairs,
the blocks and roofs to 9 (Days's floors match tt07's within 0.15 on most levels; some roofs and the low passage
stand 0.2 to 0.5 apart, which the places' ground-following takes). 103 pins (the studio's search over the default
band, every level) bring the walls to a median 0.049 (0.072 by the fit alone), 88% within 0.25. A few of Days's
ledges have nothing under them in tt07 (part of a roof at 8.4 that tt07 cuts on a diagonal, a ledge at 4.4 by the
north wall); none of the room's 90 mission places stands there. tt07 closes its own west passage with a wall that
stops the player (surface 0x172) about 2 units behind where gate 13 lands, so the exit is met first. The collision
made from it is 575,172 bytes (3113 walls), 7 times the game's largest; the heaps take it (docs/RUNTIME_MAP.md,
section 19). tt07 glows (area 7, flags 0x10). Its exits (13, 14, 15, 16) have thorns; 14 has the shutter.

Room 8 (`wd_tt#28` `tt_13` -- the forest and its sky in one model --, collision `#29`), the forest, is drawn and
collides as tt13 (`kh2_first`), groups 0xfe1: every one of `tt13.ard`'s six map programs sets it (0 the forest, 5 to 11
its plants, trunks and canopy; all the collision is group 0's). Days built it 1.21 times tt13, turned 0.43 degrees
(`kh2_room_fit.py`: `fit 0.826384 -0.429 0.0671 0.2681 0.0200`, median 0.52: the forest's ragged edge is drawn
simpler in Days, the trunks on tt13's); 45 pins bring the walls to a median 0.21 (0.32 by the fit alone), 55% within
0.25. The ground rises and falls otherwise than Days's (a median 0.4 apart): places keep their height over it.

The exits are tt13's own. Its exit triggers (`tt13.ard`'s spawn points `m_10` and `m_11`: boxes about x -28.5, z 13 and
x 12.5, z -22, 13 wide across the north path) lie on its invisible walls (surface 0x172, x -28.5 across z 10..15 and z
-22 across x 7.5..18.5), and the settings name those walls `gate17` and `gate18` (`name`): pressing one takes the exit
(`Ov022_TrackWallPress`: a wall whose record has tag 1), a gate turned off blocks (`Ov002_ConfigureGateFromPeerRow`).
Days's own gate faces are then not kept: by the fit its north path ran 7 units past tt13's wall into ground KH2 never
lets the player reach, its exit 17 face over only 0.6 of tt13's opening. Days's walls that open (`col_wall`) are kept
where the fit puts them. Exit 18's arrival points stand in Days's formation about tt13's own entrance points (`m_00`,
x 11.5..13.5, z -18.5..-19.5), mission 151's box as far behind them as in Days, the barricade (`#30`
`tt_13_barricade`, gate 18's part, the game's own model) as far from the gate's middle as in Days (`place`). Mission
113's box, where tt13 has a tree Days lacks, is put where the maintainer chose. The arrival points stood up to 0.34
over the forest's coarse sloping collision in Days; on the map they stand on the floor (KH2_MAP_ROOMS.md, "Pins and
heights"). Tt Leaf's spawner (mission 107) lies inside a trunk in
both. tt13 glows (area 13, flags 0x10). Its exits (17, 18) have thorns; 18 has the barricade.

Room 9 (`wd_tt#31` `tt_14` -- the mansion's forecourt and its sky --, `#32` `tt_14_close`, collision `#33`) is drawn
and collides as hb32 (`kh2_fifth`; the maintainer's choice over tt14, whose floor Days's lies on), groups
0x600000000ffffc03 (all three of `hb32.ard`'s map programs; the area file is in `kh2_fourth`, which the HD tool does
not read, so `kh2_models.py`'s `AREALESS` leaves it out and the settings name the groups). hb32 is a cutscene map:
its collision (34 KB) is the forecourt alone, a flat floor from the fence to the path's narrows, the fence's gate shut
by an invisible wall; the courtyard behind has none, and Days's room is that forecourt too, its north wall the fence
and `tt_14_close` the fence's closed gate (hidden: hb32 draws its own, closed). Days's forecourt is 23 wide and 29
deep, hb32's 28 and 17, so it is fitted by hand (the landmarks' least-squares similarity, scale 0.754, and ten pins:
the fence's corners and middle, the side walls' and the funnel's bends, the exit's ends). The exit is hb32's own,
its group 62 wall across the narrows (surface 0x972) named `gate19` (`wall 62 gate19`). Mission 151's Dire Plants
(five on a circle 11 wide about three) are kept as one cluster, shrunk by 0.55 (`grow`, KH2_MAP_ROOMS.md) and put
2.5 from the fence and 2.0 from the arrival points. No similarity takes a room so differently shaped, so the cutscene
frame leaves hb32's walls up to 3.76 inside Days's at the fence's west end and by the exit; the characters in its
cutscenes stand mid-room. hb32 glows (world 4 area 32, flags 0x10).

Room 11 (`wd_tt#36` `tt_37`, collision `#37`) is drawn and collides as tt37 (`kh2_fifth`, with its area file; all four
of `tt37.ard`'s map programs set group 0 alone, `groups 1`). Days built it from tt37 at tt37's own size, 13.9 further
south and 5.1 lower: `kh2_room_fit.py`, which starts from no shift and searches 1.5 units about each point, found a
wrong match (median 0.78 off); started from the exits' match (scale 1.08, shift (0, 5, -14)) the same ICP gives scale
0.999 and a median 0.20, and 60 pins take that to 0.044. Its four exits lead where Days's do (tt36 south to room 10,
tt03 west to room 1, tt08 north to room 6, tt07 east to room 5). tt37's exit triggers (`tt37.ard` `m_10` to `m_13`)
each stand on an invisible wall (surface 0x172) 2.5 to 4.7 past Days's gate on the map; those walls are named Days's
gates (`name`, as room 8's) and each exit's arrival points moved with it, so they land on tt37's own entrances
(`m_00`) but the south's, 2.3 nearer the room. Its cutscene frame leaves no shared wall more than 0.30 inside Days's.
tt37 glows (world 2 area 37, flags 0x10). In `03system.bin`'s `arif`, two u32s (a version, 1, and the worlds, 19)
come before the worlds' (count, offset) pairs, the offsets from the entry's start.

Days's room 11 has three shutters of its own, closed panels in its room model `tt_37` (shapes `tt_37_39`, material
`3702d`, and `tt_37_43`, `3702h`; Days's z -4.2, 17.9 and 24.1), drawn only (no collision of their own, no animation:
the member holds no BTA0, BMA0 or BVA0) and standing on Days's walls where tt37 has a passage north, a sloping passage
and a doorway. A map's model settings keep such shapes with `keep <shape>` (a prefix ending in `*`): `models.cpp`
finds their lists in the game's model (`decode_model_geometry`: a mesh's name and list place) and sends each as the
game's, its matrix multiplied first by the room's move (`kh2_map::kept_shape_move`: the fit, shifted so the shape's
middle lands where the pinned move puts it; the current matrix C times B m B^-1 C, B the room model's at the draw's
start), in gameplay only (a cutscene or a map in a room's frame draws them where the game has them). Their walls are
kept with `keep walls` (docs/KH2_MAP_ROOMS.md), so the shutters are shut. Mission 102's grilles (`koushi`, `mo/mo` 57
to 60, actor pieces) are the game's pieces and already moved onto the map. Each gate's parts (the world's gate models,
entry 1: a u32 key, then five 0x1c-byte parts; 255 the gate's own, 45 its thorns) are `place`d with their exit onto
tt37's exit wall, as its arrival points are: moved by the fit alone they stood where Days's gate was, 2.5 to 4.7 short
of the wall that stops, and the thorns were walked through.

Room 10 (`wd_tt#34` `tt_36`, collision `#35`) is drawn and collides as tt36 (`kh2_fifth`, with its area file). Days
built it from tt36's main room and its winding south-east passage at tt36's size, 12.6 units east and 8.8 lower
(`kh2_room_fit.py`'s ICP started there: scale 1.005, turn -0.75 degrees, median 0.44), leaving out tt36's long north
passage. Its one exit (`gate20`) leads north to room 11 (tt37). tt36's exit wall to tt37 (surface 0x172, z -19.2, its
trigger `m_11`) is named `gate20`, 6.06 past Days's gate on the map, and the arrival points and gate parts are
`place`d with it, as room 11's. tt36's second exit, south-east to tt10 (`m_10`, an invisible wall at z 22.3), is a
dead end in Days: Days closes that arch with a shutter in its room model (`tt_36`'s shape `04_22`, material `3600w`).
tt36's own shutter (group 1: a drawn panel and 16 faces, shown by four of `tt36.ard`'s nine map programs) closes its
north arch instead, the way Days leaves. So the maps' settings (model's and collision's) move it with
`move_group <group> <from x y z> <to x y z> <turn degrees>` (the room's units: `days::GroupMove`, turned about y
around `from`, as `fit`'s turn, then `from` put at `to`): `kh2_map.cpp` moves the packets of that group's draw
entries (each packet is listed by one entry) and their boxes once as the map is read, `kh2_collision.cpp` the
group's ID_ and CH_ faces as they are taken. Room 10's shutter is turned half round to face the passage and set in
the south-east arch's middle on its floor (x 18.0, y 4.0) at the z the fit puts Days's shutter (21.77): the two
arches are near the same size (5.1 and 5.8 wide; 6.4 and 7.0 high), so the panel (6.1 wide, 6.9 high) fills it.
Groups 0 and 1 are shown; group 20 (four invisible walls one program raises) is left out. Room 10's cutscenes (65
characters standing in them) name its collision member as their stage, `2:35`, not its model: drawn by the fit alone
the characters floated 0.17 over tt36's floor and the passage's corner stood 1.65 inside Days's room, a character
Days stands behind it drawn in the opening. Its cutscene frame (scale 0.9934, turn -0.09, the pinned move's middle)
leaves no shared wall more than 0.32 inside Days's, and its y (8.65) the floor at every one's feet (a median 0.05
under Days's floor). tt36 glows (world 2 area 36, flags 0x10).

## On and off

The settings' Enhancements > KH2 maps (`[enhancements] kh2_maps`, off by default) turns the maps on or off. They
are always off in a multiplayer session (`khdays_net_in_session`): a copy without the maps would stand, collide and
find its places in another room's shape than the others. The map's draw, its collision and the room's places moved
onto it have to change together, and the collision is part of the world's archive that the ROM image is made with
(`core/rom.cpp`, `rooms/added.cpp`). So a world archive whose rooms a map changes is made twice, with and without
the maps (`khdays_rooms_merge`'s `kh2_maps`), and both are padded to one size so the FAT stays as it is. Which one
is served is chosen when the game starts reading it (`khdays_kh2_maps_wanted`), and that choice is latched
(`rooms/kh2_maps_switch.c`, `khdays_kh2_maps_live`) for the draw (`kh2_map::claims`) and the places
(`kh2_placements` `room_fit`). The collision follows by itself: without the maps, no loaded collision matches a
made room. A change therefore applies from the next area. Multiplayer is off for now; maps shared by every copy of
a room are for later.

Enhancements > KH2 scaled maps (experimental) (`[enhancements] kh2_scaled_maps`, off by default) chooses how a map
stands in its room. On, the map keeps KH2's scale and the room is moved onto it: its fit, pins, `place` and `grow`
lines move every place the game puts there, and the room record's heights move with it (docs/KH2_MAP_ROOMS.md). Off
(framed), the map is put in Days's room instead, by the room's frame -- its collision settings' `map_frame <sx> <sy>
<sz> <yaw> <pitch> <roll> <x> <y> <z>` (`days::MapFrame`: each axis scaled, turned about z, x then y, moved; the
room's units and degrees), else its `cutscene_frame` undone (the frame cutscenes already drew it by), else its fit
undone. The map is drawn by that frame (`kh2_map.cpp` begin: its pieces and its own effects with it, as they are
drawn through the map's matrix), its lights and the feet's rays find the map through `room_world` (the map's place,
frame and all), and its collision (ID_ and CH_, its shown groups, `move_group`, `drop`, `name`d walls) is built
moved by the frame over Days's own collision, which stays as it is: Days's exits, `col_wall`s and markers where Days
has them. The room's places keep Days's floor plan; each one's height over Days's ground is put over the map's ground
under it (a `RoomMove` with no fit and no pins but both rooms' grounds: `RoomMove::grounded`), because one frame
cannot put every level at Days's height (tt07's upper level stands 0.56 under Days's, its lower 0.6 over: its
arrival points would stand under the floor). The room record's heights do not move. The world's archive is made
three times for this (scaled, framed and without the maps: `khdays_rooms_merge`'s `kh2_maps` 1, 2, 0), one layout,
and the choice latched with the rest (`khdays_kh2_maps_scaled`).

With the frames of 2026-11-30 (each room's cutscene frame), a check of every place every mission puts in rooms 0 to
11 (a scratch tool on the studio's `collect_room_places`) found the map's floor within 0.05 of Days's at the median
in every room but room 8 (tt13's forest: 0.3, its ground Days's own shape nowhere) and room 2 (0.14 under), Days's
exits reachable from their arrival points (the walls crossing them: room 9's `gate19` fence, room 6's shutter
`col_wall`, room 4's wall of surface 0x22, which stops enemies alone), and one place off every map floor: mission
153's start in room 6, 1.1 past tt08's floor (to fit by hand: the studio's Map fit).

## The map's parts

A map is a BAR. Entries by type (`kEntry...` in `kh2_map.h`):

| Type | Name (tt08) | What |
| --- | --- | --- |
| 0x04, 0x07 | `MAP`, `SK0`, `BOB` | a model and its textures: the background, the skies, the pieces |
| 0x05 | `tt_0` | the background's draw octree (`DOCT`, below) |
| 0x06 | `ID_t` | where characters walk (`COCT`: `dk::Octree::s_collTree`) |
| 0x0b | `CH_t` | what the camera stops at (`s_cameraTree`) |
| 0x0e | `tt_0` | the map's colours (`dk::MapColor`, below) |
| 0x0f | `COL_` | which light colour lights what stands there (`s_colorTree`, below) |
| 0x12 | `tt_0` | the map's own effects (a PAX) |
| 0x13 | `WA_t` | another collision |
| 0x15 | `out` | where each piece stands |
| 0x1e | `BOB` | a piece's motions |
| 0x0a | `rada` | the room's top view |

## Drawing the background

The background model (kind 2) is a list of packets, one texture each: 16-byte rows from its header's +0x20 (its
header at +0x90 of the entry; u16 +0x10 their count), each the packet's DMA offset (+0), texture (u16 +4), draw slot
(u16 +6, `kn::ModelBG::setDisplayFlag`), transparency (+0xa) and UV option (+0xc). The draw octree (`DOCT` version
2, `dk::OctDrawFile`) has nodes of 48 bytes (eight children, a box at +0x10, the run of draw entries they hold at
+0x28 and +0x2a) and draw entries of 28 bytes (+0 shown, +1 group, +2 floor level, a box at +4); the model's group
table (u16 +0x16 the count, as many as the entries; u32 +0x18 the table: per entry an offset to the packets'
indices, ending at a negative one) gives each entry its packets. tt08: 1,093 nodes, 894 entries listing its 1,666
packets once each, 17,791 triangles. The boxes are in KH2's world axes (a model vertex's x, -y, -z): all of tt08's
corners lie in their entries' boxes so.

Each frame KH2 walks the tree (`dk::OctDrawFile::drawTree`): a node's box past the view leaves out everything under
it, an entry is drawn when its group is shown and its box is in view, and the model draws the packets of the entries
listed (`kn::ModelObj::draw`). The port draws the same entries -- each entry's box tested against the view's sides
(`khdays_g3d_mod_cull_sides`), then each triangle -- as its own polygons in the game's 3D list, the room model's
material and matrices taken (its alpha, polygon ID and fog bit; the room's place, the camera, the projection), with
the polygons it leaves out counted (`khdays_g3d_mod_skip`) so that the pictures between game frames pair the rest.
A packet's picture is its texture's HD picture (`-<n>.dds`, numbered through the map's texture containers in BAR
order); its UVs over the texture's used region; a scrolling packet's texture moved by its UVSC speed each game frame.

### The two passes

KH2 draws a model's packets in two passes, each in packet order (`kn::ModelBG::drawCommon`, its `alpha` argument):
a packet whose row's u32 +8 is 0x10000 or more (u16 +0xa not 0 in the PC files) in the alpha pass, the rest in the
opaque pass. The pass's GS state (`kn::VU1Draw::getGsALPHA`, `getGsTEST`):

| | Blend (ALPHA) | Alpha test (TEST) | Depth |
| --- | --- | --- | --- |
| opaque | 0x2a: none | 0x5010d: As greater than 16 (of 128) | GEQUAL, written |
| alpha | 0x44: (Cs - Cd) As + Cd; 0x48 added (row +0xc bit 6), 0x42 taken away (bit 7) | 0x5001d: greater than 1 | GEQUAL |

As is the texel's alpha times the vertex's (0x80 one). Row +0xc's bit 0 leaves a packet out of the shadow map's
draw and its bits 1-5 are its UV scroll (`ANM_UVSCROLL` index + 1); row +6's bit 0 is its specular. tt08: 41 of the
background's 1,666 packets are of the alpha pass, mostly opaque pictures faded by their vertices' alpha (0 to
0x80), two added; three pictures of the opaque pass (2, 45, 56) are three quarters texels of alpha 33 to 127, kept
whole by the test. The sky SK0's packets 0-3 are of the alpha pass (1 added), 0 lying on 6.

The port draws the opaque pass as its own polygons, solid, each picture's texels kept or dropped as the test would
(a texel times the packet's vertex alpha over 16 of 128), and the alpha pass after everything opaque as KH2 effect
triangles (`khdays_g3d_effect_polygon`: the GS's blend, in the order sent, keyed for the pictures between game
frames; `KHDAYS_G3D_EFFECT_WORLD`: before Days's translucent polygons, as KH2 draws a map's alpha pass before its
characters and effects -- drawn after them until 2026-11-27, a map's faded pieces showed over the prizes, effects and
Possessors in front of them; its depth not written, so one of those behind a faded piece shows over it), a little
nearer than they are so that one on an opaque surface shows as KH2's GEQUAL shows it. The game
draws with the Z buffer (`main.c`'s SwapBuffers 1 each frame), where the port lays all of a mod's polygons past its
far plane at one depth: the map's depth past 0.999 is pressed, in its order, under 0.9998.

### The skies

KH2 draws a sky with its own camera (`dk::OctDrawFile::drawSkyObject`, the camera at +576), its opaque pass and
then its alpha pass depth-tested as the background's (the same TEST; the depth written, `dk::GS_DEF_ZBUF`'s ZMSK 0
in `kn::vu1draw_default_env`), and then clears the Z buffer
(`kn::VU1Draw::flush`: sky 0, clear, sky 1, clear, then the scene), so a sky's packets hide one another by their
distance and everything else is drawn over them. tt08's SK0 is shells at very different distances: a box about
3.4M units out (packets 6, 7 and 9, 0 lying on 6), clouds to 3M (2), a band at 65k (3), a disc beneath (8) and two
pieces at 40-55k (4, 5); no order of packets draws it right. A sky stays where the map is: `dk::Map::create` makes
each at the origin, unturned, scale 1 (`dk::Sky::Sky`), and `dk::OctDrawFile::drawSkyObject` draws it by that and the
scene's camera. Not every sky is only a dome: tt13's SK0 also holds a ground running out from 363 units and four cards
47 to 94 units out, low over its exits, and drawn around the camera (as the port did before 2026-11-27) they moved with
it, leaving the floor open past the north exit. `kn::g_SkyViewScale` (1, but 0.01 in tt14, set by `dk::Area::start`)
goes with the sky's draw parameters to the vector unit and is not applied. The port draws the skies placed as the
background is, as `KHDAYS_G3D_SKY_DISTANCE` polygons and effect triangles (`gfx/g3d.h`): each pixel's depth the
log of its distance in the depth behind the mod skies' layers, tested less or equal, so the sky hides itself by
distance and lies behind everything. A second sky is tested against the first rather than drawn over it as KH2's
sky 1 is (tt08 has one).

## Alpha, scrolling and glow

The PC's HD pictures hold full-range alpha: in tt08 every opaque picture is 255 throughout, DXT5 and
uncompressed alike, not the PS2's 0x80. The port takes a texel's alpha as it is before the passes' rules above. It
had doubled it, after the PS3 build's `Axa::GX::GXDevice::setTextureAlphaDoubleEnable` (for PS2-range pictures).
That made the half-transparent pictures far thicker: 37% of the clouds' texels (SK0's -134) went solid. A packet's UV scroll (`kn::UVScrollWork::play`: its speed
added to an accumulator each tick, `getUValueF`: `(acc * cw / tw) >> 16 & 0xfff` over 4096 of the whole texture)
moves the texture's used region once each 2^28 of it, a KH2 tick (60 a second). KH2 draws its background in its
vertex colours, the room material's lighting not taken, modulated (the picture times the vertex colour over 0x80): the
port drops the room material's colour mode (a toon or highlight room's would take Days's toon table). tt08 has no
vertex colour over 0x80. The map is drawn opaque whatever the room material's alpha: it is the whole room, and the
model it stands in for may fade on its own (tt08's stands in for Days's sky, `tt_08_1`, whose material fades in over
about 60 game frames as the room is entered). The material is the room model's own, taken at its first shape in that
draw (`models.cpp`; until 2026-11-29 the shape count was not reset for a map's draw, and the map took the material
the last mod model drawn before it left, fading with Roxas as the camera neared him).

**Glow.** An area glows when its `arif` record (`03system.bin`) has bit 4 (`YS::AREAINFO::IsGlow`); the map's
settings say so with `glow` (tt08's record: 0x10). Each HD picture has a glare in its record of the remaster's
package (the second word after its name: low 29 bits its image's place in the original file, bits 29-30 its glare;
`Axa::AxaEntryTex::_ImageSearchEntry`), kept by `installer/collection_archive.py` in `assets.txt` beside the pictures
(`-<n>.dds <word>`) and copied to `kh2map/<name>/assets.txt`. Drawing a packet (`kn::send_BG_KICK`), glare 2 marks
all its pixels, glare 3 its texels whose HD alpha is over 0x80 (drawn again into the stencil alone, alpha test
GREATER 0x80, the alpha not doubled). Whatever the glare, a triangle with a corner's vertex alpha over 0x80 is marked
too: the PC build sorts a packet's triangles into four vertex buffers by that and by culling (`kn::mergeVB`, strip
vertex and the two before it), and `kn::checkPolygonData` marks buffers 2 and 3 (stencil REPLACE 1) as it draws them.
The skies are drawn the same way: tt08's sky glows by its three opaque packets of vertex alpha 0xff (152 of its 374
triangles; the sun among them), its background by two (22 triangles). `dk::Glow::update` (PS3 HD build, its
`GXDevice` calls; `dk::Glow::init`'s rects hold the same numbers) then:

- copies the marked pixels into render target 1 (cleared to 0; stencil EQUAL 1) and draws that a quarter the size,
  `DRAW_WIDTH_3D / 4` by `DRAW_HEIGHT_3D / 4`. `DRAW_WIDTH_3D` is the render buffer's width in pixels
  (`Axa::MyApp::onResize`: `AppInterface` +0xc, the buffer; +4 is the window), not the GS's 512. The sprite's UV starts
  at 0 and its XY half a pixel in (`drawSPRT_NOHOSEI` adds 8/16 to XY only), and every texture is read bilinearly
  (`RSXDeviceImpl::flushContext`: filter 0x02062000; `GSDevice::setTEX1` does nothing), so each texel is the average
  of the four source pixels at 4i - 1 and 4i.
- blurs it by six rounds, each across and then down, ping-ponging targets 1 and 2. Each step is a plain copy, then
  the source drawn again over it at ALPHA 0x4000000064 (FIX 0x40: half and half). That second sprite starts at XY
  offset `x` (the length along the axis unchanged) and reads UVs from `u0` to the length plus `u1`. The table
  (`x`, `u0`, `u1`) is (1, 0, -1), (-1, 1, 0), (2, 0, -2), (-2, 2, 0), (0, 0, -3), (0, 3, 0), times 16 and times half
  the MagicScale (x times its x, the UVs times its y), truncated to 1/16 of a pixel. Down uses the same numbers, its
  `x` scaled by the x scale too. So rounds 1 to 4 move by about 2|x| GS pixels and stretch a little, and rounds 5
  and 6 only stretch, by 0 at one edge up to 3 at the other. The MagicScale is the GS's 512 x 416 fitted to the
  buffer's height (`setSafeScale`, kind 0: x = height x 4/3 / 512, y = height / 416), times `SAFE_SCALE` (0.93 in
  the PS3 build's data) times `EVENT_ZOOM` (1).
- adds target 1 over the frame (0x8000000068: Cs + Cd), its UV from half a texel to the quarter's size across the
  whole frame. The `drawSPRT` correction (`_adjustSPRT`) is not followed; it differs by under a texel.

The port does the same on its own 3D (`lay_glow`): a quarter of the colour's size, the same table and scales, with
`SAFE_SCALE` taken as 0.93 (the PC build's value is not checked). Edge texels clamp; KH2's read past the quarter of
target 1 into what the copy left there. The port marks such
polygons (`KHDAYS_G3D_GLOW` for a glare-2 picture's or a bright triangle's, skies too, `KHDAYS_G3D_GLOW_TEXELS`: a
glare-3 picture registered with alpha 255 on the texels over 0x80 and 254 on its other solid ones; flag bits 21 and 22,
a shadow sprite's receiver bits otherwise), keeps the mark in bit 30 of the 3D's colour (both renderers: each polygon
drawn sets it to its own, so a HUD piece, a character or a Days effect over a glowing pixel is not taken into the glow;
KH2's effects leave it, as KH2 draws them before its glow: `ryj::EFFECT::DrawTask` 60001, `dk::Glow::Task` 65000,
`dk::Camera::createSingleCameraTask`, its HUD after) and runs
`glow3d.hlsl` after the 3D (`gpu_raster3d.c` `lay_glow`) when the frame's `kh2_glow` is set. Days's HUD pieces drawn
in 3D (the heart counter) are drawn after it, as KH2 draws its HUD: the list drawn in two (`glow_phase`), its world
and the glow, then its HUD polygons over them by `raster3d.hlsl` resuming from the targets (FXAA on the world alone). tt08: its three lamp
pictures (-2, -45, -56) glare 3, 155 glare 1, two 0.

### Specular

A chain whose row has u16 +6 bit 0 is the PS2's reflection: its packets' VU header has a fifth row (count, address)
naming one normal per strip vertex (UNPACK V3-32, STMASK 0xc0c0c0c0, unit vectors in the model's space), and
`kn::ModelBG::drawCommon` (built from the PS2's source) sends the model's specular matrix in tag 0x324 when its header's
+0xc bit 1 says it has one. The PC build keeps the data and drops the draw: `kn::createVBSubSub` takes the bit only into
a packet's sort key, `kn::mergeVB` checks the normals' tags and steps past them, nothing gives the background a matrix
(`kn::DrawParam::specialMatrix` is set by the shadows alone) and no handler reads tag 0x324. Characters keep it
(`kn::ModelObj::draw`: for a model whose raw data has bit 2 and no matrix given, the view of `kn::getCamera(1)` (its
place, aim, up and roll) times the object's world, sent by `kn::ModelSKL::drawNormal` in tag 0x338 with a row before it:
the picture's used region's half size and centre, `(x1 - x0 + 1) x 2048 / width` and `(x0 x 4096 + that) / width`). So
the picture's place is the region's centre plus half its size times the view-space normal's x and y: a sphere map of the
region. The port (`kh2_map.cpp` `Sender::place`) gives a specular packet's corners that place each frame, the normal
turned by the background's model view (`position`), KH2's view y down (the room's up); the packet draws as it is
otherwise (its pass, its blend). Assumed, not read (the VU1 microcode is not in the database): the region's x with the
normal's x and its y with the normal's y downward, no other scale. tt08: chain 92 alone, picture 22, the clock tower's
glass's second layer, alpha pass added (row +0xc bit 6), 16 triangles.

## The pieces

A map's pieces (BOB: object models, kind 3, their bones and groups as a character's, `kn::ModelObj`) stand where
the placement table (`out`, 0x68-byte rows: `kh2::read_placements`) puts them, each row a piece, its place, turn
and scale in KH2's world axes and the motion of the piece's motion BAR it plays. The port (`load_pieces` in
`kh2_map.cpp`) reads each piece's skeleton (`kh2::read_model_skeleton`) and motions (`kh2::Motion`, after the
0x90 bytes KH2 keeps, empty entries skipped) and plays each row's with the motion player the KH2 enemies use
(`kh2::MotionPlayer`, `kn::MotionPrototype0`), in KH2's ticks (60 a second of the game's time:
`khdays_link_frame_seconds`), looping from the motion's loop point; a row with no motion stands at rest, one with
none at y 1,000,000 waits for an event (left out, as `kh2_room` leaves it). A row's place is (x, -y, -z), its turn
(x, -y, -z) about x, then y, then z, its scale as stored, all times 0.01 into the room; a row of a negative scale
(tt08's second car) has its triangles turned over to keep their front. Its groups are translucent (attribute bit 1)
or added (bit 27) as an object's (`kn::ModelSKLRAWAttribute`). Drawn after the background, the opaque with it and
the translucent after its alpha pass. A row (0x68 bytes, `dk::ObjEntry::create`, `dk::BgObj::BgObj`): +36 its piece, +40 its group (made while
shown), +44 its motion, +48 where it starts (`dk::Motion::start` at twice it), +52 its flags (1 a spot, 2 lit by the
colour collision's colour under its place, taken once as it is made). tt08: piece 0 (626 triangles) in two rows, the train leaving the station
(13,750 ticks), pieces 1-3 on one 2,968-tick loop below. Not yet: a row's group (`dk::ObjEntry::show`), the
see-through of a piece between the camera and the player.

## The collision

KH2 reads a map's `ID_` for bodies and feet by each face's attribute word (`dk::OctCollFile::selectPolygon` with
`setSelectMask`): a body's test (`collisionSphere`: mask 0xf, value 4, inverted) every face but a step's (kind 4); feet
(`dk::Octree::intersectLineIk`) only faces of the `ik` bit (0x200); a ledge hung from (`getDanglePoint`, `colldangle.cpp`) only `dangle` (0x400). A
face's group is its run's (the 20-byte run table at the COCT header's +32: first and end face +12 and +14, shown
+16, group +17; `dk::OctCollFile::setVisibleGroup`). A room's collision is made again from the map's
(`port/runtime/rooms/kh2_collision.cpp`) as the game reads its world's archive (`added.cpp`'s merge):
`graphics/mi/wd/wd_<code>#<member>/collision.kh2map.txt` names the member, the map, its groups and the group whose
faces take a name of the room's records:

```
map kh2map/tt08.map   # the map whose ID_ (and CH_) it is made from
groups 67             # its groups whose faces are kept (hexadecimal; all when not said)
wall 3 col_wall       # group 3's faces kept whatever `groups` says, named the room's col_wall
keep nohit -27.6 -11.4 -15.2 6.4   # the game's faces naming `nohit` wholly in that box (x0 z0 x1 z1, the room's own
                                   # units) kept beside the map's, moved by `fit`: what the map lacks
name gate18 7.4 -22.05 18.6 -21.95 # the map's faces wholly in that box (the map's, the room's units) named so and
                                   # stopping everyone, as a `wall` group's: the map's own exit wall made Days's gate
fit 0.855548 -0.158 0.3582 -0.0450 0.2865   # the room's frame onto the map's (KH2_MAP_ROOMS.md)
pin 4.93 -9.00 8.339 4.602         # where the fit misses: a room point and its place on the map (KH2_MAP_ROOMS.md,
                                   # "Pins and heights")
```

The room keeps Days's form, since Days reads its exits, gates, `sea`/`slide` tags, `col_wall` and markers from the
faces' slots and records; but each face is one of KH2's (`kh2::days_collision_material(f, true)`, `kh2_room.cpp`: left
out when it stops no one -- feet's alone, a ledge's alone -- or is a step; else a ground, wall or ceiling by its facing,
`nohit` a wall that stops characters but not attacks, `slide` a ground of kind wall; a wall within 60 degrees of
upright stops from both sides), joined with a coplanar neighbour only when both stop the same ones
(`CollisionSource::keys`), and a ground's material byte (face +0x83, slot 3) is its KH2 ground kind. The faces are
built over the game's room (`days::build_collision`, `assets/src/days_collision_build.cpp`): its header, markers and
records kept, its exits and walls that open that no new face takes kept where Days has them.

**Who each cast takes.** Days's faces stop everyone alike (its casts filter only the moving objects, by `exclude` and
`flags`); KH2's are chosen per test. Every room query of Days goes through three casts (`Collision_RunRayCast` the
grounds, `Collision_RunSphereCast` the walls, `Collision_CastNearest` the ceilings) and the enemies' wall push-out
(`Ov107_QuerySphereContacts`), so those four (`prepare.py` HOOKS) first turn the room's faces on and off for who casts
(`khdays_kh2_collision_cast`: face flag 0x4000, which the walkers skip; only when the caster changes): KH2's bit 0x10
for a party member or a scene's actor (`Mover_Step`, `Ov022_ActorUpdate`), 0x80 for an attack's part
(`Ov022_CastMove`), 0x20 outside any scope (the enemies' own casts, the field's placements), and for the camera
(`Ov002_ResolveCameraAgainstCollision`, the KH2 camera's `cast_map`) the map's `CH_` alone. The scopes are a wrapper
of the routine's name around it, renamed (`kh2_cast_scope`); the port's own casts say theirs (the KH2 enemies' shell:
an attack's or a body's; the feet's floor ray: the player's). A face the game turns on and off itself (a gate's, a
`col_wall`'s, the original's) is never touched. A room's blob is known by its counts and each list's first corner
(`Print`), so the same room loaded again is found again. Secondary motion (`days_environment.cpp`, read on its own
thread) asks `khdays_kh2_collision_face_stops` instead of the flag. Flying enemies (KH2's 0x40) are not told from the
others: they take the enemies' faces.

tt08 into room 6's #24: of ID_'s 368 faces and CH_'s 147, 198 walls stop attacks alone (the visible planters, the
bushes' tops: attacks only, no body stands on them), 76 walls stop characters alone, 55 everyone, 29 floors (24 stone,
5 ground 0), the six steps (0x284: attacks and feet) left out; its shutter's wall (group 3) named `col_wall`, the wall
Days turns on and off with gate 0 (`Ov002_ConfigureGateFromPeerRow`); the exits `gate00`, `gate01` and the markers
`pent00_*`, `pent01_*` Days's, moved onto the map by `fit` (KH2_MAP_ROOMS.md). Feet: the KH2 models' IKAdjust
(`models.cpp`'s floor ray) casts into the map's own `ik` faces of the groups shown (`kh2_map::ik_ray`, as
`dk::Octree::intersectLineIk`).

**The body.** In a room made from a KH2 map, the game's movers (the player, party members, a guest's replay, a field
piece's knockback, a scene's actor) and its enemies meet the map's faces as KH2's characters do
(`port/runtime/rooms/kh2_body.cpp`, read from the PS3 build): the game's own rooms keep Days's code untouched.
- The body (`YS::OBJ::set_clsn`): the first record of type 0 or 4 of the model's collision (`.mdlx` BAR entry 0x17:
  a 64-byte header, then 20-byte records: +0 group, +4 type, +5 shape, +6 bone, +8 x y z, +0xE Hofs, +0x10 Radius,
  +0x12 Height, s16) is one sphere of `Radius`, its centre `Hofs` above the feet. P_EX110 (and P_EX100): type 4,
  Radius 90, Height 90, Hofs 115 -- in the port 0.90 and 1.15 (a KH2 unit is 0.01): the sphere's bottom 0.25 above
  the feet, which is what lets a body land on a slope up to about 38 degrees (cos < 90 / 115 the sphere meets the
  face before the feet do and pushes the body off it: why a bigger player collision makes KH2's own player slide off
  stairs). It is taken for every character mover: the player (owner radius +0x148 0xd00) and party members (0x900),
  Days's own ring for one (`Mover_ResolveFloor`: a radius past 0xd00 is a bigger piece's). Type other than 0 sets
  `CollisionParam::InStatus` bits 29-30 to 1 (`set_clsn`), the capsule mode. A larger piece and an enemy (a Days
  enemy's sphere, a KH2 enemy's too) keep their own sphere, centred its radius above the feet, without the capsule:
  floors stay in its pass, as Days's sphere contacts keep an enemy out of them (`Ov107_QuerySphereContacts_2`), but one
  of kind FLOOR facing up lifts it straight up, as Days lifts one onto its floor ray's ground
  (`Ov107_AiState_ResolveContacts`), so it does not slide down a slope -- the port's choice, as no body record says.
  (Left to the ground ray alone, KH2's mode 2, a Shadow sliding flat along the station's steps went into them: the
  ray starts at the centre, which the ramp rose over.)
- The walls (`dk::OctCollFile::collisionSphere`, `collideWithWorld`): the move swept in steps of at most the radius;
  each step, up to five passes, every face the body meets from its front (0 <= n.c - d <= r, its foot inside it)
  pushes the centre out to r + 0.008 KH2 units along its normal, in 3D; then the edges of those it overlaps past
  their corners. Every face but a step's, floors and ceilings too, falling or not: walls block a fall, a ceiling a
  jump. Ten hits on the ground give the step up; a path that ends through a face undoes the move. In mode 1 a face not
  of kind FLOOR first meets the capsule's second sphere, as low as `collideWithWorld` puts it: in the air Hofs less
  half the Height below the centre (0.45 above the feet), on the ground the radius below (0.25 above), at an edge
  (in the air only) Hofs less 1.02 Heights; its push moves the body, it is not counted as a hit.
- The ground (`collisionDown`, `calcOnPos`): a ray down at the feet from the centre (and the move's drop, at most 1.0
  for the player) above them to three centres below, the first face facing up. In the air the body lands only when
  moving down and its feet reach the face's plane -- on a face of KH2's kind WALL it stays in the air, and the wall
  pass takes it down the slope; on the ground it follows a face no lower than Hofs - Height - 0.01 (0.24) below the
  move, whatever its kind. No slope limit: what is stood on is the face's kind and facing. On the ground the move
  is laid along the floor, its length kept (`YS::OBJ::calc_land_movement`). Landing ends a slide (mover flag 0x80,
  the slide at +0x20, which `Mover_Step` moves the mover by instead of its walk), as `Mover_ResolveFloor` does on
  landing: a slide Days's own floor pass began (its result kept for an object it met) otherwise went on for good, the
  player gliding over the floor until an attack's state reset it (room 11, 2026-11-29).
- The hooks (`prepare.py`): `Mover_Step` hands the move it made (walk, push, slide) to `khdays_kh2_mover_step`, which
  first runs Days's `Actor_ResolveMove` with only the game's own faces on (`KHDAYS_KH2_CAST_GAME`: a gate's, the
  shutter's `col_wall`; objects) so an exit's press works as before, then integrates the fall as `Mover_Step` does
  and resolves it, writing what the game reads: the place, the floor flag 4 and resting speed 0x80000000, the floor's
  hit record (+0x48, the face of the room's blob), its point (+0xe0) and +0xec 2, flag 2 on a wall, 8 under a
  ceiling (upward speed stopped). An enemy's `Ov107_AiState_IntegrateVelocity` hands its tick's move to
  `khdays_kh2_enemy_step` (its +0xfc clipped, its contacts +0x114 ... +0x180 and +0x17a bits written; a landing on a
  ground of kind WALL is a landing: a Days enemy has no slide, and after a fall waits for +0x17a or +0x17c bit 0,
  `Ov115_AiDecelUntilAnimEnd`; before 2026-11-27 one landing there was held in the air for good). Its sphere,
  lifted straight up out of a slope, rests with its feet over the face's plane: landed when its centre is a radius
  from the plane (before, only feet on the plane landed: on tt06's slope a falling enemy was held for good); its
  `Ov107_AiState_ResolveContacts` runs with the game's own faces alone, then `khdays_kh2_enemy_contacts` pushes it out
  of KH2's (the walls unless +0x60 bit 4, the floors unless +0 bit 0x100, as Days's two sphere passes) and writes its
  ground (+0x13c, +0x140, +0x124, a sunk one lifted onto it, +0x17c bit 0 on it: any ground, as Days's ray). As
  `Mover_ResolveFloor` would, the step tells the models' feet of the mover under gravity
  (`khdays_models_actor_ground`): KH2's IKAdjust follows only movers heard of lately (before it the feet stood off
  in these rooms).
  The KH2 walls it meets go into the mover's two wall blocks (+0x198, +0x240: the actor's `collWallA`/`collWallB`, a
  hit record with the model +0, the face +4, the contact point +0x98 and +0xa4 2), those the game's own pass left
  free (cleared before it): a swing's wall hit (`Ov022_MayActOnHit`'s wall case, a face within about 47 degrees of
  the facing) and the wall press (`Ov022_TrackWallPress`) read them; Days's own sweep, KH2's faces off, wrote none.
- Faces carry KH2's kind WALL (key bit 0x800), kind FLOOR (0x2000) and `nohit_floor` (0x100000: the body's pass
  skips it, key 0x1000); the
  room's grounds of kind WALL carry no Days `slide` tag (the studio's import still gives it).
- `KHDAYS_TRACE_KH2_BODY` says, every 15th move, a mover's place, its move as asked and as resolved, its ground and
  contacts, and any move undone or landing not taken (with the sphere it used).
- Days's objects (a field piece's collision: `tt_box`; an enemy's own, a shadow glob's, moved with it by
  `Ov107_AiState_ResolveContacts`) are met as the game meets them: after KH2's resolve the step runs Days's own
  `Mover_ResolveFloor` with the room's faces as the player's (its speed and fall as `Mover_Step` gives it), and keeps
  what it did where it met an object (`+0xec` 1 within 0.25 over it; 2 with the object in the floor's hit record,
  `+0x50`, when landed from higher) at or above KH2's ground: stood on, carried on a platform,
  or pushed off a sliding one (`IsField1cEqualData42910`: not grounded, the face's flattened normal into the mover's
  slide); else the mover is put back as it was. Before 2026-11-27 their floors were never met (no standing on a box,
  no glob pushing the player out). Objects hang in the room's quad tree (a node's +8 list); a cast whose direction is
  a unit (`CollCastParams` +0xc, the state's +0 bit 1) skips them (`Coll_WalkVerticalTreeForHit`), so the pass's ring
  of unit rays must find the room's own floor before its last ray (not a unit) meets the object: run with the game's
  faces alone (KH2's off), it met none. A shadow glob is not one: it is an enemy (a body sphere, radius 1.12 in
  Twilight Town's room 1, hovering), linked into no room's tree, so the map's collision never stops a player at it;
  gliding into one pushes the player out and jumping into one does not, taken as the original game's own behaviour
  (the maintainer's judgement, 2026-11-27). `Actor_ResolveGround` (a rise into an object's underside) is not run.
- Not done: KH2's moving objects (`ObjOcc`),
  the ride drop (30 on a moving object), flying enemies told from others (KH2's 0x40: they take the enemies' faces).

Before this (2026-11-25) the room's grounds of kind WALL carried Days's `slide` (6): its landing held
(`Ov022_StepJumpState` mode 3), the jump button still starting a new jump, a grounded body pushed along the flattened
normal (`Ov022_ApplySurfaceReactions`), nothing on a flat one; and three tries at KH2's landing alone on top of Days's
own collision failed (a wall copy with a push; walls alone, which Days's falls never meet: its rays cast at grounds,
its walls' sweep across x and z alone, `Coll_TestSweptSphereFace`'s `DOT_XZ`; a port fall test). Days's ground
rays (`Mover_ResolveFloor`: five, in a ring 0.56 round the body from 0.7 up, the highest kept) stepped a body up such
a steep ground into a sign's box. A ledge is caught in KH2 only on faces of the `dangle` bit
(0x400; `dk::OctCollFile::getDanglePoint`, `colldangle.cpp`: their nearest edge, any kind); tt08 has none. Days's climb
(`Ov022_FindClimbTarget`) takes any wall with a ground above it unless that ground's slots 1-2 name a record of tag 3
(`nocatch`), so every ground of the room not a dangle face nor touching one is `nocatch`.

The room's own exits, markers and walls that open move with the map by the settings' `fit`, and so does everything
else the game places in the room: [KH2_MAP_ROOMS.md](KH2_MAP_ROOMS.md).

**Footsteps.** KH2's footstep sound is `1000 x the character's set + 16 x ground + the step` (`YS::OBJ::footstep`), the
ground the face beneath's first byte (`CollPolygon::m_ground`, `getOnPolygonInfo`'s OnGround; none for 0). Its kinds
(`dk::DbgGround::getGroundName`): 0 NULL, 1 STONE, 2 STONE_SP, 3 DIRT, 4 DIRT_SP, 5 SAND, 6 SAND_SP, 7 WOOD, 8 BOARD,
9 CREAKWOOD, 10 LAWN, 11 GRASS, 12 DRYGRASS, 13 WATER, 14 DEEPWATER, 15 SNOW, 16 METAL, 17 IRONWIRE, 18 CARPET, 19
CLOTH, 20 SOFA, 21 ROOF, 22 ROOF_SP, 23 ELECTRIC. Days's ground material byte runs 0-14 too and reads as the same list
(assumed from: Twilight Town's room 6 all 1 and its footsteps `FIELD_ROX_FS_STONE`; kind 13 the one Days's enemies
treat apart, `Ov259_MapHeldItemKindToAnim`, `Ov299_ProjectileFlightTick`), so the KH2 kind goes in as it is; one past
14 is Days's nearest ground's. Seen in game (headless): Roxas's steps on tt08's floors `FIELD_ROX_FS_STONE`.

## The map's effects

KH2 starts the map's own PAX (type 0x12) with it (`dk::Map::create`): each group shown starts every element of
that group (`ryj::PAX::start_group(group, 1, 2, ...)`), as `dk::Map::setVisibleGroup` does for one shown later. An
element's record (`ryj::PAX::ELEM`, 80 bytes): No +0, Id +2, Group +4, FadeoutFrame +5, BoneId +6, Category +8 (64
bits), Flag +0x10, StartWait +0x14, SeNo +0x18, Translate +0x1c, Rotate +0x28, Scale +0x34. The port plays them
(`kh2_map.cpp`, with the KH2 effects' player, `kh2_fx_play.h`, the PAX's HD pages numbered after the map's models'
pictures in `kh2map/<name>/`) where their records put them (KH2's world axes the room's, as a piece's), stops a
group's when it is hidden. An element's world is its record's turned into the room's axes (F x M, F turning y
and z the other way): the element's own space stays KH2's, as the effects' camera takes it (`weapon_camera`), so smoke
rises (F x M x F had tt08's chimney smoke upside down). Ground effects: `YS::OBJ::footprint(action)` starts the element whose Category holds
`ground_table[ground]` (the floor's ground kind, its face record's first byte: 0 and 2 none) and bit 32 + the action,
at the stepping foot (`ryj::PAX::search_id`). tt08: elements 0 and 1 of group 0 played; its footprint element
(category bits 0 and 63) is never reached (its floors are ground 1, bit 1), so none is played; the port does not
play footprints yet.

## Groups

A map has up to 64 groups (`dk::Map::setVisibleGroup`): a group's bit turns on its draw entries, its point lights,
its pieces (`dk::ObjEntry::show`) and the map PAX's elements of that group (`ryj::PAX::start_group`), and the
collision's faces (`dk::OctCollFile::setVisibleGroup`). The area's script sets them as it starts
(`YS::AREADATA::SETINDEX::parse_code`: code 1 `BgFlag`, a 64-bit mask, two words; codes 26 and 27 turn listed groups on
and off), and events and scripts change them as the game goes (`sa::EVENT::set_bin_bg_grupe`, `trap_bg_show`,
`gb::MAPHIDE`, `YS::UNIT_GROUP::activate`, `YS::BARRIER::AllOn`). An area's `map` entry (0x0d) is a list of programs
(u16 id, u16 size, then commands, each u16 code, u16 size, its words): tt08's program 0x72 sets BgFlag 0x6f (groups
0-3, 5, 6), program 0x1d 0x27. tt08's groups: 0 the room (779 entries), 5 and 6 (50 and 60 entries over the whole
map), 3 the barred shutter (one entry, 78 triangles, x -21.0..-18.0, z -15.9 in the room), 1, 2, 4 and 62 one triangle each at the same place.

## The colours and the fog

The map's colours (type 0x0e, 88 bytes, `dk::MapColor::setup`): +0 the background colour, +4 sixteen light colours
(RGBA, 0x80 one), +0x44 the fog (`dk::Fog`: colour, near, far, min, max). KH2 draws no fog when min is 0, max 255
and the colour 0x80 grey. tt08: fog ac 92 6a from 0 to 30000, between 190 and 255; light colours 0-3 set.

KH2 turns the fog on with the map (`dk::MapColor::setFog`): `kn::VU1Draw::setFogRange` makes F = 255 (far - z) /
(far - near) of a vertex's view depth z, `setFogLimiter` keeps it between min and max, and the GS gives each pixel
F / 255 of its colour and the rest the fog colour's before it blends; `kn::DrawParam::setPacket` sets the fog bit
on every draw while it is on (the sky too: its depth is past `far`, so it takes max fog), a draw with its own fixed
value aside (DrawParam flag 2), and `ryj::EFFECT` takes the same fog. The port draws the map's polygons, its skies,
its pieces and its alpha pass with `KHDAYS_G3D_KH2_FOG` (`khdays_g3d_mod_kh2_fog`) and gives the frame the fog
(`khdays_kh2_map_fog`, the frame package's `kh2_fog`): both 3D shaders fog such a pixel by its own distance (w)
before it blends, in place of the room's DS fog (the map's polygons drop the room material's fog bit while KH2's is
on). The frame's fog is the whole world's, as KH2 fogs its characters and effects too: every polygon but the HUD's, a
sky's, a sequence's, a marker's, a screen distortion's and the screen layer's. The screen layer is what the game draws
through an orthographic projection (`MTX_OrthoW`), flagged `KHDAYS_G3D_ORTHOGRAPHIC` as it is sent: the field's
panel (`Ov002_SceneStepPanel`'s `Camera_CommitMatricesEx`: the counters, the markers, `ba/ef/mi_&`'s widget) and the
room change's wipe (`Ov002_ResetViewToDefault`, `Ov002_UpdateSceneFrame`). Fogged, the wipe's quad was grey inside its
black bands and the panel's 3D took the room's fog colour (fixed 2026-12-01).

What a character standing somewhere is lit with (`dk::Octree::getOnPolygonInfo`, from `YS::OBJ::move_at_bg`, into
the object's `OnPolygonInfo::OnColor`): the colour collision's face beneath it (`selectDownAllPolygon`,
`getOnPolygon` in `s_colorTree`), its record's first byte naming a light colour (0-15; the second its floor level),
colour 0 when none is; then `dk::PointLight::getColor` adds the point lights near it. (`getColorInfo` casts a line
the same way for effects, `ryj::PAX::MANAGER::set_bg_color`.) The port (`kh2_map::light`, from `models.cpp`'s draw
begin) finds each model's place in the map from its matrices and the map's, both taken into the world by how their
draw was flushed (`draw_to_world`, as `models.cpp`'s `draw_space`: an enemy's FlushP leaves camera and base in the
projection, so its position matrix alone is no place; read as one, the place moved with the camera and the tint
snapped as it crossed a colour face), casts down from half a metre over its
feet into `COL_` (the faces' first two bytes: `CollisionFace::color`, `level`) and tints the draw by that colour's
RGB over 0x80 (`khdays_g3d_set_tint`, with a boss's lights): Days's characters, the mods' and the KH2 enemies alike.
The screen layer (above) takes no tint: its matrices are the panel's, so the place read from them was no place in
the room, and the colour face found under it could tint a panel's word wholly brown.
tt08: 46 colour faces near the station (colour 1 a shade, 64 5b 58; 2 and 3 near colour 0), everywhere else colour 0
(90 7b 6f: the sunset's warmth). Not yet: the point lights, and what the colours' alpha (3f, 28, 3c) does.

## Not drawn yet

The point lights, the texture animations (TEXA: none in tt08), the footprints (tt08's is never reached), and the
area's script and events turning groups (the groups are the settings' `groups`, `group`).

- **A piece see-through between the camera and the player**: not in KH2's pieces. `dk::BgObj`'s flags are SPOT,
  COLOR ON, MIRROR, MOTION, MODEL LOD and PARTS LOD (`bgobj.cpp`'s strings); a spot piece sorts at the player's height
  within its box (`dk::BgObj::draw`), and the map's wall tree (`WA_t`, `selectOcclusionFrustum`) culls effects behind
  walls. Stealth (`kn::ModelObj::setStealth`) is a script's on an object (`trap_obj_set_stealth`).
