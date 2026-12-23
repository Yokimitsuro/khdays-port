# KH2 models (.mdlx)

KINGDOM HEARTS II's character and object models (`obj/<name>.mdlx` in the
player's 1.5+2.5 copy), drawn by the port instead of a Days model. Read by
`assets/src/kh2_mdlx.cpp` (`kh2::import_mdlx`) on top of the KH2 map readers in
`assets/src/kh2_map.cpp` (BAR, object models, texture containers), and drawn
like any mod's model (`RENDERING.md`, "Mods' graphics"). Nothing of the game is
in the repository; the file comes from the player.

Stage 1 (this page): the model at rest (a T-pose) with its textures, on Days'
node it is paired with. Animations, maps and collision come later.

## Using one

```text
mods/<Mod>/graphics/<file>[#<entry>]/mdl/<model>.mdlx
mods/<Mod>/graphics/<file>[#<entry>]/mdl/<model>.bones.txt
```

`<file>/mdl/<model>` is the Days model's name as `--dump-graphics` writes it.
`.mdlx` is tried after `.gltf`, `.glb` and `.fbx`. The joints are the KH2 bones,
named `kh2_<bone index>`; `<model>.bones.txt` pairs them with Days' nodes as
for any mod model (`kh2_0 roxas_R`). Bones without a pair follow their parent.
KH2's units are centimetres: the importer makes them metres (x 0.01), the frame
mods' models use, so a KH2 character comes out at a Days character's size
(Days' Roxas is 1.60 tall in the dump, KH2's 1.69) without a `scale` line.

## The file

Little-endian on the PC (the HD collections); the PS3 build in IDA is
big-endian. A BAR (`kh2_bar.h`): entry type 0x04 the model, 0x07 its textures,
others not read (0x17 seen). The model's header follows 0x90 bytes the game
keeps for itself.

**Model** (`kn::ModelSKLRAW`, PS3 `model_sklWIN.cpp`): u32 kind (3: an object
or character), u32 at +0xc the offset of a chained model (a shadow model; not
read), u16 bone count +0x10, u16 texture count +0x12, u32 bone table +0x14,
u32 +0x18 (the offset from the header of a block: a bounding box, min and max
xyzw, at +0; four IK biases at +0x20, `kn::ModelSKL::getIKBias` 0xf419c; and at
+0x30 the part table, 0x38 s32, each `kn::PART_NAME`'s bone or -1, read by
`kn::ModelSKL::partName2matrixNo` 0xf4264: HEAD 0-3, NECK 4-7, CHEST 8-11, HIP
12-15, COLLAR 16-19, UPARM 20-23, FOARM 24-27, HAND 28-31, FEMUR 32-35, TIBIA
36-39, FOOT 40-43 (LF 0x28, RF 0x29), TOES 44-47 (LF 0x2C, RF 0x2D), WEAPON_L_LINK
0x30, WEAPON_L 0x31, WEAPON_R_LINK 0x32, WEAPON_R 0x33, SPECIAL0-3 0x34-0x37; a
bone id with 0x8000 names a part, `YS::OBJ::get_bone_matrix` 0x45e240. Read as
`MotionSkeleton::parts`: P_EX110 feet 11/26, toes 14/29; Sora's P_EX100 15/44,
18/47; Axel and Larxene 9/18, 12/21), u32 subpart count +0x1c, then the
subparts (0x20 bytes each,
`kn::ModelSKLRAWGroup`): u32 attribute, u32 texture (GS info index), u32
polygon count, u16 hasVB, u16 alt, u32 DMA chain offset, u32 matrix info
offset, u32 packet size, u32 reserved. Bones are 0x40 bytes: u32 index, i32
parent, scale, rotation (radians), translation (16 bytes each); a bone's matrix
is its parent's x T x Rz x Ry x Rx x S.

**Attribute** (`kn::ModelSKLRAWAttribute`, LE bit order on the PC): bit 0 draw
alpha phase, 1 translucent, 2 multi, 6-10 part, 11-15 mesh, 16-20 priority,
21 alphaEx, 22-26 UV scroll, 27 additive, 28 subtractive, 29 specular, 30 no
light. KH2 draws a model in two passes (`kn::ModelSKL::drawNormal` 0x121568, `kn::VU1Draw::getGsTEST` 0x117464):
the opaque pass draws every subpart but one of the alpha phase (bit 0) in a subtype-1 model or with alphaEx (21),
its texels above 239 of 255 (31 in subtype 1) and the rest not at all; the alpha pass, after every model's opaque
one, draws the alpha phase's subparts again, every texel above 0, blended. The port makes a mesh per pass: the
alpha pass's after all the others, named `<the mesh>_alpha`, so `hide_mesh` and `limit_*_mesh` keep their numbers
and take the copy with the mesh. Bit 1 (translucent) changes nothing in either pass; a model whose parts' colour
fades below 128 (all in the alpha pass in KH2) is faded by the game's material instead. An additive subpart (27:
Demyx's water clones' bodies; added only in the alpha pass, `setALPHA` 0x48) is drawn there blended with each
texel's alpha its brightness times its own (the port draws no additive
blending: as the rooms' lights); a scrolling one (22-26: the texture's UVSC chunk of that index less one, 0 none; its
speed a whole texture's fraction a game frame, 2^31 a whole) scrolls by it.

**Packets.** A subpart's DMA chain: ref tags of 4 quadwords bring a bone's
matrix (the tag's address is the bone; its UNPACK's address the VU slot), other
ref tags data from the model, a cnt tag inline data, and closes a packet. The
packet's VIF UNPACKs fill VU memory; its header, u32 words h[0..]
(`kn::SKLPOLYGONDATA::SKLPOLYGONDATA`, 0x6ac7b8):

| Word | Meaning |
|---|---|
| h0 | 1 model, 2 shadow |
| h4, h5 | strip vertex count, list address (u, v as s16 / 4096; index; flag) |
| h6 | matrix affiliation list: how many positions go with each matrix |
| h8, h9 | colour count, address (V4-8, 0x80 = 1.0) |
| h10, h11 | weight group count (0-7), address of their counts |
| h12, h13 | position count, address (x, y, z, w) |
| h14 | blended index list address |
| h15 | matrix count |
| h16, h17 | normal count, address (a 5-quadword header) |

A strip flag ends a triangle as in the map models (`kh2_map.cpp`).

**Blended vertices** (`setVertexWithWeight` in `SKLPOLYGONDATA::setVertex`,
0x6ad418). With h10 > 0 the strip indexes blended vertices, not positions.
Weight group g (0-based) holds count[g] vertices of g + 1 positions each; the
group's position indices follow on from h14, each group's list starting on a
quadword. A position's w is its weight (> 0, asserted) and its x y z are
already scaled by it: the vertex is the sum of matrix x (x, y, z, w) over its
positions. Each position's matrix is the one whose affiliation range holds the
position's index. Verified on P_EX110: every vertex's weights add to 1.0 and
the mesh closes up at rest. The importer keeps a vertex's four heaviest bones
(at most two seen).

**Textures** (`kn::Texture`, `kn::convertTexture` 0x110dc8, `kn::makeTexture`
0x11055c): u16 type, u16 flag, u32 colour count, picture count, GS info count,
then the offsets of the pictures' numbers, the send packets (0x90 bytes each,
the palette's first; BITBLTBUF at +0x20, TRXPOS +0x30, TRXREG +0x40, the
image's address at +0x74), the GS infos (0xA0 bytes; TEX0 at +112, CLAMP at
+128), the pixels and the palette. The importer uploads each packet's picture
into a model of the GS's memory as the GS would (PSMCT32 or PSMT8 transfers)
and reads every texture back in its own format (the palette's packet sends a whole
64 x 32 block, though a file keeps only its colours: W_EX010 stores 976, 3,904 of the
8,192 bytes, and ends before the rest, so what the file has is sent and the rest
left 0; read whole, its texture failed and drew white): P_EX110's 8-bit textures are
sent as 32-bit pixels at half the width, so the read-back undoes the GS's
swizzle. The palette is read as a 16 x 16 PSMCT32 rectangle at CBP with CSM1's
order (entries 8-15 and 16-23 of each 32 swapped); `kn::clt2vram` is the PS3's
equivalent. PS2 alpha (0x80 = opaque) is doubled. The whole TW x TH texture is
kept, texture coordinates over it as stored.

An entry 0x07 may hold several containers: u32 0xFFFFFFFF, u32 their count, then each one's u32 offset from the
entry (the Thresholder's `B_BB100`: two containers of the same layout, two pictures each, its HD pictures -0 to -3
numbered through both). The port reads the first, the set the model is drawn with at first (`kh2_map.cpp`,
`first_container`); until 2026-11-11 such a model could not be read and its stand-in was drawn.

## Motions (.mset)

A KH2 model plays KH2's own motions in place of the game's animations, chosen
per animation by `<model>.motions.txt` beside the `.mdlx`:

```text
mset P_EX110.mset   # beside the model
root_motion off     # off (default): the game places the model; on: the body also travels
ik_adjust on        # on (default): the feet on the game's floor (IKAdjust, below); off: as authored
rotate_motions 0 0 180 117.5  # every motion turned (degrees about x, y, z) about the point that high (cm)
b_ro_A000 0         # <the game's animation> <mset slot>
b_ro_E005 13        # a section: the jump from frame 0 ...
b_ro_E005@12 14 blend 3   # ... the fall from BCA frame 12, cross-faded over 3 frames
```

`rotate_motions <x> <y> <z> [<height>]` turns every KH2 motion's pose (the
model's root space, KH2 centimetres, as `turn_of`: about x, then y, then z) about
the point `height` cm over the root, before anything else reads it (`ds_pose`'s
slot poses, `carry`, the blend); the root motion taken out is turned with it
(R T⁻¹ R⁻¹) and IKAdjust's world takes the turn as its first step, so the feet still
find the game's floor (`model_kh2_motions.cpp` `pose_on_model`, `taken_of`, `play_track`).
Xigbar's (B_EX140) stand him on the ceiling, as KH2's fight has him: `0 0 180
117.5` maps (x, y, z) to (-x, 235 - y, z), his ankles from 220.2 cm to their rest
14.8. Verified offline on his slots 0, 1, 10 and 11 (the root motion is a
translation in all four); unchecked in game.

A slot is the mset's BAR entry number (0 first). A game animation with no line,
an empty slot (`DUMM`) or one it cannot play keeps the game's animation (named
once in the log); a motion whose data turns out unreadable when it plays (a cut-short file)
is named once too, and the game's pose stands in for it. `KHDAYS_TRACE_MODELS=1` logs the names of the animations each
replaced model plays as they change.

**Sections.** `<animation>@<frame>` plays a slot from that BCA frame (30 a
second) until the next section's, for one game animation that is two KH2
motions. The section is chosen by the game's frame at every draw, so an
animation the game starts partway in starts in that section, and one the game
sets back plays the earlier section again. A section's motion starts from its
own beginning when the game's frame enters it. `blend <frames>` cross-fades
from the pose last shown (default: a cut). Before the first section the game's
animation plays; the first section entered straight from it fades the game's pose
out over its `blend` (Larxene's rise is the game's, then her fall at
`b_la_A003@12`: with no KH2 pose to fade from, it cut).

**Follow.** A Days action that lasts while a button is held (the guard,
`b_ro_Ca003` in `ba/ch/ro/ab.p2` entry 3, 36 frames) does so by the game
setting the animation's frame, not by anything in the BCA0 (a J0AC has only
its frame and node counts and flags; `func_ov022_02097038` sets the frame,
e.g. `Ov022_StepHeldMoveState` holds frame 18). By default a motion's clock
runs on, so a KH2 motion shorter than the hold plays out and stands at its end.
`follow` makes the motion's time the game's frame instead, the section's frames
stretched onto the motion's length:

```text
b_ro_Ca003 40 follow blend 4 loop_blend 32   # the game holds and loops it; the KH2 guard does the same
```

The motion holds where the game holds, goes back where the game goes back
(cross-faded from the pose last shown over `loop_blend` frames, `blend`'s when
it is not given) and ends where the game's animation ends. Once the game's frame
passes the frame it last set back from (the button let go), what is left of the
loop's fade ends within `blend` frames, so a long loop blend does not drag into
the release. Its speed is the game's animation's stretched to the motion.

**Finish.** A Days animation the game cuts short by going back to its idle (or a
KH2 motion longer than the game's animation) can play its KH2 motion out:

```text
idle b_ro_A000                   # the game's idle animations a `finish` plays out into
b_ro_B000 604 blend 8 finish     # the rest of 604, then the idle's motion
b_ro_A007 54 finish 24           # the rest of the damage (54), then slot 24, then the idle's
```

While the game plays the animation nothing changes: another attack, a move, a jump,
a fall or a hit takes over where Days lets it. When the game goes on to one of its
`idle` animations (and plays nothing else) before the KH2 motion has ended, the
motion plays on from where it stood, then each slot after `finish` once from its
start, then the idle's motion fades in; each piece cross-fades into the next over the
line's `blend` frames (a cut without one). The game's own fade out of the animation
does not count against it, but the game playing anything else does: it drops the
tail, which fades out from where it stands over the same frames where the game fades,
and goes at once where the game cuts (another animation at its whole weight on its
first draw: a hit, the death; an idle fade likewise). Faded on the game's frames, it
stood over a hit's first eight frames (the coat restarted round its pose, the legs
then swept through it) and over the death's slow motion for seconds, half of each
pose mixed (his head bent out of shape). Its clock is the
game's animation frames (2 ticks each), so pauses and slow-downs carry over; its
pieces play in place (their root motion out, as every motion here), on the floor
(IKAdjust), and the weapon keeps the KH2 hand's grip (`kh2_tail.h`, `play_kh2`).
Measured on P_EX110: the damage motions R200-R203 (slots 42-54) end on KH2's calm
idle (0.4 degrees mean from slot 2's first pose), slot 24 (R010, 26 ticks) starts
there (0.8) and ends on the battle idle (0.4 from slot 0's): KH2's readying; the
attacks R300, R302 and R304 end exactly on the battle idle, R331 13 degrees off.
Days' attacks are 24-42 frames (48-84 ticks) against 50-80 ticks.

**Into the idle.** `<game animation> blend <frames>` (no slot) gives the game's
own animation a fade into the idle; a section's `blend` is also its fade into the
idle. Every replacement's dodge roll (`Ca002`, the full turn of its hips in 18 frames)
has none: the game blends out of it itself, and the extra fade caused problems in game (user). When the game goes on to one of its `idle` animations (none playing the draw
before) from the animation it played most, and that has a fade, the pose last shown
fades into the game's over those frames, the game's own fade not counted; a KH2
motion or the game's own pose alike. Anything else the game plays (an attack, a
move, the animation played anew) ends it at once, and a `finish` tail fades itself.
Its clock is the game's animation frames (`kh2_moves.h`, `play_kh2`). The pose is held
relative to the model's root, where the game puts it now: held in the view's space,
it stayed where he was while he moved on (an attack's lunge) and he slid forward and
back. Every mix of poses on the model (the game's fades, a `finish` tail, these)
mixes each joint's frames as KH2 does (`attached_frame.h` `blend_frames`, PS3
`kn::blend` 0xF659C, called from `kn::Motion::calc`): x and y axes each mixed and made
unit, z = x cross y, y = z cross x. A plain mix of the matrices shrank a joint between
turns far apart (his head squashed in the game's fade into the death, `b_ro_e003`).
KH2's weight is linear, time over blend frames (`YS::MOTION::calc` 0x45C068); the
weights here stay the game's and `blend` lines'. Not ported: `kn::no_envelope_blend`
(0xF66A8), the same mix starting from the axes that agree most, for helper bones only.
The motions' poses (and the game's own, at its share) are mixed joint by joint on the
parent's mixed frame, each pose's joint taken from its parent in that pose (the root in
the model's space), a joint skipping helper bones up to its envelope parent as
`kn::Model::getParentEnvelope` (0xF11DC; bone +0xC bit 0 marks a helper): mixed in the model's space, the keyblade arm crossing from the
battle idle into the weapon walk lost its length and twisted, each hand's place the mean
of two, off the forearm's mixed turn. A weapon joint that `place ... ride`s a hand mixes on
that hand's mixed frame instead (`Joint::mix_parent`, mixed in `Model::mix_order`, each joint
after the one it mixes on): B_EX390's keyblades (95, 106) hang from the root, so crossing
from his KH2 idle or walk into the game's run moved them in a line while the arms swung,
off his hands and back. One pose at its whole weight comes out the same either way, so
a throw still leaves the hand. The idle fade's held pose still mixes in the model's space.

**In the air.** Days' damage in the air plays the ground damage animations and holds
them on a frame (`Ov022_StepInterruptible`: frame 9) until a landing, a recovery in
the air or the fall it times out into. The game's state says it: an actor enters
state 5 for a hit in the air or one that launches it, state 4 for one that leaves it
standing (`Ov022_ResolveGuardBreakState`), and lands in state 0x16 (animation 4,
`b_ro_A004`); `Ov022_EnterActorState`'s hook (prepare.py, `controls_hooks.c`'s
`khdays_controls_actor_entered_state`) hands each change to `khdays_models_actor_state`, by the
actor's scene node (+0x20), whose render object (+0x24) is the model drawn:

```text
landing b_ro_A004                          # the game's landing animation
air b_ro_A005 66 land 70 finish 24         # state 5: KH2's aerial damage (66 front, 74 back) loops
air b_ro_A007 74 land 78 finish 24         # ... landing out of it: KH2's landing, then 24, then the idle
```

In state 5 the line's animation plays its `air` slot from its start, on the game's
frames (60 a second, standing while paused: Days' frame stands still) and looping
from its loop point (P_EX110's R210 and R213 from tick 8). The game leaves it as Days
does: the fall, a recovery, a landing. Days lands it through its fall state for a
frame or two (state 5 ends in state 2, which lands at once), so a landing state
entered 8 vblanks or less after state 5 is a landing out of it: the `landing`
animation plays the `land` slot (R211, R214: 50 ticks, played once) for as long as
it plays, then its `finish` slots as a `finish` line's (`kh2_moves.h`). A fall it
recovered into lands as a jump does. While the game fades the animation out after
state 5 (into the landing, or the fall a timed-out damage recovers into:
`Ov022_StepInterruptible` goes to 0x16 on the ground, else 2), it keeps its `air`
slot; it went back to its ground slot for that fade (R200 at frame 9, cut in under
the landing). Played anew (its weight rising) or gone, it is the ground's again.
Both slots start as the game starts them: a cut
where it cuts (the port adds no fade), a cross-fade where it fades. `blend` on an
`air` line is the `finish` tail's fade into the idle after the landing.
The session log says once that the states reach the model's draws.

`air_floor on` keys the `air` lines on the game's floor contact instead, for the boss Riku, who runs none of the
player's actor states (ov260; his damage is `Ov260_SwipeEntry`, poses 4 and 5). His render object's user pointer
(NNSG3dRenderObj +0x2c, set by `Ov260_ArmModelCallback`) is his ov107 object, checked by its body linking back to the
render object (+0x384, its +0x88, +0x20); its +0x17a bit 0 is set every tick its floor ray hits
(`Ov107_AiState_IntegrateVelocity`, cleared first by `Ov107_RollTransformHistory`). Off the floor for two draws he is
in the air; back on it for two while the damage still plays, the `land` slot plays from its start on the game's
frames until the game moves on, at whatever frame (no `landing` animation, no `finish`). Unchecked in game.

**`cut_blend <frames>`.** Where the game cuts from one animation into another (the new one at its whole weight on
its first draw, or set back from partway, not a loop wrapping round), the pose last shown is held relative to the
root and fades into the new over that many of the game's frames (vblanks since the last draw, two a frame; standing
while paused), the weapon's motion pose with it. Not where the new animation carries on the KH2 slot just shown (a
`start_loop` run after its start), nor where an idle fade starts at the same draw. The boss Riku cuts everywhere
(`Ov260_BindClip` drops the clip and binds the next at frame 0); only the drawn pose changes, not the game's
animations, frames or timing. `cut_blend_except <animation>...` leaves cuts into those animations cuts (the game
set one back included, and their `air` and `land` slots); a cut out of them still fades: the boss Riku's damage cuts
in, and fades out of the damage, its landing or the recovery after them into whatever his AI plays next (user).
The boss Saix fades every cut the same way (8 frames, no exceptions yet: which of his poses are damage is not read).

**`plant_feet <animation>...`.** In those game animations the game's skeleton (every node but the first, the actor's
origin) is lowered until the lower of the `exact` legs' feet stands as high over the origin as at rest, by those
animations' share of the game's pose; never raised. The boss Saix's 016_018-020, 023, 025 and 026 keep the pelvis at
his berserk idle's height and draw the feet up to half his hip height, so his body hung over raised feet; lowered,
the `exact` legs crouch onto feet on the floor (offline, 016_026: the lower foot 12-16 cm where it rose to 54, his ankle
standing at 15.8; the hips 73-106 cm where they stayed at 115-123).

**`hip_motion <gain> <animation>...`.** In those game animations, where the hips (the `exact` legs' hip nodes) stand
lower over the actor's origin than at rest, every node but the first and the `exact` feet is lowered so the dip is
`gain` times as deep, saturating at a deep crouch's (0.45 of the hips' rest height, `D tanh(gain dip / D)`): the legs
bend further where the animation bends them and its standing frames stay as they are; none as both feet leave the
floor. The gain is the playing animations' by their shares of the game's pose; the drop is eased over about 0.1 s
(the feet leaving the floor took it away within a few frames and flung the coat). The boss Saix's attacks take 3
(`Ov259_SetPose` plays pose p as `016_<p>`: combo 009-011, shoot 012, taunt 013, dash 008, lunge 016 then 021, charge
017, the slam 018, its charge 019 and 020 by turns, its end 022, and 014; offline 020's hips 67-108 cm where they held
at 104-124, 012 to 94 from 109; the peaks unchanged); his real crouches and the hop back 015 (his wait and the lunge's
restart, 126-132 cm: no dips to deepen) are left as they are. The slam's animations flung the coat off his legs before
(019, 021: 20 cm through it): `slam_moves` in his cloth file calms it in all his attacks, 008-022 (inertia 0.3, 10 Hz);
the fades between a deep one and a standing one still leak for a few frames (020 into 009: 21 cm offline). His
knock-down out of berserk (`Ov259_DownEntry`: 005, then 022) throws him back with his legs straight out in front, past
the coat's front: `knock_down` there (the thighs carry the coat three times as much, 8 Hz) shortens it from 96 frames
of 241 to 26, about 22 cm deep however set. What ends his berserk (decomp, `Ov259_AiEnterFinisher`, `Ov259_OnHit`,
`Ov259_AiDispatchAction`): entering it fills a gauge with a fifth of his remaining health; berserk, he takes a third of
each hit's damage, from his health and the gauge alike; the gauge spent, he is knocked down (sub-state 15, as his
health spent is sub-state 3), which clears the berserk flag. 015 is also
the landing after his throw (`Ov259_ShootEntry` plays 012 and arms 015 after it). When the game hides a model by scaling
it to nothing (draw() skips it), its stored joints are dropped, so what reads its nodes back (the boss's claymore on
`sa_h_R`, `NNS_G3dGetResultMtx`) gets the game's own place, not where it was last drawn.

**`upright on`** (bones.txt, the boss Saix). Verified in the decomp: `Ov259_WatchSlot` turns his actor's rotation (+0xa0)
by the shortest turn from up to the floor's normal under him (+0x124, written by `Ov107_AiState_ResolveContacts`' and
`Ov107_AiState_IntegrateVelocity`'s rays), and `Obj_RenderModel` draws his body (actor +0x38c, its +0x84 the actor,
`Ov259_Construct`) with it as the base's rotation, so on a ramp his whole model leaned with it (the boss Riku's
`Ov260_WatchSlot` turns by his heading alone). With `upright` the mod's model takes that turn back out of the game's
nodes about his place (`stand_upright`: the actor is found through `khdays_character_drawn_object`, the body
`Obj_RenderModel` draws), and while his floor bit (+0x17a bit 0) is set, each `exact` foot is raised to where the
floor's plane through his place lies under it, the body lowered by the most a foot goes down so the legs' IK bends onto
the slope, a foot near its standing height turned with the floor; eased over a few frames, since the normal changes at
once from one triangle to the next (`feet_on_floor`). The game's actor keeps its tilt: his hit shapes (`Ov259_Update`
copies +0xa0 into them), the slam's box (+0x124) and effects anchored on him are the game's. Not in KH2 motions'
feet (B_EX160 has no feet for KH2's IKAdjust) and unchecked in game.

**`after <slot>...`** on a section (or an `air` line's `land`): once its motion ends while the game still plays the
animation, those slots play in turn from their starts, cut together, the last one looping. Unlike `finish`, which
waits for the game's idle, this plays inside the game's own animation and ends the moment the game plays anything
else. With it, the game's animation wrapping round from its end goes on (the last slot loops); set back from partway it
starts over. The boss Riku's damage (`after 24 0`): P_EH000's damage motion (slot 42) is 48 ticks, Days' 60 (30
frames), so KH2's readying (24) starts at frame 24 and the idle follows while his damage plays on (offline trace).

**Cuts and the cloth.** A draw where a KH2 motion takes the whole pose with no fade
(a new motion or section, or one started over) tells the cloth so
(`ActorInput::pose_cut`); when a body collider's end moves more than 12 cm about the
coat's reference bone in it, the cloth starts afresh on the new pose, draped round the
legs as a first draw is, instead of carried on from the last pose with a leg on the
wrong side of it (KH2's aerial damage starting out of `b_ro_B002`: a foot 92 cm in one
draw, the leg out through the coat). The cloth's `control` lines see the slot a game
animation plays, an `air` or `land` slot included. KH2's front landing (R211, slot
70) throws a thigh up and forward into a deep crouch, away from where the coat hangs,
so the thighs' carry (`follow_bone`) fell to its `always` share and the leg came out in
front of the coat, whatever the cut, the substeps, `no_sim` or `max_distance` (its
target hangs behind the leg). N_EX830's file has its front and side strips ride the
thighs through the crouch (`control land_front`: `follow_bone_scale 3` for its first
0.4 s, `docs/SECONDARY_MOTION.md`); the back landing (R214) needs none.

**`cut`.** A section's `cut` makes its motion take the whole pose at once where the
game fades into its animation (its weight rising): every other animation's weight is
taken as 0 until the game's fade is done (`b_ro_e003 66 cut`, the death). Days fades
from one animation into another by a table of the pair (`Ov022_SetAnimState`:
`Ov002_GetModeBlendFrames(new, old, model)`, not decompiled; an animation already
playing is not set again), so the same animation is cut into from some and faded
into from others: the death after a hit in the air, on the ground or a guard. It
needs a slot: the game's own pose comes blended from the game.

`start_loop` starts a section's clock at the motion's loop point instead of its
first tick (with `follow`, the section stretched onto the loop point to the end),
for a game that plays a start and a loop as two animations where KH2 has one
motion with a loop. When another game animation was playing the same slot up to
then (the start), the motion carries on from that one's time instead: Days'
`b_ro_A009` is 45 frames, 90 ticks of slot 30's 110 before its loop, and jumping
to 110 snapped. `start_loop always` starts at the loop point even then: Saix's rise
(`b_sa_A003`) follows his 3-frame take-off (`A002`) on the same slot (03A), and from
the take-off's time it played the jump's start instead of its loop.
`offset <x> <y> <z> [to <x> <y> <z>]` moves the whole pose,
in KH2 centimetres on the model's axes (x its left, y up, z forward), gliding
from the first to the second over the motion's length; a fade out of the
section keeps the offset last shown. `kh2_map_offset <x> <y> <z> [to <x> <y> <z>]` adds
to it in a room made from a KH2 map (the actor's slot's world's collision one of ours,
`khdays_kh2_actor_in_map`), gliding likewise: there the ledge's hang sank into KH2's walls
(Days's climb hangs it 0.41 from the wall it meets either way, `Ov022_FindClimbTarget`; why it
looks deeper on KH2's walls is not traced), so the five ledge sets (`roxas_b_h`, `roxas_ho_h`,
`riku_h`, `donald`, `goofy`) hang 10 cm further back there (`kh2_map_offset 0 0 -10`, the climb
`to 0 0 0`; the maintainer's). `roxas_bf_h` plays the game's own ledge animations, which no
offset moves. Roxas's ledge (Days' `b_ro_A009` grab,
`A010` hang, `A011` climb up; KH2's P_EX110 slots 30, a grab looping from tick
110, and 34):

```text
b_ro_A009 30 offset -0.8 -5.4 -42.4
b_ro_A010 30 start_loop offset -0.8 -5.4 -42.4
b_ro_A011 34 offset -0.8 -5.4 -42.4 to -0.8 -10.8 2.6
```

`rotate <x> <y> <z>` turns the whole pose about the model's origin (degrees, x
then y then z on the model's axes, before `offset`): a motion lying another way
than the game's. With `KHDAYS_SECONDARY_TRACE=1` a section's first draw logs where
the joints the game drives are in the game's pose and in the motion's (cm, the
root's space), to tell whether it needs one.

`lift <cm>` holds the section's lowest foot `cap · tanh(h / cap)` over where its
feet stand at the motion's first tick, `h` the height of its root motion then: a
motion that flies floats about that many centimetres up while its root is up and
lands as its root comes down (`model_kh2_motions.cpp` `lift_by`, a vertical offset each draw,
kept through a fade as `offset` is). The feet are the ends of bones.txt's `ik ...
exact` legs, else the skeleton's own (its collision list's). The boss Saix's
transformation (`016_004`, B_EX160's 81A, slot 232) flies him up: its root motion
climbs to 344 cm by tick 160 and is back at 0 by 180, and with it taken out his feet
still rose 11-58 cm (95 at tick 170) and came back to the ground mid-flight (ticks
140-150: the root still climbing while the bones come down), so the feet's own rise
could not tell the flight. Measured offline (`--days`, `lift 8`, `follow` onto the
game's 162 frames): his feet from 16 to 23 cm by frame 8, there until frame 137, on
the ground (15) from 140 to its end.

`motions <file> [<entry>] at <slot> [own]` adds another mset's motions from that slot
on (past the `mset`'s last; its slots then play as the `mset`'s do, on the same
`skeleton`, or with `own` on this model's own bones, below); with an entry, that
entry of a BAR of sets. KH2's GAMEOVER.mset is
such a BAR: AK10 (#252) and AK12 (#253) are sets of their own, AK10's slots 2, 14,
26 and 34 moving 228, 229, 133 and 238 model joints, AK12's 2 and 14 228 and 133.
Slot 14 (`0140`, 300 ticks looping from 0) is Roxas's: P_EX110's 229 joints, lying
about 150 cm long and under 57 cm high, its hips rising 46 to 58 cm. Days' game
over screen draws Roxas's model playing `ro_con00` (300 frames); slot 14 lies as it
does, head and feet the same way (seen in game), with no `rotate`:

```text
motions GAMEOVER.mset AK10 at 1000
ro_con00 1014
```

`walk <game animation>[@<frame>] <slot> ...` and `camp <game animation>[@<frame>]
<slot> ...` are lines of the animation's own, with every option an animation's line
takes, kept under a name of their own (`<animation>#walk`, `#camp`). The port's walk
(the stick pushed short of running, `controls_hooks.c` `khdays_controls_move_rate`)
moves the actor slower and plays the game's run slowed by as much; while it is on
(`khdays_controls_walk_share`, by the actor's scene node, from its steer this game frame or
the one before; `KHDAYS_TRACE_CONTROLS` logs the share each draw reads), an animation with a `walk`
line plays it instead, at its own pace (vblanks, not the slowed run's frames), mixed
with the animation's own sections by a weight easing between them over the walk line's
`blend` frames, only while the game plays the animation whole: while the game fades it in
(Days crosses idle and run over 5 frames) the walk takes it as it is, and while it fades it
out (no steer then) the mix is kept, so KH2's run never cuts in between. That `blend` is
not an idle fade: the walk fades into the idle with the game, as the run does. While a camp menu draws the model (overlay 25 or its twin 8, as
`runtime/menus/camp.c` knows them), an animation with a `camp` line plays it. With
`weapon_motions` the keyblade plays the same slots (W_EX010_RX has 4 and 7, not 6: the
weaponless walk):

```text
walk b_ro_A001 4 blend 6   # with the keyblade
walk b_ro_e002 6 blend 6   # without
camp b_ro_A000 7           # the camp menu's idle
```

The camp menus' model saves its hand joints' matrices for the keyblade from its own
node callback (`Ov025_RefreshMatchingMatrices`, `Ov008_RefreshMatchingMatrices`:
`NNS_G3dGetCurrentMtx` into its object at +0x150 and +0x180, keyed by the node at
+0x148 and +0x14c), not `Obj_CaptureSelectedJointMtx`; both are hooked to note it
(`khdays_models_joint_saved_at`), so a `weapon` line holds there too.

Measured in the root node's frame (`def_hb` BCA0 entries 5-7 on its model; slot
30 and 34 on N_EX830 through the bone map, root motion out): hanging, Days' left
hand (on the ledge) is at (0.2, 133.0, 43.6) cm and KH2's at (1.0, 138.4, 86.0),
so KH2 hangs 42.4 cm too far forward and 5.4 cm too high; slot 34 starts where
slot 30's loop is and A011 where A010 is. At the climb's end KH2's hips rise 33.7
cm over its idle's (slot 0) and Days' 22.9 over theirs (A000), 2.6 cm less far
back: the climb glides to (-0.8, -10.8, 2.6) so it meets the idle as Days' does
(the head agrees to 0.4 cm in height).

Days' jump is one animation per weapon state, where KH2 has a jump and a fall
(`Ov022_StepJumpState`, `Ov022_EnterActorState`; Roxas's `etc.p.z` / `def_hb.p.z`):

| Animation | Weaponless / Keyblade | Length | Played |
|---|---|---|---|
| 2 | `b_ro_E004` / `b_ro_A002` | 3 frames | the crouch on the ground before take-off |
| 3 | `b_ro_E005` / `b_ro_A003` | 27 frames | the air: from frame 0 on a jump; from frame 12 (`0xc000`) on walking off a ledge; while falling the game sets it back to frame 16 (`0x10000`) at its end |
| 4 | `b_ro_E006` / `b_ro_A004` | 15 frames | the landing (state 0x16) |

So a section from frame 12 is the fall: a ledge starts in it, and the game's
loop back to 16 stays in it while its motion runs on and loops from its own
loop point. The section changes at frame 12 whatever the jump's height: the
game's rising/falling phase (aim mode 1/2) is not read yet.

**The game's side** (`port/runtime/mods/models.cpp`). NNSi_G3dDrawInternal
hands the port its render object; its joint animations (anmJnt +0x10, each
NNSG3dAnmObj: frame +0 fx32, ratio +4, resAnm +8, next +0x10) are named by
their BCA0's JNT0 dictionary (`names.cpp` `khdays_names_animation`). A motion's
clock starts when its section starts and moves with the animation's frame (2
ticks a BCA frame), so the game's pauses and speeds carry over. A frame set back
is counted on, one step on (the last forward step), when the KH2 motion loops
(its loop point before its end): it loops itself, smoothly, whatever the game's
frames did (the idles; the fall set back to 16; a run wrapping after a cross-fade
held it on its last frame: `Sequence_UpdateTracks` clamps the incoming animation
at its end until the fade is over). A KH2 motion that does not loop starts its
section over instead (`kh2_clock.h`; a followed section takes the frame either
way): a hit while a damage animation plays rolls one of its direction's two
(`Ov022_TurnAwayFromDrift`: A005/A006 in front, A007/A008 behind), and the same
one again is not requested anew (`Ov022_SetAnimState` ignores a repeat) but
rewound to frame 0. Counted on, the 70-tick KH2 damage motion ran to its end and
stood there while the 30-frame Days animation played again. Telling a rewind from
a loop by the game's frames instead (a wrap from near the end, a frame not held)
restarted the run after each cross-fade, snapping it (worse with haste). Past its end the motion
continues from its loop point (retFrame), or holds when there is none. During
the game's cross-fade (two animations, their ratios summing to 1) each side is
blended at the game's weight, the game's own pose standing in for an unmapped one.
Each actor (render object) keeps its own pose, started afresh when the render object draws
another model or has not drawn for 6 game frames (`actor_of`), so nothing of a pose or tail from
before shows. A pause does not count: no game frame passes in it.

**Root motion.** Days' animations never move Roxas's root node (`roxas_R`; all
12 of def_hb's checked): their movement is on `Bip01`, and the actor's place is
the game's. KH2's bones carry the motion's travel themselves (P_EX110's R101,
R300-R304: bone 0 travels as far as PositionInfo says), and KH2 moves the object
by PositionInfo (`YS::MOTION::get_trans_direct`) while taking it out of the bones
(`MotionContext::negativeTrans`). So with `root_motion off` the port multiplies
the bones by the inverse of PositionInfo's matrix and places them on the root
node: the travel is drawn once, by the game. `on` keeps it in the bones. Not every motion agrees: B_EX170_LAST.mset's 01M (slot 152) moves its bones about 0.67 times as far as its root motion (158 of 238 cm at tick 40, 688 of 1026 at 60); why is not known (a scale of that model's, perhaps). A line's `offset` puts such a pose back. The
root node is the game model's first (Roxas's `roxas_R`, never animated), not
what bone 0 is paired with, so `kh2_0 Bip01` in `bones.txt` moves the body with
Days' hips in Days' animations without adding them to KH2's motions.

