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
                      # model's place: taken out as the map loads, for every shot (The World That Never Was's room 0's chairs);
                      # `... tex <n> ...`: those textures' alone
scene_rise 1.081 -1.631                        # drawn that much higher while a cutscene has the room model at that height
shot_rise z 10 -5 -39 21 8 -20.5 -2.5 0        # ... while its camera is in the box (the room's units): by the first at the
                                               # axis's low end, the second at its high end, evenly between
hide_shot -3.9 0 26.2 -2.9 0.8 26.9 -4.25 -0.05 24.9 -2.6 7.8 26.6 tex 7 8   # while a cutscene's camera is in the first
                      # box, the background's triangles wholly in the second (of those textures, when named) not drawn:
                      # a wall a scene's camera stands behind, Days having none there (Beast's Castle's room 1);
                      # the second box in the map's units before any stretch, 31 lines at most
keep tumeato2 shift -0.03 0 0.3   # (with map or hide) the game's shape of that name (a prefix ending in *) still
                      # drawn with the map, where the game has it; `shift` (the room's units) moves it out
                      # of the map's surface it would be inside of (Beast's Castle's room 4: its column's claw marks)
keep tt_37_43         # where the game has it, the map standing in the room's frame (Twilight Town's room 11: shutter
                      # panels in the map's openings)
keep bb_08a_4 box 13.8 8.2 -0.65 22.2 9.6 0.1   # only that shape's triangles wholly in the box (x0 y0 z0 x1 y1 z1,
                      # the room model's units at rest): a part of a larger shape (rooms 2 and 3's door lip)
keep bb_06_43 shift 0 0.03 0 dark 0.18 0.265   # only the dark of that shape's picture, solid at the first
                      # brightness (0 to 1) and gone at the second: a mark painted with the game's floor about it
keep bb_08a_4 box 13.8 8.2 -0.65 22.2 9.6 0.1 tex 19 tint 0.9 0.875 0.86   # drawn by the map, as its own triangles
                      # are: the map's texture 19 (GS info) in place of the shape's own picture, by the shape's own places
                      # on it, and (`tint`) the shape's vertex colours times these (rooms 2 and 3's door lip)
keep a tex 16 snap 0.03   # (`snap <d>`, 0 to 0.5) its picture places within d of a whole picture put on it:
                      # Days insets a block's edges by a texel of its 64-texel picture, which on the map's larger
                      # picture cuts its rim off (Olympus Coliseum's platforms)
stretch -16.5 -5.39   # (`stretch [x|z] <at> <by>`, x when not said; several apply in order, each on the map as the
                      # lines before it left it) the map's corners past x -16.5 on the shift's side
                      # (west here) moved 5.39 along x, the faces
                      # across drawn out, their pictures carried on where they tile (the same line in the collision's
                      # settings; its effects and pieces move too): one part of a map made wider (Beast's Castle's rooms 2 and 3)
stretch z 17 6.66 over 7.94   # (`over <length>`) drawn out evenly over that much past the line, not opened at it: sides that
                      # bend keep their shape (Twilight Town's room 9's forecourt)
                      # (`... drawn` at the end: the faces' pictures drawn out with them, never carried on; an `over`
                      # moves every corner, which slid a carried one: the Coliseum's columns; `stretch_scale` always is)
                      # (`stretch y <at> <by>`: the corners above (or below) a height moved, a room built taller: the
                      # Coliseum's room 2; `stretch_whole` parts do not follow it, nor `stretch_even`)
stretch_tile 2 6 0:s  # the map's textures (GS infos) whose pictures tile (`:s` or `:t`: along that way alone, a page
                      # of strips): carried on across a stretch's line and
                      # repeated, not drawn out (else a packet's picture is carried on only where its places already
                      # run past one picture: a part of a page of several stays itself, drawn out; `24:none`: drawn
                      # out though it tiles, a dark whose pieces each have it at a size of their own)
stretch_still -9.1 -0.1 -13 9.1 12.1 11.6 tex 4 5 9 12 14:t   # the triangles wholly in the box of those pictures,
                      # which tile (`:s` or `:t`: along that way alone, a strip of a page): moved and drawn out with the
                      # rest, their picture left at its own size and place in the room, so that it meets the next one's
                      # everywhere (a carried-on one does not where the neighbour moved whole); drawing only (room 9)
                      # (`... like <x> <y> <z>` before `tex`: every triangle in the box of those textures laid as the
                      # one holding that point is, a floor whose faces each lay its tile a little differently: the
                      # Coliseum's room 2's west strip; of those holding it seen along their planes, the one whose
                      # plane passes nearest it, so a wall's point never takes a corner's return face or a ledge)
stretch_hold y -1.55 -0.5 -8.05 1.55 4.55 -4.45 tex 2 4   # (`stretch_hold <x|y|z> <box> [tex ...]`) the triangles
                      # wholly in the box left by that axis's lines (moved by the others): a doorway kept at the map's
                      # height while the wall rises over it (the Coliseum's room 2); drawing only
stretch_light -9 -1 -9 9 7 9 tex 2 3 4   # the triangles in the box lit anew where the stretches put them (their
                      # vertex colours), from the map's own light drawn out with the room, cut on a 0.375 grid for it:
                      # copied and laid pieces do not repeat their source's light (the Coliseum's room 2's walls);
                      # (`... mirror <x|y|z> <at>` before `tex`: lit as their mirror image across that place, the map's
                      # units, is: one half of a wall as the other; the first line whose box holds a triangle lights it)
stretch_repeat 4.35 2.5 13.0 5.05 3.7 17.0 0.4   # a part (triangles wholly in the box) cut at a line it crosses, its
                      # far side moved and the gap filled with copies of the slice before the line, each about the
                      # period wide (a railing's balusters); `... <period> x` (or y or z): at that axis's lines alone,
                      # drawn out across the others (a ceiling's bays along a hall, its vault across; a brick wall made
                      # taller); `... y at <place>`: cut there by that axis's lines, not at their own places (the
                      # rows under a wall's decoration); a part ending less than a period before the line has its
                      # slice drawn out to the period; `... at <place> from <place>`: the copies of the slice ending at
                      # `from`, not at the line, put at `at` (plain rows from under a decoration, which stays where it
                      # is); then `tex <n> ...`: the box's triangles of those textures alone
stretch_even z -18.1 13.29 -4.1 18.1 17 4.1 tex 0 2 3   # a part drawn out evenly along x or z between the box's ends
                      # (where the lines take them), its picture with it, drawing only: a vault, whose panels, beams and
                      # ribs meet between their corners and come apart when a line bends them at different places
stretch_whole -17.75 16.17 0.17 -15.25 24.01 2.83   # a part wholly in the box (the map's units) moved whole, as far as
                      # the box's middle (a chandelier on the line: half the stretch); the same line in the collision's
                      # (`... at <x> <z>`: following that point, not the box's middle)
                      # (`... tex <n> ...`, drawing only: the box's triangles of those textures alone, furniture against
                      # a wall without the wall or floor behind it)
                      # (drawing only: the faces for feet and for light colours, which have no texture, do not follow it)
                      # (`stretch_whole group <n>`: the map's group n, its collision faces too, by its own middle)
                      # (`... faces`: those faces alone, nothing drawn: a door's on the floor, whose box holds the floor's
                      # own triangles too)
                      # (`... tex <n> ... each`, drawing only: each piece of joined triangles by its own middle: a
                      # forest's cards)
                      # (`... each about <x> <z> [<x> <z> ...]`: each piece by the one of those stems it is of, the
                      # nearest it slopes away from: trees whose foliage is loose cards, each with its trunk)
stretch_scale z 1.2774 -0.05   # the map scaled along an axis about a place, in order among the stretches
                      # (the map's pieces sized by it too, about their feet: the Coliseum's statues' legs)
stretch_warp z x 25.97 27 0 -2.6 -2.6 -2.07 0.77 8.28 8.28 y -1 13.01   # after the stretches: each corner's z
                      # remapped through the knots (from to ...) where its x is 25.97..27, fading to none `falloff`
                      # beyond (0 here), and (`y <lo> <hi>`) its height within that: a window kept its size in a wall
                      # drawn out, not the vault over it
                      # (`... cut` at the end, drawing only: the triangles it moves cut at its heights and knots first, so
                      # that each follows it exactly: a wall whose corners stand beside the arch's before it)
stretch_rise z x 16 26.5 5.5 13.1 0 16 -0.45 21 0 y -5.2 -3.35   # with the warps: each corner's height moved by what
                      # the knots (a place along z, how far up there) give, where its x is 16..26.5, fading to none 5.5
                      # beyond, and (`y <lo> <hi>`) its height within that: a floor's slope put on Days's, the walls drawn
                      # down to it (the same line in the collision's; floors cut at the knots in both: room 5's passage;
                      # laid parts follow it, their pictures drawn out: Olympus Coliseum's ring)
stretch_lay x -23.5 0 30.19 -9.5 17.1 30.66 -23.5 -16.5 -16.5 -13.1 -13.1 -16.5 -16.5 -9.5 tex 1 3 4 12 14 17   # what
                      # is in the box along x (cut to it) laid anew, not drawn out, between where the stretches take the
                      # first range's start and the last one's end: ranges of the map's own places (from to ...) end to
                      # end, each as often as named, turned over when it runs back, all at one size; the stretches then
                      # leave it, drawing only (rooms 2 and 3's end walls, three bays for two)
                      # (`... arch <at> <y> <at> <y> ...` before `tex`: along that line, the surface's own across: a
                      # vault's springing, knees and ridge to the map's thousandth, its coffers kept their size)
                      # (`... follow <y>` before `tex`: raised whole as the `stretch y` lines move that height, else
                      # drawn out by them; `... light`: each corner lit (its vertex colours) as the map drawn out is
                      # where it is put, so a light on the wall is not repeated with the pieces: room 2's palmettes)
                      # (`... across <from> <to> ...` after the ranges: so along the other axis too, a floor's slabs
                      # laid on both: Olympus Coliseum's ring; not with `arch`)
copy kh2map/bb11.map 6.6 -0.05 10.49 7.45 1.4 11.01 7.255 0 11.0 -5.03 0 3.2 90   # another map's triangles wholly in
                      # the box (its units) drawn with this one, after its stretch, turned about y around `from` and
                      # put there at `to` (as move_group); read from the mods as that map's own room installs it
                      # (`... scale <x> <y> <z>`: first sized about `from`, below 0 mirrored; `tilt <degrees>`: then turned
                      # about x around it, a wall's strip laid flat; the map may be the room's own; then `cut`:
                      # triangles across the box's sides too, cut to it; `cutscene`: drawn while a cutscene plays alone;
                      # `light`: lit as the room's own surface in its plane is where it is put (where no face of that
                      # plane holds the point, its nearest colours blended by distance); `fade <x y z> <x y z>`: where it is put, its own
                      # colours up to the first point, black from the second; then `tex <n> ...`: those textures' alone)
                      # (`... apart <x> <z> [<x> <z> ...]` before `tex`: the pieces of joined triangles of the stem at
                      # `from`, not of those others': one tree of several that overlap; `move_part` with `joined` too)
move_part -14.5 -0.005 -8.6 14.5 0.013 17.0 0 0 4 0 0.006 9.43 0 scale 1.54 1 1.54 tex 26 37   # this map's own
                      # triangles wholly in the box, turned, sized and put as a copy's (no `cut`), before the
                      # stretches, which then leave them alone; drawing only (room 0's oval path)
                      # (`joined`, after the turn: whole pieces of joined triangles alone, a tree without its neighbour's)
effect_off 0          # the map PAX's element 0 never started, several on one line (the Coliseum's room 1: KH2's way
                      # out past a door Days keeps shut)
hole z -18.5818 0.002 -14.85 -17.0455 1.7099 -13.2   # the walls across that axis (x or z) in the box cut open
                      # after the stretches, the opening's sides made from the wall's own picture back to the box's
                      # far end, darker inwards (room 0's secret passage)
prop -11.2 -0.01 10.6 -9.7 3.8 12.3 -10.4875 0 11.5395 0 0 0 -126.22 scale 1.1 1.1346 1.1 tex 41   # (with `map`,
                      # in an object model's settings) that part of the map (as a copy's) drawn in the model's place,
                      # `to` in the model's units, while the room is drawn as that map: it follows the model's first
                      # shape's animation and alpha (room 0's statues and hidden door); several lines: several parts
room kh2map/bb03.map  # (an object's `hide` or `prop`) only while the room is drawn as that map; a `prop`'s own map when
                      # not given (room 12's door is bb09's, its table hidden)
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
draws its own closed (`#7`, gate 0's kind-4 part; room 6's link row 0 has flags 0005, the gate enabled).

- Its place. Days's drawn room is tt08 at 1.2 times its size in every direction, unturned and in its place: `map_frame
  1.2 1.2 1.2 0 0 0 0 0 0`. Its upright corners stand a median 0.09 from tt08's, its floors at tt08's
  heights, its shutter (x -25.2..-21.6, z -19.0) in tt08's doorway. What is apart is the south-east parapet, up to 2 units
  further out on tt08's curve where Days cuts the corner. The fit of 2026-11-26 (1.169 times, pins, a `cutscene_frame`) was
  measured on Days's collision; it is gone.
- Exit 1 (west, `gate01`) is closed by its own exit face (a light wall's or thorn's: a gate not enabled,
  `Ov002_ConfigureGateFromPeerRow` clears its name's `bEnabled`, and the face blocks); no `col_wall` names it. tt08's
  doorway is wider there, and one could step round both ends of the face: Days's two short walls from them to the jambs
  are kept (`keep walls`), nothing drawn for them. Walked offline, both exits are reached and the closed face holds.
- Mission 153's start (23, -0.5, 1) is outside the parapet in Days's own room too (past its wall, under its floor); tt08
  has no floor there. Whether the game ever offers that mission is not checked.
- The cutscenes (79 shots in rooms 6 and 7, compared offline) look the same way past the same buildings; none needed a change.

Room 7 (`wd_tt#25` `tt_08_D_1`, `#26` `tt_08_D_2`, collision `#27`) is the Sandlot again, with both exits off: its
link rows (keys 0 and 1) have flags 0. Its collision's markers are room 6's, at the same places, so it takes room 6's
settings and `map_frame`. `tt_08_D_2` is `tt_08_2` with a closed
shutter set back in the doorway (`tt08_81` to `tt08_85`, z -21.2), and the doorway is walled off in its collision. The
studio shows no shutter because `#7` is not in room 7's object list. The game still draws one: `Ov002_StepPeerObjectLoading`
runs every link row, and `Ov002_ConfigureGateFromPeerRow` builds gate 0's kind-4 part with animation 2 (closed) and
keeps `col_wall00` on (`Ov002_SetWidgetHidden`'s flag 1 clears the face's 0x4000) when the row's flags turn the gate
off. So the same `#7` link shows tt08's group 3, and its wall blocks. Room 7's collision also has an invisible fence
(six `nohit` walls, x -27.53..-15.22, z -11.35..6.34) that closes off the west pocket with exit `gate01` and its
arrival points. Nothing is drawn there and tt08 has nothing in its place, so the settings `keep` it; walked offline from
the room's start, it holds.

Room 15 (`wd_tt#47` `tt_95_1`, `#48` `tt_95_2`, `#50` `tt_95_3`, collision `#49`) is a boss's floor in the air over
the Sandlot: its collision is one ground at y 15.9 (70 by 65 units) ringed by walls (y 14.6..60); `tt_95_2` draws
Days's sky and hexagon pieces (`tt08_141`, `tt08_142`), `tt_95_3` the town far off. `tt_95_1` is the Sandlot below,
in room 6's own frame (its meshes `tt_08_2`'s to 0.01 units), and tt08 is drawn in its place (no gate here: groups
0x67, the doorway open as `tt_95_1` draws it); the other two are hidden. Unlike rooms 6 and 7 the room is not moved
onto the map: the boss and its attacks keep heights and places of the game's own (moving the collision and the
script's places by the fit left the boss above the floor, the floor's effects above the player, and the boss's body
apart from where it was drawn). So the room stays where the game has it, and the map is drawn into its frame
instead (`room_frame 0.833333 0 0 0 0`, room 6's fit undone: the map 1.2 times its size, `begin()`'s position matrix times
the fit's inverse, so its draws, skies, effects, lights and feet all follow). The room has no collision settings: the
ground and walls of the fight are all Days's own.

Room 14 (`wd_tt#42` `tt_08_event1`, `#43` `tt_08_event2`, collision `#44`) is the clock tower's top, where the
characters sit on its lip. It is drawn the same way (`room_frame 0.833333 0 0 0 0`, the room untouched): the tower is 1.2
times tt08's as the Sandlot is (the lip's top 37.80 against 31.50, its rim 38.16 against 31.80, its front edge z -20.64
against -17.20, half widths 7.26 and 7.50 against 6.05 and 6.25, back edge -32.16 against -26.80). `#43` (the town below,
trains, bells, sky) is hidden. Its 420 cutscene shots were compared with Days's offline:

- Many have the camera behind the front wall of the box the belfry stands on, looking out: Days's walls have no back. The
  wall is left out while a cutscene's camera is in the box (`hide_shot`), and whole in every other shot (until 2026-12-04
  a `hide_faces` cut it out for good). `EV_S` 86's pan starts in the box and looks along the terrace: the box's east side
  and floor are left out as well, and the terrace's paving laid over the hole tt08 has under the box (`copy ... cutscene`).
  `EV_S` 121's camera passes through the corner spire, left out for it.
- Days's box is 0.14 slimmer on every side, and in `EV_S` 121 a character stood hidden behind tt08's corner: the box's
  walls are put on Days's (`stretch_warp`).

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

