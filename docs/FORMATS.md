# The game's data formats

What the port and the studio read and write of the game's files, as the game's
own code reads them (each with the decompilation's function that does). The
graphics, model and sound formats decoded by `assets/` are NitroSystem's
standard ones (NCLR, NCGR, NSCR, NCER, NANR, NSBMD, NSBCA, NFTR, SDAT); this is
the game's own, and what is known of its data.

## Containers

### P2

Most of the game's files are "P2" containers (`Msg_OpenContainerAndReadHeader`,
`Archive_LoadFile`, `Archive_OpenSubfileByHandle`):

| Offset | Type | What it is |
|---|---|---|
| 0x00 | u16 | the magic `P2` (`50 32`) |
| 0x02 | u16 | the entry count (`& 0x1ff`); bit 0x8000 a "wide" flag |
| 0x04, 0x08 | u32 | header words (0x08 holds the card handle in memory) |
| 0x0c | u32 | `base`, where the entries' region starts |
| 0x10 | u16[] | each entry's start sector, in 0x200-byte units from `base` (`((count + 1) / 2) * 4` bytes) |
| then | u32[] | each entry's descriptor: bit 31 LZ-compressed, bits 0-30 its stored size |

Entry k is at `base + start[k] * 0x200`, `desc[k] & 0x7fffffff` bytes long
(the low bits are the size, not an offset: the ROM's `add r2, r2, r1, lsl #9`).
In the game's files the bytes between the tables and `base` are kept as they
are, the gaps between entries are zeros, and a file ends on a sector. A path
holding `&` is expanded with the current language's two letters
(`Msg_BuildLangPath`: `/db/db_&.p2` is `/db/db_en.p2`).

### KAPH and D2KP

The 3D archives (`ba/ch/**`, `mi/**`, the rooms inside the world archives) are
KAPH; the UI packs D2KP. Both: the magic, a zero word, eight section offsets
(0xffffffff or 0: none), each section a count, that many block offsets and that
many block sizes; the blocks start on 0x20 bytes, zeros between them, the file
ending on 0x20 bytes (checked over the game's 313 KAPH). By the game's
convention a model archive has its NSBMD in section 7 and its NSBCA in section
0, then its BVA0 in 1, BMA0 in 2, BTP0 in 3 and BTA0 in 4 (every one of the
game's, counted over all its files; "Material animations" below). A D2KP's sections hold
NCLR, NCGR, NSCR, NCER and NANR resources, classified by their own magic.

### LZ

LZ10 (type 0x10) and LZ11 (0x11): the type byte, a 24-bit size (or three zeros
and a 32-bit one). Both occur: of the 1,114 `.z` files 947 are 0x11, 166 0x10
and one neither; of the P2 containers' compressed entries 5,164 are 0x11 and
2,921 0x10. A rebuilt file keeps its original's type (whether the game reads
the other type in its place is not known); Nintendo's own compressor's bytes
are not matched, only what they decode to.

## Text

- **Message databases** (`db/db_<lang>.p2`; `db_en`, `db_es`, `db_fr`, `db_de`,
  `db_it`, `db_ja`): a P2 container whose entries are LZ11-packed lists
  (`P2_ExtractString`): `u32 count; u32 ends[count]; u16 utf16le[]`, `ends[k]`
  the byte end of string k (string 0 from 0, the data from `(count + 1) * 4`).
  `db_en` holds 23 lists, 3,480 strings.
- **String tables** (`UI/**/*.s`, usually `.s.z`): `u32 header_size (8); u32
  count;` then per string `u32 length` (these 4 bytes included) and its UTF-16LE
  units with a NUL. The 136 shipped tables hold 5,007 strings.
- **The story's scenes** (`ev/EV_S.p2` the shared ones, `EV_TT`, `EV_NM`, `EV_BB`,
  `EV_AL`, `EV_AW`, `EV_HE`, `EV_PP`, `EV_DP` each world's): a P2 container whose
  entries, stored plain, are scripts of the game's script machine (see Missions).
  A line is a step's mode-0x40 operand: a table in the script's data of seven
  words, the offsets of the Japanese, English, French, German, Italian and Spanish
  texts (UTF-8, NUL-ended) and a closing -1; -1 for a language the card lacks
  (every Japanese one). Step 1.29 shows most of them, 2.64
  (`Ov002_ScriptOpenChoicePanel`) a choice's; two steps may share a table, and the
  languages may share a text ("..."). The archives hold 4,012 lines (`EV_DP`
  none). The studio writes a changed line past its script's data and points that
  language's word at it, so the other languages keep theirs.

Strings keep the game's control codes; in them the DS's buttons are characters
of the game's font (U+3349 its A, U+3314 its B, U+3322 its X, U+3336 U+3351
U+3357 its START).

## Missions

A mission file `mi/mi/<number>` is a P2 container whose entries are script
archives (CAKP), small tables, or empty.

- **A script archive** is laid out as KAPH: section 0's member 0 names the
  scripts (u16 count, u16 offsets, NUL-terminated names), section 1 holds them
  (`Archive_FindNameIndex`, `Archive_GetMember`, `Script_Start`).
- **A script** is a word, the size of its code in bytes (the word included),
  then its steps, then its data: the rest of its block (the steps run from
  block + 4, the data is at block + size). A step: byte 0 the command group,
  byte 1 the command, a u16 whose bits 0-10 are the step's length in words
  (these four bytes included) and bits 11-15 a slot field
  (`Game_RunActionScript`), then the step's words.
- **Operands**: most of a step's words are 8-byte slots, `s16 mode, s16 sel,
  s32 value` (`ScriptVm_ResolveOperand`): mode 1 an integer, 0x10 a 20.12
  number, 4 a field of the game's state, 8 a variable of the running context,
  the 0x80 bit an entry of the context's table, 2 a place in the script's data
  (data + value), 0x40 a table there of a text per language, 0 nothing (its
  value kept as written). Three commands of group 0 read their words as they
  are.
- **The commands**: the interpreter finds a step's handler at
  `data_020425ec[group] + command * 8`, a `{handler, continuation}` pair of the
  table that group holds while the field runs (`studio/tools/command_names.py`
  reads the tables from the decompilation). A name says which function runs;
  what each handler does with its words is read one command at a time, never
  guessed.
- **The enemy table** (`em0`, `em0m`; `Ov002_LoadObjectRecordsAndDrops`): u8
  row count, u8 group count, a pad, the rows' offset, each group's offset. A row
  (16 bytes): an enemy kind with its id (`bId`, the row of `eid.z`'s drop table),
  a 4-bit kind and 4-bit field, a parameter, its drop key and chance (-1: from
  `eid.z`). A group (`Ov002RecordEntry`): its count of parts, a state byte, two
  bytes the code does not read (the parts' limits summed, or -1, in all 2,850 of
  the game's), then parts `{row, limit, count, last player}`: a spawner made for
  the group adds `count` enemies of the row's class, stopping at `limit` unless
  it is 0xff. An enemy's id names it: row `id` of `data_ov107_020cb6a4` (six
  bytes, 0xff none) holds in its first column `b`, and `Ov107_LoadEnemyOverlay`
  starts overlay 113 + b + 1, which the decompilation names after its enemy.
- **The mission database** beside the mission files: `mdb.z` (LZ: a count, then
  60-byte records each starting with its number; 111 in the game's), `eid.z`
  (LZ: a count, then 24-byte records; 118), and `evi` and `trbox` (the code
  spells `trBox`; a count, that many offsets, then the records: 76 and 89).
  The field reads `trbox` and `evi` as a set of rows per mission: u16 the
  mission's number (the key `Ov002_FindHandlerByKey` matches), s8 its count, a
  byte, then rows of 0x14 bytes (s8, s8, s16, s16, s16, a point of 3 x 20.12).
  - `trbox`, the chests (`Ov002_ScriptSpawnTimedSet`): b0 the chest's slot (its
    state field 0x20c0 + 2 x slot), b1 its bucket, h2 its contents' key, h4 its
    flag (game state flag h4 + 9: opened, the chest left out), h6 its heading in
    degrees.
  - `evi`, the emblems (`Ov002_SpawnStateSpots`): b0 its bit in the save's field
    0x92b + 4 x the mission's index (set: found, left out), b1 its kind, h4 a
    value kept per emblem (+0x8d4c); h2 and h6 not read there.

## Mission worlds

A world's archive `mi/wd/wd_<code>` is a P2 container: entry 0 the room table,
entry 1 the gate models, then each room's collision and its KAPH models.

- **A room** (`Ov002_LoadWorldLinkResources`, `Ov002_LoadPeerIntoSlot`): its id
  (the one missions search; ids repeat within a world, so the studio names a
  room by its index), its link rows (8 bytes: key, target slot, pad, gate state,
  flags, radius), its objects (u32: flags, the archive member of a KAPH model it
  draws), the member of its collision.
- **A gate model** (`Ov002_BuildModelSlot`, five per gate): its kind (1, 2, 4
  start their own animation), the archive entry it loads (0: none built; 255 in
  the game's model 0s), a turn (65536ths), its position (three 20.12 words,
  `Render_SubmitNode`) and its scale (copied to the actor's +0xc0; equal on the
  three axes in the game's).
- **A room's collision** (`Coll_ResolveModelBlobPointers`): a 0xb0 header, the
  placement markers its `+0x76` counts (0x18 bytes each), a quadtree, three face
  lists -- grounds (0x88, read by ray casts), walls and ceilings (0x84, read by
  sphere casts) -- and named records (0x14) the faces point at.
- **A face**: 3 or 4 corners in 20.12, the corners' bounds on x and z, its flags
  (0x4000 skipped, 0x8000 the last of its node's run), its plane and four edge
  planes (stored computed; the game computes them again at load,
  `RoomPoly_BuildPlanes`: the normal from v1 - v0 cross v2 - v0, each term
  (+ 0x800) >> 12, so its first three corners must not lie near a line), four
  slots and, for a ground, one more word: its low
  halfword the RGB555 colour a character standing on it is drawn in (the actor's
  contact face, +0x6c, read by `func_ov022_020965b8` into its scene node's +0x104,
  flag 0x40, which `NNSi_G3dFuncSbc_MAT` scales its materials by; 0 keeps the
  last, 0x7fff is white). Room 11 of Twilight Town: all 0x7fff.
  Slots 0-2 name records (0xff: none) by a convention the game's data keeps: 0
  gates, 1 and 2 surface attributes and walls that open (the camera's cast reads
  1 and 2, `Ov002_CollCastResolvePassThrough`); a ground's slot 3 is its ground
  kind (0-14, often past the room's records), its footsteps (docs/KH2_MAPS.md,
  "Footsteps"). The header's +0x70 holds bit k for each kind k its grounds use
  (all 40 rooms read agree); `Ov002_LoadPeerIntoSlot` loads those kinds'
  footstep sounds (`data_ov002_0207e610`), and a step on a kind not loaded is
  silent.
- **The quadtree**: the root square is the header's centre and size; child c of
  a node sits at its centre -+ size / 4 (c = 0: -x -z, 1: +x -z, 2: -x +z,
  3: +x +z, as `Coll_WalkTreeForHit` steps), half its size; no node of the
  smallest size has children. Each face is in one node's run, inside that
  node's square; a run's faces are consecutive in their list, the last flagged
  0x8000; a node's flags hold per list (bits 0-3 grounds, 4-7 walls, 8-11
  ceilings) bit c when child c's subtree holds faces of that list, bits 12-15
  zero (set at run time).

What is not read is kept byte for byte and written back as it was.

## DDS pictures

KH2's HD pictures are DDS files (`assets/src/dds.cpp`): a 128-byte header ("DDS ", then the header's size 124,
flags at +8, height at +12, width at +16, the level count at +28 when the flags hold 0x20000, the pixel format's
FourCC at +84 or its bit count at +88 and its four masks from +92), then each level, each half the one before
(down to 1 x 1). `read_dds` decodes the largest level to RGBA (DXT1, DXT3, DXT5, or 32-bit masks); for the card
`decode_dds_levels` keeps a DXT5's levels as BC3 blocks and a 32-bit one's as RGBA, as many as the file holds whole
(a level cut short is left out with those after it), and keeps nothing of another kind. A map's (`kh2map/`) holds 6
levels, an effect's 1 (docs/RENDERING.md, "KH2's pictures on the card").

## Room maps

A room's map on the lower screen (`Ov002_QueuePanelGraphics`, `Ov002_ShowSlotSummary`, `Ov002_SwapOwnerBlock`,
`Ov002_ScreenToCell`), read from the decompilation and the game's files. Two P2 archives hold them:
`UI/btl/<language>/map.p2` (a world's rooms' chain, names in that language) and `UI/btl/mapchr.p2` (the pictures).

- **A world's chain**: `map.p2`'s member by world (`data_ov002_0207ee08`: tt to nm 0-5, pp 6, bb 7; hb, zz, tw and pi
  none), looked up by the field's room id (`Ov002_FindChainEntryById`; the room table's id byte: tt's thirteen entries
  are thirteen of its seventeen rooms' ids). An entry: u32 its length (-1 ends the chain), u16 where its name starts
  (0x18), u16 the room's id, u16 x2 the pixel of the picture the room's x = z = 0 falls on, u16 x2 the part of the
  picture the map holds in 8-pixel tiles (15 x 10, the panel's 120 x 80 pixels, for most), u32 the game units a pixel
  spans (20.12: 0x666 = 0.4 and 0xccd = 0.8 in tt), u32 its picture's member of `mapchr.p2`, its name (UTF-16, ended
  by 0), the entry padded to 4 bytes. A position on the map: x / that + the origin's pixel, z the same down.
- **A picture**: an NCGR, 24 x 20 tiles of 8 x 8 pixels at 4 bits (192 x 160), its pixels the map's colours: 15 none
  (see-through), 14 a floor, 13 a floor of another level, 10 an edge (black), 11 and 12 greys (12 a stair's lines),
  1 to 4 marks at the room's exits. They show in `UI/btl/bm_lo_bg000.NCLR.z`'s sub-palette 13 (white floors with black
  edges, as on the game's lower screen); `mapchr.p2`'s other members are the panel's own pictures (D2KP packs).
- A room a mod adds has one when its folder holds `map.png` (the colours above, 192 x 160) and `map.txt` (`origin x y`,
  `size w h` in tiles, `cell` the game units a pixel spans, `name` and `name.<language>`): the studio draws both from
  the room's floors; the port puts its picture after `mapchr.p2`'s and its entry in its world's chain in each
  language's `map.p2` (docs/RUNTIME_MAP.md, "A world's rooms").

## Animations (BCA0)

A BCA0 (NSBCA), as `assets/src/animation.cpp` reads it (after apicula): a JNT0
section whose Nitro dictionary names the animations and gives each one's J0AC
block; a J0AC holds the frame count, the node count, a word kept as it is, the
pivot and basis rotation tables, and per node its flags, two bytes kept as they
are, and its translation, rotation and scale curves. A J0AC's tables and curve
data are not inside it: the game's BCA0s share them between their animations,
after the J0ACs, at offsets from each J0AC. The game loops or stops an animation
at the frame count its clip gives (for example `Ov259_ModelAnimTick`).

## Material animations (BVA0, BMA0, BTA0, BTP0)

Read from the game's G3D (NitroSystem, in the decompilation's `libs/nns`) and
reimplemented in `assets/src/material_animation.cpp`; the studio draws a model
with them (docs/STUDIO.md, "Previews"). Verified on the game's effects
(`ba/ch/ro/w_.p2#160`, `ba/ch/ax/w_.p2#162`): an effect is mostly these.

- **Binding.** `ModelAnimSet_Bind` binds every animation of a KAPH's members 0-4
  to the model by index; `Anim_BlendToTrack` and `BindAnimTrack` pick each
  member's by index. An effect's members name theirs alike (`ro_w00600_hit00`,
  `_hit01` in each), so the studio plays those of the shown name together.
  Materials are found by name (`AnmObj_InitMatTable`), nodes by number
  (`NNSi_G3dAnmObjInitNsBva`). The pack may be another file than the model's:
  magic's models (`ba/ma/fi.p.z`) take theirs from `ba/ma/<magic><level>_mo.p.z`
  (`gOv022BaMaMoPackPathFmt`; f0-f2 all for `ef_fire_0`), a Limit's model
  (`ba/ch/<code>/li_e0.p.z`) from `li_ea0.p.z` (`gOv030RoxasLiEa0PackPath`). Every
  such pack checked against its model: its materials, node count and pattern
  textures are the model's (`s2_mo` also names a `number12` the model lacks).
- **Files.** Each is a Nitro file (BOM 0xFEFF, its blocks' offsets from +0x10),
  a block (`VIS0`, `MAT0`, `SRT0`, `PAT0`) whose dictionary gives each
  animation's offset from the block. A frame is sampled whole (`FX_Whole`).
- **BVA0** (`V\0AV`, `NNSG3dResVisAnm`): frames, nodes, then one bit per node per
  frame, bit `frame * nodes + node` from bit 0 (`NNSi_G3dAnmCalcNsBva`). It
  overrides the SBC NODE command's own flag (`NNSi_G3dFuncSbc_NODE`).
- **BMA0** (`M\0AM`, `NNSG3dResMatCAnm`): frames, then per material five words:
  diffuse, ambient, specular, emission (RGB555) and polygon alpha (0-31)
  (`NNSi_G3dAnmCalcNsBma`). A word with 0x20000000 holds its constant in its low
  half; else its low half is the values' offset from the animation (16 bits a
  colour, 8 an alpha), bits 16-28 the last stepped frame, 0x40000000 / 0x80000000
  a value every second / fourth frame up to it (`func_01ff9fd4`,
  `GetMatColAnmuAlphaValue_`): between two the middle, at a quarter three parts
  of the nearer to one; every frame after it. Colours are mixed red and blue
  together, green apart.
- **BTA0** (`M\0AT`, `NNSG3dResTexSRTAnm`): frames, a flag, a texture matrix mode
  the game does not read, then per material five pairs of words: scale S, scale T,
  rotation, translation S, translation T (`NNSi_G3dAnmCalcNsBta`). The first word
  is the track's flags (0x20000000 constant, the same steps, 0x10000000 16-bit
  values, the low half the last stepped frame), the second its constant or
  values' offset; a rotation is a sine and a cosine of 16 bits each
  (`GetTexSRTAnmVectorVal_`, `GetTexSRTAnmSinCosVal_`).
