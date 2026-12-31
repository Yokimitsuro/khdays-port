// A KH2 or KH1 map as the port holds it: its corners, triangles and packets, what its settings ask of it, and the map
// itself. Read by the files of this folder alone (rooms/kh2_map.h is what the rest of the port calls).
#pragma once

#include "../kh2_map.h"
#include "../kh2_map_parts.h"
#include "../kh2_map_paving.h"
#include "../kh2_map_shapes.h"
#include "../kh2_map_waves.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "khdays/assets/kh1_map.h"
#include "khdays/assets/kh2_map.h"
#include "khdays/assets/kh2_motion.h"

#include "../../mods/kh2_fx_play.h"

extern "C" {
#include "../../../gfx/g3d.h"
}

namespace khdays::kh2_map {

namespace kh2 = khdays::assets::kh2;
using Mat = std::array<float, 16>; // column-major, as khdays_g3d_matrices gives them
constexpr Mat kIdentity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

constexpr float kDaysPerKh2 = 0.01F;       // KH2's units at Days's: a room rebuilt from a map is its own size so
constexpr float kTexels = 1024.0F * 16.0F; // s and t over a mod picture: 1024 texels of 1/16 (models.cpp)

struct Corner final {
    float x = 0, y = 0, z = 0; // the room's units, the background's own axes (a piece's: KH2's, in its bone's space)
    int bone = 0;              // (a piece's)
    float s = 0, t = 0;        // over the picture: 0..kTexels its used region
    float r = 0, g = 0, b = 0; // KH2's vertex colour / 128 (1 the colour as it is)
    float a = 1;
    float nx = 0, ny = 0, nz = 0;                 // a specular packet's normal (model space, as x y z)
    float ox = 0, oy = 0, oz = 0, os = 0, ot = 0; // (a `stretch_still` corner's place and picture before the stretches,
    std::array<float, 6> grow{};                  // and its picture's growth there: s, then t, over x, y and z)
};

struct Triangle final {
    std::array<Corner, 3> corners;
    bool two_sided = false;
    // a corner's vertex alpha over 0x80: KH2's PC build puts it in the glowing vertex buffers (kn::mergeVB), whose
    // pixels kn::checkPolygonData marks for the glow whatever the picture's glare
    bool bright = false;
    // (while the map is stretched: moved whole already, the `stretch_repeat` part it is of and the `stretch_even` ones
    // along x and z, -1 none)
    bool held = false;
    int repeat = -1;
    std::array<int, 2> even{-1, -1};
    int still = -1;          // (and where its picture was, of a `stretch_still` part)
    std::uint8_t hold = 0;   // (the axes whose lines leave it, a bit each: `stretch_hold`)
    std::int16_t relit = -1; // (lit anew where it ends: its `stretch_light`)
    bool paved = false;      // (no paving's any more: a `pave_edge`'s strip)
    std::uint32_t shots = 0; // the `hide_shot` lines that hold it, a bit each
    std::int16_t seat = -1;  // (its `move_pieces ... seat` line, until its foot is on the laid ground)
};

// One packet of a model (a chain: one texture), ready to draw.
struct Packet final {
    std::vector<Triangle> triangles;
    int replacement = -1; // its picture (textures.h), -1 none: vertex colours alone
    // KH2's alpha pass (kn::ModelBG::drawCommon: the row's u32 +8 at 0x10000 or more), drawn after the opaque one
    // blended as its GS ALPHA byte: 0x44 (Cs - Cd) As + Cd; 0x48 added (+0xc bit 6), 0x42 taken away (bit 7)
    bool alpha = false;
    std::uint32_t gs_alpha = 0x44;
    std::uint32_t first = 0; // its first triangle's number in its model's alpha pass (the triangles' effect keys)
    bool repeat_s = true, repeat_t = true;
    float scroll_s = 0, scroll_t = 0; // s and t a KH2 tick (60 a second)
    std::int32_t glow = 0;            // its picture's glare (KHDAYS_G3D_GLOW, _TEXELS; 0 none)
    // the PS2's specular (kh2::Group::specular): its picture placed by the corners' normals seen from the camera
    bool specular = false;
    // left out of the shadows (its row's +0xc bit 0: kn::ModelBG::drawCommon 0x11ef40 skips it under a shadow map,
    // kn::ModelBG::getShadowPolygonNum 0xf20ec too); bb04's walls
    bool no_shadow = false;
    int part = -1;    // an object model's subpart's part (its attribute's bits 6-10: kn::ModelSKL::hidePart), -1 none
    int texture = -1; // its GS info's index in its model's container (`stretch_tile` names them)
    // the alpha pass's, drawn so much of its distance nearer the eye, at the same place of the picture: a strip of the
    // port's own lying on another's faces (edge_strips, `waves`), whose corners are not theirs, tied with them unevenly
    float nearer = 0.0F;
    // a prop's (`add_point_faces ... while`): drawn while the game model's pattern animation shows this texture
    std::string during;
    int on = -1; // a prop's: the place in Map::prop_shapes of the game shape it goes with (`kh1_place ... on`)
};

namespace fx = khdays::kh2_fx;

// How far a blended picture on a solid one's own triangles is put over it, once both are laid again: the two, cut and
// rounded alike but drawn from other corners, fought (nm00_02's bridge, faded out over the grass at its end)
constexpr double kBlendOver = 0.004;

// A `keep ... dark` shape (a mark whose picture has the game's own floor about it): its triangles in the room model's
// units, see-through by how light its picture is, drawn as the map's alpha pass where the game has it
struct MapMark final {
    Packet packet;
    std::array<float, 3> shift{};
};

// A `stretch_repeat <x0> <y0> <z0> <x1> <y1> <z1> <period> [x|z] [tex <n> ...]` part: repeated across the lines it
// crosses (those on the axis alone when one is named: a ceiling's bays along a hall, not its vault across), its
// triangles of those pictures alone when named
struct MapRepeat final {
    std::array<float, 6> box{};
    float period = 0.0F;
    int axis = -1;
    float at = NAN;   // (`at`: where its axis's lines cut it, in place of their own places)
    float from = NAN; // (`from`: the slice copied ends there, not at the line: a wall's plain rows under its frieze)
    std::vector<int> textures;
};

// `stretch_hold <x|y|z> <x0> <y0> <z0> <x1> <y1> <z1> [tex <n> ...]`: its triangles wholly in the box left by the lines
// along that axis (a doorway and its passage kept as high as the map has them while the wall about them rises)
struct MapHold final {
    int axis = 1;
    std::array<float, 6> box{};
    std::vector<int> textures;
};

// `stretch_light <x0> <y0> <z0> <x1> <y1> <z1> [tex <n> ...]`: its triangles wholly in the box lit where they end as
// the map simply drawn out by the lines is there (its vertex colours): repeated, laid and held pieces lit as one;
// `... mirror <x|y|z> <at>` before `tex`: lit as their mirror image across that place is (one wall's half as the other)
struct MapLight final {
    std::array<float, 6> box{};
    int mirror = -1; // the axis mirrored on, or none
    float across = 0.0F;
    std::vector<int> textures;
};

// A `stretch_even <x|z> <x0> <y0> <z0> <x1> <y1> <z1> [tex <n> ...]` part: its triangles wholly in the box drawn out
// evenly along the axis, from the box's ends to where the lines take them, their pictures with them (a vault, whose
// panels, beams and ribs meet between their corners: a line through them pulls them apart)
struct MapEven final {
    int axis = 0;
    std::array<float, 6> box{};
    std::vector<int> textures;
    float apply(const std::vector<khdays::assets::days::MapStretch> &stretches, float v) const
    {
        const auto a = static_cast<std::size_t>(axis);
        double lo = box[a], hi = box[a + 3];
        for (const khdays::assets::days::MapStretch &st : stretches)
            if (st.axis == axis)
                lo = st.apply(lo), hi = st.apply(hi);
        return static_cast<float>(lo + (hi - lo) * ((v - box[a]) / (box[a + 3] - box[a])));
    }
};

// Whether a part's pictures (`tex <n> ...`; none named, every one) hold `texture`
inline bool takes(const std::vector<int> &textures, int texture)
{
    return textures.empty() || std::find(textures.begin(), textures.end(), texture) != textures.end();
}

// A `hide_faces <x0 y0 z0 x1 y1 z1> [<dx dy dz>] [tex <n> ...]` line (the map's units): the background's triangles wholly
// in the box (facing within 60 degrees of the direction, when one is given; of those pictures, when named) taken out as
// the map is loaded, in this model's place alone (room 14's: the inner side of the black box's south wall)
struct MapHide final {
    std::array<float, 6> box{};
    std::array<float, 3> facing{}; // 0: any way
    std::vector<int> textures;
};

// A `hide_shot <camera box> <box> [tex <n> ...]` line (the map's units): the background's triangles wholly in the second
// box (of those pictures, when named) not drawn while a cutscene's camera stands in the first (room 1's gate post)
struct MapShot final {
    std::array<float, 6> camera{}, box{};
    std::vector<int> textures;
};
// A `scene_rise <placed y> <by>` line (Days's units): the map drawn `by` higher while a cutscene has the room model at
// that height (EV_S 168 raises Days's forest, whose ground is not tt13's, under its characters)
struct SceneRise final {
    float at = 0.0F, by = 0.0F;
};
// A `shot_rise <x|y|z> <camera box> <by> <by>` line (the room's units): the map drawn higher while a cutscene's camera
// is in the box, by the first at its low end along the axis and the second at its high end, evenly between (EV_TT 27
// flies up Days's path, which climbs less than tt13's)
struct ShotRise final {
    int axis = 0;
    std::array<float, 6> camera{};
    float low = 0.0F, high = 0.0F;
};
constexpr std::size_t kShotsMost = 31;             // (Triangle::shots' bits but the last)
constexpr std::uint32_t kCutsceneOnly = 1U << 31U; // the last: a `copy ... cutscene`'s, left out but in cutscenes

// A `copy <map> <part>` line: that map's triangles wholly in the part's box (its units) drawn with this one
struct MapCopy final {
    std::string file;
    MapPiece piece;
    std::vector<std::array<float, 3>> at; // `copy_pieces`: the pieces of joined triangles with a corner there
};

// One of the map's own effects running (its PAX's element, started with its group: ryj::PAX::start_group)
struct MapEffect final {
    MapEffect(fx::Effects &e, std::size_t element_, std::uint32_t seed)
        : file(&e), element(element_),
          run(e.blocks()[e.elements()[element_].block], e.elements()[element_].emitter, seed)
    {
    }
    fx::Effects *file; // the map's (its PAX, a KH1 room's .dpx) or a KH1 room's second .dpx
    std::size_t element;
    kh2::EffectInstance run;
    fx::Clock clock;
    std::vector<kh2::EffectDraw> draws;
    kh2::EffectMatrix world{}; // its place in the room, KH2's centimetres (row vectors)
    bool behind = false;       // `kh1_effect_behind`
    bool over = false;         // `kh1_effect_place ... over`: its draws not depth tested
    float wait = 0.0F;         // 60ths of a second before it starts (a KH1 step's later splashes)
    unsigned waited = 0;       // the game frame `wait` was counted down in last
};

// A KH1 room's effect started as its area loads (load_kh1_effects): its .dpx's element, where its place record
// puts it (KH1's axes and centimetres; its turn in radians) and its colour (1 as it is)
struct Kh1EffectStart final {
    std::size_t element = 0;
    std::array<float, 3> place{}, turn{}, scale{};
    std::array<float, 4> colour{};
    bool script = false;      // its second .dpx's (entry 7; the places of entry 8, which KH1's scripts start)
    bool behind = false;      // `kh1_effect_behind`
    int mover = -1;           // the `move_pieces` line whose piece it burns on (effects_on_named), -1 none
    std::uint32_t key = 0;    // its place's key (+8)
    std::uint32_t number = 0; // its element's number (the place's id)
    bool placed = false;      // `kh1_effect_place`: started at `at` (the model's axes, the room's units), `size` times
    bool over = false;        // as large, its draws not depth tested when `over`
    std::array<float, 3> at{};
    float size = 1.0F;
};

// A `kh1_effect_place` line
struct Kh1EffectPlacing final {
    std::uint32_t key = 0, element = 0; // (keys repeat: nm00_01's are 0 and 1 for every pair)
    std::array<float, 3> at{};
    float size = 1.0F;
    bool over = false;
};

// A piece (BOB): its packets (corners in their bones' space), its skeleton and its motions.
struct Piece final {
    std::vector<Packet> packets;
    std::uint32_t opaque_triangles = 0;
    kh2::MotionSkeleton skeleton;
    std::vector<std::shared_ptr<kh2::Motion>> motions; // its motion BAR's, in order
};

// A KH1 object playing a motion (`kh1_play`, 0 unless `kh1_motion`): its joints where its actor stands, posed each
// frame
struct Kh1Playing final {
    khdays::assets::kh1::ObjectModel model;
    khdays::assets::kh1::Actor actor;
    khdays::assets::kh1::ObjectMotion motion;
    float held = -1.0F; // `kh1_pose`'s frame: where it stands but for `kh1_follow`; below 0, the motion played
};

// A row of the map's placement table (`out`): which piece stands where, playing which motion.
struct PiecePlace final {
    int piece = 0;
    std::shared_ptr<kh2::Motion> motion; // null: at rest
    std::unique_ptr<kh2::MotionPlayer> player;
    Mat place{};                 // the piece's model space (KH2 units) to the room's
    bool mirrored = false;       // its scale turns it inside out (an odd number of negative axes)
    std::vector<kh2::Mat4> rest; // its joints at rest (no motion)
    int group = 0;               // shown while the map's group is (dk::ObjEntry::create)
    double start_ticks = 0.0;    // where its motion starts (dk::Motion::start: twice the row's)
    bool color_lit = false;      // lit by the colour collision under its place (flag 2, "BGOBJ COLOR ON")
    bool spot = false;           // seen through about the player when nearer the view (flag 1, "BGOBJ SPOT")
    bool spotted = false;        // so in this draw
    int hung = -1;               // its `hang_piece` line, -1 none
    std::array<float, 3> foot{}; // its place, the model's axes (KH2 units)
    bool actor = false;          // a `kh1_actor` object's: its own shadow, lit as a character (draw_prop)
    std::array<float, 3> ground_said{-1.0F, -1.0F, -1.0F}; // (the colour it was last said drawn in)
    std::array<float, 3> light{1.0F, 1.0F, 1.0F};          // that colour (0x80 one)
    std::shared_ptr<const Kh1Playing> kh1; // a KH1 object's (its joints its motion's), shown whatever the groups
};

// A `ride_object` line's KH2 object (an .mdlx's object model, its .mset's motion), drawn while the room model's
// animation runs (Days's lift, Ov020_StepWallView), posed at that animation's progress times the ride's length
struct RideObject final {
    std::string model, motions; // from the mods' root (motions `-`: none, at rest)
    int motion = -1;            // KH2's motion id: the .mset's row of that number
    std::array<float, 3> at{};  // its place in KH2's world (a placement row's, the spawn's: y down)
    float from = 0.0F;          // where in the ride it is shown (the settings' units: `ride_length`'s)
    float until = -1.0F;        // where it is gone (YS::trap_obj_dead), -1 the ride's end
    float play_from = -1.0F;    // its motion played from its start here to its end at play_until, held outside them
    float play_until = -1.0F;   // (-1: from `from` to `until`)
    float fade = 0.0F;          // how long it fades in over from `from` (YS::trap_sysobj_fadein), 0 none
    int hide_part = -1;         // a part of its model hidden (YS::trap_obj_hide_part), -1 none
    // `fade_out <n>`: once gone (its `until`, the ride's end), faded out over n KH2 ticks of game time as its dead
    // action's YS::trap_sysobj_fadeout (F_EH040's 60), 0 gone at once
    float fade_out = 0.0F;
    bool on = false;        // shown in the ride at the last draw
    double gone_at = -1.0;  // the map's ticks it went at (fading out), -1 not fading
    float opacity = 0.0F;   // this draw's, 0 not drawn
    float gone_from = 0.0F; // its opacity when it went
    Piece piece;
    std::unique_ptr<kh2::MotionPlayer> player;
    std::vector<kh2::Mat4> rest;
    Mat place{};
    std::vector<Mat> bones;
};

struct Map final {
    bool hide = false; // `hide`: nothing drawn in this model's place
    // `hide`: the map drawn with it (its room's other model), and whether it is drawn first; a map's last frame drawn
    // by its own model, and whether the other half's model draws it now
    const Map *half_of = nullptr;
    bool half_after = false, half_said = false, by_half = false;
    unsigned drawn_frame = 0;
    // `room <map>`: an object's `hide` or `prop` only while the room it stands in is drawn as that map (a `prop`'s own
    // when not given; `*` in every room, Days's own too)
    std::string room_map;
    // `ride_groups <before> <riding> <after>` (hexadecimal): Days's lift (Ov020_StepWallView) is its room model's one
    // joint animation, paused at its start until the player reaches its marker, held at its end after: the groups shown
    // by where it is, in place of `groups`
    bool ride = false;
    std::array<std::uint64_t, 3> ride_groups{};
    int ride_said = -1;                   // the ride's state last said in the session log
    float ride_now = -1.0F;               // its progress as last given (begin's `ride`, a draw without one keeping it)
    bool ride_unknown_said = false;       // a draw without its room model's animation said in the session log
    float ride_ticks_last = 0.0F;         // the ride's ticks as last drawn (`ride_restart`'s crossing)
    std::vector<RideObject> ride_objects; // `ride_object` lines
    // `ride_length <n>`: the ride's length in the units the other `ride_` lines give, its progress times this (the
    // lift's: Days's ride animation's frames, 299 its last; 0: its longest object motion's KH2 ticks)
    float ride_length = 0.0F;
    // `ride_switch <at> <mask>`: the groups from there in the ride on, in place of `ride_groups`' riding ones
    std::vector<std::pair<float, std::uint64_t>> ride_switches;
    int ride_switch_said = -2; // the switch last said in the session log (-1 none yet)
    // `ride_restart <group> <at>`: the group's effects started again there in the ride, as KH2's scripts
    // show a group shown already (dk::Map::setVisibleGroup: ryj::PAX::start_group each time)
    std::vector<std::pair<int, float>> ride_restarts;
    // `room_frame <scale> <turn> <x> <y> <z>`: the room left where the game has it (its collision, its places), the map
    // drawn moved into its frame by this fit (the room's frame onto the map's) undone: a room only over the map
    bool room_framed = false;
    std::array<double, 5> room_frame{1.0, 0.0, 0.0, 0.0, 0.0};
    // `map_frame <sx> <sy> <sz> <yaw> <pitch> <roll> <x> <y> <z>`: such a room's map put by this frame in place of
    // room_frame (days::MapFrame; the studio's Map fit saves it)
    bool map_framed = false;
    khdays::assets::days::MapFrame frame;
    std::vector<MapHide> hides;   // `hide_faces`
    std::vector<MapShot> shots;   // `hide_shot`
    std::vector<SceneRise> rises; // `scene_rise`
    std::vector<ShotRise> climbs; // `shot_rise`
    bool frame_told = false;      // its room's frame said in the session log (once)
    bool glow = false;            // `glow`: its area glows (YS::AREAINFO::IsGlow: arif's bit 4), KH2's glare drawn
    std::vector<KeptShape> keep;  // `keep <shape> [shift x y z]`: the game's shapes of this model still drawn, moved
    // `hang_piece`: a piece where the room model's shape hangs, and how solid that shape is in this draw (its list's
    // place in the model, 0 not found: solid)
    struct Hung final {
        HungPiece line;
        std::uint32_t list = 0;
        float opacity = 1.0F;
    };
    std::vector<Hung> hung;
    // `shift <x> <y> <z>`: an object's model (not a room's) drawn as the game draws it, moved this far in its own
    // frame, while its room is drawn as its `room` map (Days's wall lamps onto KH1's walls)
    bool shifted = false;
    // `unfogged`: the game's own model left out of the fog of the map the room is drawn as, as KH1 and KH2 leave their
    // effects (Days's sandstorm, mi/ob/D4: an effect drawn as a plain model)
    bool unfogged = false;
    // `tint <r> <g> <b>`: that model in the colour of the rocks about it, not an object's (`game_shapes ... tint`),
    // and the shadows of those that stand on it falling on it, as on them (a lid over a hole in the ground)
    bool tinted = false;
    std::array<float, 3> tint{1.0F, 1.0F, 1.0F};
    // `wear <texture> <file> [<across> <down> [joined]]`: the game's texture of that name, on `game_shapes` and on a tinted object, as a
    // mods' picture of another game's rock (worn_picture), 1, 2 or 4 times each way
    struct Wear final {
        std::string texture, file;
        int across = 1, down = 1;
        bool joined = false;
    };
    std::vector<Wear> wear;
    std::vector<ShapeWaves> waves; // `waves`: KH1's ship's two wave strips about the `game_shapes` (kh2_map_waves.h)
    std::vector<ShapeEdge> edges;  // `edge`: the tops' rock broken over the sides' edges (edge_strips)
    std::string object;            // the object's own name, as the graphics dump writes it
    bool wear_ready = false;       // its textures' pictures made
    bool of_game() const
    {
        return shifted || unfogged || tinted;
    } // the game's own model, drawn another way
    std::array<float, 3> shift{};
    // `move_group <group> <from x y z> <to x y z> <turn>`: that group's packets and boxes moved (the collision's
    // settings move its faces the same way)
    std::vector<khdays::assets::days::GroupMove> moves;
    // `stretch <at x> <by>`: the map drawn out along x (the collision's settings stretch its faces the same way)
    std::vector<khdays::assets::days::MapStretch> stretches;
    std::vector<khdays::assets::days::StretchWhole> wholes; // `stretch_whole <box>`: parts moved whole
    std::vector<khdays::assets::days::MapWarp> warps;       // `stretch_warp`: places remapped after the stretches
    khdays::assets::days::GroundLay lay;                    // `lay_ground`: its ground laid on the room's, after them
    std::optional<double> mesh_over;                        // `mesh_over <height>`: in kBlendOver's place
    khdays::assets::days::PlanMesh plan; // `stretch_mesh`: the plan laid out again, after the warps (plan_mesh.h)
    // `stretch_mesh_tile <texture>[:s|:t] ...`: pictures laid again at their size over it, a line's as one
    std::vector<Paving> pavings;    // `pave_disc`, `pave_rings`, `pave_path`
    std::array<bool, 2> sky_off{};  // `hide_sky`: a KH1 room's skies its script turns off
    std::array<bool, 2> sky_ends{}; // `sky_ends`: those whose pictures' top and bottom do not run into each other
    std::vector<std::vector<std::pair<int, int>>> mesh_tiles;
    std::vector<double> mesh_tile_sizes; // (each family's: how many times the pictures' own size)
    std::vector<bool> mesh_tile_turns;   // (and whether its floors' rows may turn: RelayTriangle::turns)
    // `add_face <texture> (<x y z s t r g b> three times) ...`: triangles of its own pictures the map lacks, after the
    // stretches (a wider court's paving, steps on a slope)
    std::vector<std::pair<int, std::vector<std::array<float, 8>>>> added;
    // `add_points <x y z s t r g b> ...`, `add_point_faces`: the same as points that faces share, a ground laid anew
    std::vector<std::array<float, 8>> added_points;
    std::vector<PointFaces> added_faces;
    // `stretch_tile <texture>[:s|:t|:none] ...`: pictures carried on across a stretch and repeated, each on both ways or one
    // (`:none`: drawn out, though it tiles)
    // (a page of strips: along them alone); bit 0 s, bit 1 t
    std::vector<std::pair<int, int>> stretch_tiles;
    // `stretch_repeat <x0> <y0> <z0> <x1> <y1> <z1> <period>`: parts cut at a stretch's line and repeated across it
    std::vector<MapRepeat> repeats;
    std::vector<MapStill> stills;     // `stretch_still`: parts whose pictures stay in their place and size
    std::vector<MapRepaint> repaints; // `repaint`
    std::vector<MapHold> holds;       // `stretch_hold`: parts an axis's lines leave
    std::vector<MapLight> lights;     // `stretch_light`: parts lit anew after the stretches
    std::vector<MapEven> evens;       // `stretch_even`: parts drawn out evenly along an axis
    std::vector<MapLay> lays;         // `stretch_lay`: what is along an axis laid anew, a range of it as often as named
    std::vector<MapCopy> copies;      // `copy`: other maps' parts drawn with it
    std::vector<MapPiece> parts;      // `move_part`: parts of it moved and sized, before its stretches
    std::vector<NamedPieces> named;   // `move_pieces`: pieces told by a corner, moved after them
    std::vector<MapHole> holes;       // `hole`: openings cut through its walls, after its stretches
    std::vector<MapShut> shuts;       // `shut`: holes covered with the faces beside them, before its stretches
    std::vector<MapBack> backs;       // `back_laid`: a slab's back faces laid as its front, after `shut`
    std::vector<MapMark> marks;       // `keep ... dark`, `tex` or `tint`: the game's shapes drawn by the map itself
    std::vector<GameShapes> shapes;   // `game_shapes`: the game's own models drawn as part of it
    // `reflect <texture> <share>`: those shapes upside down in the water of this see-through texture
    int reflect_texture = -1;
    bool seal_shapes = false;            // `seal_shapes`: the holes in the `game_shapes` filled (kh2_map_shapes.h)
    float reflect_share = 0.0F;          // how much of them the water over them lets through
    float reflect_light = 1.0F;          // and how light they are, of the shapes over it (KH1's ship's: black)
    std::array<float, 2> reflect_over{}; // its layers' opacities (reflect_layers)
    std::vector<Packet> reflected;
    // `prop <part>`, as many as wanted: this model is an object of the game's, not a room: those parts of the map drawn
    // in its place (`to` in the model's own units), while the room it stands in is drawn as that map (or `room`'s)
    bool prop = false;
    std::vector<MapPiece> prop_pieces;
    // `prop_faces`: the settings' own `add_point_faces` (in the model's units, the map's pictures) drawn there too
    bool prop_faces = false;
    std::string prop_first; // the first `while` texture of them: shown while the game plays no such animation
    Mat prop_rest{};        // the game model's first shape's matrix at rest, undone (its joint's place and scale)
    // `kh1_place ... on <shape>`: that shape's list, its rest undone, and where the game has it in this draw
    struct PropShape final {
        std::string name;
        std::uint32_t list = 0;
        Mat rest{}, now{};
        bool seen = false;
    };
    std::vector<PropShape> prop_shapes;
    std::string prop_shape;      // `prop_shape`: the game shape (its node) the part is drawn in place of, "" the first
    std::uint32_t prop_list = 0; // that shape's list, from the model's start
    bool prop_unraised = false;  // `prop_unraised`: not moved with the room's `scene_rise` (a character carries it)
    KhdaysG3dMaterial prop_material{};  // and its material in this draw (its alpha fades the part)
    bool prop_placed = false;           // this draw's first shape seen: `position` the object's, as its joint moves it
    std::unordered_map<int, int> glare; // each HD picture's glare (kh2map/<name>/assets.txt)
    // `group <n>`: while a KH2 map is drawn, this model is not drawn, the map's group n shown while the game draws it
    int group = -1;
    // each `map` line and the `group` after it: the map whose group this model stands for, in every room it is drawn
    std::vector<std::pair<std::string, int>> links;
    bool unscrolled = false; // `group <n> unscrolled`: only while the game's texture matrix leaves its picture in place
    bool closed_now = false; // a shape of this draw drawn closed (shape())
    std::string last_state;  // its texture state as last said in the session log
    std::string file;        // `map <file>`: the map, from the mods' root
    std::uint64_t groups = ~0ULL;
    bool loaded = false, failed = false;
    std::vector<Packet> background;
    kh2::DrawOctree octree;
    std::vector<std::size_t> packet_entry; // the draw entry listing each packet
    std::vector<int> shadow_entries;       // each draw entry's in this list's shadows (khdays_shadow_entry)
    std::vector<int> packet_shadow;        // each packet's entry's (the background's draw, by packet)
    std::vector<int> alpha_packets;        // the alpha pass's packets, in KH2's order (by index)
    // the background as a mesh the card keeps (g3d.h KhdaysG3dBatch), each packet's first triangle in it
    std::uint32_t mesh = 0;
    bool mesh_tried = false;
    std::vector<std::uint32_t> mesh_first;
    std::vector<char> shown_entries;        // this frame's (kept: not made again each frame)
    std::array<bool, 64> linked_shown{};    // each `group` model's group as last shown (said when it changes)
    std::vector<std::vector<Packet>> skies; // SK0, SK1: drawn around the camera
    std::vector<std::string> sky_names;     // each one's (SK0 never fogged)
    // a KH1 room's (load_kh1): its fog KH1's (sub_1402A0760), its skies about the eye and never fogged, the second
    // turning `sky_turn` radians a frame (sub_140182190)
    bool kh1 = false;
    float sky_turn = 0.0F;
    // `objects <area> <program> <name> ...`: a KH1 room's objects drawn at rest where that program of its area's .ard
    // (kh1map/<area>.ard) places them, as named there (load_kh1_objects)
    std::string kh1_area;
    int kh1_program = 0;
    std::vector<std::string> kh1_objects;
    // `kh1_play <name> ...`: of those, the ones whose motion 0 plays, as KH1 plays an object's from its spawn
    std::vector<std::string> kh1_playing;
    // `kh1_actor <name> ...`: of those, KH1's actors (the Doorknob), lit and shadowed as the players and enemies in
    // the room are: its ground's colour, KH2's shadow (draw_prop)
    std::vector<std::string> kh1_actors;
    // `kh1_motion <name> <n>`: the motion such an object plays in place of 0 (aw01's door's 1: its doors held open)
    std::map<std::string, int> kh1_motions;
    // `kh1_pose <name> <n> <frame>`: such an object standing still as its motion n has it then (a lotus opened); one of
    // `kh1_play` with its motion n, there while no clip of `kh1_follow` plays
    std::map<std::string, std::pair<int, float>> kh1_poses;
    // `kh1_place <name> <x y z> <turn degrees> [scale <s>] [tilt <x> <z>]`: such an object (or a piece, `item<n>`) put
    // there, the map's units as `move_group`'s, turned about y as it turns and sized about its place (a KH1 piece on
    // Days's own); `tilt` first turns it about the map's x, then z, through its place (aw02's board hanging flat);
    // `knots <x|y|z> <a> <b> ...` (as `move_part`'s, the map's places after the move; then neither turned nor tilted)
    // and `tile`: its pictures laid again at KH1's own size where sized or knotted, repeated, not drawn out (they tile)
    struct Kh1Place final {
        std::array<float, 3> to{};
        float turn = 0.0F;
        std::array<float, 2> tilt{};                  // (radians)
        std::array<float, 3> scale{1.0F, 1.0F, 1.0F}; // (`scale <s>`, or one an axis: a frame that is not even)
        std::array<std::vector<std::array<double, 2>>, 3> knots;
        bool tile = false;
        std::string on; // (`on <shape>`: a `prop_object` that goes with that shape of the game's model, its first else)
    };
    std::map<std::string, Kh1Place> kh1_places;
    // `kh1_hue <name> <degrees>`: such an object's pictures, their hues turned (the blue one of Days's three flowers,
    // which KINGDOM HEARTS has yellow and red alone)
    std::map<std::string, float> kh1_hues;
    // `kh1_model <name> <file>`: a KH1 model file's object (<file>.mdls's skeleton, its .cvbl and pictures in <file>/,
    // its motions <file>.mset's), drawn as an `objects` one is, where its `kh1_place` puts it (load_kh1_objects)
    std::map<std::string, std::string> kh1_models;
    // `kh1_face <name> <frame>|none`: such a model's face patch shown (its eye strip's frame; the Doorknob's 5 shut),
    // -1 none (its own picture 0)
    std::map<std::string, int> kh1_faces;
    // `kh1_eyes <name> <texture> <frame>|none ...`: that face patch following the game model's eyes, the strip's frame
    // for each texture its pattern animation shows (eyes()), none its own picture; its pictures and the packets showing
    // them
    struct Kh1Eyes final {
        std::vector<std::pair<std::string, int>> frames;
        std::vector<std::pair<std::string, int>> pictures;
        int piece = -1;
        std::vector<std::size_t> packets;
    };
    std::map<std::string, Kh1Eyes> kh1_eyes;
    std::string eyes_now; // the texture the game model's pattern animation shows as it is drawn
    // `kh1_follow <name> <game clip> <frame> ...`: a `kh1_play` object posed at its motion's frame given for each frame
    // of the game model's clip (from 0; between two, between them) while the game plays it, not on its own clock
    std::map<std::string, std::map<std::string, std::vector<float>>> kh1_follow;
    std::string clip_now; // the game model's joint animation as it is drawn (clip()), and its frame
    float clip_frame = -1.0F;
    // `kh1_area <n>`: its area (the .wdt record, as the collision settings'), whose effects its .bin places start as
    // the area loads (load_kh1_effects); started when the map is first drawn
    int kh1_wdt_area = -1;
    std::vector<Kh1EffectStart> kh1_effects;
    bool kh1_effects_started = false;
    bool fog_said = false;                     // its fog's scale said in the session log
    bool lens_said = false, flat_said = false; // and a long lens's, a view without depth's
    bool depth_said = false;                   // and a view KH2's depth cannot follow
    bool effect_scale_said = false;            // its effects' view scale said in the session log
    std::uint64_t kh1_effects_said = 0;        // its KH1 effects whose first draw the session log has (bit by run)
    bool spot_said = false;                    // a piece of it first seen through, said in the session log
    std::vector<Piece> pieces;                 // BOB, in BAR order
    kh2::MapColor color;                       // its colours and fog (type 0x0e; none: fog off)
    // `fog_limits <least> <most>`: the fog's limits KH2's own events in the room set in place of the map's; none: its
    std::array<float, 2> fog_limits{};
    std::unique_ptr<fx::Effects> effects; // its PAX (type 0x12), its HD pages after the models' pictures
    std::vector<MapEffect> effect_runs;
    std::uint64_t effect_groups = 0; // the groups whose elements were started (and not turned off since)
    // `effect_off <element> ...`: its PAX's elements never started (an exit's portal behind a door Days keeps shut);
    // a KH1 room's: its .dpx's elements, every place the area starts one
    std::vector<std::size_t> effects_off;
    // `kh1_effect_off <key> ...`: a KH1 room's places (the .bin's entry 6, by their key, +8) not started: an effect at
    // a thing the settings leave out (aw00_02's sconces' flames)
    std::vector<std::uint32_t> kh1_effects_off;
    // `kh1_effect_behind <key> ...`: those places' effects drawn before the game's see-through shapes, which write no
    // depth: KH1's haze about al00_01's desert was drawn over Days's sandstorm, standing before it
    std::vector<std::uint32_t> kh1_effects_behind;
    // `kh1_effect_place <key> <element> <x> <y> <z> [size <s>] [over]`: the place of that key and element number
    // started there (the model's axes,
    // the room's units), its turn kept, `size` times as large, drawn over what is drawn (no depth test) with `over`:
    // a room-wide one the stretches spread (nm00_01's fog: its record's place at the square's end, its sheets 1.3 to
    // 8.6 out from it, put by the stretches over twice as much)
    std::vector<Kh1EffectPlacing> kh1_effect_places;
    // `kh1_script_effect <key> ...`: a KH1 room's places its scripts start (the .bin's entry 8, by key, naming its
    // second .dpx's elements, kh1fx/<room>_7.dpx), started with the area's own: aw00_02's ceiling lamps' flames
    std::vector<std::uint32_t> kh1_script_effects;
    std::unique_ptr<fx::Effects> script_effects; // that .dpx
    // its colour collision (COL_: dk::Octree::s_colorTree), faces in the model's axes, KH2 units, in squares of
    // kColorCell on x and z (each face in every square its corners' bounds touch)
    std::vector<kh2::CollisionFace> color_faces;
    std::vector<kh2::CollisionFace> water_faces; // a KH1 room's water (kh1_steps.h is_water), in the room's axes
    // `ground_colour <n>`: the room's ground is the game's own (`game_shapes ... ground`): all that stands in it is in
    // the map's nth ground colour, wherever it is
    int ground_colour = -1;
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> color_cells;
    // the faces of its ID_ feet stand on (`ik`: dk::Octree::intersectLineIk's mask 0x200), the same way
    std::vector<kh2::CollisionFace> ik_faces;
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> ik_cells;
    // the faces a step's effect stands on (dk::Octree::intersectFootPrint: not STEP, and stopping the player or
    // WATER), the same way
    std::vector<kh2::CollisionFace> step_faces;
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> step_cells;
    std::uint64_t groups_now = ~0ULL;             // the groups shown as it was last drawn
    std::vector<PiecePlace> places;               // the placement table's rows drawn
    double ticks = 0.0;                           // KH2 ticks (60 a second) of game time since the map was first drawn
    unsigned ticks_frame = 0;                     // the game frame they were last counted at
    unsigned traced_draws = 0;                    // KHDAYS_TRACE_KH2_PLACES: its draws, every 60th told
    Packet posed;                                 // a piece's packet posed this frame (kept: not made again each one)
    std::vector<std::vector<Packet>> actor_posed; // (each `kh1_actor` place's, all its packets: lit together)
    std::vector<std::vector<Mat>> posed_bones;    // each place's bones this frame
};

} // namespace khdays::kh2_map
