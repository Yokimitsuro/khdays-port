# How the studio works

khdays-studio (`studio/`, using it: `studio/README.md`) is a mod authoring tool
beside the port, built on its own (`studio/build.py`) so nothing of the port's
or the asset library's builds changes. It compiles some of the port's portable
files as they are, by path -- where the port decides something (which mod wins,
how a sound or a PNG is read), the studio asks the same code -- and edits none of
them. The game's formats it reads and writes are in `FORMATS.md`.

## Containers rebuilt

A game file is rebuilt with one piece changed and everything else as it was
(`core/files/containers.h`): a P2 container's tables, the bytes between them and
`base`, zeros between entries, sector ends; a KAPH's sections, 0x20-byte block
starts and zeros between. An LZ file keeps its original's type.

## Models and animations

**A mod's model on the game's skeleton** follows the port's rules
(`port/runtime/mods/models.cpp`; `RENDERING.md`, "Mods' graphics"). That code is
bound to the running game, so `core/models/bones.h` mirrors its rules, each
citing the lines it follows: a change there must be made here too, and the tests
and the in-game comparison check the two agree.

**An animation replaced** (`core/models/anim_replace.h`, `bca0.h`): the game file
holding it is read as the port's dump finds it (a P2 entry, or the whole file,
LZ when its name ends in `.z`), its KAPH's BCA0 block replaced, everything wrapped
again as it was, and the result goes to `mods/<Mod>/files/<game path>`, the
port's whole-file replacement. The new J0AC holds all of its own data and is
appended at the end of JNT0, its dictionary entry pointed at it: the dictionary
and every other animation stay byte for byte, the old J0AC unreferenced. The
nodes the new animation moves are written whole, every frame sampled
(translation 20.12, scale with its inverse 20.12, rotation as the compressed
orthonormal basis of 13-bit 1.12 values); the nodes it leaves alone keep the
original's node blocks byte for byte but for their data offsets, which point
into a copy of the original's shared data, with the new rotations after its
basis table. Frame and node counts are the original's (what else the game times
by them is not known). The BCA0 is found in a copy by its block's order, so a
copy whose earlier blocks grew still finds it, and the kept curves come from the
game's own, so replacing an animation again starts from the original.

A clip comes from a glTF or glb file (`clip_import.h`): its nodes named like the
game's are sampled at as many evenly spaced times as the original has frames,
each node's T x R x S as glTF composes them; the nodes it leaves alone keep the
original's motion. It is meant to be made on the game's own skeleton, the one the
dump writes as glTF. Of a file with several animations (a model exported with
its animations) the one named as the export named the animation replaced is
taken, else the first; a clip that moves none of the game's nodes is refused.
`check_all_animations` rebuilds and reads back every animation of the game: with
every node kept (it must read back exactly), every node replaced by its own
motion, and every file rebuilt half kept, half replaced.

**A model's animations** (`core/models/game_model.cpp`, `--model-animations
<model>`) are every BCA0's of its folder's files with as many nodes as it has,
for a model of `mi/ch` the motions of `mi/mo`, and for a character's of
`ba/ch/<code>` its own in the files a room's mission review and game over share:
`mrslt/data`'s `<code>_result00`-`06` (the thrones) and `gameover/data`'s
`<code>_mission00` (these may move a node more than the model has, left out as
the game leaves it: Sora's thrones' 25 for his 24).

`--export-model <model> <out.gltf> [animations]` writes a model as "Export this
model..." does, its textures beside it (the dump's own glTF's pictures, else its
first picture of each texture) and its animations at 30 frames a second; with
animations, each is read back as "Replace this animation..." reads a clip and
compared with the game's: at frames where a node's rotation is one of its curve's
samples, how far the matrices are apart; between samples, how far the export's
rotation turned from the blend the reader makes.

## Rooms

A room of a mission world replaced by the modder's model
(`core/rooms/room_change.h`):

```
mods/<Mod>/studio/rooms/<code>/<room>.txt   the change (the port ignores studio/)
mods/<Mod>/studio/rooms/<code>/<room>/      the modder's model files beside it
mods/<Mod>/files/mi/wd/wd_<code>            what the port reads: the world's archive,
                                            every replaced room's collision new
mods/<Mod>/graphics/mi/wd/wd_<code>#<member>/mdl/<model>.gltf
                                            each of the room's models drawn as the
                                            modder's (or as nothing)
