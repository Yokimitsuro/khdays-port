# Enhanced character shadows

Settings → Enhancements → **Enhanced character shadows** enables animated,
soft overhead silhouettes. It defaults to off and is saved as
`character_shadows = on` in `[enhancements]`. Changes apply on resuming play.
There is no scene light or directional lighting calculation.

The current character/object pose is used, including the geometry and textures
emitted by the existing mod model renderer. There is no second model loader,
animation player, or sub-shadow model requirement. Linked weapon models and the
player's separately submitted equipped weapons are included. Independently
drawn effects are not casters.

## Integration

The hooks in `port/tools/prepare.py` associate `Scene_DrawNode` model draws
with the original shadow calls in `Render_DrawViewLists`, `Entity_Tick`, and
`Ov022_DropGroundMark`. The original calls still execute and retain the game's
visibility decisions, color, alpha, height fade, and volume height range.
Neither the decompilation nor generated adapted sources are edited.

NPC models can instead contain flat shadow geometry using the `ef_htd` texture.
The shared enemy framework draws a separate `kage` object using texture
`kage00`. Port hooks associate that object with its actor's model-node tree at
creation and remove the association at destruction. Material draw scopes
identify these native shadows without treating them as part of the caster.
Recognition follows the native texture-to-material pairing dictionary, since
native material names differ from texture names (the graphics dump's glTF
material names use texture names). The game's visibility decisions remain
authoritative: an actor with no visible native shadow does not acquire one
through this enhancement.

For these flat shadows, the receiver height band surrounds the original plane,
with a margin derived from its width. A flat shadow with no receiver in its band
is moved down to the highest receiver under the caster's footprint within 4
units (`floor_below`): ov107 puts its `kage` at the actor's own height, not the
floor's, when `Ov107_AiState_ResolveContacts`' floor ray misses or hits a surface
with a type byte, so an airborne enemy (the boss Saix's leaps and dives) kept the
circle where the floor lay further below (inferred from the code, not traced in
the game). Each caster's outcome in the last list that made one is kept
(`khdays_shadow_outcome`: replaced, or why the circle stayed: none of its own
polygons, no flat shadow captured, no band, nothing received it, no room; the
band, its own polygons' heights and the polygons under it by why they did not
receive); the boss Saix's (`upright`) goes to the session log when it changes.
That log found the boss Saix's fallback: `Gfx_ApplyBaseTransform` (0x0201574c, Obj_RenderModel's draws) sends
NNS_G3dGlb's projection and camera without a flush, so after any other camera's flush in a frame the captures were
rebuilt in that camera's space (his polygons at y 80-160, the floor under him "steep"); `prepare.py` hooks it into
`khdays_g3d_frame_camera` as the flushes are.
The silhouette uses the original
material's central texture color and alpha, including texture replacements.
The original flat geometry is suppressed only after a replacement receiver
and mask have been generated successfully. When a model mod replaces the NPC,
the native shadow draw is retained for this decision; an imported legacy
shadow plane is excluded once that native draw has been captured.

A caster the game gives no shadow can have one of the port's own: between `khdays_shadow_own_begin(owner)` and
`khdays_shadow_own_end` the polygons sent are that owner's, whatever caster is drawing, and the owner has a shadow
with no volume of the game's. It is drawn only on a KH2 map's draw entries (KH2's shadow, black, as `add_receivers`
draws it there), its band its own polygons'. A KH1 object a map's settings name `kh1_actor` (the Doorknob on its
door, docs/KH2_MAPS.md) casts one so. The session log says that object's shadow each time it changes (drawn or not, its receivers, its
alpha in eighths; the first 200): `kh2 map: <file>'s KH1 actor <n> shadow: outcome ...`, to follow a flicker.
Its ground search takes no floor level in a KH1 map (`shadow_level_at` answers none there): KH1 takes the faces in
the caster's box (`sub_1402BD6F0`), and a KH1 piece's faces carry the port's own piece mark as their level, so the
Doorknob, standing on the door's ground, lost its floor on every other list (2026-12-16). That did not stop the
flicker: an owned shadow has no flat shadow, so `reach_of` gave it no box, and a batched (card-drawn) map triangle was
kept for it only when its batch's placing failed the affine test, which the moving camera's rounding flipped from
frame to frame (outcome 0, then 6 with no receivers). Its box is now its own polygons' (2026-12-17).