The World That Never Was's room 0 (`wd_eh#3` `eh_00`, collision `#2`), the round room, is used only by cutscenes. It
is drawn as eh00 (`kh2_fifth`; its area file is not read, so `AREALESS`) over Days's own collision. Days built `eh_00`
from eh00 at 0.84 times its size, unturned and centred: its wall rings at y -8.4, -19.23 and -25.2 are eh00's at -10,
-22.9 and -30 (1.1905 each), its dais 3.01 high is eh00's 3.56, and its 13 chair shadows lie on eh00's at the same
angles, 6.93 from the centre against 8.26. That scale alone did not lay the map on the room in game: it also needs
turning 180 degrees about x, `map_frame 0.84 0.84 0.84 0 180 0 0 0 0` (the maintainer's, seen in game; the fit
compared the room model's own corners, which the game evidently draws so turned: not checked in the decomp). eh00's 13 chairs (264 triangles each, all
in group 0 with the room) are left out by a `hide_faces` box each, which together take out their 3,432 triangles and
no others: Days's cutscenes bring their own chairs as event models, standing at the collision's markers `chair01` to
`chair13`, each inside one of those boxes. The chairs' shadows stay, as in Days's room. eh00 does not glow (world 18
area 0, flags 0x2).

The World That Never Was's room 16 (`wd_eh#36` `eh_18`, collision `#35`) is also used only by cutscenes. It is drawn
as eh18 (`kh2_fifth`; its area file is not read, so `AREALESS`) over Days's own collision. From above, Days's room is
eh18's centre platform and stairs, unturned and in place, at 0.95 times its size: at `room_frame 1.05 0 0 0 0` its
upright faces and collision walls lie on eh18's a median 0.087 units apart, 87% within 0.25. The platform's rim is 7.1
against eh18's 7.45, and the stairs drop to -3.96 at z 14.84 against eh18's -4.2 at z 15.6. Only group 0 is drawn
(`groups 1`). Days's room has none of the rest: group 1 is the great door floating at z -33, group 2 the see-through
way out to it, and groups 10 and 12 are the map's two pieces (BOB 0 and 1), the heart moon's cards far off at -z, each
with a shell spiralling round the room. eh18 glows (world 18 area 18, flags 0x10).

The World That Never Was's room 17 (`wd_eh#38` `eh_3x`, collision `#37`, one flat ground) is used only by cutscenes.
It is the top of the spire of eh03's central tower, drawn as eh03 (room 1's map) over Days's own collision. From above
and from the side, Days's spire, octagonal deck and spikes lie on eh03 group 2's, unturned, at 1.11 times their size:
the deck's rim 5.75 against 5.16, the spikes 7.39 against 6.68, the spire 9.53 high against 8.56. Days's floor is the
deck at y 64.15, about the tower's axis (0, -44.72), so `room_frame 0.9 0 0 64.15 -44.72`. Its groups are room 1's
(the first program, `3fffff00403`), with group 2 in place of group 1 (the maintainer's choice): both are the spire,
group 2 in detail (2,440 triangles, the one `eh_3x` was built from) and group 1 in 150. Every program of eh03.ard
shows group 1 and none shows group 2. eh03 glows.

Beast's Castle's room 4 (`wd_bb#17` `bb_00`, collision `#16`), the entrance hall, is drawn and collides as bb00
(`kh2_fifth`; its area file is in `kh2_fourth`, so `AREALESS`). Days's room is bb00's own, in its place: from above
its walls lie on bb00's a median 0.078 units apart, 75% within 0.25, unscaled and unturned, and its floors are bb00's
(the hall at 0, the north landing at 3.6). Its groups are the area's map program 0x4b (BgFlag `400005014000003d`),
the one with the east doorway shut by group 2's door and the room past it (group 1) left out: Days's room has a wall
there. That program also shuts the player in (a fight's state): its groups 5 and 62 hold only walls no one sees
(surfaces 0x172 and 0x972) across the hall at the stairs' foot (z -7.6, up to y 14.5), at the south door and across the
east doorway, so they are left out of both the drawing and the collision (`5014000001d`). The other programs show group 1 and the upper landing's group 7. Days's four gates are kept and none is named. The
south door's (gate03, z 21.69) stood 1.2 before the door at the back of its recess and the north landing's (gate04) 0.64
before its doorway's back: both are moved to 0.05 before the door (`keep ... shift`), gate03's thorns with it, 0.19
before it as in Days (`place`; gate04's already stand in its doorway). The upper landings' stand 1.1 before bb00's
own exit walls, where nothing is drawn: their doorways are open behind them. Days's room model holds the room's examine points as shapes of its own, kept on the
map (`keep`): the prints on the floor (`asiato2`), the claw marks on the wall by the south door (`tumeato`) and on a
column (`tumeato2`). bb00's skirting stands 0.05 before the wall's marks and its column, thicker than Days's, 0.20 to
0.28 before the column's, so both are shifted out onto bb00's faces (`keep <shape> shift <x> <y> <z>`, the room's
units, applied before the room's move; `kh2_map::kept_shape_move`). A fourth, `ti` (on the west stair wall, -11, 2.4,
-13.1), stood 0.43 to 0.79 before bb00's wall (turned from Days's) and is shifted 0.4 back along its facing. bb00 does not glow (world 5 area 0, flags 0x1).
The world's first shot (`EV_BB` 0, `ecam.p2`'s line 99) flies in through the south wall (z 30.8 to -18), open in Days
but for its columns: bb00's door, its frame and the wall about them are left out until the camera is past (`hide_shot`).

Beast's Castle's room 1 (`wd_bb#8` `bb_13a`; `#52` to `#54` and `#56` to `#59`, `bb_13b` to `bb_13h`, hidden; collision
`#7`), the bridge, is drawn and collides as bb13 (`kh2_fifth`; all group 0, no BOB, `AREALESS`). Days's room is
bb13's own, 0.985 times its plan, not turned, its floor bb13's (y 0): from above Days's walls lie on bb13's a median
0.023 units apart, 95% within 0.25 (at 1.015 times Days's plan; at its own size a median 0.050, 88%;
`map_frame 0.985222 1 0.985222 0 0 0 0 0 0`). Its one exit, `gate00`
(the map's z -24.70), stood in bb13's north doorway 1.0 before the door at its back, the doorway about it open
to walk into: it is moved to 0.05 before the door (`keep gate00 ... shift`), its light wall with it (`place`). bb13's floor
ends at z 25.7 with nothing across the bridge's south end at the floor (two posts, an invisible wall only from y 7.3),
so Days's own wall there (the map's z 25.29) is kept (`keep walls`). The world's first scene there (`ev/EV_BB.p2`'s 1,
Roxas's arrival) is seen from past that end, behind bb13's west gate post: while a cutscene's camera stands there, the
post, the gate and their shadows are left out (`hide_shot`; scene 4 has the same shot, the room's others stand on the
bridge). Scene 61's last shots begin inside bb13's statue on the east side (the map's x 7.2 to 9.9, z -0.6 to 1.7), where
Days's parapet is empty: it is left out until the camera has risen past it. bb13 does not glow (world 5 area 13, flags
0x1).

Beast's Castle's rooms 2 and 3 (`wd_bb#10` `bb_08_a`; `#11` `bb_08_b` and `#55` `bb_08_c` hidden; collision `#9`, room 3's,
the boss's, `#15`), the west hall, are drawn and collide as bb08 (`kh2_fifth`; its area file in `kh2_fourth`, so
`AREALESS`). Days's room is bb08 at its own size, unturned, 14.9 further east (`map_frame 1 1 1 0 0 0 14.9 0 0`): from above its
walls lie on bb08's a median 0.057 apart, 76% within 0.25, but in the west hall, which Days built 5.39 wider (its west
wall at the map's x -28.89, bb08's at -23.5). The map is drawn out there (`stretch -16.5 -5.39`, in the model's and both
collision settings): everything west of x -16.5, the hall's line of symmetry (its end walls' and ceiling's corners
mirror across it), moves 5.39 west, its corners on the line (the ceiling's ridge, the arches' tops) 2.695, and the
faces across it are drawn out, so the hall stays symmetric about its new middle (x -19.195). A face's picture is carried on along its own mapping only on a way its packet tiles it (repeated, its places
past one picture's: the end walls' tops); a packet within one picture is part of a page of several, whose neighbours
would show (a door's green half did), so its picture is drawn out (`stretch_background`). The feet's and colour faces,
the octree's boxes and the map's effects (the candles) move with them. bb08's four chandeliers down the hall's middle
(176 triangles each, about the line) are kept at their own size, moved whole onto the new middle (`stretch_whole <box>`: a part wholly in the box moves as far as the
box's middle, here half the stretch; the chandeliers' collision faces with them). What the stretch drew out in
sight is put otherwise (the maintainer's, 2026-12-03). The two vaults (the hall's, springing at x -20.44 and -12.58, and
the north archway's, at -22.24 and -10.74) are widened evenly between their springings (`stretch_warp`, the walls under
them with them), the archway's knees put alike on either side (bb08's are 0.17 apart), and their pictures laid anew along
the arch at about their own size (`stretch_lay ... arch`): four coffers in a half for the hall's two and for the
archway's three, a beam on the archway's ridge. The south and north walls have three of bb08's panelled bays for its two
(`stretch_lay`: 6.34 wide for 6.8), with the arches, the dado's shields and the emblem, now one on each of the two
pilasters; the candles' light stays at its size with its candelabrum (`stretch_whole ... tex 5`). The middle bay has no
candelabrum. Days's west wall and exit 12 then stand on bb08's.
Exit 12's thorns stood 0.04 to 0.14 behind bb08's closed door, hidden, and are 0.11 before it (`place`). Groups: bb08.ard's program 0
(`150540175755`, the landing's south doorway open, group 2; group 1 is a plain wall shutting it, which Days's gate
there does when it is shut) without groups 3 and 4, the four suits of armour at the top of the stairs (two states,
their walls with them), as the maintainer asked (`150540175745`); the lower corridor's eight suits stay. Days's marks,
mop and bucket are #55's shapes, kept with that model hidden (`keep` on a `hide` model draws its kept shapes alone,
moved with the room). The marks stand 0.04 to 0.18 before bb08's surfaces. Days's mop and bucket are not kept: KH2's
own, from bb11 (room 9's map, as installed for it), are drawn in their place (`copy`), leaning on bb08's pedestal. The lip over the landing's south door is six triangles of
`bb_08a_4` (`keep <shape> box ... tex 19 tint 0.9 0.875 0.86`: drawn by the map with the marble of bb08's wall over it,
Days's vertex colours brought from 0.36 0.45 0.58 to that wall's 0.34 0.41 0.52); its collision (a
`slide` ground, a wall and a ceiling) is kept (`keep slide`, `keep walls`, `keep ceilings`). Exit 10's gate stood
0.05 behind bb08's wall and is shifted 0.15 before it (`keep gate10 ... shift`). Room 3's collision is the west hall
alone, shut from the stairs and corridor by one wall of Days's along its east side (the map's x -9.97), which bb08
lacks: it is kept, with a five-sided column of Days's own walls in the hall. bb08 does not glow (world 5 area 8,
flags 0x0).
`EV_BB` 18's two shots from the landing look past the stair's rail at the Beast in the hall; bb08's post there (0.7 wide,
Days's 0.2) hid him: it and its span of the rail are left out of those two shots (`hide_shot`).

Beast's Castle's room 9 (`wd_bb#37` `bb_11`, collision `#36`) is drawn and collides as bb11 (`kh2_fifth`; its area
file in `kh2_fourth`, so `AREALESS`). Days built it from bb11 at its own size and heights (both upper floors at 5.5,
the south door 3.4 wide in both) but larger: 2.34 wider on each side, its lower room 2.556 deeper to the south and its
upper floor 5.114 deeper to the north. The map is stretched to it on both axes (`stretch x -3.0 -2.34`, `x 3.0 2.34`,
`z -10.4 -5.114`, `z 2.0 2.556`, in the model's and the collision's settings): lines only the floor, the ceiling, faces
along them and the edges of a few floor pieces cross, the x lines outside the corridor and doors (which keep their
size), the corridor and stairs beyond moving whole onto Days's; then `map_frame 1 1 1 0 0 0 0 0 0.092` (the step's face). Days's
walls lie on the stretched bb11's a median 0.054 apart, 71% within 0.25. Groups `10040000021`: the room, the south
door (Days has no exit there) and its statues; left out the four suits of armour on the upper floor (groups 1 and 2,
as the maintainer asked), the upper door to the corridor (3 shut, 4 open: Days's gate 16 draws its own door there)
and the step's lock-in wall (62). Days's gate16 stands in that open doorway, its nohit gate13 in the step's doorway,
before the passage under the upper floor (drawn out by the z stretch, behind it). bb11 does not glow (world 5 area
11, flags 0x0). Its mop and bucket (by the south door, x 6.6 to 7.45, z 10.49 to 11.0) are what rooms 2 and 3 copy.
Nothing in it is drawn out that shows: the stone of the floors, walls and ceilings, the kerb, the beams and the step's
edge tile every 3.4 to 4.5 units and keep their size and place (`stretch_still`); the railing has three of its panels for two, 4.49
from post to post for bb11's 4.4, the cross beams six bays for four and the panelling more of its own panels
(`stretch_lay`); the door lying on the floor, with its collision, and the rolls move whole (`stretch_whole`); and the ceiling's dark
along the back wall keeps its depth (a `stretch_warp` of its edge alone). Only the dark on the walls is drawn out.

Beast's Castle's room 8 (`wd_bb#34` `bb_12`, collision `#33`) is drawn and collides as bb12 (`kh2_fifth`; its area
file in `kh2_fourth`, so `AREALESS`). Days's room is bb12 at its own size, unturned, 8.6 further east and 12.8 further
south (`map_frame 1 1 1 0 0 0 8.6 0 12.8`): its walls lie on bb12's a median 0.067 apart, 95% within 0.25. Its groups are
bb12.ard's program `2aff`, as the maintainer asked: the lanterns lit (groups 1 and 2, with their four flames, the map
PAX's elements of those groups, and their colliders 3 to 6), the east door open (group 7; 14 and 15 shut it) and the
rooms in the lanterns' light (9, 11 and 13, whose texture 8 lays the light on the walls; 8, 10 and 12 are the same rooms
without it). Days's gates are kept: gate15 (nohit) in the passage past the open east door, before bb12's own exit wall,
and gate17, which stood 0.81 before bb12's west wall with the floor behind it open to walk into round its ends, moved
to 0.05 before the wall (`keep ... shift`), its thorns and light wall with it, 0.59 before it as in Days (`place`). bb12 does not glow (world 5 area 12, flags 0x0).