```

A model made from the game's room (its dump, or `--room-model`'s export, edited
in a 3D program) is lined up with it again: the turn in quarter turns about x, y
and z and the scale (1, or the 100, 10, 0.1, 0.01 a 3D program's units add)
under which most of its points fall on the room's own (`share` 0.25 or more:
the room's model, lined up; the move left at 0). A model that shares nothing
with the room keeps its placement.

The collision is made from the model's triangles, placed (a mesh drawn both
sides gives its steep faces, facing less than 60 degrees from level, a second
turned the other way; made from the visible model, a translucent material's
triangles -- glows, glass, fog, a sky's haze -- are passable). It keeps the
original room's header, placement markers and named records (so every name the
room had is still there); the faces are new -- coplanar neighbours joined into
convex pieces of four corners, each classified by its facing, its names from the
rules in the slots their kind takes (gates slot 0, the others 1 and 2), a
ground's slot 3 and last word from the nearest ground of the original -- and the
tree is built over them (a root square of a power of two holding every face).
A material named as the room's export names its collision (`ground`, `wall` or
`ceiling`, then names: `wall nohit`) gives its faces the surface tags among those
names by itself; gates and walls that open stay the rules' (the modder places
them), and the face's list stays its facing's.
It is checked before it is saved: written and read back the same, every face 3-4
corners, convex, its bounds its corners', a plane the game can build, every slot
naming a record or none, the tree as the walk wants and no deeper than it goes,
every name the original had still there.

**A KH2 room** (`core/rooms/kh2_source.h`). A map of KINGDOM HEARTS II FINAL
MIX is taken out of the player's KINGDOM HEARTS HD 1.5+2.5 ReMIX -- its folder
the studio's setting `collection_1525`, else the one the install made its HD
pieces from (`setup/state.json`) -- by the installer's own reader
(`installer/collection_archive.py`, run with the install's Python,
`setup/python`, or the system's in the repository's tree), asking kh2_first,
kh2_fifth and kh2_sixth in the collection's language folder (`Image/dt`,
Steam's; `Image/en`, the Epic Games Store's) into the collections' folder
(`saves/collection` unless the setting `collections` names another), as
`kh2/original/map/<map>.map` and `kh2/remastered/map/<map>.map/-N.dds`; `--has`
lists the maps a copy holds. The map is made into `kh2/made/<map>/<map>.gltf` there (assets'
`kh2_room`: its background, skies and placed pieces with their motion, its HD
pictures as PNG, docs/RENDERING.md "Mods' graphics" for its extras), and the
change names it (`kh2 <map>`). Its first place: where Days put the map when the
pair says (below), else lined up by its points when it shares them with the room
(the Usual Spot is the same place in both games), else KH2's units as the game's at
0.01, its floor under its middle at the height of the room's ground under the
room's middle, the two middles together. Days rebuilt many rooms with their own
geometry, often at another height: those are lined up by eye -- dragging Scale,
Turn or Move shows the model where it goes as it is dragged (the collision made
again once let go), "Both" shows the game's room with it. "Only what lies around
the room" (`zone <units>` in the change) keeps of the model only what lies within
so many units of the game's grounds and walls, or between them, from above. The
collision made from it names each marker left in a wall (a wall face within
0.15 units of the point half a unit above its feet) or with no ground under it.
What is made is the player's own (Square Enix's work from their copy): the
panel says so. The KH2 map each room was made from is
`studio/data/kh2_rooms.txt` (`<world> <room> <map> [turn <degrees>] [move <x> <y>
<z>] ; <evidence>`, names only, built into the studio; RUNTIME_MAP.md section 4 says
how they were found). Where Days moved a map (ten rooms of Beast's Castle, The World
That Never Was and Twilight Town's underground), the turn and move are the ones most
of the room model's corners agree on with the map's, at KH2's scale; a mod's
`studio/kh2_rooms.txt` adds pairs or replaces them line by line. The panel offers
the room's own pair first, marked, with its evidence. The map's own floors and walls (its `ID_`
collision, `kh2_room`'s `collision_scene`) are a fourth choice for a KH2 room's
collision: written as `<map>_collision.gltf` beside its model and taken like
another model's, placed as the model is. Each face goes by what KH2 says of it
(its attribute word, docs/KH2_ENEMIES.md "A KH2 room's floors and walls"): one
that stops no character nor attack is left out; a wall that stops characters but
not attacks (KH2's invisible walls) is named `nohit`, which Days's attacks and
camera go through, as Days's own invisible walls are (Days names walls alone so:
its camera would go under a floor named so); a KH2 wall that faces up
(the top of a column, of a railing) is a ground named `slide`, on which Days
lands no jump; a wall stops from both sides, a ground or ceiling from its own (a
ceiling's back is no ground). One stopping attacks alone stays a face: Days's
one collision stops characters with it too. The materials carry those names
(`ground nohit`, `wall`, `ground slide` ...).

**Rooms from the collections** (`core/rooms/collection_source.h`). The maps of KINGDOM HEARTS FINAL MIX, KINGDOM
HEARTS II FINAL MIX, Re:Chain of Memories and Birth by Sleep FINAL MIX (KINGDOM HEARTS HD 1.5+2.5 ReMIX, setting
`collection_1525`) and of
Dream Drop Distance (KINGDOM HEARTS HD 2.8 Final Chapter Prologue, setting `collection_28`; else the folders the
install recorded with the game's executable there) are found in the player's own packages: a package's index keys
each file by the MD5 of its path, so each game's name pattern (KH2's `map/<w><nn>.map`, DDD's
`map/<w>/<w>_<nn>/bin/<w>_<nn>.pmp`, KH1's `<w>00_<nn>.bin`, Re:CoM's `MAP<mm>/<nnnn>/MP<mm><nnnn>.AZF`, Birth by
Sleep's `arc/map/<w><nn>.arc`) is tried for
every world code and number and asked for (a game's maps listed in about a second, no list of the games' files
kept). A map is taken out by the installer's reader with the game's own executable into the collections' folder
(the setting `collections`, `saves/collection` when empty), `<game>/original/` and `<game>/remastered/`, and made into
`<game>/made/<map>/<map>.gltf` there with its pictures, what the making did kept beside it (`<map>.made.txt`: its
triangles, pictures and pieces, whether it has its own collision, what was left out), its own floors and walls into `<map>_collision.gltf` beside it (Dream Drop Distance's from its
`.bcd`, Birth by Sleep's from the `.bcd` in its archive, KINGDOM HEARTS FINAL MIX's from its `.bin`, Re:Chain of
Memories' from its `.mcd`: docs/FORMATS.md, "Dream Drop Distance's rooms", "Birth by Sleep's rooms", "KINGDOM HEARTS
FINAL MIX's rooms" and "Re:Chain of Memories' rooms"). KH2's and KINGDOM HEARTS
FINAL MIX's skies come with the model (KH1's its `.gvbl` assets), drawn around the camera behind everything; Dream
Drop Distance's textures its `.txa` animates change picture as in the game (thunder, clouds, sparks). The change
names it `source <game>:<map>` (KH2's keep their `kh2 <map>`). Its first place: in its game's units (KH1's and KH2's
centimetres at 0.01, Re:CoM's and Dream Drop Distance's metres at 1), its lowest main floor (the lowest height
holding a quarter of the floor area the most held one does) at the room's ground, then moved across until most of the
room's places -- its markers and its origin, where missions put the player -- stand on its floors (eh_01: 5 of 5). Its own floors and walls are chosen for its collision when it has
them. A stage the player falls through (Dive) is listed as such: it has no floor. The map view's "A room from
another game" lists a game's worlds and maps (taken out or not). A world is listed by the name its game gives it,
its code after it ("Twilight Town (tt)", "Castle Oblivion (MAP13)": `collection_world_name()`), in those lists, a
room's adding and the command line's. A room with no collision of its own (a Dive
stage) is given one made from its model (`own-collision` then says so). A room's sky is drawn only with **Its sky**
ticked, and then as the game draws it: about the viewer, out of reach (fifteen times the camera's distance from what
it turns around, the room in front of it), never in its own place, where its dome (Dream Drop Distance's are a few
metres about the origin: rg_06's 20 wide and 10 high) is a ball in the room; **Frame the room** puts the view back
over its floors, and the picture's lower edge is dragged to make it taller (a double click: big or half).

A map this build of the studio made already (its model and record written after the studio's executable was) is
used as it is when a list's **Use** or a room added asks for it; one made by an earlier studio is made again (a later
one may read the map better). **Take out every map** (Settings, the map lists, a mission's room list) takes out and
makes every map of the games chosen at once: it asks where (the setting `collections`, its own folder chooser), says
for each game how many maps its copy holds, how many are ready, the space its folder takes and about what the rest
would add -- the space all of the game's maps took out of Steam's copy and made (2026-11-11: KINGDOM HEARTS FINAL MIX
6.8 GB, KH2 18.1 GB, Re:CoM 4.0 GB, Dream Drop Distance 18.9 GB, Birth by Sleep 4.5 GB; all five about 52 GB) less
what the folder holds already; a game's first maps are no measure of its others (twelve of Birth by Sleep's took 13 MB
each, all of them 23) -- against the drive's free space, and takes the games chosen out on a thread of its own: a
package's maps eight at a time in a run of the reader, then each made (the textures its model names taken out then),
the maps that could not be made named at the end (KH1's Atlantica lm00_14 to 17: the copy holds no HD model of them;
KH2's tr02 and tr07: its map reader reads past their end). A game's row has its own **Take out only this one**, and a
game's map list asks for that game alone (**Take out this game's maps**, the others not chosen). **Stop** stops after
the step under way; what was taken out stays.

```
khdays-studio --collection-rooms ddd [<world>]       the maps of a game in the player's collections (kh1, kh2,
                                                     recom, ddd, bbs)
