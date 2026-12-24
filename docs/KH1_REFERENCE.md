# KINGDOM HEARTS FINAL MIX (PC) reference

What is known of the KH1 PC executable (`KINGDOM HEARTS FINAL MIX.exe` of the 1.5+2.5 ReMIX, image base
0x140000000, little-endian), from its IDA database through the `ida-pro-mcp` tools. Every function looked at for the
port is listed here, with what it does and the page that has the details, so no one decompiles it again. The formats
themselves are in docs/FORMATS.md ("KINGDOM HEARTS FINAL MIX's rooms") and their use in docs/KH2_MAPS.md
("KINGDOM HEARTS FINAL MIX's rooms", "KH1 objects", "KH1 effects").

Add to this page whatever a session finds in that database, even what turned out not to matter (a function that does
not do what was hoped is worth a line too). Mark what was verified in the code and what is assumed. Names are IDA's
(`sub_<address>`); the database has no symbols. Don't change the database (renames, comments, types) unless asked.

KH2's PC executable has the same image base: a `sub_14...` in a KH2 section of another page is KH2's, not this.

## Rooms (.bin, .img)

| Function | What it does | Details |
| --- | --- | --- |
| `sub_14019BB80` | A mesh's box in the room's `.mvbl`: two 4x4 matrices with data in their w column; the pages' HD pictures at 0x3600 + 0x100 k | FORMATS.md, "A mesh's box"; `kh1_map.cpp` |
| `sub_14019B4F0` | A mesh draws while bit `1 << group` (box +76) is set in the area's group mask; it culls each mesh's box against the view and lists its opaque and blended strips | FORMATS.md |
| `sub_14019BE70` | Groups fading in or out (32 timers at `dword_142356370`): their meshes drawn again at the fade's alpha; one faded in is added to the mask. No shadow pass redraws the room | |
| `sub_140198450`, `sub_14010D850` | The `.img`'s sixteen pages' HD pictures (at 0x2600 + 0x100 k) | `kh1_map.cpp` |
| `sub_140198B60` | The blended pass's slots (a mesh's words 2-3) | `kh1_map.cpp` |
| `sub_1401810D0` -> `sub_140180D10` | The `.img`'s settings block (u32 at +8): fog bytes, scroll speeds (x 1/16384) | FORMATS.md, "The .img's settings block"; `kh1_map.h` |
| `sub_14018CC10` | Fog's a and b from near, far, min and max | KH2_MAPS.md, "Fog" |
| `sub_1402A0760` | Fog F = a / w + b, 255 at near | KH2_MAPS.md; `g3d_polygon.hlsli` |
| `sub_14018E540` | The room's GS state, both contexts: ZBUF 0x1000070 (`sub_140386960`: ZMSK clear), TEST_1 0x30000, TEST_2 0x5000d (alpha GREATER 0, depth GEQUAL). Only the starting state: `sub_140182250` queues others before each list (corrected 2026-12-18; read before as depth written for blended strips too) | FORMATS.md, "Alpha test"; RENDERING.md |
| `sub_140385A70` | Turns a GS TEST into a Direct3D alpha test | FORMATS.md, "Alpha test" |
| `sub_14019D080` | Queues a `.gvbl` draw (`sub_14019E020`) in a slot of `unk_1423598F0` (its model by `sub_14019D5F0`; marker 0x41260005, so never culled) for `sub_140182090`: a piece's cast shadow (`sub_1402BE180`), not the piece | KH2_MAPS.md, "Pieces" |
| `sub_1402A1A30` -> `sub_140181E70` -> `sub_14019CE10` | A piece's draw: its model (the `.bin`'s entry at +24) if its box is in view, at 40000 after the state `unk_1404DD0A0` (tag `unk_1404DD0C0`, set by `sub_140002820`: TEST_2 0x507fd), or at 50010 while its alpha is under 1; in a slot of `unk_1423564F0` | KH2_MAPS.md, "Pieces" |
| `sub_140181DB0` -> `sub_14019CF20` | Sets up 64 slots of each kind, their first word from `dword_1403E3390` (0x41260000 + mode): 1 for `unk_1423564F0`, 5 for `unk_1423598F0` | |
| `sub_14019E020` | Draws a slot's groups. Marker 0x41260001: a group whose word has bit 31 (any vertex's `ends` bit 0 or 1) is culled (mode 2, then back to 1), the others both sides; 4 and 5: both sides | KH2_MAPS.md, "Pieces" |
| `sub_1402BD6F0` -> `sub_1402BDA80` -> `sub_1402BE180` | A piece's or object's shadows cast on the ground from the room's lights (within 300 of it), at 60000 and up (read for the order, not the shadows) | |
| `sub_140230560` | A model draw setting each mesh's cull mode from its record's word +16, then 1; reached through a table (`0x1404b44b0`), what it draws not found | |
| `sub_14019F110` | The texture upload (does not read a strip's clamp mode) | `kh2_map/kh1_room.cpp` |
| `sub_140180AB0` | A room's load: the `.bin`'s entry 0 the collision (`sub_140190BF0`), 1 the model, 2 and 3 skies, 5 to 8 kept, 9 (when ten entries and not empty) the camera's collision (`qword_142336BB8`, `sub_140191AE0`) (verified 2026-12-15) | FORMATS.md, "The camera's collision" |
| `sub_14017D950` | Sets the world (`dword_14233FE84`), room (`dword_14233FE8C`) and a third number (`dword_14233FE90`) | |
| `sub_14017D1E0` | A world's two-letter prefix from `off_1404DCCA0`: 0 dh, 1 di, 2 dc, 3 tw, 4 aw, 5 tz, 6 po, 7 xx, 8 al, 9 lm, 10 nm, 11 he, 12 pi, 13 pp, 14 xx, 15 pc, 16 ew | |
| `sub_14017D580` | Sets the area's groups (the `.wdt` area record +4) and the skies' 0x20 | FORMATS.md; KH2_MAPS.md |
| `sub_140180AB0` -> `sub_14019D360` | Loads the skies (the `.bin`'s entries 2 and 3, `.gvbl`) | KH2_MAPS.md, "Skies"; `kh1_map.h` |
| `sub_140182190` | Places the skies at the eye's x and z, y 0 | KH2_MAPS.md, "Skies" |
| `sub_1400D2830` | A frame's room drawing: calls `sub_140182190`, then `sub_140182350`, while `dword_14233FE08` has bits 1, 2 and 8 | |
| `sub_140182350` | Queues the skies at priority 10010: their state (the block before tag `unk_1404DD100`: ALPHA_2 0x44, TEST_2 0x31001, depth ALWAYS, none written), sky 1 (`sub_14019D210(0, ...)`), then sky 2 while `dword_14233FE08` has 0x20 | KH2_MAPS.md, "Skies" |
| `sub_14028A900` (from `sub_1401CB730`) | Puts a draw in the queue by priority, equal ones in the order queued | |
| `sub_14017D580`, `sub_14017D520`, `sub_14017D510` | 0x20 (sky 2) set on an area's load; set; cleared | KH2_MAPS.md, "Skies" |
| `sub_1401B0840`, `sub_1401B0860` | Script syscalls 507 and 508: sky 2 on, off | FORMATS.md |
| `sub_1401AEB70`, `sub_1401AEB90` | Script syscalls 398 and 399: all the room's drawing on, off (`sub_140182170`, `sub_140182150`) | |
| `sub_140385A70`, `sub_140385CD0`, `sub_140199FE0`, `sub_14019D320`, `sub_14019D780` | Looked at for the skies: the first turns a GS TEST into D3D state; the others nothing the port needs | |
| `sub_14018D1F0` | Turns the second sky about y by the settings block's +52 a 60th of a second | KH2_MAPS.md, "Skies" |
| `sub_14019F4E0` | Rotate then translate (the sky's matrix) | KH2_MAPS.md, "Skies" |

## Collision (the .bin's first and tenth entries)

| Function | What it does | Details |
| --- | --- | --- |
| `sub_140191040` | Event faces (+10): those of groups 1-99 of another area are off | FORMATS.md; KH2_MAPS.md, "Collision" |
| `sub_140194720` | Gathers the faces in a box for a query mode, by two tables of filters (`0x1404E3360` faces partly in the box, `0x1404E3300` wholly in); skips faces with bit 0 | KH2_MAPS.md, "Collision" |
| `sub_140195180` | The body's sweep (mode 4: walls stop at all but types 0, 2-7, 9, 10, 12, 13; mode 8 grounds: all but 5, 7, 9; its face test `sub_140192B80` for kind 64, else `sub_140192BC0`, bodies not read). The sphere is pushed out along each face's normal, never straight up. On the ground (flag 1 clear) the feet go to the ground found under them when it is within half the block's height (+0x24) of the step's start, else flag 1 (in the air) is set; in the air the body lands only once its feet reach a ground's plane (the dot of feet minus the plane point with the normal `>= 0`) The sphere's centre is the place (the feet) less the block's height (+0x24) in KH1's y-down axes: 80 over Sora's feet. Walls pass: type 0 skipped (a ground alone), types 2, 3, 4, 6, 10, 12, 13 only set flags, 8 sets flag 8 and pushes, the rest (1, 5, 7, 11, 14, 15) pushed once the mode's filter passes them; faces missed go to the edge pass (`sub_14018FCA0`). No count of hits ends a step; a pass is repeated (at most 3 more) while anything pushed and the whole push stays within the radius, else the place goes back to start + move for one last pass. Objects first each pass (`sub_14018A1B0` mode 0). The ground: of the faces under the centre (bits 1-2 clear, the mode's filter), the one whose height is nearest the centre (verified 2026-12-16; centre, passes and ground) | `kh2_collision.cpp` `kh1_faces`; `kh2_body.cpp` (`reach`, no lift in the air; `kh1_player`, `Body::kh1`); `kh1_map.h` |
| `sub_14029A0B0` | Fills an object's sweep block (+0x2A0) each step: its place (+0x10, the feet), radius (+0x20) and height (+0x24) its CLS record's +0xC and +8 (the record the model's collision part, +0x134, names at +0x10) times its scale x and y (+0x40, +0x44); returns min(radius, height) x 0.7, the step. Sora (`xa_ex_0010.mdls` part 3, "CLS" 3, first record): radius 60, height 80, KH1's units (cm) (verified 2026-12-15) | KH2_MAPS.md, "The body" |
| `sub_14029B4E0`, `sub_14029AC00` | An object's move: in steps of `sub_14029A0B0`'s length, each the sweep `sub_140195180` on the block from the feet (verified 2026-12-15) | |
| `sub_140299390` | The ground under an object: a ray from half its height above its feet (+0x10) down; 1 when the ground is over half the height above the feet, 2 when over the height below (verified 2026-12-15) | |
| `sub_140288460` | An object's model loaded: types 4, 8, 9 part 3 (5, 10 part 2) is the collision (+0x134), its header's +0xC and +8 kept at +0x410 and +0x414 (`sub_140292970`) (verified 2026-12-15). Counted from 1, as here; counted from 0 a type 9's are 0 the model (+0x154), 1 the motions (+0x1D0), 2 the collision, 3 its own effects' `.dpx` (+0x68) (verified 2026-12-18) | FORMATS.md |
| `sub_140290D60` | An object made from its table record (`sub_140287B40`: 120-byte records, +0x10 height, +0x14 radius used when the model has no collision part, the height halved); the CLS height also stored at +0x2C4 (708, at 0x1402915cd: the shadow box's) (verified 2026-12-15) | |
| `sub_1401E1920` | The camera's update each frame. On reset (`dword_142537E44` & 2) `sub_1401E4820` first. The wanted eye (`v32`: the target `dword_142537E70` + the turn of `xmmword_1428672D0` (identity: only `sub_1402845B0` writes it) by two angles x (0, 0, distance)); when its distance is over the wanted one + 300, `sub_1401E4820` on it. Then (unless `dword_142867368` & 0x10) the walk: d = wanted - eye, 1000 or more: the eye there at once; 20 or more: 20 long; `sub_140196560` with radius 40 (`0x42200000`, the query's +32); stop when pushed or under 20. Then `sub_1401E7780`, and `sub_1401E4820` when no line is clear. The branch for `sub_1402FB0D0` or mode 27 uses `sub_140193790` (not read) (verified 2026-12-15) | KH2_MAPS.md, "Camera"; (`kh1_camera.cpp`, taken out 2026-12-15) |
| `sub_1401E4700` | The eye at the wanted place: the target from the player's matrix (`xmmword_142D37280` + 208) and `unk_142538070`, the eye the target + the turn by two angles of (0, 0, `dword_14253806C`) | (`kh1_camera.cpp`, taken out 2026-12-15) `pull_in` |
| `sub_1401E4820` | `sub_1401E4700`, then the line from the player's matrix x (0, the target's height, 0) to the eye: its nearest face (`sub_140193790`, else `sub_140193650`); met, the eye walks from that point toward it as `sub_1401E1920`'s walk (1000 or more: stays) (verified 2026-12-15) | (`kh1_camera.cpp`, taken out 2026-12-15) `pull_in` |
| `sub_1401E7780` | The sight: five lines from the eye (`sub_140193180`) to the head point, to it turned +-15 degrees (0.2617994: `dword_1403EA3E0`, `dword_1403EA438`) about y about the eye (`sub_140386CB0` -> `sub_1400E6C80`), and to it 50 above and under; true when any is clear (verified 2026-12-15) | (`kh1_camera.cpp`, taken out 2026-12-15) `seen` |
| `sub_140196560` | The camera's sweep: r' = radius - 0.008 (`dword_1423527D0`), p = start + move; each round the box p +- radius (40, not r'), its faces (`sub_1401949E0` with the camera's collision, else `sub_140194720` mode 7), each in turn: `sub_140190080` met, p = its foot + n x 40, else listed; then for the listed `sub_14018FCA0`, p = q + (p - q) normalized x 40; stops when nothing moved (and no object: `sub_14018A1B0` mode 1, the objects' faces: the camera meets them) or after round 4; returns rounds != 0. The pushes go onto 40, the tests within r' (verified 2026-12-15) | KH2_MAPS.md, "Camera"; `kh2_collision.cpp` `kh1_piece_faces` (the camera's too, 2026-12-16); (`kh1_camera.cpp`, taken out 2026-12-15) `push` |
| `sub_14018A1B0` | The objects' collision in a sweep: each active object (+0 bit 0 clear of its 32-byte record) whose box meets the sphere's, its faces by `sub_14018A410` with the caller's mode (0 a body, 1 the camera); the filter of the body's mode set for it (verified 2026-12-16) | `kh2_collision.cpp` `kh1_piece_faces` |
| `sub_14018A410` | An object's faces against the sphere: type 0 skipped; type 3 skipped for a body (mode 0) when its normal's y is under -0.167, taken by the camera; the mode's filter only in world 10 area 7; then the plane test (`sub_140190130`) and push, the faces missed to the edge test (`sub_14018FCA0`). No bit 3 (camera passes) test: the camera meets every object face of a type but 0 (verified 2026-12-16) | `kh2_collision.cpp` `kh1_piece_faces` |
| `sub_140190080` | Sphere against a face's plane: d = p.n + w (+12), met when 0 <= d <= r', its foot p - n d inside the face (`sub_1401902D0`): one-sided, from the front (verified 2026-12-15) | (`kh1_camera.cpp`, taken out 2026-12-15) `plane_hit` |
| `sub_1401902D0` | Inside a face: its 3 or 4 corners (`sub_140190860`, next corners `unk_1404E32E0` / `unk_1404E32F0`) made the point's; each cross of a corner and the next dotted with the last cross (the first with zero, `xmmword_1404DF9A0`) not below 0. So whichever way it winds (verified 2026-12-15) | (`kh1_camera.cpp`, taken out 2026-12-15) `inside` |
| `sub_1401907F0` | A face's normal: the normals table (i16 x 2^-13, `dword_1403E2FBC`) indexed by the face's +8 | `kh1_map.cpp` `read_collision_set` |
| `sub_1401909A0` | A face's first corner (the plane point of the line tests) | (`kh1_camera.cpp`, taken out 2026-12-15) |
| `sub_14018FCA0` | The sweep's edge test: r'^2; for each edge a to b, t = -((a - p).e / e.e) (0 when either is 0), foot a + e t, kept when within r' of p and between the ends on any axis, both ends 0.008 on (`unk_1404DF990`: f(x) > a+0.008 equal to b+0.008 > f(x)); the nearest foot (from 1e12, `dword_1403E2FC0`, the first nearest); none: the nearest corner within r' (the last nearest). No clamp of t (verified 2026-12-15) | (`kh1_camera.cpp`, taken out 2026-12-15) `edge_point` |
| `sub_140192900`, `sub_140192AC0` | Mode 7's (and mode 3's) filters: a face with bits 1-3 clear, any type (verified 2026-12-15) | KH2_MAPS.md, "Collision" |
| `sub_1401949E0` | As `sub_140194720` for the camera's own collision: every face but bit 0, no mode (verified 2026-12-15) | (`kh1_camera.cpp`, taken out 2026-12-15) `reach` |
| `sub_140196880` | The nodes of the grid's cells a box covers (`sub_140190540`), each once in first-met order (a mark at `qword_142352840` + 16n + 8) | (`kh1_camera.cpp`, taken out 2026-12-15) `reach` |
| `sub_140190540` | The cells a box covers: (int)((v - origin) / step) for x (grid +0, +8, +12) and z (+32, +40, +44), clamped; cell z + x * z cells; the last answer kept (`qword_14234E778`...) | FORMATS.md, "The collision" |
| `sub_140193CD0` | A face is listed unless all its corners are past one side of the query's box | FORMATS.md, "The collision" |
| `sub_140193180` | A line of sight: `sub_1401919D0`, objects (`sub_140188E30`), then `sub_140194380` mode 8; -1 when clear | (`kh1_camera.cpp`, taken out 2026-12-15) `blocked` |
| `sub_140194380` | Faces a line meets: the line's box, its nodes; a node met (`sub_140193290`); each face of bit 0 clear, not types 5, 7, 9, bit 0x20000 clear, facing the line, not past the box (a node within it: no test), then `sub_1401936A0`; the first met returns 1 | (`kh1_camera.cpp`, taken out 2026-12-15) `blocked` |
| `sub_140193290` | A line against a node's box (nodes of 6 faces or more; fewer: met): each side it enters by (outward normals -y +y -z +z -x +x, `xmmword_1404E33D0`), t <= 1 (no least), the point inside that side | (`kh1_camera.cpp`, taken out 2026-12-15) `meets_box` |
| `sub_1401936A0` | A line through a face: n.d < 0, t = (n.c0 - n.s) / n.d <= 1 (no least), the point inside | (`kh1_camera.cpp`, taken out 2026-12-15) |
| `sub_140193790`, `sub_140193650` | `sub_140193810` (the line's nearest face) in the camera's collision (`sub_1401919D0` then `sub_140191810`), or the room's | (`kh1_camera.cpp`, taken out 2026-12-15) `pull_in` |
| `sub_140193810` | The nearest face a line meets: faces (`sub_1401949E0`, else `sub_140194720` mode 3) through `sub_140194F50`, inside; the nearest to the start (from 1e12; the first nearest); objects too unless a3 (`sub_140188E30`) | (`kh1_camera.cpp`, taken out 2026-12-15) `nearest` |
| `sub_140194F50` | A line through a face's plane: n.d < 0, 0 <= t <= 1 | (`kh1_camera.cpp`, taken out 2026-12-15) `nearest` |
| `sub_140195040` | A line's box: the min and max of its start and end | |
| `sub_1401919D0`, `sub_140191810`, `sub_140191DD0` | Make the camera's collision (`qword_14234E6D8`...) the queries' (`dword_14234E73C` 1), unless none (`qword_142336BB8` 0) or world 15 room 12 (a3 24 or 2); and back to the room's (`qword_14234E678`...) | FORMATS.md, "The camera's collision" |
| `sub_140190BF0`, `sub_140191AE0` | Read a collision's nine sections into the room's set and the camera's (offsets made pointers by `sub_14038AD90`) | FORMATS.md, "The collision" |
| `sub_1400E63D0`, `sub_140386B60` | A 3-vector dot | |
| `sub_140386D10`, `sub_140386A10`, `sub_140386D00`, `sub_140386CD0`, `sub_140386C40`, `sub_140386C70` | Vector a - b, a + b, scale (by xmm2), scale, normalize (w 0), cross | |
| `sub_1402C9FB0` | Ledges: faces with bit 0x400 | `kh2_collision.cpp` |
| `sub_140194720`'s tables | Mode n's filters: `0x1404E3360` + 8n (face partly in the box) and `0x1404E3300` + 8n (wholly in), eleven modes; mode 0 `sub_140192A60` / `sub_140192870` | |
| `sub_140192A60`, `sub_140192870` | Mode 0's filters (the shadow's): a face with bits 1-2 and 0x100 clear, any type (verified 2026-12-15) | KH2_MAPS.md, "Shadows" |
| `sub_140181890` | A box's faces: mode 0 of the room's (`sub_140194720`) when its second argument is -1, else that object's (`sub_140189E90`) | |
| `sub_1402BD6F0` | An actor's shadows (none when its +884 & 0x300 is 0x300): one per scene light (31 at `unk_142D5B040`, 64 bytes) with flag 4: type 2 by its direction, types 3 and 5 by the line from it to the actor, only when that points down by more than 0.5 (verified 2026-12-15) | KH2_MAPS.md, "Shadows" |
| `sub_1402BD6F0` (the ground) | Before the lights, unless `sub_140292010` (then the last frame's kept): the ground line under the actor (`sub_140192C20`, from its height +708 over its feet down past them by 300); met, the point at +800 (its y the floor +804) and its owner at +716: the object whose face it met, -1 the room's. The shadow takes its faces from that owner alone (`sub_140181890`): a body on the floor shadows the room's faces, never a table over it; on the table, the table's alone (verified 2026-12-16) | KH2_MAPS.md, "Shadows" |
| `sub_140192C20`, `sub_140192C50` | A ground line (+0 start, +16 end): the room's faces of mode 3 it crosses (`sub_140193BD0`), the height nearest the start (`sub_140194190`); the objects' (`sub_140188E30`) too, the nearer of the two kept; +32 the point, +48 the face (-1 none), +52 the object (-1 the room's) (verified 2026-12-16) | |
| `sub_1402BDA80` | One shadow: within 300 of the floor (+804) under the actor, the faces in a box about it (`sub_140181890`: x and z the position plus and minus the radius +1040; y from the actor's y less h down to the floor under it plus h, h = the height +708 times the y scale +68, so receivers reach only h under that floor), then their shadow (`sub_1402BEAD0`), its texture scaled by the actor's size and height (verified 2026-12-15) | KH2_MAPS.md, "Shadows"; `character_shadow.c` `khdays_shadow_set_depth` |
| `sub_1402BEAD0` | Draws a shadow on faces: each face facing against the light (its normal by it below 0) as a fan of its corners, uv the corner through the light's matrix / size + 0.5 | KH2_MAPS.md, "Shadows" |
| `sub_14029D880` | Takes a free scene light (31 of 64 bytes from `qword_142D5B030`): +0 its type (0 free; 1 ambient, 2-4 directional, 5 a point with a reach at +12), +4 flags, +8 a key, its colour (+48) white (verified 2026-12-16) | KH2_MAPS.md, "The KH1 Doorknob" |
| `sub_14029DF20` | Clears the scene lights and adds the default: type 2, flags 7, white (verified 2026-12-16) | KH2_MAPS.md, "The KH1 Doorknob" |
| `sub_1401A86C0` | An event script command adding a directional light (type 2) under a script-chosen key, white (verified 2026-12-16): the room's lights come from its scripts | KH2_MAPS.md, "The KH1 Doorknob" |
| `sub_14029E5C0` | An actor's light each frame: its ambient (+1072) white plus every type 1 light's colour and the type 5 lights within reach (a cosine fall-off), and the mask (+1056) of the directional ones (types 2-4) lighting it; lights with flag 0x11 skipped (verified 2026-12-16) | KH2_MAPS.md, "The KH1 Doorknob" |
| `sub_14029DC30` | An actor's light matrix for its draw: the directions of the directional lights in its mask, then its ambient (verified 2026-12-16) | KH2_MAPS.md, "The KH1 Doorknob" |
| `sub_140194CB0`, `sub_140196300` | Sphere sweeps of query modes 2 and 7 (`sub_140190080`, then the edges `sub_14018FCA0`); 7 in the camera's collision when it has one | |
| `sub_140192C50` | A ground line: the faces of a mode in its box that it crosses (`sub_140193BD0`), the nearest height (`sub_140194190`); objects' too | |
| `sub_140194320` -> `sub_140189C80` | Mode 1's faces, then objects' faces with bits 1-2 clear and 0x400 (ledges on objects) | |

## Area scripts and objects (.ard)

| Function | What it does | Details |
| --- | --- | --- |
| `sub_14017DDB0` | Runs the area's script `<w><area + 1>.ard`: 4-byte words, opcode in the top byte | FORMATS.md, "The area's script" |
| `sub_14017E040` | The script machine's record (+16 flags, +8 a kept value) | FORMATS.md |
| `sub_1401A2320` | A word's signed 24-bit operand | FORMATS.md |
| `sub_1401B3530` | The syscall table (opcode 24 calls syscall <operand>; 132/133 switch collision groups) | FORMATS.md; KH2_MAPS.md |
| `sub_140288030` | Reads the `.ard`'s objects (containers; entry 0 kinds, 6 + n programs) | FORMATS.md, "The area's objects" |
| `sub_1402888B0` | Spawns as the area loads each actor whose +4 bit 1 is clear (bit 16: only while `sub_1402A96A0` is not 1) | FORMATS.md |
| `sub_140290D60` | Spawns one actor (an object when its id's byte 2 is 4; pieces, byte 2 = 5, and things that break, byte 2 = 9 with models as 4's, are read from the data) | FORMATS.md; `kh1_map.h` |
| `sub_140182110` | Called by an area's load on a part of its objects' root (`v25 + v25[1]`); not read further | - |
| `sub_1402A96A0` | A state by actor id | FORMATS.md |
| `sub_1401AAB40`, `sub_1401AF080` | Spawn actors for scripts (syscalls 183, 437) | FORMATS.md |
| `sub_1402A9C40` | The program's ZN part: spawn zones, 48-byte records | FORMATS.md |
| `sub_1402AACD0` | Each frame spawns the actors of the zone the player is in (enemies) | FORMATS.md |

aw01's program 0 (2026-12-15): 27 actors; the corridor's doors are one actor, `_door1_aw01to02` (kind 2, at 1550 0 -900,
turned 180°, spawned as the area loads). Its kind's MMTN (read from the file, not the exe): motion 0 a 2-frame still
pose, doors shut; 1 the same with three more constants, joints 2, 5, 8 turned 1.571, 1.745, 2.352 about y (open);
2 the 110-frame opening, ending there. Which one KH1's script picks is not read.

aw02's and aw03's program 0 (2026-12-15, read from the files, not the exe): the Bizarre Room's
furniture are pieces (id byte 2 = 5): aw02's item 0 (the chair, actors 27 and 28) and 3 (the table, 31 and 32),
aw03's item 0 (the lying bed), 1 (the chair), 2 (high on the east wall) and 3 (the table). The doors are objects:
`_door_aw02event` (the little door, closed), `_door_aw03event`, `o_door_aw03to01` (the miniature's door to the room).
Both programs' type-2 actor `DOOR` (place 0, size 1) is the Doorknob, whose model is `xa_aw_1090.mdls` (each area's
file list, root entries 3 to 5, names it); its script places it. aw02's script (program 0's part 3) holds camera
records, eye then target (cm, f32 x3 and a w), then 14 or 141: several look at the knob, (53.0, -120.6, 1392.9).

## Object models and motion (MOBJ, .cvbl, MMTN)

| Function | What it does | Details |
| --- | --- | --- |
| `sub_1401D7FB0`, `sub_140107870` | An object's world: the actor's matrix, the half turn about x, then its joint's | FORMATS.md, "An object's model" |
| `sub_1401DC7F0` -> `sub_1401DEBE0` | Loads the remaster's `.cvbl` (named by its model offset) | FORMATS.md, "The .cvbl" |
| `sub_1401DC100` | The `.cvbl`'s meshes and chunks | FORMATS.md; `kh1_map.cpp` |
| `sub_1401DD7F0` | Draws a `.cvbl` strip posed | `kh1_map.h` |
| `sub_1401D67F0` | An object's state by its part (record +9): opaque, TEST_1 0x5800b with AREF, depth written; blended, 0x50005 with AREF and ZMSK, no depth written | FORMATS.md |
| `sub_1401D6230` | The motion table (+0x30) | FORMATS.md, "An object's motion" |
| `sub_14038F550` | Starts a motion: the rest, then the constants | FORMATS.md |
| `sub_14038F820` | A key's value (held, straight, Hermite) | FORMATS.md |
| `sub_140391C70` | Each frame sets the channels and helpers; negates the actor matrix's rows y and z | FORMATS.md; `kh1_map.cpp` |
| `sub_1403900B0` | Builds each joint; helper turns and places (flags & 3 == 2) | FORMATS.md; KH2_MAPS.md |
| `sub_14029F0A0` | Plays an object's motion 0 from spawn, a frame each 60th of a second, looping | KH2_MAPS.md, "KH1 objects" |

## Effects (.dpx in a room's .bin)

| Function | What it does | Details |
| --- | --- | --- |
| `sub_1401E0080`, `sub_1401ECA40` | Load a room's effect file and its blocks | FORMATS.md; `kh2_effect.cpp` |
| `sub_1401E1100` | The effect places: 80-byte records from +16 | FORMATS.md; `kh1_map.cpp` |
| `sub_140192520` | Starts entry 6's places whose group is the area + 1 as an area loads | FORMATS.md; `kh1_map.h` |
| `sub_1401E0100` | Starts an effect by number; one the `.dpx` lacks starts nothing | FORMATS.md; `kh2_map/kh1_room.cpp` |
| `sub_1402AE5B0`, `sub_1402AE650` | Start an effect of a `.dpx` in a free slot of 256; the second puts it at a place, its turn and size left as they are | |
| `sub_1402AE160` | Starts an effect of an object's own `.dpx` (+0x68), following the object or one of its joints (`sub_1402AE7F0`, `sub_1402AE880`); `sub_1402AE290`, `sub_1402AE350`, `sub_1402AE4B0`, `sub_1402ADF40`, `sub_1402AEBE0` other ways | |
| `sub_1401E04F0`, `sub_1401E07E0`, `sub_1401BFF70`, `sub_140232A50`, `sub_1402AE690`, `sub_1402AE760`, `sub_1402AE790` | Other starters (places, debug, a list, `always.dpx` and `prize.dpx` loaded by the last); not an object's break | |
| table at `0x1405527F0` | The ppp element kinds: a name pointer at +0, its draw function at +0x18 (`pppDrawShape`'s entry at `0x140552B10`) | |
| `sub_140333BD0`, `sub_140333CE0` | `pppDrawShape`'s draw and its step through the shape's frames; draws through `sub_14031E210` | KH2_MAPS.md, "KH1 effects" |
| `sub_140331D50`, `sub_140331EE0` | `pppDrawMdl`, `pppDrawMdlSemi`; both set their state through `sub_140344E30`: the model's flag bit 1 gives 128 (else 12), bit 2 clear adds 0x10, the back faces culled as KH2's `pppDrawMdl3_0`; KH1's fronts are clockwise to the screen (nm00_01's pumpkin masks, measured; the port's `set_kh1`) | KH2_MAPS.md, "KH1 effects" |
| `sub_14031E210` | A shape's packet: copies the effect object's four matrix rows from +16 and +40 of its argument | |
| `sub_140328630` | A model's send: its packet's +72 is 0 when the model's byte 0 has bit 4, else 5 (what that selects not settled) | |
| `sub_14032EB10` (and its kin `sub_14032EBF0`, `sub_14032ECD0`, `sub_14032EDB0`) | A running effect's matrix (the object at `qword_142E9D430`): rows at +16, +32, +48 from its turn (`sub_140323480`), each made unit length (`sub_140386D00`), its place at +64; the shape draw reads it from +80's object | KH2_MAPS.md, "KH1 effects" |
| `sub_140323480` | A turn's matrix: about z (`sub_140345030`), then y (`sub_140344FB0`), then x (`sub_140344F30`), multiplied by `sub_140386BF0`; each a plain turn (y's: +0 cos, +8 -sin, +32 sin, +40 cos), no mirror | KH2_MAPS.md, "KH1 effects" |
| `sub_140344E30` | A draw's GS state: with the flags byte's bit 2, byte +129 set gives TEST `0x3000D` (no depth test), byte +128 set `0x72001` (depth test, no colour: a mask); both through `sub_140386630`. The port reads these bits as KH1 does | KH2_MAPS.md, "KH1 effects" |
| `pppRyjMegaBirthModelFilter` (0xe5): `sub_140343A40`, `sub_140343510`, `sub_140343CC0`, `sub_140343BE0` | Its step, draw, third and fourth functions: sheets in a ball about the camera (110 to 825 cm before it), shown within +0xe8 (1500) of the place, fading over +0xec (300); the draw always sets byte +129 (no depth test) and no cull. Only nm00_01 and nm00_02 use it (verified 2026-12-22) | KH2_MAPS.md, "KH1 effects" |
| `sub_1403212F0`, `sub_140320DF0`, `sub_140321520` | `pppRyjMegaBirth`'s step, draw and third: depth tested by its record's +13 | |
| `sub_140340D10`; `sub_140322E50`, `sub_1403229B0`, `sub_1403230F0`; `sub_1403422C0`, `sub_140341E50`, `sub_140342570`, `sub_140342490` | The Prize kind's draw; the Model kind's; the Filter kind's | |

## Things that break

| Function | What it does | Details |
| --- | --- | --- |
| `sub_140297980` | An object's step by its role (its record's +84): 10 (the pots, casks and crates) `sub_1402C44C0` | |
| `sub_1402C44C0` | A breakable's step. Its record's +76 says which: 202 a cask, 203 one that explodes, 204 a pot (hits it takes: 5, 5, 1). States at 0x14052A0F0; 6 is the break | |
| `sub_1402C4A90`, `sub_1402C5A10`, `sub_1402C4970`, `sub_1402C4BB0` | Being hit: past its hits, state 6. `sub_1402C5A10` is a 203's: enough hits or thrown, state 6, else it is lit | |
| `sub_1402C5B90` | Lights a 203's fuse: its timer +72 = 300 (60ths of a second, `flt_14233FBDC` a frame), element 3 of its own `.dpx`; the actor's green and blue (+164, +168) then pulse, faster as the time runs out (verified 2026-12-22) | KH2_MODELS.md, "The pumpkin bombs" |
| `sub_1402C5C00`, `sub_1401E09F0` | Stops the fuse's effect at once | |
| `sub_1402C49F0` | The break: element 0 of its own `.dpx` at its point 0x8003, then `sub_1402C5640` (verified 2026-12-18) | KH2_MODELS.md, "A clay pot breaking" |
| `sub_1402C58F0` | 203's: element 4 there, and its blast (hit 19, `sub_1402B2DC0`), then `sub_1402C5640` | KH2_MODELS.md, "The pumpkin bombs" |
| `sub_1402C5820`, `sub_1402C5D50`, `sub_1402A8280` | Looked at for the bomb: its other steps, and an angle's wrap | |
| `sub_1402C5640`, `sub_140292390` | Sound 17 and the object removed at once, not faded | |
| `sub_1402C5110`, `sub_1402C4C10`, `sub_1402C58A0` | Thrown, pushed, waiting: each breaks it in the end | |
| `sub_14029EB20`, `sub_1402B5E50` | A point of an object: 0x8003 its second `CLS` list's first shape's centre (a pot's: 56 above its foot) | |
| `sub_1402B6E00` | A `CLS` header's four lists: one after another from +0x20, 20 bytes a shape (+2 its point, +8 how far up, +12 radius, +16 height), their counts the bytes +4 to +7 | |
| `sub_1402A68F0`, `sub_14029FC40`, `sub_1402A0120`, `sub_1402B5850` | Looked at for the break: a character's hits, its motions' effects, a chest's; not it | |

## Direct3D 12 state

The PC exe draws with Direct3D 12 (command-list calls in `sub_1400FB880`: topology +160, vertex buffers +352, index
buffer +344, draws +96 and +104). Draw state is kept in a static context (`sub_1400FD820` returns `0x1422BAA20`) and
packed per draw into a pipeline key (`sub_1400F38A0`, from `0x1400F4A1F`), from which `sub_1400F8DE0` builds the
pipeline state (FillMode 3, CullMode the key's bits 19-20, FrontCounterClockwise false). Verified 2026-12-15.

| Function | What it does | Details |
| --- | --- | --- |
| `sub_1401078D0` | Sets the context's +132: the cull mode as D3D12's CULL_MODE (1 none, 2 front, 3 back) | KH2_MAPS.md, "Drawing" |
| `sub_140108700` | Sets the context's +96, a render-state number (the room draw passes 21; the key's bits 0-6) | |
| `sub_140198B60` | The room's mesh draw: each strip whose word's bit 31 is clear is drawn under cull 1 (none), with it set under 2 (front); the call ends setting 1. The bit is not the file's: the loader sets it | KH2_MAPS.md, "Drawing" |
| `sub_14019A020` | A room mesh's load (4096) and unload (4097): copies each strip's 32-byte vertices into a 28-byte vertex buffer (`sub_1400FA6D0`), sets the strip word's bit 31 when any vertex's `ends` (+24) has bit 0 or 1 (else clears it), and builds its indices with flags (that bit) \| 2 (`sub_140109640`). Nearly every strip of the rooms read has it | KH2_MAPS.md, "Drawing" |
| `sub_14019AFD0` | Runs `sub_14019A020` over a room's opaque meshes (third argument 1 in areas 5 and 16, `dword_14233FE84`) and blended ones (-1) | |
| `sub_14019F110` | A sky's (.gvbl) load: the same bit 31 rule. Its draw `sub_14019E020` culls by it only when its record's first word is 0x41260001; the skies' slots have marker 0x41260004 (row 4 of `dword_1403E3390`), so a sky is never culled | KH2_MAPS.md, "Skies" |
| `sub_140109640`, `sub_1400F8550` | Make a mesh's GPU vertex buffer ("Mesh::GPUVertexBuffer") and its indices (`sub_140121290`) | |
| `sub_140121290` | The index builder. Topology 6 (strips): a vertex whose `ends` has 0x1000 ends no triangle (a restart by repeated indices); with flags bit 0 an index is repeated where needed so each triangle is wound (k-2, k-1, k), or (k-1, k-2, k) when its `ends` has bit 1 | KH2_MAPS.md, "Drawing" |
| `sub_1401DE700` | An object mesh's draw. When its record's +8 byte has bit 7: cull 2 (one-sided), unless its model's +16 is `0x96969696` (a redirect to a shared model, `sub_1401DD650`) with +20 0. Without bit 7 no cull is set (both sides). The byte's high half is the mesh entry's kind (`sub_1401D4070`: 16 x the entry's +2), and every kind drawn is 8, 9 or 10: always one-sided | KH2_MAPS.md, "KH1 objects" |
| `sub_1401D4070` | Queues an object's meshes for drawing: one 200-byte record each in `unk_142401BB8` (+0 its object, +8 its flags: 16 x the mesh entry's kind, then which passes; +9 0, +10 the entry's +3, +11 its number, +68, +72 its matrices), a mesh whose group (the entry's +1) is in the object's +56 mask left out | |
| `sub_1401DD650` | An object model's mesh entry n: +16 + 16n, or through the `0x96969696` redirect at +16 (+20 a handle) | |
| `sub_1401DEBE0` | An object model's load: its strips' indices with flags 3 (always wound as `sub_140121290` says) | |
| `sub_1401D7400` | An object's draw steps; step 4 calls `sub_1401DE700` | |
| `sub_140230560`, `sub_140328EA0` | Also set the cull mode (from a record's +16 then 1; 3 then 1); not read | |
| `sub_1400F38A0` | Builds the pipeline key from the context each draw (the cull at bits 19-20) | |
| `sub_1400F8DE0` | Creates a pipeline state from a key (device +0x50) | |
| `sub_1400FBD30` | Draws a vertex buffer ("drawVertexBuffer"): key, pipeline, then the buffer's draw | |

## Projection, depth and draw order

KH1's room vertex shaders are DXBC blobs in the exe (47 at 0x1403b3660 to 0x1403d1a50); the two with a scroll input
(0x1403b7370, 0x1403bacb0) make clip = cb2's view-projection x cb4 x cb3 x position and pass z and w as they are, so
the depth is the rasterizer's z / w; the uv scroll is cb3's slot rows' w. Verified 2026-12-15.

| Function | What it does | Details |
| --- | --- | --- |
| `sub_14018D920` -> `sub_140198B60` -> `sub_140107400` | The room's draw takes the projection `unk_142340A00` (a copy of `xmmword_14233FC80`) and the view `unk_142340980` (of `xmmword_14299BAA0`) | KH2_MAPS.md, "Depth and order" |
| `sub_14018D410` | Builds `xmmword_14233FC80` through `sub_14018BAF0` -> `sub_1400D4AF0` -> `sub_1400E8BE0` -> `sub_1400E8AD0` -> `sub_1400E8770`: near 4 (0.2 in world 6 room 7), far 4e8 (0x4DBEBC20) | KH2_MAPS.md, "Depth and order" |
| `sub_1400E8770` | A perspective matrix: m[10] = F / (F - N), m[14] = -N F / (F - N), m[11] = 1 | |
| `sub_14018C620`, `sub_1400E5A20`, `sub_140386AB0` | On the way to the projection (matrix copies and products); not it | |
| `sub_140107590`, `sub_140107690`, `sub_1401075D0` | Set the draw's matrices in the context | |
| `sub_1400FC960` | Creates the depth buffer: DXGI 20, D32_FLOAT_S8X24_UINT | RENDERING.md |
| `sub_140385A70` | The GS TEST made D3D12's (table 0x140400750): LESS_EQUAL depth, no bias | |
| `sub_140107B70`, `sub_140107BB0` | Depth test and depth write in the context | |
| `sub_140182250` | Registers the room's draws: `sub_14019B430(10020, 1)` -> `sub_140198B30` (opaque), `(10020, 0)` a nullsub, `(50000, 3)` -> `sub_140198B20` (blended), `sub_14019BE70` -> `sub_140198B40` | KH2_MAPS.md, "Depth and order" |
| `sub_14028A900`, `sub_1401CB730`, `sub_1401CB7C0` | The frame's draw queue: an entry put in by its priority, equal ones first in first out (`sub_1401CB730` into the frame's own queue), and the queue run | |
| `sub_14017E4D0`, `sub_14017E1C0`, `sub_140386F00` | Queue a block of GS register writes at a priority; run it (a DMA tag, its data behind its pointer or after it); one register's write sent to its handler | |
| `unk_1404DD150`, `unk_1404DD190`, `unk_1404DD1F0` | The tags of the three blocks `sub_140182250` queues, before lists 10020 and 50000 and after them at 50100: data at `unk_1404DD110`, `unk_1404DD160`, `unk_1404DD1A0`, the pointers set by static initialisers `sub_1400028B0`, `sub_140002880`, `sub_140002850` (verified 2026-12-18) | KH2_MAPS.md, "The passes' state" |
| `sub_140386960`, `sub_140385CD0` | A ZBUF write: its bit 32 (ZMSK) clears the context's depth write (`sub_140107BB0`) | |
| `sub_14019B430`, `sub_140181780`, `sub_14019BE50`, `sub_14019BDF0` | Queue the room's lists and its fading groups; `sub_14019BDF0` runs a queued one (its function at +36 on its argument at +32) | |
| `sub_14019BAD0` | The blended list: its strips in the file's order, not sorted by distance | |
| `sub_140199FE0`, `sub_1403864B0` | A strip's shader constants; the scroll's constants, set when they change | |
| `sub_140198B20`, `sub_140198B30`, `sub_140198B40` | Call `sub_140198B60` for a list; it walks the list's strips in the file's order | |
| `sub_140199390` | A mesh list's setup; not the order | |
| `sub_140386420` | A strip word's state: bit 9 the GS register set (`sub_140385CD0`; depth write by `sub_140107BB0`), bits 4, 5, 6, 8 others | |
| `sub_1401E5480` | Looked at for the camera's projection: not it | |

Not it (looked at, 2026-12-15): `sub_1401048B0` (presents the swap chain), `sub_140105730`'s +176 calls (sampler
states, filters 21 and 85), `sub_1400EDEB0` and `sub_1400EF290`, `sub_1400EECD0` (resource barriers),
`sub_1400FD200` (another object's +128/+132, not the context's), `sub_1400FD1E0` (a getter for +132 nothing calls).

## Characters' colours

All verified 2026-12-19; docs/KH2_MAPS.md, "Characters", says what the port does with them.

| Function | What it does | Details |
| --- | --- | --- |
| `sub_140191F40` | A collision face's ground colour: the room's table (`qword_142336BF0`, the `.bin`'s fifth entry) at its flags `>> 11 & 15`, sixteen of i32 r g b a, 128 one | FORMATS.md, "The ground's colours" |
| `sub_1402998A0` (the colour) | An actor's move (roles 2 and 3) puts the colour of the face under it (cast from 100 over its feet, `sub_140192C20` mode 3) at +848 to +860; over none the last is kept; on an object, that object's own | `kh2_map/characters.cpp` `light` |
| `sub_140192AC0`, `sub_140192900` | Mode 3's filters (that cast's): a face with flag bits 1 to 3 clear | |
| `sub_1402A1320` | Steps the drawn colour (bytes +880 to +883) toward +848's by at most 4 of 128 a frame; taken at once the first time (flag 0x4000) | `light_step` |
| `sub_140292BC0`, `sub_140290D60` | Start an actor's +848 at 128 | |
| `sub_140299760` | The same lookup for a motion's command (`sub_14028E6E0`, case 39) | |
| `sub_140196A70`, `sub_140191C90` | Read the table too: the first an actor's ground as it moves (`sub_14029B4E0`, +800), the second an event command's colour (`sub_1401B14A0`). These and the two above are its only readers: no effect takes the ground's colour | `lights_effects` |
| `sub_1402A07B0` | An actor's draw colour: +880 to +882 times its own (+160 to +168), 128 in their place with flag 0x100000 at +884; alpha +172 x 128 x +96 | |
| `sub_1402A1B70`, `sub_1402A14F0`, `sub_1402A1D50` | Multiply that by the actor's ambient (+1072, white with no scene light of type 1 or 5) and draw through `sub_1402A1630` -> `sub_1401D6510` -> `sub_1401D4070` | |
| `sub_1401D4070` (the light) | With no light in the actor's mask its meshes are queued unlit; `sub_1401D7400` draws them, the constants set by `sub_1401DEAC0` and `sub_1401DE700` | |
| `sub_1401A8740` | An event script command adding a light with flags 1: it lights no actor (`sub_14029E5C0` skips 0x11); `sub_1401A86C0`'s, flags 0, does | |
| `sub_1402BD6F0`, `sub_1402BDA80` (the strength) | A shadow's: the ground colour's alpha (+883) / 128, then 64 of 128 x (1 - h / 300): halved, as KH2's | `shadow_light_alpha_of` |
| `sub_1402BC190`, `sub_14033CA00`, `sub_140289AE0`, `sub_140289B90`, `sub_1401CF800`, `sub_140397990` | Add scene lights too (effects, fades): not read in the port | |

## Footsteps

| Function | What it does | Details |
| --- | --- | --- |
| `sub_140294CC0` | Loads `footstep.bin` into a table of 4096 u16 (`unk_142D56FE0`) on its first call, then clears the step sounds' slots (verified 2026-12-17) | |
| `sub_140295E00` | Plays an actor's step: sound `table[1259 + ground + 15 x (character + 8 x dword_14233FE84)] + step` (ground the actor's +926, character byte +92 of its record `sub_14038ADC0(+304)`; step 4 takes `table[3780 + character]` alone); 0 none (verified; what the global and the character byte are is not traced) | |
| `sub_1402998A0` | An actor's move: its ground byte +926 from the collision face beneath (`sub_140192C20`, a cast 100 down, then `sub_140191D30`); 10, 11 or 12 instead while its feet are under the height at +724 (10 under 20 deep, 11 under 50, 12 deeper: the water, `sub_1402C1440` its depth; `sub_140196A70`) (verified 2026-12-17) | |
| `sub_140191D30` | A collision face's ground kind: its flags word (+16) `>> 18 & 15` (verified 2026-12-17). The kinds' sounds are not named; the installed rooms use 0-10 (al00_01's 124,000 m2 of 7, pp00_02's 43,500 m2 of 10) | `kh1::CollisionFace::flags` |
| `sub_140180AB0`, `sub_140181440` | Load and release the room's own `.dpx` (`qword_14232E090`), its steps' effects in it (verified 2026-12-22) | KH2_MAPS.md, "Steps in a KH1 room" |
| `sub_1401DFFE0` | The first directory record (32 bytes) of a `.dpx` with all the bits asked: id +8, ground mask +16, event mask +20, character mask +24 (u64) (verified 2026-12-22) | `kh1_steps.h` `find` |
| `sub_1402C23E0` | Starts a step's effect: ground bit, event bits, the character's bit (`byte_14052A090`); in water at its height (+724) and turned by the actor's yaw (+60), else tilted to the floor (+192); coloured by the ground's (+848) / 128 (verified 2026-12-22) | `kh2_map/characters.cpp` `kh1_start` |
| `sub_1402C2660`, `sub_1401D6320` | A motion's step event: bits `0x80000000 >> (a2 / 8)` and `1 << (a2 % 8)`, at its bone, only on the ground (verified 2026-12-22) | `kh1_steps.h` `event_bits` |
| `sub_14029FB30`, `sub_140394900` | A motion's event lists (+60): type 4 effects, type 6 sounds (verified 2026-12-22) | |
| `sub_14029A3C0`, `sub_1402C21D0`, `sub_1402B1AE0`, `sub_1402B1B10` | An actor's feet passing under the water: the splash 0x80000008 at the water's height, and sound 10, when falling; ground 10's 0x8000008 in two other states (verified 2026-12-22) | `wade` |
| `sub_140196A70`, `sub_140192C50`, `sub_140192990`, `sub_140192B10`, `sub_140190BF0` | The water's height (+724): a line down from 500 over the actor on faces with `(flags & 6) == 0 && (flags & 0xf0) == 0x50`, only in a room that has one (`dword_14234E738`); 123456 for none (verified 2026-12-22) | `kh1_steps.h` `is_water` |