Beast's Castle's room 6 (`wd_bb#26` `bb_09_a`, `#27` `bb_09_b` hidden, collision `#25`) is drawn and collides as bb09
(`kh2_fifth`; its area file in `kh2_fourth`, so `AREALESS`), groups `50140000001` (program 0: the room and its four
statues). Days built it from bb09 at about 1.09 times its plan, its heights bb09's: the plan is 1.0917 times (`map_frame
1.0917 1 1.0917 0 0 0 4.4718 0 -9.4308`: 1 on y), which makes the corridor as long as Days's; its stairs,
as deep as bb09's in Days, come out 0.66 longer. Days's room is larger still in parts, stretched on bb09's own lines:
the lower room 0.3156 wider (x -1.6, between its wall columns and the stairs, first), the corridor 3.7187 wider by two
lines either side of its door (bb09's x 6.51 and 9.59 about its axis, 8.05: its north end mirrors about 8.04, its
south end and vault about 8.07), each side 1.85935 out, so the door, its opening and the vault's ridge keep their size
and stay in the middle (one line through the middle split the doorway around the door and moved the ridge, 0.07 past
it, the whole way), and the lower room's south part 5.674 longer (z 15.3). Days's walls lie on it a median 0.041
apart, 91% within 0.25. Three small things across the corridor's lines move whole with their side
(`stretch_whole`); the tiling pictures (the stone floor and walls, the wainscot, the plain carpet, the mouldings, the
ceiling's panels: `stretch_tile 2 6 0 10 24 29 28`) are repeated across the lines, not drawn out; the railing at the
stairs' top, across the south line, is cut and repeated (`stretch_repeat`, its balusters every 0.4: 14 copies of
0.405). After the stretch each draw entry's box is grown to hold its triangles (a repeated part's copies stood past
a box that ended before the line, and were culled with it at some angles) and the alpha pass's triangles numbered
again. A uniform scale alone cannot fit it (its lower room 1.18 times bb09's across, its stairs 0.99,
its corridor 1.77), so the scale takes what is common and the stretches the rest. Days's marks (the blood `Plane01`,
`Plane02`, the prints `asiato2`, the claw marks `tumeato01`, `tumeato2`) are kept, 0.08 to 0.15 before bb09's surfaces;
`tumeato2` ran into the statue on the lower room's north wall at that scale and is shifted 0.8 west and 0.4 onto the
wall. Days's gate11 stands 0.04 before bb09's stretched south wall. bb09's 17 candle flames (group 0) play. bb09 does
not glow (world 5 area 9, flags 0x0).

Beast's Castle's room 5 (`wd_bb#22` `bb_04`, collision `#21`), the ballroom, is drawn and collides as bb04 (`kh2_fifth`;
its area file in `kh2_fourth`, not read) with groups 0, 1, 2 (bb04.ard's map programs: 0, 1, 2, 4) and 5. bb04 has the
great chandelier twice in one place: group 4's, its piece 1 in four quarters (1676 triangles), and group 5's, finer
(2650), with four PAX elements of its own. Group 5's alone is drawn. The collision keeps group 4 too: the chandelier's
faces (a cone, 14.2 to 26.5, and its rod) are of that group. Days built it from bb04 at its own size: from above its
walls stand on bb04's, so `map_frame` is the identity. The lower floors are both at 0; bb04's gallery
is at 11.57 where Days's is at 9.12, and the places on it (exit 25's arrivals and parts, a chest, an emblem, an examine
point) keep their height over it. No cutscene staged in the room (`EV_BB` 31 to 33, 49 to 51, 56, 65, 76, 77) puts
anyone on the gallery. Days's upper door (gate 25) is not in bb04: the lower door's whole block (its panel, frame, arch
and door, 6.1 wide) is copied before the gallery's southernmost window, its panel 0.02 before the window's posts, 1.0738
times as tall to reach the cornice (`copy ... scale`). The window itself stays behind it: taken out, the gap beside the
panel's edge showed through from the gallery's ends. The gallery stops only attacks in bb04 (surface 0x82: KINGDOM
HEARTS II's player never goes up) and is of kind WALL, floor and all, so its floor, railing, front, underside and posts
are made `solid`, its tops of kind FLOOR: as a wall's, the capsule's second sphere held a falling body 0.3 over the
floor and it never landed (every drop onto the gallery in the body's pass run offline, none after). Both gates are then
reached from their arrivals. The chandelier's faces and the room's ceiling (20.5 to 30.5) are the same 0x82 and made
`solid` too, as Days's are. bb04 has an invisible ceiling over the whole room at 11.5 (one face, 0x72: it keeps KINGDOM
HEARTS II's player on the dance floor), under the gallery's height, and CH_ has the same one for the camera; Days's room has
none under its own (21.77), so both are left out (`drop`, with its heights). CH_ has no floor on the gallery either:
`solid` gives the camera its tops too, or it would sink through under a player up there. The record's heights (21.5, docs/RUNTIME_MAP.md section 34) hold the player under
Days's ceiling as before. Days's wall south of the windows (a T from above: `polygon11`'s part past z 29.4, the rest of
that shape the terrace's) is kept, its 32 x 32 picture `bb04_025` KH2's own: page 24 of bb04, which holds the pattern
twice, one over the other (its upper half taken, `TEXTURES` in `tools/hd/kh2_models.py`). Days's open-door models
(`#23`, `#24`) carry no 0x80 flag, so `Ov002_StepPeerObjectLoading` never loads them. bb04 does not glow (world 5 area
4, flags 0x0).

Beast's Castle's room 7 (`wd_bb#31` `bb_07`, collision `#30`) is drawn and collides as bb07 (`kh2_fifth`; its area
file in `kh2_fourth`, so `AREALESS`), groups `50140000001` (programs 0 and 1: the room and its four statues). Days
built it from bb07 at its own size, wider. Its drawn room (the studio's `--room-model`, not its collision, which stands
0.45 to 0.65 inside the walls) has bb07's north wall (z -4.0), the doorway's north side (-2.09 against -2.10) and
lintel (9.30 against 9.31), its north wall's statues, couch, pictures and their frames, the south windows and
pilasters (within 0.04) and the west room's east wall where bb07 has them: `map_frame` the identity.
Its west room is 2.55 wider (its west wall at -29.15 against -26.6, its south window in its middle), its corridor 8.18
longer at its east end (the east wall at 25.98 against 17.80, the south wall's door 8.2 along) and 5.68 deeper (the
south wall at 9.58 against 3.90, the doorway, the east wall's couch and window centred in it). Lines draw the map out
to it (`stretch x -19.33 -1.275` and `x -26.775 -1.275` either side of the west room's window, `x 10.5 8.18` past the
north wall's couch and before the door, `z 0.005 5.68` through the middle: the corners at 0 and 0.01, the ridge's,
the arch's and the doorway's, move half). The crest over the doorway and the east wall's couch are kept their size
and centred (`stretch_whole ... at`), the north wall's couch, pictures and frames where they are (`stretch_whole ...
tex 16 17 18 20`: the box's furniture alone, not the wall and floor behind it; the box holds the frame's shadow, to
x 12.88). The east wall's window is kept its
size too: on that wall, under the vault, `stretch_warp ... y -1 13.01` puts its two halves back together 2.84 along
and draws out the plain wall either side. The ceiling's bays are repeated along the corridor (a rib every 3.94,
`stretch_repeat ... x`), as are the rug's borders (their pattern every 0.79; across its two ends every 0.75), its plain
field (a page's square 2 wide) and the west room's rug's (every 0.865, across); the walls, plaster, floor and window
light tile, the strip pages along their strips. Across, the vault is drawn out evenly (`stretch_even z`): its panels
bend at z 1.8 and 2.2 and its ribs at 2.0, so a line through the ridge left gaps between them, and its flat ends stand
over it. The stairs' top step, which has corners the steps below have not, is drawn out evenly as they are
(`stretch_even x ... tex 25`). Before the lines, a triangle with another's corner on an edge the lines or warp
bend is cut there (`split_bends`; bb07 has many such T-junctions, which a warp across the doorway left open as holes).
Mission 1007's two starts at the doorway's west side stood 0.19 and 0.31 from the west room's column and are moved
0.85 and 0.35 (`place`). Its exit is bb07's: the invisible wall across the stairs' top (surface
0x172, z -4.5, behind the trigger `bb07.ard` m_10) is named Days's gate07, which stands 3.15 further down, behind it,
its thorns and light wall (the world's entry 1: archive entries 48 and 49) moved with it (`place`). Every exit of the castle's rooms
was measured against what bbNN has behind it (2026-12-06, a ray from each gate's plane outward through the made
collision and the drawn map): a gate before a drawn door or wall is moved onto it, its thorns and light walls with it
(rooms 1, 4 and 8); one before bbNN's invisible exit wall with its doorway open behind (nothing drawn) stays where Days
has it. bb07 does not glow (world 5 area 7,
flags 0x0).

Beast's Castle's room 11 (`wd_bb#44` `bb_02`, collision `#43`, Days's kept), Belle's room, is used only by one cutscene
(`ev/EV_BB.p2`'s 41). It is drawn as bb02 (`kh2_fifth`; `AREALESS`) with groups `b`, which Days built 1.5 times as large in
every direction (16.51 by 21.0 and 9.0 high, bb02's 11.01 by 14.01 and 6.0), unturned: `room_frame 0.666667 0 0.0533 0
1.0573`, nothing stretched or taken out (the camera stands inside, before the shut north door). The scene looks between two
leaves, actors of its own (`mi/ob/01.z` `bb_door_L`, `mi/ob/00.z` `bb_door_R`, at half size), whose picture is a close-up of
the handle of bb02's own door: each is drawn as half of that door, at its size in the room, with an edge (two `prop`
lines). bb02 has no effects and does not glow (world 5 area 2, flags 0x2).

Beast's Castle's room 12 (`wd_bb#46` `bb_03_1`; `#47` `bb_03_2`, its clutter, hidden; collision `#45`, Days's kept), the
Beast's room, is used only by cutscenes (`ev/EV_BB.p2`'s 10, 46 and 66). It is drawn as bb03 (`kh2_fifth`; `AREALESS`), which
Days built 1.2 times as large in every direction (19.2 by 26.76 and 13.22 high, bb03's 16.0 by 22.3 and 11.01), unturned:
`room_frame 0.833333 0 0.1417 0 -2.1917`, nothing stretched.

- The south wall. Days's room has none: the cutscenes' camera stands just south of it. bb03's is taken out with its door,
  niches, pictures and everything before it, and their shadows on the floor (`hide_faces`).
- The door. The scenes look through a gap between two leaves, actors of their own (`mi/ob/48.z` `bb_doorBL`, `mi/ob/47.z`
  `bb_doorBR`, at half size). Each is drawn as half of bb09's door (its corridor's north end, the one that leads here): the
  flat leaf, its knocker's shadow, the knocker (0.05 as deep, so that it does not stand into the gap) and the leaf's
  edge, four `prop` lines. The gap is then Days's own to the leaves' edges.
- The table. Days's is an actor too (`mi/ob/03.z` `e_rose`: table, glass, rose, sparkle), hidden (`hide`, `room`). bb03 has
  its own table, and the rose and its glass on it are an effect of the map's (PAX record 2, in group 1; HD pages 49 and
  50), which the map effects play: `groups 3`. They stood 0.22 east and 0.54 north of Days's, behind the door's leaf in the
  scenes' shots, and are moved to its place (`move_part` the table, `move_group 1` the effect: a group's effects move with
  it), 0.11 short of it to the north, so that the table's foot, larger than Days's, stands on the dais.

No other cutscene uses the three objects (every `ev/*.p2` read). bb03 does not glow (world 5 area 3, flags 0x2).

Where the cutscenes' cameras stand (checked 2026-12-03 for every shot of `EV_BB.p2` and `EV_S.p2` staged in a replaced
Beast's Castle or World That Never Was room, from the scripts, offline: both rooms drawn from the same eye, the maps'
BOB pieces included, their skies and effects not). A scene's camera is set in two ways:

- Command 1.19 (`Ov023_CmdMoveCamera`, `Obj_StepMotionTransform`): actor (64 none), frames (0 a cut), distance, the point
  it looks at (its y raised 0.8), yaw and pitch in degrees (positive down), roll, half the vertical field of view.
- Command 1.41 (`Ov023_CmdPlayCameraScript`): a line of `ev/ecam.p2`, a joint animation of two nodes
  (`RigWork_Update`): the first's translation is the eye and its scale the point looked at (`CamAnim_ApplyPosition`),
  the second's x translation times 0.375 half the field of view in radians (`CamAnim_ApplyFovy`). Its second operand
  set, only what it moves by is added to the camera as it stands (a shake).

A scene may also place the room itself elsewhere, turned (1.2 for its actor 13: `EV_BB` 69 and 70, `EV_S` 172 to 174,
176, 202 to 204): the map follows it. Five scenes needed a `hide_shot`: `EV_BB` 0 (room 4), 1 and 4 (room 1), 18 (rooms
2 and 3) and 61 (room 1), each told in its room's paragraph. No BOB piece stood in a shot's way.

Beast's Castle's room 0 (`wd_bb#3` `bb_06`, collision `#2`), the courtyard, is drawn and collides as bb06 (`kh2_fifth`;
`AREALESS`) with groups `4411000000b3` (bb06.ard's program 0 without its four corner statues, 30, 34, 40 and 44): the gate's
doors shut, their bars broken (group 1; 3 has them barred, program 2 neither: no doors; the maintainer's choice). The
collision keeps group 3, the same wall without the broken bars on the floor. From above Days's room is bb06 at 1.1 times its size, not turned or moved (the gatehouse 31.07 against Days's 31.0,
the gate 38.83 and 38.92, the south wall 36.96 and 37.0), and its heights are 1.1346 times (the castle's landing, the
statues): `map_frame 1.1 1.1346 1.1 0 0 0 0 0 0`. Days's courtyard is drawn out from there:
14.1 map units on either side (one figure for both, so that it stays symmetrical: 48.5 from the middle against Days's
49.1 and 47.9) and 11.75 to the south. The castle, its towers, the trees and the forest's cards keep their size; the six statues on the bridge (its one
piece, BOB) move with it.

- The puzzle. Days's four movable statues (`mo/mo#66` `seki_bb`, a kickable: `Ov016_KickableCreate`) are drawn as
  bb06's south-west corner statue (`prop`, turned to the game model's front); the game places them, and its own hulls
  and plates decide the puzzle. The plates (`mo/mo#119` `yuka_bb`) are the game's, 0.03 up, for their picture of a
  statue on them or not; nothing of bb06's has the two. Both are tinted as the
  room is, not with KINGDOM HEARTS II's light colour under them as characters are (`khdays_models_draw_begin`): bb06's
  own statues have that light in their vertex colours, and tinted again the movable ones were dark blue beside them. Each lies in one of bb06's stone rings. The oval path is drawn
  1.54 times its size about its middle, so that its kerb passes the plates as it passes bb06's own rings, and
  the two centre statues on each side, with their rings, are moved out onto the same curve (x 21.6 in the map's
  units), in the collision too.
- The secret passage (exit 18). bb06's north-west wall is cut open (`hole`) at Days's opening, and Days's walls and
  ceiling are kept behind it at their own place, with bb06's picture (`TEXTURES`: its page 58). In place of Days's ramp
  (3.75 long, 1.81 high) stand eight of bb06's own steps from before the castle's door (`copy ... fade`): their rise is
  as it was, their treads 0.66 times as deep, and they fade to black at the passage's end as Days's walls do. The
  hidden door (`wd_bb#6` `bb_door18`) is the very piece of wall that was cut out (`prop ... cut`), and moves by Days's
  animation (0.54 back, 2.11 up). bb06's wall bulges there to z -14.8 where Days's is flat at -16 (the room's units), so
  the door, the exit's trigger, its thorns and its wall are moved out to it (`place`).
- The marks the missions examine on the ground are kept (`asiato01`, `asiato2`, `ti01`, `ti02`, `toriesa`). The
  cracked tiles' (`bb_06_43`) picture is a solid square of Days's own paving, so only its dark is drawn (`keep ... dark`).
- Exits 1 and 2 stood 0.1 behind bb06's doors: their walls, thorns and light walls are brought before them, and the
  east and west walls' chests to 0.9 before bb06's walls, as they stand before Days's.
- The castle behind is a front, made to be seen from bb06's own narrower courtyard. From the far east side, drawn out,
  one saw past it: its east block (x 22.6 to 35.6) has no east side, and the central block behind the entrance ends at
  y 36.94. The east side is the block's west one mirrored (`copy ... scale -1 1 1`) and carried down; the central
  block's walls are carried down too, both by whole repeats of their bricks. Drawing only. The `stretch_whole` box that
  holds the castle goes to z -90 and y 220: at -80 and 150 it tore the far north-west turret.

bb06's courtyard wall is lower than Days's (about 7.5 against 11 high) and left so. bb06 does not glow (world 5 area 6,
flags 0x0).

The World That Never Was's room 7 (`wd_eh#18` `eh_02`, collision `#17`) is drawn as eh02 (`kh2_fifth`'s
`map/eh02.map`; its area file is in `kh2_fourth`, so `AREALESS`) and collides as it. Days built the room from eh02
itself (its materials `eh_02_*`), at 1.005 times eh02's size and not turned: from above, Days's collision walls lie
on eh02's upright faces a median 0.050 units apart, 92% within 0.25, the map put in the room by `map_frame 1.005025
1.005025 1.005025 0 0 0 -13.2241 0 -26.5528`. Both floors are at y 0. The area's map
programs set BgFlag 0x1ffff00401, 0x1ffff00801 or 0x1ffff01001: group 0 the streets, 20 to 36 the buildings and one
of 10, 11 or 12, pieces high over the streets (y 120 to 220); the first program's is kept, for drawing and collision
(eh02's ID_ is all group 0). Days's exits, `gate17` (the west street) and `gate18` (the south stairs), land 2.2 units
before eh02's own end walls, so they are kept as Days has them. Days's `#46` `eh_02rain` is drawn as the game draws it.
eh02 glows (world 18 area 2, flags 0x10).

The World That Never Was's room 1 is built from four models: `wd_eh#5` `eh_03a`, `#52` `eh_03b`, `#53` `eh_03c` and
`#54` `eh_03d`, with collision `#4`. It is drawn as eh03 in `eh_03a`'s place, the other three hidden, and collides
as eh03. eh03's map is in `kh2_fifth` and its area file in `kh2_fourth`, so it is `AREALESS`. Days built the room
from eh03 itself (its materials `eh_03*`): its plan is 0.914 times eh03's, not turned, but its heights are eh03's
own. Its floors at 1.4 to 1.66, 2.71 to 2.81 and 4.1 are eh03's 1.45 to 1.68, 2.7 to 2.8 and 4.1. So `map_frame`
scales x and z by 0.914244 and y by 1. From above, Days's collision walls lie on eh03's upright faces a median
0.063 units apart, 84% within 0.25. The area's map programs set BgFlag 0x3fffff00403, 0x...803 or 0x...1003: groups 0
and 1 (the streets and the centre's structure; group 2 is its other state), 20 to 41 (the buildings) and one of 10, 11
or 12 (the heart's stages); the first program's is kept. Group 41 holds the castle's cards, as map geometry in front
of the heart ("The skies": eh02 holds them in its sky). The room has no gate faces and no markers. Room 22 shares its
collision and `eh_03a`, so it is drawn as eh03 too, with Days's `#51` `eh_03ev` left as the game draws it. eh03 glows
(world 18 area 3, flags 0x10).

The World That Never Was's room 6 (`wd_eh#16` `eh_06`, collision `#15`) is drawn as eh06 (`kh2_fifth`; its area file
is in `kh2_fourth`, so `AREALESS`) and collides as it. Days built the walk from eh06 itself (its material `eh_06`).
Its plan is 0.980 times eh06's, not turned, and its heights are eh06's own, 0.05 higher: floors at 0.05, 2.05, 3.55,
4.05 and 6.05 against eh06's 0, 2, 3.5, 4 and 6. So `map_frame` scales x and z by 0.980392, y by 1, and lifts the map
0.05. From above, Days's collision walls lie on eh06's
upright faces a median 0.10 units apart, 74% within 0.25 and 94% within 0.5. Days's gates land beyond walls of
eh06's, so the player would meet the wall first:
- `gate11` (north, the map's z -39.1) stays Days's: eh06's north doorway is open at its floor (y 6 to 14, x -10.4 to
  1.5, the floor running on to z -80); its faces at z -36.9 are the lintel and pillars alone. Named on them until
  2026-12-01, the gate was never reached: the player walked on into the corridor.
- `gate12` (south, z 42.4) is 1.0 past eh06's wall across the corridor (z 41.0 to 41.4).

Each wall is named its gate (`name`), and Days's gate faces are not kept. Exit 12's light wall is 0.2 past its
wall (`place`); exit 11's stays Days's, 0.1 past its gate. The area's map programs set BgFlag 0x401, 0x801 or 0x1001 (group 0 and one of
the heart's stages, 10 to 12); the first program's is kept. eh06 glows (world 18 area 6, flags 0x10).

The World That Never Was's room 8 (`wd_eh#20` `eh_09`, collision `#19`) is drawn as eh09 (`kh2_fifth`; its area file
is in `kh2_fourth`, so `AREALESS`) and collides as it. Days's room is eh09's own, in eh09's place. From above, its
collision walls lie on eh09's a median 0.000 units apart, 98% within 0.25 and all within 0.5, unscaled and unturned.
Its floors are eh09's, 0.05 higher, so `map_frame` is the identity lifted 0.05. Days's gates stand just past eh09's
own walls, too close for the player to be sure of reaching them:
- `gate07` (z 5.6) is 0.19 past the wall shutting eh09's corridor mouth (z 5.41).
- `gate08` (x -13.78, up the ramp) is 0.21 past eh09's end wall (x -13.99).

Each wall is named its gate (`name`). All four of the area's map programs set group 0 alone. eh09 glows (world 18 area
9, flags 0x10).