`port/gfx/character_shadow.c` captures pre-clipping geometry. It recovers world
positions using the camera and projection saved by the existing NitroSystem
flush hooks. This must use the saved projection: `NNS_G3dGlbFlushP` multiplies
camera and base transforms into the geometry engine's projection stack.

At SwapBuffers each caster's X/Z bounds define a vertical orthographic
projector. Nearby opaque floor polygons are clipped to those bounds and the
original volume's Y range. Walls and other registered casters are excluded.
The resulting receiver geometry reuses the floor's clip positions and depth;
it follows slopes and stops at rendered floor edges. Its material retains the
original shadow color and opacity. The original volume remains the fallback
when no matching pose or usable receiver is available, or when the graphics card
could not make the masks (their pipelines, or memory for one more mask). A list
has as many enhanced shadows as it has casters: the masks and their tile index
grow with them.

Source and receiver triangles travel in the existing geometry lists, including
frame copies, recordings, and interpolation. New flags distinguish the hidden
mask geometry, projected receivers, and original volumes replaced on the GPU;
a polygon's `shadow` field names its caster's mask.
The reference DS rasterizer continues drawing the original volume and ignores
the added floating-point polygons. Enhanced pictures intentionally differ from
that reference; comparisons should leave this enhancement off.

Each caster's polygons are expanded whole before the receivers are picked (`materialize`'s casters pass): a
posed batch (a KH2 model, its weapon) is a caster entirely, never cut by another caster's reach, so a body or
keyblade is not clipped from its own mask as it walks.

The masks follow KH2's own shadow path (PS3 build, verified in IDA 2026-12-13):

- **Size.** KH2 draws a shadow texture of 64, 128 or 256 texels (`drawShadowModel` 0xb45e0: object flags 0x200
  middle, 0x400 large, else small), the object's size the `00objentry.bin` record's +0x56 byte (kept at OBJ+0x9AC by
  `YS::OBJ::OBJ` 0x45f4bc; `show_shadow` 0x4697f4: 1 small, 2 middle, 3 large; 4 to 6 the same sizes hidden until its
  script shows it, and 0 none -- both set OBJ+268's 0x200, which `YS::OBJ::is_hide_shadow` 0x464b44 hides). The
  Shadow `M_EX020` is 0, the Neoshadow `M_EX420` 5; 416 of the 1900 records are 0. A KH2 enemy takes its record's
  (`khdays_kh2_enemies_shadow_size`; 0 and 4-6 none, its Days stand-in's shadow left out too: scripts showing one
  are not followed yet), the player 128 (Sora's P_EX100 is 2); any other caster 64, an assumption (most records are
  1). A Days character the game draws no shadow for gets none, as before. A caster polygon's `shadow` carries its
  size (`KHDAYS_SHADOW_CODE`).
- **Fit.** KH2's projector looks straight down (`kn::Light::calcShadowMatrix` 0xeb0a8, its light at (0, -1e7, 0))
  over the union of the object's and its children's boxes (`drawShadowObject` 0xb3fa0, up to 32), lowered by its own
  height plus its reach (ObjDrawList +0x104, `SHADOW_BBOX_MAXY_OFFSET`), the texture fitted with a one-texel border:
  extent / (n - 2) a texel. The box is the body's own (`YS::OBJ::calc_bounding_box` 0x467c10: the motion's bounds and
  a margin through its matrix, at OBJ+0x740), not reaching the ground. The reach is 300 for every `YS::OBJ` with a
  model (`YS::OBJ::OBJ` at 0x45f634, with a camera limit of 2000) and 2000 for a boss (`YS::BOSS::BOSS` 0x4de014, no
  camera limit), the bosses being the `00objentry.bin` records of type 3 (byte +4: `YS::OBJENTRY::Appear` 0x46b790).
  In the port 3 and 20 units (a KH2 unit 0.01), a KH2 boss's 20 and none (`shadow_limits`,
  `khdays_kh2_enemies_entry_type`). A box that meets no floor draws no shadow; the port then leaves the game's own out
  too (`KHDAYS_SHADOW_KH2_NONE`) rather than keeping Days's circle.
