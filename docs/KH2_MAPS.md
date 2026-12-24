# KINGDOM HEARTS II's maps in Days's rooms

The port reads a KINGDOM HEARTS II map (`map/<name>.map` of the player's 1.5+2.5 ReMIX) as the game runs and draws
it where a Days room model would be (`port/runtime/rooms/kh2_map/`), read with the format library
(`assets/src/kh2_map.cpp`) -- not converted to another format first. What follows is KH2's own reading of the
files, from the PS3 build (`EBOOT.ELF`, its names), checked on tt08; what the port does not play yet is listed last.

## In the HD pack

`tools/hd/kh2_maps.py`'s `MAPS` copies each map and its HD pictures into the mod's `kh2map/`: `kh2map/<name>.map`,
`kh2map/<name>/-<n>.dds` (`installer/hd_inputs.txt` lists them); KH2's area files are not read. A room
model that a map takes the place of has settings beside the mod's other models,
`graphics/<file>/mdl/<model>.kh2map.txt`:

```
map kh2map/tt08.map   # the map drawn in this model's place, from the mods' root
groups 67             # its groups shown (hexadecimal, bit n group n: the area's BgFlag); all when not said
hide                  # (instead of map) nothing drawn in this model's place: another of the room's models has it
room_frame 0.855548 -0.158 0.3582 -0.0450 0.2865   # (with map) the room left where the game has it, the map drawn
                      # into its frame by this fit (the room's onto the map's) undone
map_frame 1.1 1.1 1.2 0 0 0 0.4 0 -0.3   # (with room_frame) the map put by this frame in its place, in every mode
                      # (scale x y z, yaw pitch roll degrees, place: days::MapFrame; the studio's Map fit saves it)
fog_limits 185 200    # the map's fog kept between these (0 to 255, how much of its own colour a thing keeps) in place
                      # of the map's own: what KH2's own events in the room set (The World That Never Was's room 0)
hide_faces -4.1 31.45 -19.35 4.1 35.1 -18.85 0 0 -1  # the background's triangles wholly in this box (the map's
                      # units), facing within 60 degrees of the direction when one is given, not drawn in this
                      # model's place: taken out as the map loads, for every shot (The World That Never Was's room 0's chairs);
                      # `... tex <n> ...`: those textures' alone
scene_rise 1.081 -1.631                        # drawn that much higher while a cutscene has the room model at that height
shot_rise z 10 -5 -39 21 8 -20.5 -2.5 0        # ... while its camera is in the box (the room's units): by the first at the
                                               # axis's low end, the second at its high end, evenly between;
                                               # the parts of the map drawn in objects' places (`prop`) go with it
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
                      # bend keep their shape (Twilight Town's room 9's forecourt); `over <length> squeeze`: that
                      # length made `by` shorter, what lies past it moved back (`by` under the length: Wonderland's
                      # room 0's landing, KH1's 0.6 wider than Days's)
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
                      # (`... like <x> <y> <z> tile <w> <h>`: that laying made whole repeats to a tile w along the wall
                      # and h up, as it is at the nearest corner of a grid of them from 0: KH1's walls lay each tile a
                      # little short of one repeat, so one laying taken from a tile drifts from the next's; Bizarre Room)
                      # (without `like`, each corner its own: the source triangle's picture where the corner comes to
                      # lie, coplanar with it and of its picture, by whole repeats nearest its own moved on by its
                      # growth; else its own moved by its growth; then a picture's corners on one plane at one place
                      # made one: a timber's corners met at slightly different pictures, a hairline seam)
stretch_hold y -1.55 -0.5 -8.05 1.55 4.55 -4.45 tex 2 4   # (`stretch_hold <x|y|z> <box> [tex ...]`) the triangles
                      # wholly in the box left by that axis's lines (moved by the others): a doorway kept at the map's
                      # height while the wall rises over it (the Coliseum's room 2); drawing only
shut 0.25 0.65 -7.01 0.78 1.41 -6.99   # a flat box (its thinnest axis the plane) covered by two faces laid as the
                      # largest face beside it holding one of its corners (its picture, colours and packet carried on;
                      # a corner meeting one of that packet's takes its exactly), before the parts move and the
                      # stretches: a hole whose picture still has what was cut out painted on (KH1's keyhole under the
                      # Doorknob, its plate hidden with `hide_faces`); `offset <d>` after the box moves the new faces
                      # d along the plane's axis (behind a frame that covers them). A hole one face's edges ring round
                      # (inside one face's plan) is shut too
                      # (`... poly <u> <v> <u> <v> ...` last: a convex polygon on the plane, its other two axes x before
                      # z, in place of the rectangle; fanned from its middle, each triangle laid wholly as the face of
                      # the picture holding its outline edge lays it, so the edge meets that face exactly: the giant
                      # door's hole round the miniature's Days-sized frame, its exit left open; Bizarre Room)
                      # (`... frame <u0> <v0> <u1> <v1>` last: the rectangle but for that one inside it, its four sides
                      # laid as one surface with the floor about it: the Captain's Cabin's floor round its trapdoors)
game_shapes mi/wd/wd_pp:11/mdl/pp_05 0.7692 90 90.38 -6.15 17.95 but -62.6 -0.8 -122.1 -37.4 12.3 -96.9 tint .55 .57 .64 shapes rock04
                      # shapes of one of the game's own models (`:` for the `#`), read from the player's game data as
                      # the map loads: its size, its turn in degrees, its place (the map's units), then optionally `box
                      # <x0> <y0> <z0> <x1> <y1> <z1>` (only what is wholly in it, the model's units), `but <6>` (not
                      # that; several), `solid` (a flat card's painted shapes made ten-sided bodies; then `skin
                      # <shape or file> <size>`: wearing that shape of the model's picture, or a mods' picture
                      # (`bbsmap/pp01/pp_ro10.dds`: a name with a /), one so many of its units wide, in the
                      # card's colours row by row, where the card's few texels would lie as big as houses), `both` (drawn
                      # from both sides), `ground` (stood on: shadows fall on them), `foot <share>` (the lowest share of their pictures,
                      # to 0.5, takes the rows over it, mirrored: Days's sea painted along a rock's foot), `tint <r> <g>
                      # <b>`; last `shapes <name> ...` (its shapes or their materials)
wear 05rock03 bbsmap/pp01/pp_ro11.dds 1 2 joined   # the game's texture of that name, on every `game_shapes`, as
                      # another game's picture: laid where the game's is, so many times across it and down it (1, 2 or
                      # 4; 1 1 when not said), as light row by row as the game's own (its colour too). `joined`: the rim
                      # along its top is not repeated down it. In an object's settings beside `tint`: on that object
                      # while its `room` is drawn
edge bbsmap/pp01/pp_cl02m.dds 2.6 4.85 rock00 rock02   # where a side of the `game_shapes` meets one of these tops from
                      # below, the top's rock broken unevenly over it: a picture solid along its middle row and clear
                      # above and below, its middle on the edge, so wide a time round and so tall (the map's units), in
                      # the top's colour; smaller on a rock whose sides are shallow (a pit's). Birth by Sleep's way
                      # (its pp_cl02m over pp_cl00 and its cliffs)
waves 56 9.5 1.15 5 8.2 2.75 rock01 rock02   # the map's own two wave strips (KH1's ship's: one up its hull, one on the
                      # water about it) about these `game_shapes` where they stand in the water of `reflect`: each the
                      # map's texture, so wide a picture along the rock, and so far up it or out (the map's units); their
                      # pictures, colours and scroll are the map's strips' own
ground_colour 0       # (a room whose ground is the game's, the map about it) all that stands in the room is in that one of the
                      # map's sixteen ground colours, its shadows' strength too: none of the map's faces is under it
seal_shapes           # the holes in all those shapes shut (backs their own map never shows): joined by their corners,
                      # each chain of open edges over the `reflect` water closed along it and filled, in its picture
reflect 52 0.1 0      # every `game_shapes` drawn again upside down under the water whose picture that is: solid, the water
                      # laid over them letting so much of them through (0 to 1), and they so much as light as the shapes
                      # themselves (0 black; 1 when left out); water with nothing under it looks as before. Both end at the water: a shape's foot under it would hide the mirrored one's, a gap
                      # between the two
back_laid -0.53 -0.01 -6.47 -0.06 0.66 -6.42 from z+   # in a thin slab's box, the faces facing away from that way take
                      # the picture of those facing it over them (or nearest), after `shut`: KH1's leaf's back points at
                      # a black corner of its page (the little door's leaf, #29 and mi/ob/52.z)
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
                      # (the axis may be `y`: heights remapped, a doorway's hole as tall as its frame; `x|z <lo> <hi>`
                      # after the heights: only corners within these on that axis, one doorway's in a wall; Bizarre Room)
                      # (`... tex <n> ...` last, before `cut`: the drawing's triangles of those pictures alone, the
                      # collision leaving the warp out; `tex not <n> ...`: all but those, the collision taking it: one
                      # warp for a timber's foot, another for the hearth's edging, whose corners there are the same)
                      # (`... whole` before `cut`: no fade; each triangle warped wholly or not at all by its middle on
                      # the across axis, those beside the edge sharing its corners left as they are: the Bizarre
                      # Room's south door, whose wall tiles beside the frame kept their rows, not a sheared strip)
                      # (a `cut` warp with a falloff: the drawing also cut where its weight starts and stops fading, on
                      # the corners' places as they are then, as the collision's floors are: a triangle across the fade
                      # bent at its corners alone folded over; the Bizarre Room's south door, faded out past its strip)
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
                      # (`... laid` before `tex`, this map's own alone: copied before the stretches, beside its source
                      # in the drawing tree, then stretched and laid with the rest: a plank wall carried over a closed
                      # doorway flush, its pictures meeting the wall's; no `cut`, whose slivers left seams)
move_part -14.5 -0.005 -8.6 14.5 0.013 17.0 0 0 4 0 0.006 9.43 0 scale 1.54 1 1.54 tex 26 37   # this map's own
                      # triangles wholly in the box, turned, sized and put as a copy's (no `cut`), before the
                      # stretches, which then leave them alone; drawing only (room 0's oval path)
                      # (`joined`, after the turn: whole pieces of joined triangles alone, a tree without its neighbour's)
                      # (`knots <x|y|z> <a> <b> <a> <b> ...`, rising both ways: after the move, a place at a on that
                      # axis put at b, in proportion between knots, past the ends as far as the end knot moves; each
                      # edge of the Bizarre Room's little door frame on Days's door00, its unequal jambs and its depth
                      # before the wall, unlike its passage's behind it, included)
                      # (`gone` before `tex`: those triangles taken out, not moved)
                      # (`pins <x> <z> <to x> <to z> ...`, three or more: after the knots, the part's plan bent as
                      # `stretch_pins` bends the map's: a tree's crown on Days's outline; the collision's `move_part`
                      # takes it too)
stretch_pins -13.97 -7.97 14.07 31.94 0.95 -4.5 10.3 -4.1 11.0 ...   # with the warps: the plan bent so that each pin (a
                      # place x z, then where it goes) lands there and what is between follows smoothly (a thin plate
                      # through them), upright faces kept upright; on the sides of the plan (x0 z0 x1 z1) nothing leaves
                      # them, eased to that over the fifth number; `y <lo> <hi>` before the pins keeps it to those
                      # heights; parts moved are left (curtains of reeds on Days's lines: the Lotus Forest)
stretch_corners y -0.03 0.03 5.0 2.1 5.1 -0.1965 2.0 ...   # with the warps: the map's corners at each place (x z, within
                      # 0.02, the nearest named, after the warps before it) put at x, so far up, z; every other corner left, parts moved
                      # taken too. `y <lo> <hi>` first: corners between those heights (a path sunk: the Tea Party Garden)
stretch_ground -29.82 -451.06 2 31 0 0.1 ...   # with the warps, after the corners: a grid of heights over the map (the
                      # first point's x z, the step, how many a row, then each point's rise, whole rows of x, z by z, two
                      # rows or more): every corner over it raised by what it gives there, in proportion between points,
                      # none beyond it. The same line in the collision's: uneven sand put on Days's. `y <lo> <hi>` first:
                      # the corners between those heights alone (a floor and the feet on it, not the beams over it)
lay_ground 0.8 6 tex 11 walk -16.32 -422.06 ... bare ... pit ...   # after the stretches: the map's own ground cut along
                      # the edges of the `lay_ground_face`s and put on them, exactly. How far up or down it reaches; how far
                      # past the `walk` polygon (x z, the map's) it fades back to the map's; `tex` the pictures that are
                      # ground (the collision's line has it too and takes its grounds no body is pushed out of); `bare`:
                      # not in there; `pit`: the ground hidden under another there is left. The collision's alike. Its
                      # steep triangles are laid too: left out, they kept corners their neighbours had moved (holes).
                      # Two pictures on the same triangles (one blended over the other) are cut into the same,
                      # the blended one 0.004 over the other
lay_ground_face <x y z> <x y z> <x y z>   # one triangle of the room's ground, on the map (one line each)
include mi/wd/nm00_01_layout.txt   # the lines of that file (under graphics/) here: two rooms drawn and collided by one
                      # layout share it; the collision's settings take it too. Files four deep at most
stretch_mesh <x> <z> <to x> <up> <to z> ...   # after the warps: the plan laid out again by a mesh of triangles, for a room
stretch_mesh_faces <i> <j> <k> ...   # whose plan is the map's at no one scale (Halloween Town's rooms 0 and 4): each point of
                      # the map's plan, where it goes and how far up; then three points a triangle, by number from 0 over all
                      # the lines before. Each of the map's triangles (upright ones too) is cut along the mesh's edges, so that
                      # straight walls stay straight; parts moved are left. The same lines in the collision's
stretch_mesh_levels <point> <n> <height> <up> ...   # how far up at a point by the height there, n heights rising: two floors
                      # over each other (a rim's foot and its top)
mesh_over <height>    # how far a blended picture is put over what it lies on once laid again so (0.004 with no line): 0
                      # where the hairline it opens beside a solid piece shows (Halloween Town's room 6: its lanterns)
stretch_mesh_lean <point> <n> <height> <x> <z> ...   # how far aside at a point by the height there, as the levels: a wall
                      # leaning as the room's does (Halloween Town's room 7, its east wall behind a ladder)
stretch_mesh_tile [turn] [size <times>] <texture>[:s|:t] ...   # those pictures laid again at their own size over the mesh,
                      # a line's as one (two brick pictures of one wall); `:s`, `:t` the one way it repeats; `size` that many
                      # times its own; `turn` its rows free to turn with the floor's bends (docs: "Pictures laid again")
pave_disc <x> <z> <turn> <size> <inner> <beside> <below> <far> in <x> <z> ...   # the floors in that polygon of the plan (the
                      # map's units, after the mesh) paved with a ring of stones about a middle: its four pictures a quarter
pave_rings <x> <z> <across> <along> <texture> ... in ...   # in rows about a middle, the picture's size out and along
pave_path <along> <across> <texture> ... line <x> <z> ... in ...   # in rows across a line (a path's middle)
pave_edge <along> <s at it> <s past it> <width> <texture> ... line ... in ...   # a strip of edge stones beside a line
lay_ground .45 0 flat ...   # (`flat`) its steep triangles are no ground: not laid, but put where the ground beside them went
                      # (a rim's side keeps its foot and top on the floors)
move_pieces <from x y z> <to x y z> <turn> [scale <x> <y> <z>] [tilt <x> <z>] [seat <reach>] at <x y z> ...   # each piece of joined triangles
                      # with a corner at one of those places moved as a `move_part` is: what no box tells from its neighbour
                      # (a tree under another's crown). Effects on such a piece go with it, sized by the cube root of its scales.
                      # The turn is the port's: x' = cos x + sin z. The collision's takes it too. `seat`: an open foot (its
                      # lowest edges, of one face alone) over the ground `lay_ground` laid carried down into it, no further
                      # than that, its picture going on at its own size: a wall shaped to KH1's own slope (drawing only)
copy_pieces <map> <from x y z> <to x y z> <turn> [scale <x> <y> <z>] [tilt <x> <z>] at <x y z> ...   # such pieces of a
                      # map (this one or another, its own units) drawn once more so, whatever `groups` says of them:
                      # a yard put together from a map's things (Halloween Town's rooms 2 and 3)
hide_pieces [tex <n> ...] at <x y z> ...   # pieces told so not drawn, or those pictures of theirs alone: a ground laid anew
hang_piece <piece> <shape> <from x y z> <to x y z> <turn> <tilt> <scale> tex <n> ...   # a KH2 map's placed piece (BOB,
                      # by number; its group in `groups`) drawn with those pictures alone, turned about y, then x, and
                      # sized about a place that goes to another (the map's units); as solid as that shape of the room's
                      # model is now, its glare with it, and gone while the game does not draw it (eh18's heart moon)
add_points <x> <y> <z> <s> <t> <r> <g> <b> ...   # points for the next setting, numbered from 0 over all such lines
add_point_faces <texture> [paved] <i> <j> <k> ...   # triangles of those points, as `add_face`'s: a floor of many that share
                      # them, with no seam. `paved`: the `pave_` settings lay its picture. With `prop_faces`: `while <game
                      # texture>` before the corners, drawn only while the game model's pattern animation shows that one.
                      # Drawn too where the map's own faces of that picture are all in groups turned off
prop_faces            # an object's settings: its model drawn as their own `add_point_faces` (its units, the map's pictures;
                      # "Halloween Town room 5"), while its room is drawn as that map
add_face <texture> <x> <y> <z> <s> <t> <r> <g> <b> ...   # three corners a triangle of the map's own pictures it lacks (the
                      # map's units; s and t in whole pictures; a colour of 1 as painted), drawn as the map's solid ones in
                      # that texture are: KH1's are seen from the front alone, the corners wound to face who looks
hide_sky 2            # a KH1 room's first or second sky not drawn ("Skies")
sky_ends 1            # a KH1 room's first or second sky, its pictures not repeated up: nm00_05's flat cap lies on its
                      # picture's top edge, which ran into the horizon's purple at the bottom (seen only looking straight up)
effect_off 0          # the map PAX's element 0 never started, several on one line (the Coliseum's room 1: KH2's way
                      # out past a door Days keeps shut)
hole z -18.5818 0.002 -14.85 -17.0455 1.7099 -13.2   # the walls across that axis (x or z) in the box cut open
                      # after the stretches, the opening's sides made from the wall's own picture back to the box's
                      # far end, darker inwards (room 0's secret passage). `bare` at the line's end: no sides made (an
                      # object draws the wall there: Halloween Town room 1's, which breaks)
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
is drawn as eh00 (`kh2_fifth`) over Days's own collision. Days built `eh_00`
from eh00 at 0.84 times its size, unturned and centred: its wall rings at y -8.4, -19.23 and -25.2 are eh00's at -10,
-22.9 and -30 (1.1905 each), its dais 3.01 high is eh00's 3.56, and its 13 chair shadows lie on eh00's at the same
angles, 6.93 from the centre against 8.26, so `map_frame 0.84 0.84 0.84 0 0 0 0 0 0`. Both rooms' walls go down from
the floor's rim. From 2026-12-02 to 2026-12-22 the map was turned 180 degrees about x, as had seemed right in game:
its floor then faced down (gone from above in EV_S 175) and its walls stood up round the thrones, the camera of EV_S
116 behind them; filmed beside Days's room, the map as it stands matches shot for shot. Its fog is the one KH2's own
scenes there use (`fog_limits`, "The colours and the fog"). eh00's 13 chairs (264 triangles each, all
in group 0 with the room) are left out by a `hide_faces` box each, which together take out their 3,432 triangles and
no others: Days's cutscenes bring their own chairs as event models, standing at the collision's markers `chair01` to
`chair13`, each inside one of those boxes. The chairs' shadows stay, as in Days's room. eh00 does not glow (world 18
area 0, flags 0x2).

The World That Never Was's room 16 (`wd_eh#36` `eh_18`, collision `#35`) is also used only by cutscenes. It is drawn as
eh18 (`kh2_fifth`) over Days's own collision. From above, Days's room is eh18's centre platform and stairs, unturned and
in place, at 0.95 times its size: at `room_frame 1.05 0 0 0 0` its upright faces and collision walls lie on eh18's a
median 0.087 units apart, 87% within 0.25. The platform's rim is 7.1 against eh18's 7.45, and the stairs drop to -3.96
at z 14.84 against eh18's -4.2 at z 15.6. Drawn are groups 0, the room, and 10, the heart moon's first stage (`groups
401`; most of eh18.ard's map programs set 0x409, the others 0x1007 or 0x1009). Left out, the maintainer's choice: group
1, the great door floating at z -33, and group 2, the see-through way out to it; group 12 is the heart's last stage. The
two stages are the map's pieces (BOB 0 and 1), each a heart of four sheets before a glow card, far off at -z, and the
tower's underside. KH2's heart stands higher and over twice as large in the sky as Days's, whose room has its own (shape
`kh`), and EV_S 55 is filmed about that one ("There hangs the heart of all hearts"): KH2's heart hangs in its place, as
large, and fades in as it does (`hang_piece`; the scene's step 1.67 starts the room model's animation, which takes that
shape from not drawn to solid). eh18 glows (world 18 area 18, flags 0x10).