The World That Never Was's room 2 is built from two models, `wd_eh#7` `eh_10_1` and `#8` `eh_10_2`, with collision `#6`.
It is drawn as eh10 in `eh_10_1`'s place, the other hidden, and collides as eh10 (`kh2_fifth`; area file in
`kh2_fourth`, so `AREALESS`). Days's room is eh10's own, in eh10's place, both floors included. From above, its
collision walls lie on eh10's a median 0.022 units apart, 91% within 0.25, and its floors are eh10's 0.05 higher (0.05
and 11.05). The area's map programs mostly set BgFlag 0x407: group 0, the room on both floors; groups 1 and 2, the
cross-shaped walkway at the floor that Days's walls lie on; and a stage of the heart. Others set 0x807 or 0x1007, or
0x4000000000000405 without group 1 (with 62). Groups 3 to 8 are other states of the middle, with collision of their
own. The exits:
- `gate00` (south, z 21) lies in eh10's open doorway and is kept as Days's.
- `gate02` (the north door, z -20.97) is 0.1 past eh10's wall shutting its doorway, and is named on it.
- `gate03` (the upper floor's east door, x 14.96) is 0.1 past eh10's wall, and is named on it.

eh10 glows (world 18 area 10, flags 0x10) and has no fog.

The World That Never Was's room 3 (`wd_eh#10` `eh_12`, collision `#9`) is drawn as eh12 and collides as it (`kh2_fifth`;
area file in `kh2_fourth`, so `AREALESS`). Days's room is eh12 unscaled and unturned, moved (15, 0, 17), as the
maintainer placed it in game. The area's map programs set BgFlag 0x401, 0x801 or 0x1001: group 0, the
room, and a stage of the heart (all of eh12's collision is group 0). Both exits are eh12's recessed doors, each recess
named its gate:
- `gate04` (z 12.53, the map's -4.47) is 0.37 before its recess (z -4.10; the door at its back, z -3.40).
- `gate05` (upstairs, x 13.39, the map's -1.61) is 0.29 before its recess's mouth (x -1.90; the door at -2.50).

eh12 glows (world 18 area 12, flags 0x10) and has no fog.

The World That Never Was's rooms 9 and 10 are its lift, drawn as eh07 (room 9's model `wd_eh#22` `eh_07_up`, the lift
at its top) and eh08 (room 10's `#23` `eh_07_down`, at its foot), sharing one collision (`#21`) made from eh07: "The
lift", below.

Olympus Coliseum's room 1 (`wd_he#5` `he_02`, collision `#4`), the lobby, is drawn and collides as he01
(`kh2_fifth`; its area file in `kh2_fourth`, so `AREALESS`; `studio/data/kh2_rooms.txt` names he02, the same lobby in
another state; the maintainer chose he01). he01.ard's six map programs all set BgFlag 7: group 0 the room, 1 the south
door's two leaves standing open against its jambs (x 2.0 to 2.3, z 20 to 22.3), 2 the north doorway's shut panel. No
group shuts the south door, and Days's is shut (its gate01 stands there): each leaf is turned a quarter about its
hinge at the room's face (`move_part`, drawing only), its inner face to the room, 0.3 in front of the wall (Days's
door 0.39). Days built the room from he01 at its own heights (walls 16 high, the side blocks 1.2, the south steps 1.0)
but narrower and shallower, measured on the two drawn models' upright faces: its walls at x +-19.62 (he01's +-22),
0.892 everywhere across (the blocks' and steps' edges too), its two ends 0.89 as deep and the floor between them
22.29 long for 23.98. The map is squeezed across and along (`stretch_scale x 0.892 0`, `stretch_scale z 0.89 0`),
then the floor between the ends drawn out evenly (`stretch z -7.111 0.948 over 21.342 drawn`: its pictures drawn out
with it, as the squeezes' are; carried on, the north portico's columns' slid along them); a moved part is left alone
by the stretches, so the leaves are put and sized where they take the hinge. Days's floor (its collision) is at 0.16,
he01's at 0, its walls and blocks starting at 0 in both: `map_frame 1 1 1 0 0 0 0 0.16 -5.91`. Days's walls lie on the stretched
he01's a median 0.18 apart, 60% within 0.25 (the rest the outside window ribs, seven pairs in Days, nine in he01).
Walked offline, both exits are reached. The 54 cutscene shots of the room (`ev/HE.p2`) frame the same
things on both, none with the map in the camera's way (at most 7% of a view within 12 units of the camera). he01's
large statues are its own, in Days's statues' place (Days draws them in `he_02`, which the map replaces): their
bodies group 0, their legs pieces (BOB 0 to 3), which the squeezes size about their feet as they do the room (unsized,
the legs stood apart from the bodies). The leader boards, which the player examines, stand elsewhere in Days (its
`rank00`-`rank03` faces): its three west boards 2.723 wide with their frames at x -15.82, -12.65 and -9.56, its east
board 8.965 wide at 12.40, where the squeeze leaves he01's at -16.5, -13.38, -10.26 and 13.38. Each is moved there
with its frame (`move_part`, texture 10 the frames), the east one with the three boards behind it and its ropes,
sized across to Days's width and kept at KH2's height. The map PAX's element 0 (block 1, at room z +40) is the dark
portal past the south door, KH2's way out; Days's door never opens, so it is not started (`effect_off 0`).

Room 2 (`wd_he#7` `he_04`, collision `#6`), the trophy room, is drawn and collides as he04 (`kh2_fifth`, its area
file in `kh2_fourth`: `AREALESS`). he04.ard's map programs set BgFlag 1 or 3: group 0 the room, group 1 the closed
sign across the north doorway (two draw entries, 284 triangles). Days draws its sign as a model of its own
(`wd_he#8` `he_close`) and only in some missions, so group 1 is linked to it (`group 1` in its settings) and left out
of the map's `groups`. Days built the room from he04 about twice as large, measured on the two drawn models: its walls
at x -9.84 and 9.93 (he04's +-5), z -9.68 and 10.55 (+-5), the north passage 0.51 longer; the skirting (0.75) and top
band (0.75) as he04's, the brick wall between them 1.83 higher, the ceiling at 9.42 (5.25). The things in it are he04's
size: the corner columns, the alcoves (Days's 1.05 deep and 1.76 high, he04's 1.5 and 1.5), the braziers, the trophies,
the stool, both doors. So the room is opened between its walls and the ceiling's middle, not scaled: lines at x +-3.5,
z +-3.5 and z -7.0 in the passage, and y 3.74 (under the band) by 1.5; the map stands 0.19 further south
(`map_frame 1 1 1 0 0 0 0 0 0.19`), where Days's alcoves, braziers and stool are.

Nothing in it may be drawn out. Every he04 picture is clamped to its own (GS region clamp, wrap 2) and each face is one
picture or a part of one, so the stretch's carrying on finds nothing that repeats and drew 408 triangles out: bricks
twice as tall, the palmettes and the braid over two metres, a first version the maintainer rejected. Now:
- the floor (texture 1), the ceiling (6), the bricks (2) and the braid (3) along the walls and the columns' fluting (15)
  upwards keep their size and place (`stretch_still`);
- the bricks repeat every two rows (64 texels, 0.75 here; the joints every 85.3 texels, a third of the picture), so the
  wall is made taller by copies of its 0.75 under the line (`stretch_repeat ... y`), which is why it rises 1.5, not
  1.83 (the band at 5.25 to Days's 5.59). Over the alcoves only 0.74 of wall is under the line: drawn out to 0.75;
- the north doorway and its passage stay at he04's height (`stretch_hold y`: the frame's top 4.5, the passage 4.1;
  Days's 5.06 and 4.51), the wall rising over them as Days's does. Beside the doorway the two rows holding the
  palmettes (the picture's top left, to about texel 96) stay at he04's height too, as in Days: laid along the wall
  (`stretch_lay`), the palmette once and four more bricks on each side turned back and forth (a brick's joints come where
  they were). The 1.5 over them is two copies of the plain rows under them (1.5 to 2.25: `stretch_repeat ... y at 3.75
  from 2.25`); over the doorway the plain rows from a picture to either side (3.5, the joints kept), mirrored about its
  middle. The frame's top (which he04 never shows) is the front's lintel (4.1 to 4.5) laid back onto it (`copy ...
  tilt -90`, 0.4 deep drawn to 0.5), its joints where the front's are; the cornice's underside over the gap is copied
  from the cornice's underside before it;
- the band (3) over the north wall is laid anew from corner to corner as eight of its whole pictures (2.5 each: the
  faces beside the corners; those by the doorway, 1 unit, are squeezed parts), 1.2 percent shorter, so it runs on
  unbroken over the doorway as Days's does. A first version laid two thirds of a picture at a time and showed a seam
  at each; the lay's box stops a thousandth short of the corners, else the side walls' band ends (0.05 deep, across
  the box) were laid at every join;
- the floor's faces about the west alcove each lay the tiled picture a little differently (he04's own); held still,
  they showed seams once the lines opened them, so all are laid as the middle's (`stretch_still ... like`);
- over the south door he04 has only 0.25 of wall: taken out and drawn as the wall beside it, two bricks along and
  mirrored about the door's middle (`copy ... light`);
- the passage's ceiling (bricks along it, each face a different part of the picture) is repeated across its line;
- the cornice's strips (4), whose mitres sit at the strips' ends, are laid along each wall: the middle (with the
  doorway's notch) left in its place, a quarter of each side's opening on either side turned back and forth;
- every piece of wall, band and cornice is lit anew where it ends (`stretch_light`), from he04's own vertex colours
  drawn out with the room. he04 lights its north wall's west half (by the rules board) differently with height, its
  east half the same at every height; copied rows carried their source's light, so the west half showed light in
  steps. Relit on a 0.375 grid, both halves are smooth. Drawn out, the west half's shade about the rules board still
  looked smeared, so its bricks are lit as their mirror image east of the doorway (`stretch_light ... mirror x 0 tex
  2`; the pictures there are already the east's mirrored); the bands keep their own light.
The cornice above the band does not tile upwards (its strips are different parts of one picture), so it is kept as he04
has it and the ceiling is at 6.75, not Days's 9.42; no camera of the room's cutscenes is above 2.2.

What the player examines is where Days has it within 0.07 (the stool, the closed sign) or moved there (`move_part`):
the rules board on the north wall (Days's 2.93 x 1.26, he04's 2.2 x 0.93, sized to it), the two trophies and the
shield and trophy in the alcoves (0.25 to 0.35 nearer the room than he04's deeper alcoves leave them; on he04's sills,
0.15 under Days's). The braziers stay where the stretch takes them, 0.25 deeper than Days's, with their fires (the
map's PAX elements 0 and 1, which no setting moves alone). Walked offline, both exits are reached (0.57
to 0.74 from the gates); the 78 cutscene shots of the room (158 views) frame the same things on both, none with the
map in the camera's way or a hole in it.

Rooms 0 and 3 to 11, the arena, are drawn and collide as he00 (`kh2_fifth`, its area file in `kh2_fourth`:
`AREALESS`). Days's room models are he_00 (`wd_he#3`: rooms 0, 5 and 11) and seven of it with platforms on the ring
(`#10`, `#12`, `#18`, `#20`, `#22`, `#24`, `#26`: rooms 3, 4 and 6 to 10); the collisions are `#2` (room 0), `#13`
(rooms 5 and 11) and `#9`, `#11`, `#17` to `#25` by twos. he00.ard's map programs set BgFlag 1, 3 or 7: group 0 the
stands and walls, 1 the ring with its four columns, 2 one dummy face; every room draws `groups 3`. Its collision groups
are 0 (the room's bounds), 1 (the ring and columns) and 62 (0x3e), walls about the ring at +-9.2, 20 high (surface
0x1132), which he00's battle programs raise. Rooms 3 to 11 have invisible walls of Days's about the arena (`nohit`, x
-12.68 to 16.36, z -15.88 to 16.01), so their collisions keep group 62 in their place (`groups 4000000000000003`, the
walls 0.4 to 0.7 further out, on the ring's edge); room 0 has none and leaves it out (`groups 3`).

Days built the arena from he00 turned a quarter (`map_frame 1 1 1 90 ...`) and larger, measured on the drawn models from above:
the lines open it between the ring and the columns (the ring's +-9.2 to +-16.53 across and +-14.935 along, the
columns' feet at Days's +-17.81, +-15.95), between the columns and the stands, and draw the stands' rows out to Days's
back walls (29.38 from the middle; the stands' front at 18.81, Days's 19.15). Each part's picture repeats at its own
length (the ring's slabs 6, the steps' blocks 3, the bricks 3, the frieze 6, the plinth 7.8, the slots 2.5), so no
line's length suits them all and nothing is drawn out where a joint would show:
- the ring's top is laid anew on both axes (`stretch_lay ... across`), five slabs a side; its sides' band and the gate
  towers' roof are laid along;
- the stands between their aisles are laid along with four more of their blocks' pictures; beyond the aisles the steps
  are drawn out evenly (`stretch_even`);
- the sand, the bricks and the frieze and plinth keep their size, each plane laid as he00 lays one of its faces
  (`stretch_still ... like`). Every brick or band triangle a line crosses must lie wholly in a box, or it is drawn out
  (smeared): the end walls' boxes start at x 4.3 (beside the gate's pillars) and 3.3 (the door's frame ends at 3.375),
  and a middle box above y 3.85 takes the bricks over both openings (3 to 6 cross the line at 5.45). he00 lays the
  end walls' bricks as one plane (s = x 16384 / 3 m, modulo a picture) and its plinth mirrored about x 0, so the
  plinth keeps a box and point per half;
- the three slots in each end wall move whole to Days's middle ones (`move_part`), the columns' pieces with the lines,
  their collision whole with them (`stretch_whole`, since the lines at 9.63 cross their bases).
Heights: Days draws its sand at -0.436 and its ring's top at 0 in every room of the arena (0 and 3 to 11, each room
model's `moyou2` and `moyou1`), and rooms 3 to 11 collide flat at 0 inside walls on the ring. Every room puts he00's
sand on Days's (`map_frame ... -0.436 ...`) and raises the ring (0.2 high in he00) to Days's 0.436 with
`stretch_rise z x -16.6 16.6 0 -15.05 0 -15.0 0.236 15.0 0.236 15.05 0 y 0.1 0.3`, in the model's and the collision's
settings: nothing but the ring's top and its sides' top corners lies between 0.1 and 0.3 there, so the columns, stands
and walls stay; the side band (texture 17) is drawn out with it, as Days's own side band is one row of scrolls 0.436
high. A rise moves laid parts too (kh2_map.cpp `stretch_background`): the ring's top and band are laid. Until
2026-12-10 rooms 3 to 11 put the ring's top on 0 and room 0 the sand, so a cutscene drawn by one room's frame in the
other's stood actors in the sand or over the ring; the frame a cutscene takes is still its stage's
(`kh2_collision::map_frame`, kh2_placements.cpp `stage_member`), then the room the game took up last on that map.

Room 0's exit 3 (`gate03`, a face 1.2 wide) stood 2.1 before the back of he00's doorway in the arena's wall (x 28.30,
its back 28.67), with the arena's floor about it, so the player could walk round it. It is moved to 0.05 before the
doorway's back and centred in it (`keep gate03 ... shift`); its part (mission 302's, 0.96 behind the gate in Days's
deeper doorway) is put 0.02 before the gate (`place`). The KH2 body's sphere (radius 0.9) still reaches the gate
between the doorway's bevelled sides.

Days's platforms are kept where it has them (`keep <shape> tex 16 tint ...`, so their feet stand on the
ring's top), drawn in he00's ring slab
(texture 16, a rimmed stone square as Days's block00 and block01 are). Each model's sides are one shape (block00: `a`,
`floor_24` in `#12` and `#20`, `c`, `f`, `g`, `h`), its tops another (block01: the same names with `_1`, `floor_25`).
Days's vertex colours (tops 1 0.97 0.81, sides 0.81 0.77 0.6 on average) are brought to the ring's top (0.95 0.96
0.82): `tint 0.95 0.99 1.01` on the tops. Days's pictures' edges are inset by 0.0195 (1.25 of their 64 texels), which
on texture 16 (512) cut its dark rim off: `snap 0.03` puts the tops' on the whole picture. The sides, in the slab's
picture, read as the floor; they are KH1's arena blocks' sides (the maintainer's choice): `keep <sides> picture
kh1map/he00_02/-33d05.dds lay 3.7 2 0.0117 0.9375 tint 1.23 1.3 1.67`. The picture (kh1_third's he00_02.img, its HD
page -33d05.dds, 512 by 256, installed by tools/hd/kh2_models.py's KH1_PICTURES) holds four rows of 16 swirls, each row
64 texels from a multiple of 64 (dark under the ledge above, bright at its own). It tiles upwards but not across: its
swirls are about 31.5 texels apart, the gap across its edges 39 and its edge columns differ, so laid whole it showed a
seam every picture. Its columns 6 to 480 (474 texels, 15 swirls, from one gap's middle to another's) do tile.
`picture <file>` draws a kept shape in a DDS of the mods; `lay <along> <up> [<from> <to>]` lays its upright faces'
pictures anew (kh2_map.cpp `lay_upright`): the part from..to of the picture's width every `along` (each face cut at
those columns), the whole picture every `up` upwards. Here 474 texels every 3.7 and 256 every 2: two rows a 1-high
level, a row's top at each level's, the texels square (a swirl every 0.49 rows; KH1's own screen shows one every
0.43). KH1 draws them in the picture's own colour, so the tint brings Days's side colours to 1.
Their collision is Days's (`keep grounds` and `keep walls` in x -9.2 to 13.2, z -11.2 to 11.2). Days's casts meet
the kept walls, but only the body's pass lands a mover (see "The body"), so the kept grounds that name nothing but
surface tags are also floors of kind FLOOR for it (`kKeptGround`, kh2_collision.cpp `make_room`): until 2026-12-05 the
player fell through the platforms' tops while enemies, placed by Days's own ground, stood on them, and until
2026-12-10 through the half of the 3- and 4-high platforms' tops Days tags `nocatch` (a tag was taken for a gate's name).
Placements stand on them too: the room's move puts a place over the map's ground nearest its height
(`RoomMove::apply_standing`), and the kept grounds (`keep_faces` with their `keep_shifts`, by the fit) are added to
the map's for it (kh2_collision.cpp `kept_grounds`). Until 2026-12-05 only the map's were, so a place over a platform
went to the ring's top when that lay within `kReach` (4) of the platform's: mission 0303's area 21 sets four pieces
(4.14) on platforms 1, 2, 4 and 5 high; the 5-high one was out of reach and kept its height, the others were put inside
their platforms.

Room 0 (`wd_tt#2` `tt_02`, collision `#3`), the Usual Spot, is drawn as tt02 (`kh2_first`'s `map/tt02.map`, its
area `ard/us/tt02.ard`) and collides as it, like room 6. Most of the area's map programs set BgFlag 0x1b (groups 0,
1, 3, 4); group 1 is a piece hanging in the doorway (36 triangles drawn, six collision faces across it at x
4.9..5.55), group 2 another in the same place, shown by one program only. The room's one exit, `gate06`, is a wall the
player presses (no `nohit`), at x 4.505 before that doorway; group 1's faces are left out of the collision (groups
0x19: group 1 drawn, not colliding), so nothing stands in its way. Days's drawn room is tt02 at its own size and place:
its upright corners stand on tt02's, a median 0.018 apart, and its floor is the same, so `map_frame` is the
identity. (Until 2026-12-04 the fit was 1.073 with 14 pins, measured on Days's collision, which stands inside its drawn
walls, and cutscenes had a frame of their own.) Walked offline, the exit is reached and nothing is walked
out of. tt02 has two boxes on the oil drum by the doorway where Days's drum is bare and Roxas and Axel's scene
(`ev/EV_TT.p2`'s 21) sets an object of its own (`mi/ob/B4`, 1.376 up; tt02's lid is at 1.371, Days's at 1.375): the
boxes and their shadows are left out by `hide_faces`. tt02 glows (its `arif` record, world 2 area 2, flags 0x13). Its
15 PAX elements are all group 3's.

Room 1 (`wd_tt#4` `tt_03`, `#5` `tt_03_gateopen` hidden, collision `#6`), the Back Alley, is drawn and collides as tt03
(`kh2_first`), groups 0x7 (the area's most common BgFlag; 0x1f in four programs) with group 3, tt03's shutter (76
triangles), linked to Days's shutter: here gate 25's kind-4 part (`shutter1` at 6.33, 1.80, -37.26), its `col_wall`
tt03's group 3 wall. One Days shutter model stands for tt08's group 3 in rooms 6 and 7, tt03's in room 1 and tt07's in
room 5: a `group` model may name several maps, each `map` line followed by its `group` line. tt03 glows (area 3, flags
0x10).

- Its place. Days's drawn room (`tt_03`) is tt03 at 1.2 times its size in every direction, unturned, moved 5 west and 15
  north: `map_frame 1.2 1.2 1.2 0 0 0 -5 0 -15`. Its wall corners, roofs, floors (0 and 1.80 to 1.81),
  stairs, windows and lamp stand on tt03's, the corners within about 0.05 (the room's units times 1/1.2). Nothing is
  stretched. Days's collision walls stand 0.2 to 0.5 inside its drawn ones, unevenly: measured on those (until
  2026-12-04) the room seemed bent, and had a fit by hand, 18 pins and a `cutscene_frame` of its own, all gone now.
- The exits are Days's own, each before tt03's own (`tt03.ard` m_10 to m_13) by less than 0.9, and reached. Days's
  places are not moved.
- The cutscenes (76 shots of `EV_TT` and `EV_S`, compared offline) look the same way past the same walls and windows. In
  three the camera stands outside the room, where Days's one-sided walls are not drawn: `EV_TT` 12's first, inside the
  shutter's pillar, behind tt03's display stand; and two of `EV_S` 7, with a drainpipe and a wall's moulding in the way.
  Those are left out for those shots (`hide_shot`). For `EV_S` 7's other want, ground under the west block, where Days's
  runs on and tt03's stops, tt03's paving is carried on there, mirrored at the wall (`copy ... scale -1 1 1`).

Room 2 (`wd_tt#8` `tt_04_1`, `#9` `tt_04_2` -- its sky and far backdrop -- hidden, collision `#10`), Station Heights,
is drawn and collides as tt04 (`kh2_first`), groups 0xfffc0000407: the area's most common BgFlag (13 of `tt04.ard`'s
31 map programs; a program is a u16 id and a u16 size counting its own header, its commands a u16 code, a u16 count of
32-bit words and the words). tt04's group 0 is the room with all its floors and walls; 30-43 its buildings, drawn alone
(no collision); 1, 2, 3 a triangle each; 20, 21 and 62 invisible walls some programs raise for a fight (16 faces about
the middle, 6 longer), left out. tt04 glows (area 4, flags 0x10). Its exits (10, 11, 12) have thorns and no shutter.

- Its place. Days's drawn room (`tt_04_1`) is tt04 at 1.2 times its size in every direction, in its place and unturned:
  `map_frame 1.2 1.2 1.2 0 0 0 0 0 0`. 148 of its 171 upright corners pair with tt04's, a median 0.006
  apart. The fit of 2026-11-26 (1.182 times, 35 pins, a `cutscene_frame`) was measured on Days's collision; it is gone.
- The exits and places are Days's own. By exit 12 Days's collision closes the corner south of the gate, tt04's leaves a
  pocket one could step round the gate into: those faces of Days's are kept (`keep walls`), nothing drawn for them.
- The cutscenes (147 shots of `EV_TT` and `EV_S`, compared offline) look the same way past the same buildings. `EV_TT` 6's
  shot across the plaza starts inside a bush of tt04's, left out for that shot (`hide_shot`).
- tt04's street (picture 2, the round of the plaza) lies 0.1 under its pavement, 0.12 in the room; Days's floor is level,
  and its cutscenes' characters stood that much over the street. While a cutscene plays the street is drawn again at the
  pavement's height (`copy ... cutscene`); in play the collision is tt04's, the street where tt04 has it.

Room 3 (`wd_tt#11` `tt_04_boss_1`, `#12` `tt_04_boss_2` hidden, collision `#13`) is Station Heights for mission 102's
Guardian: its models are room 2's (the same extents, 30 triangles fewer), so it is drawn as tt04 the same way and its
collision made from tt04 with room 2's frame (1.2 times, in its place). What differs is the fight: three `nohit` walls
of Days's own close the plaza (across the north-west passage, the north-east pocket and the south-west exit's way), kept
beside tt04's (`keep nohit`); tt04's own fight walls (groups 20, 21, 62) stand elsewhere and stay out. Days's floor at
-12.4 under all of it is left out.

Room 4 (`wd_tt#14` `tt_06_1` -- its sky and backdrop -- hidden, `#15` `tt_06_2`, collision `#16`), Tram Common, is
drawn and collides as tt06 (`kh2_first`), groups 0x557 (the area's most common BgFlag, five programs: 0 the room, 4 the
panel closing the raised north way at z -37, 8 its pieces about the room). Group 5, what stands behind that panel, is
shown only by the one program that leaves group 4 out (closed or open, not both).
tt06 glows (area 6, flags 0x10). Its exits (2, 3, 4, 5) have thorns, no shutter.

- Its place. Days's drawn room (`tt_06_2`) is tt06 at 1.2 times its size in every direction, unturned, moved 9 east:
  `map_frame 1.2 1.2 1.2 0 0 0 9 0 0`. Its streets and plazas are as wide as tt06's; what stands apart
  is tt06's own relief on walls Days drew flat (0.64 at most: the south bay's west wall, 0.3 to 0.6 on the west terrace).
  Nothing is stretched. The fit by hand and 39 pins of 2026-11-26, measured on Days's collision, are gone.
- Its floors are Days's at the same scale, on the slopes within 0.2; but for the corner before exit 2 (x 14 to 18, z -48
  to -36), where tt06's ramp starts later and lies up to 0.65 lower.
- Walked offline, the ground a player reaches ends at Days's own walls all round, its exits are reached and the barriers
  across the north street (`col_wall99`) hold with tt06's walls.
- Its three cutscene shots (`EV_TT` 50, in the south plaza) show the same walls, the characters on the floor.

Room 5 (`wd_tt#17` `tt_07_1` -- its sky and backdrop -- and `#19` `tt_07_gateopen` hidden, `#18` `tt_07_2`, collision
`#20`), the town's largest street, is drawn and collides as tt07 (`kh2_first`), groups 0x3f17: one of `tt07.ard`'s
programs (the commonest, 0x3f0f, has the shutter, 3, in 4's place). Groups 0 and 8 to 13 are the town (in every
program), 4 a stall Days built too (its meshes on the same ground), 1 and 2 a triangle each; left out 5 (inside the
stall, one program), 6 (a triangle drawn, but 358 collision faces: invisible walls KH2's events put up across ground
Days walks), 7 (small pieces on walls, only in the event programs), 15 to 59 (in no program) and the fight walls 61 to
63. Group 3, tt07's shutter (76 triangles), is linked to Days's shutter (gate 14's kind-4 part) and named the room's
`col_wall`. tt07 closes its own west passage with a wall that
stops the player (surface 0x172) about 2 units behind where gate 13 lands, so the exit is met first. The collision
made from it is 575,172 bytes (3113 walls), 7 times the game's largest; the heaps take it (docs/RUNTIME_MAP.md,
section 19). tt07 glows (area 7, flags 0x10). Its exits (13, 14, 15, 16) have thorns; 14 has the shutter.

- Its place. Days's drawn room (`tt_07_2`) is tt07 at 1.2 times its size in every direction, unturned and in its place:
  `map_frame 1.2 1.2 1.2 0 0 0 0 0 0`. The walls stand within 0.7 of Days's, what is apart being
  tt07's own relief, but for the two places below. The fit of 2026-11-27 (1.2 times too, 0.04 off), its 103 pins and its
  `cutscene_frame` are gone.
- Its floors. The street is Days's. tt07's middle and east roofs lie about 0.6 lower behind their raised edges, where
  Days's are level with them; the bridge (x 0 to 5, z -13 to 0) lies about 0.5 higher, the south passage's slope past its
  roof (z 31 to 49) up to 0.6 higher, and the roof at x 26 to 37, z -5 to 2 is cut otherwise. The places take the map's ground there.
- Two places put on Days's (the maintainer's choice, in place of moving mission 106's shadow globs): the east tower's base
  (under its balcony, x 25.2 to 26.4) stood 1.2 before the wall Days built plain, where a glob hangs (26.3, 4.8, 1.165), and
  its face is level with the tower's (`stretch_warp`); the low passage's floor north of its roof (z 15.7 to 25.2) lay level and
  then dropped, where Days's slopes all the way, up to 0.54 under it, and a glob on the wall over it (24.5, 4.5, 20) then
  took its height from that floor (`stretch_rise`; what hangs keeps Days's height since, docs/KH2_MAP_ROOMS.md). Both globs now stand at Days's places with no `place` line.
- The cutscenes (54 different shots compared offline) look the same way past the same walls. `EV_TT` 80's character stands
  on the middle block's roof at Days's height: the roof is drawn level with its edge while a cutscene plays (`copy ...
  cutscene`), which `EV_TT` 15, 78 and 81 also see.
- The shutter. Its wall (`col_wall14`) and its bars stand at z 57.43 to 57.51, Days's shutter at 57.18 and the exit's face
  at 57.52. Open, the doorway shows tt07's own passage, as Days's `tt_07_gateopen` does. Room 1's is the same on gate 25.

Room 8 (`wd_tt#28` `tt_13` -- the forest and its sky in one model --, collision `#29`), the forest, is drawn and
collides as tt13 (`kh2_first`), groups 0xfe1: every one of `tt13.ard`'s six map programs sets it (0 the forest, 5 to 11
its plants, trunks and canopy; all the collision is group 0's). Days built it tt13 times 1.2, unturned and unmoved: 26
corners of its trunks and walls vote for that, no other place over 15. Every tree of Days's stands on one of tt13's: the
one mission 107's Tt Leaf (and mission 2000's) sits in at (0.8, 14.5) too. tt13 has more trees than Days; they stay (the
maintainer's choice), but nothing may stand in one: mission 113's box (Days 10.47, 19.61) did, so that tree and the one
beside it are moved back toward the forest's edge, the tree behind them and the bush at its foot out of their way
(`move_part ... joined`). The collision's `move_part` takes along what stops attacks, each tree's own; the wall that
stops bodies runs along both and the tree west of them, which stays, so a new one follows them as drawn (`drop ...
bodies`, `fence`). No trunk crosses another. The ground rises
and falls otherwise than Days's (a median 0.4 apart): places keep their height over it.

The exits are tt13's own (the maintainer's choice, 2026-12-04: Days's own were tried). Its exit triggers (`tt13.ard`'s
spawn points `m_10` and `m_11`: boxes about x -28.5, z 13 and x 12.5, z -22, 13 wide across the north path) lie on its
invisible walls (surface 0x172, x -28.5 across z 10..15 and z -22 across x 7.5..18.5), and the settings name those walls
`gate17` and `gate18` (`name`): pressing one takes the exit (`Ov022_TrackWallPress`: a wall whose record has tag 1), a
gate turned off blocks (`Ov002_ConfigureGateFromPeerRow`). Days's own gate faces are then not kept: its north path runs
7 further than tt13's, where the trunks beside it have no back (some eight seen through from there) and the ground climbs
3 more than Days's. The camera passes the named walls (`camera_passes`) to tt13's own walls for it, 3 behind. Days's
walls that open (`col_wall`) are kept. Exit 17's thorns and light wall stand 0.25 before its wall (`place`). Exit 18's
arrival points stand in Days's formation about tt13's own entrance points (`m_00`, x 11.5..13.5, z -18.5..-19.5), mission
151's box as far behind them as in Days, the barricade (`#30` `tt_13_barricade`, gate 18's part, the game's own model) as
far from the gate's middle as in Days (`place`). The arrival points stood up to 0.34 over the forest's coarse sloping
collision in Days; on the map they stand on the floor (KH2_MAP_ROOMS.md, "Pins and heights"). tt13 glows (area 13, flags
0x10). Its exits (17, 18) have thorns; 18 has the barricade.

Its cutscenes (41 shots compared offline) are placed for Days's ground and trees:

- `EV_S` 168 raises the room model 1.081, which put tt13's ground over the camera and 1.6 up its characters: the map is
  drawn 1.631 lower there (`scene_rise`). The other scenes' characters stand on tt13's ground within 0.1 as it is.
- `EV_TT` 27 begins 0.05 over the ground, a hump of it across the corner, swings up through the treetops, where tt13's
  leaves hang lower than Days's, and flies up the north path, into tt13's steeper ground. The map sinks or rises with the
  camera (`shot_rise`), which is as if the camera's path were bent: nothing else is in those shots.
  The ground before the mansion, 32 wide under trees 60 wide (the sky's), is carried on to both sides (`copy`).
- `EV_TT` 82 begins behind the forest's south edge, inside trees Days lacks: three left out for it (`hide_shot`).

Room 9 (`wd_tt#31` `tt_14` -- the mansion's forecourt and its sky --, `#32` `tt_14_close`, collision `#33`) is drawn
and collides as tt14 (`kh2_first`; the maintainer's choice, hb32 until 2026-12-14). tt14 holds hb32's triangles where
hb32 has them, at the same places, and more: the courtyard's collision, tree rows down both sides of the courtyard, a
wider far ring of tree cards, and its gate twice, shut (group 2, with its chained lock, group 3) and open (group 1).
Drawn with groups 0x3fc1d, the BgFlag of `tt14.ard`'s map programs 0x1 and 0x82 (the others' 0x3fc13 draw the gate
open); group 5, a part of the mansion's front, is in neither. Its collision takes 0x400000000003fc1d (programs 0x7f and
0x80 add group 62, the exit wall): group 2's walls shut the gate, and group 61 (a wall behind it, in no BgFlag) is left
out. Days's room is the forecourt, its north wall the fence and `tt_14_close` the fence's closed gate (hidden: tt14
draws its own, locked). tt14 glows (`03system.bin`'s arif, world 2 area 14, flags 0x10). Every setting below carried
over from hb32 unchanged but for tt14's texture numbers (hb32's grass and soil 1 3 13 14 31 12 are 1 21 20 11 10, trunks
28 are 7, tree cards 30 are 8 and 14, bushes 33 are 12, tufts 17 are 9, far cards 27 are 6, their box made wider):
the forecourt's trees, bushes and copies were checked to be hb32's, triangle for triangle.

- Days's drawn mansion, porch, statues, fence and pillars are hb32's at 0.9008982 on every axis, not turned, 21.967 to
  the north: 132 of Days's 159 upright corners there within 0.3, a mean 0.09. (Until 2026-12-04 the room was fitted by its
  walls: a scale of 0.754 with ten pins, and a frame of 0.87 by 1.67 in cutscenes.)
- Only the forecourt past the fence differs: 29 deep in Days, 16 in hb32 at that scale. It is drawn out there alone
  (`stretch ... over`): its straight sides from 7.2 to 13.2, its funnel from 4.5 to 11.5. Both kerbs then follow Days's
  (within 0.5 on the west, 1.2 on the east), and the narrows, the exit, the path and the forest are moved whole by 13.
- Nothing that grows is drawn out: each tree and bush is moved whole (`each about`). hb32's trees are one tree at eleven
  sizes, a trunk and about 104 loose cards, and reach into each other: 26 of their 1132 cards are nearer another tree's
  trunk than their own (found by laying one tree's cards on the others'), and moved with it floated between them. So a card
  goes with the trunk it slopes away from (`PieceShape`, kh2_map_parts.h), which is right for all of them.
- Grass and soil keep their size (`stretch_still`, `stretch_tile`). The gaps are filled with hb32's own trees (seven) and
  hedge bushes (thirteen, only between two of hb32's own) again (`copy ... apart`). One big tree has no leaves on the side
  the trees before it hid: turned about and put behind them (`move_part ... joined apart`).
- The exit is tt14's own (hb32's the same), its group 62 wall across the narrows (surface 0x972) named `gate19`
  (`wall 62 gate19`): at Days's z 21.3 to 23.8, Days's gate at 21.1 to 22.0. Every other place (arrivals, mission 151's
  Dire Plants) is Days's.
- Walked offline (hb32), with jumps too: the ground reached ends at the kerbs and the fence all round, and exit 19 is reached.
  The 33 cutscene shots here (EV_S 48, 49, 59, EV_TT 28, 114) need nothing hidden.

Room 11 (`wd_tt#36` `tt_37`, collision `#37`) is drawn and collides as tt37 (`kh2_fifth`, with its area file; all four
of `tt37.ard`'s map programs set group 0 alone, `groups 1`). Days's drawn `tt_37` is tt37 at its own size, unturned,
1.348 further east, 5 lower and 13.906 further south: its upright corners stand on tt37's, a median 0.016 apart, and its
floors 5 under tt37's, so `map_frame` puts the map there. The two differ only at the three shutters
below. (Until 2026-12-04 its fit was 0.999 with 60 pins on Days's collision, and its four exits were named on tt37's own
exit walls, 2.5 to 4.7 past Days's, with their arrival points and gate parts `place`d there.) The exits, arrivals and
thorns are Days's own, where Days has them (tt36 south to room 10, tt03 west to room 1, tt08 north to room 6, tt07 east
to room 5). Walked offline: all four are reached (`gate22` with mission 102's grille open,
as in Days) and nothing is walked out of. The 25 cutscene shots in it match Days's with nothing hidden or moved.
tt37 glows (world 2 area 37, flags 0x10). In `03system.bin`'s `arif`, two u32s (a version, 1, and the worlds, 19)
come before the worlds' (count, offset) pairs, the offsets from the entry's start.

Days's room 11 has three shutters of its own, closed panels in its room model `tt_37` (shapes `tt_37_39`, material
`3702d`, and `tt_37_43`, `3702h`; Days's z -4.2, 17.9 and 24.1), drawn only (no collision of their own, no animation:
the member holds no BTA0, BMA0 or BVA0) and standing on Days's walls where tt37 has a passage north, a sloping passage
and a doorway. A map's model settings keep such shapes with `keep <shape>` (a prefix ending in `*`): `models.cpp`
finds their lists in the game's model (`decode_model_geometry`: a mesh's name and list place) and sends each as the
game's, where the game has them (the map stands in the room's frame), moved only by a `shift` given
(`kh2_map::kept_shape_move`: the current matrix C times B m B^-1 C, B the room model's at the draw's start).
Their walls are kept with `keep walls` (docs/KH2_MAP_ROOMS.md), so the shutters are shut. Mission 102's grilles
(`koushi`, `mo/mo` 57 to 60, actor pieces) are the game's pieces and already moved onto the map.