khdays-studio --collection-take ddd:eh_01            its files taken out
khdays-studio --collection-room ddd:eh_01            made into a model (and its own collision)
khdays-studio --collection-take-all ddd|all [<folder>]
                                                     every map of a game (or of every game found) taken out
                                                     and made, into <folder> for this run or the setting's;
                                                     its space said first, the maps not made named at the end
khdays-studio --collection-space ddd|all [<folder>]  what that would take, nothing taken out
khdays-studio --render-model <model> <png> [<collision model>]
                                                     drawn as the previews draw it, from two sides (its sky
                                                     left out; framed by the collision's floors when given)
khdays-studio --replace-room <Mod> tt 0 ddd:eh_01 own-collision
python port/tools/collection_room_walk.py ddd:eh_01 --walk-save OLD.sav
                                                     in place of Twilight Town's room 0, played, frames saved
```

## Room places

**Room places** (the button beside Missions; `app/views/room_places_view.cpp`, `core/rooms/room_places.h`,
`core/rooms/kh2_room_move.h`) shows everything the game's missions put in one room, each a named box at the place it
spawns, facing its heading, sized by the step's own lengths where it has them (a trigger's half sizes, a task's or an
examine point's radius):

- the script steps that put something at a point (the port's table, `khdays/assets/days_step_places.h`: starts,
  spawners labelled with their group's enemies, field pieces, examine points, triggers, tasks, lifts, pickups ...);
  a step that names a room is in that room; one that names a slot is in the room its area loaded into that slot last
  (2.26, `Ov002_ScriptCmd_LoadPeerIntoSlot`: `Ov002_LoadPeerIntoSlot(nSlot, nPeer)`; each area's `_i` loads its room
  before anything of it runs: mission 113's area 41 loads room 6, its Dustflier spawner's): a spawner
  (`Ov002_CreateSpawner`'s `nRegion` indexes the slots' sources and their rooms, the link context's `+0x2f`), a scene's
  stage (slot 0), and a task or a sound, which run where the players are (a task's node keeps no room:
  `Ov002_CreateTaskNodePath` leaves its `+0x1c` -1, any; its operand 1 is the event's registry slot, its 3 a value it
  keeps). An entry that loads no room (a mission's start, `_s.Z`) places a sound at a switch's own place: the switch's
  room. Each area reads its own world (its 2.25). What is left is marked "?" (the room whose floor is under its point):
  none in the game's missions. 2.53 (`Ov002_ScriptCmd_SetWorldSlotPair`) is not a slot's room:
  `Ov002_World_SetSlotPair` keeps a byte and a halfword per index in the field's state (+0x8c94), read by the pause,
  score and clock code.
- the missions' chests and emblems (`mi/mi/trbox`, `evi`: a row's +1 its room, +8 its point, a chest's +6 its heading);
- the room's own gate parts (the world's entry 1, the gate its exit rows' keys name), as
  `Ov002_ConfigureGateFromPeerRow` builds them from an exit row's flags: part 1 the thorn with `0x8`, part 2 the light
  wall with `0x10`, parts 3 and 4 (a shutter) unless their mode (bits 5-6, 7-8) is 3, none with `0x8000`. A row has the
  world's flags (room 1's `0005`: no thorn, no light wall), or a mission's: 2.39 (`Ov002_ScriptDriveFourOperands` ->
  `Ov002_StampEntry`: slot, exit key, flags, state; slot -1 the room owning the key, `Ov002_FindCodeOwner`). A part is
  shown in the missions that build it (its label names them), a part the world's flags build in every mission but those
  whose own flags leave it out; a part no mission builds is not shown (most light walls: their descriptor has no place,
  (0, 0, 0)). Flags a script reckons (8000's, 10001's, from state 8841 and 8853) build nothing known. 2.55
  (`Ov002_CmdSetRowValues`) sets a row's state and target, not its flags.
- its collision's markers (`pentKK_i`, the arrival points).

What is drawn there is what the game draws: a field object's own model (its class step -- 4.0, 4.13, 4.16, 4.18,
6.0 ... -- names it for a module slot the pieces name: "1:NN" is entry NN of `mo/mo`, resource slot 1 as
`ParseSlotQuantityId` reads it, so the chests' "1:102" is `mo/mo#102`, `tt_box_b`; a whole path, `mi/ob/7E.z`, is that
file), the chests' (2.76) and emblems' (2.83) classes, a gate part's entry of the world (`wd_tt#45` the thorn,
`gate_lock2`; `#46` the light wall), each from the graphics dump. The players' starts and a spawner's enemies (its
group's classes, `Ms/<class>.p`) are characters: the studio draws its own plain figure at each, named, facing as they
face. A place with nothing drawn (a task, a trigger, an arrival point) is its box. A spawner's enemies stand on its
layout's spots (`Ov107_Spawner_PlaceActors`, mode and size its operands 9 and 10 as `Ov002_CreateSpawner` stores them:
at its point, at random in a square that wide -- the studio's spots a grid in it --, in a line along x, up or along z,
evenly on a circle that wide); on a KH2 map about its moved point, the layout's lengths grown as the port grows them
(KH2_MAP_ROOMS.md, `grow`), its axes the room's. A step naming a slot hangs in the room whose floor is below it
however high (a shadow glob on a wall, 6.5 up).