The World That Never Was's room 17 (`wd_eh#38` `eh_3x`, collision `#37`, one flat ground) is used only by cutscenes.
It is the top of the spire of eh03's central tower, drawn as eh03 (room 1's map) over Days's own collision. From above
and from the side, Days's spire, octagonal deck and spikes lie on eh03 group 2's, unturned, at 1.11 times their size:
the deck's rim 5.75 against 5.16, the spikes 7.39 against 6.68, the spire 9.53 high against 8.56. Days's floor is the
deck at y 64.15, about the tower's axis (0, -44.72), so `room_frame 0.9 0 0 64.15 -44.72`. Its groups are room 1's
(the first program, `3fffff00403`), with group 2 in place of group 1 (the maintainer's choice): both are the spire,
group 2 in detail (2,440 triangles, the one `eh_3x` was built from) and group 1 in 150. Every program of eh03.ard
shows group 1 and none shows group 2. eh03 glows.

Beast's Castle's room 4 (`wd_bb#17` `bb_00`, collision `#16`), the entrance hall, is drawn and collides as bb00
(`kh2_fifth`). Days's room is bb00's own, in its place: from above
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
`#7`), the bridge, is drawn and collides as bb13 (`kh2_fifth`; all group 0, no BOB). Days's room is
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
the boss's, `#15`), the west hall, are drawn and collide as bb08 (`kh2_fifth`). Days's room is bb08 at its own size,
unturned, 14.9 further east (`map_frame 1 1 1 0 0 0 14.9 0 0`): from above its walls lie on bb08's a median 0.057 apart,
76% within 0.25, but in the west hall, which Days built 5.39 wider (its west wall at the map's x -28.89, bb08's at
-23.5). The map is drawn out there (`stretch -16.5 -5.39`, in the model's and both collision settings): everything west
of x -16.5, the hall's line of symmetry (its end walls' and ceiling's corners mirror across it), moves 5.39 west, its
corners on the line (the ceiling's ridge, the arches' tops) 2.695, and the faces across it are drawn out, so the hall
stays symmetric about its new middle (x -19.195). A face's picture is carried on along its own mapping only on a way its
packet tiles it (repeated, its places past one picture's: the end walls' tops); a packet within one picture is part of a
page of several, whose neighbours would show (a door's green half did), so its picture is drawn out
(`stretch_background`). So is a sliver whose sides lie under 0.06 degrees apart (a `split_bends` cut's): its own mapping
is rounding there, and carried on through it a picture ran 1.3 pictures over 0.01 units (aw00_03's north wall card). The
feet's and colour faces, the octree's boxes and the map's effects (the candles) move with them. bb08's four chandeliers
down the hall's middle (176 triangles each, about the line) are kept at their own size, moved whole onto the new middle
(`stretch_whole <box>`: a part wholly in the box moves as far as the box's middle, here half the stretch; the
chandeliers' collision faces with them). What the stretch drew out in sight is put otherwise (the maintainer's,
2026-12-03). The two vaults (the hall's, springing at x -20.44 and -12.58, and the north archway's, at -22.24 and
-10.74) are widened evenly between their springings (`stretch_warp`, the walls under them with them), the archway's
knees put alike on either side (bb08's are 0.17 apart), and their pictures laid anew along the arch at about their own
size (`stretch_lay ... arch`): four coffers in a half for the hall's two and for the archway's three, a beam on the
archway's ridge. The south and north walls have three of bb08's panelled bays for its two (`stretch_lay`: 6.34 wide for
6.8), with the arches, the dado's shields and the emblem, now one on each of the two pilasters; the candles' light stays
at its size with its candelabrum (`stretch_whole ... tex 5`). The middle bay has no candelabrum. Days's west wall and
exit 12 then stand on bb08's. Exit 12's thorns stood 0.04 to 0.14 behind bb08's closed door, hidden, and are 0.11 before
it (`place`). Groups: bb08.ard's program 0 (`150540175755`, the landing's south doorway open, group 2; group 1 is a
plain wall shutting it, which Days's gate there does when it is shut) without groups 3 and 4, the four suits of armour
at the top of the stairs (two states, their walls with them), as the maintainer asked (`150540175745`); the lower
corridor's eight suits stay. Days's marks, mop and bucket are #55's shapes, kept with that model hidden (`keep` on a
`hide` model draws its kept shapes alone, moved with the room). The marks stand 0.04 to 0.18 before bb08's surfaces.
Days's mop and bucket are not kept: KH2's own, from bb11 (room 9's map, as installed for it), are drawn in their place
(`copy`), leaning on bb08's pedestal. The lip over the landing's south door is six triangles of `bb_08a_4` (`keep
<shape> box ... tex 19 tint 0.9 0.875 0.86`: drawn by the map with the marble of bb08's wall over it, Days's vertex
colours brought from 0.36 0.45 0.58 to that wall's 0.34 0.41 0.52); its collision (a `slide` ground, a wall and a
ceiling) is kept (`keep slide`, `keep walls`, `keep ceilings`). Exit 10's gate stood 0.05 behind bb08's wall and is
shifted 0.15 before it (`keep gate10 ... shift`). Room 3's collision is the west hall alone, shut from the stairs and
corridor by one wall of Days's along its east side (the map's x -9.97), which bb08 lacks: it is kept, with a five-sided
column of Days's own walls in the hall. bb08 does not glow (world 5 area 8, flags 0x0). `EV_BB` 18's two shots from the
landing look past the stair's rail at the Beast in the hall; bb08's post there (0.7 wide, Days's 0.2) hid him: it and
its span of the rail are left out of those two shots (`hide_shot`).

Beast's Castle's room 9 (`wd_bb#37` `bb_11`, collision `#36`) is drawn and collides as bb11 (`kh2_fifth`). Days built it
from bb11 at its own size and heights (both upper floors at 5.5, the south door 3.4 wide in both) but larger: 2.34 wider
on each side, its lower room 2.556 deeper to the south and its upper floor 5.114 deeper to the north. The map is
stretched to it on both axes (`stretch x -3.0 -2.34`, `x 3.0 2.34`, `z -10.4 -5.114`, `z 2.0 2.556`, in the model's and
the collision's settings): lines only the floor, the ceiling, faces along them and the edges of a few floor pieces
cross, the x lines outside the corridor and doors (which keep their size), the corridor and stairs beyond moving whole
onto Days's; then `map_frame 1 1 1 0 0 0 0 0 0.092` (the step's face). Days's walls lie on the stretched bb11's a median
0.054 apart, 71% within 0.25. Groups `10040000021`: the room, the south door (Days has no exit there) and its statues;
left out the four suits of armour on the upper floor (groups 1 and 2, as the maintainer asked), the upper door to the
corridor (3 shut, 4 open: Days's gate 16 draws its own door there) and the step's lock-in wall (62). Days's gate16
stands in that open doorway, its nohit gate13 in the step's doorway, before the passage under the upper floor (drawn out
by the z stretch, behind it). bb11 does not glow (world 5 area 11, flags 0x0). Its mop and bucket (by the south door, x
6.6 to 7.45, z 10.49 to 11.0) are what rooms 2 and 3 copy. Nothing in it is drawn out that shows: the stone of the
floors, walls and ceilings, the kerb, the beams and the step's edge tile every 3.4 to 4.5 units and keep their size and
place (`stretch_still`); the railing has three of its panels for two, 4.49 from post to post for bb11's 4.4, the cross
beams six bays for four and the panelling more of its own panels (`stretch_lay`); the door lying on the floor, with its
collision, and the rolls move whole (`stretch_whole`); and the ceiling's dark along the back wall keeps its depth (a
`stretch_warp` of its edge alone). Only the dark on the walls is drawn out.

Beast's Castle's room 8 (`wd_bb#34` `bb_12`, collision `#33`) is drawn and collides as bb12 (`kh2_fifth`). Days's room
is bb12 at its own size, unturned, 8.6 further east and 12.8 further south (`map_frame 1 1 1 0 0 0 8.6 0 12.8`): its
walls lie on bb12's a median 0.067 apart, 95% within 0.25. Its groups are bb12.ard's program `2aff`, as the maintainer
asked: the lanterns lit (groups 1 and 2, with their four flames, the map PAX's elements of those groups, and their
colliders 3 to 6), the east door open (group 7; 14 and 15 shut it) and the rooms in the lanterns' light (9, 11 and 13,
whose texture 8 lays the light on the walls; 8, 10 and 12 are the same rooms without it). Days's gates are kept: gate15
(nohit) in the passage past the open east door, before bb12's own exit wall, and gate17, which stood 0.81 before bb12's
west wall with the floor behind it open to walk into round its ends, moved to 0.05 before the wall (`keep ... shift`),
its thorns and light wall with it, 0.59 before it as in Days (`place`). bb12 does not glow (world 5 area 12, flags 0x0).

Beast's Castle's room 6 (`wd_bb#26` `bb_09_a`, `#27` `bb_09_b` hidden, collision `#25`) is drawn and collides as bb09
(`kh2_fifth`), groups `50140000001` (program 0: the room and its four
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
twice, one over the other (its upper half taken, `TEXTURES` in `tools/hd/kh2_maps.py`). Days's open-door models
(`#23`, `#24`) carry no 0x80 flag, so `Ov002_StepPeerObjectLoading` never loads them. bb04 does not glow (world 5 area
4, flags 0x0).

Beast's Castle's room 7 (`wd_bb#31` `bb_07`, collision `#30`) is drawn and collides as bb07 (`kh2_fifth`), groups
`50140000001` (programs 0 and 1: the room and its four statues). Days built it from bb07 at its own size, wider. Its
drawn room (the studio's `--room-model`, not its collision, which stands 0.45 to 0.65 inside the walls) has bb07's north
wall (z -4.0), the doorway's north side (-2.09 against -2.10) and lintel (9.30 against 9.31), its north wall's statues,
couch, pictures and their frames, the south windows and pilasters (within 0.04) and the west room's east wall where bb07
has them: `map_frame` the identity. Its west room is 2.55 wider (its west wall at -29.15 against -26.6, its south window
in its middle), its corridor 8.18 longer at its east end (the east wall at 25.98 against 17.80, the south wall's door
8.2 along) and 5.68 deeper (the south wall at 9.58 against 3.90, the doorway, the east wall's couch and window centred
in it). Lines draw the map out to it (`stretch x -19.33 -1.275` and `x -26.775 -1.275` either side of the west room's
window, `x 10.5 8.18` past the north wall's couch and before the door, `z 0.005 5.68` through the middle: the corners at
0 and 0.01, the ridge's, the arch's and the doorway's, move half). The crest over the doorway and the east wall's couch
are kept their size and centred (`stretch_whole ... at`), the north wall's couch, pictures and frames where they are
(`stretch_whole ... tex 16 17 18 20`: the box's furniture alone, not the wall and floor behind it; the box holds the
frame's shadow, to x 12.88). The east wall's window is kept its size too: on that wall, under the vault, `stretch_warp
... y -1 13.01` puts its two halves back together 2.84 along and draws out the plain wall either side. The ceiling's
bays are repeated along the corridor (a rib every 3.94, `stretch_repeat ... x`), as are the rug's borders (their pattern
every 0.79; across its two ends every 0.75), its plain field (a page's square 2 wide) and the west room's rug's (every
0.865, across); the walls, plaster, floor and window light tile, the strip pages along their strips. Across, the vault
is drawn out evenly (`stretch_even z`): its panels bend at z 1.8 and 2.2 and its ribs at 2.0, so a line through the
ridge left gaps between them, and its flat ends stand over it. The stairs' top step, which has corners the steps below
have not, is drawn out evenly as they are (`stretch_even x ... tex 25`). Before the lines, a triangle with another's
corner on an edge the lines or warp bend is cut there (`split_bends`; bb07 has many such T-junctions, which a warp
across the doorway left open as holes). Mission 1007's two starts at the doorway's west side stood 0.19 and 0.31 from
the west room's column and are moved 0.85 and 0.35 (`place`). Its exit is bb07's: the invisible wall across the stairs'
top (surface 0x172, z -4.5, behind the trigger `bb07.ard` m_10) is named Days's gate07, which stands 3.15 further down,
behind it, its thorns and light wall (the world's entry 1: archive entries 48 and 49) moved with it (`place`). Every
exit of the castle's rooms was measured against what bbNN has behind it (2026-12-06, a ray from each gate's plane
outward through the made collision and the drawn map): a gate before a drawn door or wall is moved onto it, its thorns
and light walls with it (rooms 1, 4 and 8); one before bbNN's invisible exit wall with its doorway open behind (nothing
drawn) stays where Days has it. bb07 does not glow (world 5 area 7, flags 0x0).

Beast's Castle's room 11 (`wd_bb#44` `bb_02`, collision `#43`, Days's kept), Belle's room, is used only by one cutscene
(`ev/EV_BB.p2`'s 41). It is drawn as bb02 (`kh2_fifth`) with groups `b`, which Days built 1.5 times as large in
every direction (16.51 by 21.0 and 9.0 high, bb02's 11.01 by 14.01 and 6.0), unturned: `room_frame 0.666667 0 0.0533 0
1.0573`, nothing stretched or taken out (the camera stands inside, before the shut north door). The scene looks between two
leaves, actors of its own (`mi/ob/01.z` `bb_door_L`, `mi/ob/00.z` `bb_door_R`, at half size), whose picture is a close-up of
the handle of bb02's own door: each is drawn as half of that door, at its size in the room, with an edge (two `prop`
lines). bb02 has no effects and does not glow (world 5 area 2, flags 0x2).

Beast's Castle's room 12 (`wd_bb#46` `bb_03_1`; `#47` `bb_03_2`, its clutter, hidden; collision `#45`, Days's kept), the
Beast's room, is used only by cutscenes (`ev/EV_BB.p2`'s 10, 46 and 66). It is drawn as bb03 (`kh2_fifth`), which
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

Beast's Castle's room 0 (`wd_bb#3` `bb_06`, collision `#2`), the courtyard, is drawn and collides as bb06 (`kh2_fifth`)
with groups `4411000000b3` (bb06.ard's program 0 without its four corner statues, 30, 34, 40 and 44): the gate's doors
shut, their bars broken (group 1; 3 has them barred, program 2 neither: no doors; the maintainer's choice). The
collision keeps group 3, the same wall without the broken bars on the floor. From above Days's room is bb06 at 1.1 times
its size, not turned or moved (the gatehouse 31.07 against Days's 31.0, the gate 38.83 and 38.92, the south wall 36.96
and 37.0), and its heights are 1.1346 times (the castle's landing, the statues): `map_frame 1.1 1.1346 1.1 0 0 0 0 0 0`.
Days's courtyard is drawn out from there: 14.1 map units on either side (one figure for both, so that it stays
symmetrical: 48.5 from the middle against Days's 49.1 and 47.9) and 11.75 to the south. The castle, its towers, the
trees and the forest's cards keep their size; the six statues on the bridge (its one piece, BOB) move with it.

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
`map/eh02.map`) and collides as it. Days built the room from eh02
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
as eh03. eh03's map is in `kh2_fifth`. Days built the room
from eh03 itself (its materials `eh_03*`): its plan is 0.914 times eh03's, not turned, but its heights are eh03's
own. Its floors at 1.4 to 1.66, 2.71 to 2.81 and 4.1 are eh03's 1.45 to 1.68, 2.7 to 2.8 and 4.1. So `map_frame`
scales x and z by 0.914244 and y by 1. From above, Days's collision walls lie on eh03's upright faces a median
0.063 units apart, 84% within 0.25. The area's map programs set BgFlag 0x3fffff00403, 0x...803 or 0x...1003: groups 0
and 1 (the streets and the centre's structure; group 2 is its other state), 20 to 41 (the buildings) and one of 10, 11
or 12 (the heart's stages); the first program's is kept. Group 41 holds the castle's cards, as map geometry in front
of the heart ("The skies": eh02 holds them in its sky). The room has no gate faces and no markers. Room 22 shares its
collision and `eh_03a`, so it is drawn as eh03 too, with Days's `#51` `eh_03ev` left as the game draws it. eh03 glows
(world 18 area 3, flags 0x10).

The World That Never Was's room 6 (`wd_eh#16` `eh_06`, collision `#15`) is drawn as eh06 (`kh2_fifth`) and collides as
it. Days built the walk from eh06 itself (its material `eh_06`). Its plan is 0.980 times eh06's, not turned, and its
heights are eh06's own, 0.05 higher: floors at 0.05, 2.05, 3.55, 4.05 and 6.05 against eh06's 0, 2, 3.5, 4 and 6. So
`map_frame` scales x and z by 0.980392, y by 1, and lifts the map 0.05. From above, Days's collision walls lie on eh06's
upright faces a median 0.10 units apart, 74% within 0.25 and 94% within 0.5. Days's gates land beyond walls of eh06's,
so the player would meet the wall first:
- `gate11` (north, the map's z -39.1) stays Days's: eh06's north doorway is open at its floor (y 6 to 14, x -10.4 to
  1.5, the floor running on to z -80); its faces at z -36.9 are the lintel and pillars alone. Named on them until
  2026-12-01, the gate was never reached: the player walked on into the corridor.
- `gate12` (south, z 42.4) is 1.0 past eh06's wall across the corridor (z 41.0 to 41.4).

Each wall is named its gate (`name`), and Days's gate faces are not kept. Exit 12's light wall is 0.2 past its
wall (`place`); exit 11's stays Days's, 0.1 past its gate. The area's map programs set BgFlag 0x401, 0x801 or 0x1001 (group 0 and one of
the heart's stages, 10 to 12); the first program's is kept. eh06 glows (world 18 area 6, flags 0x10).

The World That Never Was's room 8 (`wd_eh#20` `eh_09`, collision `#19`) is drawn as eh09 (`kh2_fifth`) and collides as
it. Days's room is eh09's own, in eh09's place. From above, its collision walls lie on eh09's a median 0.000 units
apart, 98% within 0.25 and all within 0.5, unscaled and unturned. Its floors are eh09's, 0.05 higher, so `map_frame` is
the identity lifted 0.05. Days's gates stand just past eh09's own walls, too close for the player to be sure of reaching
them:
- `gate07` (z 5.6) is 0.19 past the wall shutting eh09's corridor mouth (z 5.41).
- `gate08` (x -13.78, up the ramp) is 0.21 past eh09's end wall (x -13.99).

Each wall is named its gate (`name`). All four of the area's map programs set group 0 alone. eh09 glows (world 18 area
9, flags 0x10).

The World That Never Was's room 2 is built from two models, `wd_eh#7` `eh_10_1` and `#8` `eh_10_2`, with collision `#6`.
It is drawn as eh10 in `eh_10_1`'s place, the other hidden, and collides as eh10 (`kh2_fifth`). Days's room is eh10's
own, in eh10's place, both floors included. From above, its collision walls lie on eh10's a median 0.022 units apart,
91% within 0.25, and its floors are eh10's 0.05 higher (0.05 and 11.05). The area's map programs mostly set BgFlag
0x407: group 0, the room on both floors; groups 1 and 2, the cross-shaped walkway at the floor that Days's walls lie on;
and a stage of the heart. Others set 0x807 or 0x1007, or 0x4000000000000405 without group 1 (with 62). Groups 3 to 8 are
other states of the middle, with collision of their own. The exits:
- `gate00` (south, z 21) lies in eh10's open doorway and is kept as Days's.
- `gate02` (the north door, z -20.97) is 0.1 past eh10's wall shutting its doorway, and is named on it.
- `gate03` (the upper floor's east door, x 14.96) is 0.1 past eh10's wall, and is named on it.

eh10 glows (world 18 area 10, flags 0x10) and has no fog.

The World That Never Was's room 3 (`wd_eh#10` `eh_12`, collision `#9`) is drawn as eh12 and collides as it
(`kh2_fifth`). Days's room is eh12 unscaled and unturned, moved (15, 0, 17), as the maintainer placed it in game. The
area's map programs set BgFlag 0x401, 0x801 or 0x1001: group 0, the room, and a stage of the heart (all of eh12's
collision is group 0). Both exits are eh12's recessed doors, each recess named its gate:
- `gate04` (z 12.53, the map's -4.47) is 0.37 before its recess (z -4.10; the door at its back, z -3.40).
- `gate05` (upstairs, x 13.39, the map's -1.61) is 0.29 before its recess's mouth (x -1.90; the door at -2.50).

eh12 glows (world 18 area 12, flags 0x10) and has no fog.

The World That Never Was's rooms 9 and 10 are its lift, drawn as eh07 (room 9's model `wd_eh#22` `eh_07_up`, the lift
at its top) and eh08 (room 10's `#23` `eh_07_down`, at its foot), sharing one collision (`#21`) made from eh07: "The
lift", below.

Olympus Coliseum's room 1 (`wd_he#5` `he_02`, collision `#4`), the lobby, is drawn and collides as he01
(`kh2_fifth`; `studio/data/kh2_rooms.txt` names he02, the same lobby in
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

Room 2 (`wd_he#7` `he_04`, collision `#6`), the trophy room, is drawn and collides as he04 (`kh2_fifth`). he04.ard's map
programs set BgFlag 1 or 3: group 0 the room, group 1 the closed sign across the north doorway (two draw entries, 284
triangles). Days draws its sign as a model of its own (`wd_he#8` `he_close`) and only in some missions, so group 1 is
linked to it (`group 1` in its settings) and left out of the map's `groups`. Days built the room from he04 about twice
as large, measured on the two drawn models: its walls at x -9.84 and 9.93 (he04's +-5), z -9.68 and 10.55 (+-5), the
north passage 0.51 longer; the skirting (0.75) and top band (0.75) as he04's, the brick wall between them 1.83 higher,
the ceiling at 9.42 (5.25). The things in it are he04's size: the corner columns, the alcoves (Days's 1.05 deep and 1.76
high, he04's 1.5 and 1.5), the braziers, the trophies, the stool, both doors. So the room is opened between its walls
and the ceiling's middle, not scaled: lines at x +-3.5, z +-3.5 and z -7.0 in the passage, and y 3.74 (under the band)
by 1.5; the map stands 0.19 further south (`map_frame 1 1 1 0 0 0 0 0 0.19`), where Days's alcoves, braziers and stool
are.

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

Rooms 0 and 3 to 11, the arena, are drawn and collide as he00 (`kh2_fifth`). Days's room models are he_00 (`wd_he#3`:
rooms 0, 5 and 11) and seven of it with platforms on the ring (`#10`, `#12`, `#18`, `#20`, `#22`, `#24`, `#26`: rooms 3,
4 and 6 to 10); the collisions are `#2` (room 0), `#13` (rooms 5 and 11) and `#9`, `#11`, `#17` to `#25` by twos.
he00.ard's map programs set BgFlag 1, 3 or 7: group 0 the stands and walls, 1 the ring with its four columns, 2 one
dummy face; every room draws `groups 3`. Its collision groups are 0 (the room's bounds), 1 (the ring and columns) and 62
(0x3e), walls about the ring at +-9.2, 20 high (surface 0x1132), which he00's battle programs raise. Rooms 3 to 11 have
invisible walls of Days's about the arena (`nohit`, x -12.68 to 16.36, z -15.88 to 16.01), so their collisions keep
group 62 in their place (`groups 4000000000000003`, the walls 0.4 to 0.7 further out, on the ring's edge); room 0 has
none and leaves it out (`groups 3`).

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
high. A rise moves laid parts too (kh2_map/stretch.cpp `stretch_background`): the ring's top and band are laid. Until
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
page -33d05.dds, 512 by 256, installed by tools/hd/kh2_maps.py's KH1_PICTURES) holds four rows of 16 swirls, each row
64 texels from a multiple of 64 (dark under the ledge above, bright at its own). It tiles upwards but not across: its
swirls are about 31.5 texels apart, the gap across its edges 39 and its edge columns differ, so laid whole it showed a
seam every picture. Its columns 6 to 480 (474 texels, 15 swirls, from one gap's middle to another's) do tile.
`picture <file>` draws a kept shape in a DDS of the mods; `lay <along> <up> [<from> <to>]` lays its upright faces'
pictures anew (kh2_map/game_shapes.cpp `lay_upright`): the part from..to of the picture's width every `along` (each face
cut at those columns), the whole picture every `up` upwards. Here 474 texels every 3.7 and 256 every 2: two rows a
1-high level, a row's top at each level's, the texels square (a swirl every 0.49 rows; KH1's own screen shows one every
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
  `days::GroupMove`, turned about y around `from`, then `from` put at `to`): `kh2_map/load.cpp` moves the packets of
  that group's draw entries (each packet is listed by one entry) and their boxes once as the map is read,
  `kh2_collision.cpp` the group's ID_ and CH_ faces as they are taken. It is turned half round to face the passage, its
  front where Days's panel stands (z 29.1 in the room, the passage's whole width).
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
`tools/hd/kh2_maps.py` `MAP_OBJECTS`). Until 2026-12-02 KH2's ride was stretched evenly over Days's: first its 360
motion ticks (the switch at Days's end), then its 550 (the switch at 6.5 seconds, KH2's motions crawling while Days's
shaft had moved in 3).

## On and off

The maps are in the HD PACK only when the player ticks the installer's KH1 and KH2 maps (`build-hd --maps`,
`tools/hd/kh2_maps.py`): 2.3 GB, apart from KH2's models for that. Without them the switch changes nothing: a room with
no settings keeps the game's draw, collision and places.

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

The start does not wait for the collisions (`rooms/kh2_collision_sizes.h`). Laying the image out takes only the room
each made collision needs in its archive, so those sizes are kept in `saves/room_sizes.txt`, with every file they came
from: each mod file looked for (where it was found, its size and time, or that no mod had it), the game's archive and
this build's exe. While all of them are as they were, a start lays the archives out by the sizes, and one thread makes
the collisions once the settings are read, only with the maps on; a read of a world's archive with the maps, and a
map's frame, wait for it (`rom.cpp make_worlds_later`). With the maps off nothing is made until they are turned on: the
first area after that waits about a second. Anything changed, or another build, and the start makes them itself once
again. So does a world whose archive a mod replaces or adds a room to, every time. Should a collision not fit the kept
size, that world keeps Days's rooms for the run and its sizes are forgotten. Measured 2026-12-23, start to the game's
first overlay: 2.4 s before, 1.4 to 1.5 s after, with the maps on or off (2.5 s when the sizes are made again); the
thread takes about 1.1 s for the eight worlds.

A map stands in its room by the room's frame (docs/KH2_MAP_ROOMS.md): its collision settings' `map_frame <sx> <sy>
<sz> <yaw> <pitch> <roll> <x> <y> <z>` (`days::MapFrame`: each axis scaled, turned about z, x then y, moved; the
room's units and degrees). The map is drawn by that frame (`kh2_map/draw.cpp` begin: its pieces and its own effects with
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
(di01's event patch returns before it: 4 assumed). `kh2_map/draw.cpp` `kh2_near_of` reads the map's name for it and
sends both planes in w's units (`khdays_kh2_map_depth`, `frame_package.h` `kh2_depth`). Its steps are about 1 / w: 2.5
to 25 times finer than the band's from 150 to 1,000 units out, where tt07's thin ledges and flat signs fought.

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
in the model's order (`kh2_map/draw.cpp`, `packet_shadow`). The card's interpolation of the depth between a triangle's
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
The port makes the test through the camera's `seen` (`kh2_map/draw.cpp`), that rectangle at KH2's focal lengths (assumed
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
each effect's world (`kh2_map/draw.cpp`), as KH2's view has none; the session log says it once a map (`effects drawn
at`). eh03 is built the other way. Its castle and spires, the same pictures (`-75`, `-125`), are map geometry (group 41,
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
range as KH2 does; every KH2 map's sky is sent so (`kh2_map/draw.cpp` `skies.sky`). The flags shared with a sky's layer
are read through `KHDAYS_G3D_IS_KH2_MAP` (C) and `kh2_map_polygon` (the shaders), which take a sky only at its distance:
a mod's sky of layer 8 to 15 (bit 11) was taken for a map's polygon before (doubled colours, the map's depth test, and
the raster renderer's far depth turned on with no map), one of layer 2 or 3 (bit 9) had its texture coordinates read as
a screen picture's, and one of layer 4 to 7 (bit 10) alone kept its layer's depth under the far depth; a mod's sky now
always keeps it, and the alpha pass's -8 (bit 23) is an effect's alone, not a shadow sprite's receiver ID's (fixed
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
region. The port (`kh2_map/sender.h` `Sender::place`) gives a specular packet's corners that place each frame, the
normal turned by the background's model view (`position`), KH2's view y down (the room's up); the packet draws as it is
otherwise (its pass, its blend). Assumed, not read (the VU1 microcode is not in the database): the region's x with the
normal's x and its y with the normal's y downward, no other scale. tt08: chain 92 alone, picture 22, the clock tower's
glass's second layer, alpha pass added (row +0xc bit 6), 16 triangles.

## The pieces

A map's pieces (BOB: object models, kind 3, their bones and groups as a character's, `kn::ModelObj`) stand where
the placement table (`out`, 0x68-byte rows: `kh2::read_placements`) puts them, each row a piece, its place, turn
and scale in KH2's world axes and the motion of the piece's motion BAR it plays. The port (`load_pieces` in
`kh2_map/pieces.cpp`) reads each piece's skeleton (`kh2::read_model_skeleton`) and motions (`kh2::Motion`, after the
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

The port (`kh2_map/draw.cpp`, the pieces' loop): outside a cutscene, the player's place (`khdays_link_position`) into
the map's space by its draw's world undone, its feet and 2 metres over them projected by the map's own matrices; a spot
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
keep grounds -90 -90 90 90 y 0.5 90   # `y <y0> <y1>`: those wholly between these heights alone (the raised ones).
                                   # Grounds and ceilings kept so hold bodies: nobody jumps up through a kept ceiling.
                                   # `camera_passes`: they stop bodies and attacks, not the camera (a fence seen through)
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
move_part -14.05 -0.05 7.95 -7.95 2.55 14.05 -14 0 14 -13.6 0 14 0 scale 0.87 0.91 0.86 floors_stay stay x -14 stay z 14
                                   # the map's faces in the box moved as the model settings' `move_part` (the map's
                                   # units); `floors_stay [<within>]` leaves the floor under it (flat, facing up,
                                   # within 0.25 of its box's bottom, or that: a miniature's 0.05), `stay <x|y|z>
                                   # <at>` its faces flat on that plane (the wall it stands against): a desk moved
                                   # off its room's floor and wall (the Bizarre Room)
move_part ... joined [gone] [apart <x> <z> ...]   # the faces wholly in the box taken whole, neither cut at its sides
                                   # nor pinned there (else the faces crossing it are cut); `gone`: left out
move_part ... joined pieces [gone] # of a KH1 map, in its collision: the pieces of joined faces
                                   # (corners within half a KH1 unit) wholly in the box, not a wall passing through it
stretch_pins ...                   # the model settings' line as it is: the faces no part takes (`stretch_corners` too)
fence 0 5.5 -4.5 10.3 -4.1 11.0 ... bodies   # invisible walls along that line between those heights (the map's, the
                                   # room's units); `bodies`: not the camera's. Pins don't move them. `attacks` in
                                   # its place: they stop attacks alone, a drawn wall the map's collision stands off
                                   # (a weapon's hits, a shadow glob on it), and not the camera; `camera`: the camera's
                                   # alone, bodies pass (a drawn wall where the room's own stand off it); `seen`: a drawn
                                   # wall, which stops all three (with no word a fence lets attacks through)
camera_bank 65.3 1.2 -9.5 64.1 2.6 -10.2 63.8 2.4 -8.9 ...   # faces of ground nobody walks on (three corners each, the
                                   # map's, the room's units), which stop the camera alone, from above: a drawn bank
bank ...                           # such faces walked on: they stop bodies, attacks and the camera, each from its front.
                                   # Put where they are written: the stretches leave them. One within 60 degrees of upright
                                   # stops from its back too, as the map's own walls do, unless written `bank front ...`:
                                   # Days's own one-sided wall, standing over a slope the player comes down behind it
bank_drawn 1 ef whole 4.8 -8.5 -11.5 2.5 -4.7 7.793 -8.05 7.661 -6.801 ...   # (a KH1 map) its own drawn faces as such a
                                   # `bank`: those of picture 1 in the draw groups ef (hexadecimal; with `by <x> <y> <z>`
                                   # before the plan, then moved so, as `move_pieces` moves the drawing), laid by this file's
                                   # `stretch_mesh` and `lay_ground` lines (`include` the drawing's own), cut off at the
                                   # plan x z ... (convex, the room's units). `whole <y> <x0> <z0> <x1> <z1>`: a face all
                                   # over that height with its middle in that box is taken uncut (a curl hanging out)
catch -19 -17 -10.4 17 y 5.9 8.6   # (the room's units, the map placed in it) the grounds whose middle lies there may be
                                   # climbed onto by their edge, where the map marks no ledge (docs: the Tea Party Garden)
drop -90 -90 90 90 unseen          # the faces in that box left out (`<y0> <y1>` after it: between those heights);
                                   # `bodies`: not those stopping attacks alone; `camera`: the camera's alone; `camera_walls
                                   # <over>`: its walls taller than that, where Days's stand for them; `unseen`: those
                                   # stopping bodies and not the camera (KH1's invisible walls, its face flag 8); `walls`: its
                                   # walls alone (its floors and ceilings stay), where Days's own are kept; `ropes`: KH1's rope
                                   # ladders alone (its faces of type 11)
crate 4.77 6.12 5.46 10.67 6.59 10.63 6.63 11.71 5.5 11.75   # a thing with walls and a top of its own: its bottom and
                                   # top, then its corners from above (three or more), the map's units; stops everyone and
                                   # the camera. For one crate left of a pile KH1 has one hull about
wedge -0.15 -0.42 -0.08 -16.71 0.42 -0.08 -16.71 0.42 2.27 -19.76 -0.42 2.27 -19.76   # a crate whose top slopes: its
                                   # bottom, then each corner about it as x, height, z (the pirate ship's bowsprit)
move_pieces ... at ...             # the model settings' line as it is: pieces of joined faces told by a corner
move_faces ... at <x y z> ...      # the same for each face whose middle is at one of those places, before them: a house KH1's
                                   # collision has joined to its ground
drop_faces <x y z> ...             # such faces left out, whatever moves them: KH1's ground where the room's own is kept
drop_faces others                  # every face no `move_pieces` or `move_faces` names left out: a map drawn anew (`add_points`)
                                   # (`include`, `stretch_mesh`, its faces and its levels are the model settings' too)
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
push-out (`Ov107_AiState_ResolveContacts`) and a shadow glob's wall (`Ov294_TickEnemyAi`, cast as an attack) go through
`Ov107_CollectSphereContacts`, which measures each face's triangles (v0 v1 v2, v0 v2 v3) with `Tri_SqrDistToPoint`, in
20.12 with a 32-bit determinant (`(e0.e0 e1.e1 - (e0.e1)^2) >> 12`). Past 2^31 (a face about 27 units square) it wraps
and the face is missed: tt07's 30-unit wall at x -28.68 was 13.6 from a glob 0.18 from it (the compiled routine, run
offline; halved, 0.18), and mission 106's glob of group 9 fell to the floor. KH2's maps had up to 34 such walls a room
(Days's own rooms a few, mostly grounds, which that routine never reads). So before the build joins triangles into
quads, every wall triangle over a sixteenth of the limit has its longest edge halved, with every wall triangle on
that edge (no T-junction between walls), until none is; a join is refused whose two triangles would be over it.
Grounds and ceilings stay whole; the game's own faces kept (a gate's, a `col_wall`'s) are as it has them.

Days's swept wall test (`Coll_TestSweptSphereFace`, every sphere cast's: an attack's part, an enemy's move) reads x
and z alone against a plane distance with the height in it, so it takes a wall as upright: one leaning by `n.y` was
met `n.y` times its height off its place. Days's own walls stand upright. Built ones often lean, and Halloween Town's
rooms 6 and 9 lie 23 under zero: 666 walls of each were over 0.25 off, by up to 5, and attacks went through the rocks
(2026-12-23; bodies and the camera use the port's own tests). Many other rooms had a few. Since then a built wall that
leans has its plane's spare half (face +0x1a, 0 in Days's) set to 1 (`mark_leaning`), and the test puts the
heights in for it (`khdays_kh2_leaning_wall`); the game's own faces are tested as before.

tt08 into room 6's #24: of ID_'s 368 faces and CH_'s 147, 198 walls stop attacks alone (the visible planters, the
bushes' tops: attacks only, no body stands on them), 76 walls stop characters alone, 55 everyone, 29 floors (24 stone,
5 ground 0), the six steps (0x284: attacks and feet) left out; its shutter's wall (group 3) named `col_wall`, the wall
Days turns on and off with gate 0 (`Ov002_ConfigureGateFromPeerRow`); the exits `gate00`, `gate01` and the markers
`pent00_*`, `pent01_*` Days's, put on the map's ground (KH2_MAP_ROOMS.md). Feet: the KH2 models' IKAdjust
(`models.cpp`'s floor ray) casts into the map's own `ik` faces of the groups shown (`kh2_map::ik_ray`, as
`dk::Octree::intersectLineIk`).

**KH1's body.** In a room made from a KH1 map (its collision settings' `map` a `.bin`) a character (the player, a
party member) has KH1's player's body and sweep in place of KH2's (`kh2_body.cpp` `kh1_player`, `Body::kh1`). Sora's
body (`xa_ex_0010.mdls`'s collision part, its first record, `sub_14029A0B0`) is a sphere of radius 60 whose centre is
his height, 80, over his feet (`sub_140195180` takes the block's +0x24 off the place, KH1's y down): 0.60 and 0.80
of ours (KH1's cm as KH2's units; `kKh1PlayerRadius`, `kKh1PlayerHeight`), so no wall under 0.20 meets it (a curb, a
rim). KH2's body (radius 0.90 centred 1.15 up) reached under tables and into low gaps KH1's never meets. Its sweep
follows KH1's (KH1_REFERENCE.md, `sub_140195180`): a face of type 0 is a ground alone and never pushes the sphere
(the collision's key `kGroundAlone`, `ground_alone`), as a stair's tread or a table's top; no count of faces met gives
a step up (KH2's "atarisugi" held a body still against KH1's many small faces); steps of min(radius, height) x 0.7.
The sphere is pushed out along each face's normal and lifted only on the ground, out of the ground under its centre:
in the air a body slides off a bevel or down a slope from a wall. On the ground the feet go to the ground under them
within half the height (0.40) below; in the air they land on the ground they reach (KH2's rest of a lifted sphere a
radius over a slope is not taken: with the centre over the radius it sank the feet into a table). The port's `reach`
lets a fall an edge holds over the ground land within that much of it (an assumption from that rule: without it a
body hung on the convex edges of the hearth rug and the armchairs' fronts). The port also keeps KH2's undoing of a
move whose path crosses a face from its front (KH1 has none; ground-alone faces left out): a warped map's corners
left a body over a table's side, the next step into it. Checked offline by walking rooms 1, 5 and 10:
none through a wall or floor, no endless fall, false falls only off tables' rims.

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
- A party member brought back (2026-12-18). `Ov022_StepStuckRespawnState` puts a stuck one, or one left behind, beside
  its leader: of five tries the last is taken whatever wall is in the way, and the ground is the first met from 4 over
  the spot. In these rooms that was floor behind an invisible wall, or a top nobody stands on. Its spot now goes through
  `khdays_kh2_partner_spot`: the game's, else one turned by eighths round the leader, else those at 0.6 the distance,
  the first the body walks to from the ground under the leader with no shut gate between, else the leader's own place.
  Checked offline (walked: every place reached, 16 facings) in Wonderland's rooms 1, 2 and 3:
  none lands off the places the player reaches; the game's last try would for 2 to 9 in a hundred.
- Faces carry KH2's kind WALL (key bit 0x800), kind FLOOR (0x2000) and `nohit_floor` (0x100000: the body's pass
  skips it, key 0x1000); the
  room's grounds of kind WALL carry no Days `slide` tag (the studio's import still gives it).
- Enemies (since 2026-12-06): Days's own `Ov107_AiState_IntegrateVelocity` (its wall sphere cast, ceiling and ground
  rays) and `Ov107_AiState_ResolveContacts` (its sphere push-out, `prepare.py` scoping it as an enemy's), against the
  faces of KH2's enemy bit 0x20 as the room's blob holds them. From 2026-11-25 they took KH2's body pass instead; Riku
  (eh room 1) hung at an edge after his ground slam there (2026-12-05). The game's compiled code run offline on all 40
  KH2 rooms (tt, eh, he, bb; walkers and fliers of radius 0.3 to 4) found: no walker through a floor; walls crossed
  only by radii under 1 (bb 9/15's west wall, tt 20's east wall, eh 4's slanted rocks; Days's xz-only wall test met
  a slanted face where its plane crosses y = 0, until 2026-12-23), a few small ones wedged in corners, and spheres of 2
  or more resting on the he arena platforms' lips (z +-18.5), as Days's own rooms hold its large enemies less often.
  Not yet judged in game.
- `KHDAYS_TRACE_KH2_BODY` says, every 15th move, a mover's place, its move as asked and as resolved, its ground and
  contacts, and any move undone or landing not taken (with the sphere it used).
- F12 writes the player's (radius 0xd00) last 300 moves in our rooms to the session log, oldest first (`kh2 body:
  move`: frame, feet before and after, the move asked and taken, in the air before and after, the ground face's ref,
  list, key and normal, contacts, speed, flags), then each ground face's corners (`kh2 body: mark: face`), all in
  Days's world: a fall out of the map shows the frame it left the floor and the face it was on.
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

KH1's rooms keep a ground kind on every collision face too: its flags word `>> 18 & 15` (`sub_140191D30`), which
`sub_1402998A0` reads from the face beneath an actor (or 10 to 12 by depth while it wades under the height at +724) and
`sub_140295E00` plays from `footstep.bin`'s table by kind and character (docs/KH1_REFERENCE.md, "Footsteps"). KH1 names
no kind, so `kh1_ground` (`kh2_collision.cpp`) gives each KH1 floor Days's own room's nearest ground, what Days plays
there, except 10 to 12, Days's WATER 6 (assumed water: the kind wading gives, and Neverland's sea's). The installed
rooms' water surfaces are type 5, which the port does not stand on, so in practice every KH1 floor takes Days's ground.
Until 2026-12-17 KH1's faces left the kind 0, which `days_ground` made 11, so every KH1 room was silent.

## The map's effects

KH2 starts the map's own PAX (type 0x12) with it (`dk::Map::create`): each group shown starts every element of
that group (`ryj::PAX::start_group(group, 1, 2, ...)`), as `dk::Map::setVisibleGroup` does for one shown later. An
element's record (`ryj::PAX::ELEM`, 80 bytes): No +0, Id +2, Group +4, FadeoutFrame +5, BoneId +6, Category +8 (64
bits), Flag +0x10, StartWait +0x14, SeNo +0x18, Translate +0x1c, Rotate +0x28, Scale +0x34. The port plays them
(`kh2_map/draw.cpp`, with the KH2 effects' player, `kh2_fx_play.h`, the PAX's HD pages numbered after the map's models'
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

The port (`kh2_map::step`, `kh2_map/characters.cpp`) does the same on the map drawn this game frame or the last, the ID_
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

### Steps in a KH1 room

KH1 keeps its step effects in the room's own first `.dpx` too, by its directory's masks (`sub_1401DFFE0`: the first
element whose ground mask +16, event mask +20 and character mask +24 hold all the bits asked; Sora's character bit is
0). What starts them (docs/KH1_REFERENCE.md, "Footsteps", has the functions):

- The motion. An event of type 4 in an MSET motion names a number `a2` and a bone (`sub_140394900`, `sub_1402C2660`);
  its event bits are `0x80000000 >> (a2 / 8)` and `1 << (a2 % 8)`: walk's 1, a run's 10 at each foot and 2 four frames
  on, 18 at the hips, a jump's 8, landings' 11 and 8, an attack's 0 and 8, standing still 4 twice every two seconds.
- The water. An actor falling through its surface starts the splash 0x80000008 there (`sub_14029A3C0`).
- The ground. In water it is 10, 11 or 12 by the depth (under 20, under 50, deeper), else the floor's kind. The
  water's height is a face of the room's collision, marked so (`(flags & 6) == 0`, `(flags & 0xf0) == 0x50`), under a
  line down from 500 over the actor (`sub_140196A70`): nm00_02 has one over its river, nm00_01 the guillotine's pool.
- An effect in water lies at the water's height, turned as the actor; on ground it is tilted to the floor.

nm00_02's are 12 (a walk's), 13 (a run's foot, a jump's, an attack's), 14 (the wake at the hips), 15 (Sora falling in),
16 (another falling in) and 31 (the rings about one standing still), all for water alone. al00_01's `.dpx` has steps in
sand and al00_07's in water; those play in the rooms drawn with them too.

The port (`kh1_steps.h`, `wade` and `step` in `kh2_map/characters.cpp`): the player's and the party's steps come from
the same triggers as in a KH2 room and are asked for as KH1 asks (`events_of`), with a run's second splash and wake at
KH1's frames; the fall into the water and the standing rings are watched each draw (`wade`). The water faces are taken
as the map's collision loads and moved as its drawing is.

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

KH2's events set the fog themselves with command 0x49 (12 bytes: a frame u16, the fog's min and max u8 each, a 32-bit
near, the colour's three bytes, one more). Read from the data, not from code: of the 951 events in the 288 `ard/us`
files looked at, 19 distinct uses, most of them a map's own numbers put back (tt18's 179 and 195, tt23's 118 and 156,
tt14's 0, 255 and near 1000, each with the map's colour); no far is among them, taken as the map's. Four of the six
events in eh00 (501, 502, 504, 505) hold the round room's fog between 185 and 200 from frame 0, where the map's own is
0 to 165.33 over 3000 units: Days's scenes there take the events' limits by `fog_limits 185 200` in the room model's
settings.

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

## KINGDOM HEARTS FINAL MIX's rooms

A room's settings may name a KH1 room in place of a KH2 map: `map kh1map/<w>00_<nn>.bin` (the HD tool's `KH1_MAPS`
installs its `.bin`, `.img` and remastered assets; docs/FORMATS.md, "KINGDOM HEARTS FINAL MIX's rooms", the formats).
The model settings' `groups` is a mask of the `.mvbl`'s draw groups (a mesh box's +76); the collision settings'
`kh1_area` is the `.wdt` area whose event faces are on. Every other line of both settings works as for a KH2 map
(checked 2026-12-15): the frames (`map_frame`, `room_frame`), every `stretch` kind (`stretch_scale`, `_warp`,
`_rise`, `_tile`, `_still`, `_repeat`, `_hold`, `_light`, `_even`, `_lay`, `_whole`, `stretch_whole group` by the
meshes' groups), `move_part`, `move_group` (a mesh's group), `hole`, `hide_faces`, `hide_shot`, `shot_rise`,
`scene_rise`, `keep`, `group`, the `ride_` lines, and the collision's `keep`, `drop`, `name`, `fence`, `place`,
`solid`. `copy <map>` and `prop` take a KH1 room's `.bin` as their source as well as a KH2 map (`model_packets`),
`tex <n>` then a KH1 texture's number; `effect_off <element>` leaves out the `.dpx` element at every place the area
starts it. What only KH2's data has is not there: a KH2 map's glare (`glow`), its feet-on-slopes and footprint faces,
its light colours by face, its pieces (BOB). Verified in the PC exe (KINGDOM HEARTS FINAL MIX.exe):

- **Drawing** (`kh2_map/kh1_room.cpp` `load_kh1`): each mesh's strips as GS strips, upright as (x, -y, -z), its colour
  over 0x80, one-sided as the PC draws it: a strip with bit 0 or 1 in any vertex's `ends` (nearly all of them) is marked
  at load (`sub_14019A020` sets its word's bit 31) and drawn under D3D12's CULL_MODE_FRONT (`sub_140198B60`:
  `sub_1401078D0` sets the context's +132, `sub_1400F38A0` packs it into the pipeline key's bits 19-20,
  `sub_1400F8DE0` makes it the rasterizer's CullMode; the rest are drawn both sides, mode 1), its triangles wound by
  `ends` bit 1 (`sub_140121290`). The side kept was measured against the collision: the one `strip_triangles`'
  corners turn counterclockwise about (`kh1::strip_one_sided`). A vertex with bit 0x1000 among others (nm00_01's
  0xc1000) ends no triangle. Until 2026-12-15 every strip was drawn both sides: walls showed their backs from outside.
  Its texture is from the `.img`'s HD pages. Every room strip of the four worlds has PRIM 0x23c or 0x2bc (fogged). A
  strip's texture scrolls by its vertices' scroll slot (docs/FORMATS.md).
- **The passes' state** (`sub_140182250` queues a block of GS registers before each list, over the room's starting
  state, `sub_14018E540`'s):

  | list | state | what it does |
  | --- | --- | --- |
  | opaque, 10020 | `unk_1404DD110`: TEST_2 0x5010d | a texel of alpha 31 of 255 or less is cut (`kRoomCut`), any other drawn whole |
  | blended, 50000 | `unk_1404DD160`: ZBUF_2 with ZMSK, TEST_2 0x5000d | depth tested but **not written**: layers of one plane paint over each other in file order |
  | a piece, 40000 | `unk_1404DD0A0`: TEST_2 0x507fd (`sub_140181E70` queues it before each) | alpha over half (0x7f) drawn whole, the rest cut (`kPieceCut`), depth written |
  | after, 50100 | `unk_1404DD1A0`: ZBUF_2 without ZMSK | depth written again |

  Until 2026-12-18 the port wrote the blended strips' depth, from a reading of the starting state alone, and cut the
  opaque ones at alpha 0: the court's wall layers (about 4,100 pairs of overlapping blended triangles on one plane), the
  Lotus Forest's walls and reeds, aw00_08's stone path and aw00_01's flowers z-fought. A posed object's blended part
  writes none either (`sub_1401D67F0`). One-sided strips, not depth, keep a curtain's back folds out of its front.
- **Pieces** (an area's `item<n>`, the `.gvbl` its `.bin`'s second entry): `sub_1402A1A30` draws each through
  `sub_140181E70` at 40000, between the room's two lists, so solid under the state above (50010, blended, only while it
  fades as a whole: not in the port). `sub_14019E020` culls its strips as the room's: its slots' marker is 0x41260001
  (`sub_14019CF20` from `dword_1403E3390`), and every group read has a one-sided vertex. The port draws them so
  (`load_kh1_objects`). Two things follow. The conifers' shadows, vertex alpha 0x33, never pass the test: KH1 shows none,
  nor does the port (`cut_whole`; they were black squares to 2026-12-18). And a cloth modelled twice on one plane, a side
  each (the Queen's desk's), shows the side facing the camera; drawn both sides, the two z-fought.
- **Depth and order** (`kh2_map/draw.cpp` `kh1_depth_planes`, `gpu_native3d.c` `kh2_rasterized`): KH1's room vertex
  shaders (the exe's blobs at 0x1403b7370 and 0x1403bacb0) leave the depth to the rasterizer, z / w of the corners'
  clip positions, from a projection of near 4 and far 4e8 (`sub_14018D410` -> `sub_1400E8770`: m[10] = F / (F - N),
  m[14] = -N F / (F - N); a near of 0.2 only in world 6's room 7, the 100 Acre Wood), into D32_FLOAT_S8X24
  (`sub_1400FC960`) by LESS_EQUAL with no bias (`sub_140385A70`). A KH1 room is drawn so (`khdays_kh2_map_depth` 2: the
  `_z` pixel shaders). KH2's depth, the shader's at each pixel from a perspective-interpolated w, is another number:
  until 2026-12-15 a decal on its floor z-fought it (aw00_01's flowers: 51 blended triangles on the opaque floor's
  corners, 24 of them starting at another corner). KH1 draws the opaque strips in file order, then the blended
  (`sub_140182250` registers lists 10020 and 50000; `sub_140198B60` walks each in order; `sub_140386420` sets a strip's
  state), as the port's opaque pass and `alpha_packets` do. Still the port's own: a triangle crossing the screen's side
  is clipped and fanned (KH1's card keeps it whole in its guard band). That still made aw00_01's flowers fight their
  floor after the depth was KH1's (user, 2026-12-15): each is the floor's own triangle drawn again (meshes 58 to 61 on
  4, 5, 10 and 13, every corner the floor's, 0.000 apart), winning only by LESS_EQUAL on the same depth to the bit, and
  a third start at another corner than the floor's. The clipper walked each from its first corner, so a clipped copy's
  new corners and fan differed in their last bits. Now a corner made on an edge is found from the edge's inside end,
  and a clipped polygon starts at its least corner (`g3d_geometry.c` `clip_plane_f`, `start_least`;
  `native3d_finish.hlsl` alike): the same triangle clips the same, whatever corner it starts at, as on KH1's card.
- **Skies** (`load_kh1_skies`): the `.bin`'s entries 2 and 3 (`.gvbl`; `sub_140180AB0` -> `sub_14019D360`), both drawn
  (`sub_14017D580` sets 0x20), each at the eye's x and z, y 0 (`sub_140182190`); the second turned about y by the
  settings block's +52 a 60th of a second (`sub_14018D1F0`), rotate then translate (`sub_14019F4E0`). Their PRIM
  (the group's kind, 0x25c) has no FGE: not fogged. Pictures repeat (al00_05's ring runs u -3 to 1).
  `sub_140182350` queues their own state first (the block before `unk_1404DD100`: source over, no alpha or depth test,
  no depth written) at 10010, then sky 1, then sky 2 while `dword_14233FE08` has 0x20; equal priorities are drawn first in
  first (`sub_14028A900`), so sky 2 paints over sky 1. They are never culled (marker 0x41260004, row 4 of `dword_1403E3390`).
  A script turns sky 2 on and off (syscalls 507 and 508). nm00_01's second is a plain dark grey dome over the red clouds of
  its first, and nm01.ard holds a 508; its events' order is not read, but KH1 in play shows the clouds alone there (the
  user's shot), so Guillotine Square's settings have `hide_sky 2`. Of the 57 area scripts looked at (al, aw, di, nm, pp) no
  other has either syscall.
- **Fog** (`g3d_polygon.hlsli` `kh2_fogged`, the near negated for KH1): the exe's `sub_1402A0760`, F = a / w + b from
  255 at near to b past far, a and b from near, far, min and max (`sub_14018CC10`). Most rooms' near 2000 m, far 3000 m
  (none); real fog in al00_01, 04, 05, 07, 08, 09, nm00_01 to 05 and pp00_04.
- **Collision** (`kh2_collision.cpp` `kh1_faces`): the `.bin`'s first entry (a face that holds no body, passed (0x200)
  or of such a type, is held as a stair's tread inside a `solid` box: nm00_01's clock house steps); a face off by bits 0-2, or an event face
  (+10) of groups 1-99 of another area (`sub_140191040`). Groups 100 and up are scripts' (syscalls 132/133): kept as the
  file has them; where a script switches one off, a `drop` box takes it out (`script_off` its whole group: al00_07's 216). Some hold an object's
  shape (aw00_02's clock 208 and flower 209, aw00_03's machine 220, birdcage 223 and cages 250 and 251, nm00_02's
  spiral 170): those objects are drawn (below).
- **Camera**: the KH2 maps' camera (`kh2_camera_hooks.c` `frame_collide`: one line from the look-at, the eye 5 off what
  it meets) on the room's own faces KH1's camera meets (bits 0-3 clear, mode 7), as the map's CH_ (`kh1_faces`). Not on
  the `.bin`'s tenth entry, KH1's camera hull (`sub_140180AB0`'s `qword_142336BB8`; `sub_1401919D0` makes it the camera's
  queries'): used until 2026-12-18, it is coarse (aw00_01's 142 faces against the room's 2412) and stands well inside the
  walls, so the player walked past it, and it was then between them and the camera.
  Three faults together had closed the camera in on the player, room after room (found 2026-12-18): that hull; every
  camera wall given a back as a body's is; and the line itself, which was Days's wall cast (`Coll_TestSweptSphereFace`):
  it reads a wall by x and z alone, so a leaning wall was met where its plane crosses height 0. Days's walls hardly
  lean; KH1's and KH2's do. The line is now met in true space, from a face's front alone, as KH2 (`dk::Ray::
  intersectPolygon`) and KH1 (`sub_140190080`) do: `kh2_camera_cast.cpp`. The game's own faces a room keeps (its gates while
  they are up, `keep grounds`) are met there too since 2026-12-22, not by Days's casts: its floor cast (`Coll_TestRayFace`)
  tests a face's outline in x and z alone, 1/32 of the ray past each edge, so a floor standing nearly on edge is a wall
  without end. Halloween Town's room 7 has one by the bridge (normal -.988 .001 -.152), and the camera stuck to it across the
  whole yard (the user's F12). In Days's own rooms the camera skips a floor met past its bounds (`past_floor`).
  KH1's sphere (`camera_keep`) meets one of the game's own walls kept only while it is up, and never one named `nohit`,
  `nocam` or `sicon`, as the line's casts: until 2026-12-18 it met them all (al room 4's `col_wall00`, across the mouths
  of both its alcoves, held the eye 0.4 off).
  Checks made offline with the map's true shape had passed each time, the game did something else: check with the
  port's own code. Days's original camera (`Ov002_ResolveCameraAgainstCollision`) and enemies keep Days's cast.
  KH1's camera also meets the objects' collision (`sub_140196560` -> `sub_14018A1B0`, `sub_14018A410` mode 1: every
  face of a type but 0, whatever its bits): a piece's faces are the camera's too (`kh1_piece_faces`), the Bizarre
  Room's table and chairs. The camera's own behaviour
  is not KH1's (the maintainer's choice, 2026-12-15): a port of KH1's camera (`sub_1401E1920`, its sweep and pull-in,
  KH1_REFERENCE.md) was tried that day and taken out: it stuck to walls.
- **Shadows** (`kh2_map/kh1_room.cpp` `kh1_receivers`, `on_kh1_receiver`; verified in the exe 2026-12-15): KH1 draws an
  actor's shadow on its room's collision, not its drawn room. For each scene light with flag 4 (`sub_1402BD6F0`: a
  directional one by its direction, a point or spot one only when its line to the actor points down by more than 0.5),
  `sub_1402BDA80` gathers the faces in a box about the actor (query mode 0: bit 0 clear, then `sub_140192A60` /
  `sub_140192870`: bits 1-2 and **0x100** clear), and `sub_1402BEAD0` draws the shadow on those facing against the
  light. So 0x100 is KH1's no-shadow flag (aw00_01: 255 flat faces and nearly every wall have it, 264 floors not). The
  port keeps the KH2 maps' shadows (entries picked as KH2's, the shadow cast straight down) and leaves out of them, as
  `no_shadow` (KH2's row +0xc bit 0), every drawn triangle whose middle is not within 0.05 of a face KH1 would take
  (those bits clear, facing up), inside it: each strip list is split into runs of the same answer, in its order.
  Triangles the settings add (`add_faces`, `add_floors`: a room's own floors, drawn anew where KH1's collision is not)
  are not measured against KH1's collision: a level one (|n.y| over 0.7, `kh1_level`) takes shadows, any other
  not; they kept the packet they were copied from's answer, and nm00_01's new floors cast none (2026-12-20). A
  paving's tiles (`pave_disc` ...) go to a packet of their picture that takes shadows (`solid_packets(map, true)`), a
  wall paving's to the largest: in a wall's packet nm00_01's paved square took none (3618 walked-on triangles, 10 now). Its
  strength is the ground colour's alpha under the caster ("Characters", below). `sub_1402BEAD0` makes the shadow's polygons of those
  collision faces themselves (verified 2026-12-16), so a KH1 object takes a shadow only where its own collision's faces
  (a piece's, `kh1::read_piece_collision`, in the area's query) are such faces: its meshes are split as the room's
  (`add_kh1_receiving_runs`), and an object with no collision in the room (a lamp, a door, the clock) takes none. Room
  1's objects took shadows on all 1856 triangles, walls and sides; now 104, its table's and chairs' tops. KH1's shadow
  on an object stood on (`sub_140189E90`) is not read.
- **Characters** (`light` and `shadow_light_alpha_of` in `kh2_map/characters.cpp`; verified in the exe 2026-12-19): KH1
  draws a character, unlit, in the colour of the ground under it. Each collision face's flags name one (bits 11 to 14)
  of the room's sixteen (the `.bin`'s fifth entry; docs/FORMATS.md). An actor's move (`sub_1402998A0`) casts from 100
  over its feet down, keeps the last colour over no face, and `sub_1402A1320` steps the drawn one toward it by at most 4
  of 128 a frame (KH2's 16). The colour's alpha is its shadow's (`sub_1402BD6F0`, halved as KH2's). No light is laid on
  it: the default one has flags 7 and `sub_14029E5C0` skips those with 0x11; only event scripts add one that counts
  (`sub_1401A86C0`), which the port does not read. The replaced characters and the `kh1_actor` objects take it in every
  KH1 room; Days's own models, where none replaces them, keep Days's lights times it, as in a KH2 map. An effect takes
  none (no reader of the table is one: `lights_effects`): Days's effect models (`effect_model` in `models.cpp`: `ba/ef`'s,
  those named `ef_`, as Tinker Bell's glow `ef_tink`, a weapon's trails and hits) are drawn as Days does. Until then
  characters wore Days's ground colours and lights there (these docs wrongly said a KH1 room has no colours of its own):
  on the pirate ship white, where KH1's are a warm grey of 0.6 to 0.9. Standing on a KH1 object they take that object's
  own colour in KH1; here the room's ground under it.
- **Groups**: the `.wdt` area's mask is only the start; the area's script (`<w><area + 1>.ard`) switches pieces by story
  flags, and a second script machine others (docs/FORMATS.md). Each room's settings say which state they take and why.

The rooms (Days's room: KH1's room and area, the frame; settings in `tools/hd/kh2_maps/graphics/mi/wd/`):

A frame's height puts KH1's floor on the floor Days's actors stand on: its drawn walls' foot and its collision's plain
`ground`. Some Days rooms lay a second ground over it (aw 0: a footstep kind's sheet at 0 over the floor at -0.092);
fitted to that, aw00_01's floor stood 0.092 over the cutscenes' feet and the dark corridor's pool (2026-12-15).

| Days | KH1 | frame (scale, turn) | notes |
| --- | --- | --- | --- |
| aw 0, 13 | aw00_01, area 0 | 1.07, 180, (-0.2, -0.092, 0.05); x stretched | the rabbit hole's hall; its doorway's end the exit; its floor at Days's -0.092 |
| aw 1, 10 | aw00_02, area 1 | 1.436 x 1.45 x 1.469, 0 | the Bizarre Room (below) |
| aw 5 | aw00_02, area 2 | 2.111 x 2.136 x 2.161, 0 | its miniature (below); the full room lies west, past its walls |
| aw 2 | aw00_03, area 3 | 1.07, 270 | the court; the Queen's seat at Days's throne; scenery groups chosen |
| aw 3 | aw00_04, area 4 | 1.035 1.160 1.057, 90 | the Lotus Forest, KH1's drawn walls on Days's, its pieces laid out as Days's ("The Lotus Forest") |
| aw 4 | aw00_08, area 9 | 1.789 1.66 1.975, 270 | the tea garden, laid out as Days's, its table and chairs KH1's ("The Tea Party Garden") |
| al 3, 14 | al00_01, area 1 | 1, 0 | the desert, its sand on Days's heights, KH1's tiger head ("The Cave of Wonders' desert") |
| al 4 | al00_07, area 16 | 1.15 1.1 1.15, 0 | the cave's chamber of urns, its ground on Days's ("The Cave of Wonders' chamber") |
| al 6 | al00_01, area 0 | 2.4419, 4.578 | the desert of the cutscenes, Days's collision kept ("The desert of the cutscenes") |
| nm 0, 4 | nm00_01, area 0 | 1, 0; 1, 344.19 | one layout for both, laid out as Days's ("Halloween Town's entrance and Guillotine Square") |
| nm 1, 7 | nm00_02, area 2 | laid out as Days's | the hill's yard and the river's ("Halloween Town rooms 1 and 7") |
| nm 2, 3 | nm00_02, area 2 | its things alone, 1.03 and 1 | yards made anew, KH1's things in them ("Halloween Town rooms 2 and 3") |
| nm 6, 9 | nm00_05, area 8 | 1.1064, 0 | one drawing for both, its upper level lowered ("Halloween Town rooms 6 and 9") |
| nm 5 (8) | nm00_02, area 2 | laid out as Days's | the long yard, the wall that breaks ("Halloween Town room 5") |
| pp 0, 6 | pp00_02, area 8 | 1.3, 0 | the deck, its levels at Days's heights, Days's rocks about it ("The pirate ship's deck") |
| pp 1 | pp00_01, area 6 | 1.4167, 0 | the cabin, its things at Days's places and sizes, the two cabins below drawn ("The Captain's Cabin") |

No KH1 room: Wonderland's hedge maze (aw 7, 8, 9, 12), dp_00 (14); Agrabah's town at Days's size (al 0, 2, 7: KH1's
at 1.8 to 2.2 and laid out apart), its halls and corridors (1, 5, 8 to 13); Neverland's sea and isle (2 to 5).

Not yet: the animation records (pp00_03/04's: no room of Days's draws those; al00_07's is used only by groups Days's
room leaves out), the objects' own collision and scripts (drawn at rest), the effects scripts start, and the second
script machine's groups.

### KH1 objects

A KH1 room's settings may draw objects of its area: `objects <area> <program> <name> ...` (more lines add names; the
HD tool's `KH1_AREAS` installs `kh1map/<area>.ard` and its remastered `.cvbl` models and pictures in
`kh1map/<area>/`). Each named actor of that program of the area's `.ard` (docs/FORMATS.md, "The area's objects") is
posed at rest where the program places it (`kh1::pose_object`; `load_kh1_objects` in `kh2_map/kh1_room.cpp`): one draw
entry shown whatever the groups, a packet a strip, blended where its PRIM has ABE, its pictures cut at alpha 0 as the
room's; moved whole by the stretches as far as its place is (a group of its own past the map's 64).

An object's mesh is always drawn one-sided, as KH1's (`sub_1401DE700`: docs/KH1_REFERENCE.md); a piece's as its strips
say. The tiger's head has its mouth's lining on its skin's own corners: drawn from both sides the two fought.

Objects have no collision of their own here, so the rooms draw (the maintainer's choice, each room's settings say
which and why): those whose shape the room's collision already holds (its script groups, above), and those the player
cannot walk into (out of reach, or flat). aw01's doors (`_door1_aw01to02`, one model of three doors one behind another)
stand open as Days's do, Days's own door not standing in (the user's choice): its motion 1 (below). Days's exit is
crossed before them. Left out: other doors and exits, chests, pickups (`mo_item*`), Trinity
marks, the dog, event actors (`_*`, dummies), Days's own kept pieces, and the other states of an object drawn (aw04's
cage cover, `mo_cage3_aw04`).

| Days room (settings) | area | objects |
| --- | --- | --- |
| aw 0, 13 (`aw_01`) | aw01 | the chair and table floating up the shaft; the corridor's three doors, open |
| aw 1, 10 (`aw_02`, `aw_0204_1`) | aw02 | the little door, the table and chair; the bottles (#6) |
| aw 5 (`aw_02a`) | aw03 | both doors, the table and chair; the bottles (#17) |
| aw 2 (`aw_03`) | aw04 | the hedge and its top, the two conifer clumps, the Queen's desk, backboard and chair, the gear; the birdcage and its bird (`mo#32` cage) |
| aw 3 (`aw_04`) | aw05 | none in the room (its seven lotus buds left out); Days's three flowers (`mo#22` to `mo#24`) as KH1's buds |
| aw 4 (`aw_08`) | aw10 | the tea table, its seven chairs, the door of the house |
| al 3, 14 (`al_01`) | al02 | the tiger's head |
| al 4 (`al_07a`) | al17 | the south door |
| nm 0, 4 (`nm_01_1`, `nm_00`) | nm01 | the stone blocks (`item1` to `item6`), the gates, the bell, the pumpkin lamp, the clock's hands, gear and gyro, the three statues |
| nm 1, 5 (8), 7 (`nm_02`, `nm_03`, `nm_04`) | nm03 | the blocks of the stone steps, the gates' doors; room 1's gates 9 and 10 (#24, #6) their own doors |
| nm 2, 3 (`nm_02_2`, `nm_06`) | nm06 | the things' doors; room 2's gate 7 (#9) the cat house's |
| pp 1 (`pp_1`) | pp07 | the chair, the piano's stool, the door, the closed door of the cabin below |
| pp 0, 6 (`pp_2`, `pp_02_dp`) | pp09 | the three flags, the wheel, the door under the stern deck; room 6 the cabin's skull door |

Some of these KH1 spawns only by script, not as the area loads (their actor's +4 bit 1; docs/FORMATS.md, "The area's
objects"): aw01's chair and table, aw04's gear, nm03's spiral (not drawn since
2026-12-21: the hill's curl is the map's own, its group 3); the chair, table and gear are the maintainer's choice.
The scripts that spawn them are not read.

**Pieces** (`.mfa`; docs/FORMATS.md, "The area's objects"): an actor whose id's byte 2 is 5 is a piece of furniture,
named `item<kind>` in `objects` (its kind the item's index). Its model is a `.gvbl` in KH1's world (y down) whose
remastered file is `-<its .ard offset, hex>.gvbl` beside the area's objects; it is posed sized, turned and placed by
its actor (`kh1::pose_piece`), with no turn of its own, drawn with its own pictures (`-<n>.dds` in the same folder).

A name with `:<n>` (`item1:2`) is another of the same object, placed by a `kh1_place` of that name: a stair of four
blocks from two.

`kh1_place <name> <x> <y> <z> <turn degrees> [scale <s> | scale <x> <y> <z>] [tilt <x degrees> <z degrees>]` stands a
named object or piece somewhere else (map units, before the frame; y up, as `move_part`; the turn about y, after its
own; the scale times its own): where Days's own furniture stands, which is KH1's at another size or place. `tilt`
turns it about the map's x, then z, through its place, before that turn (a static object or piece, not a `kh1_play`
one): a state KH1's script poses that its programs do not (aw02's board hanging flat). `knots <x|y|z> <a> <b> ...`
(as `stretch_warp`'s, rising both ways; more than one axis allowed) reshapes it after it is placed, along the map's
axes: a place at a put at b, in proportion between knots, so a piece longer than KH1's keeps its ends' shape (aw04's
hedge); not with a turn or tilt. `tile` (drawing only) lays its pictures again where it was sized or knotted, so a
repeating picture repeats at KH1's size and is not drawn out (`relay_kh1_pictures`). Each triangle's ideal moves its
corners' picture places as far as the corners moved (in its own laying's proportion); corners KH1 joins (one place,
one picture, picture places alike or within 2% of whole pictures apart: KH1 lays each quad of a hedge as one picture,
64 to 16256 of 16384) are one, across all of a room's `tile` objects (a hedge and its top meet), and are solved
together by least squares, each edge weighted by one over its length. Laid triangle by triangle, the hedge's pictures
broke at 283 more edges than KH1's own (a face bent or a quad lengthened ends mid-picture beside one starting whole);
solved together they break only where KH1's do (76), at 1.3% from KH1's texel size on average, the rest in its
arches' thin bevels (0.6 of 333 square units over 25%). `prop_object <name> ...` draws named objects in a Days
model's place where it is not the room (a model loaded with the room, as a mission's bottles). It is drawn while the
room is drawn as its `map`, or as the one `room <map>` names (`room *`: in every room,
Days's own too, with that room's fog). `prop_shape <name>` draws it in place of
that shape of the game's alone: on its joint, with its material (faded as the game fades it), not while the game hides
it; `keep <name>` lines leave others of the game's shapes drawn. In a cutscene that draws the room higher or lower
(`scene_rise`, `shot_rise`), an object of the room's own map file goes with it, as a door must; `prop_unraised` leaves it
where the scene has it (one a character holds or throws). Its settings take `map`, `objects` and `kh1_place` lines, their place in the model's own units, with no frame (`KHDAYS_TRACE_KH2_PLACES`
logs, every 60th draw, a room's or prop's model origin, axes and size in Days's world, to work those units out); a
`kh1_play` object there is posed and drawn each frame as the room's are (`pose_prop_objects`). `kh1_hue <name>
<degrees>` turns that object's pictures' colours round the wheel, each as light and full as it was; `kh1_pose <name> <n>
<frame>` stands it still as its motion n has it at that frame (a lotus opened), not at rest; a `kh1_play` object plays
that motion and stands so while no clip of its `kh1_follow` plays (its `kh1_place`'s turn kept too). The collision's
`script_off <group> ...` drops the faces of KH1's script groups (a face's byte +11) the room's state does not have.
The collision's `objects` and `kh1_place` lines (no `tile`) give pieces their own collision (`kh1_piece_faces`:
`kh1::read_piece_collision`, the piece's `.bin` entry 0), placed, sized and knotted as the drawing's and moved whole by
the stretches as far as its place is, as the drawing moves the piece; they are left out of the stretches' other moves.

An object KH1's script spawns from a model file of its own (a `.mdls`, as aw02's and aw03's DOOR, the Doorknob, whose
actor has no place: type 2, place 0) is named by `kh1_model <name> kh1map/<file>`: its skeleton is the `.mdls`'s
part 0 MOBJ (`kh1::read_mdls_model`), its mesh `<file>/-<hex>.cvbl` and pictures `<file>/-<hex>.dds` beside it as an
area's objects' are, and its motions the `.mset`'s entry 0 MMTN (`kh1::read_mset_motion`, for `kh1_play` and
`kh1_motion`). It stands where its `kh1_place` puts it (needed), as a named object does in `objects` or `prop_object`.
`kh1_place ... on <shape>` ends such a place in a `prop_object`: the object goes with that shape of the game's model
(`polygon1`, the coffin's lid) instead of its first.
The HD tool installs the files `KH1_MODELS` names. The `.mdls`'s picture `-<model + 0x200>` (the Doorknob's `-2c0`,
192 by 1024) is a strip of eye frames (KH1's face patches), each two thirds as tall as it is wide: the Doorknob's 0 to
3 looking up, left, down and right, 4 closing, 5 shut, 6 sleepy, 7 wide. `kh1_face <name> <frame>` draws the model's
picture 0 with that frame over its lower left, where its eyes are (the Doorknob's `-1c0`: 0..192 by 128..256, its
frames' size); `kh1_face <name> none`, the model's own picture 0 with no frame over it. Inferred from the pictures; KH1's own copy (and how it picks a frame) is not read.

A prop's settings take `hide_faces` and `shut` too, in the model's units, after its objects are placed (a leaf's
keyhole plate). Three lines make a KH1 object follow the Days model it stands in for:

- `kh1_eyes <name> <texture> <frame> ...`: the face patch shows the strip frame named for the texture the game
  model's texture pattern animation shows now (`models.cpp` `pattern_texture`: its BTP0's last key at or before the
  frame; `none`: the model's own picture); `kh1_face`'s when it shows none named.
- `kh1_follow <name> <clip> <frame> ...`: while the game model plays that joint animation (by its name), the object
  is posed at the given frame of its own motion for each of the clip's frames (30 a second, between them
  interpolated); its own motion's time otherwise.
- `kh1_actor <name> ...` (a `kh1_play` object): lit and shadowed as the players and enemies in the room are. In a KH1
  room that is KH1's ground colour under it alone ("Characters", above). Elsewhere, Days
  draws a character in its contact ground face's RGB555 colour (the face's word at +0x84, `func_ov022_020965b8` into
  its scene node's +0x104, by which `NNSi_G3dFuncSbc_MAT` scales its materials); the object takes the colour of the
  room collision's ground beneath its place (`kh2_collision::ground_colour_under`, the collision body_room last gave), and, when the model drawing it lights its material, the game's lights on its normals as
  a replacement character (`light_actor`). It casts KH2's shadow of its own (`khdays_shadow_own_begin`,
  docs/CHARACTER_SHADOWS.md): Days gives its door models none.

Objects are drawn at rest unless `kh1_play <name> ...` names them. KH1 plays an object's motion 0 (its MMTN part;
docs/FORMATS.md, "An object's motion") from spawn, a frame each 60th of a second, over again at its end
(`sub_14029F0A0`). A named object becomes a map piece standing where its actor does, its corners on their joints,
posed each frame by `kh1::object_joints` (`play_kh1_object`, `kh1_joints` in `kh2_map/kh1_room.cpp`); one this can't
pose (a vertex weighted over joints, a joint aimed or bent by IK) is drawn at rest, said in the session log.
`kh1_motion <name> <n>` plays its motion n instead (a still pose or a loop as that motion is). pp09's three flags play
(their 220-frame wave); aw01's door plays its motion 1, a still pose whose constants turn its doors (joints 2, 5 and
8) 90°, 100° and 135° about y, where its motion 2 (the 110-frame opening) ends; its motion 0 holds them shut. For the rest:

- The flower, wheels, birdcage, bell, pumpkin lamp, gear and gyro: motion 0 moves only joint 0, which no vertex uses.
- The spiral and the cages: the spiral's motion 1 uncurls it and ends exactly at rest; the cages' 28-frame motion 0
  drops them to rest. Rest is what their collision groups hold.
- The lotus buds and the lamp: their motion 0 is a still pose that places the root joint by the motion's helper
  nodes (verified in `sub_1403900B0`: flags & 3 == 2 take the helper's turn, bits 11-19 its place). It turns the
  buds 116° over and puts the lamp 1.6 m from its place. The lamp's does not look like KH1's room, so a script or the
  game's own code must change it; that is not read, so it stays at rest. The buds' does (2026-12-18, seen on its stalk):
  the bud hangs forward from the stalk's bent neck, the neck's golden cap inside it, where at rest it stands beside the
  cap. Their motion 1 (110 frames) opens the flower, 2 (108) shuts it (`kh1motion --ard aw05.ard 6`).
- The skylights: motion 0 opens them over 10 frames, holds, then snaps shut each 80 frames unless a script holds
  its last frame (actor +352 flag 8). Not read, so they stay shut.

### Wonderland's Bizarre Room

Days's rooms 1 and 10 (the room at its size) and 5 (its miniature) are KH1's aw00_02, areas 1 and 2 (2026-12-15).
Room 10 is room 1's drawn room cut in three models (#31, #38, #39), and its collision is room 1's without the bottles'
own (col_btl: a `nocatch` ground) and the two seat walls, its exit `gate53` in `gate03`'s place. Room 11 draws only
the door and bottles (#28, #6) and no room, so it takes no settings.

- **Frames**, measured from above: Days's walls (room 1: x -19.83 / 20.37, z ±20.57; room 5:
  x -6.36 / 5.46, z -6.48 / 5.62) on KH1's (x and z ±14; the miniature's x 17.2 / 22.8, z ±2.8). Days's rooms are
  not KH1's proportions: x and z differ by 2.3%, so each axis takes its own scale, the height their mean (textures
  stretched under 1.5%). KH1's hole at `gate03` lands within 0.2 of Days's gate, and the miniature's door on gate 14
  within 0.14; no kept KH1 face stands before either (a ledge over gate 14, 1.61 to 2.18 up).
- **One state each**: KH1 paints the room's things flat on its walls and floor, and its puzzles make them 3D (the
  script turns the painted group off and the 3D one, its object or piece and its collision group, on). Each is drawn
  in one state: 3D where Days's is 3D, else painted (the maintainer's rule). The clock, table and chair are 3D (KH1's
  clock object, collision group 208; the pieces), not painted (13, 8, 9; 25, 23, 24); the bed is flat on the west
  wall (area 1's group 7, area 2's 22; not lying across gate03's way, group 1 or aw03's item 0, nor collision 202);
  the pot, flower and book are painted (10, 12, 11; 21, 20, 27), not 3D (2, 3, 15, 16, the flower object; collision
  127, 203, 209, 216, 217). Groups `1cd1` (area 1) and `8764000` (area 2).
- **Days's floor twice**: Days's room 5 model has no floor; missions place `mo/mo#21` (`02a_floor`) at its middle.
  Over KH1's floor it was drawn twice and flickered; its settings hide it while the room is KH1's (`room`).
- **Furniture**: Days's table, chair and bottles are KH1's arrangement at another size (room 1: 0.694 of the map's,
  the table 1.006 times KH1's own; room 5: 0.496 of the miniature's). KH1's table and chair (pieces) are placed on
  Days's (`kh1_place`) and stand on their own collision (`objects`, their `.bin`'s entry 0), out of the moves. KH1's
  bottles are drawn in Days's bottle models' place (`prop_object`), as tall as Days's. KH1's clock stands on Days's (`kh1_place`, 0.835 of its
  size: Days's clock's width and height 0.82 to 0.85 of KH1's as framed); in room 1 its collision (group 208) is moved
  with it by the collision's `move_part` (the same place, turn and size), in room 5 (no KH1 collision there) Days's
  clock box is kept. The doorway KH1's painted clock hides (Days has none) is closed: the wall's tiles one tile along
  copied into it just behind the wall (`copy ... cut`), its passage hidden (`hide_faces`). A setting's copies are
  drawn whatever the area's groups (area 2 has no group 0). The painted bed is 0.793 of its size from its north end,
  Days's length, clear of the clock.
- **Doors**: KH1's little door (`_door_aw02event`, `_door_aw03event`) stands closed in place of Days's (room 1's
  `door00` and `door02`, room 10's in #38, room 5's in #29: not drawn); KH1's script group 213 closes the hole at the
  wall. The door and its frame (`-b7105`) are one size, 0.613, moved together so that the leaf
  (`aw02 -5ab40`, KH1 x -1 to 1, the frame's opening) lies on Days's leaf: its middle at room x 0.8725 (Days's
  `door02`, x 0.05 to 1.54), its front at Days's depth (room 1 z -20.18, room 5 -6.43), the frame round it (KH1 x
  -1.50 to 1.40) round it covering the giant door's hole for it, its shoulders too: 0.613 is the least size (from
  0.53 by 0.001, plus 0.005) whose frame outline holds every corner of the hole (at the leaf's 0.567 the hole's
  right shoulder, 1.585 up, stood past the frame's 1.474 and the sky showed). Its collision is the wall that closes the hole,
  moved onto the leaf's front: a body stops at Days's door. KH1's leaf has its keyhole plate cut through it (x 0.26
  to 0.78, y 0.66 to 1.41), where KH1's Doorknob sits. Days's Doorknob is KH1's (`xa_aw_1090`, `kh1_model`,
  `prop_object`) on that plate, playing its motion (`kh1_play`), lit by its ground and casting a shadow
  (`kh1_actor`): the door models' asleep, eyes shut (`kh1_face 5`; #28 at room 1's door, scale 1.6717 on the 0.53
  leaf; #29, 0.4925) and the cutscenes' own awake (`mi/ch/48.z`'s `e_doo_hb`, the only Doorknob EV_AW 5 draws:
  traced at Days's world (1.1458, -0.1392, -20.1828), size 3.15, unturned, so its `kh1_place` is the same room place
  in its units, scale 0.5307). The cutscenes' follows Days's: its eyes Days's BTP0 (`e_do_eye322` blinks 003eye_01
  open, _02 half, _03 shut; 323 holds _02, 324 _03): open its own face, no strip frame (`none`; the user, 2026-12-16),
  half and shut KH1's strip frames 4 and 5 (`kh1_eyes`), its mouth Days's clips (`e_doo_322` idle, 323 and 324 talking): each frame the
  frame of KH1's one motion (its snore, frames 0-119 opening the mouth, by the spread of its lip joints 136-155) as
  far open past its rest as Days's mouth is (its skinned upper lip, mouth_3/6/7, over its lower, mouth_11/10/down) in
  each face's height (`kh1_follow`, worked out from the studio's export of `e_doo_hb` with its animations). KH1's `.ard`
  gives DOOR no place; aw02's script's cameras look at cm (53.0, -120.6, 1392.9), the knob's middle; it is sized to hide
  the plate (2.35 times KH1's size). Before 2026-12-15 a `prop_object` with `kh1_play` read no model and fell back to
  Days's Doorknob. Nothing is copied behind the frame (the giant door's panels 0.4 behind it showed as a dark notch over
  its shoulder). The miniature's door to the big room (`o_door_aw03to01`) is drawn on gate 14. Room 5's leaf is drawn by
  the door models, not the map, as Days moves them: EV_AW 3 turns #29's `door` node to -68° at 944 and back to 0 at 3648
  (`Ov023_Cmd_SetEntityAngles`, op 1.30), then puts #29 away at 4376 and plays `mi/ob/52.z` (`aw_02adoor2`, Days's
  leaf alone on its `door` node) from 4448 (EV_AW 48 turns #29's back). Each draws KH1's leaf on its node (`objects
  aw03 0 _door_aw03event`, `prop_object`), its keyhole hidden and shut, #29 the Doorknob with it; room 5's map draws
  no leaf.
- **Walls that open**: room 1's collision keeps Days's two switchable walls (`keep`): `col_wall00` (x -19.87 to
  -16.85, seven walls and three grounds) round the armchair missions 201 and 8001 put by the west wall (mo#129
  `aw_chair`, drawn as KH1's armchair 1 at Days's chair's size, `prop`), and `col_wall01`, the fireplace's mouth (x
  15.55, `nohit`). KH1's own wall before its grate, always there, is dropped so that Days's decides. Room 10 has
  neither (no `col_wall`).
- **The fit** (2026-12-15, written by `tools/hd/kh1_rooms/aw/aw_fit.py`, room 5's by `aw_fit_mini.py`): KH1's things are
  put on Days's drawn ones (`--room-model`), never stretched. Whole objects keep KH1's proportions, each moved and
  scaled onto Days's (`move_part ... scale`: the armchairs, crates, desk, oven, fireplace and its hood, doors, windows,
  timbers, pictures, the ceiling lamps under Days's ceiling); the giant door is one part (KH1 x -4 to 5: in two, a
  warped strip and a moved part, a crack opened between its panel columns). Flat surfaces are re-laid at their tile
  (`stretch_warp` knots on tile edges, `stretch_still ... like ... tile`), so wallpaper, stone and timber repeat as
  KH1's; the walls are cut to Days's rail height in the paper's blank bands. Where a move leaves a gap behind (the
  doorway behind the clock) KH1's own tiles are copied in just behind; the closed doorway keeps its passage's floor
  (`hide_faces` above it), which shows through the 0.02 between the room's floor and the copied tiles.
- **Where moves and warps meet** (2026-12-16): KH1's timbers, hearth and walls share corners where they touch, and a
  warp meant for one took the others. The timbers' feet are warped alone (`tex 22`), the east wall's warp leaves the
  hearth's edging and the floor at its corner out (`tex not 4 25 44`), and the hearth's warps the timbers (`tex not
  22`): a timber's foot had been pulled 0.6 along the hearth, the edging folded. The fireplace's slanted side over the
  oven is moved apart from it (`OVEN_TOP`); the oven's own top corner under it (KH1 10, 3.6, -4) took the fireplace's
  height (2.94 against the oven's 2.75) and opened a wedge up the slope's edge: put on the oven's top by a
  `stretch_rise` at that corner alone. The hood's foot plate over the chimney's column is drawn out to the wall's band
  (x 13.8; it stopped at 13.5, the column's top showing beside it). The timbers' pictures follow `stretch_still`'s
  corners (without `like`), which no longer meet at hairline seams.
- **The south door's hole** touches the door strip's edges (KH1 x ±4, 3.0 up) at the frame's widest, where the
  frame meets them. The strip's height warp stopped a hair inside its edges, so that corner stayed at the wall's
  height (2.75) while the frame's widest point went to 1.89 with the door: a sliver of the hole open beside the frame
  on each side. The warp now fades out over 0.3 past the edges (the drawing cut where it fades): the hole's corner
  goes with the frame, and the paper beside the strip is eased to it.
- **The tap** is on the east wall by the south-east corner, as Days's `tap00` (its rail's top 10.22, the tap from
  10.41). KH1's rail drawn there is taller than Days's (its top 7.60 in the map's units, Days's 7.05), so at Days's
  height the tap's foot was inside the rail; it stands over the rail as drawn as KH1's stands over its own (its wall
  plate 0.47 over the rail's top at KH1's size, here at half).
- **Floors under a warp**: KH1's floors have corners on a neighbour's edge (a T: the floor's end at the giant door's
  foot, z -13.35), which a warp's fade (its weight from 0 to 1) took off that edge, opening a slit a body fell into
  beside the little door. A floor (not a rise's) is cut where each warp's weight fades (`MapWarp::pieces`
  `at_fade`), so its edges follow the warp there; one a warp still folds face down is left out, its ground covered
  by the two it folds over.
- **Broken triangles** (2026-12-16): KH1's own collision is sound (aw00_02: no face with no area,
  bent, not convex, off its plane or outside its grid node), but its floors don't join (23 T-junctions, 55 floors 0.1
  to 2 cm apart), and the cuts, moves and crack fills left room 5 with 11 triangles of no area, 284 floor slivers
  under 1 mm, 5 repeated and 6 walls laid flat (a cut band squashed at the rail's top). `clean_triangles` merges each
  sliver into its neighbours (its corner moved onto its long edge, every triangle sharing it moving too), then drops
  what has no area or a merge folded face down and repeats (same corners and winding: a wall's back is its own); a
  KH1 wall (not a ground) a warp lays past the floor test (`rests`) is left out. Room 5: 494 corners merged, 586 and
  23 dropped, 6 walls; room 1: 164, 220, 74, 3. The floor covered is unchanged but for points behind the east wall
  and single points on moved edges; the walk finds no new fall (room 1's south-west desk hollow remains).
- **Floors facing nowhere** (2026-12-16): the falls in room 5 (F12's movement log: Roxas left the floor at 2.09
  -3.91, 2.19 -3.25, 2.20 -3.76 with face 0x3009ac08 under him) were a quad whose first three corners lay within
  1/4096 of a line. The game rebuilds a face's normal at load (`RoomPoly_BuildPlanes`: v1 - v0 cross v2 - v0, each
  term (+ 0x800) >> 12), so it got none and the body took it for no ground. The collision build now starts each face
  at a corner the game's normal holds by (STUDIO.md, "Rooms"). Walked offline with the game's planes, room 5's endless
  falls went from 126 to 15 and room 1's from 294 to 115; those left are the south-west desk hollow, which has no KH1
  floor (room 5's in the same corner, beside the box at -4.85 3.7, likely the same hollow: not checked against the
  drawing). Room 5 leaves out 105 slivers the game had no plane for, room 1 36. Every room built from a map has this
  fix, KH2's too.
- **Floors off their corners** (2026-12-18, al room 3): a normal near enough (within 8 degrees) still stood a figure 0.28
  over the far end of a long joined face. Two triangles are now joined only when the plane the game works from the
  quad's first three corners holds the fourth within 0.01, and each face starts at the corner that plane fits best by.
  Over the 55 rooms built from maps the faces more than 0.02 off a corner went from 73 to 33, the
  most from 0.54 to 0.09: what is left is slivers no larger than the game's rounding, and two faces of pp_4.
- **The fit's collision**: the same moves on KH1's faces (the drawing's `move_part` lines; `floors_stay` keeps the
  room's floor under a piece, `stay` its wall behind it), and a `fence` where a move opens a way out of the room (under the
  desk's top, the stove post's foot). A fence is taken by the stretches, warps and cuts as the map's faces are, so it
  is given where those take it to the room's place. KH1's effects (the lamps' glows) and objects with no `kh1_place`
  (the miniature's `o_door_aw03to01`) move with the part they stand in.
- **Room 5** is room 1's fit carried onto KH1's miniature (a fifth of the room, 20 east: 92% of its triangles are the
  room's so, the rest its own door): every place and box at 0.2 x + (20, 0, 0), every size kept, `floors_stay`'s
  0.25 a fifth (0.05: the armchairs' seats, 0.13 up, stayed on the floor with 0.25). Days's room 5 is room 1 at 0.294
  but for its desk and box, taller (1.03 and 0.53: 3.50 and 1.79 at room 1's size, against 3.28 and 1.42), whose moves
  are scaled up to them. Its fireplace is shut, as Days's (a wall at its mouth; room 1's is open over a 2.2 grate).
- **Days's wall lamps** (mo#25, room 5's mo#27 at 0.30 of it) stand 1.03 (0.31) before Days's wall planes; with KH1's
  room drawn they are moved back along their own z by 0.725 (0.218, `shift`): the plate on the rail, the arm on the
  wall.
- **Checked offline**: the floors from above against Days's (the same heights but for Days's
  own collision, the oven's top 0.3 longer than its drawn top, the folding bed), and a walk over every floor top
  (from each arrival and dropped on every top, no jumps): every exit and place reached, no body through a
  wall or floor, no fall without end (rooms 1, 10 and 5).
- **Seams and holes drawn over** (2026-12-16): the little door by the clock's leaf plank wall is carried over its
  closed doorway with `copy ... laid` (flush, the planks meeting); KH1's keyhole plate under the Doorknob is hidden
  and the hole it hid in the leaf `shut` with the leaf's own planks (its picture has them); the south door's height
  warp is `whole` (its fade strips sheared the carrot tile beside the frame from y 2.65 to 3.86 over 0.3, and pulled a
  sliver of the paper above the rail down to 3.97: none now); the miniature's floor takes room 1's `like` laying (36 triangles off before, none after). Rooms 1, 5, 10.
- **The table's top and the body** (2026-12-16): the miniature's table is right (its drawn and collision tops 0.64,
  Days's 0.649; the body rests there at 0.640 offline). In a KH1 map the character also takes Days's own head test
  (`Actor_ResolveGround`, `kh2_body.cpp` `days_head`, in the air): KH1's sphere (Sora's, its top 1.4 over the feet)
  is lower than Roxas's head, which went through the table's 0.16 top on a jump under it; Days holds the feet its
  head's height (the owner's +0x14c, plus +0x148 for one of the handler table `data_02042910`) under the ceiling. The
  head height is read from the game at run time: not seen offline. The mission's table is also an object of its own
  (mission 201's script makes a nameless piece class of kind 8, 0.70 by 0.65, at (-0.761, 0, -0.444)): the port's
  step places (`RoomMove::apply_standing`) lifted it onto KH1's table foot 0.24 up under the top, so the player stood
  on 0.889 and the examine point rose 0.24. A plate under another ground less than 1.0 over it lifts nothing now.
- **Falls through the hood** (2026-12-16; the user fell through it too: not an enemy matter): the three fireplace
  `move_part` boxes overlap and move y apart, and `cut_at_parts` cuts KH1's closed hood at every box side. A cut
  piece on a box's side lies a rounding outside it, so no part took it and it stayed at KH1's place; the pieces
  beside it moved, and the slope's chamfer kept an open edge whose edge push (`pass`: the nearest edge point) threw
  the player's sphere into the hood (replayed from the F12 movement log: from (16.475, 5.218, -3.895) to 16.929, then
  down to the floor inside). Now in a KH1 map a part takes a piece within 0.001 of its box; a corner on its part's
  side inside another moving box moves with that box; and an unmoved piece's corner on a box's side is pinned where
  that box moves it, unless overlapping boxes move it apart. Checked offline: both logged sequences replayed with no
  fall into the hood, and the room walk unchanged (0 through a wall or floor, no endless falls). A one-sided sweep
  (KH1's, `sub_140190080`) was tried: the walls' backs the port adds then let the walk out through the west wall.
- **The Bizarre Room black after a cutscene** (2026-12-16): rooms 4 (large map) and 15 (miniature) draw the same KH1
  file, and the map is drawn in the frame of the room the game took up last on it (`kh2_collision::map_frame`). A room
  loaded again at its old address was found among the held rooms without moving last, so after the bottle cutscene
  (its stage room 4) the miniature was drawn at room 4's frame (scale 1.436, not 2.111): the camera outside the map,
  all black but the bottles. A room found again now moves last (`find_held`).
- **Grounds of the game's own** (2026-12-17): a Days face the settings keep (`keep col_btl`, the bottles' top at
  4.01; `keep col_wall00`, the mission armchair's seat) carries `kAlways`, which the body's own ground search leaves to
  Days's casts. Its floor pass (`Mover_ResolveFloor`) was taken only for an object (+0xec 1, or 2 with an object in
  the hit record's +0x50), so on those tops the player stood on the wall alone and fell through. The pass is now also
  taken when the hit record names a kept ground of the room (+0x48 the model, +0x4c the face: `kh2_collision`
  `game_ground`).
- **The west wall's broken shelf** (2026-12-17, from the user's KH1 shot): KH1 shows the wall after the board's wire
  snapped: the picture (group 5, `-a7106`) in place of the blank canvas (group 4, on the same faces), the wire's arm
  (group 6) gone and its snapped hook (group 0) left. The board is not drawn (the user, 2026-12-17, after it was
  tried on the alcove's sill and hung flat by `kh1_place ... tilt 0 -90`): `item2` in room 1 (-14 15.5 10 in every
  program of aw02.ard) and `mo_rack_aw03` in the miniature (17.2 3.1 2, a static object without motions), both a
  shelf as their programs place them. Room 1 `groups 1ca1`; the miniature `8784000` (picture 19 for canvas 18, arm
  17 out). Both pictures' `move_part`
  take tex 39 with tex 17. In the miniature the rabbit clock stands on the wall as in room 1 (x 17.2, aw03.ard) and
  the book lies on the desk's top (0.484; it lay 0.029 under it).
  The bucket hung on the east wall is group 26 (`-e7104`, blended; the miniature's 28): room 1 `groups 4001ca1`, the
  miniature `18784000`.
- **The camera** (2026-12-17): after the KH2 camera's line (`frame_collide`, 5 KH2 units off what it meets) a KH1
  room's eye is pushed off the camera's faces as KH1's sphere is (`khdays_kh2_collision_camera_keep`; `sub_140196560`:
  40 of KH1's units, tested within 40 - 0.008, plane then edges, four rounds): 0.4 of Days's units in every room, a
  figure's size and not the room's (until 2026-12-18 scaled by the map's frame). The line and its offset stay.
- **The ceiling lamps' flames**: entry 6's keys 4 and 5 start element 0 at the lamps (turned half about x, size 0.8):
  a model (`pppDrawMdl3`, 120 quads, 64 x 126 cm hanging from the lamp's cup, alpha about 0.3, orange), moved with
  the lamps' `move_part`: the lamps' glass, not their flames (the user, 2026-12-17). The flames are the second
  `.dpx`'s element 4 (number 2: flame sprites and shapes, looping) at entry 8's keys 4 and 5, the miniature's
  element 5 (number 4) at keys 14 and 15: `kh1_script_effect 4 5` (`14 15`), not the sconces' keys 2, 3, 12 and 13.
  The session log says each KH1 effect's first draw (`kh2 map: <file>'s effect run <n> ... drawn: ... its first
  corner at ... on the screen`).
- **The KH1 Doorknob** is a `kh1_actor`: lit and shadowed as the room's characters are (its ground's colour, KH2's
  shadow). In KH1 it is an actor lit by the scene's lights that count ("Characters", above: none unless a script adds one) (`sub_14029E5C0`: an ambient plus the
  directional lights in its mask, `sub_14029DC30`) and shadowed by each with flag 4 (`sub_1402BD6F0`; the default
  light, `sub_14029DF20`, is directional, flags 7, white, pointing (0, 1, 0): straight down, KH1's y down); KH1 adds
  the room's lights from its event scripts (`sub_1401A86C0`). KH1 renders the actor from the light into a texture
  (`sub_1402BE180`) and lays it on the faces under it (`sub_1402BEAD0`): a silhouette, as KH2's.
- **The little door as Days's** (2026-12-16, from Days's room 1 and 5 models and its door models, the studio's
  exports): the frame's every edge on `door00`'s by `move_part ... knots` (room 5: x -0.616, -0.508, -0.078, 0.032,
  up to 0.5522 inside and 0.627 outside its shoulders, 0.6357 and 0.7646 at its peaks, its front 0.138 before the wall
  at z -6.341, its passage back at -7.145; room 1 the same at its size, its depth already Days's). KH1's jambs are
  unequal (0.112 and 0.090 in room 5, Days's 0.108 and 0.110) and its frame stood 0.196 out: aslant, its right jamb hid
  the Doorknob, which Days's shows. The leaf is `door02`'s width, height and depth (room 5 x -0.5115 to -0.075, front
  -6.4236, 0.02 thick; room 1 0.0547 to 1.5391, front -20.1836; the event's `mi/ob/52.z` too), its keyhole boxes moved
  with it. The Doorknob is the size of Days's (`e_doo_hb`'s mesh x -0.087 to 0.083, 0.174 to 0.536 up; the missions'
  `aw_02door` plate x 0.8562 to 1.4226, 0.4536 to 1.6245; #29's plate x -0.2757 to -0.1092, 0.1333 to 0.4774), KH1's
  origin at its foot (its joints, frame 0); its depth kept in proportion to `e_doo_hb`'s nose (aslant, as far out as
  Days's). In EV_AW 3's and 5's shots the knob's box is within 2% of Days's (KH1's is a little taller for its width).
  Its eyes when open are its own picture's (`kh1_face doorknob none`; frame 7 before 2026-12-16).
- **The exit behind the miniature's door** is open (the rabbit runs through it): the giant door's hole for it is
  larger than Days's frame, so the hole outside the frame's opening is covered on the door's front by `shut ... poly`
  (a convex polygon, each of its triangles laid as the door's face holding its outline edge, so the planks run on with
  no seam: KH1's laying differs face to face and wraps at face edges). Room 1's is laid so too (2026-12-16; its
  cover had been a rectangle 0.03 behind the door, a gap round the knob door in the big room).
- **The collision's walls on the drawing** (2026-12-16): room 5's west fence stands on KH1's hull (room x -6.276,
  0.04 before the drawn wall; it was 0.085 behind), and both rooms' little door frames carry the drawing's `knots`
  (room 1's jambs were 0.043 off the drawn ones).
- **The shelf's ledge** (2026-12-16): the shelf high on the north-east wall is moved down to Days's (`move_part ...
  tex 30 31 6 29 62`); behind it KH1's ledge front dips (a corner 0.033 under its top at z 0.93, dark in KH1's
  colours, hidden by KH1's shelf) and showed as a black sliver beside the moved shelf. Those faces are hidden and the
  front `shut` flat in its plane, laid as the front beside it (`aw_02a`, `aw_02`, `aw_0204_1`).
- **The clock's doorway's collision**: the fence closing it stands on KH1's own wall faces beside it (map x -13.8,
  0.2 before the drawn wall, room x -19.547), not on the drawn wall, where the player walked 0.29 further in.
- **Left out**, as Days's rooms do not have them: the toys and the shelves and rack they stand on high on the west
  walls (aw02's items 1 and 2, aw03's rack and toy), aw03's book object, the gumi, chests and pickups. KH1's base room (group 0: its high shelves, mounted head and picture frames) is drawn as
  KH1 draws it. Days's lamps (mo#25-28) are kept: KH1 has none.

### The Queen's Castle court

Wonderland's room 2 (mi/wd/wd_aw: model #8 `aw_03`, collision #7; cutscenes staged in member 7: EV_AW 14, 17, 27, EV_DP 1) is
drawn as aw00_03 (area 3 of aw.wdt, its objects aw04.ard's program 0), the maintainer's arrangement of the court as
Days's (2026-12-17; the user: a box at Days's size with the exits where Days's are, every prop sized on its own):

- **The box**: aw00_03 is a quarter turned (the Queen's seat at Days's throne, the west wall) and 0.99278 its size
  every way (its x walls on Days's north and south walls). Days's court is 2.69 longer, and aw00_03 is drawn out to it
  evenly, its pictures with it: 1.4465 over the 14 from the throne's wall to the south doorway's middle (`stretch z -6
  1.4465 over 14 drawn`: 1.103 times, the middle on gate 11's, room x 0.855), then 1.2451 over the 14 past it (1.089
  times, the far wall on Days's east wall, 15.99). Until 2026-12-18 it was opened at two lines, where every picture was
  carried on: hard cuts showed in the wall paintings, which don't repeat. Only the clouds and grass tufts still move
  whole (`stretch_whole ... each`). The placed props stand where they did (`kh1_place` is read before the stretches).
- **Checked offline** (2026-12-17, second pass): the player's body walked over the collision from every
  arrival, start, chest, emblem and hedge top: every floor and both exits reached, no fall through a floor, nothing
  climbed onto the heart; the hedge tops walk end to end (the north one split by the arch's pillar, as Days's), the
  backboard's top (0.17 wide) is too narrow to stand on. Doorways 1.99 wide (Days's 2.27 east, 2.42 south) on Days's
  middles; the thorn gate of missions 203/204 (1.92 wide) fits. Walked again after the even stretch (2026-12-18): the
  same, the west doorway now 2.4 wide on its wall.
- **The chair** can't be walked into, as Days's: its collision has an invisible wall across the throne's recess in
  front of the seat (room x -13.04, z -2.12 to 1.91, 8.4 high, then aslant to the wall), put there by a `fence`.
- **The exits**: the map's group 3 and the collision's script group 221 are hedges shutting both doorways (a trial's
  state); both are left out. KH1's exit faces (triggers 106 and 107) are named Days's gates 10 and 11.
- **Props**: the trial's stand, lectern, jury boxes, machine and big cages are left out (map groups 2, 4-11, 26-28, 30;
  script groups 211, 219, 220, 223, 250-253). The hedge with its heart arch (`item0`, its top `item1`) is knotted onto
  Days's hedge (`kh1_place ... knots ... tile`: west face, crossbar, inner faces, top 3.45 under the hedge spawns
  pent27_1/_3, heart). The conifers (`item2`, `item3`) stand on it, 1.05 and 1.08 their size. The Queen's desk
  (`item4`) and backboard (`item10`) are lowered as KH1's map lowers them (its group 29, left out for them: desk top
  1.35, Days's) and the backboard sized to Days's; the chair (`mo_judge8_aw04`) and the gear stand on Days's. The castle
  painting (groups 19-21) is Days's "castle"; KH1's pole (group 24) Days's "etc" stand.
- **The birdcage**: Days's `mo/mo#32` cage (missions 203, 204, 251-253, 255) is drawn as KH1's cage and bird
  (`prop_object`, a quarter turned, 0.95 their size); KH1's cover is left out.
- Days's desk recess is 0.82 high, KH1's 0.70 (its desk unscaled to keep its pictures).
- **Cutscenes** (EV_AW 14, 17, 27, member 7): every shot as Days's but EV_AW 17's and 27's last, whose camera stands
  inside the heart arch's north pillar (room x 8.66, Days's pillar to 8.83). Days's hedge is one-sided and shows
  nothing there, and so is KH1's ("Pieces", above); a `hide_shot` stood in for that until 2026-12-18.

### The Lotus Forest

Wonderland's room 3 (mi/wd/wd_aw: model #10 `aw_04`, collision #9; cutscenes staged in member 9: EV_AW 11, 12, 13, EV_DP 0) is
drawn as aw00_04, laid out as Days's (2026-12-18; the user: match Days exactly, its exits lined up). Both settings are
written by `tools/hd/kh1_rooms/aw/lotus_fit.py` from one table of pieces, KH1's place and Days's for each:

- **The frame**: KH1's drawn walls on Days's drawn ones (x -20.48 to 21.79, z -15.28 to 13.71, the ceiling at 13.92): a
  quarter turned, 1.035 and 1.057 its size across and 1.160 up. One size every way (1.049 until then) left the platforms
  up to 2 units off and the doorways beside Days's.
- **Pieces on Days's places, heights and sizes** (`move_part ... joined`): the three ledges, the trunk (its doorway's sill
  on Days's, 8.04) with its ledge and branch, the bush, 18 lily pads with their stems, five mushrooms, the two crowns,
  the rock, the stump's picture, the lake and its flat pads. The six doorways stand on Days's gates 05, 06, 07, 22, 28
  and 29. Two lily pads, three mushrooms and the south doorway Days has none of are left out (`gone`). The lily pad KH1's
  first visit lacks is the map's group 2, shown here; none is an object of the area's `.ard`.
- **The crowns' outlines** (`pins`, 2026-12-18): KH1's leaves are scalloped where Days's are straight. At one size the
  south-east crown stopped 1 to 2.5 short of Days's leaves (and of the wall that stops the player there), and the
  north-west one stood 0.5 to 0.9 over the trunk's doorway. Both are bent onto Days's outline at the pads' heights. The
  trunk's corners stay, so its ledge and branch do; its doorway is bent 0.35 east onto Days's door. The drawn leaves end
  0 to 0.5 inside the walls (Days's own up to 2 inside); the collision keeps pins of its own.
- **The ledges' ends**: the north-west one is 1.12 as wide, so it runs on into the crown as in KH1: its end stood before a
  slot beside the crown that showed the trunk. The west one is drawn at KH1's thickness and collides at 0.75 of it: its
  drawn underside is Days's (8.18), which a shadow glob hangs from. The bush's dome stays under the pad it runs beneath, and its back
  corner runs in under the crown (drawing only).
- **The fruit** on the trunk's ledge (picture 32) is left out: Days has none.
- **The reeds** between are bent onto Days's lines by 38 pins (`stretch_pins`), the walls, floor and ceiling left flat.
- **Shut off as in Days**: behind the reeds (the corner between them and the lake, which KH1 leaves open, too) and inside
  the crowns, by Days's own walls as `fence`s, the camera's too: Days's camera meets the same walls. KH1's walls
  over 4 tall are left out for the camera (`camera_walls 4`): moved, they stood before Days's. KH1's invisible walls are left out (`drop ... unseen`): moved, they tore. The rock is Days's box (`keep`): KH1's
  shell at that size (1.75 across, a body 1.2) let a body slide in from its top's edge.
- **Added, not in Days**: the trunk is walled straight up as Days's is where KH1's draws in over the pads, its three
  corners with the ledge, the branch and a pad are shut (bodies hung there), and each open doorway has a wall 0.8 behind it.
- **Flowers**: Days's `mo/mo#22` flower_b, `#23` flower_r and `#24` flower_y (placed by missions) are drawn as KH1's: the
  flower (`prop_object`) on its stalk, which is the map's (`prop`), 1.20 KH1's size, facing as Days's. It is shut, opens
  and is open as Days's is (its clips `flower_01`, `_02`, `_03`; shut in EV_AW 12): KH1's motion 1 at the frame as far
  open as each of Days's (`kh1_follow`), 0.83 across shut and 2.38 open (Days's 0.98 and 2.20), its top at 3.44 (3.56). KH1 has red and yellow ones alone: the
  blue is a red one's hue turned 210 degrees (`kh1_hue`), its stalk's golden cap left.
- **Checked offline** (2026-12-18): the player's body walked from every arrival, every pad's top and drops
  over the whole room: no endless fall, none held in the air, no way into a shut place, every exit, start, chest and spawn
  on a floor reached; pad, ledge and mushroom tops within 0.13 of Days's on average.
- **Cutscenes** (EV_AW 11, 12, 13): no camera is obstructed; the Cheshire Cat, who hung in the air beside his lily pads,
  rock and mushroom until then, stands on them.

### The Tea Party Garden

Wonderland's room 4 (mi/wd/wd_aw: model #14 `aw_08`, collision #13; one cutscene staged in member 13: EV_S 162) is
drawn as aw00_08, laid out as Days's (2026-12-18; the user: match Days as well as possible, its missing props back).
Both settings are written by `tools/hd/kh1_rooms/aw/tea_fit.py`:

- **The frame**: KH1's hedges on Days's, a quarter turned, 1.789 and 1.975 across and 1.66 up. The hedges, the beds and
  the stone path are bent the rest of the way (`stretch_pins`), within 0.1 of Days's lines at four heights.
- **The stone path** lies 0.33 under the lawn in Days (its collision's; its drawing's 0.37), level with it in KH1: the
  player, Days's spawns and the cutscene's Axel stood in KH1's up to the shins. KH1's is sunk by its own corners
  (`stretch_corners`, the drawing's and the collision's alike): its grass strips' middle row on Days's edge, the row
  inside on the foot of Days's slope. The gate has a fourth step (KH1's lowest, `copy`), one lower and one on, and the
  collision's slope over the steps runs on down at its own pitch.
- **Pieces on Days's places and sizes** (`move_part ... joined`): the house with its step, balcony, shutter and roof at
  one size (door, window, rail and eaves on Days's; KH1's is a third larger), the flowered bush by its corner (clear of
  the wall: Days's stands in its own), the portrait, the notice, the five lanterns and their ropes, the south-east
  hedge (KH1's 5 high for the others' 4, as high as they are here; the east hedge's end is lowered with it).
- **Hedge heights** (drawn, Days's against these): west 7.24 and 7.15, south-east 7.30 and 7.13 to 7.31.
- **The backdrop** and the trees' cards a hand before it are one piece, not bent with the hedges: bent, its large faces
  came before the trees and cut them. Its west corners alone are let out behind Days's hedges, the cards along them.
- **The house's corner**: KH1's hedge ends against the house's back corner; pinned elsewhere, the sky showed between.
- **Objects** (`objects aw10`, the area's `aw10.ard`): the table laid for tea (`item0`), the seven chairs
  (`mo_chair1` to `7`) and the house's door, each on Days's own (`kh1_place`, its box's corners on Days's).
- **Groups 111f**: KH1's area shows group 0 (aw.wdt, record 9) and its script turns the rest on: the hedge tops' and the
  gate's leaves (1 to 3), the portrait (4), the notice (8) and others by what the player has done (syscalls 62 and 63).
  Group 12, the flowered bush, no script of `aw10.ard` turns on. Days's room has all of these.
- **Pictures on a bent wall**: the ivy and the gate's trim lie 0.01 before their hedge in KH1. Each corner bent by itself,
  some came to lie on it or behind it and z-fought (41 pairs of the gate's trim, 27 of the ivy). `tea_glue.py` puts each
  corner back as far before the face behind it as KH1's, by that face's own corners (`stretch_corners`, a line a height);
  the backdrop's layers, 0.012 apart, go along its moved corners at their own distances (laid on one plane, they hid
  parts of the trees). Checked: every pair of faces lying within 0.08 of one another against KH1's.
- **Collision**: KH1's own, each piece moved with its drawing (`move_part ... joined pieces`) and the hedges and paths
  bent as drawn. Days's are its seven chairs, sides and tops (KH1's have no collision), and its invisible
  walls over the hedges (`fence ... bodies`). KH1's walls over the house end at its scale, 13.1 up, and
  run on to the ceiling. Left out: the bush before the door (`script_off 245`) and an invisible sheet across the
  north-east corner that faces away from the room (a body drawn behind it fell out of the map, in KH1's own room too).
- **Climbing**: Days's player climbs the west and south-east hedges from the beds at their feet, and the balcony by its
  rail. KH1 lays an invisible ramp over each bed, which kept a body 2 from the hedge (a climb's first cast reaches 1.1):
  left out (`drop ... unseen`) for Days's beds (`keep grounds`, their fronts `fence ... bodies`). KH1's file marks no ledge (none
  of its 3521 faces has bit 0x400), so `catch` names the tops Days's climb takes, and a `fence` closes the balcony's
  front up to its rail as Days's is. Of the places Days's room grabs a hedge from, 266 of 276 do here (the climb's
  casts redone offline).
- **Camera**: the drawn walls themselves, as in every KH1 room. Not the beds, the table, the balcony's rail,
  the lanterns nor the ropes (`drop ... camera`); over the hedges it stops just inside the backdrop.
  First built of Days's walls as `fence`s (2026-12-18): thin, solid from both sides and off the drawn house, with no
  ceiling (a kept Days ceiling never reaches KH1's body: `body_stops`), they let the player in over the top and held
  them inside; its ropes' walls, across the room 7 to 12.6 up, stopped the camera in the open.
- **No effects**: area 9 starts none, and its script's twelve (entry 8) have no place of their own (all at 0, 0, 0).
- **Shadow globs** (mission 253's four): on the south-east hedge's top, the east and the south hedge, as Days's; the one
  on the west bed's slope in Days hangs on the hedge just over it (the glob's cast takes KH1's bed for a floor).
  Days's bed front stops bodies alone (`fence ... bodies`): while it stopped attacks too, the glob, started behind it, hung
  on its back, facing the hedge. It starts clear of the bed, whose top would lift it.

### The desert of the cutscenes

Agrabah's room 6 (mi/wd/wd_al: model #15 `al_3`, collision #14, one flat ground), which only cutscenes use, is drawn as
al00_01 (2026-12-18) with Days's collision kept: the `.bin` holds two maps, this one at its origin (al.wdt's area 0,
group 0), rooms 3 and 14's 400 units off (area 1). Three scenes are staged in it, and the missions play them by a
step 0.2's text (docs/RUNTIME_MAP.md):

| scene | what | played by |
| --- | --- | --- |
| EV_AL#17 | Pete (`mi/ch/1C`, `e_pet_hb`) walks off | mission file 0403 (mission 21, "Collect hearts", day 72), its 99.Z |
| EV_AL#28 | the same view with nobody in it; its script names #17 (read, not seen played) | mission file 0404 (mission 24, "Investigate the desert cave", days 75 to 79), its 98.Z |
| EV_AL#37 | Roxas, Xion, the carpet and Genie | the same mission's 98.Z, its last scene |

- **The fit**: Days painted its flat sand with KH1's dunes, crest for
  crest. From above, the tops of KH1's dunes laid on Days's crest lines give 2.4419 times the size, 4.578 degrees and
  -5.8185, 21.6545: a median 1.5 units apart over 200 (2.8 with no turn). KH1's level sand is at Days's floor, -10.85.
- **The ground** (`lay_ground`): KH1's dunes would stand up to 3.2 over the floor the scenes walk on, so they are laid flat
  on it over Days's collision (35.39 each way), fading back to their own height in 15 units past it.
- **The sandstorm** (`mi/ob/D4`, `sandstorm`) is the scenes' own prop, Days's. KH1's haze, 220 units off, was drawn over it
  (`kh1_effect_behind 100`), and KH1's fog turned its gold brown: its settings are `unfogged` with `room`, which leaves
  the game's own model out of the map's fog (`KHDAYS_G3D_UNFOGGED`), as KH1 leaves its effects.
- **The line at the horizon** is KH1's sky: its dome (`-155570.gvbl`) goes on 2000 to 3000 under its y 0, bright blue at 0
  and navy below, seen past the land's edge. Its data, left so; not compared with KH1 running.

### The Cave of Wonders' desert

Agrabah's rooms 3 and 14 (mi/wd/wd_al: model #9 `al_01`, collision #8) are drawn as al00_01 at its own size, not turned
(2026-12-18; the user: the tiger's head was missing, the ground to match Days's elevation). Both settings are written by
`tools/hd/kh1_rooms/al/cave_fit.py`:

- **The tiger's head** is KH1's object `mo_tiger_al02` (al02.ard, program 0), at KH1's own place and size: Days's head
  lies within half a unit of it. Days's own pieces (`keep`) went out.
- **The groups** are the risen tiger's: 1 the dunes and rocks, 3 the sand about the head, 5 the sand over the pit before
  it. 2 (in al.wdt's area mask, with 1 and 5) is the mound before the tiger rises, 4 rocks across the way south, 6 the
  sand shutting the mouth, 7 the throat. Which state each belongs to is read from its shape: no script was found that
  sets them. The collision's script groups 200, 202 and 204 are those of 2, 4 and 6.
- **The ground**: KH1's sand stood up to 0.85 off Days's. A grid of heights every 2 units (`stretch_ground`, the drawing's
  and the collision's alike) puts it on Days's collision: half of it within 0.02, 95% within 0.14; the most 0.6, by the
  head's flank, where KH1's slope is another shape. It bends as little as it may, is flat under the head and fades out 8
  units past the walks, so the rocks rise with the sand at their feet.
  A grid moves the sand's own corners alone, so between them it stood off Days's: a quarter of the places walked over
  by more than 0.05, and Roxas's feet in EV_AL#50 over the sand (the user, 2026-12-18). So the sand is then laid on
  Days's ground itself (`lay_ground`, `al/lay_fit.py`): cut along that ground's creases, 745 triangles into 2931,
  drawing and collision alike. The sand drawn is within 0.03 of it at 99% of those places.
  On EV_AL#50's path out of the corridor it is Roxas's feet's height instead, up to 0.08 over Days's: in Days they walk
  on air there. The tiger's head's sand and the covered pit stay KH1's.
  The holes on both sides of the head (the user, the same day) were two steep sand triangles the laying left out (over
  60 degrees): the sand's triangles are laid however steep. The ground by 12.61 3.63 that stood 0.28 over its sand was
  the game's own plane of a joined face ("Floors off their corners", in "Wonderland's Bizarre Room").
- **The mouth's lip** is KH1's, 2.1 to 2.2 up (Days's 2.5).

### The Cave of Wonders' chamber

Agrabah's room 4 (mi/wd/wd_al: model #11 `al_07a`, collision #10) is drawn as al00_07 (2026-12-18; the user: meshes
wrongly on and off, the ground to match Days's where figures stand, a figure sunk in the mound). Both settings are
written by `tools/hd/kh1_rooms/al/urn_fit.py`:

- **The state** is al.wdt's area 16, the chamber before its boss (groups `eb`: its mask 0x1fa with 0, the walls; 4, the
  rock shutting the passage north, and 8, the water, out). Until then it was area 17's, the chamber after, with 16's
  floor added: the pit's broken edge fought the floor, the great door's keyhole stood open, the torches were out. The south door is
  KH1's object `mo_door_al17` (al17.ard, program 0); its wall is the collision's script group 157, 0.07 behind Days's
  own `gate20`. The lamp (al18.ard) lies in the cavern underneath: gone.
- **The size** is Days's drawn room's seen from above: 1.15 across (1.1 left the walls 1.3 inside Days's), 1.1 up. The
  great door is 1.3 nearer, the south passage 4 longer.
- **The ground**: KH1's mound stood up to 0.2 over Days's with a dip in its middle, its sand 0.33 over, its stone under.
  A grid (`stretch_ground y`) brings what is low near Days's, and `lay_ground` puts the sand, the stone and the mound on
  Days's collision exactly, drawn and stood on. The feet of the walls, pillars and posts are fitted to end just under the
  sand: they ended over the lowered one (dark slits). The wall's picture (15) ends in a band fading into the sand, so it
  is carried on sideways alone (`stretch_tile 15:s`): carried on downwards too, it began anew under the band. The sand
  fading over the stone is KH1's, the stone's own triangles drawn again blended: both are cut alike, or they fight. The
  north block is 0.15 lower, its two steps at Days's slope (Xion and Roxas stand just past it in EV_S#148); the south
  stairs follow Days's ramp.
- **The water** (group 8, 0.4 over KH1's floor) is left out, the maintainer's choice: Days has none, and its ring sounds
  and looks of stone.
- **The camera**: KH1's lintel over the north alcove's mouth (four faces of its collision, at 9.1 to 12.4, where the
  opening is drawn up to 12.9) is not the camera's (`drop ... camera`); a jump in there lifted the eye to it.
- The mound's dark middle is KH1's picture. The side blocks' tops stay 0.07 over Days's: nothing stands there.

### The Captain's Cabin

Neverland's room 1 (collision #4, model #5 `pp_1`) is pp00_01's area 6 at 17/12 its size, not turned: both cabins' posts,
beams and ceiling then agree. Its settings are written by `tools/hd/kh1_rooms/pp/cabin_fit.py`, which holds each
thing's KH1 box and Days's.

- **Height**: KH1's floor lies on Days's drawn one (-0.06; it stood 0.125 higher, over the scenes' feet). The carpet, which
  KH1 lays 0.065 over its floor, lies 0.015 over it, and no body steps onto it (its collision `gone`).
- **Things at Days's places and sizes** (`move_part ... joined scale`, the drawing's and the collision's alike): the carpet,
  the table, its shadow, books, pens and ink, the piano, the sofa, the bed (front, mattress, head, foot and end), the
  crates, the little table with the goblets, the looking glass, both lanterns (their flames go with them) and the speaking
  pipe. KH1's are about a fifth larger. The map sheet on KH1's table is left out: Days has one in its scenes alone, its own
  model (`mi/ob/F3`, its material `e_map`).
- **Objects** (`objects pp07`, the area's `pp07.ard`): the chair and the piano's stool, put on Days's by `knots`, and the
  door, which the map has a hole for. Not its chest on the bed (Days has none).
- **The cabins below**: pp.wdt's area 6 shows groups 6, 8 and 9 (record +4: 0x340), the cabin and the two under it, seen
  through the hand slots of the trapdoors' lids, which are holes (the user's KH1 shots show it). The pipe is of group 9: it
  runs down into that cabin. Its closed door is drawn (`mo_dr_6pp6b`), not its ladder, whose head stands 0.48 over
  the floor and would come through the shut lid (the maintainer's choice).
- **The trapdoors**: KH1's lids (groups 12 and 14, which area 6 does not show) are shut in Days and smaller. They are sized
  to Days's and laid 0.025 over the floor; what KH1's larger holes left about them is floored by `shut ... frame`, laid as
  the planks about it (a `copy` of the planks one tile south showed seams), but for the slots.
- **Collision**: KH1's own, moved with the drawing, on Days's level floor (`keep grounds`: area 6 has no ground on the
  right lid). The chair and the stool, which have none in KH1, have Days's tops and `fence ... bodies` for their sides;
  Days's sides are part `nocam`, so `keep walls` passes them over. KH1's invisible ramps along the north wall and over the piano
  are not the camera's (`drop ... camera`). Mission 954's two shadow globs hang where Days's do without a `place`.
- Scenes: `EV_PP` 15, 41 and 44. 44's map lands on the bed at Days's flat top, so the mattress lies with its highest fold
  under that (0.53; the rest up to 0.09 lower); its first camera stands outside the south windows, and KH1's wall there is
  left out of that shot (`hide_shot`).

### The pirate ship's deck

Neverland's rooms 0 and 6 (collision #2, models #3 `pp_2` and #16 `pp_02_dp`) are one deck, the captain's cabin's door open in
the first and shut in the second: pp00_02's area 8 at 1.3 its size. `tools/hd/kh1_rooms/pp/deck_fit.py` writes its
settings.

- **Heights**: each level lies at Days's (`stretch_warp y`, the collision's alike): the main deck -0.07, the foredeck 2.32,
  the middle deck 6.28, the stern one 12.68, the yards, and the crow's nests (24.22, 31.72, 27.59; KH1's are 1.4 higher,
  over the item and the emblem in them).
- **Doors**: KH1's are objects (pp09). The lower one (`mo_dr_9pp6a`) is shut in both rooms. The cabin's is the scenes' own
  object in Days, mo/mo#47 `pp_02door`, hung where the room is open (EV_PP 42 turns it, 14 leaves it shut); its settings draw KH1's
  skull door (`mo_dr_9pp7`) on that hinge.
- **Things**: the wheel, and the table and its chair at Days's places and sizes. KH1's crates stay where KH1 has them (the
  maintainer's choice), but for those on mission 903's start at 6.64 19.34 and on what it has examined at -8.71 10.14.
  KH1's collision has one hull about each pile and about the table: dropped, each thing given its own (`crate`).
- **Rocks**: those of Days's room 4 (`pp_05`, modelled whole) stand where room 0's pictures of them are (`game_shapes`): x = z4 +
  117.5, z = 30 - x4, found by the rocks both maps have. Room 4 never shows some from this side, and they have no faces there:
  two are room 0's own, four are turned to show the ship the faces they have, and the seven holes left are shut
  (`seal_shapes`). The far ones, flat cards in Days, are made solid (`solid skin ... 12`: an even picture; `rock01`'s pale
  top, repeated up them, was a light band). All wear the rock of Birth by Sleep's Neverland (pp_01.pmp; the maintainer's
  choice): `pp_cl00`, its tops (7 m a picture), on the tops (`rock00` twice each way, `rock02`) and all of a lid;
  `pp_ro10`, its layered cliffs (17 m), on `rock01`, `rock05` and the far ones; `pp_ro11`, its columns (17 m), on the tall `rock03`, `rock03_2` and
  `rock04`. Days lays its own about 13 m wide (`rock02` 7), so they lie where Days's do (`wear`), in Days's light and colour.
  There a strip, `pp_cl02m`, breaks the top's rock over each cliff's first metre (`edge`): the middle row of it on the edge,
  3.8 m a time round, 7.1 m tall if whole; here 3.4 and 6.3, as the rest is smaller. (`pp_ji10` is the ground at the
  cliffs' feet: on the tops it met them in a hard line.)
  All end at the sea and stand upside down in it, black under the whole of it (`reflect 52 0.1 0`; the maintainer's), as KH1
  does its ship: a copy of the hull under the water (texture 3, its vertex colours 0 for its first 4 units), seen through the one layer of the sea, whose vertices' alpha is
  0.898. Days paints its own sea's blue along those rocks' feet, a bright line on KH1's: `foot`.
- **Limits**: KH1 lets the player fly out over the sea; Days shuts the ship in at its rails to 50 up. So does a `fence ... bodies`
  inside KH1's rails, and walls behind the crates where KH1 has none. The rope ladders, solid in KH1, stop no one, as Days's
  (`drop ... ropes`: a body gliding down hung between them and that limit; a plain box took a barrel's lid and the bell
  posts' tops too, and one fell through under the deck). The bowsprit is a slope as drawn (`wedge`), as Days's, in place of
  KH1's hull about it, wider than it looks and with slots a body was caught in. The board leaning at the stern deck's front
  by the starboard crates is a straight wall: a body stood on it and fell through behind.
- **Pictures**: the textures the heights move by a few hundredths keep KH1's laying (`stretch_tile <n>:none`): carried on over
  them, the fore nest's bow wore the boards of its inside. The lanterns' effects follow the heights too (`stretched_place`).
- Scenes: `EV_PP` 14, 20, 42 and the beginning of 4. The gun 20's camera stands in is left out of that shot (`hide_shot`).
- KH1's warm light behind the cabin's open door stays (Days's doorway is black).

### Halloween Town's entrance and Guillotine Square

Days's rooms 4 (`nm_00`: the round court and the bent path to the town's gate) and 0 (`nm_01_1`: the square) are one
world: room 4 is room 0 turned 344.19491 degrees about y, then moved (-75.87146, -1.30078, -11.59758) (299 of 320 drawn
corners within 0.25). KH1 has both in one room, nm00_01, at no one scale: its square is Days's at 1 / 1.55, its path 10
units long where Days's is 45, its buildings about Days's size. So one layout in room 0's units serves both
(`nm00_01_layout.txt`, `nm00_01_drawing.txt`, `nm00_01_collision.txt`, each room's settings an `include` of them), and
room 4 stands in it by its `map_frame`. All are written by `tools/hd/kh1_rooms/nm/gen.py` (docs/KH2_MAP_ROOMS.md, "How
the meshes are made").

- **Floors, grass and walls** are drawn anew (`hide_pieces` for KH1's, `add_points` and `add_point_faces` for ours): the
  brick walls along Days's lines at KH1's height, their bricks at KH1's size whatever a wall's length; the grass as one
  sheet of shared points from the kerbs up to the walls, its picture from above; the kerbs' rims with a skirt under the
  grass. KH1's own, bent onto Days's plan by `stretch_mesh` at first, left holes, caved-in floors and stretched bricks (the
  maintainer's play of 2026-12-20). What KH1 has beside them (houses' feet, far hills) still goes by the mesh.
- **Heights** are Days's walkable floor's: each floor's points are put on its triangles. Of 595 places on it, 588 are drawn
  within 0.1 and 594 within 0.3. Days *draws* its floor under that one: 0.074 in room 4's court, 0.03 to 0.045 on room 0's
  path and court (nothing in the square's south), 0.033 in room 5. A body in play is held on the walkable floor, but a
  cutscene's script puts people on the drawn one, so their feet sank in ours (the user, 2026-12-21; `EV_NM` 59). In a
  cutscene each of these rooms is therefore drawn lower (`shot_rise`, one box about the whole room): room 4 by 0.074, room 0
  by 0.05, room 5 by 0.035. Room 0's is uneven in Days, whose own scenes sink people there by up to 0.13; 0.05 is
  between its path's 0.045 and what most scenes' feet ask for. By room 4's arch (x -66 to -40) Days's drawn floor is 0.03 to 0.25
  under its walkable one and ours follows the drawn one within 0.09, in play too.
- **Pictures**: bricks and paving at KH1's size (`stretch_mesh_tile`; not the pumpkin fence, picture 10, which KH1 lays
  one picture a panel: see Collision for how it is drawn); the rings of stones about the fountain and in the
  court, the path's rows and the kerbs' stones are paved anew (`pave_disc`, `pave_rings`, `pave_path`, `pave_edge`). KH1
  bakes the houses' and the fountain's dark onto the floor under them.
- **Buildings, lamps, trees, the fountain, the well, the guillotine, fences and pumpkins** are moved whole (`move_pieces`)
  onto Days's places at KH1's size (some scaled to Days's: the spiral tower 0.85, the well 0.8), their flames and lights
  with them; fences and trees set down on the new grass. The gate to the next area and the ironwork over it are scaled to
  Days's. Past that gate Days shows the sky alone: nothing of KH1's stands there.
- **Steps**: KH1's own steps were part of its ground, drawn anew, so they come back as `copy` lines: the four below the
  fountain's terrace (a 2 x 2 square turned 13.2 degrees, the same as Days's ramp there) sized 1.48 in plan and 1.375 in
  height onto that ramp, whose drawn floor is left out; the clock house's ten moved with the house. Their collision is
  KH1's own moved with them (`move_faces`), but KH1's treads are of type 7, which holds no body (`kh1_body_face`): a
  `solid` box over them holds such KH1 faces as a stair's (type 0: the ground search's alone, the risers nothing; the
  risers' 0.2 grazed the body's lower sphere as walls), bodies-only fences shut their sides from the ground to just under
  each tread (flat to 3.9 they stood unseen over the open south side) and under each tread, Days's ramp under them is no
  longer kept, and what stood unseen on them is left out: Days's invisible walls (one across them, Days never letting
  one up, and its rails along both edges to 7.5: `keep nohit ... except` the flight), KH1's unseen rails along them
  (`drop ... unseen`, from 0.7 before its porch) and Days's clock house front (its doorway, its lintel from 4.73 and
  its sides to 5.18, 0.3 in on the treads, and the walls beside and over it, 0.2 to 1 out from KH1's drawn front, before
  its pumpkin tapestry, which KH1 does not collide: `edge.py`), KH1's drawn cheek, porch and house walls shutting the
  sides and KH1's own front collision behind the tapestry. A body climbs to the
  seventh tread; the top two are narrower (1.1) than its 1.2. Days's ramps KH1 has not are ordinary stone steps with their sides (`add_face`, KH1's stair pictures); the big
  blocks of KH1's area file (`item1` to `item6`) stand only where Days has blocks, at the north gate and by the tall house.
- **Out of bounds**: the grass ends on a smooth loop (`anew.ring`: KH1's ring of flat trees as the mesh bends it, its
  radius smoothed) with the flat trees (picture 44) standing on it, one whole picture each 12 wide and 4.5 high as
  KH1's, their feet 0.5 in the grass, as KH1's stand at its grass's end. Before (to 2026-12-21) it ended in 9 m saw
  teeth, the trees' pictures cut by the bending. Two grey trees past the north gate are not drawn: one's trunk is of
  KH1's ground piece, left out, so its branches hung in the air. The tree the bending set in the path's wall before the
  town gate stands out on the grass.
- **Objects** (nm01, `kh1_place`): the gates, the bell, the clock's hands, gear and gyro, the pumpkin lamp, the path's three
  statues.
- **Collision**: Days's own floors kept (`keep grounds`: its heights exactly), KH1's ground and walls left out (`drop_faces
  others`), its houses and things moved as they are drawn, the walls stopping bodies on the lines they are drawn on, Days's
  outline a `fence ... bodies` where KH1's wall stands outside it, and Days's invisible walls kept over them (`keep nohit`).
  Days caps the nook of house b (west of the square) at 6.83 with a ceiling that names a slot, which `keep ceilings`
  can't take: the house's inner wall goes up to 50 in its place (a jump from the nook reached the house's top). The
  pumpkin fence behind the guillotine stops bodies along its drawn panels, from 1.0 to 50 with its ends closed back to the
  ledge (a jump from the court reached 7.70 over a 7.47 top and stuck in the strip: the user's F12, 2026-12-21); the camera
  passes. Days's own invisible walls (`edge.py`, on Days's lines) stop the camera only up to the drawn wall they stand on
  (the drawing's upright faces within 0.35 of the line and along it), bodies above that: full height, they pulled the
  camera onto a jumping player by walls it could see over (the user's F12s, 2026-12-21). Every wall drawn anew carries a
  camera-only wall (`fence ... camera`) on each drawn face: Days's lines stand up to 2 off them, and the camera went
  behind them. The same lines stop attacks (`attacks`), and the walls on Days's lines and the rims are `seen`: a plain
  `fence` stops none, so swings and projectiles passed every wall drawn anew (the user, 2026-12-21; checked by
  casting at the drawn walls from where the player stands). The purple grass stops the camera by its own drawn faces
  (`camera_bank`): the court's bank, with a camera wall to 50 on it 4 out from the paving, the graveyard's mound and the
  lane's banks. In the entrance alone the path's drawn walls go on to 50 for the camera (the user's choice: it looked
  over them out of the back of the map). The camera passes KH1's trees, its pumpkin lamps on poles and the guillotine
  (`drop ... camera`, the user's choice); bodies and attacks don't. From where Days lets the player stand no eye is
  under the grass or further out than that wall, and as few as before come within 1 of the head (1.0%, 1.9%).
  Pulled views 2.5% to 0.3% and hidden ones 25% to 14% (room 0), 17% to 11% (room 4), by `camcheck`.
  The hut by the well stood in KH1 with its back on the arch's wall, where KH1 gives it no collision: apart from it here,
  bodies-only walls on its drawn walls' outline close it, and it is lifted 0.256 (Days's ground there over KH1's), so its
  stone base shows by KH1's 0.12. The wall's two pumpkin lamps are turned to the wall and their stone rings set 0.07
  into it, as KH1's; the back door (`mo_dr_1nm2`) stands in its doorway as KH1's (0.07 before the opening's face), the
  wall drawn on over it from KH1's lintel height (3.44 over the floor).
  Under it the retaining walls between the court (2.86) and the low ground (1.1) are the rims' (`edge.py`), their tops
  0.02 under the court's floor. Days's own floor pass (`Mover_ResolveFloor`) casts five rays on a ring 0.56 about the
  body, so on Days's kept court floor a body stood up to 0.56 out past the ledge, in the air over the low ground (seen
  from below it sank into the ledge), and then dropped (the user's F12 movement log, 2026-12-21). So the front ledge is
  closed by bodies-only walls on its drawn face (the user's choice): from the fountain's steps to the fence's east end
  from under the low ground to 50 (the strip before the fence, 0.38 to 0.87 wide, then holds no body), and past the
  fence, where the court is open to the edge and a body steps off it, on the face alone to the ledge's top (a wall 0.6
  out over the ledge held a body at its edge, unseen: the user's F12, 2026-12-21). Letting the body's own
  search alone land the kept floor there (Days's pass not taken for a `keep grounds` face) was tried and made the body
  fall without end (2026-12-21). The fence itself is drawn anew (`fence10.py`) as KH1 lays it: one whole picture a
  flat panel, the panels' corners its posts, twelve panels of KH1's picture width (1.67) along its line (20.05), each
  1.65 to 1.67 across and within 0.13 of the line's bends; its collision on the same panels. KH1's own, bent with the
  ground, stretched its pictures to 1.6 times; run on continuously along the line, the pictures folded round its eleven
  bends and were cut through their pumpkins there, which looked jumbled in the game (rounds 2 to 6); and the game read the 384-wide page wrong (RENDERING.md, "A replacement that is no atlas page"), drawing every picture's middle third as its first. Its foot is on the
  court's paving (on KH1's ground under it the foot bar and lower pumpkins were buried, 0.1 to 0.32).
- **Room 4 behind the town gate**: Days's room 4 has a flat collision floor there that it never draws, reaching over the
  square's sunken court. Drawn, it hid the fountain from the title scene (`EV_NM` 0, its camera 0.3 over the court's edge),
  so the floor drawn there is room 0's (the one layout is both rooms').
- **Cutscenes**: 26 of the 28 scenes staged in these rooms were filmed beside Days's (`cutscene_compare.py`); `EV_NM` 71 and
  78 do not play in the lab in either room (its time runs out), so they are not checked. `EV_NM` 80 and 93 look down from
  the gate's head through a ledge of its pillar: left out of those shots (`hide_shot`, room 0's settings).
- **Checked offline** (2026-12-20): the walk covers Days's play area in both rooms but for cells inside thin props, every
  arrival within 0.01, and finds no way out but the exits; the camera is cut short in 2.87% (room 0) and 4.48% (room 4) of
  views, all at walls that are drawn, hidden in 2.18% (the iron fences) and 0.02%. A low wall of Days's under one of its
  invisible walls must be kept with it: without it a body goes under that one. No shadow glob is placed in either room. The
  generator is kept outside the repository, as are the other rooms'.

### Halloween Town room 5

Days's room 5 (`mi/wd/wd_nm`: model #15 `nm_03`, collision #14, which room 8 shares) is KH1's graveyard, nm00_02, whose
strip between the two gates is a quarter narrower than Days's and two thirds as long. So the strip is made new at Days's
size in KH1's pictures (`nm00_02_strip.txt`) and KH1's pieces are set on Days's places (`nm00_02_layout.txt`). Both are
written by `tools/hd/kh1_rooms/nm5/gen5.py`, which reads the drawn corners of both rooms.

- **The strip**: walls on Days's lines and at its height, their stones at KH1's size and in its light (told by which side
  of KH1's wall a place is on: KH1 winds its walls either way), the cap stones on them, the ground, the brick flanks and
  the iron fences on the west wall, which stop over the wall that breaks as Days's do.
- **Things**: each of Days's tombstones is KH1's stone of the same shape (`copy`), at Days's place, height and facing; Days's
  tall coffins go down through its ground to -1.9 and are measured from the ground. The gargoyles, Zero's tomb, the five
  bushes (scaled to Days's heights, .64 to .75) and the corner pillar are moved whole. KH1's lamp table (`item0`) is not
  drawn and has no collision: Days has none, and a cutscene stands somebody there (the user, 2026-12-21).
- **The wall that breaks** is an object of its own in Days, `nm_03_gate05` (`mo/mo` entry 72, class 1:72, at the room's
  origin), whose pattern animation shows one of three pictures: `nm03_hole.1` whole, `nm03_hole.3` a small break,
  `nm03_hole.2` the passage open. Missions 601 to 603 start it on the small break, 604 to 606, 653 and 654 whole (their
  scripts; command 4.15 opens it). Its settings draw the strip's own wall there (`prop_faces`), one set of faces a picture
  (`while`): the same line, stones, light and caps, so whole it shows no join, and the breaks cut through its thickness
  along the stones' joints, at the holes of Days's pictures. The room's own wall leaves that stretch out.
- **The grass through the break**: by the breaking wall the strip's ground takes its picture's place from KH1's own
  grass outside (fading to a plain lie over 5 units along the wall), and outside it a slope 2.4 units long covers KH1's
  dip at the wall's foot, its light going from the strip's to the outer grass's: no line shows where the two meet (the
  user, 2026-12-21).
- **The coffin** (`nm_coffin`, #16) is KH1's, its lid going with Days's (`kh1_place ... on polygon1`).
- **Collision**: Days's gate faces stay, since the exits are taken by touching them: gate05's in the breaking wall, gate03's at
  the head of the steps, gate04's about the coffin. KH1's own ground and walls are left out. The new walls stop bodies,
  attacks and the camera, and bodies on to 50. Bodies are held by one smooth line round all the stones, bushes and tombs
  (no gap narrower than a body, .62): walked stone by stone, bodies stuck between them. A wall behind gate03 closes the
  gateway, which was open past the exit.
- **Checked** (2026-12-21): offline, the walk reaches the front of all three exits, passes no wall and falls nowhere; no jump
  gets out; swings pass only the bushes and a few cap edges; `camcheck` pulls 1.1% of views and hides 0.4% (bushes). `EV_NM` 50,
  62, 66, 67 and `EV_S` 158, 186 were filmed beside Days's, and the second half of `EV_NM` 70, where the wall is broken and
  Lock, Shock and Barrel come through it; `EV_NM` 66 also with the object's states traded. (`EV_NM` 70's
  first half, with the bomb, is room 1's, whose wall is `nm_02_gate08`, mo/mo #73.) The missions themselves were not played.
- **Shut up to the sky** (the user got out, 2026-12-22): the outer walls hold bodies to 50, Days's walls beside the steps are there
  too, and the bodies' line goes on to z 11.2. Flooding the air with a body's width, height by
  height: rooms 1, 2, 3, 5 and 7 are shut at every height from 1 to 20. Before, room 5 was open from 4.5 up.
- **The hill's yard seen over the wall** keeps its south wall, which a rule for the strip had taken pieces of, and the hut's door
  goes with the hut.
- **Gravestones** stand 0.06 in the lowest ground under their feet: at Days's heights a dozen hung up to 0.13
  over the grass.

### Halloween Town rooms 1 and 7

Room 1 (`mi/wd/wd_nm`: model #5 `nm_02`, collision #4) and room 7 (#20 `nm_04`, #19) are nm00_02's hill yard and river
yard, each drawn as the whole map laid out as that room, so what is seen over a wall is KH1's. KH1's southern yards
(group 8), which are Days's rooms 2 and 3, are left out, as KH1's area 2 does. Written by
`tools/hd/kh1_rooms/nmx/r1.py` and `nmx/r7.py`.

- **The plan** (`stretch_mesh`): KH1's walls on Days's lines, its ground at Days's height, then put on Days's drawn ground
  exactly (`lay_ground`). Things stand at Days's places, as large as Days's (`move_pieces`). Room 1 is 1.05 of KH1's size,
  room 7 its size.
- **The hill** (room 1) keeps KH1's shape: one scale for all of it with its curl, 0.981, not turned, fitted to Days's
  outline from twelve sides (`tools/hd/kh1_rooms/nmx/hillfit.py`). Only its foot, 3.9 to 6.4 from its middle, eases onto
  Days's ground: bent point by point onto Days's facets it was lumpy (the user, 2026-12-21). It is walked on as drawn
  (`bank_drawn`; the plan's lines are a file of their own, `nm00_02_ground1.txt`, that both settings include); Days's
  own ground is cut off about it.
- **The hill's curl** is the map's group 3, rolled up as Days's is; group 4, the same let down, is off.
- **Doors** are KH1's: room 1's gate 9 (#24, the hut) and gate 10 (#6, the pointed tomb) are the map's own stone (`prop`)
  with nm03's doors, opening as KH1's while Days plays its own. A cutscene plays no clip of theirs, so `kh1_pose` holds them
  shut: without it `EV_NM` 70 had the hut standing open.
- **The wall that breaks** is `nm_02_gate08` (`mo/mo` #73), drawn as room 5's is, from this side; the wall in the room is
  cut out for it (`hole ... bare`). Its two breaks are cut to the outlines of Days's own pictures for this side (`nmx/swap1.py`):
  the small one 0.69 high, the opening 1.44 wide and 1.28 high; room 5's small one is lower.
- **Room 7's cutscenes**: our ground is 0 over Days's drawn one at the gate (x 12), 0.05 by x -6 and 0.17 at the bank's edge, and
  `EV_NM` 97's camera lies on it, so from there it was under ours. `shot_rise` lowers the room by up to 0.067 toward x -12.
- **Wavy stones**: some of KH1's own walls have rows that bend at a corner or a dip (ours measured against
  KH1's); they are left. The ones the plan bends are few, or under the ground (room 7's river mouth).
- **Feet on the ground** (the user, 2026-12-22): a pumpkin's foot goes at most 0.1 into the lowest ground under it. Room 1's low
  walls and hill stones, whose feet have KH1's slopes, are carried down to ours (`move_pieces ... seat`).
- **Room 7's east wall** leans as Days's does (`stretch_mesh_lean`), its bricks' and its iron's tops at Days's heights, mostly
  within 0.1 (the bricks up to 0.3 higher at z 7 to 14): Days's ladder (`mo/mo` #82) stands 0.15 clear of it, 0.16 in Days.
- **Room 7's river**: the north mouth is a way in for Days, so KH1's bars there and the same bars upside down under the water
  (KH1's reflection is a mirrored copy) are not drawn. `kh1_area 4` starts the river yard's effects: element 0 at the north mouth,
  1 at the cave in the west bank by the south end (KH1's own places, -32.95 -10.95 and -34.80 13.70 in its plan), 30 the fog. The barred
  south mouth has none in KH1.
- **Room 7's ledges** in the river are KH1's laid on Days's, so what is drawn is what Days's collision holds up (0.01). The
  one under the bridge was folded by the plan, which showed its dark underside.
- **The bridge's end** fades out by its vertices' alpha over KH1's grass, which had been hidden there. A see-through picture
  laid on the room's ground is put 0.004 over a solid one (`kBlendOver`, kh2_map/map.h), or the two fight.
- **The bridge from below**: Days's ceilings under its deck and rails (`keep ceilings`) stop a body there. They had been in
  the room but not in the body's pass, and a jump from the river's bank came up through the deck (the user, 2026-12-22).
- **The steps' top**: Days's floor has a hole where its stone steps are, and KH1's grass fell away into it behind the top one, a
  dip 0.5 to 0.8 deep. The ground laid there now runs level to the stone's back edge, then down inside the stones
  (`nmx/r7.py` `SL`), the plan having places of its own along that edge (`STEPS`).
- **Days's pumpkins** are cards that turn to the camera, so they have no turn to match; KH1's keep their own.
- **Feet on the hill** (2026-12-22): of the 85 places room 1's cutscene scripts put anybody, all those off the hill have the ground
  at Days's walked height (within 0.01). On its flanks `EV_NM` 51's Heartless hang over ground up to 0.14 higher than Days's
  facets; the one on the curl (`EV_NM` 82, 94) has it 0.01 from Days's. `EV_NM` 82's Lock, Shock and Barrel, west of the
  hill, are 0.21 into Days's drawn ground and 0.31 into ours; the pumpkin in front hides it.

### Halloween Town rooms 2 and 3

KH1's yards there are laid out unlike Days's: room 2 (#8 `nm_02_2`, #7) is drawn out long, room 3 (#11 `nm_06`, #10) has
lost most of its things. Days's things are KH1's at one size (1.03 in room 2, 1 in room 3), slid apart in clusters. So the
yards are made anew on Days's lines in KH1's pictures and light (`add_points`), and each thing Days has is KH1's own
piece copied whole to its place (`copy_pieces`; `nmx/r2.py`, `nmx/r3.py`). Nothing of Days's is drawn, and only KH1's land
beyond the walls (`groups 600`) of the rest of the map, as Days shows no other yard from there.

- **Room 2**: the cat house, the skeleton tomb, the pumpkin hut, the winged coffin and the rest at Days's places; gate 7
  (#9) is the cat house's door (`mo_dr_6nm4`), opening as KH1's. The corner pillar is stretched to Days's height.
- **Room 3**: the tombs, huts, bats and trees Days kept; the hand hut's door stands open, as Days's does. Days draws
  this floor 0.05 under the one it walks, so a cutscene draws the room that much lower (`shot_rise`).
- **Collision** of all four rooms (`nmx/rcol.py`): Days's floors and exits, the drawn walls, and each thing its own hulls. No
  gap between things is narrower than a body.
- **Checked** offline (2026-12-22, rooms 1, 2, 3, 7): walked from the arrivals, no body goes through a wall or falls
  endlessly, every chest is reached; about 1200 jumps a room without trouble; the camera is pulled in for 0.7, 0.5, 0.9 and
  1.4% of its views. Collisions load in 56 to 151 ms. Filmed beside Days: `EV_NM` 13, 16, 21, 50 to 54, 62, 69, 70, 74, 82,
  83, 94 and 97. After the user played rooms 1, 5 and 7, 51, 53, 54, 70, 82
  and 97 were filmed again with the corrections, which have not been played.

### The rocks by the pirate ship

Neverland's room 4 (mi/wd/wd_pp: model #11 `pp_05`, collision #10) keeps Days's rocks and its collision; its prop ship, sea, sky
and moon are KH1's (pp00_02's area 8, the maintainer's choice). `tools/hd/kh1_rooms/pp/ship4_fit.py` writes
its settings (the model's alone).

- **The ship**: Days's prop has its room 0's decks, hull and masts to a few hundredths, so KH1's is as large as there, 1.3:
  x = 29.34 - 1.3 z, z = -117.5 + 1.3 x (`map_frame`, turned 270), its stern, bow and bowsprit's end on Days's. Its lines are
  room 6's (both doors shut). The lanterns' effects, the flags and the waves along the hull (textures 56 and 5, which scroll) are
  the map's own and go with it.
- **Waves about the rocks** (`waves`, kh2_map_waves.h; the maintainer's choice; in KH1 only the ship has them): its two strips
  at the ship, measured in pp00_02.bin. Texture 56 stands on the hull from the sea 1.15 up (its picture's s .98 to 0,
  clear over .34 of it), 9.5 a picture along it, its corners' alpha 1 just after each rib and 0 at the next, its scroll
  taking it toward more z down both sides. Texture 5 lies on the sea from the hull 2.75 out (t .4375 to 0, alpha 1 to 0),
  about 8.2 a picture, its scroll outward. Days's rocks have the same two (not the far ones made from pictures): the
  first on their own faces, whole pictures from each rock's least z to its most down both sides, swelling twice a
  picture (smoothly: they have no ribs); the second round each waterline, corners rounded, narrower in a hollow.
- **The sea** lies 0.1 over Days's: Days's rocks end at its 0.
- **The rocks** are drawn where they were (`game_shapes ... ground`), as dark as on the deck. The far cards (`rock_a04`,
  `rock_a05`) are solid, and all end at the sea and stand upside down in it, as the deck's (`reflect`, `foot`). Those
  cards lean back, so a body's thickness is laid level, not across its card: its near side ended 1.2 over the sea, its
  far side under it. The faces Days leaves out are not filled: its
  collision never lets them be seen (the maintainer's).
- **The lids** over the holes in the rocks are the missions' objects (`mo/mo` #11 `ob_a`, #12 `ob_b`, #13 `ob_c`: `1:11` to
  `1:13`, named by script op 4.13 and laid by 4.14; 0954 lays ten here, one on each pit), in the rocks' pictures and vertex colours (Birth by Sleep's rock as they do: `wear`). An object's light made them
  paler than the rocks: their settings (`room kh1map/pp00_02.bin`, `tint .55 .57 .64`) give them the rocks' colour in its
  place, and the shadows that fall on the rocks fall on them.
- **Characters** are in the deck's own ground colour away from the lamps, 0 (`ground_colour`): KH1 has no ground here.
- Scenes: `EV_PP` 12, 13, 16, 17, 18 and 43.

### Agrabah's pots

Days's clay pot (mo/mo#41 `al_crash`, a thing that breaks: `Ov016_BreakableCreate`, placed by the missions 04xx in
rooms 0 to 9 and 12: script op 4.0's `1:41`, then a 4.1 for each) is drawn as KH1's `mo_al_pot` (al01.ard, an actor of type 9: an object that breaks) in every room, those still
Days's too (`room *`), sized to Days's: 0.583 in radius and 1.294 tall, 1.313 and 1.124 times KH1's. It takes the pot shape's place
(`prop_shape tubo01`), so it fades over the first five frames of the break as Days's does (`Ov016_BreakableBreakStep`
plays the model's second track). That track's dust and shards are not drawn: KH1's own break is played in their place
(`al_crash.kh2fx.txt`; docs/KH2_MODELS.md, "A clay pot breaking").

### Halloween Town rooms 6 and 9

Days's crater (`wd_nm#18` `nm_05`, drawn for both rooms; collision #17 room 6, #25 room 9) is KH1's nm00_05 (area 8, the
Manor Ruins) with corners left out: 111 of its 312 lower corners are KH1's at 1.1064, 0.02 off on average. The fence,
arch, river, its two mouths and five of the six rocks stand where Days's do. `gen6.py` and `col6.py` in
`tools/hd/kh1_rooms/nm6` write the settings.

- **Two levels.** KH1's crater is some 34 of Days's units deep, Days's 22: the upper level is lowered by 9.65 of KH1's,
  evenly (`stretch_mesh_levels`), and the crater floor laid on Days's (`lay_ground`). The crater's wall keeps its lowest
  rows; above them it is drawn anew, three and a half pictures high, not squashed.
- **The broken bridge is KH1's** (the maintainer, 2026-12-22): its ground, planks and posts keep KH1's shape and are
  walked as drawn (`bank_drawn ... by`), since no cutscene stands anyone up there (EV_NM 85 and 96 put one thing there,
  `mi/ob/86.z`, at 1.28). From the outermost in, the planks stand at most 0.02, 0.2 and 0.27 over Days's; the banks rise
  to some 1.1 over its flat path at the side walls, which are Days's. Laid on Days's path before, the ground sank from
  the posts' feet, and the planks, walked at Days's height, took the feet in. The slit between the second and third
  planks is stepped over by an unseen face. Arrivals are put on the ground by `RoomMove`.
- **Left out**: the ruins (draw groups 1 and 2), the hut in the corner, the guillotine and its shaft, a third lamp, a
  seventh rock, four trees and the arch's middle spike (Days has the two beside it, solid, and one can stand there).
  The floor goes on over the shaft in KH1's own four pictures, its colours relaxed from the floor about it, and so where
  the hut, ruins and lamp had darkened or lit it. The rock KH1 has 1.93 too far north is moved onto Days's.
- **The wall stays on KH1's line** (the maintainer's choice): some corners a few units deeper than Days's are open to
  walk in. Flooding the air from the crater at every half unit up to 22.5 finds no way past it in either room. Room 9's
  unseen walls over the fence (`sicon`) are Days's and run past KH1's wall at both ends.
- **Collision**: Days's floors, slopes, fence, exits and ceilings kept; the rocks as drawn (`bank_drawn`), the gap
  behind the moved one closed (a body falling in hung there). The camera passes the iron fence (`keep ...
  camera_passes`).
- **Effects** (`kh1fx/nm00_05.dpx`): the water breaking at the river's south mouth (element 1, key 1), the two lamps'
  glows (keys 103 and 105) and the river's steps and splashes (elements 17 to 22). The ruins' and third lamp's are off.
  Key 108 names an element 30 the file does not hold: nothing is drawn, what KH1 does with it was not looked at.
- **Seams** the first pictures in the game showed: blended pictures put 0.004 over solid ones opened the lanterns'
  shells (`mesh_over 0`), and the sky's flat cap showed the horizon's purple when a cutscene looked straight up
  (`sky_ends 1`).
- Cutscenes EV_NM 75, 84, 85, 95 and 96 play in room 6; none in room 9.

### Halloween Town's pumpkin bombs

Days's bombs (mo/mo#68 `pumpbom_red`, #69 `pumpbom_ice`, with the timer #70 `count`: ov015's class, which
`Ov015_CreateChestClass` makes from script op 10.6 and `Ov015_SpawnChest` places from 10.7) are drawn as KH1's
`mo_pumpbom` (nm04.ard, a breakable that explodes) in every room (`room *`), Days's size: the box of its three pieces,
0.68 by 0.495 by 0.646, KH1's being 1.116 across and 0.995 tall. Its face is turned from KH1's -x to Days's +z. The ice
one's pictures are turned to blue (`kh1_hue ... 190`; KH1 has no such bomb). The effects: docs/KH2_MODELS.md, "The
pumpkin bombs".

The cutscenes' own bombs are other models, drawn as `mo_pumpbom` too: `mi/ob/49.z` `e_loc_bomb_297`, the small red one
Lock and Barrel throw (EV_NM 13, 59, 67, 69, 70, 87), and `mi/ob/56.z` `pumpbom_ice_high`, Dr. Finkelstein's (EV_NM 73).
Each goes with its pumpkin's shape (`prop_shape pump00`, `kabocha`), so with the throw's motions and the scenes' tumble,
at Days's box and facing; `pump00`'s joint stands turned in the rest pose, so its place is tilted. Both are
`prop_unraised`: nm00_02's rooms are drawn 0.035 to 0.074 lower in cutscenes, and the thrown bomb sank from its fuse by that.

### KH1 effects

A KH1 room's model settings name its area, `kh1_area <n>` (as its collision settings do). The effects the room's
`.bin` places for that area start as the map is first drawn, as KH1 starts them when the area loads
(docs/FORMATS.md, "A KH1 room's effects"; `load_kh1_effects` in `kh2_map/kh1_room.cpp`). Each is drawn from the room's
own `.dpx`, `kh1fx/<room>.dpx` (the HD tool's `KH1_EFFECTS`, its HD pages beside it). Each is placed by its record: its
place on KH1's axes turned upright and moved by the stretches, its turn and its size, then its colour. They run on;
every one the rooms start repeats.

| room | area | started |
| --- | --- | --- |
| aw00_01 | 0 | 1 (one element, no pictures of its own) |
| aw00_02 | 1, 2 | 4 glows at the lamps (area 1); the same, smaller, at the small room's lamps (area 2) |
| al00_01 | 0 | 1: the desert's blowing sand, puffs about the middle and a haze round it |
| al00_07 | 16 | 18 (1 names no element): the torches' flames, the urns' lights |
| nm00_01 | 0 | 9 (4 names no element) |
| nm00_02 | 2 | 1 |
| pp00_01 | 6 | 2 |
| pp00_02 | 8 | 20 (the cutscene's `pp_02_dp` too) |

Areas 3, 4 and 9 of Wonderland and al00_01's 1 start none. The places scripts start (by key, and entry 8's) are not
drawn unless the settings name them: `kh1_script_effect <key> ...` starts entry 8's places of those keys in the
area's group with entry 6's, from the second `.dpx` (`kh1fx/<room>_7.dpx` and `kh1fx/<room>_7/`, the HD tool's
`KH1_SCRIPT_EFFECTS`). aw02's script (read from the file: `9 <key>` then `24 163`) was read as starting entry 8's
keys 21, 1, 0, 17 and 20 (0 and 17 at the stove) and not its lamp places (keys 2-5, number 2), yet KH1 shows the
ceiling lamps lit (the user's KH1 shots): that reading missed how they start (not traced). Entry 6's there is their
glass. An effect inside a `move_part`'s box moves with it, and like its triangles is left
where it is by the stretches (`moved_place`, `part_holding`): stretched, aw00_02's ceiling flames went 0.4 to 0.6
off their lowered lamps, into the bells' sides and plates, and were not seen. `kh1_effect_off <key> ...` leaves out
the places of those keys (+8 of the record), for effects at things the settings leave out: aw00_02's two sconces on
the west wall (keys 2 and 3; the small room's 12 and 13), not drawn (the user's choice, 2026-12-16).
`kh1_effect_behind <key> ...` draws those places' effects before the game's see-through shapes, not after
(`KHDAYS_G3D_EFFECT_BEHIND`): such a shape writes no depth, so an effect far behind it was drawn over it. nm00_02's `-1e32b0` page has no HD picture in the remaster (its picture lies where the one before it does):
that one draws KH1's original.

An element is placed as a KH2 one is (`kh2_map/draw.cpp`'s KH1 effect start: its turn with KH2's y and z the other way):
KH1's own matrix has no mirror (`sub_140323480`, docs/KH1_REFERENCE.md), and none is added. A mirror of the element's
own z was tried (2026-12-20) after nm00_01's pumpkin masks were measured nearer their shells with it; in game it put the
small pumpkins' light out of their backs and hid the wall lamps' glow. An effect on a moved piece (`move_pieces`, its
`mover`) is turned with the piece as its place is moved.

nm00_01's pumpkin lamps show how a KH1 glow is held to a face. Each emitter draws its glow sprites (0x5e, facing the
camera, 0x71) with `pppKeZCrctShp` mode 1 (0x7d: the depth moved toward the eye in view space, the bright sprite 50,
the haze 120; the wall lamps' 92) and, between them, a mask: the pumpkin's front half with its face cut out (0x57, drawn
by 0x89 depth alone, `pppKeZCrct` mode 1 at 90; the wall lamps' 92). From the front the mask, pulled nearer than the
sprite, hides it but through the face. Seen from behind, the mask (the far half) would still hide the sprite but
through the face's holes, so KH1 culls it: the mask is one-sided (header flag 2 clear, `sub_140331D50`'s 0x10, as
KH2's `pppDrawMdl3_0`), and KH1's are wound clockwise to the screen from their front, the opposite of what the
player assumes for KH2 (counter-clockwise, RSX's default, not set in `MD_PACKET::send`): with that, all 91 of the
small mask's triangles faced away from a camera before the face and toward one behind it, so the masks were culled
from the front and drawn from behind, and the glow showed through the backs and all over the wall lamps (the user's
shots, 2026-12-20). The closed one-sided models of the installed KH1 .dpx files agree: 12 enclose a negative volume
(wound clockwise seen from outside: al00_07, al01_pot, aw00_02_7, nm00_02, xa_ex_2140), 2 a positive one (al00_01's,
pp00_02's); the Re:COM ones all 12 negative; no installed KH2 file has one to test. So a KH1 effect, on a map or on a
Days model (`kh1fx/`), culls by a clockwise front (`EffectInstance::set_kh1`). The extent dump's z for
these is the moved depth, not the place: the masks are not bowls, their true z 90 behind what it prints.

`kh1_effect_place <key> <element> <x> <y> <z> [size <s>] [over]` starts that place's effect (its key and its
element's number, as the log's "KH1 effect" lines name them: keys repeat, nm00_01's are 0 and 1 for every pair) at
that point (the model's axes, the room's units) in place of where its record and the stretches put it, `size` times
as large, and with `over` draws it without the depth test (as KH1 draws a shape whose ztest byte is 1). A key alone
matched every place of that key: the fog's line moved a small pumpkin's and a wall lamp's glow onto the fog's spot
and drew them over everything. nm00_01's drawing settings use it for the smoke.

**The smoke** of nm00_01 (element 10) and nm00_02 (element 30) is KH1's own filter (command 0xe5,
`pppRyjMegaBirthModelFilter`; step `sub_140343A40`, draw `sub_140343510`): its sheets hang in a ball about the camera,
110 to 825 cm before it, while the camera is within 1500 of the effect's place, fading over the last 300. KH1 draws them
with TEST 0x3000D, no depth test, over all drawn before them, whatever the record says, and never culls them, so no wall
or ground cuts them. The port ran KH2's filter of that number, which tests the depth. nm00_01 had the `over` word
for it, but the rooms on nm00_02 did not, and there every wall cut the sheets. `EffectInstance::set_kh1` now runs KH1's
rules for the command in every KH1 file. An earlier note here (the sheets fixed at the square, depth tested in KH1) was
wrong.

## Not drawn yet

The point lights, the texture animations (TEXA: none in tt08), and the
area's script and events turning groups (the groups are the settings' `groups`, `group`).

- **Stealth** (`kn::ModelObj::setStealth`) is a script's on an object (`trap_obj_set_stealth`). (A piece seen
  through about the player is KH2's spot: "Seen through about the player", above; an earlier note here wrongly said
  KH2's pieces had none.) The map's wall tree (`WA_t`, `selectOcclusionFrustum`) culls effects behind walls.