Room 10 (`wd_tt#34` `tt_36`, collision `#35`) is drawn and collides as tt36 (`kh2_fifth`, with its area file), groups 0
and 1; group 20 (four invisible walls one program raises) is left out. tt36 glows (world 2 area 36, flags 0x10). Its one
exit (`gate20`) leads north to room 11 (tt37).

- Its place. Days's drawn room is tt36 at its own size, unturned, 12.657 further east, 8.6 lower and 9.105 further south:
  `map_frame 1 1 1 0 0 0 12.657 -8.6 9.105`. 108 of its 117 upright corners stand on tt36's, a median
  0.011 apart, its floors within 0.02; the winding south-east passage and the stairs past the exit are tt36's too. The fit
  of 2026-11-30 (1.0045 times, turned 0.75 degrees, 29 pins, a `cutscene_frame`) was measured on Days's collision; it is
  gone.
- The exit, its arrival points and its thorns are Days's own, at the mouth of the north passage (until 2026-12-04 they were
  moved 6.06 up it, to tt36's own exit wall). Walked offline, the exit is reached; the chest, the enemies and
  the starts stand on tt36's floor, as high over it as Days has them over its own (0.4 at most).
- The shutter. tt36's second exit, south-east to tt10 (`m_10`), is a dead end in Days: Days closes that arch with a shutter
  in its room model (`tt_36`'s shape `04_22`, material `3600w`). tt36's own shutter (group 1: a drawn panel and 16 faces,
  shown by four of `tt36.ard`'s nine map programs) closes its north arch instead, the way Days leaves. So the maps' settings
  (model's and collision's) move it with `move_group <group> <from x y z> <to x y z> <turn degrees>` (the map's units:
  `days::GroupMove`, turned about y around `from`, then `from` put at `to`): `kh2_map.cpp` moves the packets of that group's
  draw entries (each packet is listed by one entry) and their boxes once as the map is read, `kh2_collision.cpp` the group's
  ID_ and CH_ faces as they are taken. It is turned half round to face the passage, its front where Days's panel stands
  (z 29.1 in the room, the passage's whole width).
- Its cutscenes name its collision member as their stage, `2:35`, not its model. Their 42 shots of this room (compared
  offline) look the same way; only `EV_S` 132, in the winding passage, needed changes. Its camera starts behind the
  passage's north wall, whose ribs and skirting are two-sided: left out while it is there (`hide_shot`). tt36's walls stand
  out 0.06 to 0.25 in panels and a skirting where Days's are flat, which hid a character past the passage's inner corners:
  the relief of the four walls meeting there is made a third (`stretch_warp`, drawing only).

## The lift

The World That Never Was's lift is one room in Days and one area in KH2 at each end; both ride without leaving it.

**Days** (verified in the decompilation): rooms 9 (record id 7, the top) and 10 (id 70, the foot) share collision `#21`:
a hall (walls at x +-9.24, floor y 0), a corridor at each end, `gate09` at z -26.55 and `gate10` at z +26.55, and
`col_wall09` (z -19.66) and `col_wall10` (z +19.66) across the corridors' mouths (x +-2.62). Their names are 12
characters (`FindEntryByExactName` compares 12: a record's 8, then its next word's 4). `Ov002_SelectLinkCallbacks`
gives rooms 9 and 10 of world `eh` the hooks `Ov020_OpenWallView` (at the field's start) and `Ov020_StepWallView` (each
frame). Open: every `col_wall` on, the entry side's off (room 9: `col_wall10`, room 10: `col_wall09`), the room model's
one animation (`eh_07_up`, `eh_07_down`: joints, texture SRT and visibility, 300 frames) paused at its start, the
trigger marker read (`up` at (0, 0, 7), `down` at (0, 0, -7); radius 0x4ccd, 4.8). Step: the player within 4.8 of
it on the floor plan shuts both walls and plays the animation once; when it has ended the far wall opens (room 9:
`col_wall09`, room 10: `col_wall10`), once a visit. The player is never moved; the rooms' 0x8000 links (keys 99,
98) are their entrances from rooms 6 and 8.

**KH2** (its scripts read from the PS3 build's `BdExecVM` and `YS::TrapTable`; docs/FORMATS.md, "KH2's objects and
their AI"): eh07 and eh08 are the same map (geometry, pictures, PAX, pieces) under other area programs. Collision group
0 is the hall, 1 the +z corridor, 3 the -z corridor, 5 a wall across the +z mouth (z 18.91, x +-2.85), 6 across the -z
mouth (z -19.73); effect groups 7 and 8 stand at the -z mouth, 9 and 10 at the +z, 11 at the middle (scale 10); pieces
in groups 2 and 4 are the shaft's distant scenery (4 y-mirrored). eh07's map program 0 sets 0xc3 (0, 1, 6, 7: the +z
corridor open), eh08's 0x229 (0, 3, 5, 9). Both spawn the lift's objects with their area (spawn lists `m_50` to `m_52`;
argument 0 in eh07, 10 in eh08): `F_EH000` and `F_EH010` (the scenery above and below: object models of 3 bones, 2,890
and 6,504 triangles, kilometres tall, each with an .mset), `F_EH020` (the shaft round the platform, 13 km tall, at the
spawn: eh07 10 m down, eh08 at the floor), `F_EH040` (hidden). Their scripts (each .mdlx's type 3 entry):
- going down (eh07): `F_EH000` as it spawns hides itself and shows 11 and 5; its `down` (after 10 ticks) shows itself
  and 2, hides 1 and 7, plays motion 161 (360 ticks: its bones carried up the shaft, faster and faster). `F_EH010`'s
  `down` starts `F_EH020`'s `fadein` (20 ticks), plays its own motion 161 (the lower scenery rising into place, slowing),
  shows 11 at its trigger and at its end shows 3 and 9 and hides 2 and 6: eh08's groups, the -z exit open;
- going up (eh08): the same mirrored, `F_EH010` showing 11 and 6 as it spawns and its `up` 4 (not 3 or 9) with motion
  162, `F_EH000`'s `up` playing motion 162 and ending on 1 and 7 (not 4 or 5): eh07's.

Then `F_EH000` (going down; `F_EH010` going up) shouts `fadeout` and `show` as its motion ends (tick 370): `F_EH040`
(the hall's shaft, an object of the hall's size; eh07's spawn hides its part 2, eh08's its part 1:
`trap_obj_hide_part`, a subpart's attribute bits 6-10) shows itself, fades in over 60 ticks, waits 180
(`trap_frametime` counted down), enables a unit (173 in eh07, 117 in eh08: the player let go) and is gone. So KH2's
ride takes some 550 ticks, its switch to the other end's surroundings and the white walls' second flash at 340 to 370,
about the middle of what the player sees. Motion id n is the .mset's row n (162 the reverse of 161; the arriving
motion's one trigger, its 0x10 entry, at frame 340); `trap_bg_show`, `trap_bg_hide` (table 4, 95 and 96) set the
map's groups.

**The port**: Days's lift runs as it does (its walls its own: the collision's `wall 6 col_wall09`, `wall 5 col_wall10`
name eh07's mouth walls so, Days's own then not kept); the map follows its room model's animation, which the draw passes
to `kh2_map::begin` (`models.cpp`, the render object's joint animation: 0 until the trigger, 1 once held at its last
frame, length - 1, as `Ov002_UpdatePeerAnimationsAndExit` holds a one-shot that has played; a draw without it keeps the
ride where it was, said once in the session log). Three lines of the model's settings:

```
ride_length 299            # the ride's length in the units the other lines give (here Days's frames: progress x 299)
ride_groups c3 8e3 a29     # the groups before the ride (its animation at 0), as it starts, after (at 1)
ride_switch 17 865         # the groups from frame 17 of the ride on (the last reached while riding)
ride_switch 245 a29
ride_restart 11 237        # group 11's effects started again at frame 237
ride_object kh2map/F_EH000.mdlx kh2map/F_EH000.mset 161 from 17 until 245 play 17 93   # shown from 17 to 245, its
                           # motion from its start at 17 to its end at 93, held outside; `-` and any id: at rest
ride_object kh2map/F_EH020.mdlx - -1 at 0 1000 0 until 245 fade 10   # placed (KH2's world, y down), faded in over 10
ride_object kh2map/F_EH040.mdlx - -1 from 250 fade 30 hide_part 2 fade_out 60   # its model's part 2 left out;
                           # once gone faded out over 60 KH2 ticks of game time
```

Days's ride is not even (the model's own animation, `khdays-studio --export-model ... animations`): its shaft (node
`move1`, 1,200 units) moves from frame 17 to 93, holds, snaps back at 242 to 247 as `kabe1`, `dai`, `ent1` and `ent2`
turn over (245: the other end), and settles by 287 (`move2`). KH2's ride is laid on those phases (the maintainer's
choice, 2026-12-02): the leaving scenery's motion over Days's departure (17 to 93), the arriving scenery's over its
hold (93 to 245), the switch to the other end's surroundings at Days's (245), the white walls' second flash where
KH2's trigger falls in that (340 of 360: 237), `F_EH040` 10 of KH2's ticks after the switch (250) to the end, its fade
and `F_EH020`'s at KH2's speed in Days's 30 frames a second (30 and 10 frames). At the ride's end `F_EH040` fades out
over 60 KH2 ticks of game time (`fade_out`), as its dead action (`trap_sysobj_fadeout` 60, then `obj_leave`) does once
it has enabled the unit; `F_EH000`, `F_EH010` (`fadeout` 0) and `F_EH020` (`obj_leave`) go at once. An object's fades
scale its opaque packets' polygon alpha and its translucent ones' corner alpha (their GS blend's source alpha). Room 9: as above, `F_EH010` 161 shown
from 0 to 245 and played 93 to 245; room 10: `ride_groups 229 a69 8c3`, `ride_switch 17 871`, `ride_switch 245 8c3`,
`F_EH010` 162 over the departure, `F_EH000` 162 over the hold, `F_EH040` with part 1 hidden. An object's model and
pictures are read as a piece's (`load_ride_object`: its .mdlx's type 4 and 7 entries, HD pages in `kh2map/<name>/`;
`tools/hd/kh2_models.py` `MAP_OBJECTS`). Until 2026-12-02 KH2's ride was stretched evenly over Days's: first its 360
motion ticks (the switch at Days's end), then its 550 (the switch at 6.5 seconds, KH2's motions crawling while Days's
shaft had moved in 3).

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

A map stands in its room by the room's frame (docs/KH2_MAP_ROOMS.md): its collision settings' `map_frame <sx> <sy>
<sz> <yaw> <pitch> <roll> <x> <y> <z>` (`days::MapFrame`: each axis scaled, turned about z, x then y, moved; the
room's units and degrees). The map is drawn by that frame (`kh2_map.cpp` begin: its pieces and its own effects with
it, as they are drawn through the map's matrix), its lights and the feet's rays find the map through `room_world` (the
map's place, frame and all), and its collision (ID_ and CH_, its shown groups, `move_group`, `drop`, `name`d walls)
is built moved by the frame over Days's own collision, which stays as it is: Days's exits, `col_wall`s and markers
where Days has them. The room's places keep Days's floor plan but the settings' `place`d ones, which are about the map
(a gate's thorns and arrival points with its `name`d wall) and go where they say; each other one's height over Days's
ground is put over the map's ground under it, what hangs over 2 up keeping Days's (`RoomMove`), because one frame
cannot put every level at Days's height (tt07's upper level stands 0.56 under Days's, its lower 0.6 over: its arrival
points would stand under the floor). The room record's heights do not move. Until 2026-12-05 an Enhancements option
(KH2 scaled maps) could draw the maps at KH2's own size instead, the rooms' places moved onto them by a fit and pins;
it was retired, and with it a third copy of the world's archive.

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
draw (the port's `Packet::no_shadow`: docs/CHARACTER_SHADOWS.md)
and its bits 1-5 are its UV scroll (`ANM_UVSCROLL` index + 1, 0 none). `kn::ModelBG::drawCommon` (PS3 0x11ef40)
reads `(word >> 1) & 0x1f` and scrolls by `AnimationWork::find(..., ANM_UVSCROLL, ..., that - 1)`, but only when the
texture's CLAMP u mode is repeat or region repeat (0 or 3). The port read bit 1 as a flag and bits 2-5 as the index
until 2026-12-01, which is the same only for index 0 (tt08's). In eh02 and eh03 most scrolling packets stood still or
took another's speed, eh02's sky clouds (0x1a, 0x1c, 0x5e: 12 to 14) among them. Row +6's bit 0 is its specular. tt08: 41 of the
background's 1,666 packets are of the alpha pass, mostly opaque pictures faded by their vertices' alpha (0 to
0x80), two added; three pictures of the opaque pass (2, 45, 56) are three quarters texels of alpha 33 to 127, kept
whole by the test. The sky SK0's packets 0-3 are of the alpha pass (1 added), 0 lying on 6.

The port draws the opaque pass as its own polygons, solid, each picture's texels kept or dropped as the test would
(a texel times the packet's vertex alpha over 16 of 128), and the alpha pass after everything opaque as KH2 effect
triangles (`khdays_g3d_effect_polygon`: the GS's blend, in the order sent, keyed for the pictures between game
frames; `KHDAYS_G3D_EFFECT_WORLD`: before Days's translucent polygons, as KH2 draws a map's alpha pass before its
characters and effects -- drawn after them until 2026-11-27, a map's faded pieces showed over the prizes, effects and
Possessors in front of them; its depth not written, so one of those behind a faded piece shows over it), a little
nearer than they are so that one on an opaque surface shows as KH2's GEQUAL shows it.

The game draws with the Z buffer (`main.c`'s SwapBuffers 1 each frame), where the port lays all of a mod's polygons
past its far plane at one depth. Days's near plane is 0.025 (docs/KH2_CAMERA.md), so z / w passes 0.999 about 44 units
out. While a KH2 map is drawn (`KHDAYS_G3D_KH2_MAP` or a sky in the list: `kh2_far` in both shaders' constants), a
pixel past z / w 0.999 takes its depth by its own distance. The depth runs from 0.999 to 0.9998 by w^-1/4, from
2^5 to 2^20 units (`shaders/g3d_polygon.hlsli` `polygon_depth`), for every polygon but the screen layer's (the HUD's,
the markers', orthographic ones'). Days's own far polygons are included, so they sort by distance with the map; the
map's alpha pass is a step nearer. A step is 0.03 units at 50 units out, 0.07 at 100, 0.55 at 500, 1.3 at 1,000, 10 at
5,000.

Until 2026-12-03 it ran by the log of w (a step 0.08 at 50, 0.15 at 100, 0.8 at 500, 1.5 at 1,000, 8 at 5,000), the
alpha pass 8 steps nearer as it is under 0.999: 0.6 units at 50, so from bb07's west end its east window's panes (of the
alpha pass, 0.02 to 0.29 behind their curtains) showed over the curtains.

Since 2026-12-14 the native renderer (the default) tests the world by KH2's own depth instead, while a KH2 map is drawn
with the Z buffer; the band above is left to the compute renderer (`KHDAYS_3D=compute`) and to the depth the DS's fog,
edge marking and lens flares read (the attributes target, unchanged). KH2's camera (`kn::Camera::init` 0xda0e0) sets
`kn::Projection::set` 0xd9370 a near plane of 1 and a far of 4,000,000; `Projection::set` raises the near to
`g_NearHosei` and holds the far to `g_FarHosei`, and `Axa::ViewProjectionMatrix` 0x59ec80 makes the depth z = F / (F -
N) - F N / ((F - N) w), 0 to 1. `dk::Area::start` 0x43200 sets `g_NearHosei` by area (1,000 x world + area, the worlds
in `WORLD::table` 0x7e95d8's order): 12 for eh29; 16 for eh17, eh06, eh04, mu07 and al10; 32 for al14 and he03; 8 for
eh28, eh27, eh23, eh18, eh16, eh12, eh11, eh10, nm01, hb27, hb01, tt14, tt05 and tt04; 4 elsewhere, tt07's included
(di01's event patch returns before it: 4 assumed). `kh2_map.cpp` `kh2_near_of` reads the map's name for it and sends
both planes in w's units (`khdays_kh2_map_depth`, `frame_package.h` `kh2_depth`). Its steps are about 1 / w: 2.5 to 25
times finer than the band's from 150 to 1,000 units out, where tt07's thin ledges and flat signs fought.

- A map's polygon (background, pieces, alpha pass) takes it by its pixel's own w, F' - K / w, computed in the shader
  (`gpu_native3d.c` `kh2_exact`: not the rasterizer's), the alpha pass at the opaque pass's depth as in KH2. So does any polygon
  past z / w 0.9999, where `g3d_geometry.c` lays a mod's z (a sky's at its distance). A KH2 unit's w is the map's clip
  w row's length.
- Every other polygon of the world takes it by its own z / w. The frame's z / w is A + C / w (z's clip row A times
  w's plus C: `kh2_map_fog.h` `khdays_kh2_depth_line` reads both from the matrix the map is sent with) and KH2's depth
  is a line in 1 / w, so it is a line in z / w, c0 + c1 z / w, exact whatever made each polygon's w. A depth moved by
  z alone stays moved: a PAX sprite's `ZcrctPos` (`kh2_effect.cpp` `correct_depth`), a model link's overlay.
- The screen layer (HUD, markers, orthographic) keeps the DS's depth. A mod's sky not at its distance lies in the
  steps just before 1, its layers in order (`native3d.hlsl` `kh2_sky_depth`), and anything past KH2's far plane just
  before the clear depth, so a sky there still shows behind everything.
- The DS's "equal" passes within 0x200 of z, scaled to KH2's depth by the same line.

A sky at its distance has layer 0xfc in bits 8-15, bit 10 among them: the orthographic bit is read only without
`KHDAYS_G3D_SKY` (docs/RENDERING.md, "Polygon flags"). The first version (2026-12-14) measured the line from the map's
vertices each frame instead, and mixed the list's w (x 4096) with its batches' (the clip w): the line it found was
4096 times too steep, so Days's characters and the PAX effects lay before every wall, the sun's glow and tt07's smoke
stacks among them; the map by w with its alpha pass two steps nearer made the coliseum's laid planes fight its walls.
The second (z / w for the map too) left tt07's far windows fighting their wall. KH2's own depth is no finer: the PS3
build's `resetFrame` 0x25e58 sets SET_CONTROL0's float bit from `DEPTH_FORMAT`, and `setViewport` 0x69dec0,
`setDepthFunc` 0x2c608 and `clearDepth` 0x2a660 reverse the depth (1024 (1 - T)) by `DEPTH_INVERSE` and
`DEPTH_SCALE`, but all three are in BSS (0x811440-0x811448), written by nothing (no store, pointer or name for them):
0, a fixed 24 bit Z24S8 of T, not reversed (`initDevice` sets the surface's depth format 2). What KH2 has is its
order: `dk::OctDrawFile::drawTree` 0xb1bf0 only lists the groups it finds, `kn::ModelBG::setDisplayFlag` 0xf1f20
flags their packets, and the map draws its packets in its own order, so a decal comes after the wall it lies on and
passes the less or equal test whatever the distance (tt07 has 772 faces 0.13 to 8 units before a larger one). The
port drew each octree entry's packets in the entries' order, a window's before its wall's; it now draws the packets
in the model's order (`kh2_map.cpp`, `packet_shadow`). The card's interpolation of the depth between a triangle's
corners also rounds to about its last bit, enough to put a decal behind its wall far out, so a map's depth is the
shader's at each pixel. `khdays-kh2-gpu`'s KH2 depth test makes every corner through a perspective as the game does: characters (a DS
polygon's whole w) before and behind a slanting wall, an effect behind it and one moved before it by z, the alpha pass
on the wall with its own corners shown (the tie), layers 0.1 apart at 150 and 20 apart at 1,500 (past 0.9999), a sun
behind a wall by z and before one by w, and the sky behind all. Its far-out test draws three windows before a
slanting wall: drawn after it, 0.13 KH2 units before it and 20,000 out, none of their pixels lost; drawn before it,
none where KH2's own 24 bit Z (computed beside it) tells them apart; with the wall drawn after them as the alpha pass
(tt07's shading, picture 40, packet 1803, lies on the wall 1 to 4 units behind its windows, packet 496), only those KH2
loses too.

A polygon of a map reads a picture's smaller copies only at texels wholly within its own part of the picture
(`g3d_polygon.hlsli` `hd_blend`), when there are any: a map's pages hold many pictures side by side, and a smaller
copy's texel across two took the neighbour's colour (bb07's rug showed its page's blue along its squares' edges far
away). Since 2026-12-13 a map's DXT5 and plain DDS pages are on the card as their files hold them, with their own 6
levels and KH2's 6x anisotropic filtering (docs/RENDERING.md, "KH2's pictures on the card"): the CPU's copies down to
1 x 1 and the missing anisotropy blurred the maps far away and at a slant. Their opaque pass's alpha test is made
after the filtering, and no longer held to the polygon's own texels: KH2 holds them to none.

Until 2026-12-01 the map's vertices were pressed on the CPU by z / w, (t / (t + d)) into the same band. That needed
3.4 units at 500, 14 at 1,000 and about 350 at 5,000. Being per vertex, it also bent a large far triangle's depth as
it was spread across it, so layers lying close together crossed: the distant Z fighting. The native renderer gives
such a polygon (a corner past 0.999) its depth from the shader, not the rasterizer (`gpu_native3d.c` `far_pixels`).
A map's polygons (`KHDAYS_G3D_KH2_MAP`: background, pieces and alpha pass, not its effects) pass at an equal depth,
as KH2's GEQUAL does (TEST 0x5010d, 0x5001d): of two layers at one depth the later drawn shows, as in KH2.

### The skies

KH2 draws a sky with its own camera (`dk::OctDrawFile::drawSkyObject`, the camera at +576), its opaque pass and
then its alpha pass depth-tested as the background's. The sky writes its depth: `dk::GS_DEF_ZBUF`'s ZMSK is 0 in
`kn::vu1draw_default_env`, and `drawSkyObject` sets its DrawParam `zbuf` to 0x1000070 and `frame` to 0x800D8. Its
camera is the scene's (`calcViewFrustumMatrix`, PS3 0xb1424: `getProjection(1)` and `getCamera(1)`). tt08's SK0 is shells at very different distances: a box about
3.4M units out (packets 6, 7 and 9, 0 lying on 6), clouds to 3M (2), a band at 65k (3), a disc beneath (8) and two
pieces at 40-55k (4, 5); no order of packets draws it right. A sky stays where the map is: `dk::Map::create` makes
each at the origin, unturned, scale 1 (`dk::Sky::Sky`), and `dk::OctDrawFile::drawSkyObject` draws it by that and the
scene's camera. Not every sky is only a dome: tt13's SK0 also holds a ground running out from 363 units and four cards
47 to 94 units out, low over its exits, and drawn around the camera (as the port did before 2026-11-27) they moved with
it, leaving the floor open past the north exit. `kn::g_SkyViewScale` (1, but 0.01 in tt14, set by `dk::Area::start`)
goes with the sky's draw parameters to the vector unit and is not applied. The port draws the skies placed as the
background is, as `KHDAYS_G3D_SKY_DISTANCE` polygons and effect triangles (`gfx/g3d.h`). Each pixel takes its depth
by its distance, as the map's far pixels do (above), and is tested less or equal. So a sky hides itself by distance,
a second sky is tested against the first, and the map is tested against them. A sky's alpha pass keeps its place in the list, after its
opaque pass and before the map (`g3d_geometry.c` `sky_effect`), not after everything opaque as other KH2 effect
triangles are. KH2 draws a sky's two passes before the scene. Its alpha pass writes no depth: `kn::VU1Draw::flush_Alpha`
(PS3 0x117a80) sets ZBUF's ZMSK (`zbuf | 0x100000000`) for every alpha queue. So the map and its pieces cover the sky's
clouds wherever they lie before the sky's opaque depth. Drawn after them, eh09's clouds (SK0 chains 3, 4, 5, 18 and
19, some within 700 units) laid a haze over its turning pieces that KH2 does not have (2026-12-01).

How KH2 queues them: `kn::VU1Draw::draw` puts a background model of subtype 1 (a sky) in `DRAW_QUEUE_SKY_0` or
`DRAW_QUEUE_SKY_1`, by `sky_queue_no_`, and the map's own model in `DRAW_QUEUE_BG`. `kn::VU1Draw::flush` draws sky 0,
queues `kn::clearZBuffer`'s packet, draws sky 1, queues it again, and then draws the BG queue. In the HD build that
packet clears nothing. `kn::invokeVIF` (PS3 0x115020) hands its label, `VIF1_VU1DRAW_CLEARZBUFFER`, to
`kn::send_VU1DRAW_CLEARZBUFFER` (0x11c7a4), which only sets ZBUF, FRAME and TEST back to their defaults and skips the
packet. (`Axa::GX::GXDevice::clearDepth` is called only for an object pass and the frame buffer's clear.) The PS2's
GS would have run its sprite, which is no wider than X 0 here. So the map is tested against the skies' depth:
- a sky's card nearer than a map piece covers it: eh02's castle (chain 5, z -175) and spires (chains 2 and 3, z -151)
  cover its heart (groups 10 to 12, z -202 to -236);
- the dome hides whatever passes beyond it: eh09's turning pieces, whose arms reach about 9,000 and 9,900 units past
  a dome that reaches 3,128 on its +z side.

Until 2026-12-01 the port read the clear as done and drew every sky behind everything.

A map's own effects are tested against all this by their distance too, so their w must be the game's
(`kh2_effects_fit.h` `weapon_camera` gives Days's clip space whole; `submit` then takes 1). Until 2026-12-04 they were
sent with the map's 1/100 again: the picture and z / w were the same, but w was a hundredth, so the far depth put an
effect past z / w 0.999 in front of every far wall. tt07's sun (its PAX's element 0, 235 units out, its halo 11.6 wide)
showed through the town's outer walls, 25 to 115 units away.

The maps' suns carry a T lens flare (`pppKeLnsLpT`; tt07: Md 1, SmplW 4, SmplH 2, Mbk 0). KH2 draws every lens flare
element (columns, flashes, streaks, around the source) with `op_shape_draw`'s flag 0x30, and `SHAPE_HEADER::send` sets
TEST 0x3000d (the depth not tested) for flag 0x10 and puts the default back after: the elements are never hidden by
what is in front, in KH2 as in the port. What hides them is the T line's own test (`pppKeLnsLpTOtFunc`): a
line whose number (`LS_50_KeLns_LpTCnt`) modulo Mbk + 1 is the time's (Mbk 2 at `pppKeLnsLpTCon`, the record's +0x10 on
its key; the time is always 0, `pppKeLnsLpTDraw_0` 0x5accb8, so in the HD build only every (Mbk + 1)th line tests, every
frame) draws a rectangle of 2 x 4 x SmplW by 2 x 2 x SmplH pixels about the source, drawn at its depth
(TEST 0x7000d) and read back, the part seen kept (+0xac) and the brightness times it; another line times its part kept, 1 from `KeLnsLp_Init`.
The port makes the test through the camera's `seen` (`kh2_map.cpp`), that rectangle at KH2's focal lengths (assumed
274.79 pixels across and 448 rows shown 4:3). It is queued in the frame's 3D list (`khdays_g3d_flare_test`: the
rectangle in DS pixels, the source's z / w and w, keyed by the effect run and the line's number) and tested on the
card against the depth the world's 3D drew, characters and all, the HUD's not (`gpu_raster3d.c` `test_flares`,
`flare3d.hlsl`: each pixel seen where the source's depth, as a vertex there would get it, is nearer, the DS's test;
none on the picture, none seen). The counts are downloaded and read when the card is done
(`khdays_host_flare_seen`), a frame or more later: KH2 tests every Mbk + 1 frames and keeps the part in between, so
the answer is the one of the test before. A download's fence is released only at the collect after the one that read
it: SDL cleans a finished command buffer at the next submission, after taking that submission's fence from its pool,
so a fence released as soon as it passed was reset there, and its command buffer, with every buffer it used, was never
let go (video memory filled to the card's limit in a few minutes, and the game slowed down: fixed 2026-12-10). Until the first answer, or when the card does not draw the 3D, an 8 x 4 grid
of rays over the rectangle against the opaque triangles of the map's entries drawn that frame stands in
(`flare_seen`). Until 2026-12-05 the elements were depth-tested and the source always seen.

The map's effects take Days's model-view as their view, and its scale (the room model's; a `map_frame`'s 1.2 for
tt07 in cutscenes) moved their places but not the size of what KH2 builds facing the screen from the source's place
alone (`pppDrawMatrixFront`, the lens flare's elements). Since 2026-12-05 that scale is taken out of the view into
each effect's world (`kh2_map.cpp`), as KH2's view has none; the session log says it once a map (`effects drawn at`).
eh03 is built the other way. Its castle and spires, the same pictures (`-75`, `-125`), are map geometry (group 41,
z -193 to -156) in front of its heart (groups 10 to 12, z -217 to -172), and its sky holds no castle. So there the
castle is depth-tested and covers the heart. eh02's SK0 and tt08's and tt13's are skies by their model header (words
2, 1 at +0x90; the map's is 2, 0), the test `kn::VU1Draw::draw` makes.

## Alpha, scrolling and glow

The PC's HD pictures hold full-range alpha: in tt08 every opaque picture is 255 throughout, DXT5 and
uncompressed alike, not the PS2's 0x80. The port takes a texel's alpha as it is before the passes' rules above. It
had doubled it, after the PS3 build's `Axa::GX::GXDevice::setTextureAlphaDoubleEnable` (for PS2-range pictures).
That made the half-transparent pictures far thicker: 37% of the clouds' texels (SK0's -134) went solid. A packet's UV scroll (`kn::UVScrollWork::play`: its speed
added to an accumulator each tick, `getUValueF`: `(acc * cw / tw) >> 16 & 0xfff` over 4096 of the whole texture)
moves the texture's used region once each 2^28 of it, a KH2 tick (60 a second). KH2 draws its background in its
vertex colours, the room material's lighting not taken, modulated (the picture times the vertex colour over 0x80): the
port drops the room material's colour mode (a toon or highlight room's would take Days's toon table). The HD build
does the same: every 3D draw's vertex program scales the vertex colour by `TexColorScale.x`, which
`RSXDeviceImpl::flushContext` (PS3 0x69f578) makes 1.9921875 (255 / 128) while `m_ColorScale.textureDouble` holds.
`GXDevice::resetFrame` sets that to -1 (true) each frame, and only 2D sprites turn it off for their own draws
(`setColorDoubleEnable(0)`, then 1: `drawLetterBox`, `YW::RECT::send`). So a vertex colour over 0x80 brightens the
picture, to about twice at 0xFF, held to the full colour. The port passes a map's colour to twice the full one, in
both passes, and modulates with it (`polygon_color`'s `KHDAYS_G3D_KH2_MAP` case); until 2026-12-01 the opaque pass
held it to the full one. tt08 has no vertex colour over 0x80; eh02's map has 8 corners over it (to 0x85), eh09's 12
(to 0xff), eh06's 815 in its alpha pass. Pieces are darker than that: eh09's reach 0x34 and 0x76, eh06's 0x2f to
0x62, and they are drawn so dark in KH2 too. The map is drawn opaque whatever the room material's alpha: it is the whole room, and the
model it stands in for may fade on its own (tt08's stands in for Days's sky, `tt_08_1`, whose material fades in over
about 60 game frames as the room is entered). The material is the room model's own, taken at its first shape in that
draw (`models.cpp`; until 2026-11-29 the shape count was not reset for a map's draw, and the map took the material
the last mod model drawn before it left, fading with Roxas as the camera neared him).
The skies take it too (checked in the PS3 build, 2026-12-01): `dk::OctDrawFile::drawSkyObject` draws a sky by
`kn::ModelObj::draw`, the 3D models' path, and nothing about it turns the doubling off. `setColorDoubleEnable(0)` is
called only by the letterbox, `YW::RECT`, the depth of field (`dk::AddDeFocusNear*`), the Gummi Ship's pentagon, one
particle program (`pppKeLnsLpTOtFunc`) and `Axa::GU::GUDevice` status 21, which only the movies set
(`Axa::CMovieTask::_movie_draw`), each turning it back on after. In the port a sky at its distance
(`KHDAYS_G3D_SKY_DISTANCE`, 0xfc in bits 8-15) carries bit 11, `KHDAYS_G3D_KH2_MAP`'s, so `polygon_color` doubles its
range as KH2 does; every KH2 map's sky is sent so (`kh2_map.cpp` `skies.sky`). The flags shared with a sky's layer are read through
`KHDAYS_G3D_IS_KH2_MAP` (C) and `kh2_map_polygon` (the shaders), which take a sky only at its distance: a mod's sky of
layer 8 to 15 (bit 11) was taken for a map's polygon before (doubled colours, the map's depth test, and the raster
renderer's far depth turned on with no map), one of layer 2 or 3 (bit 9) had its texture coordinates read as a screen
picture's, and one of layer 4 to 7 (bit 10) alone kept its layer's depth under the far depth; a mod's sky now always
keeps it, and the alpha pass's -8 (bit 23) is an effect's alone, not a shadow sprite's receiver ID's (fixed
2026-12-01, `mod_polygon_test.c` `sky_layer_bits`).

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
(13,750 ticks), pieces 1-3 on one 2,968-tick loop below. Not yet: a row's group (`dk::ObjEntry::show`).

### Seen through about the player (spot)

A row of flag 1 (a spot) is seen through about the player when it stands nearer the view (checked in the PS3 build,
2026-12-01). `dk::Area::initMap` makes every field map with SpotBlend on (`dk::Map::create`'s `spotBlend` 1).
`dk::OctDrawFile::drawOneObject` sends such a piece to `dk::SpotBlend` in place of its draw when no scene event runs
and its origin's view depth (`calcObjZ`: ObjDrawList +192 by the view matrix, +448) is under the player's
(`dk::Octree::calcSpotSize`, OctDrawFile +0xa14). `calcSpotSize` also makes the spot's square: the player's feet and
200 units over them put on screen, its side 1.6 times that height, its middle the feet's x, its top a quarter of the
side over the head (+0xed4, +0xed8, +0xedc). `dk::SpotBlend::draw` (its constructor's GS registers) draws the queued
pieces into a buffer of their own cleared black at alpha 0 (FBP 0x140), their depth tested and written in the frame's
Z; writes into that buffer's alpha alone (FBMSK 0xffffff), only where a piece drew (DATE, DATM), the mask picture
`dk::mask_tm2` over the square; and lays the buffer over the frame by its alpha (ATST GREATER 1). The mask is 64 x 64,
alpha 0x80 (whole) at its edge to 0x40 (a half) over its middle: within 3 of 0x40 + 0x40 smoothstep(0.25, 1, r), r the
distance from the middle over the half side. eh12: all eight rows (its five pillars) spots.

The port (`kh2_map.cpp`, the pieces' loop): outside a cutscene, the player's place (`khdays_link_position`) into the
map's space by its draw's world undone, its feet and 2 metres over them projected by the map's own matrices; a spot
row whose origin's clip w is under the feet's is sent with `KHDAYS_G3D_KH2_SPOT` (`khdays_g3d_mod_kh2_spot`), its
alpha packets too, and the square goes to the frame (`khdays_kh2_map_spot`, the frame package's `kh2_spot`, the DS's
pixels). KH2 sorts its SpotBlend among the effects (`ryj::EFFECT::Create` 0x2b2e18 makes it a type-4 effect,
`SortEffect` 0x2b1018 orders them largest key first), its key the nearest spotted piece's calcObjZ (`drawSpot`
0xac4a8): so an effect behind a pillar is drawn before it and shows through it. The port's spot polygons go to the
effects' block (`g3d_geometry.c` `into_drawing_order_with`), their key the nearest spotted row's clip w
(`khdays_g3d_mod_kh2_spot`'s order, the same space as an effect's), sorted with the effects, writing their depth
(attr bit 11); both 3D shaders take their alpha (an effect triangle's too) times the mask at the pixel
(`g3d_polygon.hlsli` `kh2_spot_alpha`), after KH2's fog has coloured it, as KH2 fogs a piece in its own buffer before
laying it over. Not as KH2: a piece's faces over one another each blend (KH2 lays one picture), and KH2 keeps a piece
spotted on another camera's list (ObjDrawList +0x10e), which the port does not.

A piece's colour (PS3 build, 2026-12-01): `dk::BgObj::BgObj` starts its colour at 0x80 (neutral), unless its row's
flag 2 takes the colour collision's colour under it. `dk::OctDrawFile::drawModelBase` makes that colour the draw's
`DrawParam.rgba`. `kn::ModelSKL::drawNormal` lights the model only when its header's +8 has bit 0 and the draw has a
`LightParam`; pieces have neither (eh09's and tt08's headers read 3, 1, 0, 0). So a piece is its picture times its
vertex colour over 0x80, unlit, as the port draws it. eh09's two pieces have vertex colours of 0x01 to 0x76, glare 1
pictures (no glow) and no fog, so they are as dark in KH2.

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
                                   # units) kept beside the map's where Days has them: what the map lacks; `walls`,
                                   # `grounds`, `ceilings` for those naming nothing
keep gate12 -14.1 -20.9 -13.9 -19.4 shift 5.5 0 0  # then shifted on the map (the room's units), a gate's own copy
                                   # not kept: a gate behind the map's wall brought before it
name gate18 7.4 -22.05 18.6 -21.95 # the map's faces wholly in that box (the map's, the room's units) named so and
                                   # stopping everyone, as a `wall` group's: the map's own exit wall made Days's gate
solid -23 10 -20 23 13.7 30        # the map's faces wholly in that box (x0 y0 z0 x1 y1 z1, the map's, the room's units)
                                   # stopping everyone, those facing up (normal's y over 0.5) of kind FLOOR, landed on, and
                                   # the camera's too: a floor only attacks meet in KINGDOM HEARTS II
hole z -18.58 -0.01 -14.77 -17.05 1.71 -13.2 gate18   # the walls cut open as the model settings' `hole` cuts them,
                                   # the sides walls; what was in it named so (a gate's wall), or left out when not named
map_frame 1.2 1.2 1.2 0 0 0 0 0 0  # the map put in the room: each axis scaled, turned, moved (KH2_MAP_ROOMS.md)
```

A name is up to 12 characters, as the game's records hold them (`NamedRecord`: 8, then 4 in its next word); a name of
8 also takes the first record whose first 8 are those, as it did when names were read to 8 (`wall 3 col_wall`).

The room keeps Days's form, since Days reads its exits, gates, `sea`/`slide` tags, `col_wall` and markers from the
faces' slots and records; but each face is one of KH2's (`kh2::days_collision_material(f, true)`, `kh2_room.cpp`: left
out when it stops no one -- feet's alone, a ledge's alone -- or is a step; else a ground, wall or ceiling by its facing,
`nohit` a wall that stops characters but not attacks, `slide` a ground of kind wall; a wall within 60 degrees of upright
stops from both sides), joined with a coplanar neighbour only when both stop the same ones (`CollisionSource::keys`),
and a ground's material byte (face +0x83, slot 3) is its KH2 ground kind in Days's numbering ("Footsteps"). The faces
are built over the game's room (`days::build_collision`, `assets/src/days_collision_build.cpp`): its header, markers and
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

Walls are cut to fit the game's wall test (`days_collision_build.cpp`, `game_det`; 2026-12-06). An enemy's wall
push-out (`Ov107_AiState_ResolveContacts`) and a shadow glob's wall (`Ov294_TickEnemyAi`) go through
`Ov107_CollectSphereContacts`, which measures each face's triangles (v0 v1 v2, v0 v2 v3) with `Tri_SqrDistToPoint`, in
20.12 with a 32-bit determinant (`(e0.e0 e1.e1 - (e0.e1)^2) >> 12`). Past 2^31 (a face about 27 units square) it wraps
and the face is missed: tt07's 30-unit wall at x -28.68 was 13.6 from a glob 0.18 from it (the compiled routine, run
offline; halved, 0.18), and mission 106's glob of group 9 fell to the floor. KH2's maps had up to 34 such walls a room
(Days's own rooms a few, mostly grounds, which that routine never reads). So before the build joins triangles into
quads, every wall triangle over a sixteenth of the limit has its longest edge halved, with every wall triangle on
that edge (no T-junction between walls), until none is; a join is refused whose two triangles would be over it.
Grounds and ceilings stay whole; the game's own faces kept (a gate's, a `col_wall`'s) are as it has them.

tt08 into room 6's #24: of ID_'s 368 faces and CH_'s 147, 198 walls stop attacks alone (the visible planters, the
bushes' tops: attacks only, no body stands on them), 76 walls stop characters alone, 55 everyone, 29 floors (24 stone,
5 ground 0), the six steps (0x284: attacks and feet) left out; its shutter's wall (group 3) named `col_wall`, the wall
Days turns on and off with gate 0 (`Ov002_ConfigureGateFromPeerRow`); the exits `gate00`, `gate01` and the markers
`pent00_*`, `pent01_*` Days's, put on the map's ground (KH2_MAP_ROOMS.md). Feet: the KH2 models' IKAdjust
(`models.cpp`'s floor ray) casts into the map's own `ik` faces of the groups shown (`kh2_map::ik_ray`, as
`dk::Octree::intersectLineIk`).

**The body.** In a room made from a KH2 map, the game's movers (the player, party members, a guest's replay, a field
piece's knockback, a scene's actor) meet the map's faces as KH2's characters do (`port/runtime/rooms/kh2_body.cpp`,
read from the PS3 build): the game's own rooms keep Days's code untouched. Its enemies keep Days's own code, against
KH2's enemy faces (below, "Enemies").
- The body (`YS::OBJ::set_clsn`): the first record of type 0 or 4 of the model's collision (`.mdlx` BAR entry 0x17:
  a 64-byte header, then 20-byte records: +0 group, +4 type, +5 shape, +6 bone, +8 x y z, +0xE Hofs, +0x10 Radius,
  +0x12 Height, s16) is one sphere of `Radius`, its centre `Hofs` above the feet. P_EX110 (and P_EX100): type 4,
  Radius 90, Height 90, Hofs 115 -- in the port 0.90 and 1.15 (a KH2 unit is 0.01): the sphere's bottom 0.25 above
  the feet, which is what lets a body land on a slope up to about 38 degrees (cos < 90 / 115 the sphere meets the
  face before the feet do and pushes the body off it: why a bigger player collision makes KH2's own player slide off
  stairs). It is taken for every character mover: the player (owner radius +0x148 0xd00) and party members (0x900),
  Days's own ring for one (`Mover_ResolveFloor`: a radius past 0xd00 is a bigger piece's). Type other than 0 sets
  `CollisionParam::InStatus` bits 29-30 to 1 (`set_clsn`), the capsule mode. A larger piece keeps its own sphere,
  centred its radius above the feet, without the capsule: floors stay in its pass, as Days's sphere contacts keep an
  enemy out of them (`Ov107_QuerySphereContacts_2`), but one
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
  ceiling (upward speed stopped). As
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
- Enemies (since 2026-12-06): Days's own `Ov107_AiState_IntegrateVelocity` (its wall sphere cast, ceiling and ground
  rays) and `Ov107_AiState_ResolveContacts` (its sphere push-out, `prepare.py` scoping it as an enemy's), against the
  faces of KH2's enemy bit 0x20 as the room's blob holds them. From 2026-11-25 they took KH2's body pass instead; Riku
  (eh room 1) hung at an edge after his ground slam there (2026-12-05). The game's compiled code run offline on all 40
  KH2 rooms (tt, eh, he, bb; walkers and fliers of radius 0.3 to 4) found: no walker through a floor; walls crossed
  only by radii under 1 (bb 9/15's west wall, tt 20's east wall, eh 4's slanted rocks; Days's xz-only wall test meets
  a slanted face where its plane crosses y = 0), a few small ones wedged in corners, and spheres of 2 or more resting
  on the he arena platforms' lips (z +-18.5), as Days's own rooms hold its large enemies less often. Not yet judged
  in game.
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

The room's own exits, markers and walls that open stay where Days has them, the map put in the room by the settings'
`map_frame`, and everything else the game places in the room is put on the map's ground:
[KH2_MAP_ROOMS.md](KH2_MAP_ROOMS.md).

**Footsteps.** KH2's footstep sound is `1000 x the character's set + 16 x ground + the step` (`YS::OBJ::footstep`), the
ground the face beneath's first byte (`CollPolygon::m_ground`, `getOnPolygonInfo`'s OnGround; none for 0), every
kind its own sounds. Its kinds (`dk::DbgGround::getGroundName` 0x5dceb4): 0 NULL, 1 STONE, 2 STONE_SP, 3 DIRT, 4
DIRT_SP, 5 SAND, 6 SAND_SP, 7 WOOD, 8 BOARD, 9 CREAKWOOD, 10 LAWN, 11 GRASS, 12 DRYGRASS, 13 WATER, 14 DEEPWATER, 15
SNOW, 16 METAL, 17 IRONWIRE, 18 CARPET, 19 CLOTH, 20 SOFA, 21 ROOF, 22 ROOF_SP, 23 ELECTRIC, 24 ELECTRIC_SP, 25
GLASS, 26 RUBBER, 27 BONE, 28 PAPER, 29 FRAGMENT, 30 LAST (The World That Never Was's floors; tt07's roofs are 21,
Beast's Castle has 27-29).

Days numbers its grounds differently. A character's step asks for the stone archive (`FIELD_ROX_FS_STONE` 2,
`FIELD_13FS_STONE` 0xf) and `Ov022_PlayEntityVoice` swaps it for the ground's by `Ov022_LookUpSlotCue`, its material
byte (face +0x83) indexing `data_ov022_020b2654` (characters 0 Roxas, 5 Sora and 0x13), `_020b2672` (0x11 Donald,
`FIELD_DNL_FS_*`) or `_020b2690` (the others, `FIELD_13FS_*`): 0 DIRT, 1 STONE, 2 WOOD, 3 SAND (`LAST` in world 4, eh:
the context's +0xc is the world, `nLinkMode`, set by `Ov002_LoadWorldLinkResources`, and `data_ov002_0207f0a4` has tt,
aw, he, al, eh ...), 4 GRASS, 5 METAL, 6 WATER, 7 CARPET, 8 BOARD, 9 CLOTH, 10 GLASS, 11-13 none, 14 HASU, past 14 none.
The rival bosses' steps (`Ov259_MapHeldItemKindToAnim` and its four copies) and the event actors'
(`Ov023_ActorResourceId`, the `EV_*FS_*` archives) read the same numbering; 13 alone also splashes a turret's shot
(`Ov299_ProjectileFlightTick`). Until 2026-12-14 the port wrote KH2's kind unchanged (an assumption), so WATER, METAL
and IRONWIRE were silent and DIRT played sand. Now `days_ground` (`kh2_collision.cpp`) turns it into Days's: STONE(_SP)
1, DIRT(_SP) 0, SAND(_SP) 3, WOOD 2, BOARD 8, LAWN, GRASS and DRYGRASS 4, WATER and DEEPWATER 6, METAL and IRONWIRE 5,
CARPET 7, CLOTH 9, GLASS 10, by name; LAST 3, which plays `FS_LAST` in eh, where both games use it (Days's own `wd_eh`
floors are mostly 3: 166 faces, against 92 of 1 and 24 of 10; KH2 has 30 only in its eh maps), and sand elsewhere; NULL
11, silent as in KH2 (11 is DIRT for the rival bosses, STONE for event actors). CREAKWOOD is WOOD (a choice: Days has no
creaking floor). A kind Days has no surface for (SNOW, SOFA, ROOF(_SP), ELECTRIC(_SP), RUBBER, BONE, PAPER, FRAGMENT)
takes Days's own room's nearest ground, what Days plays there.

A room plays only the footsteps it has loaded: `Ov002_LoadPeerIntoSlot` loads, for each bit k of its collision header's
+0x70, kind k's archives (`data_ov002_0207e610`, with the sound's bank and wave archive, `Res_RequestIdPair`), and in eh
(world 4) and mode 7 also `LAST`'s. Every Days room's +0x70 is the set of kinds its grounds use (all 40 rooms read).
Until 2026-12-14 the rebuilt collision kept Days's room's +0x70, so a KH2 floor of a kind Days's room has none of was
silent (tt13's lawn: Days's forest loads only `FS_DIRT`; eh06, eh09, eh10 and eh18's glass). The rebuild now sets it
from its own grounds (`build_collision`, `days_collision_build.cpp`).

## The map's effects

KH2 starts the map's own PAX (type 0x12) with it (`dk::Map::create`): each group shown starts every element of
that group (`ryj::PAX::start_group(group, 1, 2, ...)`), as `dk::Map::setVisibleGroup` does for one shown later. An
element's record (`ryj::PAX::ELEM`, 80 bytes): No +0, Id +2, Group +4, FadeoutFrame +5, BoneId +6, Category +8 (64
bits), Flag +0x10, StartWait +0x14, SeNo +0x18, Translate +0x1c, Rotate +0x28, Scale +0x34. The port plays them
(`kh2_map.cpp`, with the KH2 effects' player, `kh2_fx_play.h`, the PAX's HD pages numbered after the map's models'
pictures in `kh2map/<name>/`) where their records put them (KH2's world axes the room's, as a piece's), stops a
group's when it is hidden. An element's world is its record's turned into the room's axes (F x M, F turning y
and z the other way): the element's own space stays KH2's, as the effects' camera takes it (`weapon_camera`), so smoke
rises (F x M x F had tt08's chimney smoke upside down). Ground effects (a step's dust, a print in sand, a splash) are
started by the characters' steps (below). tt08: elements 0 and 1 of group 0 played; its footprint element
(category bits 0 and 63) is never reached (its floors are ground 1, bit 1).

### Steps

`YS::OBJ::footprint(action)` (0x4e86c8, PS3 build) plays a map's ground effect for a step. It is called by a motion's
trigger 0x13 (`YS::ANMATR::ExecTriggerCallback` 0x4d7ec8: its first parameter the action; trigger 2 is the step's
sound, `YS::OBJ::footstep`) and by `YS::ACTION_IDLE::control` (0x4cfa60: 8/9 on the frame a player stops, still
in its walk or run, and 10/11 on the frame it starts moving from its idle; KH2_MODELS.md, "Steps"). Neither checks who steps: the motions decide (Sora's P_EX100 has trigger 0x13s; Roxas's P_EX110
and the boss B_EX390 have none). What it does:

- Nothing without a map PAX (`dk::Map::isPaxExist`). The object's ground (`YS::OBJ::get_ground` 0x471814: OBJ +0x648,
  the OnGround of the `dk::OnPolygonInfo` at +0x620 that `YS::OBJ::move_at_bg` fills at 0x46fb40 with
  `dk::Octree::getOnPolygonInfo` 0x6ddac, the `m_ground` of its collision's OnPolyId, the face it stands on; 18 when
  its entry's flags have 0x20) gives a Category bit through
  `LS_29_ground_table` (0x72b428), by kind: STONE 1 -> 1, DIRT 3 -> 2, DIRT_SP 4 -> 3, SAND 5 -> 4, SAND_SP 6 -> 5,
  LAWN 10 -> 6, GRASS 11 -> 7, DRYGRASS 12 -> 8, WATER 13 -> 9, DEEPWATER 14 -> 10, SNOW 15 -> 11, ROOF_SP 22 -> 12;
  every other kind 0, and 0 plays nothing.
- `ryj::PAX::search_id` (0x2b5f64) takes the first record whose Category holds both that bit and bit 32 + action,
  and returns its Id; `ryj::PAX::start` (0x2b57e4) starts the first record with that Id (`create` places it at its
  record's place, turn and scale; footprint then sets the place and turn, the scale stays the record's).
- Actions 0-19 are a foot's, even the left: the foot is the model's PART_LF_FOOT (bone id 0x8028) or PART_RF_FOOT
  (0x8029), resolved through the model's part table (KH2_MODELS.md, "The file"), its height replaced by the object's.
  `YS::BG::GetFootPrintPos` (0x40d920) casts from 50 over that to 100 under it (`dk::Octree::intersectFootPrint`
  0x6d454: faces not STEP and either WATER or stopping the player, `dk::OctCollFile::selectPolygon` 0x9096c; the
  nearest the top; `dk::Ray::intersectPolygon` takes a face only from its front); with no face, nothing plays. The
  effect faces from the foot to its toes (PART_LF_TOES 0x802C / RF 0x802D) on the floor plan
  (`YS::MATH::VectorToAngle` 0x4c1168: x the pitch, 0 here; y `atan2(x, z)`). Other actions play where the object
  stands, facing as it faces.
- The Category's action bits seen so far, named after the Sora motions that use them: walk 0/1, run 2/3, jump 4/5,
  land 6/7, idle 8/9 and 10/11, battle 12/13. The step elements sit in group 100 (never started with a group). Maps
  with real ones: bb06 and he00 (DIRT: walk, run, jump, land, battle), he01 (DIRT, its 9th record walk and idle
  10/11), tt13 (LAWN), tt36 (WATER, plus idle 8/9); many maps carry only a marker on ground bit 0 (bb00, bb03, bb04,
  bb11, bb13, hb32, tt03, tt04, tt08, he00's first record), which no ground reaches. hb32's PAX has that marker alone
  (its only record, group 62): none of its steps play, in KH2 as here.
- tt36's water: a canal (x -2200 to -400) whose floor (stopping the player) is WATER 13 at heights 800-820, under a
  WATER-kind surface at 831 of ground 0 that stops no one. The ground is the floor's (a splash), the effect on the
  surface (the foot ray takes water). Its other floors are METAL 16 and IRONWIRE 17 (nothing). Ground kinds by
  name (strings at 0x739680 on): ... WOOD 7, BOARD 8, CREAKWOOD 9, ... METAL 16, IRONWIRE 17, CARPET 18, CLOTH 19,
  SOFA 20, ROOF 21, ROOF_SP 22, ELECTRIC 23, ELECTRIC_SP, GLASS, RUBBER.

The port (`kh2_map::step`, `kh2_map.cpp`) does the same on the map drawn this game frame or the last, the ID_
collision's step faces kept as the map loads, moved as the room's collision moves its own: their group's `move_group`, a
`move_part` holding the whole face (bb06's plaza drawn 1.54 times as large: until 2026-12-14 its stone was left at KH2's
size, so a step on the drawn stone played the dirt plane's effect), then the stretches. Its approximation: the ground is
the highest face that stops the player under where the character stands (50 over to 100 under), not its own collision's
floor (Days's collision moves it); a water surface is no floor (a first cut took it, and tt36's splashes never played).

Who steps and when: only the player's and the party's models (the game's four seats), from a KH2 motion's trigger
0x13s or the model's `steps.txt` (KH2_MODELS.md, "Steps"), whose `stand` and `move` lines give
`ACTION_IDLE::control`'s stop and start prints.

An effect of a map's PAX takes the map's light colour as KH2's do (`ryj::PAX::MANAGER::exec` 0x2b7948, each frame):
its record's flags (+0x10) with 8 set its colour (`ryj::EFFECT::color`, the `pppMngSt::parCol` its colour commands
are multiplied by, `EffectInstance::set_colour`) to the light colour under its place (`set_bg_color` 0x2b6c20:
`dk::Octree::getColorInfo` 0x6ec48 casts from the place 100000 down into the colour collision, colour 0 with no face,
then adds the point lights near it), each byte / 128; with 0x10 and not 8 that colour's grey (0.30 r + 0.59 g + 0.11
b); with flag 1 (copied to `MANAGER` +0x5c bit 0 by its constructor 0x2b5268: bound to an object) the object's draw
colour instead (`set_obj_color`); 0x800 an object's fade. The steps of tt13 and he01 have 0x18 (coloured), tt36's 0;
no map-placed effect of the maps drawn here has either. The port casts from 1 cm over the place (a step lies on its
floor, which a colour face may share) and reads no point lights.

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
value aside (DrawParam flag 2). `ryj::EFFECT` is given the same fog, but its draws do not use it (below). The port draws the map's polygons, its skies,
its pieces and its alpha pass with `KHDAYS_G3D_KH2_FOG` (`khdays_g3d_mod_kh2_fog`) and gives the frame the fog
(`khdays_kh2_map_fog`, the frame package's `kh2_fog`): both 3D shaders fog such a pixel by its own distance (w)
before it blends, in place of the room's DS fog (the map's polygons drop the room material's fog bit while KH2's is
on). Checked in the PS3 build (2026-12-01):
- `kn::VU1Draw::setFogRange` (0x118230) stores the gradient -255 / (far - near) and the intercept 255 far / (far -
  near), so F = 255 (far - z) / (far - near) of the view depth z. `setFogLimiter` keeps it between min and max.
- `dk::MapColor::setup` (0x611f8) and `dk::Fog::checkDisable` (0x60e88) turn fog off exactly when min is 0, max is 255
  (0 read as 255) and the colour is grey 0x80, as `fog_on` does. eh06 and eh09 have no fog by that rule; eh02 and
  eh03 do.
- `kn::DrawParam::setPacket` (0x116770) sets the fog bit on every draw while it is on: the map, the skies and objects
  (pieces) alike. A draw with DrawParam flag 2 takes its own fixed F, `fog[3]`, which is how sky 0 goes unfogged.

The frame's fog is the whole world's, as KH2 fogs its characters too, but never a KH2 effect's (until 2026-12-04 they
were fogged): the PS3 build draws an effect's sprites with PRIM 0x54 (`SHAPE_HEADER::send`) and its models with 0x4b,
0x4c, 0x5b and 0x5c (`op_md_all`), FGE (bit 5) in none of them; the trails' PRIM was not read, they are taken as alike.
It is every polygon but those, the HUD's, a sky's, a sequence's, a marker's and the screen layer's. The screen layer is
what the game draws through an orthographic projection (`MTX_OrthoW`), flagged `KHDAYS_G3D_ORTHOGRAPHIC` as it is sent: the field's
panel (`Ov002_SceneStepPanel`'s `Camera_CommitMatricesEx`: the counters, the markers, `ba/ef/mi_&`'s widget) and the
room change's wipe (`Ov002_ResetViewToDefault`, `Ov002_UpdateSceneFrame`). Fogged, the wipe's quad was grey inside its
black bands and the panel's 3D took the room's fog colour (fixed 2026-12-01).

Two of Days's shots are not KH2's cameras, and the fog is measured for them (2026-12-05, the port's choice, not KH2's).
A lens narrower than 10 degrees (the projection's y scale over 11.43) fogs by how near it shows things: the fog's
distances in w times its y scale over 11.43. he04's Sora memory with Phil shows the upper screen's shot from 1024
units through such a lens, past the fog's end (he04's fog 1000 to 100000 KH2 units, 10 to 1000 of the room's): the
room and its characters all the fog's colour, only the map's fire seen. A view without depth (orthographic: the
projection's w scale 0) is not fogged. The session log says each (`fog in w: ... lens`). The frame package takes the
map's fog with its 3D list (`capture_3d`), not at the frame's start: with the 3D on both screens the game has drawn
the other screen's pass by then, and each screen took the other's fog.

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
KH2 lights no field object otherwise (checked in the PS3 build, 2026-12-01): `YS::OBJ`'s constructor leaves its
draw list's light position (+0x100) empty and nothing sets its `LightParam`, so `dk::OctDrawFile::drawOneObject` never
calls `kn::LightParam::calc` for it (only the Gummi Ship's `gm::OBJ3D` lights its models). `YS::OBJ::draw` makes the
draw colour the object's colour times OnColor over 0x80; `move_at_bg` moves OnColor toward the face's colour at most
16 a channel each frame, and OnColor's alpha only darkens the ground shadow. `dk::MapColor::setup` alone fills the light
colours (from the map). So on a KH2 map a mod's model takes no light of Days's (its material's and the room's four
lights left out, `models.cpp`): its vertex colours (KH2's 0x80 as 255) times the tint. Lit by Days's lights there, the
mods' Roxas was drawn dark on eh12 wherever he stood. Each object's colour moves to a new one by KH2's steps (16 of
0x80 a channel each KH2 tick, `models.cpp` `fade_light`), taken at once by a new object or one unseen for half a second.
tt08: 46 colour faces near the station (colour 1 a shade, 64 5b 58; 2 and 3 near colour 0), everywhere else colour 0
(90 7b 6f: the sunset's warmth). A colour's alpha (3f, 28, 3c) scales the enhanced shadow of what stands on it
(docs/CHARACTER_SHADOWS.md, "Colour and alpha on a KH2 map"). Not yet: the point lights.

## Not drawn yet

The point lights, the texture animations (TEXA: none in tt08), and the
area's script and events turning groups (the groups are the settings' `groups`, `group`).

- **Stealth** (`kn::ModelObj::setStealth`) is a script's on an object (`trap_obj_set_stealth`). (A piece seen
  through about the player is KH2's spot: "Seen through about the player", above; an earlier note here wrongly said
  KH2's pieces had none.) The map's wall tree (`WA_t`, `selectOcclusionFrustum`) culls effects behind walls.
