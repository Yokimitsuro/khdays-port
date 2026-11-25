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
group 3 unscrolled    # (instead of map) while a map is drawn, this model is left out and the map's group 3 shown
                      # while the game draws a shape of it not wholly see-through (`unscrolled`: and its texture
                      # matrix moves its picture less than a texel); drawn as the game's when no map is (the same
                      # model in Days's own rooms)
```

A `group` model's settings are read when the game first draws it, so its group must be left out of the map's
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
stands at x -25.2..-21.6, z -19.0: Days built the room 1.169 times the map, and its own places move onto the map by the collision settings' `fit` ([KH2_MAP_ROOMS.md](KH2_MAP_ROOMS.md)).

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
frames), a little nearer than they are so that one on an opaque surface shows as KH2's GEQUAL shows it. The game
draws with the Z buffer (`main.c`'s SwapBuffers 1 each frame), where the port lays all of a mod's polygons past its
far plane at one depth: the map's depth past 0.999 is pressed, in its order, under 0.9998.

### The skies

KH2 draws a sky with its own camera (`dk::OctDrawFile::drawSkyObject`, the camera at +576), its opaque pass and
then its alpha pass depth-tested as the background's (the same TEST; the depth written, `dk::GS_DEF_ZBUF`'s ZMSK 0
in `kn::vu1draw_default_env`), and then clears the Z buffer
(`kn::VU1Draw::flush`: sky 0, clear, sky 1, clear, then the scene), so a sky's packets hide one another by their
distance and everything else is drawn over them. tt08's SK0 is shells at very different distances: a box about
3.4M units out (packets 6, 7 and 9, 0 lying on 6), clouds to 3M (2), a band at 65k (3), a disc beneath (8) and two
pieces at 40-55k (4, 5); no order of packets draws it right. The port draws the skies around the camera (the
room's turn alone) as `KHDAYS_G3D_SKY_DISTANCE` polygons and effect triangles (`gfx/g3d.h`): each pixel's depth the
log of its distance in the depth behind the mod skies' layers, tested less or equal, so the sky hides itself by
distance and lies behind everything. A second sky is tested against the first rather than drawn over it as KH2's
sky 1 is (tt08 has one).

## Alpha, scrolling and glow

The remaster's HD pictures keep the PS2's alpha (0x80 opaque); KH2's PC build doubles it as it draws
(`Axa::GX::GXDevice::setTextureAlphaDoubleEnable`, turned off only for the glare's pass), so the port doubles each
texel's alpha (up to 255) before the passes' rules above. A packet's UV scroll (`kn::UVScrollWork::play`: its speed
added to an accumulator each tick, `getUValueF`: `(acc * cw / tw) >> 16 & 0xfff` over 4096 of the whole texture)
moves the texture's used region once each 2^28 of it, a KH2 tick (60 a second). KH2 draws its background in its
vertex colours, the room material's lighting not taken, modulated (the picture times the vertex colour over 0x80): the
port drops the room material's colour mode (a toon or highlight room's would take Days's toon table). tt08 has no
vertex colour over 0x80.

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
triangles; the sun among them), its background by two (22 triangles). `dk::Glow::update` then takes the marked pixels' colours
into a quarter of the size, blurs them by six rounds of a copy laid half over itself shifted 1, 2 and 3 texels (ALPHA
0x4000000064), across and down, and adds the result over the frame (0x8000000068: Cs + Cd). The port marks such
polygons (`KHDAYS_G3D_GLOW` for a glare-2 picture's or a bright triangle's, skies too, `KHDAYS_G3D_GLOW_TEXELS`: a
glare-3 picture registered with alpha 255 on the texels over 0x80 and 254 on its other solid ones; flag bits 21 and 22,
a shadow sprite's receiver bits otherwise), keeps the mark in bit 30 of the 3D's colour (both renderers) and runs
`glow3d.hlsl` after the 3D (`gpu_raster3d.c` `lay_glow`) when the frame's `kh2_glow` is set. tt08: its three lamp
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

**Landing and ledges.** KH2 finds what a body stands on through every face but a step (`dk::OctCollFile::collisionDown`:
mask 0xf, value 4, inverted), but `calcOnPos` sets it in the air (OutStatus bit 31) on a face of kind WALL (2): it is
placed on the face, keeps falling, cannot jump, and the sphere's push takes it off down the slope. tt08's faces of
kind WALL facing up include 25 sloped 0.4-0.7 (the invisible pyramids about its planters and bushes), the leaning
front (0.40) and sides (0.23, 0.35) of the "5" sign over the second exit, and flat ones (a beam's top). Days sorts a
face by its facing alone, so these are grounds, and they carry Days's own tag for a ground no body should rest on,
`slide` (6). What the tag does (read 2026-11-25): a jump that lands on one stays in its landing
(`Ov022_StepJumpState`, mode 3: the land timer held, no follow-up attack), but the jump button there still starts a
new jump (`Ov022_ResetTimersAndMaybeSignal`, state 1: no tag asked), as the maintainer found in game; and while the
player stands on one (`Ov022_ApplySurfaceReactions`, tag 6: the local player, input bit 2) it is pushed along the
face's normal flattened, scaled by 1 - its y (at least half) -- nothing on a flat one, whose flattened normal is
none. That is the game's behaviour, not KH2's: a body can land there, stand on a flat one and jump off. Kept so, by the maintainer's choice (2026-11-25), over three tries at KH2's own:
- a copy of each among the walls, with the port putting what rests on one back in the air and pushing it off: it
  jittered, sank into walls and walked up them;
- the faces as walls alone: Days's falls cast rays at grounds alone (`Mover_ResolveFloor`, `Actor_ResolveGround`:
  `Collision_RunRayCast`; ceilings `Collision_CastNearest`), and its walls' sweep measures across x and z alone
  (`Coll_TestSweptSphereFace`: `DOT_XZ`, every wall taken as upright), so a fall went through them;
- with the port's own test of a fall against those walls' planes: the falls were still not caught in game (not
  traced further).
As grounds they have one known fault: `Mover_ResolveFloor` casts five rays down from 0.7 above the feet, in a ring
0.56 around the body, and keeps the highest ground hit below the head, so a body next to a steep one can be stepped
up it (the user got into the "5" sign's box so, and into a planter's column). A ledge is caught in KH2 only on faces of the `dangle` bit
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
on). Days's own characters are not fogged by it yet.

What a character standing somewhere is lit with (`dk::Octree::getOnPolygonInfo`, from `YS::OBJ::move_at_bg`, into
the object's `OnPolygonInfo::OnColor`): the colour collision's face beneath it (`selectDownAllPolygon`,
`getOnPolygon` in `s_colorTree`), its record's first byte naming a light colour (0-15; the second its floor level),
colour 0 when none is; then `dk::PointLight::getColor` adds the point lights near it. (`getColorInfo` casts a line
the same way for effects, `ryj::PAX::MANAGER::set_bg_color`.) The port (`kh2_map::light`, from `models.cpp`'s draw
begin) finds each model's place in the map from its matrices and the map's, casts down from half a metre over its
feet into `COL_` (the faces' first two bytes: `CollisionFace::color`, `level`) and tints the draw by that colour's
RGB over 0x80 (`khdays_g3d_set_tint`, with a boss's lights): Days's characters, the mods' and the KH2 enemies alike.
tt08: 46 colour faces near the station (colour 1 a shade, 64 5b 58; 2 and 3 near colour 0), everywhere else colour 0
(90 7b 6f: the sunset's warmth). Not yet: the point lights, and what the colours' alpha (3f, 28, 3c) does.

## Not drawn yet

The point lights, the texture animations (TEXA: none in tt08), the footprints (tt08's is never reached), and the
area's script and events turning groups (the groups are the settings' `groups`, `group`).

- **A piece see-through between the camera and the player**: not in KH2's pieces. `dk::BgObj`'s flags are SPOT,
  COLOR ON, MIRROR, MOTION, MODEL LOD and PARTS LOD (`bgobj.cpp`'s strings); a spot piece sorts at the player's height
  within its box (`dk::BgObj::draw`), and the map's wall tree (`WA_t`, `selectOcclusionFrustum`) culls effects behind
  walls. Stealth (`kn::ModelObj::setStealth`) is a script's on an object (`trap_obj_set_stealth`).