- **BTP0** (`M\0PT`, `NNSG3dResTexPatAnm`): frames, texture and palette counts and
  their names' offsets (16-byte names), then per material its key count, a flag,
  the keys per frame (fx16) and the keys' offset; a key is a frame, a texture and
  a palette (255: the material's own). A frame's key is found from the keys per
  frame, then back and on (`NNSi_G3dGetTexPatAnmFV`).

What the model itself carries for them (`assets/src/mesh.cpp`):

- **The material's texture matrix** (`NNSG3dResMatData`): flag (+0x1E) bit 0
  set, the scale (bit 1 clear), sine and cosine (bit 2 clear) and translation
  (bit 3 clear) follow the record's 0x2C bytes (`NNSi_G3dFuncSbc_MAT`); +0x20 the
  texture's size it is made in. A BTA0 replaces it. The model's texMtxMode (info
  +2) says how it is made; the game has only 0, Maya (`texmtxCalc_flag_`), and
  2, 3ds Max (`texmtxCalc_flag__2`; `data_0204251c` has nothing for 1 and 3).
  Effects use it with mirrored repeat: scale 2, translation -1/4 draws a quarter
  circle texture as the whole circle. 2986 of the game's models use mode 2.
- **Node visibility**: SBC NODE (0x02: node, shown). A shape is drawn only on a
  shown node with a material of some alpha (`NNSi_G3dFuncSbc_SHP` draws when the
  render flags `& 0x303` are 1); most effect materials are alpha 0 until their
  BMA0 fades them in.
- **Billboards**: SBC BB (0x07) and BBY (0x08), 0x40 restoring the matrix from
  the stack first, 0x20 storing it after (`NNSi_G3dFuncSbc_BB`, `_BBY`): in the
  camera's space the matrix keeps its translation and its axes' lengths and
  faces the camera; BBY keeps its own Y axis and turns about it.
- **The material colour**: DIF_AMB's diffuse with bit 15 (set on every material
  of the game) is the vertex colour until a display list's first COLOR.

## KH2's PAX (the prize effect)

Not the game's: KINGDOM HEARTS II's prize effect, `obj/PRIZE.mdlx` in the player's 1.5+2.5 copy, as
`tools/mods/kh2_pax.py` reads it to make the KH2 prizes mod (docs/KH2_SEQUENCES.md, "Field prizes"). Only what that
needs is read.

- The file is a BAR; its entry of type 18 holds the PAX (`PAX_`). The PAX's data block is at +0x180: a word 0x96,
  two words (1, 0x60), the pictures' count and their offsets, the animations' count and their offsets, each offset
  from the block.
- A picture: a 32-byte header (u16 page TBP, palette CBP, buffer width, format 0x13 = 8 bits, x, y, width, height;
  then the GS TEX0 word), the width x height indices, then 256 RGBA palette entries stored in the PS2's CSM1 order
  (index bits 3 and 4 swapped), alpha 0x80 opaque. Pictures sit at (x, y) in 128 x 64 pages; the remaster's HD
  pages (`remastered/obj/PRIZE.mdlx/-0.dds`, `-1.dds`, 256 x 128) are those pages in the order of their TBPs.
- An animation: a 0x20-byte header (its number first: 0 munny, 1 the HP orb, 2 the MP orb, 3 the drive orb; its
  frame count, u16, at +0x14), then its frame list, 8 bytes a frame: u16 the frame's offset from the animation's
  +0x10, u16 how long it shows in KH2's frames (60 a second) times 256, a byte 0x80 on the last, 3 bytes 0. Across
  the 7957 animations of the player's KH2 every wait was whole frames (1, 2, 3, 4, 6, 40, 60); the prizes' are 2,
  a 30th of a second, one of Days's field frames.
- A frame: u16 kind (0 squares, 8 four corners), u16 layer count, u32 size, the GS TEX0 word at +0x10 (its page and
  palette), the layers at +0x20: a square (four s16: x0 y0 x1 y1) or four corners (eight s16), each with its part of
  the page as four u16 (u, v, w, h) in 1/4096 of the page; then, a layer each, 8 bytes: RGBA (0x80 = 1) and the GS
  blend byte (0x44 mixed by alpha, 0x48 added).

## KH2's effects

Not the game's: KINGDOM HEARTS II's effects (PAX), as `assets/src/kh2_effect.cpp` reads and plays them for the
Dark Corridor (docs/RUNTIME_MAP.md, "The Dark Corridors") -- our own reading of the files and of the player's
`KINGDOM HEARTS II FINAL MIX.exe`, whose loader and effect interpreter it follows. The prize effect above is the
same layout's first effect, read only as far as its pictures and shapes.

- **Its steps**: KH2 steps an effect once each 2.0 of its frame time (`pppPartCalc`, PS3 0x2ada78: an accumulator
  at its manager's +0x98 takes `ppvFrameTime`, which `ryj::EFFECT::Calc` sets to `dk::Vsync::s_frameTime`, the
  V-blanks a frame took times the game speed: 1.0 at 60 frames a second, `dk::Vsync::setLimit`). Between steps
  `pppRunPartExec` runs with the manager's +0xAC set, which the commands (and `pppRyjMegaBirth`'s particles) skip: 30
  steps a second. The port's `EffectInstance::tick` is one step; `kh2_fx_play.cpp` `steps_for` gives each of the
  game's frames its steps (one at Days's 30 frames a second), a part step carried.