- **Fade.** The reach is also the height the shadow fades out over (`YS::OBJ::draw` 0x468fc8): an object that
  touches the map (`is_hit_bg`) takes ShadowAlpha (ObjDrawList +0x10C) times 1 - h / reach, h its height over its
  ground (`get_step_height` 0x470f40: `YS::BG::GetGroundPos` 0x40d7e8, a line down from 200 above it; none found,
  h = 0), and 0 from the reach up. `drawShadowModel` draws none at 0 (a byte, truncated), so a shadow is always faded
  out before its box loses the floor under it: KH2 never cuts one off. `dk::OctDrawFile::drawObjectAll` 0xae130 then
  fades it by its view depth (`calcObjZ` 0xad090, its origin through the camera): none past the camera limit,
  `alpha *= 1 - (z - (limit - 400)) / 400` over the 400 units before it. The fade is the whole shadow's: nothing in
  the receivers' draw changes with height -- the PS3 build's map vertex program (`shaderKH2BGvp`, shaders 10 and 11 of
  `RSXDeviceImpl::createShaders` 0x69b8b8, decoded from the EBOOT) maps a position through `TextureMatrix` to shadow
  texture coordinates and writes no depth term. The port measures h from the highest surface of the picked entries
  under the box's centre within 2 units over its feet (`ground_under`), the view depth as its polygons' mean clip w,
  and sends the alpha in the receivers' vertex alpha (both shaders multiply the mask by it); every caster is taken
  as one that touches the map (an assumption: a KH2 flyer's shadow, without `is_hit_bg`, does not fade in KH2).
- **Receivers.** On a KH2 map, KH2 picks the drawing tree's (DOCT) entries whose box meets the shadow's box, whose
  floor level is within one of the object's, and that are in view (`selectShadowGroup` 0xb40c4); the object's level
  is the second byte of the highest colour-tree face under it, 0 with none (`dk::Octree::getOnPolygonInfo` 0x6ddac).
  The port sends each drawn entry's box and level (`khdays_shadow_entry`, `kh2_map/draw.cpp`) and the level under a
  caster's feet (`shadow_level_at`); a polygon of a picked entry receives within the box's X and Z, at any height and
  slope, as KH2's receivers are whole entries. KH2 draws an entry's parts under a shadow twice, its opaque parts and
  then its alpha ones (`kn::ModelObj::drawShadow_` 0x124178 calls the map's draw with alpha 0, then 1), leaving out a
  part whose row's +0xc bit 0 is set (`kn::ModelBG::drawCommon` 0x11ef40 with a shadow matrix,
  `getShadowPolygonNum` 0xf20ec): bb04's walls (767 of its 913 packets), so no shadow falls on them. The port sends
  such a packet out of its entry (`khdays_shadow_entry_again(-1)`) and the alpha pass in its entry: its receivers'
  attr 0x4000 clear, drawn where nothing nearer is (within 0x200 of its depth, as its own receivers, in both
  renderers: the same plane drawn again is not the same depth to the last bit) and on any ID
  (`KEY(DEPTH_LEQUAL, 0, STENCIL_EFFECT)` with no effect in `gpu_native3d.c`; raster3d.hlsl `plot`), after the map's
  alpha pass as KH2's. bb04's floor between and
  around its pillars is alpha-pass with no opaque floor under it: without this a shadow stopped in a straight line
  there. The alpha pass reaches the list as KH2 effect batches (`kh2_fx_draw.cpp` `send_flush`), so a batch is
  captured too while an entry is open (`khdays_shadow_record_batch`, as `shadow_record_body`'s effect polygons);
  bb04's floor at (-100, 2368), half packet 276 (opaque) and half 709 (alpha), cut the shadow in half while it was
  not. Without a KH2 map, Days's receivers are found as above. On a KH1 map the picked entries are cut at KH1's box
  (`sub_1402BDA80`: its y reaches the body's height, Sora's 80, below the floor under the actor): no receiver lies
  wholly lower than 0.8 under the ground beneath the caster (`khdays_shadow_set_depth`), so a body on the Bizarre
  Room's table no longer shadows the floor under it, nor one upstairs the floor below. Nor is one wholly higher than
  that over the feet (the box from the actor's y less its height), and the ground under the caster is searched from
  that height (`sub_1402BD6F0`'s line down, not KH2's 2.0): a body under the table shadows the floor, not the top over
  its head (KH1's own takes the faces of what it stands on alone).
- **Soft pass.** KH2's `flush_Shadow` 0x117fb8 softens a shadow by drawing its texture over itself: three half-alpha
  copies moved by (0, -4), (-3, 2) and (3, 2) sixteenths of a texel inside the one-texel border, then one unmoved at
  full alpha, each kept where its alpha is over 0, the last kept source alpha the result (ADD ONE ZERO).
  `shadow_blur.hlsl` does the same. Past 20 shadows drawn KH2 skips the soft pass, and takes it again below 10
  (`g_ShadowLight`); the port keeps that hysteresis.
- **Receiving.** KH2 draws the receivers with ALPHA 0x44, Z GEQUAL, alpha test over 0 and no depth written
  (`drawShadow_` 0x124178 draws the casters black first).
- **Colour and alpha on a KH2 map** (verified in the PS3 build, 2026-12-13; the enhanced shadows only). Black: the
  casters' colour is cleared unless the ObjDrawList +248 bit 0x40 is set (`dk::OctDrawFile::drawShadowModel` 0xb4ac0),
  which only the trap command `trap_obj_shadow_move_start` (0x50730c) sets. Unfogged: `drawShadowModel` sets the
  param's flag 2 and `fog[3]` 255, so `kn::DrawParam::setPacket` (0x116770) sends a fog gradient of 0 and an intercept
  of 255. The alpha, a byte at each step: ShadowAlpha (ObjDrawList +0x10C, `YS::OBJ::draw` 0x468fc8) is the object's
  alpha times its light colour's alpha (OnColor, OBJ+0x8bf) >> 7, times OBJ+0x9a8 / 128 (64, set only by
  `YS::OBJ::OBJ` 0x45f484), the fade and the rise, truncated; `drawObjectAll` (0xae130) then scales the byte by the
  view depth's fade. The caster is drawn at its draw alpha (object alpha times fade, ObjDrawList +0xf, copied from
  +0xeb by `drawModelBase` 0xab9cc) times ShadowAlpha >> 7. The shadow texture's TEX0 (`__sti___12_modelPS2_cpp`,
  0x125ee8) modulates (TFX 0, TCC 1), and the map's vertex program (`kh2bg.vpo`) passes each vertex's colour in the
  shadow's draw too, so a receiver takes that alpha times its own vertex alpha (of 128), held at 1 by the blend. So a
  solid object under a colour of alpha 0x80 casts a shadow of 64 of 128, faded. `move_at_bg` (0x46fd94) moves OnColor
  toward the colour face's `on_colors` entry (`getOnPolygonInfo`, `getOnColorTable` 0x61184: all four bytes) by at
  most 16 a channel each tick. In the alpha pass `kn::ModelBG::drawCommon` (0x11ef40) still sets each part's blend in
  the shadow's draw: 0x48 for an added part, 0x42 for a subtracted one, which leave a black shadow as nothing, else
  `getGsALPHA` for phase `DRAW_SHADOW` (10, `kn::VU1Draw::flush` 0x11a5f0): `dk::GS_DEF_ALPHA`, 0x44 (set at
  0x1259c4). An alpha-pass decal on an opaque floor therefore takes the shadow twice in KH2 too (eh03's packet 83 on
  packet 4, its vertex alpha 127).
  The port (`character_shadow.c`, picked entries only): receivers black, their attr's alpha 31 and fog bit cleared,
  the whole alpha in their vertices' (both shaders saturate the product). The object's alpha is the highest alpha of
  the caster's own polygons, and the colour's comes from `kh2_map/characters.cpp` `shadow_light_alpha_of` (on a KH1 map
  the ground colour's alpha under the caster, from a metre over the feet; on a KH2 one the colour face from
  half a metre over the feet, eased as `models.cpp`'s `fade_light` eases the tint). A map polygon's vertex alpha
  comes from its mesh corners (`khdays_g3d_batch_corners` gives an opaque batch 1); the opaque pass's polygon
  fallback (batches off) draws with 1, so there it is 1. Added and subtracted alpha-pass parts take none. Not yet:
  `dk::PointLight::getColor` (0x71b68) also blends the map's point lights into OnColor, alpha included; the port
  reads no point lights. Without a KH2 map, Days's shade and alpha stay.

The masks are 256×256 slots, each using its caster's 64, 128 or 256 texels; an overhead tile index limits the work
per texel. The scene shader projects a mask onto its receivers before ordinary translucent geometry and selection
markers, checks receiver depth and polygon identity, and blends without changing floor depth. Duplicate receiver
triangles do not compound the shadow alpha. Shader sources are compiled by `port/tools/build_shaders.py` into all
three existing formats.

## Provenance and limits

Days integration was researched against `khdays-decomp` commit
`a2b0478b87e3102732094c34f6ca89595f98ab93`:

- `Scene_DrawNode` (`main@0202aa9c`): animated render object draw.
- `SceneNode_AttachToModelJoint` and `SceneNode_Detach`: a scene node's parent at
  +0xbc, the path from a weapon's node to its owner. The decompilation's
  `Scene_DrawNode` calls the same offset `displayList`, which these two contradict.
- `Node_BaseInit` and `Node_UnlinkAndClearRefs`: a node's owner at +0. Assumed, not
  traced in the game: that this link leads from an enemy's attachments to its
  model tree (`khdays_character_object_begin`); only synthetic memory tests it.
- `Render_DrawViewLists` (`main@0202bc90`) and `Entity_Tick`
  (`main@0202c624`): entity shadow at +0x168, scene node at +0x10.
- `Ov022_DropGroundMark` (`ov022@0209c870`): floor raycast and alpha selection.
- `ShadowVolume_Draw` (`main@0202df34`): native mask ID 0 and shadow ID 63.
- `NNS_G3dGlbFlushP`: camera/base transforms in the projection stack.
- `Obj_RenderModel` (`main@0203bc78`): ModelObj draw and parent association.
- `Ov107_AiState_Init` (`ov107@020c6624`): enemy model tree at +0x9c and
  separate flat shadow object at +0x1a8; `Ov107_DestroyObject`
  (`ov107@020c68ec`) releases the association before shadow destruction.
- `NNSi_G3dFuncSbc_SHP` (`itcm@01ffc0d0`): current material at SBC state
  +0xad and material resource at +0xd8 identify native flat shadow draws via
  their texture-to-material pairing dictionary, also decoded by
  `assets/src/mesh.cpp::read_materials`.
- `Ov002_SubmitActorDraw` (`ov002@02051cbc`) and `func_ov022_0209c9fc`
  (`ov022@0209c9fc`): equipped weapon draws inherit the player body owner.

The KH2 behaviour above comes from the PS3 debug build's symbols in IDA (functions and addresses cited). Not as
KH2: a caster with no KH2 record takes 64 texels (assumed); Days's own rooms keep Days's receiver range; KH2's
occlusion culling of a shadow's box is not done. No extracted shaders, binaries, or assets are included.

If the mask's buffers cannot be made for a frame, that frame keeps the native
shadows and draws no receivers (`prepare_shadows` in `gpu_raster3d.c`).

The receivers are rendered opaque surfaces, not collision meshes. Very steep
surfaces, translucent floors, models with no existing shadow draw, and poses
not emitted in the same frame retain native behavior. A nearby horizontal
surface inside the original volume's height range can receive the silhouette;
this does not implement directional lighting, self-shadowing, or shadow maps
for the whole scene.

## Validation

`khdays-character-shadow-test` exercises native and replacement-style geometry,
receiver generation, retained alpha/ID, rebuilding, and missing-pose/floor and
disabled fallbacks, flat shadow exclusion, and independently submitted weapons;
`posed_body` a posed batch kept whole with its weapon in a 64-texel mask fitted with
KH2's border, `kh2_entries` the DOCT entries picked by box and floor level.
`khdays-character-shadow-hooks-test` checks parent ownership, enemy association
and cleanup, material selection, and disabled behavior using synthetic game
memory. `khdays-kh2-gpu-test` additionally checks silhouette coverage, opacity,
duplicate receivers, foreground IDs, unchanged depth, native and replacement
sprite tint/alpha, and 1×/4× output. The input tests cover settings persistence.

For in-game review, enable the setting and compare standing, running, attacks,
jumps, and camera rotation. Check stairs, slopes, ledges, overlapping actors,
and object shadows. Repeat with a visibly different replacement model and its
alpha-textured parts, then disable the setting and confirm native shadows
return. Check both ordinary and interpolated frames and watch GPU frame time
in a crowded encounter.
Check the Moogle and lobby NPCs, ordinary enemies and bosses, both equipped
weapon slots, and actors that normally have no shadow. Repeat with model and
texture replacements. These gameplay checks are still required to verify the
full range of content; the automated fixtures use synthetic geometry.