Every radius, square, line and box a place has is drawn (the chosen's, or every place's when asked), through the move
on the KH2 map: a spawner's layout, its spread (operand 8), keep-near (11) and trigger sphere (its second point, radius
15); a task's (2.8, by its shape), a trigger's (10.3) box, an examine point's radius and height, a lift's top and
bottom. Each length is a number beside the view and a square handle on its shape (the chosen place alone), a layout a
choice; they are written into the step's operands.

The same thing written in several of a mission's scripts (a step repeated for a retry, the four players' starts at
one point) is one box written everywhere it is; a spawner's second point moves with it, its offset kept. "Every
mission" shows all of them, or one mission alone; each kind can be hidden.

A room drawn as a KH2 map (its collision settings in the mods with a `fit`, docs/KH2_MAP_ROOMS.md) is shown on the map
(its model with its HD pictures, made once from the HD pack's own `kh2map/<map>.map` and pages into the collections'
`kh2/made-hd/<map>/`, taken in the frame most of the map's floors' corners lie on its points -- its units, KH2's or at
0.01, and its axes' signs --; else its floors and walls) with each place where the port puts it: its fit,
its pins, its height over the ground kept (`RoomMove`); "In Days's room" shows the room's own. "Days's room on the
map" draws the room's floors and walls through the move over the map. A place moved on the map is stored as the room
point the port moves back to exactly there (`RoomMove::unapply_grounded`).

Choosing: a click on a place's model or box (the bounds of what is drawn of it, the pointer's ray against them, nearest first; clicked again on the same spot, the next of those under it, as Blender does; nothing drawn there, the place whose point is nearest), Ctrl+click adds or removes one, Shift+drag a box. Moving: the gizmo's arrows along x, y and z, its
square across the floor (a place dragged by itself does the same), its ring to turn (Shift: 15 degrees at a time); a
place moved across keeps its height over the floor of the frame shown ("Keep on the floor"). The chosen are spread
out or drawn together about their middle in the floor plan (heights too when asked), their sizes left. Right-drag
turns the view, the wheel zooms, WASDQE moves it.