- **The file**: `PAX_`, at +4 its element table's end, at +8 its count, at +0xC the directory: the element table
  from +0x10, 80 bytes an element (KH2's `ryj::PAX::ELEM`, which `ryj::PAX::start` searches by id): +0 the
  number of its directory entry (the entry's +8, not its place: `00effect.bar`'s ids 5 and 6 share entry 5, its id
  11 is entry 6; the port's elements are the records in order, then the entries none names), +2 its id, +4 group, +5 fade-out frames, +6 the bone it is bound to, +8 a u64 category, +0x10
  flags (1 bound to its object; 0x10000 two points from bones, below), +0x14 a start wait, +0x18 a sound (-1 none),
  +0x1c translate, +0x28 rotate, +0x34 scale (three floats each), and BonePos at +0x40: bones A and B (u16), RatioA
  and RatioB (floats), Adjust (+0x4c). With flag 0x10000 the game gives the effect two points each frame
  (`ryj::PAX::MANAGER::get_obj_data`, `YS::OBJ::get_bone_pos`): point 1 on bone A at RatioA times the bone's length
  (the model's bone record +0x1c) along its x, point 2 likewise on B, each moved with Adjust by translate (A) and
  rotate (B) turned as its bone; `MANAGER::bind` places the effect on the bound bone's matrix. A directory
  `{0x82, 0, 0, n}`, `n` entries of 32 bytes (+0 its block's offset from the directory, as the list gives it, +4 the
  emitter, +8 its number, the rest 0 in the enemies' read; read by `read_effect_elements` with the element's record), then a list -- a count and offsets from the
  directory -- of effects. A weapon's (`obj/W_EX010.a.us`) is a BAR's entry of type 0x12; its element 4, id 10, is
  the swing trail `YS::WEAPON::locus` starts.
  An effect is a block `{0x96}` and five lists, each a count and offsets from the block: emitters, pictures, shapes,
  models and vertex lists (`{u32 id, u32 model, u32 count, u16 vertex numbers}`). `effect/texcommon.dpd` is a bare
  block of pictures alone: those KH2 keeps resident, which the effects' shapes may cut. KINGDOM HEARTS's `.dpx`
  files and the effects inside Re:Chain of Memories' files are the directory alone, without the `PAX_` header; the
  reader takes either.
- **Re:Chain of Memories' effect files**: `EFFECT/<n>/EF<n>.EFF` (in `Recom.hed`) open with a table of 0x20-byte
  entries up to the first data (+0 the data's offset, +4 its name, +0x1c its size with the top bit set), e.g.
  EF2060's `airo_all.dpx` at 0x60 and `airo_all.ese` (0x58 bytes) after it. Their `.dpx` directories start with
  0x82 or 0x83 (13 and 26 of the first 40 files), the same layout either way.
- **Re:Chain of Memories' resident pictures**: `EFFECT/0001/EF0001.EFF` holds one entry at 0x40, `texcommon.dpd`
  (0x225f0 bytes): a bare `{0x96}` block of 12 8-bit pictures, tbp 0x2a00-0x2be0, cbp 0x3d00-0x3d2c. KINGDOM
  HEARTS's `texcommon.dpd` (a 16-byte header, the block at 0x10, padded to 1 MB) holds the same 12 pictures, pixels
  and palettes byte for byte and the same cbps, in another order and each at a tbp 0xc00 higher (0x3600-0x37e0).
  Re:COM's effects draw them mostly at KH1's tbps (EF0100, EF0102, EF2060; their own pictures from 0x3800) and now
  and then at Re:COM's (EF2060's 0x2b00), so the port looks a recomfx/ view at 0x3600-0x37ff that none of the
  file's pictures is at up 0xc00 lower (`recom_resident_view`). KH2's (cbp 0x2e00-0x2e3c) shares tbps with Re:COM's,
  so the two games' effects keep their own.
  The remaster's HD pages for it are two sets of the same nine pages: `texcommon_dpd<n>.dds` at four times the size,
  numbered by tbp ascending (as `hd_numbers` numbers them), and `texcommon_dpd<hex>.dds` at twice, named by the
  offset of the page's first picture's pixels in the block (+0x20 past its header; most are byte for byte KH1's own
  HD pages, named likewise by their file's offsets). The port keeps it as `recomfx/texcommon.dpd` (unwrapped) with
  the four-times set as `recomfx/texcommon/-<n>.dds`; effects under `recomfx/` draw from it (`common_file`). An
  effect's own HD pages are `<name>_dpx<hex>.dds` alone (twice the size), named by the offset of the page's first
  picture's pixels in the `.dpx`; the HD tool puts them as `recomfx/EF<n>/-<n>.dds` in the port's order
  (`recom_pages`, as `hd_numbers`).
- **KINGDOM HEARTS's effects** (kh1_first, kh1_third, kh1_fifth): `texcommon.dpd` is a 16-byte header, +0xc the block's size in 16 bytes
  (its low 28 bits: 0x225f, the top nibble's 5 not known), and the block at 0x10: the twelve pictures above at KH1's
  own tbps. Its HD pages are `-<hex>.dds` (twice the size), named by the file's offset of each page's first picture's
  pixels; all nine match the port's numbering by tbp. An effect may sit in a file of parts: `xw_di_5000.wpn` opens
  with a count (2) and the parts' offsets (0x80, 0x8580; then 0xe500, past the file's 0xe490 end), its `.dpx` part 0
  (directory 0x82, nine elements in two blocks) and a weapon model after; its HD pages are named by the offset in that
  whole file (`-4f80.dds`: the `.dpx`'s 0x4f00 + 0x80). Its block 1's vertex list names model 1 of a block of one,
  its 121 vertex numbers model 0's (130 vertices): the reader takes such a list as counted from 1 (inferred from that
  file alone). kh1_fifth's `xa_ex_2140.mdls` is laid out alike: a count (8), the parts' offsets (0x80, 0x22400, ...;
  the last 0x62680, its end), its `.dpx` part 1 (eleven elements in five blocks, block 0 drawing texcommon's pictures
  alone). A room's `.bin` (e.g. kh1_third's `pp00_02.bin`) opens with a count, 12 zero bytes and (offset, size) pairs
  from 0x10; of 23 rooms seen, the 18 with ten entries (nine in `pp00_02.bin`) hold a `.dpx` as entries 5 and 7
  but two of them (`di00_01`, `pi00_01`) not as 7, and rooms with five or seven entries have no entry 7: which entry
  holds the effects is not known, so `KH1_EFFECTS` names it per file. Its HD pages are named by the offset in the
  whole `.bin`. The port keeps them under `kh1fx/` (`texcommon.dpd` unwrapped, `texcommon/-<n>.dds`; the HD tool's
  `--kh1`, `KH1_EFFECTS`), and effects there draw KH1's resident pictures at their own tbps (`common_file`).
- **A KH1 room's effects** (its `.bin`, read by `sub_140180AB0`): entry 5 a `.dpx`, entry 6 its places, entry 7 a
  second `.dpx`, entry 8 its places. A `.dpx`'s directory: +12 its count, 32-byte entries from +16 (+0 the block, +4
  the emitter, +8 the number a place names); its first word is 0x82 but 0x78 in aw00_01's, which KH1 never reads
  (`sub_1401E0080`, `sub_1401ECA40`), and that file's block has no pictures of its own. Places (`sub_1401E1100`): +0
  0x6e (0x64 in aw00_01's and pp00_02's), +4 the count, 80-byte records from +16: +0 its group, +4 the directory
  number, +8 its key, +16 its place (f32 x3, KH1's centimetres, y down), +32 its turn (i32 x3, 0x10000 a turn), +48
  its size (f32 x3), +64 its colour (f32 x4, 1 as the effect is); each copied into the started instance's place,
  turn, size and colour. As an area loads, `sub_140192520` starts entry 6's places whose group is the area + 1 (its
  key not asked); a number the `.dpx` lacks starts nothing (`sub_1401E0100`; al00_07's 6 and 7, nm00_01's 4). The
  rest are started by scripts (syscall 597 entry 6's by key, 163 entry 8's; 162/186/164/187 stop them). Every place an
  area starts turns about one axis at most, so the order of its turn is not seen (the port's is an emitter's).
- **An emitter's header** (its first 0x110 bytes): +0x00-0x7f the eight corners of its box (x, y, z, 1 each), +0x80
  its own place, +0x90 its turn (three ints, 0x10000 a turn), +0xa0 its size per axis. PS3 `pppSetMatrix` makes a
  matrix of them (the turn by `pppGetRotMatrixXYZ`: x, then y, then z; each row times its size; the place) and puts
  it under the place the effect is started at, every `ppvPar*` (place, turn, size) read from the product; the port
  does the same (`EffectEmitter::place/turn/scale`, the instance's world). Most of KH2's are 0 and 1; some are not
  (W_EX010_10's emitter 0/2 size 0.4, W_EX010_20's 0.7, W_EX200's 0/0 and 0/1 1.2, N_CM040_BTL's 3/8 at 0, -100, 0),
  and Re:COM's EF2060 lifts its ground emitters 90 cm (0, -90, 0).
- **A trail's world places**: the trails that keep an object's last places (`pppKeShpTail...`) keep them in the
  world (through `ppvParMatrix`, the effect's place) when a byte of their key is set, and are then drawn with the
  camera alone: `pppKeShpTail3`'s (0x9c) `World` at +0x50 (PS3 `PKeShpTail3`; `pppKeShpTail3` 0x5b1430 stores its
  places so), `pppKeShpTail3X`'s at +0x53. Of the installed effects only Re:COM's EF2000 (Fire's) sets it; read
  as the object's own place, its sparks were drawn at the map's origin.
- **An emitter**: its offsets count from its +0x110: there its length (frames x 4096), at +0x114 a word whose bit 0
  makes it repeat until told to stop, at +0x11c the list of its layers. A layer: +0x10 when it starts, +0x14 its life,
  +0x18/+0x1c a loop's start and end (0x70000000: never; a layer that never starts is born by another), +0x20 where
  its commands' cursors sit in a running layer, +0x24 its drawing order, +0x26 the command count, the commands from
  +0x28: 16 bytes `{u32 code, u16 record size, u16 record count, u32 records, u32 slots}`. A command's records each
  start with their frame (x 4096), the last followed by `0xfffff000`; its slots list where in a running layer's
  memory its values are kept.
- **The commands**: a code indexes the executable's table of 0x50-byte descriptors (at 0x140779a00), the first word
  KH2's name for it, the others its functions: word 1 a step, 3 a draw (run every tick, drawn or not: some keep
  their state there), 5 a hook on the instance, 7 the reset on a birth, 8 on a loop, 9 the release. The 130 codes
  KH2's 3166 PAX use are in the table below ("KH2's effect commands"), with the few KH1's and Re:CoM's effects add
  (KH2's executable still has them all); a command the reader does not know is refused with its code, as a
  primitive kind it does not read. The names' middle letters are their authors'
  (`Ke`, `Ryj`, `Sno`, `Ei`, `Vt`).
- **The run**, at KH2's 60 ticks a second: a layer is born when its start comes; each tick every running layer's
  commands without a draw step, then those with one step and draw, in the layers' order; a layer whose loop's end
  comes goes back to its loop's start (the frames between run without their spawners); one whose life is over goes.
  A repeating emitter runs until told to stop, then its layers stop looping and it ends when none is left -- KH2's
  own opening, hold and closing.
- **A model**: its header at +0x10: u8 flags (bit 0 clear: depth written; bit 1 clear: its back faces culled, every
  `pppDrawMdl*` setting OMD_IN flag 0x10, which `MD_PACKET::send` draws `CULL_BACK`, PS3 0x5b746c, 0x6e6f34; front
  counter-clockwise on the screen assumed, the RSX's default, `applyCullMode` 0x69e6ac setting none), offsets of its primitives, vertices and
  normals, the counts, at +0x16 its GS ALPHA byte and at +0x17 its FIX. Vertices are three s16; primitives come in
  packets `{u8, u8 kind, s16 count, 4 bytes, TEX0}`, kinds 0-2 triangles and 4-7 quads (a quad a strip: 0-1-2,
  1-3-2): RGBA per corner first, then the vertex numbers (+0xc a triangle's, +0x10 a quad's); 2, 6 and 7 are
  textured, u16 UV pairs in 1/4096 of the page (+0x14 a triangle's, +0x18 a quad's); 1, 5 and 7 add a normal's
  number per corner (+0x12, +0x18, +0x28: the scene's lighting, which the port does not draw). Their sizes are
  0x14, 0x1c, 0x20, -, 0x18, 0x20, 0x28 and 0x30; kind 3 (0x28) is in none of KH2's files (two of Re:CoM's have
  it; not read yet). A kind 0xff ends them. A textured corner's colour multiplies the picture (0x80 leaves it as it
  is); an untextured one's is the colour drawn (0x80 half of full). Alpha 0x80 is a blend's 1 either way.
- **A shape**: frames `{wait in 1/256 of a frame, a loop flag, TEX0}` of layers, each four corners in 12.4 fixed
  point (x 1/16), its part of the page, its colour and its own GS ALPHA byte.
- **Drawing**: the GS blend `(A - B) x C / 128 + D` by the ALPHA byte: 0x44 mixed by alpha, 0x48 added, 0x42
  `Cd - Cs x As` (dark smoke), 0x46 `Cd x (1 - As)`, 0x88 `Cs x As`. Drawn nearer only (`TEST 0x7000d`); a
  `pppDrawMdl3` whose record has +0xd (and not +0xe) set writes the depth alone, no colour (`TEST 0x72001`: the
  corridor's mask), +0xe drawn without the depth test. The layers in their order; a model's primitives in its own
  order, or, when it does not write the depth (0x80), in 256 depth buckets far first (FUN_1404b6860,
  FUN_1404b42b0: a primitive's bucket `(16770000 x corners - 16769999 x the sum of its corners' z / w) / (0x300 x
  corners)`, 0xff past the last or with a corner behind the eye, not drawn with all behind), the model's order within
  a bucket. Sorting them by their exact depth instead swaps nearly level layers back and forth (the worlds' titles
  flickered).
- **Pictures and pages**: a picture is `{u16 tbp, cbp, tbw, psm, x, y, w, h}`, its indices and palette as the prize
  effect's (psm 0x13, 8 bits; 0x14, 4 bits, the low nibble first, 16 palette entries), or its colours themselves
  (psm 0, PSMCT32: w x h RGBA; two of KH2's PAX have them); a draw names a page by its TEX0 (tbp, width, height,
  format, palette): its view of the pictures placed on the pages from that tbp (128 x 64 for the indexed ones, 64 x
  32 for the direct ones). The remaster's HD pictures are `remastered/<file>/-<n>.dds`, numbered on through the
  file's blocks; a block's pictures by their tbps ascending, those on one page one HD picture, except that a picture
  over a place another of that page already covers starts another (W_EX010_P0 sends two pictures to its tbp 0x3020;
  each has its own), and KH2 shows the last of a page's (seen in W_EX010, its _10, _P0 and _W0, tt_event_904 and
  texcommon, their pictures' sizes against the HD ones; `hd_numbers` in port/runtime/mods/kh2_effects_fit.h;
  `khdays-kh2-effect-dump --hd <file.pax>` prints a file's numbering and HD count to check against its `-<n>.dds`).
  An HD picture of a page of several pictures has each in its own palette (texcommon's tbp 0x2c60: the 0x2e04
  picture at its left, the 0x2e18 one at its right; seen in its `-4.dds`), so a view of that page through any of its
  pictures' palettes is that HD picture (`hd_shows`). `khdays-kh2-effect-dump --hd-pages <file.pax> <texcommon.dpd>
  <hd dir> <texcommon hd dir>` plays every emitter and looks each view it draws up so, saying any the port would draw
  from its original picture (no HD picture, or one not of the view's shape).
  A file's blocks put their own pictures at the same tbps (Cerberus's all at 0x3000, 0x3040 ...): a block's draws
  see its own pictures alone (and the resident ones). The KH2 enemies number their HD pictures with
  `kh2_fx_draw`'s `Pages` (block by block, a page an HD picture: Cerberus's seven blocks 3 + 1 + 5 + 3 + 2 + 4 + 0,
  -0 to -17), the `.kh2fx.txt` effects and the corridor with `hd_numbers` (`kh2_fx_play`'s `Effects`).

### KH2's effect commands

Each command's slots are offsets in its object's memory (from the object's +0xa0); "a key" is a keyed record on
its frame. The handlers named are KINGDOM HEARTS II FINAL MIX's (the PC executable, our own reading).

| Codes | Commands | What they do |
| --- | --- | --- |
| 0x02-0x11 | `pppKeThRes`, `8`, `16`, `16x4`, `24`, `24x4`, `32`, `32x4`, `40`, `48`, `48x4` | At a birth: a lightning pool, one or four records of 3 to 48 points (48 bytes each, 96 more a record); a bolt and its branches take records from it |
| 0x1b, 0x22 | `pppKeGrvTgt`, `pppKeGrvEff` | A pull: `GrvTgt` keeps a radius, a strength and where its object is; each tick within that radius of such a target (its key's layer and slot), `GrvEff` adds to its velocity the way toward it times (1 - distance / radius) times the strength |
| 0x1c-0x1f, 0x24-0x27 | `pppAccele`, `AngAccele`, `SclAccele`, `ColAccele`, `Move`, `AngMove`, `SclMove`, `ColMove` | A value and its rate: a key adds to the rate, the rate adds to the value each tick |
| 0x28-0x2b | `pppPoint`, `pppAngle`, `pppScale`, `pppColor` | A key adds its values (the colour's four shorts / 128 the bytes at +8) |
| 0xd2-0xd7 | `pppMoveLoop`, `AngMoveLoop`, `SclMoveLoop`, `PointLoop`, `AngleLoop`, `ScaleLoop` | The same for a looping layer (a loop's fast-forward leaves the rate out; the first key taken off again) |
| 0x33-0x35, 0x3f-0x46, 0x48-0x4e, 0x51, 0x52 | `pppRand...`, `pppSRand...` | A random draw times the key's base added to a target: both ways (base x draw - base), `Up` (0 to base), `Down` (-base to 0); floats drawn at the start and kept, ints (`IV`), four-short colours (`HCV`) and four-byte colours (`CV`, signed bytes added to the bytes) drawn on each key; `S` each component its own draw |
| 0x2d | `pppVertexAttend` | A vertex of a list through the parent's matrix (where a `pppVertexApAt` child stays) |
| 0x2f | `pppKeMvYpEff` | The angles that face its way (z about the way's x and y, x its rise) |
| 0x30 | `pppKeDrct` | A direction set on its key |
| 0x31 | `pppVtMime` | The object's vertices a blend of two models, t moving with its rate; drawn and spawned at in the model's place |
| 0x54, 0x55 | `pppSMatrix`, `pppKeMatSN` | A shared matrix; a turn by how much angles changed since the last tick |
| 0x57-0x5c, 0xd8, 0xe6-0xeb | `pppMatrixXYZ`, `XZY`, `YZX`, `YXZ`, `ZXY`, `ZYX`, `pppMatrixLoop`, `pppMatrixLoopXYZ`... | The object's matrix from place, angles and scale; the letters the order the turns apply (row vectors) |
| 0x5d, 0x5e, 0x60, 0x63 | `pppMatrixLoc`, `pppMatrixScl`, `pppRyjMatrixNoRot`, `pppRyjMatrixWorldXYZ` | No turn; the scale on the diagonal; the view's turn undone (facing the camera), sized by slot 2 (PS3 `pppRyjMatrixNoRot_0`); kept where the world was at the birth |
| 0x69, 0x6a | `pppParMatrix`, `pppKeParMatR` | Placed through the parent's matrix; turned by its unit rows too |
| 0x70-0x75, 0xd9 | `pppDrawMatrix`, `Front`, `NoRot`, `Wood`, `pppKeDMat`, `pppKeDMatFr`, `pppDrawMatrixLoop` | The matrix drawn with: through world, view and projection; facing the view; no view turn; upright; kept in a slot |
| 0x78, 0x79, 0x7b | `pppRyjDrawMatrixWorld`, `Front`, `Wood` | The same at the world's place and size at the birth |
| 0x7c, 0x7d | `pppKeZCrct`, `pppKeZCrctShp` | The depth a draw is tested and sorted at, not where it is drawn: a matrix in a slot (`{u32, Pos xyz, Scl xyz, u8 PosMd}`). `ZCrct`: the object's matrix, rows x Scl, moved by Pos in its own space (PosMd 0), the view's (1), the world's (2, Pos x the world's size) or the upright view's (3), then . P; `ZCrctShp`: `pppDrawMatrixFront`'s with its place x Scl, moved likewise (0-2). A draw whose record's zCrct byte is set (`Mdl3` +0xc and `MdlSemi3` +0xe from slot 2; `MdlTs3` +0x24, `MdlLoopZ` +0x26, `ShapeX` +0xe, `ShpTailX` +0x20, `Tail2X` +0x25, `Tail3X` +0x52 from slot 3) takes each corner's depth from it: z = its z x (the drawn w / its w) (PS3 `ApplyZMatrix`, 0x5a6030; the buckets too). `pppRyjMegaBirth`'s own `bZcrct` (+0xe) does the same with each sprite's view matrix, `ZcrctPos` (+0x10) added to its place. The weapons' hits (`W_EX010`, Pos z -30 / -80 in view space) are tested 30-80 cm nearer the camera than drawn, so a target does not hide them |
| 0x7e, 0x80, 0x81 | `pppKeThTp`, `pppKeThSft`, `pppKeTh` | Lightning. `pppKeThTp` a point another layer's bolt grows toward (its place's x, y, z; w left 0, so a bolt ends once within its reach), its key the near radius (pulled harder inside), the reach, the pull's strength and a next point; `pppKeThSft` rates added each tick to a bolt's size, speed, reach, pull and colours. `pppKeTh` (FUN_1404be900) starts a bolt from a ThRes's free record at its object's place along its `pppKeDrct`'s way (through the object's matrix, made unit) toward the point (its key's layer and slot; -1 KH2's zero point), and each key sets its length, size, how wide its tail is, its core's part, brightness and its rate, how much of the last way is kept, speed, pull, the random turn's most (u16 x pi x pi / 180), the most branches and their mask, the blend, and four flags. Each tick (FUN_1404dd8e0) the bolt is walked again from its oldest point: each segment's way pulled toward the point, turned by a random angle about x, y or z, blended with what the point had; new points fade by the rate and may branch into the pool's spare records; once grown it lets its tail go. Drawn (FUN_1404dd100) as a ribbon facing the screen: a fan from the first point, ten-vertex strips between, a fan to the last; the core's colour in the middle, the edges' at the size and at the core's part of it, each with a rate a point; the size in KH2's screen pixels (512 x 416, focal length 256 / tan 0.75), given back in the projection's units here |
| 0x83, 0x85-0x8b, 0xda, 0xdb | `pppDrawMdl`, `MdlTs`, `Mdl2`, `MdlSemi2`, `MdlTs2`, `Mdl3`, `MdlSemi3`, `MdlTs3`, `MdlLoop`, `MdlLoopZ` | A model through the object's matrix and colour; each its depth rules (8 written, 0x80 not, 4 two record bytes: the depth alone / always), the Ts and Loop ones their UV scroll (in texels: handed on x 65536 as an int and shifted by the page's size, 2^TW x 16, into the UVs' 1/4096 of the page; taken as whole pages it ran a page width too fast and the worlds' titles strobed), the Semi ones and LoopZ the record's blend |
| 0x8d, 0x8e | `pppDrawShape`, `pppDrawShapeX` | A shape's frames through the matrix: time, frame and the frame before at the slot; each tick waits for the frame before's wait (and takes its loop flag) and draws that one, a tick behind (PS3 `pppDrawShapeX_0`, `pppDrawDrawShapeX_0`; the tails wait for their frame's own) |
| 0x91, 0xa0, 0xee | `pppKeMdlDtt`, `pppKeShpDtt`, `pppSnoMdlDttNorm` | The screen behind drawn again through a model or a sprite, each corner at its own place showing the screen where a point moved from it lies; the strength slot 0's (DttX, SpdX, AccX: added at their key, the speed and acceleration each frame). 0xee (`PSnoMdlDttNorm`: Mdl +4, DttX/SpdX/AccX +8, Page +0x14, Mode +0x15, Normal +0x16, ztest +0x17, zoffset +0x18, m_acalc +0x1c): its model's first run of lit triangles (kind 1: per corner a normal index at +0x14, into the model's normals at header +0xc, 4.12 fixed), each corner moved along its normal through the draw (Normal 1: away from the object's middle, the strength x the effect's size), Mode its x and y times the normal's z; ztest set: not depth tested; its blend m_acalc (0: 0x44); colour the corners' x the object's / 128. 0x91 (`PKeMdlDtt`: Mdl +4, Dtt +8, Page +0x14, Mode +0x15): its first run of plain triangles (kind 0), moved away from the middle across the screen alone, at their own depth; colour / 255. 0xa0 (`PKeShpDtt`: Dtt +4, SzX +0x10, SzY +0x14, Page +0x18, FEdg +0x19): a disc on the screen at pppKeDMat's place, SzX by SzY (x the effect's size) about its middle, eight corners round it every 45 degrees; the strength turned by that matrix, (0, -t, 0): every corner moved back by its x and y, the ring out by its z; the ring's alpha 0 unless FEdg 1, FEdg 4 not depth tested (`KeDttSpr_MkGifPk`). Page: 0 the frame so far, 1 the last (the port: always the last). PS3 `pppSnoMdlDttNormDraw_0`, `pppKeMdlDttDraw_0`, `pppKeShpDttDraw_0` |
| 0x98-0x9d | `pppKeShpTail`, `TailX`, `Tail2`, `Tail2X`, `Tail3`, `Tail3X` | Sprites along the object's last places (a ring of 31 or 28), spaced by a length shrinking with their size, coloured head to tail; the 3 ones each sprite's frame, size and turn from a 16-bit LCG. A shape draw's record byte `ztest` 1 (`DrawShape` +0xd, `ShapeX` +0x10, the tails +0x20, +0x23, +0x25, +0x28, +0x52, +0x55; `RyjMegaBirth` +0xcd) draws it without the depth test (TEST 0x3000d: `SHAPE_HEADER::send`, OSHAPE_IN flag 0x10); shapes never write the depth |
| 0xac, 0xae, 0xb1, 0xb2, 0xec | `pppPointAp`, `pppVertexAp`, `ApLc`, `ApAt`, `ApLcLoop` | Children born every wait: at its point; at a list's vertices through its matrix, as in the model, or tied to a vertex number |
| 0xb4, 0xb5, 0xb7, 0xb8 | `pppKeBornRnd2`, `3`, `5`, `6` | Children born at a list's vertices, walked or picked by `rand()`, on a chance (2, 3) or every wait (5, 6): with their unit way out (sized: 2, 5), or facing out along it (6) |
| 0xbc-0xc1, 0xdd, 0xdf-0xe1 | `pppKeLnsLpSft`, `LnsLp`, `LnsArnd`, `LnsClm`, `LnsCrn`, `LnsFls` and the T ones | A lens flare: a line from the source to the screen's middle and how bright, elements around the source, as columns along the line, a streak, a flash; the T ones keep their key's values (the maps' suns). LpT's test of how much of the source is seen is the camera's `seen` (KH2_MAPS.md); its elements drawn without the depth test (`SHAPE_HEADER::send`, flag 0x10) |
| 0xc8 | `pppRyjDrawShipolyBone` | A weapon's swing trail from the game's two points (base, tip): a history bent into the model's quads by a natural cubic spline |
| 0xc9, 0xcb, 0xd0, 0xe5 | `pppRyjMegaBirth`, `Prize`, `Model`, `ModelFilter` | Particle pools: sprites (a particle's way out: the record's direction turned by random angles about z, then y, then x, `Axa::Vu0::RotMatrix`, x and y left 0 in modes 2 and 3; its sprite turned, then sized along the screen's axes; its frame a tick behind as `pppDrawShapeX`'s, PARTICLE_DATA +0x24; its alpha `(int)(alpha + jitter - fade)`, 0..127); prizes (a crowd at the game's points: each point's kind picks one of ten entries, a shape, colour and size, its alpha, size / 255 and frame in the point's bytes, the frame moved on); models; and models in a ball round the camera (a map's falling leaves or dust: born in the ball, brought back on its far side when they leave it, shown while the camera is within a distance of the effect, faded near the camera and at the ball's edge); a sprite key's bZcrct (+0xe) moves its depth by ZcrctPos (+0x10) from its place (PS3 `pppRyjDrawMegaBirth_0`), or, under KH2's event patch (`g_EventPatch` 1, the KH2 enemies': `set_event_depth`), its z alone as a depth bias |
| 0xca | `pppRyjMngFlag` | The instance's bytes: its draw priority (`bDrawPriority`: `ryj::EFFECT::SortEffect`'s draw first or last, docs/RENDERING.md "KH2's effects"), frozen, its place following the camera |
| 0xed | `pppSnoScaleAll` | Three sizes and one for all, each with rates; their products |
| 0xef, 0xf0, 0xf2 | `pppRyjMegaBirthUserCtrl`, `2`, `3` | Sprites at the game's points (frame, turn, size and alpha in each point's bytes); 2 and 3 at the game's matrices (KH2's list at 0x140b60270, the gummi ships' game's and Xemnas's: `EffectInstance::set_matrices`): 2 its model through each matrix and its shape at each one's place, 3 a line of its shape along each matrix's z (the PS3 build's `RyjMegaBirthUserCtrDrawShapeLine`: the record's +0x14 sprites over its +0x10 length, the length over the count apart, from half the length behind the place; each the record's +0xc x 0.1 x the matrix's size byte); a matrix's last float 1.0 drawn plain, else its bytes an alpha, a frame (moved on), a size x 10 |
| 0xf1 | `pppEiDrawShipoly` | A ribbon along the object's last places (two edges a place, or one and edges across the screen): width, drift and a pull that move, a natural cubic spline, thinner and faded to the tail, pieces along and across with UV ranges and scroll; its width the record's (+0xc) times slot 1's float and the parent's scale (PS3 `pppEiDrawDrawShipoly_0`), its pull (+0xc slot) moving only with the record's +0x1c and +0x9 set |

The game gives some effects points (KH2's list at 0x140b60268): `EffectInstance::set_points`; and matrices (0x140b60270): `EffectInstance::set_matrices`. Each effect keeps its own (the PS3 build's `ryj::EFFECT::set_reference_pos`, put in the list by `pppSetReferencePos` before it is moved on and drawn); an object's element whose flags have 0x10000 gives its effect two, on two of the object's bones (docs/KH2_ENEMIES.md, "Effects": a weapon's base and tip).

## KH2's sound banks and its scenes' sounds

Not the game's: KINGDOM HEARTS II's PC sound banks (`se/se<bank>.win32.scd`), as `tools/mods/kh2_scd.py` reads them
for the Dark Corridor's sounds (docs/RUNTIME_MAP.md, "The Dark Corridors") -- our own reading of the files, checked
sample for sample against ffmpeg's decoding of the same recordings.

- **The bank**: `SEDBSSCF`, a 0x30-byte header, then at 0x30 the tables' header: four u16 counts (the sounds', the
  tracks', the recordings', the bank's number), then u32 offsets (the tracks' table's, the recordings' table's, ...).
  Each table: a u32 offset an entry, 0 an empty place. The sounds' table is right after the header (at 0x50).
- **A sound**: u8 its tracks' count (0 none), ..., + 8 a float (its volume: 0.32 to 1 in the banks read), + 0xc its
  number; its tracks' references last, `{u16 track, u16 recording}` each -- or `{u16 track, u16 recording, u16
  weight so far, u16 its place}` in a sound that plays one of its tracks at random (the weights cumulative, of 100:
  se363's sound 21, Sephiroth's, seven tracks at 20, 40, 60, 70 ... 100). A bank's sounds lie end to end, every
  header as long as the others (16 or 64 bytes, the longer one holding the sound's name): a sound's references are
  the bytes before the next sound's (4 or 8 bytes each, as they fill them), the last one's after a header of that
  length. KH2's sound id `bank x 1000 + n` is bank `bank`'s sound `n` (docs/KH2_ENEMIES.md, "Sounds"). The tracks
  (their commands) are not read; the tools take a sound's first track's recording.
- **A recording**: `{u32 data size, channels, rate, codec, loop start, loop end, extra size, -}`, the codec's extra
  header, then its data. Codec 12 is Microsoft ADPCM, its extra a WAVEFORMATEX (`wFormatTag` 2, the block's bytes,
  `wSamplesPerBlock` 32, the seven predictor pairs); codec 6 is Ogg Vorbis. Rates are the files' own (47,995-48,005
  in bank 2984).
- **Ogg Vorbis** (the battle voices' banks, `voice/us/battle/<name>.win32.scd`: Hades's `he_hades` 22 recordings, all
  of them): the extra is a 0x20-byte header -- u16 its pages' kind, u8 a byte, ..., + 0x10 u32 a seek table's size,
  + 0x14 u32 the header pages' size -- then the seek table, then the stream's header pages (its identification,
  comment and setup: `OggS`, `\x01vorbis`), each byte XORed with the header's byte when the kind is 0x2002 (every one
  read; the byte differs from recording to recording); the data is the stream's audio pages as they are. The two
  together are an Ogg file (`tools/mods/kh2_scd.py` `vorbis`, written as it is for the port's Ogg reader).
- **Microsoft ADPCM**, as Microsoft's description of the format gives it: a block holds per channel a predictor
  number (u8), then per channel the step, sample 1 and sample 2 (s16 each); sample 2 then sample 1 are the first out;
  then a nibble a sample, high nibble first, the channels interleaved. A sample is `(s1 c1 + s2 c2) / 256` -- the
  division toward zero, as C's (ffmpeg's decoding agrees; rounding down is off by one at negative values) -- plus the
  nibble (signed) times the step, held to 16 bits; the step becomes `max(16, step x adapt[nibble] / 256)`.
- **A scene's sounds**: a KH2 event (an `.ard` area's entry of type 22) is records `{u16 size, u16 op}`, run by the
  executable's event runner (its records' dispatch at `FUN_1402cb5d0`, a jump table at 0x1402cbc2c by `op - 2`). Op
  0x2a names the scene's bank (an s16 at +6); op 0x24 loads a block of sub-records `{op, size}` (0x38 an object, 0x25
  an animation, 0x26 a voice, 0x39 an effect slot and its file's name); op 0x9 runs an effect: +4 its frame, +0xa
  its slot, +0xc the file's element, +0xe 4 bind, 0 start, 1 or 2 stop (`FUN_1402d9340` starts the element); op
  0x2b a sound: +4 its slot, +6 0 start or 1 stop, +8 a u32 sound -- below 1001 the scene's bank's sound `n` (bank
  2984's sound n plays its recording n - 1: its sounds' table) -- and +0xc its frame (`FUN_1402d8be0` plays it). A
  PAX element's own sound (its +0x18, none at 0 or -1) plays with it; the Dark Corridor's names none.

## KH2's objects (a chest, a prize box)

Not the game's: KINGDOM HEARTS II's objects (`obj/<name>.mdlx` in the player's 1.5+2.5 copy), as
`assets/src/kh2_map.cpp` reads them for the KH2 prizes mod's chests (`khdays-native --kh2-object`) and the studio's
KH2 rooms' pieces. An `.mdlx` is a BAR: its model (type 4), its textures (type 7, a texture container as a map's),
and a small entry of type 23. The model, 0x90 bytes after its entry's start: u32 kind (3 an object), u16 bones at
+0x10, the bones' table at +0x14 (0x40 bytes a bone: index, parent, then scale, rotation in radians and translation,
four floats each), u16 groups at +0x1c, the groups from +0x20 (0x20 bytes each: u32 flags, u32 texture, the DMA chain
at +0x10). A group's flag 0x400000 is light KH2 adds over the model (The World That Never Was's chest's glowing
lines). A chest's rest pose has its lid open: its motion set (`obj/<name>.mset`, a BAR of motions, each a BAR
holding the motion, type 9) has it closed in `00A`'s first frame; the lid is its last bone (`j3`), 100 degrees from
closed when open.

## KH2's objects and their AI

Not the game's: how KINGDOM HEARTS II's objects (its enemies among them) are made and driven, from the player's
1.5+2.5 copy and our reading of its executable (KH2FM.exe, the PC release); `tools/research/kh2_ai.py` reads the
scripts. Nothing of it is used by the game yet.

- **An object** is `obj/<name>.mdlx` (a BAR: its model, type 4; its textures, 7; its AI script, 3; a small entry, 23)
  and `obj/<name>.mset` (its motions: BARs of type 17 holding each motion). The name's prefix says what it is: `M_`
  an enemy, `B_` a boss, `N_` a person, `P_` the party, `F_` a thing, `W_` a weapon. The game's object table
  (`00objentry.bin`) gives each object its id, kind (4 an enemy, 3 a boss, 0x0c a large boss, 0x15 a large enemy),
  model and motion names, weight and shadow, as OpenKH's documentation lays it out.
- **The battle tables** (`00battle.bin`, a BAR of tables; layouts as OpenKH's documentation gives them, sizes and
  counts checked against the player's copy): `enmp`, 229 enemies of 92 bytes (id, level, 32 health values, a damage
  cap and a minimum, seven weaknesses in percent: physical, fire, blizzard, thunder, dark, light, general; the
  experience multiplier, the prize table and a bonus level); `atkp`, 2713 attacks of 48 bytes (power, element, the
  reaction caused, knockback, the hit's sound, the interval between hits, ...), named by the motions' hit events;
  `lvpm`, the multipliers by level; `przt`, 184 drop tables of 24 bytes. An object's script picks its `enmp` entry.
- **A script** (BAR type 3): a name (16 bytes), three sizes in bytes (+0x10 its work area, shared by the object's
  threads; +0x14 its frame area; +0x18 its value stack), then its triggers `{s32 key, s32 entry}` until (0, 0). Code
  is 16-bit words counted from +0x10 (an entry is such a word's number). A word: its operation in bits 0-3, a
  sub-kind in bits 4-5, an argument in bits 6-15.

  | Op | What it does (FUN_14041b400) |
  | --- | --- |
  | 0 | Push: sub 0 a 32-bit integer, 1 a float (the next two words); 2 the address of, 3 the value at, a base + the next word (the argument the base: 0 the frame, 1 the work area, 2 the address in the frame's first word, 3 the script's own words) |
  | 1 | Pop into a base + the next word |
  | 2 | Copy the next word's bytes from a popped address to a base + the word after |
  | 3 | Push the value at a popped address + the next word |
  | 4 | Store a popped value at a popped address (an argument: copy that many bytes) |
  | 5 | One value: sub 0 on integers (to float, negate, not, = 0, abs, < 0, <= 0, != 0, >= 0, > 0), 1 on floats |
  | 6 | Two values: sub 0 integers (add, sub, mul, div, mod, and, or, xor, shift left and right, logical and, or), 1 floats (add, sub, mul, div, mod) |
  | 7 | Jump by the next word (signed, from the instruction after): always, if zero, if not zero |
  | 8 | Call by the next word; the argument the words its frame takes; 11 the same with a 32-bit distance |
  | 9 | 0 yield (the thread waits for the next tick), 1 exit, 2 return, 3 drop, 5 duplicate, 6 sin, 7 cos, 8 degrees to radians, 9 back |
  | 10 | Call into the game: the argument a table, the next word the entry |

  The PC release keeps each value on the stack as 8 bytes, the value and a tag (`@INT`, `@FLT`, `@ADR`, `@???` for
  not set), and adjusts a few constants of named scripts, by their place in the code, for its 60 frames a second.
- **Threads and triggers**: an object with a script gets a thread (FUN_1403e1240): it runs trigger 0 at once with the
  object's address, then trigger 1 as its own thread, resumed every tick (FUN_1403e1c80) until it exits; a script's
  routines can be run as child threads. The game runs other triggers at events, each with its own arguments: 6 (to
  every listening thread, FUN_1403f47b0), 10 (FUN_1403b3030), 11 (FUN_1403b5fa0), 13 and 14 (FUN_1403b7920,
  FUN_1403b79d0), 15 (FUN_1403d5500), 16 and 17 (a motion's events, FUN_14040dd70), 19 to 27; enemies' scripts
  have 0, 1, 6, 11, 13, 16 most.
- **States**: most of a script's behaviour is its states. Call 1:6 registers one in a table of up to 128 entries of
  32 bytes (FUN_1403ca0e0): its id (an address in the script), flags (two halves), the code word where its routine
  starts, a priority and further values: the routines the machine runs for the state's events (+ 0xa + 2 n: n 0 its
  leave, 1 the ground left, 2 the ground met, 5 its name shouted -- 1:90 --, 6 its entry; FUN_1403ca1d0,
  FUN_1403ca950), 0 none. The object's state machine,
  at its + 0x390, enters a state at once (1:8) or queues it in a ring of 16 (1:9); entering one (FUN_1403cad00) leaves
  the current and runs the state's routine as a child thread of the object's script (FUN_1403e1970). No jump or call
  of the script leads to those routines: a reading of the code must start from all of them too
  (`tools/research/kh2_ai.py` does; until 2026-11-11 it walked the routine and the entry's only, and the calls of the
  others went uncounted: 0:60 in the Rapid Thruster's and the Armored Knight's, 1:167 in the Dancer's). A state's id is the address of a name in the script's code, and states are found by name
  (FUN_1403ca700), so the game asks for them by name as well: `dead` at the defeat, `leave`, a hit's reaction
  state (docs/KH2_ENEMIES.md, "States"); a hit also runs trigger 19 with the attack and the attacker.
- **Addresses**: the scripts' addresses are 32-bit, turned into the game's pointers by FUN_1404ad270 (as on the PS2,
  where they were the machine's own). A script's work area holds at + 8 its AI handle, whose + 4 is its object: most
  of the object's calls take that handle.
- **The game's calls**: tables of 16-byte entries `{function, u16 its arguments, 0x40000000 when it gives back a
  value}` from a list of eleven at 0x140753490 (two filled in by the game: 9 by FUN_14026ace0); 105, 368, 98, 59, 35,
  72, 37, 9, 41 and 60 entries. The arguments are popped (in order), the value pushed. Of KH2's 920 scripts (the
  six packages' `obj/*.mdlx`, each name once), states walked, the enemies' (142) make 297 different calls, the
  bosses' (96) 393, the two together 423, all 715. (A first count, from the triggers alone, gave 191, 263 and 570:
  it missed the state routines.) Some read so far: 0:3 the tick's length,
  0:16 / 0:17 / 0:18 random numbers (below n, times n, between two), 0:47 memory of n bytes, 0:6 a vector's length,
  0:21 the turn between two ways on the ground; 1:8, 1:9 and 1:10 the object's state machine (a state set at once,
  one queued, 16 at most, whether one is pending).

## Dream Drop Distance's rooms

Not the game's: KINGDOM HEARTS Dream Drop Distance's rooms, in the player's KINGDOM HEARTS HD 2.8 Final Chapter
Prologue, as `assets/src/ddd_map.cpp` reads them for the studio (docs/STUDIO.md, "Rooms from the collections"). Read
from the player's files; the header of a PMO as Birth by Sleep's public notes give it, the rest our own reading.

- **Where**: `map/<w>/<w>_<nn>/bin/` in kh3d_first or kh3d_third (`Image/dt`): `<w>_<nn>.pmp` the room, `.pvd`,
  `.mss`, `<w>_<nn>a.bcd` its floors and walls, `_<k>.mcv`, `.txa`. Its textures by name, `<name>.ctt` beside it;
  their HD pictures (`.dds`) the `.ctt`'s remastered asset in kh3d_third, the `.pmp`'s own in kh3d_first. Each
  world's `_60` to `_62` maps hold no `.bcd`: the stages the player falls through (Dive).
- **PMP**: "PMP\0"; its objects (u16 at +0x10), 0x30 bytes each from +0x20: position, rotation (radians, about x then
  y then z), scale (f32 x3 each), its PMO's offset (u32, 0 none); its textures (u16 at +0x1a, listed at +0x1c, 0x20
  bytes each, the name at +4).
- **PMO** (version 4): "PMO\0", its textures (u8 at +8) listed from +0xa0 as the PMP's, its section's offset at
  +0x10 (else at +0x1c, a model of see-through parts only; with +0x10 set, +0x1c points within the vertices).
- **A section**: two groups of records, pairs of u32 (the first group's, then the second's): the records' offset at
  +0 / +4, their vertex count at +8 / +0xc, their count at +0x10 / +0x14; then the vertices' offset at +0x18 and their
  bytes at +0x1c, the first group's vertices then the second's (offsets from the PMO). A record, 24 bytes: u16 vertex
  count, u8 texture (in the PMO's list), u8 vertex size (20), u32 flags (the primitive in the top four bits: 3
  triangles, 4 a strip stitched by degenerate triangles), u16 at +0xa its drawing (0x20 blended, 0x40 added, 0x60
  taken away), its colour at +0xc. A vertex: u16 u, v (0x800 is 1; v from the picture's foot, as the 3DS's textures
  run, where glTF's runs from its top: 1 - v written; Birth by Sleep's version 3 counts from the top), its colour
  (R G B A: red, green and blue 0x80 is 1 and brighter above it, as the PSP's -- many rooms never pass 0x80, the sunny
  ones do; the alpha's 1 is 0xff), position f32 x3 (32768 is 1). Read this way, every section of the rooms read holds
  its records' vertices exactly.
- **BCD** ("@bcd", version 0x0a): its parts (u32 at +8, their offset at +0xc), 0x30 bytes each: a box (min, max),
  u16 vertex and face counts at +0x18 / +0x1a, the vertices' and faces' offsets at +0x1c / +0x20 (from the file),
  then a tree the game's look-ups use (16-byte nodes: a split, its axis, two offsets) and its u16 face lists. A
  vertex: f32 x4 (w 1). A face, 48 bytes: its plane (normal, distance), its corners (i16 x4, the fourth -1 for a
  triangle), then what it is (u32 at +0x20 1 on floors; the low four bits of +0x24, 1 a floor, 2 a wall). Made into a
  room's collision, a floor's open edge -- one no other floor shares, a step of 0.3 m past it finding no floor at any
  height -- gets a wall from 1 m under it to 3 m above: where the game goes on into the next room by an exit of its
  own (not Days's), or the floor just ends, a character walked off and fell out of the room (eh_01 and Birth by
  Sleep's di01 walled so, a ledge over a lower floor left open).
- **TXA** (a room's textures shown frame by frame): "TXA\0", u16 its version (2), u16 its entries' count, the
  entries from +0x10, 0x38 bytes each: its name (16 bytes), the texture it shows on (16), 8 bytes, u16 the sheet's
  width and height and a frame's (the original's pixels: a texture is one frame, the sheet holds them all), u32 its
  animations' count (1 in all read) and the first's offset. An animation: its name (16 bytes), s16 where it plays
  again from, back from its end (minus its frame count, its start, in all read), u16 its frames' count, u32 their
  offset; a frame, 12 bytes: u16 x, y in the sheet, u16 its shortest and longest length (0: the shortest; taken as
  60ths of a second, a random one at its middle; 0 long, left out), 4 bytes (one set on a thunder's flash: its sound,
  not read). Then the sheets' own pixels. The remaster's HD sheets are the `.txa`'s assets, each named as its texture
  with one character more or less (`fa03_01a`, `di_05_thu1` for `di_05_thu1a`, `tw04_fir01_`), at their own scale
  (rg_08's twice the original, its texture four times). Read on the five rooms of the eight taken out that have one
  (di_05, fa_03, nd_03, rg_08, tm_04); a texture the room's model has not (tm_04's, fa_03's `g_` ones) is left out.
- **Units**: metres, as Days's: the stairs rise 0.17 to 0.25 (eh_01, nd_02); the floors and walls lie in the model's
  space (eh_01: 47,075 of its 48,852 vertices inside the BCD's box).
- **Skies**: an object with bit 0 of its byte at +0x2c set is drawn around the camera: a sphere of a metre or two
  about the origin (di_01's `lp_sky2`, nd_02's `sora01`, di_05's sky, sea and black; Birth by Sleep's the same:
  vs02's `lp_he01_11`, dp01's `sora02`). One whose textures are named a sky (`tm01_sky01`, `pi_sky_c`) or a far
  backdrop (`tm01_fore01`: "fore" and a digit) is one too: tm_01's dome of 200 metres and its backdrops, cylinders of
  120 and 135 about the room's middle, have no bit.

## Birth by Sleep's rooms

Not the game's: KINGDOM HEARTS Birth by Sleep FINAL MIX's rooms, in the player's KINGDOM HEARTS HD 1.5+2.5 ReMIX, as
`assets/src/ddd_map.cpp` reads them for the studio: its engine is Dream Drop Distance's (above), its models of an
older version. Read from the player's files.

- **Where**: `arc/map/<w><nn>.arc` in bbs_first to bbs_fourth (`Image/dt`; 202 rooms in 16 worlds, among them `jb`'s
  eight, a world never finished -- The Jungle Book's, few of its pictures). The HD pictures are the archive's own
  remastered assets, `<...>_arc<n>.dds` the PMP's n-th texture (di03: its 61 textures' shapes those of its 61
  pictures).
- **The archive** ("ARC\0"): u16 its version (1), u16 its members' count at +6; from +0x10 a member's 0x20 bytes:
  u32, u32 its offset, u32 its size, u32, its name (16 bytes). A room's members: `<w>_<nn>.pmp`, `.pvd`, `.mss`,
  `<w>_<nn>a.bcd`, and some a `.env`, a `.tm2` and an `.nmd`.
- **PMP**: as Dream Drop Distance's; its textures are TIM2 pictures within it.
- **PMO** (version 3, the byte at +6): its textures as version 4's; its scale (f32 at +0x18), its first pass at
  +0x10 and its second (drawn see-through) at +0x1c, each a run of meshes: a mesh's header -- u16 its vertex count (0
  ends the run), u8 its texture, u8 its vertex's size, u32 its vertex form (the PSP's own: texture coordinates in bits
  0-1, colour 2-4, normal 5-6, position 7-8, weights 9-10 and their count less one in 14-16; with bit 24 one colour
  for the whole mesh after the header; the primitive in the top four bits, 3 triangles, 4 strips), u8, u8 its strips'
  count, u16 its drawing (as version 4's) -- then that colour (R G B A as version 4's), each strip's length (u16),
  and from the next 4 bytes its vertices; the next mesh from the next 4 bytes after them. A vertex holds its parts in
  the PSP's order (weights, texture coordinates, colour, normal, position), each on a multiple of its own size and the
  vertex on its widest: 8-bit values 1 at 128, 16-bit at 32768 (positions signed), floats as they are, times the
  model's scale. Read this way the forms of di03's 212 meshes (8-bit or float coordinates, colours 8888 or the
  mesh's, float positions) each give the size their header says.
- **PMO's textures**: after a texture's name, two f32 at +0x10 / +0x14 of its 0x20 bytes, how far its texture
  coordinates move each frame (version 4's v turned with its v above; di01: the sea's foam `lplm06009a` 0 / 0.002,
  `lp_di1mt05` 0.001 / 0.001, the clouds `lp_sky2` 0.0002 / 0); the room's material scrolls by them each 60th of a
  second (not compared with the game's speed). Nothing else in a room moves: no member of its archive holds an animation, and none of di01's 96 objects
  has a mesh with weights.
- **BCD** (version 2): as version 0x0a, a part 0x40 bytes, its counts at +0x24 / +0x26 and its vertices' and faces'
  offsets at +0x28 / +0x2c (jb_20a: 2,328 vertices ending where its 2,703 faces of 48 bytes start). A face's u32 at
  +0x24 says what it is: bits 0-3 its kind (1 a floor, 2 a wall, whatever its plane), 4-7 its material (9 water), 9-13
  whom it stops -- 0x200 and 0x400 in every floor and wall of the 202 rooms that does stop the characters (0x3e00 and
  0x3600 the most common), a sea's surface 0x2000 alone (di01-03's at y -0.96, 30 faces each, over a sea floor down to
  -2.8 with no wall round it). Read so: a face with bits 9-13 but neither 0x200 nor 0x400 is left out, and under a
  water's surface (material 9, a floor, so left out) walls stand where the floors go deeper than 0.6 m below it, from
  1 m under that depth to 3 m above, along the line each floor triangle crosses it (within 5 m of the surface's
  faces), and the floors wholly deeper are left out: the game keeps its characters out of deep water and Days has no
  swimming (and the studio places a room by its lowest main floor: di01's sea floor would have been it). Faces with none of bits 9-13
  (14,046 floors marked 0x2xxxx) are kept, their use not read.
- **Units**: metres, as Dream Drop Distance's.

## KINGDOM HEARTS FINAL MIX's rooms

Not the game's: KINGDOM HEARTS FINAL MIX's rooms, in the player's KINGDOM HEARTS HD 1.5+2.5 ReMIX (kh1_first to
kh1_third), as `assets/src/kh1_map.cpp` reads them for the studio. No public documentation of them was found: all of it
our own reading of the player's files. The room's model is the remaster's own (its `.mvbl` asset), not the PS2's.

- **Where**: `<w>00_<nn>.bin` and `.img` (`<w>.wdt` the world's). The `.bin`: u32 entry count, then from +0x10 each
  entry's offset and size. In the rooms read its first entry is the floors and walls, its second the PS2's room model
  (the remaster's `.mvbl` asset in its place, named by its offset), its third and fourth skies (`.gvbl` assets).
- **The .img**: its palettes from +0x100, its texture pages from the u32 at +0x18 (their bytes at +0x1c), 64 KB each.
  Its HD pictures are named `<that + page x 0x10000 + n>` in hexadecimal (`-f900.dds`, `-1f903.dds`), n a texture's
  place among its page's, the pages counted as the remaster numbers them: the plain ones from the lowest address,
  sixteen at most (0x2600 to 0x3500), then those kept in the picture buffer's spare bits (PSMT8H at 0x0, 0x400...). A
  plain page past the sixteen (dc00_01's 0x3600) has the one HD picture without a number, `-_NoName.dds`. Checked on
  22 rooms of the 15 worlds.
- **The .mvbl**: u32 0x9696, its mesh table's length and its textures' count; the textures from +0x10, 16 bytes each
  (the PS2's TEX0 and CLAMP words: the page in TEX0's bits 0-13, its kind in bits 20-25; CLAMP 3 repeats); each mesh's
  box (0x80 bytes); the marks 0x11111111 to 0x44444444; the mesh table (16 bytes a mesh: u32 0x30000000, its offset).
  A mesh: u32 0x01234567, u32 1, the vertex count at +0x14, its texture's 16 bytes at +0x20, then 32-byte vertices:
  position f32 x3, colour (0x80 is 1), u, v f32 over its own texture, u32 0x1000 where a strip starts, else a
  triangle ends there (2 on the strip's odd ones); that word's bits 16-31 are the vertex's texture scroll (below).
- **Alpha test** (`sub_14018E540`, the room's GS state; `sub_140385A70` turns a GS TEST into Direct3D's, table
  `xmmword_140400760`, GEQUAL made GREATER at the reference less one): TEST_2 0x5000d, alpha greater than 0, to start
  with; `sub_140182250` sets 0x5010d before the opaque strips (a reference n made 2n - 1 of 255: a texel of alpha 31 or
  less is cut, every other drawn whole) and 0x5000d again before the blended ones (ALPHA_2 0x44, no depth written).
- **The .gvbl** (a sky): u32 0x4989, `DDDD` at +0x10, its group count at +0x14, the groups from +0x20, each after the
  one before (the last ends the file in the 44 skies of the 22 rooms read): u32 its kind (0x25c; 0x21c in Deep
  Jungle's tz00_08, laid out the same), u32 its vertex count, 8 bytes,
  u32 its picture's offset in the `.bin` (the remaster's `.dds` asset named by it), u32, u32 0 or 5 (not read), u32,
  then its vertices as an `.mvbl` mesh's. A dome or a ring of clouds about the room's middle (KH1's centimetres, 20 to
  1,300 metres across), a cap, a moon; their vertices' alpha fades the clouds at the horizon. Drawn around the camera,
  blended, in the file's order (the third entry's first).
- **Floors and walls** (the `.bin`'s first entry): u32 0x48, then eight sections' offsets and lengths, each after the
  last; the second its vertices (f32 x3), the fourth its faces, 20 bytes each: corners (i16 x4, the fourth -1 for a
  triangle), u32 its normal's place in a table of its own, f32 its plane's distance, u32 what it is. Each face's plane
  agrees with its corners (95 to 100% of the faces of the 22 rooms; the others thin or flat).
- **The collision** as KH1 reads it (verified in the PC exe, `sub_140190BF0`; `kh1::read_collision_set`): the header's
  0x48 bytes are nine (offset, size) pairs. 0: the grid (48 bytes: +0 x's origin, +8 its step, +12 its cells (i32);
  +32, +40, +44 z's; +16 to +28 y's, not read). 1: vertices (12 bytes). 2: normals (8 bytes: i16 x3 x 2^-13, then 2
  bytes; `sub_1401907F0`). 3: faces (20 bytes: corners i16 x4, +8 u16 its normal, +10 event trigger, +11 group, +12 f32
  w, the plane n.p + w = 0 (`sub_140190080`), +16 u32 flags). 4: 16 bytes, not read. 5: a u32 a cell (x cells x z
  cells, cell z + x * z cells, `sub_140190540`), the offset of its list in 7 or -1. 6: a u32 a node, its offset in 8.
  7: each cell's list, u16 count then u16 nodes. 8: each node, its box (f32 min xyz, max xyz), u16 count, u16 faces. A
  query takes the cells its box covers, their nodes in order once each (`sub_140196880`), each node the box meets, and
  its faces (all of them when the node lies within the box, else those not all past one of its sides:
  `sub_140193CD0`). In the 20 collisions of the 11 rooms read each face lies in one node, within its box, and its
  corners run against its normal (their cross product's dot with it below 0).
- **The ground's colours**: the `.bin`'s fifth entry (`sub_140180AB0`, kept at `qword_142336BF0`): sixteen of i32 r, g,
  b, a, 128 one (values to 160 seen). A collision face's flags name the one a character on it is drawn in and, its alpha,
  its shadow (bits 11 to 14, `sub_140191F40`; `kh1::read_ground_colours`, `ground_colour`; verified in the PC exe
  2026-12-19). pp00_02's main deck is (86, 82, 81, 40).
- **The camera's collision**: the `.bin`'s tenth entry, when it has ten and the tenth is not empty (`sub_140180AB0`:
  `qword_142336BB8`, `sub_140191AE0`), a collision as above, much smaller (aw00_01's 142 faces, its room's 2412; al00_01
  3511 to 6780). Its flags are 0 or 0x10000 in Wonderland's. pp00_01 has an empty tenth entry, pp00_02 nine entries.
- **Units and axes**: centimetres (stairs rise 20), y down: turned upright as (x, -y, -z).
- **A mesh's box** (verified in the PC exe, `sub_14019BB80`): two 4x4 float matrices whose w column carries data: +12
  non-zero for a mesh the loader takes, +28/+44/+60 a pivot (copied to the mesh's second record), +76 the mesh's draw
  group (the mesh draws while bit `1 << group` is set in the area's group mask, `sub_14019B4F0`), +92 1.0.
- **The .img's settings block** (at the .img + u32 at +8; `sub_1401810D0` -> `sub_140180D10`): fog min and max bytes
  at +33/+34, its colour +35..+37, the sky's turn a frame f32 +52, fog near +56 and far +60 (f32), then 16 texture
  scrolls (u, v) from +64 as f32 x 1/16384 (`sub_14018CC10` accumulates them, wrapped past 1). A vertex's scroll k
  (its end word's bits 16-31) takes scroll k - 1, 0 none (the remaster's room shader, 0x1403b7370). al00_07's one
  animation record (0x810 bytes: a 32 by 64 picture crossfaded) is used only by groups Days's room leaves out.
- **The .wdt** (the world's areas; `sub_14017D580`): at the u32 at +16 a table whose first two i32 are the area records'
  offset (from the table) and length; 64 bytes a record: +0 its room (`<w>00_<room + 1>`), +4 its draw groups at load
  (`sub_14017E040`), +16 flags, +8 (+40 in world 3 late in the story) a value kept in `qword_14232D518`, not read.
- **The area's script** `<w><area + 1>.ard` (`sub_14017DDB0`): 4-byte words, the opcode in the top byte, a signed
  24-bit operand below (`sub_1401A2320`); 9 pushes the operand, 24 calls syscall <operand> (`sub_1401B3530`'s table):
  62/63 a draw group on/off, 543/542 one faded in/out (group, frames), 132/133 a collision group (a face's byte +11)
  on/off, 507/508 the second sky (KH2_MAPS.md, "Skies"). Its blocks set a room's pieces by story flags (`30 <flag>` pushes one). Groups 1-99 of event faces follow
  the area (`sub_140191040`). A second script machine (functions table 0x1405752d0, 16/17 the draw groups) sets others:
  the court's (aw00_03) walls and hedges are in no block of its .ard; its bytecode is not read yet.
- **The area's objects** (the same `.ard`; `sub_140288030` reads it, `sub_140290D60` spawns an actor). Its root: u32
  count, then entries (offset, size) from +4 in 12-byte rows (a container; each entry likewise). Entry 0 the kinds, each
  a container whose first part starts `MOBJ` for a modelled object (+32 u32 its model's offset from there), part 1 its
  motions, part 2 its collision (`CLS`), part 3 its own effects, a `.dpx` (al01's pot: three elements, its HD pages
  named by the offset in the `.ard`; the HD tool's `KH1_OBJECT_EFFECTS`); entry 6
  the programs, part 0 of each a u32 count and 0x78-byte actors: +0 id (its byte 2: 4 an object, 9 one that breaks), +28 place f32 x3,
  +40 y turn (characters'), +44 scale f32 x3, +56 turn f32 x3 (radians), +84 i8 its role (8 a chest), +86 u8 its kind,
  +96/+100 its script's entries, +104 its name (16 bytes). As the area loads, `sub_1402888B0` spawns each actor
  whose +4 bit 1 (2) is clear, and one with bit 16 (0x10000) only while `sub_1402A96A0` (a state by actor id) is not
  1; the rest are spawned by scripts (syscall 183 the id on its stack, 437 a set, `sub_1401AAB40`, `sub_1401AF080`)
  or by the program's ZN part. ZN (the program's part 2, `sub_1402A9C40`): spawn zones, 48-byte records; each frame
  `sub_1402AACD0` spawns the actors whose +88 names a zone the player is in (enemies). Program part 1 is empty in aw01's,
  aw04's and nm03's program 0. +4 bit 8 clear sets the spawned object's flags 3; bits 3-4 its +221 bits 8-9.
- **Pieces** (`.mfa`, the same `.ard`): an actor whose id's byte 2 is 5 is a piece of furniture (aw02's table and chair,
  aw03's bed and table); its kind (+86) is the index of an item in the objects' root entry 1, a container. Its part 0
  is a small `.bin` (as a room's: a count, then offsets) whose entry 1 is a `.gvbl` model (as a sky's) in KH1's world
  (y down) at the piece's own origin; posed by the actor's scale, turn and place alone (read from the files and checked
  in renders against Days's furniture, not in the exe). Its remastered model is `-<the .gvbl's offset in the .ard,
  hex>.gvbl`, pictures `-<n>.dds`, in the area's HD folder.
- **An object's motion** (MMTN, an object kind's second part; `kh1::read_object_motion`, `kh1::object_joints`;
  verified in the KH1 PC exe). `sub_1401D6230`: +0x30 the motion table's offset, then i32 offsets from it (-1 none,
  0 the end). A motion: +4 its frames, +8 f32 60, +0x10 twelve u32 offsets from the motion: joints, their flags, channels,
  helper channels, keys, helper nodes, constants (counts before offsets where they have one). A channel 6 bytes (u16
  joint or helper, byte its value 1-3 size / 4-6 turn / 7-9 place with modes before its first key in bits 4-5 and
  after its last in 6-7: 0 held, 1 on along the end's slope, 2 repeated, byte its keys, u16 its first); a key 16
  bytes (u32 time in 1/256 frame in the high 24 bits and kind 0 held / 1 straight / 2 Hermite, f32 value, tangents in
  and out per 1/256 frame: `sub_14038F820`); a helper 40 bytes (scale, i32 parent, turn, place); a constant 8 (u16
  joint, u16 value, f32). `sub_14038F550` sets the rest and then the constants as the motion starts, and builds a
  0x2000000 joint's local turn once there. `sub_140391C70` then, each frame, sets the channels and the helpers, the
  first helper the actor's frame. `sub_1403900B0` builds each joint: under its parent's unsized turn (0x1000000:
  under the root's), its size the parent's times its own, its place from the parent's matrix. Flags & 3 == 2 take the
  turn of helper ((f & 0x7fc) | (f >> 16 & 0x800)) >> 2, minus 1; a nonzero ((f & 0xff800) | (f >> 8 & 0x100000)) >> 11
  takes that helper's place. 0x4000000 joints are skipped (their last matrix kept); 0x200000/0x400000 (IK), 0x800000
  and & 3 == 1 or 3 (aimed) are not read here.
- **An object's model** (at the MOBJ's model offset): +0 u32 the joint count, joints from +0x40 (48 bytes: scale,
  turn, place f32 x3 each with a w, the parent's index in the place's w, 0x3ff none; a parent before its child). A
  joint's matrix T x Rz x Ry x Rx x S under its parent's; the model stands y up: KH1's world takes it turned half about
  x (the tea party's seven chairs face their table so). An object's world is the actor's T x Rz x Ry x Rx x S, then
  that turn, then its joint's (`sub_1401D7FB0`, `sub_140107870`).
- **A model file** (`.mdls`, KH1's characters' and the Doorknob's, `xa_aw_1090.mdls` in kh1_fourth; read from that
  file, 2026-12-15): a container as an `.ard`'s of eight parts, part 0 an MOBJ as an object kind's (+0x20 its model,
  0x40: its `.cvbl` is `-c0`; +0x10 a picture block, its four pictures `-3b680` to `-47680` the model's own again;
  +0x28 a second model, `-30610.cvbl`, not read), part 4 a 0x80-byte `CLS` block, the rest empty. Its motions are a
  `.mset` of the same name: a container whose entry 0 is an MMTN as a kind's, entry 1 a u32 a joint (0 or 0xfff),
  entry 2 ten u32 (0x80). Its `-2c0.dds` is a strip of eye frames (face patches), how chosen not read.
- **The .cvbl** (the remaster's model of an object, named by its model offset; `sub_1401DC7F0` -> `sub_1401DEBE0`): u32
  0x4126, +4 the mesh count, +8 flags (bit 16: the low 16 bits a texture count, 32 bytes each from +0x10; 0 in all 464
  of kh1_second and kh1_third), 16-byte mesh records after the textures: +0 its blending (as the strips' ABE), +2 its
  kind (8 one joint a vertex, 9 up to six weighted, 10 not met), +4 its texture, +12 its data's offset. The data: 16
  bytes, then chunks (u32 type, u32 size): 0x11 a joint's matrix into a slot (+8 the joint, +12 the slot), 0x8000 the
  end, any other a strip (+8 its vertex count, +16 its PRIM, vertices from +32). Kind 8's vertices 48 bytes: +12 u16
  its slot, +14 u16 0x1000 a strip's start (1, 2 the windings), +16/+20 u, v, +32 the place; kind 9's 80: +12 u16 its
  count, +14 the same word, +16/+20 u, v, +24 six slot bytes, +32 the place, +48 six f32 weights. Every object of the
  areas read is kind 8, its PRIM 0x3c or 0x7c (ABE). Its pictures `-<model offset + 0x100 + texture>.dds`
  (`sub_1401DC100`). Drawn with TEST_1 0x5800b | AREF << 4 (`sub_1401D67F0`, AREF the descriptor's +60 from the
  object's +35, its source not found): alpha 0 cut at least.

## Re:Chain of Memories' rooms

Not the game's: KINGDOM HEARTS Re:Chain of Memories' rooms, in the player's KINGDOM HEARTS HD 1.5+2.5 ReMIX (the
`Recom` package), as `assets/src/recom_map.cpp` reads them for the studio. No public documentation of them was found:
all of it our own reading of the player's files.

- **Where**: `MAP<mm>/<nnnn>/MP<mm><nnnn>.AZF` (the room), `.VTM` and `.RTM` (its pictures; the remaster's HD ones are
  the `.RTM`'s, `<name>_tm2.dds`), `.mcd` (its floors and walls, below), `.ALF`, `.AFF`. 627
  rooms in 18 groups (MAP00 to MAP30).
- **.VTM, .RTM**: 32-byte entries, as many as the first one's offset says: u32 the picture's offset, its name
  (`gai_a_00.tm2`, 24 bytes), u32; each picture a TIM2. In 14 of the 627 rooms (MP020201, MP040401, MP300001...) the
  name comes first: its 16 bytes (`al01_zka08.tm2`), the offset at +0x10, two words 0, the picture's size at +0x1c.
- **.AZF**: an offset table (its first offset its length; 0 none). Entry 0 the layout: u16 its places' count, then from
  +0x20 a place each 64 bytes: u32 the piece (an entry of the table), s16 its parent (-1 none), u16, s16 x3 its turn
  in tenths of a degree, u16, f32 x4 its move, f32 x4 its scale. The other entries pieces: u32 x8 (the fourth its
  textures' count, the fifth their names' offset, the sixth its drawing's), a ROOT bone (its matrix at +0x50), the
  textures' names (32 bytes each), then the PS2's DMA and VIF stream. Each UNPACK V4-32 holds a header qword (u16 at
  +4 its vertex count), the GIF tag, then 64 bytes a vertex: u32 what it ends (0xffff nothing: a strip starts; 0x20
  an odd triangle; 0 an even one), position f32 x3 at +0x10, colour u32 x4 at +0x20 (0x80 is 1), s, t, q f32 at
  +0x30 (t from the picture's foot as its pictures are written: glTF's v is 1 - t / q) and its texture (u32, among the
  piece's) at +0x3c. Measured on walls (faces standing up), going down the picture goes down the world in 82 to 100% of
  them read so, against 0 to 18% read with t from the top; Dream Drop Distance's v the same, 73 to 93% (median 83% over
  its 141 rooms with walls), where KH1's, KH2's and Birth by Sleep's rooms give 82 to 98% as they are.
- **.mcd** ("@MCD", version 3): u16 its pieces' count at +8, then a grid of the room (an origin and a cell size, f32 x3
  each); the pieces 0x10 past the u32 at +0x4c, 0xc0 bytes each: u32 0, u32 1, u32 its number, u32 its mesh's offset
  (from the end of the pieces), its move, turn and scale (f32 x4 each), its matrix (f32 x16, by columns: its move in
  the fourth) and that matrix's inverse. A mesh: a grid of its own (0x20 bytes), its sections' offsets (u32 x8, from
  the mesh, the first 0x40): its cells (u16 first face, count), its planes (f32 x4: normal, distance; a floor's normal
  -y), its vertices (f32 x4), two empty in the rooms read, its faces, 24 bytes each -- u16 0, u16 what it is (0x80),
  u16 its plane, u16 x4 its edges', u16 x4 its corners (one repeated: a triangle), u16 --, and a seventh. Every face's
  corners lie on its plane (1,369 faces of three rooms); 98% of the floors lie on the model's.
- **Units and axes**: metres (stairs rise 0.25 and 0.27), y down: turned upright as (x, -y, -z).