**Another model's mset.** A model can play an mset made for another model's
bones (the coat Roxas, N_EX830, on the street-clothes Roxas's P_EX110.mset):

```text
skeleton P_EX110.mdlx   # the model the mset was made for, beside this one
bone 0-3 0-3            # <this model's bone> <its bone>, or two ranges as long
ik 5 6 7                # a limb: upper, lower and end bone of this model
ik 111 112 113 133      # ... reaching where bone 133's bone carries the end
ik 14 15 16 lengths     # ... at the mset model's limb lengths and way (the knee bends as its does;
                        #     the two bones stretched along their length only, their children not)
```

The motion plays on the other model's skeleton exactly as it would there
(IKAdjust with that model's feet), then `kh2::Retarget` gives this model's
bones the pose: a mapped bone is turned from its rest as its bone is from its
own, its head where its parent carries it (this model's lengths; a root moved
as its bone moves); an unmapped bone (a coat, sleeves) stays at rest under its
parent. An `ik` limb is then bent at this model's own lengths so its end reaches
where the other model's end bone (or the `ik` line's fourth, a bone it reaches
with) carries this end's rest place, its middle toward where the other's middle
carries this middle's: the law of cosines about an up vector, as
`Motion::calcIKJoint`.

**Two skeletons.** `mset <file> own` and `motions ... at <slot> own` mark an
mset made for this model's own bones: its slots play on this model's skeleton
and are not retargeted, while the others play on the `skeleton`'s and are
(`own_slot`, `skeleton_of`, `pose_on_model` in `model_kh2_motions.cpp`; a track's player is
made anew when its slot's skeleton changes). So one model plays KH2's motions
made for it and another model's at once: the dual wield Roxas below plays
B_EX390.mset on its own bones and P_EX110's and GAMEOVER's retargeted. Without a
`skeleton` line every slot is the model's own, as before. A bone the other
skeleton has no match for can ride another of this model's bones as an own
motion holds it:

```text
carry 95 149 at 0   # bone 95 on bone 149, at its frame on 149 in slot 0's first frame
```

`kh2::Retarget::carry` then places it on that bone's posed frame (unscaled) in
every retargeted motion, its children with it, instead of by its own source or
parent; the slot must be an `own` mset's.

A bone that carries others (its children, its own vertices) must follow a bone
that moves the same body part. A bone no vertex follows can sit far from its
rest frame in a motion: P_EX110's hip bone 3 turns about 90 degrees from its
hips' mesh (bone 2) in idle, and its thigh's IK bones (7, 9) are built by the
IK solve; only its thigh skin bone 16 turns with the thigh. Mapped onto bone 3
(which carries its legs and coat), N_EX830's hips came out turned 90 degrees and
its legs twisted. So N_EX830's bone 3, hip joints and toe joints follow their
parents, its thigh follows 16, its ankle and foot 11; the rest of its table
(spine, arms by their own chains, hands, fingers, head, hair) pairs bones one
for one. Riding each bone on its own source instead (as if skinned to it) fixed
the hips but moved the hands and fingers and bent the sleeve cuffs, so the
placement stays by parents. Checked offline on P_EX110.mset's motions: the upper
body exactly as before the hips' fix, bone 3 turned as P_EX110's hips within
their 3.7 degree rest difference, the coat fixed to the hips, the legs at their
own lengths, the hip joints 5-6 cm from P_EX110's (13-16 before; the rest is the
root's place, kept as it was).

The hooded coat Roxas (B_EX390, as Days' hooded `roxas_ho_h` in `def_hho.p.z`)
has N_EX830's bones at the same rest places (all within 0.3 cm, the same
parents) but numbered apart: 273 bones, without N_EX830's hood (100-106), face
and hair (171-223) and 276-281, with two keyblades of its own (95-116). So its
files are N_EX830's renumbered: N 0-94 the same, 95-99 +22, 107-158 +15, 165-170
+9, 224-275 -29, 282-307 -35. Its drawstrings are its own (182-186, 187-191,
under the head's base, 176, hanging straight down a centimetre into the coat's
chest at rest); `tools/hd/kh2_models/graphics/ba/ch/ro/def_hho.p.z/mdl/roxas_ho_h.secondary.txt` hangs them forward
against a collider of their own over the chest. The keyblades are skinned to bones
96-105 and 107-116 alone and hang 60 cm beside him at rest; bones.txt's `hide`
over every height (`hide kh2_95 ... kh2_116 from 1000 to -1000`) drops their
triangles. Shrunk to a thousandth with `mesh_scale <bone> 0 0 0`, they still showed
in game as one-pixel lines.

A weapon with no bones of its own, skinned to the hand with it, cannot be hidden by
bone: `hide_mesh <index>...` drops whole meshes of the file, numbered from 0 in its
own order (B_EX400's knives are meshes 3, 5 and 4, 7, each on one hand alone, its
texture 3). Their vertices stay, as `hide` leaves them; what fits round the hand
(a `cuff`) takes only the vertices a drawn triangle uses.

A model that keeps two looks in one file switches between them by the game's
animation: `limit_animations <name|prefix*>...` names the animations of the second
look (a name, or a prefix ending in `*`), `limit_show_mesh <index>...` draws those
meshes only while they hold at least half of the game's pose, `limit_hide_mesh
<index>...` leaves those out then (B_EX160's berserk face and its eye piece, meshes
7 and 5, against the normal 4 and 6, in Saix's `b_sa_L*`). A first try read the
actor's limit block instead (its +0x22f8 in state 9, or 6 with flag 0x200, the test
`Ov033_UpdateGuardedSlots` keeps his berserk effect by): the face did not swap when
his limit started (in game), so it was taken out.

`limit_shapes <name|prefix*>...` counts the game's own shapes instead: the second look
shows while the game draws one of them (in that draw, `khdays_models_shape`). A model
that switches looks by its materials' alpha fits it: the DS sends no shape whose
material is fully transparent (`NNSi_G3dFuncSbc_MAT` sets the render state's flag 2,
`NNSi_G3dFuncSbc_SHP` draws only with `(flags & 0x303) == 1`). The boss Saix's body
(`Ms/53.p` model `016`) keeps his berserk head as the shapes `head_02_*`, their
materials `02_*` clear but in the material animation `016_B` (docs/RUNTIME_MAP.md,
section 22), so `limit_shapes head_02*` swaps B_EX160's faces with them.

A model the game hides by scaling it to nothing (its first node's axes all 0: the
boss Saix's claymore not shown, `Ov259_SwapShells`) is not drawn at all.

Its collar is skinned rigidly to the neck (175, from 133 to 145 cm, blended into
the hood's 178 only at the top), and P_EX110 turns its head 20-75 degrees on the
neck in its idles, all of it in bone 113 (111 and 112 stay still on the neck,
110). So 175-178 all take 113's turn (`bone 175 113` and so on; checked in game):
on 110, the hood turned that far off the collar. 176-177 carry the drawstrings:
left on 111-112, they turned with the neck while the collar turned with the head,
and the strings ran back along the neck before they fell. In bones.txt, 175 pairs with Days'
`Bip01_Head` and 176-178 have no pair of their own: they ride 175.

B_EX390 is also Days' dual wield Roxas (`ba/ch/r2/def_h.p.z`, `roxas_bf_h`), which
plays KH2's own motions for B_EX390 (`mset B_EX390.mset own`, 257 slots) as well as
P_EX110's (`motions P_EX110.mset at 1000`) and the game over (`motions
GAMEOVER.mset AK10 at 2000`, `ro_con00 2014`), those two retargeted as for
`roxas_ho_h`. Days' model (the game's animations `b_bf_*`) holds its keyblades at
`ro_h_L` and `ro_h_R`, not `ro_w_tg_*`. B_EX390's keyblades hang from bones 95
(left) and 106 (right), each blade along its bone's -x, the flat across z. In every
B_EX390 motion checked (slots 0, 1, 4, 5, 20), 95 rides the left weapon bone 149
and 106 the right one 222 rigidly (5.3 and 5.1 cm out, one turn throughout). So:

- `weapon ro_h_L 95 rotate 180 90 0` and `weapon ro_h_R 106 rotate 180 90 0`: the
  turn of the hooded model's `weapon ro_w_tg_R 222 rotate 0 -90 90` taken onto 106's
  axes, so Days' keyblade (along its +z, teeth +y) lies along the baked blade
  (along -x, teeth toward -y, where the blade reaches further: 25 cm against 15);
- `carry 95 149 at 0` and `carry 106 222 at 0`: in P_EX110's motions the keyblade
  bones ride its weapon bones (P_EX110's 63 and 172) at that frame (offline: 6.2
  and 5.5 cm from them in slots 0, 2, 8, 604, the frame on them B_EX390's exactly);
- bones.txt pairs `kh2_95 ro_h_L` and `kh2_106 ro_h_R` with `place ... ride`: in the
  game's own animations the bones take the game's weapon joints' turn, and their
  place moved by how far each KH2 hand is from the game's (on the nodes alone, his
  hands left the keyblades in a run). A placed joint holding
  its own node's weapon is turned at load so the `weapon` line's frame on it is the
  node's (`load_kh2_motions`: its correction N (W T)^-1, N the node's rest turn, W
  the joint's, T the line's). With the joint's own rest turn left in, a fade
  between a B_EX390 motion and a game animation spun the keyblades a whole turn:
  the joint's blend and the hold's turn toward the game's frame went opposite ways.
  Neither node is a paired joint's only paired child, so nothing above them is
  turned or stretched.

The left blade's turn is the right's, unchecked in game: Days' left keyblade may be
made the other way about.


**Weapons.** The game places what an actor holds on joints of its own model:
`Ov030_CreateActor` looks up `ro_w_tg_L`, `ro_w_tg_R` and `roxas_R` (actor
+0x514..+0x51c), and while the body is drawn `Obj_CaptureSelectedJointMtx`
(ITCM 0x01fffe68, a node callback) saves each one's current position matrix
(MtxFx43) at +0x528/+0x558/+0x588 (`func_ov022_0209c774`: the attachment for a
part's kind); the weapon models are drawn on those. A KH2 model's motions follow
the KH2 bones, not those joints, so `motions.txt` can name the bone instead:

```text
weapon ro_w_tg_R 172   # <the game's joint> <KH2 bone>
weapon la_h_L hand 127 # <the game's joint> hand <KH2 bone>: no bone of its own to hold it
```

`hand`: the game's frame for what it attaches to that joint carried by the KH2
hand as the game's hand node carries it (the bone and one paired joint above it
must be paired): KH2 hand x (game hand)^-1 x the game's frame. Held, it stays in
the KH2 fist in KH2 motions and the game's own animations alike. Sent away from the
game's hand (a throw), from 0.6 to 1.5 forearms off, it is only moved by how far
the KH2 hand stands from the game's, keeping the game's turn, so a knife metres away
does not swing round as the hand turns. Days' Larxene throws hers in her own
animations (`la_h_L`, `la_h_R` hang from her root); B_EX400 has no weapon bones.

`weapon <node> <bone> [rotate <x> <y> <z>] thrown`: held on the bone while the game keeps the weapon in its
grip (the node at rest in its hand node's frame, the hand the paired joint the bone hangs from), and, the further
the game sends it from there (0.6 to 1.5 of the hand's reach to the paired joint above it), the more it goes where
the game puts it, moved by how far the KH2 hand stands from the game's and turned as the game turns it, as a
`place ... ride` weapon bone does (`roxas_bf_h`'s 95 and 106). For a model with no weapon bone of its own to place:
P_EX030's 101, which holds Goofy's shield, carries his fingers. Days' Goofy keeps `go_h_R` within 16 cm of its grip
in every animation but `b_go_B007` (the throw, out to 1.7 m) and `b_go_D003` (53 cm).

Some players hold their weapon on no joint at all: the game draws it as an object of
its own on the player's base, its own animation keeping a joint of it on the hand
(Zexion's book, `ba/ch/ze/w_.p2`: root `ze_w_R` at the base, `ze_w00` exactly on
Days' `Bip01_R_Hand` at rest, the covers `ze_w00_L`, `ze_w00_R` under it; ov045
looks up no weapon joint). `weapon_model` puts it on a KH2 bone in KH2 motions:

```text
weapon_model ba/ch/ze/w_ ze_w00 94 hand 254 rotate -90 180 0 offset -9.5 -0.1 5.0
# <the game's weapon file> <its node that carries its place> <KH2 bone> hand <KH2 bone> [rotate] [offset cm, its own axes]
```

A model may have several `weapon_model` lines, one a node (each its own hand), and
`weapon_model <file> <node> weapon [rotate] [offset]` loads the node on the KH2 weapon's `weapon_motions` bone as the
body last drew it (`HeldWeapon::blade`: the `weapon` line's frame times `from_game` times the bone's pose, where a
`held ... body` weapon's bone is drawn), times the line's turn and offset (about and along that bone's axes), its own
scale kept: what rides the KH2 weapon rather than the hand, through every turn of its motion. The game's weapon frame
(`HeldWeapon::frame`) would not do: under W_EH000's held pose its axes are not the keyblade's (first try, user: the
sword through his head in the run). The boss Riku's energy sword (Ms/54.p's `B13E011`, node `EF_B13E01`) lies on his
sword's grip `wA` within 1.5 cm and 2 degrees in all 30 of his animations, its blade along +z; on W_EH000's bone 2 the
keyblade's blade runs along -x (its keychain, bones 3-11, along +x), so `rotate -90 0 90` (checked in game). Named by its child, not `Dummy03`, which another effect of the file (`B13E002_03`) also has.

The KH2 bone may be left out (`weapon_model <file> <node> hand <bone>`): the weapon is
then carried by its hand alone, in KH2 motions too (below). Xaldin's two lances are
the nodes `xa_w_L` and `xa_w_R01` of one model (`ba/ch/xa/w_.p2`'s `a` models), each
on its own hand; KH2's six lances float behind him and none is held.

The node may be several names separated by commas, any of them matching: Demyx's
sitars (`ba/ch/de/w_.p2`) name it `de_w00`, or after the model on de_w01200,
de_w02400, de_w07300 and de_w07320. The `hand` need not be a hand: any KH2 bone the
weapon is measured on (Demyx's left hand, which carries KH2's sitar, bone 264 from the
root, most steadily).

When the `hand` is paired with a game node, the game's own animations move the weapon
too: its place is carried by the drawn KH2 hand as the game's hand node carries it
(`hand × game hand⁻¹ × weapon`), since the KH2 arms reach elsewhere than Days' (Demyx's
shoulders stand 8 cm higher, his arms 6% longer: the sitar sank below and behind his
hand, by a different amount in each animation). As `weapon ... hand`, from 0.6 to 1.5
reaches (the hand to the paired joint above it) away from the game's hand only the
hands' offset moves it. That carried place is also the game's grip a fade starts from.

While a model of that file with a node of that name is drawn (its body drawn within
the last second; the file's pages, effects and swing traces have none, read from the
model's node dictionary at `NNSG3dResMdl` +0x40), that node's matrix is loaded where
the game has just placed it (`NNSi_G3dFuncSbc_NODEDESC`, `khdays_models_node_placed`:
after the joint is sent, before the matrix is stored for what hangs from it, in the
space `khdays_models_node` reads). Both grips are read on the body's `hand` as drawn:
the game's, from that matrix, and KH2's, the bone on the hand as the KH2 motions alone
pose them (`play_kh2`, each pose by its own share), times the line's turn and offset.
The node goes on the hand by the two mixed by the KH2 motions' share, its own scale
kept, so a fade turns it once from one grip to the other. Tried first and dropped:
the bone's frame from the mixed pose (an unpaired bone swings between the motion's
place and where the game's pose leaves it: Zexion's book's rest, 2.3 m up), and
rewriting the node's result in the joint send (its space taken from the draw's start
matrix, it landed 1.5 m off, and one cover, which restores the node's stored matrix,
stayed with the game's).

A hook after the save hands the port the matrix; at the body's draw end it is
written over with the bone as drawn (its joint's skinning matrix times its rest
pose: the KH2 motion, or the game's pose for an unmapped animation), in the
nodes' space (DS fixed point, the same layout). It is turned as the game's
own saved matrix is by the game's own animation's share of the pose
(`attached_frame.h`): in an unmapped animation the weapon keeps the game's grip
at the bone's place, in a KH2 motion the bone's frame and the line's turn, and
across a fade between them it turns from one to the other. KH2's grip (the bone
and turn) is not Days': the KH2 hand follows the game's hand, but Days holds its
keyblade turned against it, and in `b_ro_D002` (`ba/ch/ro/ma1.p.z`, fire cast in
the air) a blade Days points straight ahead pointed about 45 degrees up. The weapon
bone itself never turns against the hand in P_EX110's motions (0 degrees in all). The weapon's root sits on the
bone's frame, as KH2 attaches one: right for a KH2 weapon model; a Days weapon
model, made for Days' joint, may sit turned. A KH2 weapon's rest pose is not
its held one: W_EX010's bone 0 rests 1.2 m from its origin, turned (0, 270,
270 degrees), and every motion of W_EX010_RX.mset puts it within 6 cm of the
origin nearly unturned (123-147 degrees from rest), so the weapon is drawn right
only while its own motion plays (its slot matching the body's: R000 at 0 in
both). A weapon drawn before the body in a
frame takes the last frame's place, as in the game. Joints without a line keep
the game's place; the line works without an mset.

`weapon ro_w_tg_R 251 rotate 0 -90 90` turns that frame (degrees about the
bone's own x, then y, then z) for a Days weapon. KH2 attaches a weapon to the
bone `PARTY::hand_to_bone` names (`YS::WEAPON::WEAPON` 0x4bb468: `OBJ::attach`
on it, the weapon's mset synced to the body's), so a KH2 keyblade's own frame
is the bone's. Days' Kingdom Key (ro_w00600, a textured card) runs along its
+z from the grip (tip 0.83, handle end -0.17; teeth toward +y, from its
texture's opaque texels); KH2's (W_EX010, bone 0's frame) runs along +x (tip
78 cm), teeth toward -y, flat across z. The turn taking one onto the other,
Days x to KH2 +z, y to -y, z to +x (`rotate 0 -90 180`); of the 24
axis-aligned turns it lands the Days blade nearest KH2's (5.2 cm mean, a card
against a solid blade; teeth the other way 6.3 cm, every other turn 7-21). In
game that held the blade 90 degrees off in its own plane (pointing at the floor
in the battle idle, where bone 251's z faces the camera), so the frame KH2
holds its keyblade in is not bone 251's own: a further -90 degrees about the
bone's z (`rotate 0 -90 90`) puts the blade along the bone's -y.
Which bone `hand_to_bone` names for N_EX830 (its skeleton table) is not read. KH2 also turns
its keyblade in the hand per motion (the weapon mset's bone 0: 15 degrees about
the blade's flat normal in W_EX010_RX's slot 0, 40 in slot 2).

`weapon_motions <mset> <mdlx> <bone>` gives the held weapon those turns: each KH2
pose of the body plays the same slot of the weapon's mset at its time, on the
mdlx's bones, mixed by the same weights (KH2's weapon mset is synced to the body's:
W_EX010_RX's 819 slots are P_EX110's, its 42 motions the same names and lengths;
the five body slots without one, 6, 10, 218, 534 and 558, play while the keyblade
is put away). `<bone>` is the weapon itself: W_EX010's bone 2 carries the blade's
834 vertices, 3 the keychain's ring, 4-10 its links and 11 its token (bones 0 and 1
none; an mdlx's palette entry 0 is an identity, so entry n is bone n-1). The weapon
is drawn at the `weapon` line's frame times its blade's turn from its held pose
(slot 0's first frame), so in KH2's idle it is the line's turn alone. A slot the
weapon has no motion for, and the game's own animations, count as Days' hold
(their share of the pose held as the game holds it); without the line nothing
changes. A replaced weapon model whose `bones.txt` says `held <joint>` has its
bones from the root to that joint placed from the same pose and the bones under it
carried (W_EX010 as `w_.p2#0/mdl/ro_w00600.mdlx` with `held kh2_2`, its keychain in
its own `.secondary.txt` as a chain); a weapon model drawn before its body takes
the last frame's pose, and one whose body has not been drawn for a second stands
as the game's nodes place it. `held <joint> rest` needs no motions, for a weapon
made at rest where the bone holding it is at rest (measured: W_EX010's, _10's and
_20's bone 2 and B_EX390's 95 and 106 have one head and axes): it moves as that bone
has moved from rest, under the game's animations too, as `place` keeps those bones
on the game's weapon joints. The log says so if the two rests differ. `held <joint> rest
<x> <y> <z>` gives the turn into the game's weapon frame itself, for a cutscene's own
object, which no `weapon` line holds and which need not be in a hand: it moves as
the game's model moves from rest. Days' own keyblade, unreplaced, gets the turns
through the frame it is drawn at; dumped to glTF and put back as the mod its
keychain (one bone, `ro_w_01` at the handle's end, under `ro_w_00`) can be
simulated as well.

`held <joint> turn <x> <y> <z>` is `held <joint>` for a model made in other axes than the weapon whose motions
pose it: its joint's rest frame is turned (degrees about its own x, then y, then z, as a `weapon` line's) into the
weapon bone's before the pose places it (`Model::held_onto`, between the pose and the joint's inverse bind).
Goofy's F_TT150 (`go_w01600`) stands at the origin, its face turned 45 degrees to +x+z and its wide end up, where
W_EX030, whose mset poses it, lies flat at his hand, face down; `turn 135 0 90` puts F_TT150's face along W_EX030's
bone 2's x (its centre 10.0 cm out, W_EX030's 10.9) and its wide end along that bone's -y, up in his idle.

`weapon_motions <mset> <mdlx> <bone> days <x> <y> <z>` draws the game's own weapon, and any model made in its axes
(no `held`, or a `held` joint not named `kh2_<n>`, such as a glTF's `Master`), on the weapon bone where the KH2 weapon
itself is drawn, turned so from the bone's axes (`hold` in models.cpp: the body's frame times the bone's pose times the
turn). Without it such a weapon goes on the `weapon` line's frame moved as the bone moves from its held pose: in the
idle on the hand bone, 5.9 cm from W_EX010's bone 2 and turned off it (seen in game: Days' own keyblade and a mod's
glTF `ro_w18600` off centre and turned, W_EX010 right). KH2's keyblades share one skeleton (W_EX010, W_EH000, W_EX200:
bones 0-11 the same, the blade along bone 2's -x, the keychain along +x), and Days' keyblades run along +z from the
grip (Days' Kingdom Key's cards cross on that axis), so the HD pack gives Roxas and Riku `days 180 90 0`, the cutscene
keyblades' `held kh2_2 rest 180 90 0` (the turn is its own inverse). Not Mickey: his `weapon` line's turn differs
(`90 -90 0`), so his Days keyblade is made in other axes. Checked in game on Roxas (Days' Kingdom Key and `ro_w18600`
held as W_EX010). The log says when `held` names no joint of the model.

`held <joint> body` is `held <joint>` for a weapon the game draws somewhere other than the frame the body's `weapon`
line gives it: the joints go on that frame (`HeldWeapon::frame`, the last `hold` of the body's draw) instead of the
model's own root. The boss Riku's sword object (Ms/54.p's `B13_02w`, `Ov260_Construct`'s +0x390 part) is drawn at his
base, its own animation keeping its grip node `wA` on his right hand (offline: 7.4-11.1 cm from `Bip01_R_Hand` and at
most 6 degrees off one grip in all 30 of his animations; nothing reads `sa_h_R`, the node under his hand that his
`weapon` line names). So his KH2 hand holds his keyblade (W_EX010_20, posed by W_EH000.mset) as the player's does, its motions and
keychain included. The model is drawn only while its body is: the body must have drawn since the
model's draw in an earlier game frame (`hold_current`, either draw order), so when Days stops drawing him (his burst,
`Ov260_BurstEntry` to `Ov260_SettleTick`) the keyblade goes with him instead of staying on his last hold, and comes
back with him rather than at his old place. A `weapon_model ... weapon` node (his energy sword's) is placed by the same
rule, and a KH2 effect along it (`node`) is drawn only on a node placed in the latest frame drawn.

### Weapons from a body

The Organization's battle weapons (each `ba/ch/<xx>/w_.p2`'s w00600 entries, Roxas's excepted) are drawn as their KH2
bodies' own weapon meshes: the body's whole file as the weapon's `.mdlx`, everything else hidden (`hide_mesh`). Four
`bones.txt` lines place them (parsed in model_bones.cpp, resolved in model_load.cpp's `resolve_held`, drawn by
models.cpp's `hold_on_bone` and `lay_on_nodes`):

- `held_by <KH2 bone> <joint> [rotate <x> <y> <z>] [offset <x> <y> <z>]`: drawn on whichever hand holds it, with each
  hand's own joint. A body records every weapon node it places (`Holder::bones`: the node, its KH2 bone and the turn
  from the game's frame to that bone's), and the model takes the record nearest its own root, so a model drawn in both
  hands finds each hand. A `weapon` line's record is its KH2 bone; a `weapon ... hand` line's is the hand, its frame
  measured from the two rests (the node's rest frame in the hand's). The named joint goes on that bone turned by
  `rotate`/`offset` (the joint's frame in the bone's; degrees and cm, as a `weapon` line's), its subtree carried; the
  meshes under the other `held_by` joints are not drawn in that hand (`Model::mesh_off`). Each draw of the model (the
  game's render object) keeps the node it was last on (`Model::held_node`): drawn away from every hand (a thrown
  chakram) it stays with the hand that threw it, not the nearest. `follow <KH2 bone>`: in the body's KH2 motions the
  joint goes where each motion playing puts that bone in the hand (its own poses, before the limbs reach the game's
  nodes: `Holder::kh2_poses`, from play_kh2), mixed by their shares with the line's turn at the game's animations'.
- `lay <joint> <game node> [rotate ...] [offset ...]`: the joint and its subtree on one of the game's own weapon nodes
  (the node's frame as drawn times the turn, then `scale`), for weapons the game moves node by node (Xaldin's lances,
  Luxord's cards, Zexion's book). Lines may lay several joints on one node.
- `pose <file>.mset <slot> [<tick>]`: what a `held_by` or `lay` joint carries is posed as that slot of the KH2 file
  (in the model's folder, evaluated once on load) instead of at rest: Zexion's book shut as his walk holds it. A later
  `lay` of a joint under an earlier one's places it on its own node, so a posed part can follow another node (the
  book's halves on Days's covers). `body` after it: while the body holding it plays KH2 motions, the first `lay`'s
  joint and those under it are posed on that line's frame as the motions pose them (each motion's bones in the
  holder, `Holder::kh2_poses`), mixed with the lines' pose at the game's animations' share (`lay_on_nodes`).
- `hide <joint>... along x|y|z from <top> to <bottom>`: `hide` on another axis of the model's space at rest (the
  default y), for parts of one mesh side by side (Larxene's four knives, one mesh).

| Days model | entry | KH2 | Placed |
| --- | --- | --- | --- |
| `ax_w00600` | ax #0 | B_EX110 meshes 3, 4 | `held_by 147 kh2_148 follow 148`, `held_by 234 kh2_235 follow 235`: each hand its own chakram (the `weapon` lines' bones) |
| `de_w00600` | de #0 | B_EX120_HB 3, 6 | `lay kh2_264 de_w00`, the inverse of the body's `weapon_model` turn: KH2's place in KH2 motions |
| `la_w00600a` | la #0 | B_EX400 3, 5 (left), 4, 7 | `held_by 127 kh2_127`, `held_by 188 kh2_188` on the hands carrying `la_h_L`, `la_h_R` |
| `la_w00600b` | la #190 | B_EX400 3, 5 | the second left knife (model z -4.1 to -2.4; the others hidden by two `hide ... along z`), laid on `la_w00600` handle end first, `scale 1.7185` to Days's 32.6 cm |
| `le_w00600` | le #0 | N_CM020_BTL 3 | `held kh2_227 rest` |
| `lu_w00600a` | lu #0 | B_EX150 4-8 | five cards laid on `lu_w00a` as its picture fans them (below), `scale 0.0919` |
| `lu_w00600b` | lu #80 | B_EX150 4-8 | one card on each `lu_w00b00`-`04`, `rotate 90 0 90` (`lu_w00b00`'s `90 0 -90`), `scale 0.0919`, `game_visibility nodes` |
| `ma_w00600` | ma #0 | N_CM000_BTL 4 | `held kh2_258 rest` |
| `sa_w00600` | sa #0 | B_EX160 10-13, 16 | `held kh2_379 rest`; calm 10-12, `limit_shapes big` shows 13 and 16 for 12 (`W00`, `W01`'s meshes) |
| `ve_w00600` | ve #0 | N_CM040 3 | `held kh2_156 rest` |
| `xa_w00600a`, `b` | xa #0, #80 | B_EX130 lances | 311, 313 on `xa_w_L`, `xa_w_R01`; 311, 309, 313, 315 on `xa_w00`-`03`, `rotate 0 -90 90 offset 0 0 -1.8` |
| `xi_w00600` | xi #0, #80 | B_EX140 9-24 | `held_by 191 kh2_232`, `held_by 118 kh2_237`, both `rotate 0 0 -80 offset 10.6 0 2.0`, each `follow`ing its gun bone |
| `ze_w00600a` | ze #0 | B_EX370 5, 6 | shut (slot 1, `body`): `lay kh2_94` on `ze_w00`, the right half (96, 98, 101) on `ze_w00_R`, the left (106, 108, 111) on `ze_w00_L` |
| `ze_w00600b` | ze #80 | B_EX370 6 | the two single leaves, shut: the right one with 94 on `ze_w00_p01`, the left (111) on `ze_w00_p02` |

Measured (offline, from the mdlx and the studio's glTF of each Days model; KH2 PC data, little-endian):

- **Xigbar.** KH2's grip is the gun bone at (10.6, 0, 2.0) cm in the hand's frame, turned -80 degrees about z (his
  00A and 01A; gun A, 231-235, in hand 191, gun B, 236-240, in 118). B_EX140 rests the guns in front of him, not in
  his hands. Each rod (235, 240) hangs under its gun and rides it at rest, out in front, as Days's barrel (node
  `xi_w00600b`) rests. Nothing in the decomp names that node and the entry has no animation, so it stays at rest.
- **Xaldin.** Each lance runs along its joint's x from an asymmetric blade with its point at -205 cm to a star at
  +169 cm (the star a mesh of its own, 10, 12-14, 16, 17); its blade is flat in x-z, the hook at its foot toward -z.
  Days's picture puts the star at v=0 (the node's +z), the point at -z, the hook toward +y. Both shafts are half the
  lance, so the joint (KH2's shaft's middle) goes on the node (Days's shaft's middle, 1.8 cm off). KH2's size, 3.74 m
  against Days's 2.86 m. `xa_w00600b`'s glow shapes (material 1) are not drawn.
- **Luxord.** A card's joint has x along the card to its top, its face (plain, the HD page `-6`'s left half) on -x and
  its back (the pattern) on +x. Days's `lu_w00600b` cards have their top on +y, face on -z and back on +z; both backs'
  pictures run the same way, so the turn is unambiguous (0.1 cm). `lu_w00600a` is one 25 cm square with a picture of
  five fanned cards (backs on +z, faces on -z). Five same-size cards about one pivot were fitted to the picture's
  opaque area (IoU 0.97): turned 0, 16, 27, 52 and 79 degrees, 18.7 cm tall, the same as the b cards. Each is laid
  there 0.4 cm behind the one before (the maintainer's spacing). Days's card page (`lu_w00a`, 128 by 128) and KH2's
  (B_EX150's page 4) are laid out alike, face on the left half, back on the right, the back's spike at the top (the
  small v). `lu_w00b00`'s picture lies half round on its node (its top at the node's -y, the other four's at +y), so
  its KH2 card is laid `rotate 90 0 -90`. Checked posed with the studio's loader (`load_game_model`,
  `pose_game_model`): in the guard (`b_lu_Ca003we_b`, w_.p2 entry 221, frame 14) `lu_w00b00` is the centre card, all
  three shown pictures upright; KH2's picture top and right on each card then point as Days's (the old turn gave -1 on
  both for that card); `b_lu_B005we_b` frame 18, all five shown, the same. The guard's visibility (BVA0) hides
  `b03` and `b04` there, left lying on the floor (y 0): hence `game_visibility nodes`.
- **Larxene.** B_EX400's four left knives fan in 127's x-y plane, the second nearly along x, each in its own band of
  model z.
- **Zexion.** The book is bones 93-113 under the spine 94 (its middle; the book 37 cm tall): right half cover 96-97,
  pages 98-100, leaf 101-103; left half 106-107, 108-110, 111-113; the spine's back 104-105. At rest and in his idle it
  is open (covers 115-120 degrees apart); his walk (slot 1) holds it shut, every leaf closed. Days's open book
  (`ze_w00600b`) is two two-sided pages (38.8 by 24.5 cm), each on its own node hinged along x, top at +x: `ze_w00_p01`
  the right page, `ze_w00_p02` the left. At rest they lie together; `b_ze_D001we_b` and `D002we_b` turn p02 off p01
  about the hinge (up to 125 degrees) and scale them (2 times, then 0.02 to hide); the magic sends several out at once
  while the book in his hand opens, so these draw KH2's single leaves alone (mesh 6), one on each page. The book in his
  hand (`ze_w00600a`) has its covers on `ze_w00_L` and `ze_w00_R`, both on one hinge along `ze_w00`'s x at (7.4, 0,
  -5.0) cm; Days's own animations (w_.p2 entry 220) turn them apart about it: the idle 85 degrees (L +45, R -40), the
  walk and the attacks shut, others up to 160. R opens toward `ze_w00`'s +y, where KH2's right half lies.
- **Saix.** Days's `small` head (54 cm long) is B_EX160's meshes 10-12, its `big` head (103 cm) 10, 11, 13 and 16: 13,
  the inner eight-point ring on its own glowing page, is the berserk head's, not the calm one's.
- **Axel.** In every motion 148 sits on 147 turned 16.7 degrees; 235 sits on 234 at rest.
- **Xaldin, in Days.** Days's own lance animations (`b_xa_A000we_a` and the rest) hold the left lance in front, point
  forward and down, and the right lance behind his back, level, across to his left: one is reversed in Days itself.

`game_visibility off` draws the model even when the game's visibility animation (its BVA) hides every shape of the
game's model, its nodes still placed (`khdays_models_draw_end`: a mod's model is otherwise drawn only when the game drew
a shape of its own). Days hides the boss Riku's sword object once he powers up (`B13_02w_002`, 91 frames, played on its
track 1 by pose 0xc in `Ov260_SetPose`, hides nodes 1-4 by its end; pose 0x1e plays `_001` again), his energy sword
(`B13E011`) taking its place; with the line his KH2 keyblade stays, the energy sword's KH2 effect drawn along it.

`game_visibility nodes` hides part of the model instead: a mesh placed by a `lay` (the last line its joint hangs under)
is not drawn while the game draws none of the shapes on that line's node (`Model::lay_lists`, the shapes the draw sent
counted in `khdays_models_shape`), so a node the game's visibility animation hides takes its laid joint with it
(Luxord's cards). A lay on a node with no shapes of its own is always drawn. The game's own gate: the SBC NODE
command sets the render state's bit 0 from the visibility animation, else the node's default
(`NNSi_G3dFuncSbc_NODE`, `BlendVisibility`), and `NNSi_G3dFuncSbc_SHP` sends a shape (reaching the hook) only when
`flags & 0x303` is 1; a game mesh's `node` is that last NODE command before it.

**Fingers under the game's animations.** Days' models have no fingers, so a
KH2 model's unpaired bones ride their parents at rest (an open hand) whenever
the game's own animation poses it. `ds_pose` lines in `motions.txt` turn them:

```text
ds_pose 2 135-156 252-273                  # as mset slot 2 (frame 0) turns them
ds_pose 30@12 141-156 for b_ro_A005         # another slot's frame for one animation
ds_pose rotate 0 0 20 252-257 for b_ro_e000  # or degrees about each bone's own axes
ds_pose 256 171-175 183-212 limit            # only while the limit look is drawn
```

`limit` lines apply only while the model's limit look is drawn (`limit_animations` / `limit_shapes`, as the meshes
switch), over the other lines; out of it they are left out. The boss Saix's berserk hair: in B_EX160_2's berserk idle
(slot 256) his spikes stand turned 35-90 degrees from his calm idle's, nothing lengthened (measured with the replay's
bones), so `ds_pose 256 171-175 183-212 253-271 limit` gives the game's own animations that shape in berserk, all but
his five long back strands and the two locks by his face (strings, user).

Each bone takes its turn from its parent as the slot's pose (through the bone
map) has it against rest, about its head; the game animation with the most
weight that plays no KH2 motion picks its own lines, else the default's (lines
without `for`; later lines win). It changes only the game's share of the pose:
a KH2 motion's fingers are its own. Bones paired with a game node in
`bones.txt` take only `rotate`, on top of the turn their node gives them (a slot's
pose would fight the node): riku_h's `ds_pose rotate 0 0 -30 2 for b_ri_Ca000
b_ri_Ca001` turns his pelvis back under him in the game's glides, where the game leans
its upper spine back 33 degrees further than in its idle and the pelvis tipped forward
30-36 degrees on the lumbar bone (the run's -26), arching his back and standing the
coat out behind the seat; the hips' children (the thighs) go where it carries them.
The same turn, each animation's own, brings the pelvis's tilt on the lower spine (the bone
paired with `Bip01_Spine`, against the model's KH2 idle) to about +3 degrees in the game's
run and glides wherever it was over +10, for every coat model but xaldin_h (his `spine ...
hips` places the pelvis after it), demyx_h (set up as before all
of this: user) and larxene_h's hover (she looked worse turned: user): up to 63 degrees in roxas_bf_h's forward glide (turned 66). It costs feet
through the coats in some glides, where the coat ignores the feet or nothing covers the toes
(SECONDARY_MOTION.md).

**Hands that respond.** `hand` lines in `motions.txt` pose the fingers each draw
under the game's own animations (a KH2 motion's fingers stay its own), move the
hand out of the body and the room, and rest it on what it presses. They win over
`ds_pose` for the bones they name (`model_hands.cpp` `pose_hands`, the maths in
`hand_pose.h`):

```text
hand 250 229 252-273 back 0 0 -1   # hand bone, forearm bone, fingers; `back`: out of the back of the hand, its axes
hand_bend 10 45                    # the open pose's share of the wrist's bend back, degrees
hand_fist 1.5 3                    # the fist's share of the hand's speed against the body, m/s
hand_walk 2 0.45 0.85 0.8          # the fist's share of how fast that bone travels: from, to, the most it gives
hand_contact 0.07 0.13 0.8         # the palm's distance to a surface for the flat pose, all to none; most speed
hand_grip_fade 0.15                # seconds for the grip to close or open
hand_lag 0.6                       # of the wrist's turn the fingers lag by
hand_finger_link 0.8               # how much of a finger's opening for collision each beside it takes; 0 each alone
hand_body 98 axis 98 166 margin 1  # a part of the body: the bones carrying it, its axis, a margin in cm
hand_pose fist rotate 2 80 -3 259  # relaxed|open|fist|flat|grip: degrees about the bone's axes, x then y then z
hand_anim fist both e_rox_911a     # one animation's pose whatever the rules say (the grip still wins)
```

A bone a pose does not list is at rest in it. Later poses win over earlier ones by
their shares: relaxed, open, fist, flat, grip. On e_rox_hb the poses are means of
frames of KH2's 191 loose cutscene motions (`.anb`: a BAR holding one motion, not an
mset's entry), and the grip is P_EX110's battle stance on the keyblade (slot 0). What
those motions show, over 28,940 hand frames: fingers curl a median 120 degrees (the
sum of a finger's three joints), 68 past a 50 degree bend back, and 200 above 2 m/s
of hand speed. Their resting hand curls more toward the little finger. The right hand's turns are the
left's with x and z negated. Measured on Days' side, over the scenes recorded: walks travel about 1
m/s (`e_rox_908a`-`910a`), runs about 5 (`e_rox_911a`), shuffling steps under 0.5.

The bend is read from the forearm's direction in the hand's axes (+x along the
fingers, checked on N_EX830: bones 134 and 251 lie along it), so only a bend toward
the back of the hand counts: not one toward the palm, one sideways, or a twist about
the forearm. N_EX830's left hand has its back along +z and its right along -z (from
the fingers' curl in the grip).

The grip takes over while something is attached to the hand. The game has one
place for that: `SceneNode_AttachToModelJoint` links a child under its parent's
scene node by a joint name, and `Ov023_CmdAttachWeapons` and
`Ov023_Cmd_ParentEntityToEntity` (the event script's commands) both go through it.
A scene node (a drawn object's render object at +0x20) has its parent at +0xbc,
first child at +0xc0, next sibling at +0xc4 and joint at +0xc8. A child counts while
its own render object was drawn in the last 6 vblanks. Its flags are no guide: the
byte `Render_DrawViewLists` tests (the entity's +8, bit 8) read 7, clear, on every
attached child recorded over 58 scenes, drawn or not, so why that draw path passes it
is not understood. The joint is on a hand when it is that hand's game node or under
it, or when a `weapon` line puts it on a bone under the hand's. `ro_w_tg_R` is a
child of `Bip01_R_Hand` (on roxas_b_h, session log; not read off e_rox_hb's own
nodes).

Contact: the room's collision (the cloth's, `gather_room`) holds the bed, as floor
faces. A face counts when it lies straight under the palm (within 4 cm of the
palm's foot on its plane: nearest by distance took a pillow's or the bed frame's
height, and the hand jumped 4.6 cm), the palm faces it and the elbow is in front of
it. Once found it is kept 3 cm further and at a lower facing, and its plane eased
over 0.12 s, so the hand glides over a step. The hand then turns at most 50 degrees
onto it and its palm's middle comes to 2.2 cm over it.

The push: the wrist moved out of the body's parts and the room, onto a surface it
rests on, on a critically damped spring (22 per second), the upper arm and forearm
bent to reach it at their own lengths and the hand moved whole. So it may lag what
pushes it for a moment. A part of the body (`hand_body`) is how far its vertices
reach by distance along an axis and angle round it, ten stations of sixteen, so the
chest is its own shape and not a capsule; a point passing its end comes out without
a jump. Each finger opens toward the flat pose as far as it must to clear them, found
by bisection, from 0.9 cm off the body's own surface (the parts' margins are the wrist's:
with them, a hand hanging by the thigh stood open, 0.33 on average in `e_rox_951`, now
0.02). The four fingers give way together: each opens at least `hand_finger_link` (0.8)
per finger of what the others need, the thumb alone, so one finger is not left curled
while the next lies flat. Each opens from its own curl, so they keep their differences,
and with nothing in the way none opens. Eased both ways (0.06 s opening, 0.2 s closing).
It stays in the grip while the hand holds something. The fingers lag the wrist's turn
and the hand's travel by up to 14 degrees, the index first.

Not covered: `Ov023_Cmd_AttachEntityToEntity` hangs an actor off a parent's track
by its position alone, with no scene link (`Ov023_ActorFollowParent`), so it does
not count as held; whether a cutscene uses it for something in a hand is not
checked. A prop only animated near the hand is not attached either. The other arm is
no part of the body here. Checked by numbers, not by eye: a headless run's shots leave
out replaced models. Last measured on 5 scenes (the bed's and the ice cream's); before
the smoothing, one deep frame of 17 cm was left unexplained.

`KHDAYS_TRACE_MODELS=1` logs each hand's bend, shares, hold and push twice a second, and
names a joint something is attached to that is on no hand.

`swing <joint> <by joint> <frame joint> [<share>]` in `bones.txt`, beside `twist`: the
joint and the joints under it swung about its head by a share of how far the other
joint's x has swung off where `frame` would carry it. e_rox_hb's cuff roots tilt 0.7
with the hand (`twist` alone leaves them straight on the forearm as the wrist bends).

**Cuffs.** N_EX830's and B_EX390's sleeve cuffs are fitted round the hand each draw,
not simulated (`model_hands.cpp` `pose_cuffs`, the maths in `cuff_fit.h`):

```text
cuff kh2_116 kh2_133 kh2_117 kh2_126 kh2_123 kh2_120   # root, hand, the four flaps in order round the ring
cuff_fit 0.3 20 0.72 0.35 0.62 0.74 2                  # for all a model's cuffs
```

A cuff fits round the hand's drawn vertices: those of a `hide`n weapon baked into the hand stay in the mesh, and
N_CM000_BTL's scythe (1101 of them, 2 m long, under the right hand) threw its right cuff open in his own motions.
The fit opens each flap from its rest on the root; a KH2 motion that flares the flaps itself (his own, the right up
to 58 degrees; B_EX390's, up to 75) has them opened twice. `cuff_motion_flaps off` puts them back at rest first, so
they fit as in the game's own animations (marluxia_h; roxas_bf_h keeps them). The motion's scale stays: each bone
goes back on its parent as at rest, each axis scaled as the motion scales it against its parent (N_CM040_BTL's idle
shortens Vexen's 27 cm flaps to 0.41 of their length, its walk to 0.7: reset whole, they hung at full length). A
parent the motion flattens to nothing on an axis gives no ratio there (under 0.01: the bone keeps the parent's), and the
ratio is at most 2: B_EX150's walk scales Luxord's left flaps' y and z to 0.00, and flat against flat mid-blend made
the ratio about 10^4, a flap a kilometre long (the replay, a fade from his idle into slot 1).

A flap whose bones all stand at its hinge (B_EX400's: one bone each, its head the
root's, no tip bone) ends its last bone's own length along that bone's x (KH2's
`kn::ModelHRC` scale w, bone +0x1C: 7.3 cm there; B_EX390's 5.94 matches where its
tip bone stands, 5.91), with no tip of its own to bend.

`cuff_fit`: clearance (cm), most open (degrees), shortest (of a flap's length), how much of
a flap's opening its neighbours take, where along the cuff a point starts being cleared
by shortening and where only by it (of its length), most slide (cm).

`cuff_thumb <more clearance cm> [<most open degrees>]` tunes the last
flap of each `cuff` line, the thumb's tab, alone: its neighbours copy none of it. Clearance
counts by how much of a point's surface the tab carries; most open 0 or left out is
`cuff_fit`'s. Over 3 scenes on e_rox_hb, `cuff_thumb 0.5 28` took the tab's mean opening from
9.3 to 12.0 degrees with the others unchanged, and the hand through the cuff from a median
0.43 cm to 0.33 (99th percentile 1.27 to 0.96).

`cuff_pose` gives the cuff an authored pose for a hand bent up, toward the back of the hand,
blended by how far it is bent, with the fit answering what is left on top:

```text
cuff_pose 110 2.66                              # the hand's bend the pose is for, degrees, toward each cuff's third flap; its pivot, cm
cuff_pose_bone kh2_244 0 0 68.3 0.69 1 1        # a bone's turn from its parent there (x y z degrees, as `hand_pose`) and scale
swing kh2_233 kh2_250 kh2_230 0.8 kh2_240       # the root swings for every bend but toward kh2_240, which the pose answers
```

A bone's change is its rest turn and scale against its parent's, so children ride it and a
scaled parent carries them in. Its share is the hand's bend in the plane toward the third
flap, as measured in the root's frame, over the pose's bend: 0 for a hand bent the other
way, held at all of it past that, eased by a critically damped spring. The surface is baked at six even shares; each draw fits on the two either side and mixes their answers, and each flap
opens from where it stands there, so nothing is corrected twice. Lines for a joint a model
lacks do nothing; bones with no line keep their rest place but ride their parents.

With a `cuff_pose`, the hand's `flat` pose is the fingers at its full bend: over the last tenth of the
way they go to it by the bend alone (`cuff_pose_straight`, not while gripping). Below that, the bend
brings in the `open` pose, and only contact straightens the fingers toward `flat`: the palm's nearness
to a surface, and each finger opening to clear what it would go into. The `open` installed is halfway
from `flat` to `relaxed`, slerped per bone.

A `cuff_pose_bone` also takes the root and the root's parent, the sleeve's ring (kh2_232, kh2_115),
which holds the coat's forearm from a head far up the arm: scaled along its x, it shrinks the forearm
and brings the cuff up with it (0.67 takes the root 4.9 cm up). Its change goes on last, in its own
frame, since `swing` turns the root apart from it.

Over the last quarter of the way to the pose (`cuff_pose_hold`), what moves the cuff and hand on
top of it fades out, so at the full bend the pose shows as authored: the cuff's fit and sway, and
the fingers' fists and lag. Nothing then clears the hand, so what clips there stays, and past the
full bend it stays so. Hands in the recorded scenes bend up to 108 degrees.
Still on top:
`twist`, `swing` to the side, the grip when holding, animation overrides, and the surfaces' turn.

The pose covers one direction. A hand bent palm-down or sideways keeps the `swing`: without
it, about a quarter of the frames over 4 scenes were palm-down 15 to 40 degrees, and they were
the deepest by far. The direction it leaves out is read from the root's own frame, since `twist` has
already turned that; and what it swings to the side keeps its size rather than being scaled
back up, or the little left of a hand bent near square swings the root 50 degrees.

The pose installed is hand-authored, a full bend of 110 degrees (a posed FBX of the right hand): each flap bone's local turn
and scale read against the rest FBX, rebuilt within 0.001 cm with no shear, and the flat hand's
`hand_pose flat` lines from the same file. In that file the hand pivots at its helper, 2.86 cm past
its head, so at a bend of 86.6 degrees the head stands 3.9 cm from the wrist; in game it stays within about
1 cm, where 46 of the hand's mesh edges stand through the cuff against none as authored. So the
cuff slides the other way along that arc (`cuff_pose_slide`, the second number of `cuff_pose`, in
the model's own scale), the hand staying where the game puts it, with the wrist ring and all under
it, the sleeve above stretching to meet it. Rest axes are the same on all four models'
cuffs, read from the files: 0.02 degrees at most, with bones +15 left, -29 right on B_EX390. The
left's lines are the right's mirrored: rest frames are right's with x negated and y flipped,
checked per bone, and clipping over the same bends matches within 0.01 cm.

Why not cloth: the cuff is 11.8 cm long from the wrist, almost to the knuckles, four flaps
of eight points in all. At rest the thumb stands about 1 cm outside the thumb-side flap, so
contact never rested: the follow spring pulled the flap into the thumb and contact threw
it out, a cycle of 10 vblanks with the hand still (1.8 cm in `e_rox_102`). So nothing
collides. The cuff's rest surface is baked by distance along its axis and angle round it,
with how far each flap moves it per radian; the far end's tabs have real gaps, which stay
gaps. Each draw the hand's vertices (thinned to a centimetre apart) are read in the cuff's
frame. The whole cuff first slides across its axis, since near the wrist a flap has no
leverage (B_EX390's animators move theirs up to 2-3 cm); near the far end a point is cleared
by the flap drawing back past it; the flaps open for the rest. All of it on critically
damped springs, with a soft spring on each flap for sway and droop on top, so there is
nothing to fight and it cannot overshoot.

Sharing a flap's shortening with its neighbours was measured and left out: the same clipping and jitter over 3 scenes, with the flaps shortened more
often. B_EX390's own motions scale neighbouring flaps far apart too (0.3 on the palm side,
1.0 on the thumb side, read from its motions), and the shortening here falls the same
way: palm flap 0.82 of its length on average, thumb tab 0.86, the others about 0.97.

Against the drawn mesh, over 3 scenes on e_rox_hb, the hand's vertices through the cuff went
from a median 2.83 cm to 0.43 (99th percentile 6.23 to 1.27), and the flaps' ends' jitter
p99 from 0.79 to 0.66 cm (the baseline over 6 scenes). What is left is mostly the thumb's outer
joints where the thumb stands far out (`e_rox_102`). Flaps open a median 10 degrees, 20 at
most. B_EX390's own-motion slots scale their flaps as authored and the fit does not read
that, so it may open more than they need. roxas_ho_h and roxas_bf_h share N_EX830's cuff
layout (bones +15 left, -29 right, checked at rest) but no headless scene draws them.

Over all 161 cutscenes (before `cuff_thumb`): through a median 0.59 cm, 99th percentile
1.27, worst 5.93, past 0.3 cm in 69 % of frames; the ends' jitter p99 0.36 cm, none over 3 cm.
So jitter is gone and clipping is reduced, not gone: `e_rox_962` (p99 4.84), `e_rox_960` (3.04)
and `e_rox_974` (2.90) are the worst, most at the opening's limit. Measured by numbers; the user
judged the result in game.

**The format** (`kn::MotionPrototype0RAW`, all offsets from the header after the
0x90 bytes the game keeps): u32 type +0 (`kn::motionSetup` 0xf8e8c: 0
`MotionPrototype0`, 1 `MotionRAW`, every bone's matrix baked per frame: played,
below; a weapon's motions carry 1 at +4, not their type), u16 model joints +0x10, u16 joints with the helpers
+0x12, then table offsets and counts: helpers' hierarchy +0x18 (kn::ModelHRC,
0x40 each: u16 id, s16 parent +4, scale with the bone's length in w +0x10,
rotation +0x20, translation +0x30), flags +0x1C (u32 per joint in the order
they are solved: id bits 0-15, IK 16-17 (1 aim, 2 and 3 two bones bending
either way), keep its global place 18, global turn 19, 20 unused, calculated
21 (placed by the IK before it), toRot 22, effector from the table at +0xA0
23), time count +0x20 and table +0x44 (ticks), constants +0x24/+0x28 (u16
joint, u16 track, f32), PositionInfo +0x2C, direct curves +0x30/+0x34 (the
model's joints), indirect +0x38/+0x3C (the helpers), keys +0x40 (u16 type in
bits 0-1 and time index above, u16 value, u16 left and right slope), values
+0x48, slopes +0x4C, constraints +0x50/+0x54 (u8 type, u8 active, u16 passive,
u16 active[2], u16 activation count and base), activation +0x58 (f32 time,
u32 on), limiters +0x5C (0x30 each), expressions +0x60/+0x64 (u16 joint, u16
track, u16, u16 node), their nodes +0x68/+0x6C (u32: type in the low byte, global
bit 8, joint in the high half; f32 value; u16 car, cdr); start, end, fps and
loop frame at +0x90.

Each joint's pass (`calcMatrix` 0xfc500): its expressions (tracks 0-2 scale,
3-5 rotation in degrees, 6-8 translation); its active constraints (0 position,
5 between two joints and aimed at the second, 2 the turn of another, 3 aimed at
another, 4 an IK up vector, 6 scale, 12 position limiter, 13 rotation limiter);
an IK chain to the position constraint on the joint after it (`calcIKJoint`:
the second bone placed only at the first's length along X, and the first only
at its translation's x, as the PS3 build does); else its own turn, Rz * Ry * Rx.
Expressions (`evalExpression` 0xfb048) work in degrees: 0-5 sin cos tan asin acos
atan, 6 ln, 7 exp, 8 abs, 9 pow, 10 sqrt, 11 min, 12 max, 13 mean of a list, 14
if, 15 and 43 an F-curve at a time (43 in degrees), 16 the distance between two
joints, 17 fmod, 18-22 + - * / %, 23-27 == > >= < <=, 28 and, 29 or, 30 the
frame, 31 a constant, 32-34 a joint's translation, 35-37 its rotation, 38-40 its
scale (local, or global with bit 8). Limiters (`calcLimitValue` 0xf9878): type 1
a sphere, else a box; with damping eased over the last width (the PS3 build
eases the minimum side above min + width; kept).

**IKAdjust.** The two-bone IK can lift a foot onto the ground: the model's
collision list (BAR entry 0x17, 20-byte YS::COLLISION_ELEM after a count) names
the feet (types 10 and 11, the bone and its height), and KH2 casts a line down
through the foot's target (`make_ik_adjust`, `calcMatrix`'s Octree test).
`MotionPlayer::evaluate` does the same through a ground callback.

KH2 (`calcMatrix` 0xfc500, its world y down): the line runs from the IK target
one leg (the child's global scale times its length) above to the foot's Height
below it, a leg and two Heights below for a `below` foot (type 11);
`dk::Octree::intersectLineIk` tests it against the background only, and a hit
puts the target the Height above it. `make_ik_adjust` (0x45992c) lists the feet
only while the object touches the ground (`YS::OBJ::is_hit_bg`, or its +0x588
flag 0x20) and its motion's IK flag is up; otherwise none.

Days' side (`models.cpp` `floor_of`). `Mover_Step` puts a mover with gravity on
its floor every frame through `Mover_ResolveFloor` (five rays down from above
its owner, the highest hit below its head; a steep slope where the floor
normal's y is under 0xf33: Days' world is y up, like the solver's). Standing,
its vertical speed (+0x38) is 0x80000000 and only that is called;
`Actor_ResolveGround`, which casts up (ceilings), runs only in the air. A hook
in `Mover_ResolveFloor` hands the port the mover: its owner at +0 (the cast's
`exclude`), its floor's collision index at +0x46. The owner's animation state
is assumed at +4 (`func_ov022_020a3c78`) and its render object at +0x20 of that,
so a drawn render object R would belong to owner R - 0x24 (not yet seen to hold
in game; `KHDAYS_TRACE_MODELS` names the movers near R when none matches). While
the mover is on its floor (seen within 4 vblanks, its speed 0x80000000) the
model's feet are put on that floor: the solver's world is the inverse of the
latest flush's camera (`NNS_G3dGlb` +0x4c, `khdays_g3d_camera`) times where the
game draws the model, times centimetres to metres and the root motion taken
out. A line is cast with the game's own `Collision_RunRayCast` on
`GetTrackEntryBase(index)`, the actor left out, in DS fixed point, the hit point
by `Vec3ScaleAddQ27` as the game finds it.
`ik_adjust off` in `motions.txt` turns it off. Not done: KH2's per-motion IK
flag (the motion object's bit 0) and what it does with a hit beyond the foot
(`check_ik`: a script callback); the hips are not lowered on a slope.

**Baked motions** (`kn::MotionRAW`, header type 1: Demyx's water clones' `M_EX880_DANCER.mset`, its every slot
one): a 0x60-byte header -- u32 joints + 0x10, u32 its length in ticks + 0x20, u32 frames + 0x24, u32 where its
matrices start + 0x28, u32 where its root's are + 0x2c (a frame's each; 0 none), its bounds + 0x30, f32 start + 0x50,
end + 0x54, frames a second + 0x58, where it loops + 0x5c -- then each frame's every joint's matrix (4 x 4 floats, in
the model's space, the joints' gmatrix as they are). `MotionRAW::calc` (0x1032e8) takes the frame `(int)(ticks *
fps / 60 + 0.5)` within its frames and copies its matrices to the model's joints (no IKAdjust); `getPosition`
(0x103568) its root's, or none.

## Steps

A player's or party member's KH2 model plays a KH2 map's ground effect where its foot comes down, as KH2's
`YS::OBJ::footprint` does (KH2_MAPS.md, "Steps": the ground, the element, the foot's floor and facing). When it
plays (`model_steps.cpp`, each draw of a seat's model, the game's four seats only):

- A KH2 motion that is the pose with the most weight: its trigger 0x13s passed since its last draw (KH2's window,
  the face's triggers'), each its first parameter as the action; or, when the model's `steps.txt` has a line for
  that slot, that line's steps in their place.
- Otherwise the game's animation with the most weight, by the `steps.txt` line of its name, its frames passed
  since the last draw. One entered after its first frame (a fall takes up the jump at frame 12; a KH2 motion hands
  back to it) fires nothing until it moves on.
- The feet and toes are the model's own part table's bones (the mdlx's +0x18 block, "The file"), on its joints
  named `kh2_<bone>`, in the world as drawn. A model without them plays at its root (its z axis taken as its
  facing: assumed).

`<model>.steps.txt` beside the model's .mdlx: `#` comments, then lines `<name> <frame> <action> [<frame> <action>
...]`. A number names a slot of the model's motions (its frames in KH2 ticks, 60 a second, as triggers count); any
other name a game animation (its frames). An action is footprint's number (-32 to 31; 0-19 a foot's, even the left)
or a word for a pair, played on the foot that is lower then: `walk` 0/1, `run` 2/3, `jump` 4/5, `land` 6/7, `idle`
8/9, `battle` 12/13 (names from the Sora motions that use them). `<slot> none` gives a slot no steps where its
mset has some. `stand <animations>` and `move <animations>` name the game's standing and moving animations (KH2's
ground motions idle 0, walk 1, run 2): when the game asks for a standing one while the heaviest is a moving one, both
feet play 8 and 9, and the other way 10 and 11, as `YS::ACTION_IDLE::control` (0x4cfa60) does on the frame Sora
stops (still in walk or run, motion id at OBJ+0x154 1 or 2, `YS::MOTION::start_id` 0x45aab0 keeping it at MOTION
+0x14) or starts (in idle, 0). Its other conditions (OBJ+0x588 bit 0x80, MOTION+0x24 bit 0, `get_part_num` not 14)
are not known and not checked. A bad line is said in the session log and left out.

Roxas's (`ro/def_hb`'s `roxas_b_h.steps.txt`, copied to `ro/def` and, by `SAME_STEPS`, the hooded `ro/def_hho`) and
r2's (`r2/def_h`'s `roxas_bf_h.steps.txt`, copied to `r2/def`) are measured, since P_EX110 and B_EX390 have no
trigger 0x13: each step is the first frame its foot is planted (within 0.7 cm of its stance's lowest, or 1 cm of the
planted ankle height, after rising 4 cm; Days's thresholds the same scaled to its 0.087-unit ankle), on the mset's
own skeleton for the slots and on the Days model's `Bip01_L/R_Foot` for the animations. Checked against Sora's own
trigger 0x13s, which fire on that frame to 2 ticks after it, never before (walk 25/64 against 25/65 measured), and
Roxas's step sounds (trigger 2) fall on the frames measured. Lift-offs get none (most of Sora's have none). Each slot's
pair is the one Sora's same slot uses (P_EX100 and P_EX110 share their slot layout; battle for his attacks, damage
and readying), battle where his has none; Days's ground animations by kind (run; battle for attacks, damage,
abilities and limits); a take-off and a landing put both feet down at once, as Sora's A003 and A005: these are the
maintainer's choices, said in each file's header. Roxas's idles (slots 0 and 2) take Sora's own idle trigger 0x13s
(9 at 56, 8 at 127; 9 at 56, 8 at 112), the same slots being the same length (300 and 180 ticks).

Every other character's file is measured the same way (2026-12-14): Axel, Demyx, Larxene, Lexaeus, Luxord, Marluxia,
Riku, Saix, Vexen, Xaldin, Xemnas, Xigbar, Zexion (`<code>/def_h`'s, copied to `def` by `SAME_SETTINGS`), Donald,
Goofy and Mickey (`def`'s), and Xion and Sora (`xo/def`'s `xion.steps.txt`, `so/def`'s `sora.steps.txt`: Days lines
only, read once a replacement model is at that path; one on P_EX100 plays its own trigger 0x13s for its slots).
None of their msets has a trigger 0x13, not even P_EX020, P_EX030, P_EX200 and P_EH000. What differs from Roxas's:
- Each foot is planted at its own lowest in the motion, unless that is more than a lift from the character's planted
  height (its idle's lowest): stances are uneven (Axel's KH2 idle 14.7 and 15.9 cm).
- A loop (idle, walk, run) is read across its seam, its frames twice: a foot landing on its first frame is seen.
- Thresholds scale with the character's ankle (KH2: planted height / 15 cm, from 0.5 to 2; Days: / 0.087, from 0.7
  to 1.6).
- Vexen's N_CM040_BTL and Xaldin's B_EX130 float over their other motions, so each slot is planted at its own lowest;
  Vexen's idle and walk never touch down. Xigbar's B_EX140 is turned over by his settings (`rotate_motions 0 0 180`),
  so his feet are read with their heights the other way. Xemnas's Days run glides, and his slot 256 (B_EX170_LAST's
  ability) floats: no steps.
- Slots by the game animation they play (`motions.txt`): a `walk` line's slot the walk pair, A001's run, A002's and
  A003's both feet at tick 2 (as Sora's take-off), A004's each foot's landing, A003@12 (the fall) and A009-A011
  (ledges) none, the rest battle. B-layout msets play only the walk from KH2 (slot 1 or 2), Days's own run kept;
  Donald's, Goofy's, Mickey's and Riku's follow Sora's layout (walk 4, run 8).
- Idles (every character's, r2's too): their measured steps as idle, and a foot with none at Sora's slot 0 places in
  the loop (9 at 56/300 of it, 8 at 127/300), the game's 39-frame idles too (frames 7 and 16), which ripple faster
  than KH2's 300-tick one.
- `stand` is the game's A000 (and Roxas's and Xion's e000), `move` A001 (and e002).

## Faces (texture animation)

A character's eyes and mouth are sprites drawn over a rectangle of one of its
textures: a `TEXA` chunk each in the footer after the texture data (then
`_KN5`). Layout from the PS3 EBOOT (`kn::TEXAnmWork::getSequenceNo`, `::set`,
`::play`, `::getPixelData`, `::getX`, `::getW`); offsets into the chunk's body,
little-endian on the PC:

| Offset | Field |
|---|---|
| +2 | target texture (GS info index) |
| +4 | layers (`multi`) |
| +6 | bits per pixel (8 seen) |
| +8, +10 | first and last slot id |
| +12, +14 | script and sprite counts |
| +16 | x (& 0xfff; 0x1000: the size is the texture's) |
| +18, +20, +22 | y, width, height |
| +24 | slot table: a u16 per id, script + 1 (0 none) |
| +28 | script table (u32 offsets) |
| +32 | sprite pixels, row-major, sprite i at i x w x h, the target's palette |
| +36 | default script |

A script's steps are 8 + 2 x layers bytes: u16 code (low 4 bits: 0 a sprite,
1 the texture's own picture, 2 a jump by the signed 12-bit `code >> 4` steps
from the jump's own step, 3 stop), u16 min and max frames (`vrand(min, max +
1)`), u16 sprite. `play()` plays the default script unless `set(slot)` was
called since the last play; a script that starts shows its first step a frame
before it moves. Each draw sends the whole texture, then the sprite of each
script at a sprite step (`kn::ModelSKL::setTexture`): a stop or a base step
shows the texture's own picture.

N_EX830: eyes over tex1 at (0, 20), 96 x 48, 18 sprites, default slot 12
(sprite 4 for 2, sprite 5 for 6, sprite 0 for 30-240: the blink); slots 1, 3,
5, 7 hold shapes 0-3, 13/15/17/19 the same shapes blinking, 10 closed, 65-162
the special eyes (no blinking variants). Mouth over tex1 at (18, 76), 48 x 32,
17 sprites, default slot 30 (closed); 33 talks, 64 and 161 talk in other
shapes, 66-163 shapes.

**Motion attributes** (an mset entry's inner BAR entry of type 0x10,
`YS::ANMATR`): u8 range count, u8 trigger count, u16 the triggers' offset;
ranges u16 start, u16 end, u8 id, u8 parameter count, u16 parameters; triggers
u16 frame, u8 id, u8 parameter count, parameters. Frames are the motion's ticks
(R000 is 300 ticks long and its ranges end at 300). `CheckRangeCallback`: range
23 holds a face slot every frame it covers (`OBJ::texanm_set` ->
`ModelObj::setTexanm` -> `TEXAnmWork::set`). `ExecTriggerCallback`: trigger 4
sets the default script (`texanm_start` -> `setDefaultSequence`), 5 puts the
file's back (`texanm_stop` -> `resetDefaultSequence`). Field talk
(`SYSRC::TalkThread`) starts slot 33 for the talk and stops it after.

**In the port** (`runtime/mods/face.cpp`, `models.cpp` `play_face`): the face
plays once a game frame (one for all actors of a model; VBlanks taken as KH2's
60 Hz frames) and the changed rectangle is patched into a changing copy of the
texture. A block holds, first that applies: `face talk <slot>` while the
dialogue's text types (a letter within 6 VBlanks) and its portrait is one of
`face speaker <portrait>...`; `face ds <pattern animation> <slot>` while the
game plays that texture pattern animation (its render object's anmMat; the
cutscene Roxas closes his eyes with `e_ro_eye02`), unless the slot it would
cover is one of `face closed <slot>...` (eyes already closed); `face portrait
<portrait> [last|<slot>...] [talk <slot>]` for the speaker's last portrait
(`last`: each block's last script; `talk`: the talk slot while it shows, in
place of `face talk`), held across boxes and other speakers until his next
portrait, dropped when the model goes undrawn for 5 seconds (another scene);
the playing KH2 motion's ranges (`face ranges off` leaves them and the
triggers out). Lines in `<model>.motions.txt`. The portrait comes from
`Ov002_SceneApplyPanelRequest` (pReq[5]) and ends with
`Ov002_SceneClosePanelStep`; letters from the text crawl (`ui/text.c`).
Unverified: that Roxas's portraits are 30 and 131-141, and that cutscene
dialogue goes through the same panel.

## Secondary motion

A KH2 model's coat, cords and hair can be simulated over its motions (or the
game's animation) from `<model>.secondary.txt` beside it: `SECONDARY_MOTION.md`,
with N_EX830's setup.

## HD pictures

A folder beside the model with its name (`roxas_b_h.mdlx`, `roxas_b_h/`) replaces its textures, as the
remaster's `remastered/obj/<name>.mdlx/` holds them: `-N.png` or `-N.dds` (the PNG first; `image.h`,
`dds.h`: BC3 or plain 32-bit), read and decoded on up to 8 threads at once with the sprite sheets
(`kh2_mdlx.cpp`; each file read in one call: read a byte at a time, Roxas's 12 MB of plain DDS took ~90 ms
of his load, now ~13 ms for the whole import, replay, 2026-11-14). Each still
picture is on the card as one level filtered by the card, as KH2 draws a model's (no smaller copies, no
anisotropy: docs/RENDERING.md, "KH2's pictures on the card"); a face's changing pictures stay in the buffer,
and the `.mdlx` is
read once for the model and its motions. The numbering is the rooms' (`TextureContainer`, `kh2_map.h`): each GS
info in turn, each followed by one sprite sheet per TEXA drawn over it. N_EX830 (verified by the sizes
against its GS infos and TEXAs, and by each sheet's alpha equal to the model's sprites'):

| File | What | Size | The model's |
|---|---|---|---|
| `-0` | tex0 | 1024 x 1024 | 256 x 256 |
| `-1` | tex1 (the face) | 1024 x 1024 | 256 x 256 |
| `-2` | the eyes over tex1, 18 sprites stacked upright | 384 x 3456 | 96 x 48 each |
| `-3` | the mouth over tex1, 17 sprites | 192 x 2176 | 48 x 32 each |

A picture may be any size: it covers the texture's region (`region_uv`), the model's texture
coordinates and its blocks' places go by the scale. A sprite sheet's rows must divide by its sprites;
a sprite not at the block's size is resized (nearest), so a sheet still fits a picture of another
scale, and the model's own sprites are used, resized, where there is no sheet. A file missing leaves
the model's own; one unreadable, or a sheet that does not divide, is reported in the log, as is what
was used. Each model has its own folder: only the model beside it changes.

A texture under a face block changes as it plays, so its whole picture is sent to the card at each
change of sprite, and it has no smaller copies (`gpu_hd.c` `has_smaller`: not for pictures that
change). At 1024 x 1024 and drawn small it may flicker as a still picture without them would.

## In the HD pack

`tools/hd/kh2_models.py` puts the models in `mods/HD PACK/graphics/`, run by the installer with the
other HD tools. The models, motions and HD pictures are the player's: copied as they are from
1.5+2.5's `kh2_first`, `kh2_fifth` and `kh2_sixth` (`obj/<name>`, its pictures among the entry's remastered assets),
as `installer/hd_inputs.txt` lists them. The settings are the port's own, in the repository under
`tools/hd/kh2_models/`, a tree laid out as the mod's, with `kh2_secondary_presets.txt` once at its top and
copied beside each model: **change them there**, as a rebuild overwrites the mod's copies (to try a
change, edit the mod's copy in game, then bring it back). The rooms' maps are another tool's, `tools/hd/kh2_maps.py`,
with its own settings beside it (docs/KH2_MAPS.md).

`TEXTURES` puts some of KH2's HD pictures in place of Days's textures, as the mods'
`graphics/<file>/tex/<texture>@<palette>.png` (docs/RUNTIME_MAP.md, the replaced textures): each a picture of an
object or a map (its remastered `-<n>.dds`), a part of it or all, turned by quarter turns clockwise, written as a PNG to
every texture its line names.

Each model's `bones.txt` says `switch kh2_models`: the player turns them all off and on in Settings,
Enhancements, **KH2 models** (`kh2_models` in the settings file, on by default), at once, the game's own
models drawn while it is off. A new model's settings carry the same line.

| Days' model | Place under `graphics/` | KH2's | Also read from the collection |
|---|---|---|---|
| `roxas_b_h` | `ba/ch/ro/def_hb.p.z/mdl` | N_EX830 | P_EX110 (mdlx, mset), GAMEOVER.mset, W_EX010.mdlx, W_EX010_RX.mset |
| `roxas_ho_h` | `ba/ch/ro/def_hho.p.z/mdl` | B_EX390 | the same |
| `roxas_bf_h` | `ba/ch/r2/def_h.p.z/mdl` | B_EX390 | B_EX390.mset, P_EX110 (mdlx, mset), GAMEOVER.mset |
| `e_rox_hb` | `mi/ch/0C.z/mdl` | N_EX830 | P_EX110 (mdlx, mset) |
| `e_roh_hb` | `mi/ch/47.z/mdl` | B_EX390 | as `roxas_ho_h`, whose cloth it takes, at `scale 0.93` (he never sits or kneels), with `e_rox_hb`'s dynamic hands |
| `roxas_b` | `ba/ch/ro/def.p.z/mdl` | N_EX830 | as `roxas_b_h`, whose settings it takes |
| `roxas_bf` | `ba/ch/r2/def.p.z/mdl` | B_EX390 | as `roxas_bf_h`, whose settings it takes |
| `axel_h` | `ba/ch/ax/def_h.p.z/mdl` | B_EX110 | B_EX110.mset; its weapon bones 147 and 234 placed on `ax_h_L` and `ax_h_R` (`place ... ride`: they stand from his hands as the nodes from the game's, and Days' animations move those nodes up to 2.8 m from them, measured; the nodes hang from the root, not the hands), its baked weapons hidden; the hair on its own `scalp` collider; no cuffs yet |
| `axel` | `ba/ch/ax/def.p.z/mdl` | B_EX110 | as `axel_h`, whose settings it takes |
| `marluxia_h` | `ba/ch/ma/def_h.p.z/mdl` | N_CM000_BTL | N_CM000_BTL.mset: the idle, the port's walk (1; the run stays the game's), jump (3, the take-off and the rise), fall (4, from the game's 12th frame in the air) and landing (5) as `roxas_b_h`'s jump, the damage on `axel_h`'s slots (the two msets' slots 0-21 hold the same names); every line blended over 8 frames, and each of the game's own animations given an 8-frame fade into the idle; `cuff_motion_flaps off`; his legs and coat strips numbered as B_EX110's, his arms and cuffs as B_EX390's (left -17, right +12), so the cuffs are `roxas_bf_h`'s; the scythe's bone 258 (under 257, at the right hand's end; his motions turn it 6.6 degrees off 257) placed on `ma_h_R` (`place ... ride`; Days' node hangs from the hand), the baked scythe hidden; `weapon ma_h_R 258 rotate -90 0 -90` lays Days' scythe along the baked one: at rest the baked shaft runs along 258's +x, the blade across it toward -z (measured on both meshes) |
| `marluxia` | `ba/ch/ma/def.p.z/mdl` | N_CM000_BTL | as `marluxia_h`, whose settings it takes |
| `larxene_h` | `ba/ch/la/def_h.p.z/mdl` | B_EX400 | B_EX400.mset: the idle, fall (4, from the game's 12th frame in the air, from its loop: its first 16 ticks come out of a KH2 jump she has none of), landing (5) and damage on `marluxia_h`'s slots, no walk or jump (slot 3 is empty, her 1-2 not a walk); every line blended over 8 frames, the game's own animations fading into the idle. No finger bones (fists) and no weapon bones: her knives, meshes 3, 4, 5, 7, hidden (`hide_mesh`), Days' carried by her hands (`weapon ... hand`). Cuffs as `roxas_bf_h`'s on one-bone flaps, `cuff_motion_flaps off`. Her antennae's strands (149, 156) on Days' `la_hair_L`, `la_hair_R`. Heels: the feet's offset 7.7 cm |
| `larxene` | `ba/ch/la/def.p.z/mdl` | B_EX400 | as `larxene_h`, whose settings it takes |
| `zexion_h` | `ba/ch/ze/def_h.p.z/mdl` | B_EX370 | B_EX370.mset on `larxene_h`'s slots, with the port's walk on 1 (01A; the run stays the game's) and the fall (4, a loop from its first tick, so no `start_loop`); every line blended over 8 frames, the game's own animations fading into the idle. Legs and coat as N_CM000_BTL's (the front strip from 83: 82 has no vertices), spine and collar +21, arms, cuffs and fingers B_EX390's +4 left, +33 right, so `roxas_bf_h`'s cuffs, `cuff_motion_flaps off`. His book (bones 93-113, meshes 5 and 6, over his head at rest) hidden; Days' book, drawn as an object of its own, put on KH2's (bone 94) in KH2 motions with `weapon_model`. Feet's offset 9.8 cm |
| `zexion` | `ba/ch/ze/def.p.z/mdl` | B_EX370 | as `zexion_h`, whose settings it takes |
| `vexen_h` | `ba/ch/ve/def_h.p.z/mdl` | N_CM040 | with N_CM040_BTL.mset (its skeleton N_CM040's, bone for bone; N_CM040.mset does not exist) on `zexion_h`'s slots but the walk and run, both 02A (slot 2; his slot 1 is empty), and the fall from its loop (`start_loop`, 18 of 38 ticks); every line blended over 8 frames. Bones 0-154 N_CM000_BTL's, then +2 to the head, +9 from the chest piece; cuffs `marluxia_h`'s. His shield bone 156 (under 155 at the left hand's end) placed on `ve_w_tg` (`place ... ride`; the node hangs from the root, on Days' left hand at rest), baked shield hidden; `weapon ve_w_tg 156` with no turn: Days' ve_w00600 lies in its axes as the baked shield in 156's. Hair: seven strands, each a `tuft` chain, on a scalp inside every root. Feet's offset 2.1 cm |
| `vexen` | `ba/ch/ve/def.p.z/mdl` | N_CM040 | as `vexen_h`, whose settings it takes |
| `lexaeus_h` | `ba/ch/le/def_h.p.z/mdl` | N_CM020_BTL | N_CM020_BTL.mset on `vexen_h`'s slots but no walk or run (1-3 empty); the fall from its loop (10 of 38 ticks); every line blended over 8 frames. N_CM000_BTL's skeleton without its 31 hair bones (0-167 the same, -31 from the chest piece on), so `marluxia_h`'s cuffs. His weapon bone 227 (under 226 at the right hand's end) placed on `le_h_R` (`place ... ride`; the node hangs from Days' right hand), baked weapon hidden; `weapon le_h_R 227 rotate 0 180 -90`: of the 24 axis-aligned turns it lays Days' le_w00600 nearest the baked one (5.1 cm mean, against 9.9 turned about its length the other way). Feet's offset 2.3 cm |
| `lexaeus` | `ba/ch/le/def.p.z/mdl` | N_CM020_BTL | as `lexaeus_h`, whose settings it takes |
| `demyx_h` | `ba/ch/de/def_h.p.z/mdl` | B_EX120_HB | B_EX120_HB.mset (B_EX120.mset holds four motions; the mdlx is B_EX120's byte for byte): `zexion_h`'s slots, the walk on 1 (01A, also slot 2: no run of its own), no jump (52A in 3), the fall (53A) from its loop (12 of 36 ticks), the landing 54A; every line blended over 8 frames. Legs, coat and drawstrings numbered as B_EX110's, one chest bone fewer from the spine on (arms Axel's -1 to the wrist). His cuffs (114-128) hang from the wrist and end short of it: `twist` only, no `cuff`. His sitar (bone 264, meshes 3 and 6) hidden; Days' sitar, drawn as an object of its own, put on KH2's with `weapon_model` measured on his left hand (`rotate 0 -90 -90`, 14.0 cm mean against 18.0 mirrored). Feet's offset 4.7 cm |
| `demyx` | `ba/ch/de/def.p.z/mdl` | B_EX120_HB | as `demyx_h`, whose settings it takes |
| `xaldin_h` | `ba/ch/xa/def_h.p.z/mdl` | B_EX130 | B_EX130.mset: he flies in KH2 (no walk, run, jump or landing), so one line, `b_xa_Ca000` on slot 0 (00A); the game's own animations fade into its idle over 8 frames. Legs, coat and drawstrings numbered as B_EX110's; arms, cuffs and hands N_CM000_BTL's +2 (right +141), so `marluxia_h`'s cuffs. His six lances (306-317, meshes 3-8, 10, 12-14, 16, 17) hidden; Days' two (`xa_w_L`, `xa_w_R01`) carried by his hands with `weapon_model ... hand` and no KH2 bone. His skeleton reshaped to the game's, at his KH2 size (KH2's Xaldin is built otherwise: thigh 47.7 cm to 53.4, upper arm 29.6 to 36.5, hips to neck 76.1 to 66.9, shoulders 6 cm higher): `game_scale 1.041` (the game's neck at his), `spine kh2_96 kh2_166 hips kh2_3 onto`, knees, ankles and shoulders `place`d; his arms keep their length (`ik`), his feet their rest turn (`align ... rest`). At his own lengths the game's wide idle locked his knees straight. The back hair piece (171-177) not simulated (simulated, it swung and pulled its braids into his head); its three braids and the twelve from the head drawstrings simulated against his head or scalp, two capsules across his back, his shoulders, neck and hood (the hood's own cloth against the back capsules, not the chest's, which its root started inside: it jittered). KH2's rest hangs them through his body: `ds_pose rotate` turns each out of it in the game's own animations (the least turn leaving it 1.2 cm clear at rest, found against his mesh), the pose they are simulated from |
| `xaldin` | `ba/ch/xa/def.p.z/mdl` | B_EX130 | as `xaldin_h`, whose settings it takes |
| `xigbar_h` | `ba/ch/xi/def_h.p.z/mdl` | B_EX140 | B_EX140.mset: idle 0 (00A), walk 1 (01A; no run of its own), the damage from the front 10 (20A: the game's A005, A006), from behind 11 (22A: A007, A008); no jump, fall or landing. His motions stand him upside down on the ceiling: `rotate_motions 0 0 180 117.5`. Skeleton and body mesh `demyx_h`'s (B_EX120_HB) to the collar, so his pairs, feet (ankle 14.8 over its sole, the game's 10.2) and colliders; hand 118, fingers 120-141 (Demyx's -15), right +73; neck 159, head 162. His arrowguns (231-240, meshes 9-24) hidden; Days' (`xig_h_L`, `xig_h_R`) carried by his hands with `weapon ... hand`. Cuffs left alone. Ponytail (166-171 under its tie, 165, which stays on the head) a drawstring simulated against his head, back, shoulders and collar, its reference turned 35 degrees up (`hang 0 0 -1`: KH2's rest runs it through the hood); his KH2 motions key it (`control own_hair`). Not against the hood: capsules on the simulated hood jerked it in the game's run (10.7 cm p99 frame to frame in the replay, 3.2 without), so it may pass through the hood |
| `xigbar` | `ba/ch/xi/def.p.z/mdl` | B_EX140 | as `xigbar_h`, whose settings it takes |
| `luxord_h` | `ba/ch/lu/def_h.p.z/mdl` | B_EX150 | B_EX150.mset, Marluxia's slots: idle 0, walk 1 (no run of its own), jump 3, fall 4, landing 5, damage 10-13, the aerial damage 16 and 18 landing on slot 5 (his 31A and 33A run 80 ticks with no loop). Skeleton and legs `demyx_h`'s (B_EX120_HB), so his pairs, feet (ankle 14.9 over its sole, the game's 11.6) and colliders; arm, cuff and hand `xaldin_h`'s numbering on the left (right +71), so its cuff lines (his cuff as wide as Marluxia's). No hair bones. His five giant cards (236-245, meshes 4-8) hidden; Days' card (`lu_w00a`, the `a` models of `w_.p2`; at rest on `Bip01_R_Hand`'s axes, 8.2 cm along the fingers) carried by his right hand in the game's own animations; in KH2 motions on his hand at its own grip (`weapon_model ... 204 hand 204 rotate -41 -33 13 offset 6.7 1.5 -4.5`: the least turn from Days' grip pointing its face, its -z, at his eyes in his KH2 idle; Days' grip faced it into his palm, and the game's own grip spun it in his idle-walk blends); the `b` models' fan left to the game |
| `luxord` | `ba/ch/lu/def.p.z/mdl` | B_EX150 | as `luxord_h`, whose settings it takes |
| `saix_h` | `ba/ch/sa/def_h.p.z/mdl` | B_EX160 | B_EX160.mset, Marluxia's slots: idle 0, walk 1 (no run of its own: the game's run stays; his berserk run is B_EX160_2's, unused), jump 3, fall 4, landing 5, damage 10-13, the aerial damage 16 and 18 landing on 17 and 19. Skeleton `luxord_h`'s to the collar, his right arm +213, so `luxord_h`'s cuffs renumbered; jaw 182. His claymore's bone 379 placed on Days' `sa_h_R` riding his right hand, Days' claymore drawn on it (`weapon sa_h_R 379 rotate 0 90 0`: Days' length along its z, KH2's along x, the grips together); KH2's two claymores (meshes 10-13, 16) hidden. Both faces in one file: the berserk face (7, on the jaw) and its yellow-eyed eye piece (5) drawn only in his limit, the normal ones (4, 6) the rest of the time (`limit_animations b_sa_L*`, `limit_show_mesh`, `limit_hide_mesh`); his rise (the game's `b_sa_A003` before its 12th frame) from 03A's loop (`start_loop always`: straight after his take-off on the same slot, `start_loop` alone carried the take-off's time on). Hair: 30 `kh2_hair` tufts, his long back strands among them; the two manes by his face simulated as xaldin_h's braids (`locks`: each mane's long run 223, 225, 235, 238 and 282, 284, 294, 297 a drawstring chain, its spikes carried; KH2 motions guide them), and left out of the berserk hair (user). In the game's spins they swing hard (the replay's twitch up to 30-45 cm a frame in 016_012/015, guided or not). His KH2 motions hold 379 turned 179 degrees (about the blade) from where the game's animations hold `sa_h_R` in his hand, the same in every slot measured, so the claymore flipped between them: `weapon sa_h_R 379 rotate 138.4 -87.4 10.9` is the turn that holds it in KH2 motions as the game's do (the placed joint's correction takes the line's turn out again in the game's animations, so only KH2's change). His five long strands hang at rest straight down from the head, and the game's animations tip the head 17 degrees further forward on the chest than KH2's idle, so the hair they are guided to ran through his chest: `ds_pose 0 176-180 213-222 272-281` turns them as his idle does (the replay's crossings of the chest's mesh down by four fifths in the game's run) |
| `saix` | `ba/ch/sa/def.p.z/mdl` | B_EX160 | as `saix_h`, whose settings it takes |
| `xemnas_h` | `ba/ch/xe/def_h.p.z/mdl` | B_EX170 | B_EX170.mset: idle 0, walk 1 (no run of its own), no jump (slot 3 empty), the fall 4 from the game's 12th frame in the air, landing 5, damage 10-13, the aerial damage 16 and 18 landing on 17 and 19; B_EX170_LAST.mset after its 256 slots (`motions ... at 256 own`: B_EX170_LAST.mdlx's 320 bones are B_EX170's, bone for bone), its 00M for the game's `b_xe_Ca000`, its 01M (408) for `b_xe_Ca001` from its loop point, its end (`start_loop`: it does not loop, so the last frame holds), `offset 0 0 337.6`: its bones travel only two thirds of its root motion (688.4 of 1026.0 cm at tick 60), so taking the root motion out left him behind his place. Legs and coat as B_EX110's; arms, cuffs and hands `xaldin_h`'s +15 (right +138), so its cuffs; hood 116; the hair down his back (101-114) hangs from the collar. No weapon in the file; Days' (`xe_h_L`, `xe_h_R`, on the game's hands) carried by his hands with `weapon ... hand`. Hair: three `kh2_hair` groups, the top and fringe on the head's end, the side locks on the neck's end, the back hair's six strands on its base |
| `xemnas` | `ba/ch/xe/def.p.z/mdl` | B_EX170 | as `xemnas_h`, whose settings it takes |
| `riku_h` | `ba/ch/ri/def_h.p.z/mdl` | N_EX950 | P_EH000 (mdlx, mset), W_EH000 (mdlx, mset): the coat Riku with the blindfold on the playable Riku's motions, set up as `roxas_b_h` (P_EH000's slots are numbered as P_EX110's). N_EX950 is N_EX830's rig at his size (hips 117.4 cm against 106.2), numbered as it through the head, the right arm +11; so `roxas_b_h`'s pairs, cuffs, coat, drawstrings and hood, colliders sized by his. Its body, arms and hair share P_EH000's rest places bone for bone (`bone` lines, no `ik`). Idle 0, walk 4, run 8, jump 14, fall 18, landing 22 then 24, damage 42-54 then 24, the aerial damage 66 and 74 landing on 70 and 78. Every line, and the game's own animations into the idle, fade over 8 frames. The ledge as Roxas's: both hang by the left hand, KH2's 47.8 cm too far forward and 39.8 too low (`offset 3.1 39.8 -47.8`); the climb (34) `follow`ed onto the game's 15 frames, gliding to `-3.5 -12.5 7.7`. His sword (meshes 4, 5) hidden; the game's on bone 262 (`weapon ri_h_R 262 rotate 0 -90 90`: `ri_h_R`'s rest frame gives Roxas's turn), turning in his hand by W_EH000.mset. His back hair (172, 173-187 under it) hangs at rest through the hood, which lies flat behind his neck: P_EH000's motions key it where it belongs, and under the game's own animations `ds_pose rotate 0 0 30 172` lays it over the hood (1.9 cm off it at rest; no hair edge through the settled hood in the game's idle, run and hang offline). His pelvis 15 % and thighs 10 % thinner front to back (`mesh_scale`), their colliders given the radii `fit` finds on the thinner meshes (pelvis 14.9-16.5 cm, thighs 10.0-8.7). The pelvis alone hidden under the coat (`hide kh2_2 from 109 to 96 fade 4`: below the coat's waist ring, 110-116 cm, to the hip joints; 46 triangles dropped, 16 fading), the legs drawn. The blindfold's tails (210-211, 213) drawstrings, 2 cm thick. Feet's offset 6.9 cm |
| `riku` | `ba/ch/ri/def.p.z/mdl` | N_EX950 | as `riku_h`, whose settings it takes |
| `mickey` | `ba/ch/mi/def.p.z/mdl` | P_EX200 | P_EX200.mset (his own), W_EX200 (mdlx, mset): Days' only Mickey model (no `def_h`), the same size (head pivot 56.7 cm against 56.5, hips 40.2 against 36.9: no `scale`). Idle 0, walk 4, run 8, jump 12, fall 16 (from the game's 12th frame in the air), landing 20; damage from the front 40 (A005, A006), from behind 44 (A007, A008); every line and the game's own animations fade over 8 frames. Pairs: spine 78, 79, the chest's top 80 as the neck node (it carries the arms), the head's pivot 82; arms clavicle, shoulder, elbow, wrist (113, 117-119; right +44), the gloves riding the wrists; the tail's two nodes on 71 and 73 of 70-75. Feet's offset 2.1 cm. His weapon on 169 (`weapon mi_w_tg_R 169 rotate 90 -90 0`, from `mi_w_tg_R`'s rest frame), turning by W_EX200.mset (its slots P_EX200's). Coat (8 strips to the ankles, 24-69) and drawstrings (103-105, 110-112) as `axel_h`'s: guided by his own motions, simulated under the game's; KH2's own coat keys left his legs 25 cm through it (replay, authored), guided none (11.3 cm p99 frame to frame in his run, 9.4 in his idle) |
| `donald` | `ba/ch/do/def.p.z/mdl` | P_EX020 | P_EX020.mset (his own, numbered as P_EX110's), W_EX020 (mdlx, mset): Days' only Donald model (no `def_h`). KH2's is shorter (hat 98 cm against 105, head pivot 69.6 against 74.4, hips 32.5 against 28.7): no `scale`. Slots as `riku_h`'s (idle 0, walk 4, run 8, jump 14, fall 18, landing 22 then 24; damage 42-54 then 24, in the air 66/74 landing 70/78; ledge 30, climb 34), every line and the game's own animations fading over 8 frames. Ledge: the left hand moved onto the game's (`offset 9.9 11.8 -45.1`; KH2's hung 45 cm into the wall), the climb gliding to the game's end (`to -3.1 -13.0 -1.1`; 0.4-1.5 cm off it in the replay). Pairs: hips 2, spine 34 (KH2's 30-35 curve up the belly from the root), chest 38, neck 39 (the arms' parent), head pivot 79; legs 13/14/17 (right +9); arms 42, 46, 47, 50 (right +77). Feet's offset -1.0 cm (ankle 3.8 over the sole against 4.8). Weapon on 131, the right hand's end (`weapon do_h_R 131 rotate 180 0 0`): posed by W_EX020.mset it stays 5.2-5.4 cm from his closed fingers in every motion, any other bone 7-77 cm. No coat. Hood 71-72 (`kh2_hood`, on 70); as hair (`kh2_hair`): the tail 10-11 (on 9), the forehead feather 89 (on 88), the belt's flaps 154, 157; 8-10, 70-71 and 88-89 share points, so the controls start after them. Pelvis and head colliders given (fitted ones held the tail and hood inside); the flaps and feather collide with nothing (his feet came 5.5 cm through the flaps in KH2's run) |
| `goofy` | `ba/ch/go/def.p.z/mdl` | P_EX030 | P_EX030.mset (his own), W_EX030 (mdlx, mset): Days' only Goofy model (no `def_h`). KH2's is a fifth shorter (hat 182 cm against 218, head pivot 143.6 against 170.1, hips 77.5 against 90.0): no `scale`, the KH2 characters keeping their sizes to each other. Slots as `donald`'s, every line and the game's own animations fading over 8 frames. Ledge: the left hand moved onto the game's (`offset -5.3 37.2 -53.5`; KH2's hung 54 cm into the wall, 37 low), the climb gliding to the game's end (`to -12.4 25.3 0.3`; within 0.1 cm of the hand, 1.8 of the end, in the replay). Pairs: hips 2, waist 3, chest 9, its top 10 (the arms' parent) as the neck, head pivot 50; legs 130/131/136 (hanging from the root; right +13); arms 13, 17, 18, 26 (right +74). Feet's offset -3.7 cm (ankle 7.7 over the sole against 11.3). Weapon on 101, the right hand's end (`weapon go_h_R 101 rotate 180 0 0 thrown`: `go_h_R` hangs from the game's root, and his throws, `b_go_B007` and `b_go_D003`, send it off his grip). No coat or hood. Ears 62-64, 77-79 as the drawstrings (`kh2_string`, hung at load, colliding with head, torso and arms as `riku_h`'s blindfold; the arms knock them in KH2's run, 20 cm p99 frame to frame, as `riku_h`'s strings, 27); as hair: the hat 84-86 (on 83) and its top's tuft 59-60 (on 58), colliding with nothing |
| `ro_w00600` | `ba/ch/ro/w_.p2#0/mdl` | W_EX010 | |
| `ro_w13600` | `ba/ch/ro/w_.p2#21/mdl` | W_EX010_10 | `ro_w00600`'s settings |
| `ro_w15600` | `ba/ch/ro/w_.p2#22/mdl` | W_EX010_W0 | nothing on its keychain's bones: no `.secondary.txt` |
| `ro_w9999a` | `ba/ch/ro/w_.p2#26/mdl` | W_EX010_P0 | `ro_w00600`'s settings |
| `ro_w9999b` | `ba/ch/ro/w_.p2#27/mdl` | F_TT580 | three bones, made at the origin along +z: no `held` |
| `ro_w13600` | `ba/ch/r2/w_.p2#0/mdl` | W_EX010_10 | left hand, `held kh2_2 rest` |
| `ro_w14600` | `ba/ch/r2/w_.p2#80/mdl` | W_EX010_20 | right hand, `held kh2_2 rest` |
| `ri_w01600` | `ba/ch/ri/w_.p2#1/mdl` | W_EH000 | Riku's: `held kh2_2`, posed by his `weapon_motions` (W_EH000.mset); keychain 3-11 as `ro_w00600`'s |
| `ri_w14600` | `ba/ch/ri/w_.p2#2/mdl` | W_EX010_20 | `ri_w01600`'s settings: W_EH000.mset's pose too (its bone 2 rests where W_EH000's does) |
| `mi_w00600` | `ba/ch/mi/w_.p2#0/mdl` | W_EX200 | `ro_w00600`'s settings, posed by Mickey's W_EX200.mset |
| `mi_w01600` | `ba/ch/mi/w_.p2#1/mdl` | W_EX010_30 | the same |
| `do_w00600` | `ba/ch/do/w_.p2#0/mdl` | W_EX020 | `held kh2_3` (its 744 vertices on 3), posed by Donald's W_EX020.mset |
| `do_w01600` | `ba/ch/do/w_.p2#1/mdl` | F_TT160 | `held kh2_2`: made in W_EX020's frame (bones 0-2 the same axes) at another holder's hand, 108 cm up, so posed by W_EX020.mset; its roll in the hand W_EX020's posed bone 2's, not checked against KH2 |
| `do_w02600` | `ba/ch/do/w_.p2#2/mdl` | W_EX020_B0 | `do_w00600`'s settings (the same four bones and rest) |
| `go_w00600` | `ba/ch/go/w_.p2#0/mdl` | W_EX030 | `held kh2_3` (its 534 vertices on 3), posed by Goofy's W_EX030.mset |
| `go_w01600` | `ba/ch/go/w_.p2#1/mdl` | F_TT150 | `held kh2_2 turn 135 0 90`: made at the origin standing, its face turned 45 degrees, so turned onto W_EX030's bone 2 (above) |
| `go_w02600` | `ba/ch/go/w_.p2#2/mdl` | W_EX030_B0 | `go_w00600`'s settings (the same four bones and rest) |
| `e_ro_w` | `mi/ob/17.z/mdl` | W_EX010 | `held kh2_2 rest 180 90 0`, `ro_w00600`'s chain |
| `ro_w9999b` | `mi/ob/67.z/mdl` | F_TT580 | as in `w_.p2#27`: no `held`, no chain |
| `ro_w00600` | `mi/ob/B7.z/mdl` | W_EX010 | `held kh2_2 rest 180 90 0`, `ro_w00600`'s chain |
| `ro_w13600` | `mi/ob/B0.z/mdl` | W_EX010_10 | the same |
| `ro_w14600` | `mi/ob/B1.z/mdl` | W_EX010_20 | the same |
| `016` | `Ms/53.p#0/mdl` | B_EX160 | the boss Saix's body (his skeleton is `saix_h`'s node for node, its root `016`): `saix_h`'s settings (his bones with `lower_hips`, 379 on `sa_h_R` riding the right hand, `weapon sa_h_R 379 rotate 138.4 -87.4 10.9`, the strands' `ds_pose`; that turn measured on B_EX160's slots `saix_h` plays, not on the boss's own), and his cloth; his claymore meshes hidden; the berserk face by `limit_shapes head_02*`, and his berserk idle's hair in the game's animations while it shows (`ds_pose 256 ... limit`, the back strands left out); every cut faded over 8 frames (`cut_blend`); `plant_feet` in 016_018-020, 023, 025, 026; `hip_motion 2.5` in his standing attacks; drawn `upright` on slopes, his feet put on the floor. B_EX160.mset with B_EX160_2.mset at 256: `016_000` 00A (0), `016_002` the berserk idle (256), `016_001` the berserk run (257, `follow`: its stride on the game's 18 frames), `016_004` 81A (232, `follow lift 8`); the rest Days' own, fading into the two idles. The game's claymore object (`Ov259_HelperUpdate`) reads `sa_h_R` back while held (`NNS_G3dGetResultMtx`, `Obj_RenderModel`), so it sits in the KH2 hand (offline: 10.7-11.1 cm from the hand bone in Days' animations) and goes where KH2 keys 379 in his motions: 81A sends it up to 157 cm off the hand |
| `A_016` | `Ms/53.p#1/mdl` | B_EX160 | Mission Mode's body: `016`'s settings (`saix_h`'s cloth through them) |
| `ax_w00600` and the other Organization weapons | `ba/ch/<xx>/w_.p2#<n>/mdl` | their bodies' | as their bodies' own weapon meshes, the rest hidden ("Weapons from a body"). Axel's chakrams 107 cm across at KH2's size; `obj/B_EX320.mdlx` is the same 1704-vertex mesh at 2.5 times |
| `W00` | `Ms/53.p#60/mdl` | B_EX160 | his claymore object's normal model, as B_EX160's claymore meshes 10-13 (the rest hidden): `held kh2_379 rest 0 90 0` (W00 and W01 share one frame, the blade along z from -37.9 cm; 379's along x from -38.6) |
| `W01` | `Ms/53.p#62/mdl` | B_EX160 | the berserk one: 10, 11, 13 and the long spikes 16 for the short ones 12 (assumed from their shapes) |
| `A_W00`, `A_W01` | `Ms/53.p#61`, `#63/mdl` | B_EX160 | Mission Mode's: `W00`'s and `W01`'s settings |
| `B13_01body` | `Ms/54.p#0/mdl` | N_EX950 | the boss Riku's body (his skeleton is the player's node for node at rest, the hands 7.3 degrees off, its root `B13_01body`): `riku_h`'s bones and cloth; his own motions.txt with only P_EH000's idle (0), run (8), damage (42 front `005`, 50 back `006`), aerial damage (66, 74) and its landings (70, 78) by `air_floor`; the 6-frame run start `002` and stop `004` play KH2's run and idle (carried on by `003` and `001`, `start_loop`); the rest Days' own, every cut faded over 8 frames (`cut_blend`) but into his damage (`cut_blend_except`); KH2's readying and idle after his damage and its landing (`after 24 0`); his energy sword on the keyblade (`weapon_model ... weapon`); `weapon sa_h_R 262` (on `riku_h`'s bone with his turn) and W_EH000's `weapon_motions`. ov260 plays pose p as `B13_01body_<p + 1>` (`Ov260_SetPose`: clip p + 2) |
| `A_B13_01body` | `Ms/54.p#1/mdl` | N_EX950 | Mission Mode's body: `B13_01body`'s settings |
| `B13_02w`, `A_B13_02w` | `Ms/54.p#32`, `#33/mdl` | W_EX010_20 | his sword object as `ri_w14600`'s keyblade: `held kh2_2 body` on his KH2 hand, posed by his W_EH000.mset, `ri_w01600`'s keychain. `B13_03K` (#34, his swing trails) is KH2's ("The boss Riku"); drawn when the game hides it in his stance (`game_visibility off`); his effects are KH2's ("The boss Riku") |

`SAME_SETTINGS` in the tool gives a model another's settings under its own name; what it has of its own stays, and
what the other takes from a third comes along (`A_016` from `016`, `016`'s cloth from `saix_h`).
The low poly bodies have the same nodes and animation names as the high poly ones (read from `def.p`, `def_h.p`
and `def_hb.p`).

A new file a setting names is added to `SOURCES` and `MODELS` in the tool
(`installer/tests/kh2_models_test.py` fails until it is), and to `hd_inputs.txt` by tracing.

## KH2 effects

A Days effect model can be drawn as one of KH2's effects (PAX, docs/FORMATS.md, "KH2's effects"), played by the
port's own player (`assets/kh2_effect.h`, the same as the Dark Corridors'). Beside the model, as a mod's
`graphics/<file>/mdl/<model>.kh2fx.txt` (`port/runtime/mods/kh2_effects_fit.h`):

```text
switch kh2_models          # optional: drawn while that setting is on (a hud_settings.h key)
pax kh2fx/W_EX010.a.us     # the KH2 file, from the mods' root: a PAX, or a BAR whose entry of type 0x12 is one
scale 1                    # optional: times KH2's size (its centimetres as Days's metres, x 0.01)
ro_w00600_hit00 1          # while the model plays this animation, KH2's element 1 in its place
ro_w00600_hit01 2
ro_w14600_hit00 1 kh2fx/W_EX010_20.a.us   # an animation's element of its own PAX (one model, two keyblades' hits)
ba/ma/t1_mo.p.z/anm/ef_thd_0 1 kh2fx/THUNDER_2.mag   # the animation of that file alone (packs sharing a name)
otherwise ba/ch/ro/w_.p2#*/mdl/ro_w?????   # the game's other weapons (`*` any characters, `?` one) [<pax> [<element>]]
ef_item_01 1 after 15      # one more element for the animation, started 15 of KH2's steps (30 a second) later
ef_carg_1 2 kh2fx/CURE_2.mag after 0   # one more of another PAX, started with the first (0 steps)
ef_brzg_2 4 kh2fx/BLIZZARD_3.mag at 9   # one more, started at the game's animation's frame 9
B13E002_01 0 at 10         # an animation of `at` lines alone: its earliest its first element, nothing drawn (KH2's
B13E002_01 1 at 28         # nor the game's) before that frame
ef_brzr_3 0 kh2fx/BLIZZARD_2.mag size 5 times 2   # its scale 5 (in place of its record's), twice at one place
ef_brzg_2 1 kh2fx/BLIZZARD_3.mag turn 1.57 0 0 place 0 -50 0   # KH2's turn (radians) and place (cm, y down)
ef_brzg_1 continues ef_brzg_0   # the effect ef_brzg_0 started runs on through ef_brzg_1
b_xa_L001 continues b_xa_L000 b_xa_L002   # the effect runs on coming from any of them
ef_earl_2 ends ef_earl_1   # the effect ef_earl_1 started closes (its loops' ends played out); nothing drawn
E02 none                   # while the model plays E02 nothing is drawn, neither KH2's nor the game's (no pax needed)
ef_brzr_3 3 kh2fx/BLIZZARD_2.mag after 0 unscaled   # that element at KH2's size, the game's scale taken out
b_xa_B002we_b 38 at 5 bone 311 unscaled   # on a weapon's bone: the weapon model's root joint's size, not the bone's
ef_brzg_2 25 kh2fx/N_CM040_BTL.a.us size 3 facing   # facing the camera (with `world` on; the line's turn, place, root taken), at its size
ef_brzr_1 2 kh2fx/BLIZZARD_2.mag along 360 kill   # turned the way its model moves (at most 360 degrees a second);
                                                  # removed when its animation ends
hexa 5 frame               # on the game model's own frame as the game draws it (its heading and its roll), as a
                           # bound object's: `along` takes the model's +z alone
ef_miss 14 keep            # the game's own model drawn as well (by default the effect is drawn in its place)
pumpbom_red 4 at 2 keep before   # the game's own model (or its prop) until the effect starts, gone from then on
pumpbom_red 4 rate 0.75    # its steps three quarters as fast (over 0, to 10); between them it follows the camera
pumpbom_red 4 size 1.75 depth 1.75   # its layers' own pull toward the camera (ZcrctPos, pppKeZCrct's Pos) times 1.75,
                           # to a quarter of its distance at most: at the near plane or past the eye it was clipped
room kh1map/nm*            # only while the room is drawn as one of these map files (a trailing * a prefix), else the
                           # game's own
keep_shapes no_1           # those shapes of the game's model still drawn with the effect, the others not
B13E011_001 4 node EF_B13E01   # along that `weapon_model` node as the port places it (the game's own scale of the
                               # node left out); one effect through every animation drawn along the same node
B13E0010_01 0 until 30         # its loop closed (its ends played out) once the game's animation reaches frame 30
de_wa 4 spawn_until 15         # nothing more born from frame 15 (or once its model is gone): no layer started, no
                               # child, no particle; what was born lives out its life, then the effect ends
de_wa 4 hide 10                # that layer of its emitter (from 0, in its order) never born, drawn or as a child
* 16 kill unscaled             # while the model plays none of the animations named (or none: a held weapon, a
                               # shot), one effect as long as it is drawn, its frame unknown (no `at`, `until`)
xe_rifrect_00 11 fade 4        # at its end not played out: running on, its alpha to 0 over 4 of the game's
                               # frames, then removed with its children (KH2's loop end left out)
hidden_below 0.03              # drawn with its smallest axis under 0.03 of the world's units: as not drawn (its
                               # effect closes, KH2's own fade; a new one starts when it grows back)
alpha_restart              # started again when the game raises the model's alpha while it is drawn (a fade restarted)
prop                       # only while the model is drawn as a room's prop (its .kh2map.txt, docs/KH2_MAPS.md), not
                           # where the game's own is; `keep` on the lines draws the prop beside the effect
follow                     # once the model is gone, played out moving with the character that stood at its place
world                      # unbound elements on KH2's world axes at the model's place, not facing the camera
lift 0 87.5                # element 0 raised 87.5 of KH2's centimetres (on the world's or the model's axes)
scale 2 0.355              # element 2 (of any of the PAXes) sized x 0.355, its place kept (likewise)
lift 2 -51 kh2fx/CURE_2.mag     # `lift` or `scale` for that PAX's element alone: it wins over the line naming none
unscaled ef_carl_0         # that animation's effect at KH2's size: the scale the game draws the model at taken out
body 4 Bip01_Pelvis kh2fx/CURE_2.mag   # that element on the near character's joint carrying the node, as bound
unless ba/ef/i.p.z/mdl/ef_item   # nothing drawn while that model's KH2 effect plays within 2 units (one character)
unless mi/wd/wd_eh#46/mdl/eh_02rain anywhere  # ... while it plays anywhere (no `pax` needed)
body Bip01_Pelvis          # one effect per character, on the joint of its mod's model carrying that game node
hands 148 235              # the model drawn once a weapon: each copy that of the `weapon` model's nearest KH2 bone
ef_ax_Limit1_03 53 hand    # bound to the copy's own bone of those (its record's other: another copy's, not played)
b_xa_L002we_b 23 bone 309  # bound to KH2's bone 309 in place of its record's (a trail element, flag 0x10000:
                           # a trail on the weapon's bone while the animation's effect plays, then played out)
```

An element is one of the PAX's records in their order, on the directory entry it names (`read_effect_elements`): an
effect block and its emitter. The
pictures it cuts come from the file and from KH2's resident ones, `kh2fx/texcommon.dpd` (the KH2 Prizes mod's copy
in the HD PACK), with their HD pages `kh2fx/<file's name up to its first dot>/-<n>.dds` (`.png` where the
collection's are PNGs, N_HB040_BTL's) and `kh2fx/texcommon/`.
Re:Chain of Memories' effects, under `recomfx/`, draw from that game's resident pictures instead,
`recomfx/texcommon.dpd` and `recomfx/texcommon/` (docs/FORMATS.md; the HD tool's `--recom`), and KINGDOM HEARTS's,
under `kh1fx/`, from KH1's, `kh1fx/texcommon.dpd` and `kh1fx/texcommon/` (the HD tool's `--kh1`); a `kh1fx/` effect's one-sided models are culled by a clockwise front, KH1's winding (docs/KH2_MAPS.md, "KH1 effects"). The same run
copies the KH1 HD pictures maps' settings draw on Days's shapes (`KH1_PICTURES`) to `kh1map/<file>/-<page>.dds`
(docs/KH2_MAPS.md, Olympus Coliseum's platforms).

An effect lives while its model is drawn in each 3D list; a list that does not draw it ends it (played out where it
was, under that list's camera). With the 3D on both screens (Sora's memories) the game builds the two screens' worlds
on alternate frames (`Ov106_FrameTask` sets `data_0204be04`, the screen whose 3D runs), so `kh2_effects.cpp` keeps a
set of effects per screen (`World`, swapped in by `follow_screen`): neither screen ends the other's effects nor plays
them under its camera (verified only by reading the code: before, the effects restarted and drew in wrong places).

How the Days model faces the camera decides how its effect is drawn. A model drawn as full billboards (its render
program's BB, `NNSi_G3dFuncSbc_BB`) faces the camera whole, as an unbound element does by default; one whose main
shapes are Y-axis billboards (BBY) or on its own matrices stands upright, and an effect facing the camera in its place
tips with the camera's pitch (Demyx's and r2's Limits did): those take `world`, or `frame` where the shapes turn with
the model. `tools/hd/kh2_effect_billboards.py <nitrofs> [<settings> ...]` lists each settings file's model shapes by
the matrix they are drawn with (`nitro3d.shape_matrices`; a node under a billboarded one counted as billboarded) and
marks CHECK those with upright shapes drawn facing the camera: a hint to look at, not a verdict (some were judged in
game facing). With `--mod <HD PACK>` it reads each line's KH2 record: an element bound to its object (flag 1 on an
object point) is on the model's frame or world axes already, and a file of `none` lines draws nothing. Of what it
marked (2026-12-08), `S_END_A` took `world` (8 BBY hearts rising); the rest stay facing: the hits (`la_w00600_hit`,
`le_w00600_hit`, `E01`) because they are short bursts of camera-facing sprites (pppDrawMatrixFront) judged in game
facing (the effect dump's identity camera puts many of KH2's camera-facing draws at z -80, not only those hits' one
world-axes layer, so that depth says nothing about the frame they were made for), and Riku's orb (`B13E004_03`)
because its Re:COM element's discs are flat in x-y and would stand edge-on on the world's.

The port (`port/runtime/mods/kh2_effects.cpp`, sharing `kh2_fx_play.cpp` with the corridors) takes the model's
draw when it plays an animation its settings name (its joints', or a material one's by name, each with its frame:
the `NNSG3dAnmObj`'s +0 on anmJnt or anmMat), leaves its shapes
out and draws the effect at its place at 60 ticks a second of the game's frames: KH2's centimetres x 0.01 times
the model's own scale and the camera's, its axes the camera's as the model's billboards are (`NNSi_G3dFuncSbc_BB`;
the effect's front toward the viewer, KH2's up the screen's up). A new animation, or the same started again (its
frame going back), starts a new effect; the last, and one whose model is no longer drawn, plays out where its
model was. A repeating element (its emitter's repeat flag) is not started again when its animation loops: it runs
until its model plays another animation or is no longer drawn, then closes as KH2's `ryj::EFFECT::loop_end` closes
one (its layers stop looping, its objects end their lives). `KHDAYS_TRACE_KH2FX=1` logs each start.

In the HD pack, `EFFECTS` in `tools/hd/kh2_models.py` copies each effect file as the collection holds it into the
mod's `kh2fx/`, with its HD pages. The Kingdom Key's hits: `ba/ch/ro/w_.p2#160/mdl/ro_w00600_hit` plays
`ro_w00600_hit00` and `_hit01` (15 frames; `#173` is `ro_w13600_hit`, another keyblade's hit, left to the game),
drawn as `obj/W_EX010.a.us`'s elements 1 and 2. That PAX's five elements (the maintainer's 0, 1, 2, 3
and 10, read as the directory's 0 to 4) play block 0's emitter and block 1's four; 1 and 2 last 30 steps (1 s at
KH2's 30 a second, docs/FORMATS.md "Its steps"; the game's hit animation is 15 frames), their sparks within 60-140 cm and their ring 230 cm across, as large as Days's hit (2-4 of its
model's units) at x 0.01. Their pictures are texcommon's pages 0x2a00 and 0x2c60; the file's own page 0x3000 is
its HD `-0.dds`. Not yet compared with KH2 on screen; the maintainer judges it in game.
A hit on a wall or the ground, `ba/ef/haziki.p.z/mdl/ef_bghit00` playing `ef_bghit00` (its `ef_bghit_firl` left to
the game), is that PAX's element 3: the one KH2's `YS::ATTACK::hit_bg` starts by category (2 for a wall, 256 for the
other kind, and the attack's own bit above 32; element 3's record has 0x102 and bits 32-33). KH2 turns it by the
wall's normal (`VectorToAngle`); here it faces the camera as the hits do.

**Each keyblade's own.** `weapon <model> [<pax> [<element>]]` gives a weapon its own PAX and element (`none`: the
game's effect with it). Roxas's other KH2 keyblades keep `W_EX010`'s order (0 appearing, 1 and 2 the hits, 3 the wall
hit by its category 0x102, 4 the trail, id 10): `W_EX010_10` (ro_w13600; the trail's points 0.95 and 3.57 of bone 2)
and `W_EX010_P0` (ro_w9999a; its appearing turned -90 degrees about x and 90 about y, the trail's points 1.11 and
4.23, turned -1.065 about y); `W_EX010_W0` (ro_w15600) has four, no appearing (KH2 starts none): 0 and 1 the hits, 2
the wall hit, 3 the trail (flags 0x10a09: its colour the object's too, not drawn here). Their files: `_10` and `_P0`
in kh2_sixth, `_W0` in kh2_first. Days's: each keyblade's hit (`w_.p2#173 ro_w13600_hit` playing the Kingdom Key's
animation names, `#174 ro_w15600_hit`, `#168 ro_w9999a_hit`) and trail (`#61`, `#62`, `#66`) its own file, the
appearing (`ef_kba00`) and the wall hit (`ef_bghit00`) one for all, named per weapon: the appearing goes with the
first KH2 keyblade drawn (a waiting effect made that weapon's), the wall hit with the one drawn last this second.
The two-keyblade Roxas (`r2`) holds `ro_w13600` (`W_EX010_10`, left hand, `w_.p2#0`) and `ro_w14600`
(`W_EX010_20`, right hand, `#80`, kh2_sixth; its elements in `W_EX010`'s order). Its hit model (`#160`) holds both
keyblades' animations, each drawn from its keyblade's file: `ro_w13600_hit00`/`01` `W_EX010_10`'s 1 and 2,
`ro_w14600_hit00`/`01` `W_EX010_20`'s (an animation line's own PAX). Its wall hit is `W_EX010_20`'s element 3 with
either keyblade; it has no appearing (its keyblades always out). Its trail model (`#40 bf_w00_trace`) holds both
keyblades' trails, each its own shape and material: `tra_a` (picture `ri_w14600_tra`, the dark blue one) and
`tra_b` (`ro_w13600_tra`, the bright one), drawn under nodes `tra_a00`-`03` and `tra_b00`-`03`. Each `weapon` line
names its shape last (`weapon <model> <pax> <element> <shape>`), and each keyblade's KH2 trail runs while the game
sends its shape: the shape the SHP command sends is told by its display list (NNSG3dResShpData's ofsDL, the list
NNSi_G3dFuncSbcSHP passes on; the nodes' descriptions all come before the shapes, so the node is no guide). A
shape whose keyblade has no KH2 model drawn stays the game's. After its shape a trail's `weapon` line may say
`colour <rrggbb>` (that trail's colour, in place of the file's) and `points <a> <b>` (its two points along their
bones in place of its record's BonePos ratios, as KH2 writes them: W_EX010's -0.65 -3.7 of bone 2, 21.1 cm; a longer
or shorter trail on the same bones) and `bones <a> <b>` (the KH2 bones those points lie on, in place of its record's
BonePos bones: one record on another of the same model's weapons). A weapon model drawn more than once a frame, each
draw placing only some of its joints (`held_by`: Axel's chakram once per hand), is followed joint by joint from the
last draw that placed it, so each hand's trail finds its own chakram: a draw places the joint it holds and those
under it (the rest are carried rigidly at their rest from it, the other chakram a body's width off). After its
element the `trail` line may say `loop [<from> <to>]`: a trail element that ends on its own repeats (loop_emitter, as
an animation line's `loop`) while its shape shows, then plays out.

**Axel's chakrams.** His hits (`ba/ch/ax/w_.p2#160 ax_w00600_hit`: `ax_w00600_hit00` and `_hit01`, 15 frames each)
are `obj/B_EX110_LV99.a.us`'s records 3 and 46 (kh2_fifth; the maintainer's choice), both unbound (bone 0, flag 0):
record 3 (directory number 3, block 2's emitter 1) a burst up to 345 cm across, gone by KH2's step 20; record 46
(directory number 35, block 1's emitter 32) one quad about 80 cm across, gone by step 30. A record's Id is its place
in the table here, so the settings' element is the maintainer's "pax ID" and the directory number the "effect ID".
The file's 21 HD pages are its PAX's (`--hd`). His trail model is `#40 ax_w00_trace` (no `ax_100_trace` in the file):
two shapes, `tra_a` on node `tra_a` (1) under `tra_a00`-`03` and `tra_b` on `tra_b` (6) under `tra_b00`-`03`, one
material (`ef_ax03`), its animations `ax_w00_trace000`-`011` as long as his attacks `b_ax_B000`-`B011` (24 to 42
frames). Posed together (the studio's loader) over every second frame of all twelve, `tra_a` while shown lies
nearer his right hand (`ax_h_R`) in all 73 frames, `tra_b` nearer the left (`ax_h_L`) in all 61. B_EX110_LV99's
record 2 (flag 0x10000, bound to bone 235) is the only one with two points from bones: BonePos 148 and 148 at -1.1
and 1.07 of the bone's 53.35 cm. KH2 takes those points from the record's bones, not its bound bone
(`ryj::PAX::MANAGER::get_obj_data`, PS3 0x2b4db8: `get_bone_pos` with +0x40 and RatioA, +0x42 and RatioB), so as
KH2 has it the element follows chakram 148, the left hand's (bone 147 carries it, `axel_h.motions.txt`); 235 (the
right's) is as long. So `ax_w00_trace.kh2fx.txt` plays record 2 for each shape on the KH2 chakram (`ax_w00600`):
`tra_b` with the record's own bones, `tra_a` with `bones 235 235` (the maintainer's choice: the record's points on
the right chakram, KH2 having one trail record for both). Whether KH2 runs record 2 for both chakrams at once is not
known from the file; the port runs each while the game shows its shape. Record 2's emitter is 8 steps long and does
not repeat (its one layer lives 8 steps; W_EX010's keyblade trail repeats), and B_EX110.mset starts it once, in 50A at
frame 18 (trigger id 1: `YS::ANMATR::ExecTriggerCallback` → `TriggerEffect` → `ryj::PAX::start` with the trigger's
parameter as the record Id), as that motion's attack range 18-30 opens. As KH2 plays it the trail ends long before
Days's trail shapes (24 to 42 frames), so the settings loop it (the maintainer's). Its colour (0x2b) is set full at
step 0 and held; at step 5 0x1f/0x27 start it falling, to its end at 8: the same layout as W_EX010's trail (full from
0, falling from 1 to 5), which KH2 loops over 0-1. Looping all 0-8 restarted the swing every 8 steps (a frame drawn
empty each time, then its start again); `trail 2 loop 4 5` plays 0-5 once, holds its last full step while the shape
shows, then plays 5-8 as its fade at once (the player: full colour every frame, the fade the step after the stop, as
W_EX010's; looping 0-5 held it full up to 5 steps past the stop).

**Axel's Limit.** His Limit draws four models of `ba/ch/ax` (the decomp, ov031): `li_e0 ef_ax_Limit1` twice, one copy
at each body joint his chakrams are carried on (`ax_h_L`, `ax_h_R`, looked up by name in `Ov031_ActorCtor` and drawn
at by `Ov031_configureSubObjectSlot`), so it shows on the chakrams; the right copy while the Limit runs, the left at
its second level (`Ov031_updateSubObjectsAndRebind`). Each plays `_01` then `_02` (looping), `_03` once on `b_ax_L001`'s
throw (the right copy) or when the Limit ends, `_04` on `L002`'s (both: `Ov031_ActorApplyModeChange`). The shots
(`Ov031_ActorCreateSubObjects`): `li_e2 ef_ax_Limit3` thrown by L001 at frame 9, `li_e3 ef_ax_Limit4` by L002 at
frame 18, and three `li_e4 ef_ax_Limit5` 120 degrees apart from Limit4's burst (`Ov031_emitTripleSpreadShots`); each
plays `_01` (9 frames, looping) while it flies and `_02` (21 frames) its burst (`Ov022_SpawnShot`, then
`Ov022_StepStandingShot` or, Limit5's, `Ov031_advanceProjectileAndSteer`). Limit3's and Limit5's animations are
`li_ea2`'s and `li_ea4`'s; there is no Limit2. All from B_EX110_LV99 (the maintainer's records): Limit1 plays 49 (the
right chakram's, bone 235) and 50 (the left's, 148), one repeating start and loop (directory number 38) running on
through `_02` (`continues`), with 9 and 8 (number 8) on `_01` alone, and 53 (number 40, on 148 alone in KH2) on `_03`
and `_04`. The two copies play the same animation names, so the settings name the chakram's bones (`hands 148 235`):
each copy is that of the KH2 chakram's bone nearest where it is drawn, plays the records bound to it (the other's left
out; a first element of the other's runs silent, its later ones drawn) and `hand` puts 53 on its own bone. Later
elements of a bound effect are bound to its weapon too. The shots' `_01` is record 32 (number 23: a ring of fire in
its x-z plane, about 120 cm out at scale 1, 64 steps, not repeating: `once`, started 4 steps in: `skip 4`, removed when the burst starts as Days's
model turns to it: `kill`) on the shot's frame (`frame`; its record binds it to bone 235, which a shot has not), as
Days's fire discs lie in its x-z plane, sized to Days's largest disc while `_01` plays (posed with the studio's loader;
its pictures fill their squares): Limit3's 0.73 units out (`size 0.61`; Limit3 is posed with `li_ea2`'s `_01` by
node number, as NNS binds it, though that animation has 18 nodes to the model's 17), Limit4's 1.64 (`size 1.37`),
Limit5's 0.375 (`size 0.31`; its 8.5-unit flame, Fire07, not matched). The bursts: Limit3's record 4 at the shot's
place (its record's place, (0, -179.45, -218.28) cm, left out) 8 steps in (`skip 8`) with 5 at size 2; Limit4's 5 at size 2;
Limit5's 5 at size 2 and 37 (number 28) at its place, twice, one half a turn about x (upside down).

**Marluxia's scythe.** His hits (`ba/ch/ma/w_.p2#160 ma_w00600_hit`: `ma_w00600_hit00` and `_hit01`, 15 frames each)
are `obj/N_CM000_BTL.a.us`'s records 3 (directory number 3, block 3's emitter 0) and 27 (number 20, emitter 2)
(kh2_fifth; the maintainer's choice), both unbound bursts up to about 480 cm across lasting 30 of KH2's steps. His
trail model, `#40 ma_w00_trace`, has one shape (`tra`) and plays `ma_w00_trace000`-`011` (24 to 51 frames, and their
`b`s from `t2.p2`). The file has six trails (flag 0x10000, both points on bone 258, his scythe's, moved by the record's
place and turn: (126, 0, 18) and (126.5, 0, -150.6) cm), each started by one attack in N_CM000_BTL.mset (trigger id 1
with the record Id): 50A 44, 52A 45, 53A 46, 54A 47, 55A 48, 70A 64. Only record 45 (number 36, block 12's emitter 1)
repeats (its emitter's two layers loop 0-18), running through 52A's two hits (attack ranges 11-19 and 29-39); the
others are one swing of 10 to 43 steps. The maintainer asked for a looping one if the file had one, so the trail is
record 45 on the KH2 scythe (`ma_w00600`, N_CM000_BTL's mesh 4 on bone 258), running while the shape shows and
closing with KH2's loop end, as W_EX010's.

**Larxene's knives.** Her hits (`ba/ch/la/w_.p2#160 la_w00600_hit`: `la_w00600_hit00`, `_hit01` and `_hit02`, 15
frames each) are `obj/B_EX400.a.us`'s (kh2_fifth; its 20 HD pages) record 45 (directory number 31, block 3's emitter
1, 50 steps) on `_hit00` and `_hit01` and record 17 (number 12, block 2's emitter 2, 35 steps) on `_hit02`, both
unbound (the maintainer's choice). Each opens with a flash about 1190 and 1400 cm wide at scale 1 (their records'
scales 1.234 and 1.612 on top), then holds at 300-400 cm. B_EX400 has no trail: none of its 56 records has flag
0x10000, so her trail models stay the game's.

**Vexen's shield.** His hits (`ba/ch/ve/w_.p2#160 ve_w00600_hit`: `ve_w00600_hit00` and `_hit01`, 15 frames each)
are both `obj/W_EX030_B0.a.us`'s one effect (kh2_sixth; a shield of Goofy's, `go_w02600`'s model): record 0 (Id 1,
block 0's emitter 0), unbound, 26 steps, about 250-300 cm across (the maintainer's choice). It draws from KH2's
resident pictures alone, so the file has no HD pages of its own. It has no trail; his trail models stay the game's.

**Zexion's lexicon.** His hits (`ba/ch/ze/w_.p2#160 ze_w00600_hit`: `ze_w00600_hit00` and `_hit01`, 15 frames each)
are both `obj/B_EX380.a.us`'s record 3 (kh2_fifth, its 7 HD pages; directory number 3, Id 6, block 1's emitter 0;
the maintainer's choice): unbound, about 600 cm across, gone by KH2's step 25. B_EX380 has no trail (none of its 8
records has flag 0x10000): his trail models stay the game's.

**Lexaeus's axe sword.** His hits (`ba/ch/le/w_.p2#160 le_w00600_hit`: `le_w00600_hit00` and `_hit01`, 15 frames
each) are `obj/N_CM020_BTL.a.us`'s (kh2_fifth, its 29 HD pages) records 17 (directory number 14, block 3's emitter
0: about 1230 cm across at its start, gone by step 20) and 18 (number 15, emitter 1: up to about 3300 cm across at
step 10), both unbound (the maintainer's choice). His trail model, `#40 le_w00_trace`, has one shape (`tra`) and plays
`le_w00_trace000`-`011` (24 to 51 frames). The file's five trails all lie on bone 227 (the axe sword's: the KH2 model
`le_w00600` is N_CM020_BTL's mesh 3 on it), their points moved by the record's place and turn, and N_CM020_BTL.mset
starts them (trigger id 1): 50A 27 and 28 together (102.7-145 and 18-109.6 cm along the bone), 51A 29, 70A 30 and 31
together (90-144 and 0-108 cm). Only record 29 (number 24, block 7's emitter 2) repeats (its layer loops steps 2-3;
the others are one swing of 14 to 24 steps), and only it spans the blade in one piece (0 to 126.3 cm along the bone,
18 cm off it), so the trail is record 29, running while the shape shows and closing with KH2's loop end, as
W_EX010's (the maintainer asked for the most fitting, looping).

**Demyx's sitar.** His hits (`ba/ch/de/w_.p2#160 de_w00600_hit`: `de_w00600_hit00` and `_hit01`, 15 frames each)
are both `obj/B_EX120_HB.a.us`'s record 2 (kh2_fifth, its 12 HD pages; directory number 2, block 0's emitter 1;
the maintainer's choice): unbound, 30 steps, about 980 cm wide at its start, then 300-500 cm. His trail model, `#40
de_w00_trace`, has one shape (`tra`) and plays `de_w00_trace000`-`009` (24 to 48 frames). The file's three trails lie
on bone 264 (the sitar's) and B_EX120_HB.mset starts them (trigger id 1): 50A 5 (one hit), 51A 4 (through a five-hit
combo), 61A 7 (one hit, 30 frames in). None repeats. 4 and 5 share their points (-0.51 and 1.06 of the bone's length,
no adjust; 7's 0 and 1.1) and their colour: full, then a 5-step fade, 4's after 100 steps, 5's after 10. Closing a
trail only stops its loops, so one closed before its fade plays on to it: 4 would stay lit up to 100 steps after
Days's shape is gone (the player: still full 50 frames after the stop). The trail is record 5 with `loop 9 10`, its
last full step looped while the shape shows, KH2's 5-step end after (gone 5 frames after the stop; the maintainer
asked for the most fitting, looped).

**Demyx's Limit and water.** Each of his Limit's models plays one animation of its own name, facing the camera at the
model's place (the maintainer's elements): `ba/ch/de/li_e0.p.z ef_de_Limit01` (21 frames; opened by
`Ov036_OpenSecondarySubObjects` as channel 1's sub-object) is `obj/B_EX120_HB.a.us`'s record 8 (directory number 0,
block 0's emitter 0, 40 steps, unbound); `li_e1 ef_de_Limit03` (21 frames, channel 2's) its record 3 (number 3, block
2's emitter 0, 45 steps); `li_e2 ef_de_Limit02` (9 frames, registered by `Ov036_InitGlobalRecordAndForward`) and
`li_e3 ef_de_Limit02_02` (15 frames; its opener not traced) both the system PAX's (`00effect.bar`) pax ID 12, its
record 8 (number 12, block 0's emitter 7, unbound). His water, `ba/ch/de/ef_wa.p.z de_wa` (15 frames, registered by
`Ov036_InitRegionRecordAndZero`), is `obj/N_HB040_BTL.a.us`'s record 4 (kh2_fifth; directory number 4, block 2's
emitter 1, unbound; its 20 HD pages PNGs in the collection, installed as they are). Unbound elements drawn facing the
camera take no record's place, turn or size (`draw_at`), so each was measured against its Days model's shapes in the
model's own space (Days's units, KH2's centimetres x 0.01, KH2's x and y turned): Limit01's column is Days's at its
record's size (0.55: 10.9 high and 2.3 out, Days's 10.4 and 2.2; at KH2's own, twice as high). It is drawn on KH2's
world axes (`world`, which takes the record's size): Days's column stands upright (its Plane01, 04 and 06 Y-axis
billboards, SBC BBY, Plane07 alone a full one; the other Limit models' and the water's all full ones, BB), as KH2's
own does (pppDrawMatrixWood, two small shapes pppDrawMatrixFront), and facing the camera tipped the whole column with
the camera's pitch; Limit03 (6.6 out at its widest, Days's disc 6.3) and Limit02_02 (4.6, Days's 3.7) centred on the
place as Days's are, at KH2's size; Limit02's Days shapes are raised, centred 0.96 over the place (`facing size 1
place 0 -96 0`), and the water's 0.94 (`place 0 -94 0`). The water's emitter runs 67 steps, its layers starting at 0,
17, 29, 35 and 55, longer than Days's; `spawn_until 15` (the maintainer's choice) lets nothing more be born from
Days's frame 15 (`EffectInstance::stop_spawning`, not KH2's): the later layers never start, what was born lives out
its life. Its layer 10, a glow 2.4 units across behind the ring lasting all 67 steps, is left out (`hide 10`, the
maintainer's choice); the effect then draws nothing after its 28th step.

**Xigbar's arrowguns.** All from `obj/B_EX140.a.us` (kh2_fifth), the maintainer's records: the user's "pax ID" is a
record's Id, its "effect" the record's directory number. Days draws his left gun from `ba/ch/xi/w_.p2` entry 0 and his
right from entry 80 (`Ov002_BindActorResources`: for character kind 2 the second part's entry is 0x50 on), on `xig_h_L`
and `xig_h_R` (`Ov032_Boot`; the +0x528 and +0x558 matrices). His shot, `w_.p2#40 xi_w00600_sh` (40 + the weapon's byte,
`Ov032_SceneSetup`), plays `xi_w00600_sh00` (6 frames) once on the firing hand's matrix (`Ov032_SpawnAttachEffects`),
its flash along +z for Days's barrel (its tip 0.96 out): pax ID 91 (record 60, number 1; KH2's on the rod's bone 235, 72
cm out, its flash along the element's -y). The guns drawn are KH2's, whose rods reach past Days's barrel (KH2's rest
pose: the gun body to 0.99 m, the rod to 1.48), so placed on Days's hand frame the flash sat inside the drawn gun: it is
bound as KH2 binds it, on the rod of the gun nearest the copy (both guns `weapon` lines, `hands 235 240`, the line's
`hand`), KH2's turn and size. His bullet, `w_.p2#140 xi_w00600_bu` (`Ov032_CreateSubObject`; `Ov032_SpawnShot` and
`Ov022_SpawnShot`: 0.8-1.2 units a tick, 5-25 units, 30 ticks), drawn along its way (`Ov022_DrawShot`), plays its own
entry's `xi_w99990_bu00` (1 frame) or, a full shot, `_bu01` (6): pax ID 17 (record 1, number 2: unbound, repeating, a
streak along +z) on its frame, `once kill`. Its hits, `w_.p2#160 xi_w00600_hit` (`Ov022_ResolveShotHit`, turned to the
shot's way; `_hit00` normal, `_hit01` full; all full billboards, centred on the place), pax ID 18 (record 2, number 3)
facing the camera, turned in its own axes so its +x, along which its sparks fly (KH2 turns it along the shot), comes
toward the viewer (`facing turn 0 1.5708 0`): facing as it was, the burst lay 1-2 m to the screen's right of Days's. His
reload, `w_.p2#120 xi_w00600_re`, is two copies, one on each hand (`Ov032_EffectTick`), playing `xi_w00600_re00` (36
frames) in modes 0x1b and 0x1c on the body's frame less 2: pax IDs 41 and 42 (records 17 and 18, both number 16) bound
in KH2 to the right gun's bone 232 and the left's 237. Both guns are `weapon` lines, and `hands 232 237` finds each
copy's bone on whichever weapon model placed it in the last frames (`hand_of`; one model per gun, not Axel's one model
in both hands). A copy's record bound to the other gun's bone is silent (`other_hand`): it neither waits for that bone
on its own gun's model nor moves to another weapon (`draw_bound`), else the left copy, waiting for 232 on the left gun,
gave up after 15 frames and drew Days's model. Days's `re00` shows from its frame 15 (its material's alpha 0 before, 21
then 31 to 24, fading by 30), so KH2's starts there (`at 15`). The Limit (`Ov032_*`): `li_e1 ef_xi_Limit3` at his place
+ (0.08, 5.04, 0.43) turned with his heading (`Ov032_EffectBlockPlace`) plays `_01` (12 frames) from the Limit's 29th
frame through his aiming and hovering (`Ov032_HoverStep`) and again after each shot, `_02` (18) once at a shot and `_03`
at a charged one (`Ov032_EffectBlockStop`; `Ov022_IsSlotReady`). `_01` is pax ID 34 (record 10, number 9; on the object
in KH2, 108 cm up and 21 along -z, rolled -0.388; repeating, a charge sphere with streaks reaching 1.6 m along -z), on
the model's frame at its place with its -z on +z (`turn 0 3.1416 -0.388`), `once`; `_02` and `_03` pax ID 80 (record 50,
number 45; on the rod in KH2) and 35 (record 11, number 10; on the object, 115 cm up and 68 ahead, turned 88 degrees
about x), each on the model's frame at its place with its -y on +z (`turn -1.5708 0 0`, `-1.539 0 0`). `li_e0
ef_xi_Limit2`, the Limit's shot (`Ov032_ShotStep`: from his place + (0.07, 5.5, 1.06) along his heading, 25 units),
`_01` normal and `_02` charged (15 frames each): pax IDs 82 (record 52, number 46) and 36 (record 12, number 11),
streaks along +z on its frame, `once kill`. 36's streak is 170 cm x its record's 2.998, 5.1 m, against Days's beam
model's 4.2 units (before the game's scale): KH2's own size. `li_e2 ef_xi_Limit1` where that shot lands, hit or miss
(effect slot 5), `_01` and `_02` (18 frames, full billboards, centred): pax IDs 83 (record 53, number 47; its sparks
along +x, turned toward the viewer as the hits') and 37 (record 13, number 12; centred already) facing the camera. Every
frame-drawn one is `unscaled`: KH2's size.

**Xaldin's lances and Limit.** All from `obj/B_EX130.a.us` (kh2_fifth), the maintainer's records. His two held lances
are `w_.p2#0 xa_w00600a` (nodes `xa_w_L`, `xa_w_R01` on KH2's lance bones 311 and 313) and his four thrown ones
`w_.p2#80 xa_w00600b` (`xa_w00`-`03` on 311, 309, 313, 315); each model is its own `weapon`, every line `keep` so the
KH2 lances stay drawn. B_EX130's lance joints are 168.8 cm long, x along the lance, the point at -205 cm. The thrown
lances' flash, material `ef_xa_w00_b` (left out with the model), shows as they appear and vanish in his attacks (w_.p2
190-194 and 221's `we_b` animations, two flashes each but `Ca004`'s one) and at the Limit's start and end (li_ea1's
`b_xa_L000we_b`, `L004we_b`); from the frame it first shows, pax ID 38 (record 38, number 19: at the point, 216 cm along
bone 317, turned 90 degrees about x) plays on each lance by `bone` (`L000we_b`'s at 0: its joint animation is one frame,
the material one 12, and the port reads the joint one's frame). Days's lances scale in from 0.2 and are 1.5 to 3.1 times
their size thrown (`B005`, `B002`, the final attack's `L003` from frame 14 to 26); the flash and 78 keep KH2's size
throughout (`unscaled` on a weapon's bone: the size of the weapon model's root joint `kh2_0`, not of the bone; the
maintainer's), placed at the point as the lance's size puts it. Days's flash is a material keyed to the weapon's frame,
so a held guard looping back past it shows none: a non-repeating effect whose animation goes back to a frame past its
start starts again without the `at` lines (its first included) whose frames it went back past. His Limit (stages
0x2e-0x32, `Ov034_ApplyModeChange`; body `b_xa_L000`-`L004`, held lances `li_ea0`, thrown `li_ea1`) has one Days effect,
`li_e2 ef_xa_Limit01`, shown three ways by which of its ten materials its stage draws (cull mode 0 hides, 3 draws both
sides): Particle01 on him through 0x2f (his place 0.95 up, 0.8 size), Particle01 and the winds at his anchor in the
attack (0x30, from its timer 6, `Ov022_GetEffectAnchor`), all ten at his place in the final attack (0x31 or 0x33, timer
18 to 24; `Ov034_DriveGuardSequence`, `Ov034_PickSourcePosAndDraw`). It is left out (`none`) and KH2's take its stages:
pax IDs 7 (record 7, number 2: his chest, bone 98, `body 7 Bip01_Spine1`) and 101 (record 101, number 27: his object 170
cm up), both repeating, on his body from `b_xa_L000` through every stage (`continues` naming the others) until the Limit
ends; in the attack (`L002we_a`, `L002we_b`) KH2's swing trail record 23 on each of the six lances (`bone`, `loop 9
10`); in the final attack (`L003we_b`) pax ID 78 (record 78, number 22: on lance bone 309 by its place, 212 cm along it)
at frame 18 and 39 (record 39, number 20: on his object) at 20, 2 of Days's frames later, the maintainer's delay. The
timer is taken as the stage's animation frame (both start with the stage; not checked). His swing trail, `w_.p2#40
xa_w00_trace`, has two shapes, `tra_a` riding `xa_w_R01`'s lance and `tra_b` `xa_w_L`'s (their nearest points 0.16 from
it against 0.6 to 1.9 from the other through all eight `xa_w00_trace` animations, each played with the `b_xa_B`
held-lance animation of its number): records 28 (bone 313) and 24 (311) by shape; the file's lance trails are records
23-34 and 86-97 (two emitters, six bones 307-317 each) and 107-122, none repeating; 23-34's emitter 0 is the longest (15
steps: full 3-10, fading 11-14) and lies on the blade (0.53 to 1.26 of the bone), so it loops steps 9-10 while Days's
shape shows. His hits, `w_.p2#160 xa_w00600_hit` (`_hit00`, `_hit01`), are pax ID 35 (record 35, number 16: unbound,
centred camera-facing sprites) facing the camera. A trail element named on an animation's line runs as a trail
(`as_trail`, `animation_trails`) on its weapon's bones; an element KH2 binds to its object's point (0x4000-0x4009) is
never put on a `weapon` model's bone.

**Luxord's card hits.** His one KH2 effect (the maintainer's): `w_.p2#160 lu_w00600_hit` (160 + the weapon's byte;
`_hit00` a normal hit, `_hit01` a full one, 15 frames each, ten full billboards) is `obj/B_EX150.a.us` (kh2_fifth)'s pax
ID 8 for both: record 8, effect 8, block 3's emitter 0 (26 steps, no repeat), unbound at 1.378, camera-facing shapes and
sprites centred on its place, so drawn facing the camera at the model's place with no turn. His Limit (ov039: the wheel
`ef_lu_Limit01`, its result `ef_lu_Limit02`, the bursts `ef_lu_Limit03`) stays Days's.

**Xemnas's blades, shots and reflect.** From `obj/B_EX170_LAST.a.us` and `obj/B_EX170.a.us` (kh2_fifth), the
maintainer's records. His kind (0xd) loads `w_.p2` entry 0 for both parts (`Ov002_BindActorResources`), each its own
render object on `xe_h_L` and `xe_h_R` (`Ov043_Construct`); `xe_w00600` plays no animation of its own, so `* 3` and `* 4
after 0`: pax IDs 3 and 4 (records 3 and 4, effect 2: block 2's emitter 0, repeating), bound to his KH2 body's blade
bones 311 (right, by kh2_286) and 173 (left, by 148), 1.3 m long. The body's two models are the `weapon` lines
(`def.p.z/mdl/xemnas`, `def_h.p.z/mdl/xemnas_h`: `Ov043_Construct` loads one), and `hands 311 173` plays each record on
its own copy. Days hides them by their nodes' scale, not by leaving them out: `xe_h_L` and `xe_h_R` stand at 0.01 on
every axis in his idle, moves, damage and Limit, grow in his attacks (`b_xe_B000`-`B016`: to 2.5 along the blade, 1
across) and thin to 0.01 first as they go (`b_xe_B003` 26-31). With `hidden_below 0.03` a copy drawn thinner than that
counts as not drawn: KH2's blade closes with its own fade (its loop end) and starts again from its first step when
Days's grows back (the maintainer's: KH2's own fade in and out, not the blade scaled). His trail, `w_.p2#40
xe_w00_trace`: `tra_a` follows his right hand and `tra_b` his left (0.03-0.06 from it against 0.6-1.4 from the other
through `xe_w00_trace000`-`005` with `b_xe_B000`-`B005`), records 5 (bone 311) and 6 (173), effect 3, block 2's emitter
1, already repeating (steps 2-3 looped); the file's other blade trails are 78-81 (one swing each) and 93-94 (the same
emitter as 5-6), all from -0.04 to 1.26 of the bone. His hits (`w_.p2#160 xe_w00600_hit`, `_hit00` and `_hit01`, full
billboards) are pax ID 7 (record 7, effect 4: unbound, centred) facing the camera. His thrown blade, `w_.p2#190
xe_w00600b` (his shot group, `Ov043_BuildPeerGroup`; each shot its own render object, `Ov022_DrawShot`), is pax ID 16
(record 16, effect 13: one repeating 80 cm sprite) facing the camera, `* 16 kill unscaled`. His reflect, `ef_rg.p.z
xe_rifrect_00` (`Ov043_DriveScriptNode`: in his guard, mode 0x11, its material animation `xe_rifrect_00` at the body's
frame wrapped, at his place and heading turned half round; a counter, 0x12, plays `xe_rifrect_01`; else it plays on to
its end and is no longer drawn), two planes on the model's matrices facing its z, 1.1 out along +z and centred 1.29 up,
is `B_EX170.a.us`'s pax ID 11 (record 11, effect 8: block 4's emitter 0, 63 steps, repeating; walls facing z, centred 30
cm under its place) on the model's frame with `place 0 -159 110`; repeating, it is not started again as the guard comes
round. When Days's goes (`xe_rifrect_01`, which stays Days's, or no longer drawn) it is not closed by KH2's loop end
(the maintainer's: it looked wrong) but runs on, its alpha down to 0 over 4 of the game's frames, then removed with its
children (`fade 4`).

**Saix's claymore.** The boss Saix's trail and hits (the maintainer's), from `obj/B_EX160.a.us` (kh2_fifth). His trail,
`w_.p2#40 sa_w00_trace` (one shape, `tra`), is record 19 (repeating, steps 3-5, on the claymore's bone 379) on his KH2
claymore `w_.p2#0 sa_w00600` (B_EX160's own meshes), as `Ms/53.p#32 K` on the boss's. His hits, `w_.p2#160
sa_w00600_hit` (full billboards), are the boss's two: `_hit00` record 1 (`016_hit00`), `_hit01` record 2 (`016_hit01`),
unbound, facing the camera. His Limit's shockwaves, `li_e0.p.z ef_sa_Limit01` (six slots: `Ov033_LaunchProjectile` plays
`_01`, `_02` or `_03` by kind at its point, turned to his heading, tilted at random in the air), are records 4 (`_01`,
`_02`: flat rings) and 21 (`_03`: a 3D shockwave) on the model's own frame (`frame`), KH2's widest circle sized to
Days's (the maintainer's): Days's ground ring (`s_00`, a mirrored quarter picture whose ring reaches 0.95 of the quad)
widens to 2.40 units in `_01` and 2.98 in `_02`, its burst disc (`s_08`, 0.98 of the quad) to 4.79 in `_03`; KH2's
widest ring is 708 cm (record 4) and its shell 596 cm across (record 21, step 16), so `size 0.34`, `0.42` and `0.8`. His
weapon flash, `li_e1.p.z ef_sa_Limit02` (the effect block's main slot, drawn on `+0x558`, `sa_h_R`'s matrix: the
claymore's hand), is record 7 bound as KH2 binds it to the claymore's bone 379, as the boss's `016_weapon`.

**Riku and Mickey.** Their KH2 keyblades take their KH2 files' effects (all in kh2_sixth), each trail and hit model
its own settings: Riku's Way to the Dawn (`ba/ch/ri/w_.p2#1 ri_w01600`, `W_EH000`: 0 appearing, 1 and 2 the hits, 3
the trail, no wall hit) with its trail `#41 ri_w01600_trace` and hits `#161 ri_w01600_hit`; his `#2 ri_w14600`
(`W_EX010_20`) with `#42 ri_w00_trace` (its picture `ri_w14600_tra`) and `#162 ro_w14600_hit` (playing
`ro_w00600_hit00`/`01`); Mickey's `ba/ch/mi/w_.p2#0 mi_w00600` (`W_EX200`: 0 and 1 the hits, 2 the wall hit, 3 the
trail, no appearing) with `#40 mi_w00_trace` and `#160 mi_w00600_hit`, and `#1 mi_w01600` (`W_EX010_30`, `W_EX010`'s
order) with `#41 mi_w01600_trace` and `#161 mi_w01600_hit`. The wall hit: W_EX010's with Way to the Dawn, each other
keyblade's own. Riku's `#0 ri_w00600` has no KH2 model: its trail and hits stay the game's. Only Roxas has an
appearing (the others start with their weapons out).

**Keyblades with no KH2 model.** Roxas's other keyblades (`ba/ch/ro/w_.p2` entries 0-27, each `ro_w` and five
characters; their trails `_trace` and hits `_hit` longer), the game's or a mod's not made from KH2, take `W_EX010`'s
appearing (element 0), their trails and hits staying the game's: an `otherwise <pattern>` line in the appearing's
settings. The port notes each game model drawn whose name matches a settings' pattern (every model's draw passes
`khdays_kh2_effects_begin`), and a matching one drawn later than any `weapon` model of the settings makes the effect
that line's. The appearing is bound (flag 1) to the blade the hand would hold a KH2 keyblade's by: the holder's
`weapon_motions` bone as it holds the weapon now (`HeldWeapon::blade`, models.cpp `hold`; the body by the effect's
folder, as a `held` weapon model finds its body: `khdays_models_held_blade`), the element's own turn on it as on a KH2
keyblade's bone 2, so it lies along the keyblade as the port attaches it (no white flash: no KH2 model). The appearing
starts a few frames before the game draws its keyblade: it waits (up to 15 frames) for one of the `weapon`
keyblades, and a matching game keyblade drawn meanwhile turns it into `otherwise`'s, started then. Only Roxas has an
appearing. The wall hit's settings say `otherwise *`: with none of their keyblades drawn in the last second, any
character's wall hit is `W_EX010`'s element 3 (`*` alone matches whatever is drawn, no draw noted for it).

**The recovery in the air.** `ba/ef/ar.p.z/mdl/ef_airrecovery` (loaded by `Ov022_SetUpArmEffect`, its one animation
`ef_airrecovery`) is Sora's `P_EX100.a.us` (kh2_sixth; its 8 effect pages `-0` to `-7`, `-8` the file's `face`
texture) element 0: block 0's emitter, 17 ticks, two swirls about 75 cm out and a flat disc 280-400 cm across, on
texcommon's pages 0x2d00 and 0x2d40. Its record binds it (flag 1) to bone 0x4000, which
`YS::OBJ::get_bone_matrix` makes the object itself (its matrix at its position, `get_pos`), placed 119 cm above it
(translate y -119, KH2's y down) at x 1.145. With no `weapon` lines such an element is drawn on the game model's own
frame (`object_frame`, kh2_effects_fit.h: its axes KH2's turned half a turn about z, a model unit KH2's metre as
`effect_units`'s) by the same placing as a bound one (`place_bound`), so it turns and moves with the model and plays
out where the model was; a model scaled more on one axis stretches it so (`stretched`). Inferred, not traced: the Days model sits at the character's feet (its two quads' box is
0.13-1.61 units above its origin) with the character's turn; not yet compared with KH2 on screen.

**The appearing.** `ba/ef/appe.p.z/mdl/ef_appe_0` and `ba/ef/mg.p.z/mdl/ef_appe_1` (each its one 24-frame animation of
that name; the same effect, `ef_appe_1` without the node `thorn2`) are both `M_EX920.a.us`'s (kh2_fifth) elements 0 and
35, the maintainer's choice, at sizes 1 and `2 1 2` (thick, not tall), 150 and 100 cm above the character's root (`root
own place 0 -150 0`, `-100`) and 4 steps in (`skip 4`). Element 0 (record 0: bone 0x4000, flag 3, 108 cm up, scale 1.52;
a 29-step one-shot) faces the camera with its back to it (`facing`, `turn 0 3.14 0`), so its white disc (model 0, page
0x3040, the one model of its block whose header leaves its back faces culled, docs/FORMATS.md) is not drawn, as in KH2
seen from behind; element 35 (record 35: bone 0x4001, flag 0xb; 9 steps) starts with it (`after 0`) twice, the second
mirrored on its x (`size -2 1 2`: a size under 0 mirrors that axis), upside down (`turn 0 0 3.14`), coloured 180842. A
`facing` element takes its line's `turn` (in its own axes, toward the camera), `place` (on KH2's world axes) and `root`
(`facing_place`), not its record's; on a `body` joint it is at the joint's place (`draw_on_body`). The warping character
is hidden while the effect starts, so the nearest root within 4 units was the leader's (seen in game with `body`, bound
once at the start): `own` takes only a character within half a unit across of the model's place, else the model's place.
The game starts it once at a fixed place (`Ov022_StartGroundEffect` copies the actor's `vecPos`), and looked for every
frame, `own` took the leader walking over that place and stayed on him: now its character is chosen once and kept
(`own_root`): the one standing there at its first look (Mission Mode's, drawn at its actor), else the first to come
there that was not drawn at that look (the warping one, hidden then), never one that was; its later elements take
their parent's.
`Ov022_BuildEffectSlots` loads `appe` as the second effect context of an actor with flag bit 16 (by its uses the story's
computer partner; inferred), which `Ov022_StartGroundEffect` plays once at its feet, sized 1.0/1.5/2.0 by model, when it
enters state 0x1c and when `Ov022_StepStuckRespawnState` puts it beside the leader. `mg` is loaded for the other actors
in Mission Mode only (`data_0204c240` bit 2), as slot 4 and the actor's sequence (`Ov022_RegisterSequence`);
`func_ov022_0209d3a0` draws it at the actor, turned half a turn, while +0x694 bit 4 is up, which `Ov022_PlayHitFeedback`
holds while flags2 bit 51 is (raised by `Ov022_SelectStunState` on the host when the link context's byte `+0xf + id` is
not negative) and drops 6.0 later, its animation done. What that byte means in play is not known. `skip <steps>` (a
line's option) runs that many steps undrawn at the effect's first frame (`fx::Clock::skip`, `fx::advance`), at its place
then: M_EX990's record 1, used here before, needed `skip 4` to show before the character had reappeared.

**Burning and shocked.** `ba/ef/s_burn.p.z/mdl/ef_burns` and `ba/ef/s_shock.p.z/mdl/electric` are the actor's charge
entries 0 and 1 (`Ov022_StartCharge`; the enemies' own in `Ov107_Region_Init`). `Ov022_StepChargeEntries` runs
entry 0 (`ef_burns`, 12 frames) while the actor's menu state is 7, and entry 1 while flags2 bit 49 or 50 is up:
`electric00` with bit 49 alone, `electric01` with bit 50, once (its end drops the charge's released bit 0). Burning is
`FIRE_3.mag`'s element 0 (kh2_fifth; Firaga's cast glow, KH2's on the weapon's tip 0x4003, flag 0x2a1, a 9-step
emitter repeating by its data) at size 1.5; `electric00` `THUNDER_3.mag`'s element 0 (the same kind, 30 steps) at
size 1.5, both `once` so they repeat until the game stops drawing them; `electric01` its element 4 (unbound, an
18-step one-shot) at size 1. Each on the pelvis of the character's KH2 model (`body <element> Bip01_Pelvis`); a
character without one (the enemies) has it where the game draws the model. Sizes and choices the maintainer's.

**Frozen.** `ba/ef/s_frost.p.z/mdl/ef_freezing` (its one 15-frame animation `ef_freezing`) is the actor's charge entry 2
(`Ov022_StartCharge`), which `Ov022_StepChargeEntries` animates while its menu state is 3 (frozen: inferred from its
use); the enemies' copy is loaded in `Ov107_Region_Init`. It plays `N_CM040_BTL.a.us`'s element 9 (record 9, effect
number 8; kh2_fifth), the maintainer's choice: a 45-step one-shot KH2 binds to the object (flag 1, bone 0x4000), drawn
on the model's frame at its record's place and size. Made to repeat (`loop`, implying `once`), it runs while the game
draws the model and closes with KH2's loop end when the game stops (`ryj::EFFECT::loop_end`).

**A critical hit.** `ba/ef/critical.p.z/mdl/ef_crit00` (its one 15-frame animation `ef_crit00`) is every actor's effect
slot 2 (`Ov022_BuildEffectSlots`); which hit plays it is not traced. It plays KINGDOM HEARTS's `xw_di_5000.wpn`'s `.dpx`
(part 0, at 0x80; `kh1fx/xw_di_5000.dpx`) element 2, the maintainer's choice: block 0's emitter 2, with no records
unbound, facing the camera at the model's place, at size 2 (`size 2`). Such an element is drawn by `draw_at`, which
takes no record's scale; a line's `size` is taken there (`take_line_size`, its axes' mean), as `facing`'s is: before, it
was not, so the effect kept its own size whatever the line said. Its shapes draw KH1's resident pictures (tbp 0x3760,
`kh1fx/texcommon/-5.dds`), greyed and tinted Days's yellow (`colour 80762d`: `c_03`'s and `c_04`'s hue, see "Matching
a Days effect's colour").

**A splash.** `ba/ef/sh.p.z/mdl/ef_shibuki` (its one 15-frame animation `ef_shibuki`) is the object
`Ov022_SetUpDustEffect` builds from `sh.p.z` for an actor whose flags hold bit 36 (beside its nine `ag.p.z` blocks);
which moment plays it is not traced. It plays KINGDOM HEARTS's room `pp00_02.bin`'s first `.dpx` (kh1_third; its entry
5, at 0x1bddd0; `kh1fx/pp00_02.dpx`) element 2, the maintainer's choice: block 1's emitter 0, with no records unbound,
at its own size, on KH2's world axes turned to the game model's +z (`world`, `along`, the model standing still): the
game turns its splash model by where the character crossed the water, and the splash turns with it (camera-facing it
kept one turn); 10 cm up (`place 0 -10 0`), as its ring lies flat at its origin and went partly through the ground: a crown of water and a flat ring spreading over the ground to
about 2.6 metres across, with two small sprays, all from its own pictures (tbp 0x3820-0x3940); gone by frame 30.

**A clay pot breaking.** `mo/mo#41/mdl/al_crash`, Agrabah's pot, is its own break effect: `Ov016_BreakableBreakStep`
plays its second 30-frame track `al_crash_02`, where the pot fades and six billboarded quads (`Plane01` ...) show dust
and shards. In a room that draws the pot as KH1's (docs/KH2_MAPS.md, "Agrabah's pots"; the settings' `prop`), KH1's own
break plays instead, with the pot's prop still drawn, fading (`keep`). KH1's `mo_al_pot` carries a `.dpx` of three
elements (al01.ard's object kind 9, part 3, at 0x113c00; `kh1fx/al01_pot.dpx`, the HD tool's `KH1_OBJECT_EFFECTS`).
Breaking it (`sub_1402C49F0`) starts element 0 at the middle of the pot (56 above its foot), neither turned nor sized,
and removes the pot at once: clay shards thrown about 4 metres with brown dust, 45 steps, all from the file's own two
pictures. Elements 1 and 2 are flashes; what starts them is not traced. The element is drawn on the world's axes
(`world`), raised and sized as the pot is (`place 0 -63 0`: 56 x 1.124; `size 1.25`, the mean of 1.313, 1.124 and
1.313), so the shards keep KH1's size against the pot. It runs 15 frames past the game's track, played out where it is.

**The pumpkin bombs.** `mo/mo#68` `pumpbom_red`, `#69` `pumpbom_ice` and their timer `#70` `count` (docs/KH2_MAPS.md,
"Halloween Town's pumpkin bombs"). `Ov015_ChestUpdate` holds a bomb at its one animation's frame 0; once hit or lit
the timer plays its 152 frames over it (the seconds 5 to 1, a stem burning down, its spark), then the bomb plays frames
2 to 52, its explosion: a flash 4.8 in radius at frames 4 to 6, fire of 2.4 to 3.6, smoke seen to 4.25 at frame 30 (the
ice one's mist to 4.5), gone by about 46. What it hits is further out than what Days shows: the radius
`Ov015_ChestPushNearbyPlayers` is given grows to 5.0 from frame 5 to 35. KH1's `mo_pumpbom` has its own `.dpx` (nm04.ard's object kind 11, part 3; `kh1fx/nm04_bomb.dpx`):

- Element 4, the explosion (`sub_1402C58F0`, at the body's middle, the object removed at once): ten layers, a
  flash 2.8 in radius, a cloud of 2.0, rocks, over in 32 steps. Played from frame 2, in place of the bomb (`keep before`), in
  two lines of one element: its cloud (layers 0 and 1) 2.75 times as large at 0.65 of its speed, the rest 1.75 times at
  0.75, each with its depth pull (`depth`: scaled without it, the ground hid more of it than KH1's). Whole at 1.75 the
  flash was Days's but the cloud stopped near 3, well inside the hit; now it is seen to 4.5 to 5.0 and ends with
  Days's. The ice one's is `colour 3070c0`.
- Element 3, the lit fuse (`sub_1402C5B90`; KH1's burns 300 60ths of a second, Days's 152 30ths): repeating while the
  timer is drawn, removed as it ends (`kill`), on the bomb's top. Of Days's timer the seconds stay (`keep_shapes no_1`).
  Both bombs share the timer's model, so the ice one's fuse is KH1's orange too.
- KH1 also pulses a lit bomb red, faster as its time runs out (the actor's colour): not done.
- The cutscenes' (docs/KH2_MAPS.md): `mi/ob/4A.z` `e_loc_bomb_F_297`, the thrown bomb's spark, attached to
  `bomb_dummy` at the end of Days's stem, plays element 3 on that node's frame, the node's scale divided out, lowered
  to KH1's pumpkin's top (KH1's has no stem). `mi/ob/54.z` `ef_bom`, the explosion, grows from 0.8 to 2.4 in 10 frames and is
  gone by 25: element 4's cloud x 1.4 and the rest x 0.85, at 1.45 of its speed. EV_S 162 blows Xigbar up with
  `ef_bom` in Wonderland, so its settings have `room kh1map/nm*` and that scene keeps Days's.

**Hexagons.** `ba/ef/hx.p.z/mdl/hexa` (its one 24-frame animation `hexa`: seven flat 0.6-unit quads in a hexagonal
cluster 1.42 units across, lying at its origin, each an 8x8 light-blue hexagon picture whose alpha its BMA0 fades in
and out; its material white, no vertex colours) is an actor's effect E, which `Ov022_BuildEffectSlots` loads when the
slot table's byte 0 is MODE_SPECIAL; which moment plays it is not traced. It plays KH2's room `map/al00.map`
(kh2_fifth; a BAR whose one PAX is its entry 11) element 5, the maintainer's choice: block 1's emitter 0, its record
unbound (flags 0, scale 1), a one-shot of about 20 steps: seven hexagons (its page 0x3080, each about 100 cm across, the
cluster 302 by 271 cm) over a faint plate, with texcommon's 0x2a00 sparks. The game's pool slots are drawn by
`Scene_DrawNode`, which turns a slot's node by its heading (`angleY`, slot +0x80, `Ov022_DispatchSpawnRecord`'s) and,
when not 0, a roll about its own z (`angleX`, +0x82; who sets it for these slots not traced): the roll stands the
hexagons on a wall. `along` turns an element by the model's +z alone, which a roll about z keeps level, so the wall's
tilt was lost; the line's `frame` draws it on the model's own frame as drawn (`object_frame`, as an element bound to
its object), the same axes as `along`'s on a floor. KH2's hexagons lie in the element's xy plane but tip 10-28 cm
out of it frame by frame; flattened on z (`size ... 0.01`) and turned a quarter about x (`turn -1.5708 0 0`; a turn
past it, -1.75, slanted them 10 degrees on floors and walls alike) they lie on the model's ground plane. Sized x 0.8
(`size 0.8 0.8 0.01`, the maintainer's; 0.47 would match Days's cluster, 142 cm against KH2's 302, a model unit KH2's
metre on this frame) and coloured as
Days's picture (`colour 475d80`: its alpha-weighted 142 186 255 times 128/255; the material's texture matrix, flag
0x1fc5, scales its 8x8 picture 2x, mirrored and repeated, over each 0.6-unit quad). A line's `place` is not scaled by
its `size` (`place_bound` scales a point on the element's axes, turns it, then places it), so the maintainer's `place
0 0 -80`, which put the cluster's centre (element (0, -65, 0)) at (0, 0, -14.9) at full size, became `place 0 0
-67` at 0.8. The game draws its hexagons smaller on floors than on walls (seen in game without KH2 models; not
traced: its slots' scale is 1 on each axis, `Ov022_SetupAnimationSlots`, and no other writer of it was found); KH2's
player draws the element alike under both frames (a floor's and a wall's: 142 cm, flat). The maintainer's choice is
one size: the line's `unscaled` divides the game's scale at the draw out (`game_base_scale`), `place` with it. A room's HD pages are
its map's, sky's and radar's too: `EFFECT_PAGES` in `tools/hd/kh2_models.py` names the PAX's (al00.map's `-114` to
`-116`, told by their shapes at 2x and what they show) and renumbers them from `-0`.

**A miss.** `ba/ef/mi_<lang>.p.z/mdl/ef_miss` (one pack a language, de, en, es, fr, it; its one 15-frame material
animation `ef_miss`, which the matcher reads as a texture pattern's) is placed by the game from `ba/ef/mi_&.p.z`
(`Ov002_ResetTitleWidget`, ov106); which moment plays it is not traced. It plays KH2's system PAX (`00effect.bar`)
id 18, the maintainer's choice: record 14 (its No 17: block 0's emitter 12; unbound, scale 1.396), facing the camera
at the model's place at its own size, 20 frames on four layers: 0 and 2 pictures, 1 and 3 screen distortions
(`pppSnoMdlDttNorm`, Page 1, ztest 0: models 18 and 17, flat discs 1600 cm across whose normals all point along
their z, 6 long, so each corner moves toward or away from the view and the screen behind swells and shrinks; layer
1 Mode 1). The screen it shows is the 3D drawn the frame before (docs/RENDERING.md, "KH2's effects"). The game's
own model, the word, is drawn as well (the line's `keep`, the maintainer's choice; `khdays_kh2_effects_begin`
returns 0 after drawing the effect). The text is one widget (`Ov002_StepPanelPointer` draws it with
`Scene_DrawNode` until `Sequence_UpdateTracks` says its tracks are done), started again while it still shows when
misses come close together (a combo), so the model is never undrawn between them: the effect starts again by its
material animation's frame going back (with no frame read, only a combo's first miss had it). mi_en's settings, the
others' taken from them (`SAME_SETTINGS`).

**A death.** `ba/ef/dead.p.z/mdl/ef_pcdie` (its one 27-frame animation `ef_pcdie`) is every actor's effect slot 3,
loaded under global bit 2 (`Ov022_BuildEffectSlots`); which moment plays it is not traced. Days's model is one
billboard (its root node's `BB`), centred on its origin: rings 2.35 units across at its start, 4.7 to 4.9 at their
widest by frame 24. It plays KH2's `N_EX610_BTL2.a.us` (kh2_fifth) element 5, the maintainer's choice: block 2's
emitter 0, its record bound to the object (bone 0x4000) with flag 5, so on KH2's world axes at the model's place,
57 cm up at scale 0.861. Unscaled it draws camera-facing flashes and a disc 110 to 124 cm across (one flash 222 cm
at step 4), sparks out to 232 cm and a ring flat on the world's axes 126 cm across, ending by about step 40. Its
line's `size 2.1` matches Days's rings at 100 cm a unit (both the core and the widest give 2.1), and `place 0 0 0`
centres it on the model's place, as Days's is on its origin, in place of the record's 57 cm.

**The wind.** `ba/ef/as.p.z/mdl/ef_air00` is the wind of an air slide (`Ov022_SetUpWindEffect`): one model, a
funnel of two rings (`ef_wind_B00` small, `ef_wind_B01` large, `Ov022_PlaceWindNode` putting the large one at the
effect's place), posed by each character's one-frame animation from `ba/ef/as.p2` (`ef_ro_air00` to `ef_go_air00`,
19 names; picked by the actor's container index). The game draws it at a point on the actor
(`Ov022_GetEffectAnchor`: a slot's place turned as the actor faces) turned about the world's y as the actor faces
(`Ov022_StepSpinEffect` turns it by -sin and -cos of the actor's angle less a half turn, which is the angle's own
turn; an earlier reading took it for facing back) and fades it over about 15 frames (`Ov022_TearDownNode`): the
model's x is the wind's width, its y the height, its z its length. Its colour is its texture's (eight purples,
41 0 255 to 214 189 255; the material white, no vertex colours). It plays KH2's `P_LK100.a.us` record 2 (Id 2, No 2:
block 1's emitter 1), the maintainer's choice, bound to the object (0x4000, flag 0xa41, no flag 4), so on the
model's frame and turned as the character, a half turn about its y (`turn 0 3.14159 0`: unturned, it ran the wrong
way in game), on the character's root (`root`, its `_R` node, not the anchor) 100 cm up (`place 0 -100 0`,
the maintainer's, after -50, -150 and 50 on its z; a line's `place` is not turned by its `turn`), in the texture's purple hue (`colour 483380`, see "Matching
a Days effect's colour"; its alpha-weighted 513e80 drew pale, its darkest, 150080, was tried). An air slide starts it (`Ov022_RotateAboutAxis` from `Ov022_SetAnimState`, animation
0x13: its state 1, full strength, the large ring fixed at the slide's start), and the game draws it only while that
state is not 0, about 15 frames: slides chained within them start it again while it is still drawn, and its pose is
one held frame, so the effect did not start again. What changes is its alpha, which the game sets on the whole model
each step from its strength (`NNS_G3dMdlSetMdlAlphaAll`, `Ov022_StepSpinEffect`): the settings' `alpha_restart`
starts the effect again when it rises (`model_alpha`: the first material's polygon attributes, bits 16-20). KH2's
element is a tube along its z, at its widest (steps 4-8) 205 cm across and 212 tall, running from -80 to 240 cm
along z by step 12, gone by step 16. Each character's line sizes it alike on every axis (`size <k>`), k 1.5 times
the smaller of the pose's width and height over the tube's at 100 cm a unit (the maintainer's 1.5, after seeing it at
1; all but Demyx's set by the width). `B_EX390.a.us` record 53 (its Id 53, No 35), sized to each pose by axis, came first.

**The Nobodies.** The Dusk (`Ms/42.p`, ov239) and the Samurai (`Ms/43.p`, ov240) start their effects by a kind-5
message (`func_ov107_020c0b90`, `Ov239_HandleMessage`) naming one of their items: their appearing (`Start_N_50`,
`Start_N_51`: sub-state 1, the framework's action 1, `Ov239_RecoverEntry`), their defeat (`END_N_50`, `END_N_51`:
sub-state 3, action 3, `Ov239_GuardBreakEntry`), their leaving (`Ms/NBShare.p` entry 1, `Return_N_50` with its
animations `Return_N_50` and `Return_N_51`: `Ov239_BeginPushAway` and its ov240 copy, when `func_ov107_020c73a0`'s
event 2 tells the enemy to go through its +0x1e0 hook), their hits (`NBShare.p` entry 0, `E01`: `Ov239_ContactSweep`,
at the target's side along the push) and the Samurai's lunge (`43.p` entry 2, `E02`, `Ov240_LungeTick`). The
maintainer's choices: KH2's `M_EX990.a.us` (kh2_first) record 0 for the Dusk's appearing, 2 for its defeat, 1 for the
leaving and 4 for the hits; `M_EX910.a.us` (kh2_fifth) record 0 for the Samurai's appearing and 2 for its defeat; each
placed as its record says (no `size` or `place`: records 0-2 bound to the object, the defeats and the leaving 107-116
cm up on the model's frame; the hit unbound, facing the camera at size 1). The lunge is left out (`E02 none`: KH2's
Samurai effect already holds it). The leaving, the Dusk's appearing and both defeats start a few of KH2's steps in
(`skip 4`, `1`, `4`: the first at a fifth of their brightest).

**The enemies' shared effects.** `Ms/SharedEffect.p2f`'s models are the enemy framework's attach slots
(`data_ov107_020cb9a4`, `Ov107_Actor_SetAttachSlot`: each enemy's constructor picks a variant and a size, which the
game draws them at): the appearing, `S_ST-DE_A_001`/`_A_002` (slot 0, when the enemy's action becomes 1), the
vanishing, `S_ST-DE_B_001`/`_B_002` (slot 4, message 8/4), the defeats, `S_END_A`'s four (slot 1, message 8/9 or 8/8
from `Ov107_AiState_OnDefeat`) and `S_END_C`'s two with `S_END_D` or `S_END_B` (slots 2 and 3, action 3), a heal,
`S_Recovery` (slot 7), and the drain and halving attacks landing on the player, `ef_attribute_01` and `_02` (slots 5
and 6, drawn at the player's sphere by `Ov107_RenderAtOwnerSphere`). The maintainer's choices: KH2's `M_EX010.a.us`
records 0 (the A animations) and 1 (B), `M_EX020.a.us` record 0 (`S_END_C_001`) and `M_EX420.a.us` record 0
(`S_END_C_002`), each placed as its record says and sized to Days's: the animation's widest or tallest over its
frames, its nodes' visibility applied (measured offline by posing the dumped glTF with the BCA and BVA tracks), over
KH2's from step 4 (M_EX010's 182 and 244 cm, M_EX020's 147, M_EX420's 272), at 100 cm a unit; `S_END_B` and
`S_END_D` left out (`none`); KH1's `xa_ex_2140.mdls` (kh1_fifth: a file of parts, its `.dpx` part 1 at 0x22400)
element 0 for `S_END_A` (its G animations grey: `colour 808080`, the effect's own brightness without its hue) and
elements 7 and 10 together for `S_Recovery` (10 recoloured to 7's green, `colour 33bb17`: 7's alpha-weighted vertex
colour over its grey); Re:COM's `EF4013.dpx` entry 12 (`ef_attribute_01`) and `EF2073.dpx` entry 0
(`ef_attribute_02`) at size 1. The KH1 and Re:COM ones have no records, so face the camera at the model's place;
`S_END_A` is on KH2's world axes there (`world`: Days's hearts are Y-axis billboards, and facing the camera their
rise tipped with its pitch).
Each starts at its first visible step (`skip`: the first at a fifth of its brightest, its draws' alpha times colour
in the effect dump; KH1's element 7 at step 5, 10 at step 1), and the KH2 ones stand where Days's do (`place`): the
middle of the KH2 effect's bounds over its life at the middle of the Days animation's, in height only (KH2's records
hold them 36-78 cm up; Days's models stand at the enemy's point). `S_END_A` is sized by its heart at 1.5 times, not
the whole model (whose sparkles made the hearts far too big): Days's heart (the END01 or END08 quad) grows to 0.40
units in `_001` and 1.35 in `_002`, KH1's (texcommon's 37e0 picture at u 0.5) is a quad of 51-59 cm, so sizes 1.02
and 3.43; `_001` is the ordinary enemies' (kind 1, the game drawing it 1.2 to 3 times: Bad Dog 1.2, Soldier 1.5,
Destroyer 3), `_002` the armors', blades' and lizards' (kind 2, 0.8 times). Both hearts start at the enemy's point
and rise, so no `place`: Days's by 4.3 and 7.6 units over 60 frames, KH1's by 3.4 metres times the size over 25 steps
(KH2's `M_EX010` record 2, used before, rose only about 150 cm from step 8). `S_ST-DE` is sized by its dark orb (the
ST_003b picture: 1.20, 6.03, 1.78 and 5.13 units at most) against KH2's disc and quad (180 cm in record 0, 206 in
record 1), both centred on the point. `S_END_C` stays cloud against cloud: Days's puffs are camera-facing sprites
the dumped model holds as points, their own size not measured.

**The boss Riku.** `Ms/54.p` is ov260's: `Ov260_Construct` loads twelve parts (`data_ov260_020d2a3c`: entries 36,
37, 41, 45-48, 50-54) that its kind-5 messages (`func_ov107_020c0b90`, its mode the part) place
(`Ov260_ActorMessageHandler`): modes 1 and 8 on his left hand turned as he faces (`Ov260_ModelNodeCallback`'s +0x3e4,
`Bip01_L_Hand`; 8 looped), 9 at the message's point turned as he faces, 0xb on his sword's `wA`, 0xd releasing one.
`B13E002_01` (37, mode 1) gathers his orb as `Ov260_ThrowTick` and `Ov260_LobTick` reach 0xaa0; the orb is a part of its
own (`Ov260_New_3`, `Ov260_SubPartBConstruct`: model 38 `B13E002_02` at 0.625, its items 39 and 40 on its own place by
`Ov260_PartMessageHandler`), released from his hand and flown by `Ov260_HomingShotTick`, which plays `B13E002_03` (mode
0) when it hits someone, meets a wall in its sweep or runs out after 5.0 (and `Ov260_SubPartBHitFilter` when it is
struck back) and `B13E002_04` (mode 1) when the ray of its step hits the room. `B13E009_01` (51, mode 8) loops in his
left hand from `Ov260_TickRecovery` until `Ov260_DashEntryTick` releases it and plays `B13E009_02` (52, mode 9) at the
dash's start; `B13E0010_02` (54, mode 0xb) is `Ov260_BlastTick`'s. His energy sword `B13E011` (55, the +0x38c part)
plays his pose while in his stance (+0x470, toggled by pose 0x1f) or powering up (pose 0xc), its node `EF_B13E01`
scaled up to 2 along and across in his attacks (animations 011 and 014-030), a flat glow 0.37 units behind the node to
1.27 ahead. The maintainer's choices: KH2's P_EH000.a.us (kh2_sixth) records 0 at `B13E002_01`'s frames 10 and 32 (Days's
gathering plays twice) and 1 at its frame 56 (Days's beam), 2 for the orb, 3 for its burst, 4 for it meeting the
room, 5 looped (`loop`) and turned a half turn for the charge (the guard in front of his hand) and 11 (Id 12) for
the dash; his lobbed orb (42, `B13E004_03`: his other part's model, `Ov260_SubPartAConstruct` at 0.5, lobbed from
his hand by `Ov260_LobTick` at 0x2a80 toward a spot near his target) as Re:COM's EF1620.EFF (`holy_burst.dpx`) entry
11 (repeating, facing the camera at its own size: 168 cm across, drawn at the orb's 0.5 about 84; Days's orb 0.64
units, at 0.5 about 32 cm); each on the Days model's own frame (`frame`), the bound records' offsets left out (`place 0 0 0`) and
each at its record's size; `B13E0010_02` left out (`none`); the sword as riku.bar's (kh2_fifth `limit/us/riku.bar`,
its BAR entry 2; its HD pages `US_riku_bar0`-`12` the PAX's in order, matched by size, `EFFECT_PAGE_NAMES`) Id 4
(record 4: block 1, emitter 1) along `EF_B13E01` where `weapon_model` puts it on the KH2 keyblade (`node`), at its
own size (Days's doubles in his stance and attacks; the maintainer's: not followed). Its blade (a core along its -y
from y -57.4 to -322 under its bright blade from +27) turned along the node's +z at 0.7 on every axis, the bright
blade's base at the keyblade's hilt (W_EX010_20's bone 2: the guard 2-18 cm along its -x, measured on the mesh; its
hand-side edge, the maintainer's mark); its start played (steps 0-9), steps 10-17 looped (its sparkles steady, 138 draws; its texture's
scroll running on), its end (from 17, faded by 29) never reached. It is drawn as the 3D list closes, on the node the
sword's draw placed that frame. The sword object is drawn by Gfx_ApplyBaseTransform (its place in the world in the
position matrix, the camera in the projection), which `draw_space` took for the view at first: what the sword left in
the world (its sparkles) turned with the camera. The keyblade stays (`game_visibility off`).

**The boss Riku's trails and hit.** His trail model (`B13_03K`, 34: `Ov260_Construct`'s +0x388 part, which
`Ov260_SetPose` drives in his combat poses and hides in the others) holds both his trails, each its own shape (shapes
`1_1` and `1_2`, materials `M_kiseki1` and `2`, pictures `EFF001`, dark blue, and `EFF002`, bright; bones 1-15 at
scale 1). `1_1`, his keyblade's, is W_EX010_20's trail (element 4) as the playable Riku's `ri_w14600`'s; `1_2`, with
his energy sword, W_EX010's (element 4) coloured 7eedff with `points -0.76 -10.57` (16 to 223 cm along bone 2),
each on his KH2 keyblade (`B13_02w`, Mission Mode's `A_B13_02w`). The length is Days's: at rest the trail's bones,
his sword object and his energy sword (`B13E011`) share one frame, the blade along z (the sword object from -0.82 at
its handle's end to 0.96 at its tip; KH2's from +22 to -104 cm along bone 2, 70.8 cm a unit, which puts `1_1`'s outer
edge, 0.857, at 96.7 cm where W_EX010_20's trail ends at 95.6), and `1_2` spans -0.283 to 2.641 at its newest bone
(the energy sword at rest -0.44 to 1.20: the trail is as long as the sword Days grows as he attacks, which the KH2
sword no longer does). Its colour: EFF002's alpha-weighted 0.40 0.85 1.0 against Roxas's Limit trail picture's
0.47 0.92 1.0, which W_EX010's trail draws at 94ffff (the maintainer's). His hit (`B13E001`, 36: part 0, mode 0,
`Ov260_AttackSweep`'s impact where a swing strikes, and his thrown orb's) is W_EX010_20's second hit, element 2.

**The boss Saix.** `Ms/53.p` is ov259's: `Ov259_Construct` loads thirteen parts (`data_ov259_020d2f2c`: entries 64-75
and 73 again) that its kind-5 messages place by their slot (`Ov259_OnMessage`): 0, 6, 10 and 11 at the message's point;
9 and 12 there scaled 3.0; 1-4 on his own place and turn (+0xa0; 1 and 4 also swap his shells on and off), 14 part 2 at
the point turned to the claymore's ground normal; 5 and 7 on the claymore's `tag00_1` (+0x410, `Ov259_HelperInit`:
the node of the claymore object's second model), 8 looped on his place; 16 and 17 scale his trail model (`K`, entry
32, +0x390, animated by entry 33's `K_000`) to 0 and 1 around his hit windows (`Ov259_HitWindowStep`). All from KH2's
`B_EX160.a.us` (kh2_fifth; its records' ids are their places) unless said: `K` its record 19 on his KH2 claymore
(`W00`, `W01`, `A_W00`, `A_W01`; bone 379, 165 cm, the points at 0.22 and 1.21 of it) -- of its trails (16-20, 23-25:
flag 0x10000, one emitter's layer each) the one that repeats (steps 3-5) until closed, as W_EX010's does; 16-18 and 20
are one-shots of 31-46 steps, 23-25 the same repeating emitter to 1.01. A trail model drawn at no size counts as
hidden (`trail_begin`: its position's determinant 0), as its shape is still sent. `016_hit00` (64, slot 0: the thrown
claymore striking, `Ov259_HelperFlightStep`) record 1, `016_hit01` (70, slot 6: the same in his moves 3-7) record 2,
`hit` (75, slot 11: his sweeps' hits) record 1, each facing the camera; `016_hatudo` (65, slot 1, `Ov259_LandingTick`:
going berserk) record 21 from Days's frame 50 on `Bip01_Spine1` (`body`, his kh2_98); `016_buki` (66, slot 2,
`Ov259_TickDive`) record 4 on the model's frame (`frame`) at `size 1.2`: Days's ground ring (`buki_01`) widens to 8.4
of its units while whole (8.55 fading), KH2's to 708 cm; `016_shogeki` (67, slot 3) record 3 on the model's frame at
`size 1.42`: Days's front (`syougeki_03`) runs along the model's +z (`object_frame` puts KH2's +z there) from 1.1 to
9.0 units by frame 20, KH2's along +z to 635 cm by step 16; `016_kaijo` (68, slot 4, `Ov259_DownEntry`: the berserk
ending) and `016_weapon` (71, slot 7, `Ov259_HelperReleaseEntry`, `Ov259_RecoilTick`) records 8 and 7 bound by their
records to bone 379 of his KH2 claymore (`weapon` lines); `016_electric` (72, slot 8, `Ov259_TickWindUp`) record 9 (it
repeats: on while Days draws it) on `Bip01_Head` (a `body <element>` element with no character near when it
starts is looked for again as it is drawn: his first was at his feet at the model's size, his body not found then); `warp` (73) the player's `ef_appe_0` (M_EX920's 0 and 35) at KH2's
size (`unscaled`, Days's 3.0 left out); `016_ref` (74, slot 10, `Ov259_OnHit`) the player's `ef_ref00` (00effect.bar's
7). Left to the game: `016_kiseki` (69, slot 5), a flat pale streak (picture `kiseki_01`) 4.7 units long and 0.74
wide along its node's -z, no animation, that `Ov259_HelperLatchEntry` puts on the claymore's `tag00_1` when his slam
lands (`Ov259_SlamTick` at 0xc38: `Ov259_ReleaseRig`, `Ov259_Helper_Grab`, the claymore's move 3, driven down while
latched); how long it stays (`Ov107_CreateNodeBodyTask` kind 1) is not traced.

**The rain in The World That Never Was.** Room 7 (`eh_02`, drawn as KH2's eh02) has a flat plane of splashes on its
street, `mi/wd/wd_eh#46` `eh_02rain` (y 0.08 and 0.15, x -42.19 to 21.45, z -80.97 to 72.02, drawn with the room), and
Days draws falling rain over the screen with `mo/mo#117` `eh_rain` (streaks in the camera's plane; not one of the room's
places, so where else it shows is not known). KH2's rain is an event's, `event/effect/eh_event_102.pax` (kh2_fifth):
records 0 and 18 are the same rain at the same place and size (block 0's emitters 0 and 1: drops falling 25 m with
splashes on their floor, 380 and 60 when full, in a field 7000 cm square in its own space, its record 0.531 0.438 0.55)
but for how fast it fills in, 18 by about step 130 and 0 by about 200. The maintainer's choice: record 18 in place of
the plane, on KH2's world axes (`world`), its floor on the plane (the record's -1098: 3 cm up), tiled over it in 2 x 4
tiles of 31.82 x 38.25 m (`size 0.4546 0.438 0.5464`, each tile's centre its `place`, KH2's x Days's -x), each started
full (`skip 150`); the screen rain is left out while it plays (`unless mi/wd/wd_eh#46/mdl/eh_02rain anywhere`) and drawn
as the game draws it elsewhere. The plane is `wd_eh`'s entry 46; entry 45 is empty and starts at the same sector, so
the port's names skip empty entries (it went unnamed before). Its eight tiles make 16,000 triangles a step: an
element on KH2's world axes whose last drawn box (its triangles taken back into its own space) is wholly off the
view runs undrawn (`fx::advance`, `Clock::cull`), drawn again every 15 steps to keep the box current.

**The light walls.** A scripted fight closes its gates with `lightwall`, one model in each world's archive
(`mi/wd/wd_al` entry 31, `wd_aw` 27, `wd_bb` 49, `wd_eh` 40, `wd_he` 16, `wd_nm` 22, `wd_pp` 15, `wd_tt` 46, `wd_tw`
6, `wd_zz` 7; its one animation `lightwall01`, a 30-frame loop) and an event's (`mi/ob/3C.z`: `lightwall00` its
start, 60 frames, `lightwall01` the loop, `lightwall02` its end). Days stretches it to an exit by the gate
descriptor's scale (`Ov002_BuildModelSlot`, docs/RUNTIME_MAP.md: Twilight Town's at 4.0 and 2.2), the model itself
always 7.82 of its units across, its loop rippling only its height (0.7 to 1.74 up, posed from its BCA). KH2's is
`F_HE010.a.us`'s record 1 (kh2_fifth; a repeating barrier 900 cm along its x, up to 582 cm up its -y, its record
placed and turned where KH2's room has it), drawn on the model's frame (`frame`) with its place and turn 0 and at
`size 0.869` (the wall's width at a model scale of 1), so the gate's scale stretches it as it does Days's. The event's
start adds record 0 once (`until 0`: its repeat closed at once), the loop runs on (`continues`), and its end closes it
(`ends`). KH2's is taller for its width than Days's (582 against 900 cm; Days's 1.74 against 7.82). The gate's scale is mostly
on x alone (`wd_eh` exit 16's 2, 1, 1; most of `wd_bb`'s 0.5, 1, 1; `wd_tt`'s even): `frame` keeps a model's stretch on
each axis (`place_bound`'s `stretched`, its size, the cube root of the frame's determinant, divided out), where a
uniform size drew exit 16's 1.26 times its width, 9.9 units across a 13-unit corridor, not 15.6. Raised 5 cm (`place 0
-5 0`: at 0 it sank into the ground) and coloured as Days's texture (`colour 804a80`: `light01`'s magenta, 255 148
255, times 128/255; its material and vertex colours white), the maintainer's choices, the event's alike.

**The thorn.** The thorn that bars a world's closed rooms is a texture of its own in each world's archive (`thorn`,
palette `thorn_pl`, 32 x 64: `mi/wd/wd_al` entry 30, `wd_aw` 26, `wd_bb` 48, `wd_eh` 39, `wd_he` 15, `wd_nm` 21,
`wd_pp` 14, `wd_tt` 45, `wd_tw` 5, `wd_zz` 6, the entry before each `lightwall`). Its replacement is KH2's own,
`B_EX170_LAST_LV99.a.us`'s `-10.dds` (kh2_fifth; 128 x 64, DXT5) turned a quarter clockwise to 64 x 128, which lies
as Days's does (its loop at the top, its zigzag down); `TEXTURES` writes it to all ten.

**The boss Riku's Re:COM effects.** The rest of his parts as Re:Chain of Memories' (the maintainer's choices, each
at the Days model's place at its own size unless said, on KH2's world axes, `world`: their turned models (pppMatrix,
0x57) are laid out in the world and their sprites face the camera themselves, so drawn facing the camera whole they
tilted as it did): his lobbed orb (a flat sprite, facing the camera; removed with Days's orb, `kill`: played out it
lingered where it struck) ending in the air
(`B13E004_05`, 44: `Ov260_HelperFlightTick`'s mode 1 when its sweep is blocked or it has flown 5.0, and
`Ov260_SubPartAHitFilter` when it is struck back) EF1620's entry 13; its landing (`B13E004_04`, 43: mode 0 when the
ray of its step meets the room, before `Ov260_ShockwaveTick`) EF1601.EFF's `impals.dpx` entry 6; from EF1500.EFF's
`ex_1580.dpx` his recoil's landing (`B13E003`, 41, `Ov260_TickRecoilFall`) effect 7, his burst (`B13E005`, 45,
`Ov260_BurstEntry`, `Ov260_SettleTick`) 29 from its fullest step (`skip 3`, as he vanishes when it is sent), his slam (`B13E006_01`, 46, `Ov260_SlamEntry`) 10, his turn (`B13E006_02`,
47, `Ov260_TickTurn`, Days's on `Bip01`) left out (`none`), his fall's landing (`B13E007_01`, 48, `Ov260_TickFall`) 7 and 8 together, his stomp's shards (`B13E007_02`, 49,
`Ov260_HelperInitTail`'s model) 8, his parts striking (`B13E008`, 50, `Ov260_AttackHitTest`, `Ov260_BeamTick`) 1, a
hit; and his powering up (`B13E0010_01`, 53, `Ov260_BlastEntry`, Days's on `Bip01`) EF1500's `transform.dpx` entry 0,
repeating, its loop closed at Days's frame 30 (`until 30`), then entry 2 at frame 34, both on `Bip01_Spine1`. The
effect numbers are its emitters counted in order through its blocks; `ex_1580.dpx`'s directory names some emitters
twice (entries 0 and 1 both block 0's emitter 0, the trail; 2 and 3 block 1's), so a line names its directory's
entry: 7 is entry 10, 8 entry 11, 10 entry 13, 12 entry 15, 29 entry 32, 1 entry 2 (in EF1601, EF1620 and
`transform.dpx` the two agree). EF1500.EFF holds seven `.dpx` (and its `.ese`): `RECOM_EFFECTS` names the two taken,
installed as `recomfx/EF1500_ex_1580.dpx` and `EF1500_transform.dpx` (`recom_dpx`).

**A prize's glow.** `ba/ef/re_h.p.z/mdl/ef_prize00` (its one animation `ef_prize00`) is element 5 of KH2's system PAX,
`00effect.bar` (kh2_first, beside `obj/`; its one entry `syst`, type 0x12; `YS::EFFECT::GetSystemPax`), the
maintainer's choice: KH2's starter of it was not found (no `GetSystemPax` caller passes id 5 near the call). Element 5
is unbound (flag 0, bone 0) and repeating (an 18-frame emitter), drawing sparkles about 150 cm across from
texcommon's page 0x2a00 (the file has no pictures of its own, and the remaster no HD folder for it). It is drawn at
the model's place facing the camera, as the hits are, and runs until the game stops drawing the model. The game
starts it whenever HP or casts come back (`Ov022_UpdateSubsystems`, while the actor's recovery flags are up), an
item's use too: while the item's KH2 effect plays at the same character (within 2 units), nothing is drawn
(`unless ba/ef/i.p.z/mdl/ef_item`). Once the game stops drawing the model, its sparkles play out on the character it
was drawn at (`follow`, below). The HD tool's
`EFFECTS` names it `../00effect.bar` (a path from `obj/`), copied to `kh2fx/00effect.bar`.

**Effects that follow their character.** With `follow`, an effect takes the character whose root (`_R`) stands within
half a unit across of the model's place while the game draws the model (`character_across`, chosen once), and once
the model is gone (Days's animation over, the effect closing and playing out) its world is moved each frame as that
character's root has moved (`follow_character`), as KH2's stay on the bone they are bound to; without it they play
out where the model last was. Not drawn, the character leaves it where it was. Used by the prize's glow, the items'
effects and Cure's (`ef_car_0`).

**A guard's reflect.** `ba/ef/re_g.p.z/mdl/ef_ref00` (its one animation `ef_ref00`) is the same system PAX's element 7
(its eighth record, id 11, on directory entry 6: a record names its entry by number): one of the reflect marks KH2's guard starts (`YS::PARTY::_OVR_exec_reflect` hands
`YS::ATTACK_WORK::draw_refmark` id 11 or 12 for a reflected attack, 13 in its other cases), placed at the guarding
attack's point a step toward the attack it turned, its own turn untouched. Unbound and played once (15 steps): rings
on texcommon's 0x2c60 and streaks on 0x2a00, drawn at the model's place facing the camera as the hits are.

**An item used.** `ba/ef/i.p.z/mdl/ef_item` plays its joint animation `ef_item` for every item and one of four
texture animations by the item's kind (docs/RUNTIME_MAP.md, "Items' effects in battle"); its settings name the
texture animations. KH2's `YS::ITEM_EFFECT::exec` starts the system PAX's element 0 once at the user (its item
collision, type 8, else its place; unbound), counts 30 of its 60 Hz frames down and then starts the item's own effect
(the item table's) on the one it serves, each party member for a party item: elements 1, 3 and 4, bound by place
alone (flag 5: bound, 4 keeping their own angle) to bone 0x4009, the bone with the item collision, at x 1.20-1.31.
Here: `ef_item_01` (the potions) 0 and then 1 after 15 steps, `ef_item_02` (the ethers and Limit Recharge) 0 and 3,
`ef_item_03` (the elixirs) 0 and 4; Panacea's `ef_item_04` the game's. Both are drawn at the game's place for the
effect (the user's, 0.875 units up; element 0 87.5 cm higher, `lift 0 87.5`: KH2 starts it at another collision,
the height the maintainer's), on KH2's world axes (`world`, `world_frame`: their rings lie flat and their
sparks rise in the world, as KH2's), a model unit KH2's metre. A party item's effect shows on the user alone, as
the game draws its own. An element bound by place to an object point (0x4000, 0x4001, 0x4002, 0x4009) on a model
with no `weapon` lines is drawn so too; one bound with its turn, on the model's frame (`object_frame`).

**Cure.** `ba/ma/cu.p.z/mdl/ef_car_0` is drawn for all three tiers, its animations in `ba/ma/c0_mo.p.z` (`ef_car_0`),
`c1_mo` (`ef_carl_0`) and `c2_mo` (`ef_carg_0`, `ef_carg_1`, Curaga's lingering heal; docs/RUNTIME_MAP.md, "Cure's
tiers"). KH2's own are `magic/CURE_1.mag` to `CURE_3.mag` (kh2_fifth; each a BAR whose PAX `cure` holds five
records, with a script entry of type 3 beside it; HD pages in `remastered/magic/CURE_<n>.mag/`). The maintainer's
elements: 3 of each tier's file (a one-shot emitter of 55-60 frames, bound by place alone, flag 5, to bone 0x4009,
the item collision's), Cura's element 4 with it (bound so too; CURE_1's left out, its particles growing large late),
and for `ef_carg_1` element 2 of CURE_3 and of CURE_2 (unbound, CURE_2's 79 cm up). The Days
model stands on the caster's feet (its box 0.3 units below the origin to 2.27 above, 4.8 across), so all are drawn
on KH2's world axes there (`world`), elements 3 and 4 87.5 cm up (`lift`), where the items' effects on that bone are
drawn: an assumption, KH2's collision height not read. Cura's element 4 goes on the caster's pelvis instead
(`body 4 Bip01_Pelvis kh2fx/CURE_2.mag`: the joint of the nearest character's KH2 model carrying that game node,
within 4 units of the model, `bind_to_body`; by place alone as its record's flag 4 binds it, at KH2's size; no
KH2 character near, placed as the model). The game draws
Cura's model at 0.4-1.0 by level (`mp.z` kind 13 word 5, `Ov022_CreateSlotKind0d`; Cure's at 1), and an effect
follows the model's scale, so Cura's is drawn `unscaled` (G3D's base scale at the draw divided out, `game_base_scale`):
KH2's size at every level (its elements looked too low before: their heights shrank with it). Curaga's keeps the game's scale, its ring sized to the heal. Element 2 is sized to Curaga's area: the game heals within twice
the model's lingering scale at every level, and the effect is drawn at the model's scale, so CURE_2's ring (287 cm
in radius in its own space, its record's scale 1.965: 5.64 model units) x 0.355 (`scale 2 0.355`) reaches 2; CURE_3's
by the same; CURE_2's lowered with its size (`lift 2 -51 kh2fx/CURE_2.mag`: 28 of its 79 cm left, 79 x 0.355).

**Roxas's Limit: the lasers.** `ba/ch/ro/li_e0.p.z/mdl/ef_ro_Limit` (its animations in `li_ea0`: `ef_ro_Limit_01`
the start, `_02` the loop, `_03` the end) plays `obj/B_EX390.a.us` (kh2_fifth), by the maintainer's choice: record
15 (directory entry 11) the laser's top and record 16 (entry 12) the beam, both started with `_01` (the beam `after
6`, as the top's circle and sign are in: at 0 it came ahead of the top, at 13 too late), run on through `_02` (`continues`) and closed by `_03` (`ends`: their own loop ends played out; both emitters
repeat). Each laser is its own model that the game moves round Roxas and then launches without turning it
(docs/RUNTIME_MAP.md, "Its Limit"), so both are on KH2's world axes at its place (`world`). Days's laser stands on
its model, its white circle 5.52 units up and its beam from there down to 1.03; the top's circle is at its origin
(its pieces face the camera, the Nobody sign above the circle), so both are placed 552 cm up. The beam lies along
KH2's -z (its tube from 10 to 1410 cm, its burst at 1500): turned a quarter about x it points down, and `size 1 1
0.3` (a size per axis: z the length) brings its burst to 450 cm below the circle. Its tube is drawn upright to the
camera about its own axis (`pppDrawMatrixWood`, the world's Y kept upright: after the turn the beam's own axis), so
from the side, the front and above it stands as a round tube 120 cm across, foreshortened from above (measured with
the dump at a camera 20 m off); kept at KH2's width, it is far stubbier than KH2's own (420 cm long, not 1400).

**Roxas's Limit: the burst.** `ba/ch/ro/li_e1.p.z/mdl/ef_ro_Limit2` (its one animation, 21 frames, in its own
pack) plays B_EX390's record 22 (directory entry 18, block 3 emitter 6; the maintainer's), which KH2 binds to the
object itself with its turn (bone 0x4000, flag 3), so on the model's frame. It ends on its own after about 35 steps;
at its own size about as wide as Days's burst (8.8 m against 10 units) but far taller (14 m against 4.6 units).

**The Limits' shared effect.** `ba/ef/l.p.z/mdl/ef_lim00`, every character's (docs/RUNTIME_MAP.md, "Its Limit": a
run's three sequences), plays, by the maintainer's choice, autoglide's sparkles for `ef_lim00_01` (P_EX330's element 0),
grey and coloured 94ffff, and B_EX390's record 84 (entry 60) for `ef_lim00_05`, both where the game draws the model,
on KH2's world axes (`world`). Their records bind them to a character's bones (P_EX330's to bone 0x54, B_EX390's to
Roxas's 120 with its turn); an element bound to a bone the game's model has no place for, with no `weapon` lines, is
placed as an unbound one (`choose_placement`), and record 84's 18.75 cm along its bone is left out (`place 0 0 0`).
Entry 60 is one flash, about 15 m across at its widest (step 5), gone by step 10. `_02` and `_03` play B_EX390's record
44 (entry 29, a repeating emitter with its own start and loop): started by `_02`, run on through `_03` (`continues`),
its 8.2 cm along its bone and its turn (90 degrees about z, for the chest bone) left out: with the turn its sparkles
rose sideways. `_04` (the run's main sequence, played over through the run) plays B_EX390's record 66 (entry 45,
a column rising 6.4 m from its origin, bound by its place to the object) with B_EX100.a.us's record 6 (kh2_fifth;
entry 6, a splash rising 0.5 m) at size 3, both on the character's root (`root`). The game draws the model at the
actor's effect anchor (`Ov022_GetEffectAnchor`: its place plus its slot point B, from its nodes, turned by its facing),
above the floor and by how much a character's own: the maintainer saw the splash at Roxas's waist.

**On a character's root.** A line's `root [<suffix>]` places its element (on KH2's world axes or the model's frame) at
the node ending `<suffix>` (unsaid `_R`, the root: `roxas_R` ...; or `_tg`) of the character drawn in the last frames
nearest the model (within 4 units), not at the model's place. Every Days character's model has a `<name>_R` first
node and a `<name>_tg` last one (weapons' `ro_w_tg_R` ... aside); the port keeps those models' nodes where each draw
places them (`khdays_kh2_effects_model_node` from models.cpp's NODEDESC hook: the position matrix into the world by
the camera, or FlushP's base), whatever model a mod draws for it. With `own`, only a character whose node is within
half a unit of the model's place across (x and z) counts; none, the model's place.

**Dual-wield Roxas's Limit.** `ba/ch/r2`'s three (ov049 and its copies ov068, ov087, ov104). `li_e0.p.z/mdl/ef_ro2_Limit1`
(its animations in `li_ea0`) is a column rising from the model's place, about 1.7 units across and 52 up:
`Ov049_StepEffectSlot` plays `_1`, then `_2` (the model at 0.6) or with the slot's +0x118 flag `_3` (at 1.0) over
and over, and `_4` as the owner leaves its Limit modes (0x2f, 0x30). It plays B_EX390's record 16, Roxas's Limit's
beam alone (the maintainer's), sized to the column's width on every axis (`size 1.4`: 168 cm against its 120) and
turned to point down from 21 m up (`place 0 -2100 0 turn 1.57 0 0`: the same span, its burst on the model's place;
pointing up from it, it stood upside down), started by `_1`, run on through `_2` or `_3` (`continues`) and closed by `_4`
(`ends`). `li_e1.p.z/mdl/ef_ro2_Limit2` (its two animations in `li_ea1`, two kinds of the sub-object the game opens,
`Ov049_CreateSubObject`, each a column on a point of the ground about Roxas, `Ov049_SpawnNextEffect`, that stays
there till its animation ends, `Ov049_TickThrowArcThenLand` despite its name; Days's column is 0.1-0.6 units across)
plays Re:COM's `EFFECT/2079/EF2079.EFF` (`holy.dpx`, `recomfx/EF2079.dpx`) element 0 for both
(about 50 steps; it reaches 5.7 m below its origin), `upright`: its laser model faces the camera
(`pppDrawMatrixFront`), made for Re:COM's fixed camera, and turned with Days's; a line's `upright` draws such models
as `pppDrawMatrixWood` does (`EffectInstance::set_upright`: their y the world's up, turned about it to the camera), and `li_e2.p.z/mdl/ef_ro2_Limit3` (the hits: the player's effect
slot 5, `Ov049_InitEffectSlots`) B_EX390's record 18, as Roxas's Limit's hits.

**Roxas's Limit: the hits.** `ba/ch/ro/li_e3.p.z/mdl/ef_ro_Limit3`, one of whose three animations the game plays at
random for each of the Limit's nine hits (docs/RUNTIME_MAP.md, "Its Limit"), plays B_EX390's record 18 (directory
entry 14, block 3 emitter 4; unbound) for all three (the maintainer's: its own randomness enough), at the hit's place
and size facing the camera as the keyblade's hits. It ends on its own after about 35 steps; at its widest 12.8 m
across for a moment (steps 3-10), then about 1.8 m (Days's bursts grow to 7-8 units).

**Thunder.** `ba/ma/th.p.z/mdl/ef_thd_0` is drawn for all three tiers, each playing its own pack's animations of
the same names (docs/RUNTIME_MAP.md, "Thunder's tiers"); the settings tell them apart by the animation's file,
`<file>/anm/<animation>` (`khdays_names_animation_path`, the playing animation's `path`; a line by the bare name
matches any pack). KH2's own are `magic/THUNDER_1.mag` to `THUNDER_3.mag` (kh2_fifth; BARs whose PAX `thun` holds
six records; HD pages in `remastered/magic/THUNDER_<n>.mag/`). The maintainer's elements: for each tier's cast
(`ef_thd_0`, which the game draws at a point before the caster) element 1 (bound by place alone, flag 7, to bone
0x4003, `get_bone_matrix`'s weapon 0 tip), and for each strike (`ef_thd_1`, Thundaga's `ef_thdg_2`: one model at
each) element 2 (unbound, 8.9 cm up). Bones 0x4003 and 0x4004 (the weapons' tips) stand for the model's place, as the other object points do.
All on KH2's world axes (`world`). Thundaga's strike models are drawn at 0.5-1.0 by level (`mp.z` kind 8 word 5)
and the effect follows, so its strike is twice its record's scale (`size 2.197`, the record's 1.0986): KH2's own size
at level 1, growing to twice that at level 5 (the maintainer's).

**Blizzard.** `ba/ma/bl.p.z/mdl/ef_brzd_0` is drawn for all three tiers, its animations in `b0_mo` (`ef_brzd_0`-`2`),
`b1_mo` (`ef_brzr_0`-`3`) and `b2_mo` (`ef_brzg_0`-`2`); KH2's own are `magic/BLIZZARD_1.mag` to `BLIZZARD_3.mag`
(kh2_fifth; PAX `bliz`, eight records). Elements 0 and 1 are bound with their turn to bone 0x4003 (the weapon's
tip), so drawn on the model's own frame; the others are unbound, on KH2's world axes (`world`). Blizzaga's model
plays `ef_brzg_0`, then its loop `ef_brzg_1` (bound as the first ends, `func_ov022_0208cbf8`), then the burst
`ef_brzg_2` (bound when the run ends, `Ov022_OnEndMessage`; docs/RUNTIME_MAP.md, "Blizzard's tiers"): KH2's
repeating element 0 starts with `ef_brzg_0` and runs on through the loop (`ef_brzg_1 continues ef_brzg_0`), closing
when the burst starts. The maintainer's elements and options: Blizzara's loop and Blizzaga's element 0 twice at one
place (`times 2`, Blizzaga's) at sizes 3 and 1 (`size`: the scale itself; the record's is 1.468), Blizzara's with its
element 3 once at its start; Blizzaga's cast BLIZZARD_3's element 1 with its loop, its burst `N_CM040_BTL.a.us`'s
element 25 (record 25, id 25, on directory entry 23; kh2_fifth) at size 3 facing the camera (`facing`: drawn as the
hits are, `draw_at`, its size carried in, `face_camera`), with BLIZZARD_3's elements 3 and 4 from
the game's frame 9 (`at 9`). The game draws a landed Blizzara (`ef_brzr_3`, bound by `Ov022_StepBoundPart` when the
shot lands) at its record's word 7, 1.5-3.5 by level, and Blizzaga's burst (`Ov022_OnEndMessage`) at its word 7,
0.8-2.0; the effects follow that, but BLIZZARD_2's element 3 is drawn at KH2's size (the line's `unscaled`: the game's
scale at the start divided out). The projectiles' sizes (Blizzard's 0.5, Blizzara's 1.5) are the maintainer's, the
game's scale for their parts (1.0) on top. The projectiles
(`ef_brzd_1` with BLIZZARD_2's element 2, `ef_brzr_1` with BLIZZARD_1's; each its own model, its hit bound in its
place by `func_ov022_0208b6c0`) are removed when they hit (`kill`, as `ryj::EFFECT::kill`; which ending KH2's magic
script picks, `trap_effect_loop_end`, `_loop_end_kill`, `_kill` or `_fadeout`, was not read), and Blizzard's is
turned the way it flies (`along`: KH2's +z toward the model's move from its last place, turning at most the line's
degrees a second, 360 unsaid (`turned_toward`, `heading_frame`); before it moves the model's own +z, its first
move's way at once (the model's +z is not a projectile's flight; Blizzard's at 2700, `along 2700`, the maintainer's:
a half turn in 2 of the game's 2/60 s frames (4 was tried); 360 turned far too slowly);
`YS::trap_effect_set_dir` turns an effect so, `trap_effect_dir` reading +z by its angle). The casts' element 1 is
drawn unturned (`turn 0 0 0`): KH2 turns it a quarter about y on the keyblade's tip, whose x runs along the blade, so
its +z goes the spell's way; on the model's frame standing in for the blade that turn would aim it sideways, while
unturned its +z is the model's, the way the caster faces (the cast aims at the facing,
`Ov022_EnterReactionAlongFacing`; that the model is turned to it is assumed).

**Aero.** `ba/ma/ae.p.z/mdl/ef_earo_0` is drawn for all three tiers, its animations in `a0_mo` (`ef_earo_0`-`2`),
`a1_mo` (`ef_earl_0`-`2`) and `a2_mo` (`ef_earg_0`, left the game's); KH2's own are records of `B_EX130.a.us`'s PAX
`b_ex` (kh2_fifth; 143 records on 55 directory entries, so the port's elements, in record order, are the records:
137 on entry 50, 138 on 51, 139 on 27). The cast (animation 0) plays on the spell's own model, the shield (animation
1) on its part's, and a hit binds animation 2 on the part's model (docs/RUNTIME_MAP.md, "Aero's tiers"). The cast's
element 137 is bound to the object (0x4000) with its turn, its record placed for B_EX130 (2.4 m down, 1.4 m back): put
at the model's place (`place 0 0 0`). The shield's element 138 repeats, unbound, laid out along its +z (its wind tube
from -30 to 287 cm, its rings about 0.9-1.3 m round z), the way KH2 aims a shot (`YS::trap_effect_set_dir`): Aero's
turned the way the part flies (`along`) and half round (`turn 0 3.14 0`: KH2's +z ahead looked backwards), Aerora's on KH2's world axes turned a quarter about x (the maintainer's), at
the maintainer's sizes 0.6 and 0.5 (the record's 1.27; matching its 1.33 m width to the game's rings below drew it
far too large in game, so that comparison is not how the two relate on screen). Both hits start element 139 as the part's model takes
animation 2, the shield's loop closing: its looping layers (lives of 2-6 frames, looped at 0-1) then end within a few
frames, as KH2's do (`pppLoopEnd` sets the manager's +0x85; `pppRunPartDraw` stops looping and frees an object past
its life, as the port's player). The game draws all of them at scale 1.0; the game's shield's wind rings reach 1.74 units
round the model's up in Aero's `ef_earo_1`, 1.42 in Aerora's. Aeroga (`ef_earg_0`, 45 frames) plays Re:Chain of
Memories' `EFFECT/2060/EF2060.EFF` (its `airo_all.dpx`, installed as `recomfx/EF2060.dpx` with its HD pages; no
records, so each element one directory entry, unbound, at scale 1): its elements 4 and 9 at once and element 1 from
the game's frame 16 at size 3 (the maintainer's), drawn at the game's scale for Aeroga's model (0.8-1.0 by level),
at the model's place, the caster's feet (Days aims Aeroga there). Re:COM's effects are laid out as KH2's, y down (the
maintainer checked these in KH2 at a player's 0, 0, 0); elements 4 and 9 stand 90 cm up by their emitters' own place
(docs/FORMATS.md, "An emitter's header"), which the port reads since. Aero's and Aerora's six lines are greyed and
tinted with the hue the Days animation each replaces draws (the maintainer's; Aeroga keeps Re:COM's colours; see
"Matching a Days effect's colour"), its textures weighted over its frames by its BVA0 visibility, its BMA0 alpha
(the diffuse stays white) and each part's size: the cast 0x30807b (`Fire_m`, `sml_wind`), the shields 0x49807a
(`op`), Aero's hit 0x36807a (`op`, `sml_wind`), Aerora's 0x3e8079 (`op`, `earodot`, `earocoa`). The shapes' materials
and nodes come from the model's render commands (SBC: NODE, MAT, SHP), its materials' textures from its texture
dictionary. The plain alpha-weighted colours (0x587f7c to 0x62807c) drew near white.

Fire, Fira and Firaga (`ba/ma/fi.p.z`'s one model `ef_fire_0`; its animations in `f0_mo`, `f1_mo` and `f2_mo`, 15
frames each: 0 the cast, 1 the shot, 2 the hit, as Aero's) play Re:COM's `EFFECT/2000/EF2000.EFF` (its
`fire_all.dpx`, `recomfx/EF2000.dpx`, the file's `pax`), on KH2's world axes, by the maintainer's choice: the casts
elements 9, 10 and 11, the shots 1, 2 and 3, the hits 6, 7 and 8. Fire's and Fira's casts lie as the game's cast
model does (a ring across its +z, the flame along +z), so they take the model's +z (`along`, the model standing
still); Firaga's is turned a quarter about x (the maintainer's). The shot animations loop every 15 frames, so the
shots are started once for the flight and removed when they hit (`kill`). Fire's element repeats by its data (its
emitter's repeat flag, its 60-step layers looping 0-60, a 7-step flash not; `once`: not started again at the
animation's loop). Fira's and Firaga's elements have neither flag nor loops (their 60-step layers end, the emitter
at 75), so `loop` makes them repeat the same way. Firaga's (`mp.z` kind 2; `Ov022_CreateSlotKind02`) cast is drawn
at word 6 (0.8-1.0 by level), its shot at word 5 (0.75-1.25) and its hit at word 7 (0.75-2.0, the tail's +0x20, as
Aero's; assumed, `func_ov022_0208b6c0` not read for Fire), and the effects follow: each is sized by 1 over its level
1's (1.25, 1.333, 1.333), KH2's own size at level 1 and larger by level (the maintainer's).

Stop, Stopra and Stopga (`ba/ma/st.p.z`'s one model `ef_stop_0`; its animations `ef_stop_0`, `ef_stpr_0` and
`ef_stpg_0` in `s0_mo`, `s1_mo` and `s2_mo`, 30 frames each) play Re:COM's `EFFECT/2050/EF2050.EFF` (its
`stop_all.dpx`, `recomfx/EF2050.dpx`) on KH2's world axes at the model's place, by the maintainer's choice: elements
0, 1 and 2, one a level, each 45 of KH2's steps long and ending on its own.

A line's `once` starts its element once for the animation, running on through the animation's loops as a
repeating emitter does. `loop [<from> <to>]` (KH2's steps; `loop_emitter`) makes the element's emitter repeat and
its layers loop, and implies `once`: each layer with a life of its own (not never) of at least `<to>` and no loop
of its own plays 0 to `<to>` once, then `<from>` to `<to>` over and over (the player runs it from 0 to `<from>` at
each loop, as KH2's loops); when its animation ends it stops looping and plays on to its life's end (unless
`kill`). Shorter layers (a start's flash) play once. Layers that never end play on, but without their keys from
`<to>` on: those are the ending the data plays as the effect would end (Fira's and Firaga's trails thrown 50 up,
Firaga's also 50 aside, at step 60), which looping would otherwise show mid-flight. `loop` alone loops the
longest-lived layers over their whole life (0 to it). A `loop` that would loop no layer is logged and the element
played as it is. The model draws' UV scrolls run on through such a loop (`EffectLayer::keep_scroll`: pppDrawMdlTs3's
and pppDrawMdlLoop's scroll slots kept through the reset; the boss Riku's sword's texture otherwise started over
each loop); KH2's own loops reset them, as its player does.

An element drawn at a model's place on its frame or on KH2's world axes is placed in the world, under the game's
camera (`draw_framed`): what it leaves in its world (a tail's places, kept by the record's world flag; particles)
stays put when the camera moves. Elements facing the camera (`draw_at`) are still laid out in the view.

**Autoglide.** `ba/ef/ag.p.z/mdl/ef_autoglide` (its one animation `ef_autoglide`) is P_EX330's element 0 (kh2_sixth;
record 0, bone 84 of P_EX330, flag 0x285: bound by its place alone, a repeating 15-frame emitter). The game draws nine
copies of its model scattered about the glider, each placed again as its animation loops (docs/RUNTIME_MAP.md,
"Autoglide's sparkles"); `body Bip01_Pelvis` makes them one effect per character: the copies drawn near a body
(within 4 units of the joint) share it, keyed by that body, drawn once a frame as the 3D list closes, on the joint of
the body's mod model carrying the game node `Bip01_Pelvis` (every KH2 body's settings pair it with KH2's bone 2, the
pelvis), as `ryj::PAX::MANAGER::bind` binds the record: with flag 4 by the bone's place alone on KH2's world axes
(`bone_place_frame`), else on its whole frame. It runs while any copy is drawn and closes (KH2's `loop_end`) when
none is, played out on the pelvis. A character with no mod model near the copies keeps the game's sparkles; the
first glide's first frame does too (the node is watched from the first ask, `khdays_models_body_node`).

**An element bound to the weapon.** With `weapon <model>` lines, an element whose record binds it to a bone (flag 1)
is drawn on that bone of the mod's model drawn for one of them, placed as `ryj::PAX::MANAGER::bind` places it every
frame (no flag 2): the bone's matrix after the element's own turn (`kn::FMatrix::rotateXYZ`, x then y then z) and
translate, its axes made unit and sized by the record's scale, in KH2's centimetres (the weapon's scale: its bone's
frame's volume's cube root, a turn not changing it; taken when the effect lands on the weapon, and a trail's at its
first ticks, then held -- a trail's history keeps KH2's world centimetres as `pppRyjDrawDrawShipolyBone_0` does, and
another unit later would move every sample about the world's origin: the trail flew off in a backflip, where the
weapon's frame is scaled between the hand's and the game's, `attached_frame`); its view
KH2's (the game's turned half a turn about x) and in centimetres too, the step down to the game's units in the
projection (`weapon_camera`, kh2_effects_fit.h): what an effect lays out in its view -- a sprite facing the screen,
its particles' sizes, a depth's shift -- keeps KH2's size (with the step in the view they came out in the game's
units, a 70 cm sprite 70 of them across). The keyblade
appearing, `ba/ch/ro/w_d00.p.z/mdl/ef_kba00` playing `ef_kba00`, is `W_EX010`'s element 0: bound to bone 2, turned
a quarter about z, flags 0x441. It is drawn as each 3D list closes, once the list's draws are in (the weapon may be
drawn after the effect); taken while the `weapon` model's mod model was drawn lately or a mod has one. The game starts
`ef_kba00` before it draws the keyblade (seen: 3 frames), while KH2's is bound to the weapon from its start: so it
waits, neither ticked nor drawn, up to 15 of the game's frames for the weapon and starts when it is first drawn; with
no such weapon by then (another keyblade) the game's own effect is drawn for the rest of that animation. With
flag 0x400 KH2 deletes it when its weapon is gone (`MANAGER::bind_effect_off`): so here, the moment the weapon is
unseen for two frames. With it KH2's `YS::WEAPON::appear` turns the weapon white (but for object 114): `set_fog(255,
255, 255, 0, 0)` then `(.., 1, 16)`, the object fog's share from 0 to 1 over 16 of its frames (`YS::FADE`); the VU1
model's fog is that share x 255 at every vertex (`kn::DrawParam::setPacket`, object fog: gradient 0, intercept
`fog[3]`), the GS's fog mixing each pixel as (F x its colour + (255 - F) x white) >> 8. Here the element of id 0
first on its weapon starts it (`khdays_models_flash`): the mod weapon's polygons carry it (gfx/g3d.h
`KHDAYS_G3D_MOD_FLASH`, F and the colour in their `pltt`) and `polygon_color` (shaders/g3d_polygon.hlsli, both 3D
renderers) mixes them so.

**A weapon's swing trail.** A trail model's settings say `trail <element>` and one or more `weapon <model>`
(`ba/ch/ro/w_.p2#40/mdl/ro_w00_trace`: `trail 4`, `weapon ba/ch/ro/w_.p2#0/mdl/ro_w00600`). KH2 starts its trail
from the weapon (`YS::WEAPON::locus`): the element of id 10 bound to the weapon while the weapon shows and its
motion's attribute 0x800 is on, closed (`ryj::EFFECT::loop_end`) when it goes off and played out still bound; each
frame the game gives it two points on the weapon's bones (`ryj::PAX::MANAGER::get_obj_data`: the element record's
BonePos, docs/FORMATS.md "KH2's effects"), which `pppRyjDrawShipolyBone` bends its ribbon along. `W_EX010`'s is
element 4 (id 10), both points on bone 2, 0.65 and 3.7 of its 21.1 cm along its -x: the blade from 13.7 to 78 cm.
The port (`kh2_effects.cpp`) does not read KH2's attribute: while a mod's model is drawn for one of the `weapon`
models (seen within the last two frames: the trail and the weapon are drawn in either order), the game's trail
model is left out and KH2's runs while the game's would show -- a shape of it sent, which the game skips while its
node is hidden or its material clear (`NNSi_G3dFuncSbc_MAT`: alpha 0 skips the shapes), so it is off through the
game's clear start and from its fade on. Each 3D list's close runs it: the points are the mod weapon's joints
`kh2_<bone>` (`khdays_models_joint_point`, models.cpp: the joint's rest frame through the draw's skin, into the
world), given at each KH2 step between the last frame's and this one's (30 a second: one a frame at Days's 30;
more interpolated between the frames' poses, an approximation), in the world in KH2's centimetres (the weapon's scale), drawn through
the weapon draw's space and projection. Without a mod's weapon for it the game's trail is drawn, and a trail model
without settings is never touched.

**A trail on any weapon, with things on it.** A trail model's settings may also say `weapon game`: when no mod's
model is drawn for its other `weapon` lines, the trail runs on the game's own weapon (a Days keyblade, or a mod's,
KH2's or not): its two points are the weapon model's blade as the game draws it, from the model's place (where it is
held) to the far end of its box (NNSG3dResMdlInfo's) along the box's longest axis (the Kingdom Key's ro_w00600: its z,
-0.61 to 0.83 units, so 0.83). A weapon's model is a model of a weapons' pack (`<file>/w_.p2#<entry>`, by its name)
but its trails (`_trace`) and hits (`_hit`): their nodes are named every way (`ro_w_00`, `ro_w00`, `ro_w13600_a`);
the port keeps each as it is drawn (`khdays_kh2_effects_trace_draw`), and a mod's weapon of any kind is drawn where
the game's is. Whose it is: the Limits' trail models are drawn at
their actor's own place (`Ov030_DrawNodeAtOwner`: actor +0x904, its facing; animated with the Limit,
`Ov030_UpdateNodeActiveByMode`), so the trail's actor is the character whose root (`<name>_R`) is drawn there (within
0.5 units) and its weapon the one drawn nearest that character's weapon node (`ro_w_tg_R`, `xo_h_R` ...: `_w_tg`
in it or `_h_R`), within 1 unit and nearer it than any other character's: Roxas's and Xion's Limits at once each on
its own. The game's weapon is drawn on its holder's node as the game saved it, which the port moves onto a KH2 body's
own weapon bone at the end of the body's draw (`khdays_models_joint_saved`), so not exactly where the game's node
was when its draw placed it. Two earlier tries failed: the trail model's
vertices (taken for the blade) and the weapon nearest its nodes (another character's).
`with <element> [<pax>] [colour <rrggbb>]`
lines start elements with the trail, closed with it (KH2's loop end), each coloured by its own `colour` (else the
file's). They are placed by
their records on KH2's weapon points (`YS::OBJ::get_bone_matrix`, PS3 0x45e240: 0x4005/6 weapon 0's/1's frame, the
bone of its collision of type 15 (`get_top_matrix`); 0x4003/4 that frame moved along its x by that collision's
`Xofs`, the tip; 0x4007/8 half way): on a KH2 keyblade the settings' `top <joint> <cm>` (the Kingdom Key's
`top kh2_2 -78`, W_EX010's type-15 collision on bone 2), on the game's weapon the blade (the frame at its base, KH2's
-x toward the tip, y the view's up across it). Other bones bind as a weapon's effects do. A closed trail and its
`with` elements play out on the weapon while it is still drawn (`Ending`): a mod's keyblade found by its name as
before, the game's weapon found again each frame from the actor that held it (`held_blade`), since its trail model
is no longer drawn to say where. A trail or a `with` element not placed in a frame (its weapon gone) keeps its world
and takes the camera of the frame (`follow_camera`), so what it left behind stays in the world.

**Colouring an effect.** `colour <rrggbb>` (a settings file's line: all its effects and its trail; or a line's
option: that element) draws it grey, then times the colour as KH2's `ryj::EFFECT::set_color` (PS3 0x2b2588) takes
it: each byte / 128, so 0x80 leaves a channel and 0xff nearly doubles it. Grey is KH2's (0.30 r + 0.59 g + 0.11 b,
`dpd_set_monochrome_rsd_data` 0x2ac1d0, `PAX::MANAGER::set_obj_color`): its pages are grey copies (`grey_texels`) and
its vertex colours grey times the colour (`colour_vertex`); the renderer multiplies them and clips at 1 as the GS
does (`effect_color`), so what overlaps in an additive effect goes white as in KH2. KH2 multiplies only the colours
of its colour commands (`pppColor`'s, through `pppMngSt::parCol`; the port's `EffectInstance::set_colour`); here every
part is grey and coloured.
With a colour over 0x80 a channel, an effect's bright parts clip where its dim ones do not, so a soft layer round a
bright one shows more than in the original (P_EX100_KH1F's entry 24: its halo, 0.41 grey, against its 0.87 core).
`opacity <k>` (a line's option) and `trail <element> opacity <k>` multiply the alpha by k (0 to 1): an additive
effect's light, a blended one's cover.

**Matching a Days effect's colour.** Take the hue of the Days textures' tinted texels, not their mean: each texel
weighted by its alpha times its saturation ((max - min) / max), the result scaled so its top channel is 0x80. A
texture's plain alpha-weighted mean is pulled near white by its white core (Days's Aero and trail textures are
14-89% near-white texels), and a near-white colour on a grey KH2 effect whose additive layers overlap clips to
white everywhere. A saturated tint keeps the rims coloured while the overlapping cores still clip to near white,
as Days's own white-cored textures draw.

**Roxas's Limit: the trail.** `ba/ch/ro/li_e2.p.z/mdl/ro_tra_L` (the Limit's trace model, its animation
`ro_tra_L001`) is W_EX010's trail (element 4) with P_EX100_KH1F.a.us's records 31 and 32 (kh2_sixth; pax ids 35 and
36: a record's id is its +2, apart from its place in the list; entries 24 and 25, KH2's 0x4005 and 0x4003 glows) on
the weapon, each tinted with the hue of the Days part it replaces (the maintainer's): the trail (`weapon game colour
237180`) as `tra_L00`, the ribbon, the glows (`with ... colour 477580`) as `tra_L01`, the blade's glow (see "Matching
a Days effect's colour"). 0x94ffff on all of it (its blue and green near double) drew them too bright in game;
0x32d8ff clipped the glow's core but not its halo, which showed as an outline; each texture's plain alpha-weighted
colour (0x3c7580, 0x697c80) drew them near white. On the KH2 Kingdom Key when a mod draws it (`top kh2_2 -78`),
on the weapon of its actor (`weapon game`, every weapon alike). Xion's `ba/ch/xo/li_e0.p.z/mdl/xo_tra_L` is
the same, colours included: her `tra_L00` and `tra_L01` are Roxas's byte for byte.

## Not yet

- 4-bit textures (PSMT4) and other formats: reported and drawn white.
- Region clamp is drawn as repeat (the renderer repeats mods' textures).
- Normals and the chained shadow model are not read; of entry 0x17 only the feet
  (types 10 and 11).