Saving writes into the chosen mod, each mission by itself (the mission editor's `save_mission_edit`:
`files/mi/mi/<number>`, its chests and emblems in `trbox` and `evi`), and the room's own gate parts and markers into
the world's file (`files/mi/wd/wd_<code>`, the mod's own when it has one), each read back as the game reads it; the
room is read again from what was written.

The pins (docs/KH2_MAP_ROOMS.md, "Pins and heights"): shown as green markers, dragged on the map (where the pin lands)
or in Days's room (the point it holds; Alt over a place), added at the view's centre, removed, found again ("Find
pins": the search the docs describe, on a thread of its own, about a minute for Twilight Town's room 1), and written
into the room's collision settings where they were read (a `.bak` of the old beside it). The panel says how far the
room's walls lie from the map's with them and with the fit alone, and how much they bend the floor.

```
khdays-studio --room-places tt 1 [<Mod>]         every place in the room (the mod's copies where it has them)
khdays-studio --port <port folder> --room-pins tt 1 [find]
                                                 the room's pins measured (its settings in that port's mods); find:
                                                 a search printed, nothing written
```

### Map fit

For a room drawn as a KH2 map, Room places' **Fit the map...** opens the Map fit: the map put in Days's room by the
frame the port puts it there by while its KH2 scaled maps are off (docs/KH2_MAPS.md, "On and off"), Days's room
under it. Its scale on each axis (or one for all), its turn (yaw, pitch, roll in degrees) and its position are
dragged or typed; everything of the map follows at once -- its model (from the HD pack, as Room places makes it),
its pieces (BOB) where it places them, its effects' places (its PAX's elements, magenta), its collision -- over Days's
room models, Days's collision (its walls red, its gates orange) and the missions' places (Days's own, in their
colours). The view is 3D (the orbit camera), one of six straight views without perspective (top, bottom, front, back,
left, right), or the plan: a flat top view of the map's floors shaded by height, its walls dark and Days's walls and
gates over them, as fits have been checked by hand. The panel says how far the map's floor lies from Days's under
the frame (median and 90th percentile over Days's grounds). **From the cutscene frame** starts from the room's
cutscene frame undone; **Save the frame** writes `map_frame` into the room's collision settings where they were read
(a `.bak` of the old beside it; the line replaced, else put after `cutscene_frame`). The game takes it when the world
is loaded again (its archive is made as the port starts); copy the line into `tools/hd/kh2_models` too, or the HD
tool puts the old settings back.

A room whose map is only drawn over it (no KH2 collision: Twilight Town's rooms 14 and 15) is found by its models'
settings instead (`mdl/<name>.kh2map.txt` under one of the room's model members, the first naming a `map` with a
`room_frame` or `map_frame`). Its frame starts as `room_frame` undone, and **Save the frame** writes `map_frame` into
those settings after `room_frame`; the port then draws the map by it in every mode. Such a room has no pins: its
own collision and places stay as the game has them.

## Missions

A mission is changed in place (`core/missions/mission_edit.h`): a step's
operands (a point, a number, a time), its texts, the enemy table's groups, the
mission's chests and emblems; written into the mod as the game reads them
(`files/mi/mi/<number>`, and `files/mi/mi/trbox` and `evi` with this mission's
set changed). Nothing moves: a step keeps its length, a table its size, so every
offset the game follows stays where it was; a text that grows is written past
the script's data and its place there pointed at it. A mission made from another
takes `from`'s content (world, rooms, enemies, starts, texts) as mission
`target`, whose place in the Mission Mode list, its name there, its unlock and
saved progress stay the target's (kept by its number); its chests and emblems
are copied when the target's sets have as many rows.

### New missions

A mission of the mod's own (`core/missions/mod_missions.h`) is listed in Mission
Mode after the game's, in its world's category: `missions/missions.txt` holds a
block for each (`[mission <key>]`: `name <lang>`, `objective <lang>`,
`description <lang>`, `category`, `world`, `room` (an index, or the key of a room the mod adds), `level`, `time`, `unlock`,
`template`, and for its places `kind`, `target`, `goal`). The port plays it, in this order: made from its places on the map
(below) when it has waves; else its own file `missions/<key>/mission.p2`; else
its template's file as the game has it -- in that mission's own world and rooms,
whatever the block's world and room say; a mission with none of them is left
out ("nothing to play yet"). In a multiplayer room the host's list shows only
the missions every player has, the same: players may have others too. The tool
writes the files and reads them back with
the port's own reader (`port/runtime/missions/registry.c`) before it says they
are saved. In the window **Missions** (top right): **New mission** (a key, a
world, a room of it, and a template -- **None** by default: the mission is made
from its map; a game mission's file otherwise, copied as the mission's own, and
choosing one sets the world to its); the window says how each mission is played;
and for each mission its **Places on the map** (below) and its **Words and
settings** (each one's words in the five languages, where it is listed, when it
opens, its **Kind** -- with **Emblems**, the **Points to collect** (the window says
how many emblems it has and the points they give); with **Reach**, a word on its
place; with **Hearts**, the **Hearts to collect** (the window
says how many its waves give); with **Eliminate**, the **Enemy to defeat** and **How
many** --; **Save to the mod** writes and reads back each change). Another mission
chosen, or the studio closed, with changes not saved asks first. A game mission's
**New mission from this one** opens that window with the mission as the new one's
template; its **Replace another game mission with this one...** puts the
mission's content in another game mission's slot instead. From the command line:

    khdays-studio --new-mission <Mod> <key> <game mission|none> <world> <room>
    khdays-studio --mission-set <Mod> <key> <setting> [<language>] <value...>
    khdays-studio --check-mod-missions <Mod>

`--check-mod-missions` reads every new mission as the port does, its world and
room, its file, and the rows the port adds to the list in each language; it exits
1 with a line for each problem.

**Rooms a mod adds** (`core/rooms/added_rooms.h`). A room of the mod's own is added to a world without replacing
any of Days's: `rooms/rooms.txt` lists them (`<key> <world>`), their files in `rooms/<world>/<key>/` -- `room.gltf`
and its pictures (the model drawn) and `collision.bin` (its floors and walls as the game reads them, built as a
replaced room's are, on room 0's records and markers). Another game's map is placed in its units with its lowest main
floor at height 0 and one of its floors under the origin; the modder's own model as it is. A new mission plays there
with `room = <key>` (its waves, start and places in the room's own coordinates: `start = 0 0 0 0` is on its floor);
the port puts the rooms after the world's own when it reads the world (docs/RUNTIME_MAP.md section 34). Added rooms
have no exits: only missions reach them. Each is given its map on the lower screen, drawn from its floors as the
game's are (`core/rooms/room_map.h`: `map.png` in the map's colours, a prop's few pixels drawn as the floor, and
`map.txt`: where its origin falls, its scale -- the finest of the game's that holds it -- and its name,
`name.<language>` for one language); both can be edited (docs/FORMATS.md, "Room maps").

In the map view, **Add as a room...** beside a collection's map (KH2's, or another game's), or **My model as a new
room...**, asks the world (the game's, or one the mod adds) and the room's key, and adds it the same way.

    khdays-studio --add-room <Mod> <world> <key> <model> | <game>:<map> [<collision model> | own-collision]
    khdays-studio --remove-room <Mod> <world> <key>

A room added from a collection's map keeps where it came from in its folder's `room.txt` (`source kh2:bb05`, its
`scale`, `turn` and `move`): KINGDOM HEARTS II's bosses bound to their rooms fight only in a room made from their own
map (docs/KH2_ENEMIES.md, "Bosses bound to their rooms"), and the missions check says when one is put elsewhere.

**Worlds a mod adds** (`rooms/worlds.txt`, `core/rooms/added_rooms.h`). A world Days does not have is listed in
Mission Mode under its own name, after the game's worlds (L and R reach it), its missions played in its rooms: its
rooms are added (`--add-room <Mod> <its key> ...`, their folders `rooms/<its key>/<room>/`) to the game world it names
with `like` -- whose sky, music and sounds it plays with -- and a mission is put in it with `world = <its key>` (the
new mission's world list offers the mod's worlds after the game's). Its name per language (`name es = ...`), or one for
all (`name = ...`); English where one is missing.

    [world isle]
    like = eh
    name en = Isle of Waves
    name es = Isla de las olas

    khdays-studio --add-world <Mod> <key> <code> [<language>=<name> | <name>]...

**A room's music** (`core/rooms/room_music.h`). A room plays the mod's music in place of the game's while the player
is in it (docs/SOUND.md, "A room's music"): one file for its field and one for its battles and bosses -- without the
battle's, the field's goes on through the fights. WAV, FLAC or Ogg Vorbis; a file with no loop points of its own plays
whole, over and over. A game room's are the mod's `sounds/rooms/<world>/<room>.<ext>` and `<room>_battle.<ext>` (in a
world the mod adds, its game world's rooms), a room the mod adds keeps its own in its folder, `music.<ext>` and
`music_battle.<ext>`. They are chosen in the map view's **Music** (a game room) or with **Music...** beside a mission's
room (any room, the mod's own too); choosing another replaces the one there, of whatever extension.

    khdays-studio --room-music <Mod> <world> <room | key> field|battle <file> | none

**Waves, chests and emblems.** A mission with waves needs no file of its own:
the port builds it at its start (`core/missions/mission_build.h`, compiled into
the port as it is) from its block's lines, out of the game's own steps (1354's
area, start and ending, 0004's "all defeated" check, 0402's tracked enemy class,
0001's position check, 0451's Organization emblems), with its world, room, start,
time limit, notice and objective:

    start = <x> <y> <z> <facing>               # where the players start, degrees
    wave <n> = <class>x<count> ... at <x> <y> <z>   # a spawner of wave n (1-255)
    # an entry may be kh2:<name>/<class>x<count>: a KH2 enemy (docs/KH2_ENEMIES.md) in the Days class's place, the
    # class itself without KH2's enemies; kh2:<name>x<count> stands in a Days Soldier's (class 4) and makes the
    # mission need them
    chest = <item> at <x> <y> <z> <heading>     # a chest holding one of the game's items
    emblem = <kind 0-2> at <x> <y> <z>          # one of each kind at most
    collect = <x> <y> <z>                        # emblems: an Organization emblem
    reach = <x> <y> <z> <radius>                 # reach: the place to reach
    kind = waves | eliminate | hearts | emblems | reach   # how it is cleared (default waves)
    target = <class>                             # eliminate: the enemy class to defeat
    goal = <n>                                   # eliminate: how many of it; hearts: hearts; emblems: points (0: all)

Wave 1 comes out at the start, each next wave when every enemy of the last is
defeated. A `waves` mission is cleared when the last wave is (or failed by its
time). An `eliminate` mission is cleared once `goal` enemies of the `target`
class are defeated, whichever waves they are in and whatever the others still
standing; the mission gauge on the bottom screen counts them (as the game's 0402
"Defeat seven Fire Plants!": a counter gauge and the tracked class, script
commands 2.34 and 2.73). Only the target class's enemies placed in the waves
count, so a target no wave has, or a goal above how many there are, leaves the
mission out with the reason; a waves mission keeps `target` and `goal` unused.
A `hearts` mission is cleared once `goal` hearts are collected: every defeated
enemy gives its class's hearts (the game's, `Ms/DP.p2f`; Shadows and Possessors
give none), and the gauge shows them over all the waves' enemies give (as the
game's 0101 "Defeat Heartless and collect hearts!", a hearts gauge); waves whose
enemies give no heart, or a goal above what they give, leave the mission out with
the reason. An `emblems` mission is cleared once its Organization emblems
(`collect` lines) give `goal` points: one gives 10 picked up while whole and 8
once it has shrunk (picking one up makes the others whole again), and the gauge
counts them over 10 a piece (as the game's 0451 "Find as many Organization
emblems as you can!": panel 12's overlay, the emblems' class and pieces, script
commands 4.25, 17.2 and 17.3); by default the goal is 8 a piece. A `reach`
mission is cleared once a player comes within the radius of its place (as the
game's 0001 "Reach Axel's position!", script command 2.8). Neither needs enemies:
their waves, if any, come out as any mission's and end nothing. The room's own exits are closed while it is played (each of its link
rows, by its key). A chest's item is the item's number, 1 to the game's item
count (`db/db.p2` entry 0x15): the game reads that item's record as the
mission starts, so a chest with no item (0) or one past the last leaves the
mission out with the reason instead of stopping the game. Any of the game's
enemy classes come out together, as many as the waves have: on the DS their code
shared six slots of memory (a Shadow and a Hover Ghost never fitted together, a
boss took all six), and the port gives each class's code its own place
(`port/runtime/core/enemy_overlays.h`). A class must be one a game mission has a
row of (its row is copied; the window lists them by name). The chests and emblems
are added to the game's `trbox` and `evi` as they load and put out in Mission
Mode for new missions; a chest's opened flag is kept in the port's save part (an
emblem's pickup is made at its place, but it is not drawn nor picked up yet).

**Places on the map** (`app/views/mission_map.cpp`) chooses, above the map, where
the mission is played -- its world (the game's, or one of the mod's own) and its
room (the world's own, or one the mod adds to it; the list's last entry adds one -- another game's map, chosen by
game, world and map, or the modder's model -- and chooses it, as the New mission form's Room list does) -- and the
map follows at once;
the choice is saved with the places (first, so the mission is built on the room
shown) or with **Save to the mod**. It shows the mission's room as
the game has it -- its models and, over them, its floor -- or as the mod replaces
it (the mod's world file and its model of the room), or the mod's added room
(its model and floors), with the players' start and each chest (an arrow the way
it faces), each spawner (its wave and how many enemies), each
emblem, each Organization emblem and the place to reach (its radius drawn) on it.
A heading turns the game's way: 0 degrees faces -z, -90 +x (seen in the game:
a start facing 0 had Roxas look along -z, -90 along +x; a chest's heading is the
same turn). The game gives spawners no facing (2.32 has none: its enemies turn
to the player themselves) and the emblems none. A place is dragged over the
floor (it stands on the floor under the pointer, the collision's grounds; a
click without a drag only chooses it); an arrow's tip is dragged round its place
to turn it (Shift: in steps of 15 degrees); one is added by choosing what (**Players'
start**, **Enemies**, **Chest**, **Emblem**, **Organization emblem**, **Place to
reach**) and clicking the floor; the one
clicked is changed beside the picture: where it is, onto the floor, its facing, a
spawner's wave and enemies (by name, from the classes the game's missions have,
with how many of each), what a chest holds (the game's items by name, a search
box over them; a new chest holds a Potion), an emblem's badge, the place to
reach's radius, or it is removed. A
place over no floor is ringed red. **Save the places** writes the start, waves,
chests, emblems, Organization emblems and place at once where the first of them was in the mission's block
(`set_mod_mission_spots`), when the mission reads as the port reads it and builds
as the port builds it; otherwise the file is left as it was and the reason told.
From the command line (each change checked by building the mission):

    khdays-studio --mission-wave <Mod> <key> add <n> <class>x<count> ... at <x> <y> <z> | clear [<n>]
    khdays-studio --mission-chest <Mod> <key> add <contents> at <x> <y> <z> <heading> | clear
    khdays-studio --mission-emblem <Mod> <key> add <kind> at <x> <y> <z> | clear

## 2D sheets

A 2D tile sheet is seen assembled and edited as a picture
(`core/sheets/sheets.h`): the sheet as the port names and replaces it, the
screens, cell banks and palettes in the same data, a picture assembled from one
of them (which goes with which is the game's code, not its data, so it is the
modder's choice), and an edited picture taken back into the sheet the port reads
(an indexed PNG is the game's palette indices, any other its own colours, a
whole multiple of the sheet's size).

- **Candidates**: the screens of the sheet's depth whose tiles are all in it, the
  cell banks whose pieces' tiles are all in it, then the sheet as it is. Their
  palette: in data holding as many palettes as sheets, the sheet's own number's
  (they come in threes there); else the first of the sheet's depth; with none of
  its own, the first nearby one that gives the sheet's indices at least half the
  colours the liveliest nearby one does (an all-black or mask palette is passed
  over).
- **Ranking**: those that join up (border jump 0-2, drawn with each one's palette,
  drawing some of the sheet) by the share of the sheet they show over their
  jump; not a screen laying the tiles in order at another width (it assembles
  nothing); one laying them as the sheet does and showing at least half of it
  stands for the sheet as it is, in the palette row it gives them. In data
  holding as many screens (or cell banks) as sheets the sheet's own number goes
  first unless it scores under 0.8 of the best. Shown together at first: the
  first, then each one whose tiles are at least three in four not shown yet;
  the sheet as it is instead when together they show under half the sheet and it
  joins up better. After them the others, those that draw nothing, the sheet as
  it is.
- **A sheet with no screens or cells of its own** borrows its twin's: of the
  sheets of the same depth, tiles and columns, in data with screens or cells in
  its file or the file without its language, the one with the most drawn tiles
  byte for byte its own, at least one in eight (`UI/shop/res_i18n.p2#9` shares
  151 of its 352 tiles with `UI/shop/res.p2#0` sheet 1), its palettes first; or,
  for a file of its own, the screen and cell files of its folder, the name most
  like its own first.
- **The colours seen in play**: the port writes `<key>.colours` while the game is
  played with the graphics dump on (`RENDERING.md`); made a palette of the sheet
  (the rows seen as the game had them, greys for rows never seen), it colours
  the sheet as it was drawn, tiles never seen in greys. A row holds 16 colours,
  or 256 for 8-bit tiles; rows from 17 on are the port's, for colours a row had
  for other tiles (the HUD's slots take each portrait's palette into one row).
- **Export**: every sheet of the game written as `<key>.png`, as the window
  first shows it, with the colours seen in play.

## Movies

A movie of the game is seen and heard as each video it can be -- the game's own
(its preview converted to MP4 in `data/preview`), the player's HD video, each
mod's -- and a video saved into the mod in its place. The port takes two: an
MPEG-1 `movies/<id>.mpg`, played in the game's movie wherever it shows
(`port/runtime/movies/video_mod.c`), and an MP4 `movies/hd<id>.mp4`, played
instead with the movies set to HD. A mod holds one of them per movie. The videos
play through the port's own player (Media Foundation reads both).

## Previews

The 3D previews (models, rooms) gather triangles on the processor and draw them
on the graphics card (`studio/shaders/preview.hlsl`, built once into
`studio/app/generated/` by `studio/tools/build_shaders.py`, the port's steps
reused) into a picture twice the shown size: depth-tested, textured as the DS
samples (nearest, each axis repeated, mirrored or clamped as the material says),
times the vertex colour, a light from the viewer's side on vertices with a
normal, translucent ones blended after the rest.

A game model is drawn as the game's G3D draws it at the frame shown
(`studio/core/models/game_looks.h`, `studio/app/game_meshes.h`, shared by the
Models, Characters, Rooms and Missions views): its nodes shown or hidden, its
materials' colour and alpha (alpha 0: not drawn), texture and texture matrix,
its billboards facing the preview's camera, with the visibility, material,
pattern and texture SRT animations of its own file named as the animation shown
(docs/FORMATS.md, "Material animations"); those of another file come with the
joint animations it gives the model (a magic's `_mo` pack, a Limit's `li_ea0`),
which count as made for it when its material animations of their name move this
model's materials alone (an effect's joints move far from how they are built).
An effect with no joint animation lists and plays these by themselves. The
rooms' objects are drawn at rest.

## The mods' console

Console (beside Themes) shows the running game's mods' log (`saves/logs/mods.log` of the port's
folder, `docs/SCRIPTING.md`): each line with its mod, kind, file and line, the mods' last states,
filtered by mod or to errors. Reload writes the mod's id (or `*`) in `saves/mods/reload.txt`; the
game reads it within a second and loads that mod again. The tool never writes the log.

## The generated tables

`studio/tools/command_names.py` writes `core/missions/command_names.cpp` from the
pinned decompilation's command tables (who installs which table in each group:
its `StoreGlobalArrayEntry` calls), and `studio/tools/enemy_names.py` writes
`core/missions/enemy_names.cpp` (each enemy id's overlay's name, its variant
number left out). Both are committed; a table the decompilation does not have is
left out.

## Driving the window from a script

What only the window shows (a window's layout, its buttons' effect) is checked by driving it: with the environment
variable `KHDAYS_STUDIO_INPUT` naming a file, the studio reads the lines appended to it, one a frame, as a person's
mouse and keys (`studio/app/scripted_input.h`: `move X Y`, `click X Y`, `wheel N`, `key NAME`, `text WORDS`,
`wait FRAMES`, `quit`; X and Y in the window's pixels), after the backend's own events so that the person's mouse
does not move it. The window opens without taking the focus. A script appends steps, captures that window alone
(Windows: `PrintWindow` with its client area and full content) and appends more; `--port <folder>` keeps its
settings (`saves/studio.ini`) and anything taken out in a folder of its own.
