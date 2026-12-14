// KINGDOM HEARTS II's maps drawn in place of Days's room models (kh2_map.h, docs/KH2_MAPS.md).
#include "kh2_map.h"
#include "kh2_collision.h"
#include "kh2_map_fog.h"
#include "kh2_map_parts.h"
#include "kh2_placements.h"

#include <algorithm>
#include <cctype>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "khdays/assets/dds.h"
#include "khdays/assets/kh2_bar.h"
#include "khdays/assets/kh2_map.h"
#include "khdays/assets/kh2_motion.h"
#include "khdays/assets/mesh.h"

#include "../mods/kh2_effects_fit.h" // weapon_camera
#include "../mods/kh2_fx_draw.h" // send_triangle
#include "../mods/kh2_fx_play.h"
#include "../mods/names.h" // khdays_names_model

extern "C" {
#include "../../gfx/character_shadow.h" // khdays_shadow_entry
#include "../../gfx/mips.h"
#include "../../host/app/host.h" // [video] culling (KHDAYS_HOST_NO_CULLING)
#include "../core/rom.h"         // khdays_mods_find
#include "../core/session_log.h"
#include "../mods/texture_levels.h" // khdays_texture_levels_dds
#include "../mods/textures.h"       // khdays_textures_add_info
#include "../scripts/game_link.h" // khdays_link_frame
}
#include "kh2_map_room.h"
#include "kh2_maps_switch.h"

namespace khdays::kh2_map {
namespace {

namespace kh2 = khdays::assets::kh2;
using Mat = std::array<float, 16>; // column-major, as khdays_g3d_matrices gives them
constexpr Mat kIdentity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

constexpr float kDaysPerKh2 = 0.01F;        // KH2's units at Days's: a room rebuilt from a map is its own size so
constexpr float kLongLens = 11.430052F;     // the projection's y scale of a 10 degree view: 1 / tan(5 degrees)
constexpr float kScrollUnit = 268435456.0F; // UVSC: 2^28 the used region a KH2 tick (kn::UVScrollWork)
constexpr float kTexels = 1024.0F * 16.0F;  // s and t over a mod picture: 1024 texels of 1/16 (models.cpp)

struct Corner final {
    float x = 0, y = 0, z = 0; // the room's units, the background's own axes (a piece's: KH2's, in its bone's space)
    int bone = 0;              // (a piece's)
    float s = 0, t = 0;        // over the picture: 0..kTexels its used region
    float r = 0, g = 0, b = 0; // KH2's vertex colour / 128 (1 the colour as it is)
    float a = 1;
    float nx = 0, ny = 0, nz = 0; // a specular packet's normal (model space, as x y z)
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
    std::uint32_t shots = 0; // the `hide_shot` lines that hold it, a bit each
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
};

namespace fx = khdays::kh2_fx;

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
bool takes(const std::vector<int> &textures, int texture)
{
    return textures.empty() || std::find(textures.begin(), textures.end(), texture) != textures.end();
}

// The rest of a part's line: `tex <n> ...` or nothing (`word`: its first word, read already)
bool read_pictures(std::istream &words, const std::string &word, std::vector<int> &textures)
{
    if (word.empty())
        return true;
    for (int n = 0; words >> n;)
        textures.push_back(n);
    return word == "tex" && !textures.empty() && words.eof();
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
};

// One of the map's own effects running (its PAX's element, started with its group: ryj::PAX::start_group)
struct MapEffect final {
    MapEffect(fx::Effects &e, std::size_t element_, std::uint32_t seed)
        : element(element_), run(e.blocks()[e.elements()[element_].block], e.elements()[element_].emitter, seed)
    {
    }
    std::size_t element;
    kh2::EffectInstance run;
    fx::Clock clock;
    std::vector<kh2::EffectDraw> draws;
    kh2::EffectMatrix world{}; // its place in the room, KH2's centimetres (row vectors)
};

// A piece (BOB): its packets (corners in their bones' space), its skeleton and its motions.
struct Piece final {
    std::vector<Packet> packets;
    std::uint32_t opaque_triangles = 0;
    kh2::MotionSkeleton skeleton;
    std::vector<std::shared_ptr<kh2::Motion>> motions; // its motion BAR's, in order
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
    std::array<float, 3> foot{}; // its place, the model's axes (KH2 units)
    std::array<float, 3> light{1.0F, 1.0F, 1.0F}; // that colour (0x80 one)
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
    // `room <map>`: an object's `hide` or `prop` only while the room it stands in is drawn as that map (a `prop`'s own
    // when not given)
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
    // `move_group <group> <from x y z> <to x y z> <turn>`: that group's packets and boxes moved (the collision's
    // settings move its faces the same way)
    std::vector<khdays::assets::days::GroupMove> moves;
    // `stretch <at x> <by>`: the map drawn out along x (the collision's settings stretch its faces the same way)
    std::vector<khdays::assets::days::MapStretch> stretches;
    std::vector<khdays::assets::days::StretchWhole> wholes; // `stretch_whole <box>`: parts moved whole
    std::vector<khdays::assets::days::MapWarp> warps;       // `stretch_warp`: places remapped after the stretches
    // `stretch_tile <texture>[:s|:t|:none] ...`: pictures carried on across a stretch and repeated, each on both ways or one
    // (`:none`: drawn out, though it tiles)
    // (a page of strips: along them alone); bit 0 s, bit 1 t
    std::vector<std::pair<int, int>> stretch_tiles;
    // `stretch_repeat <x0> <y0> <z0> <x1> <y1> <z1> <period>`: parts cut at a stretch's line and repeated across it
    std::vector<MapRepeat> repeats;
    std::vector<MapStill> stills; // `stretch_still`: parts whose pictures stay in their place and size
    std::vector<MapHold> holds;   // `stretch_hold`: parts an axis's lines leave
    std::vector<MapLight> lights; // `stretch_light`: parts lit anew after the stretches
    std::vector<MapEven> evens;   // `stretch_even`: parts drawn out evenly along an axis
    std::vector<MapLay> lays;     // `stretch_lay`: what is along an axis laid anew, a range of it as often as named
    std::vector<MapCopy> copies;  // `copy`: other maps' parts drawn with it
    std::vector<MapPiece> parts;  // `move_part`: parts of it moved and sized, before its stretches
    std::vector<MapHole> holes;   // `hole`: openings cut through its walls, after its stretches
    std::vector<MapMark> marks;   // `keep ... dark`, `tex` or `tint`: the game's shapes drawn by the map itself
    // `prop <part>`, as many as wanted: this model is an object of the game's, not a room: those parts of the map drawn
    // in its place (`to` in the model's own units), while the room it stands in is drawn as that map (or `room`'s)
    bool prop = false;
    std::vector<MapPiece> prop_pieces;
    Mat prop_rest{};          // the game model's first shape's matrix at rest, undone (its joint's place and scale)
    bool prop_placed = false; // this draw's first shape seen: `position` the object's, as its joint moves it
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
    bool groups_said = false; // `groups` given (else `program`'s, else all)
    int program = -1;         // `program <id>`: its groups the BgFlag the area's map program sets (kh2map/<name>.ard)
    bool loaded = false, failed = false;
    std::vector<Packet> background;
    kh2::DrawOctree octree;
    std::vector<std::size_t> packet_entry;      // the draw entry listing each packet
    std::vector<int> shadow_entries;            // each draw entry's in this list's shadows (khdays_shadow_entry)
    std::vector<int> packet_shadow;             // each packet's entry's (the background's draw, by packet)
    std::vector<int> alpha_packets;             // the alpha pass's packets, in KH2's order (by index)
    // the background as a mesh the card keeps (g3d.h KhdaysG3dBatch), each packet's first triangle in it
    std::uint32_t mesh = 0;
    bool mesh_tried = false;
    std::vector<std::uint32_t> mesh_first;
    std::vector<char> shown_entries;            // this frame's (kept: not made again each frame)
    std::array<bool, 64> linked_shown{};        // each `group` model's group as last shown (said when it changes)
    std::vector<std::vector<Packet>> skies;     // SK0, SK1: drawn around the camera
    std::vector<std::string> sky_names;         // each one's (SK0 never fogged)
    bool fog_said = false;                      // its fog's scale said in the session log
    bool lens_said = false, flat_said = false;  // and a long lens's, a view without depth's
    bool depth_said = false;                    // and a view KH2's depth cannot follow
    bool effect_scale_said = false;             // its effects' view scale said in the session log
    bool spot_said = false;                     // a piece of it first seen through, said in the session log
    std::vector<Piece> pieces;                  // BOB, in BAR order
    kh2::MapColor color;                        // its colours and fog (type 0x0e; none: fog off)
    std::unique_ptr<fx::Effects> effects;       // its PAX (type 0x12), its HD pages after the models' pictures
    std::vector<MapEffect> effect_runs;
    std::uint64_t effect_groups = 0; // the groups whose elements were started (and not turned off since)
    // `effect_off <element> ...`: its PAX's elements never started (an exit's portal behind a door Days keeps shut)
    std::vector<std::size_t> effects_off;
    // its colour collision (COL_: dk::Octree::s_colorTree), faces in the model's axes, KH2 units, in squares of
    // kColorCell on x and z (each face in every square its corners' bounds touch)
    std::vector<kh2::CollisionFace> color_faces;
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> color_cells;
    // the faces of its ID_ feet stand on (`ik`: dk::Octree::intersectLineIk's mask 0x200), the same way
    std::vector<kh2::CollisionFace> ik_faces;
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> ik_cells;
    // the faces a step's effect stands on (dk::Octree::intersectFootPrint: not STEP, and stopping the player or
    // WATER), the same way
    std::vector<kh2::CollisionFace> step_faces;
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> step_cells;
    std::uint64_t groups_now = ~0ULL;          // the groups shown as it was last drawn
    std::vector<PiecePlace> places;            // the placement table's rows drawn
    double ticks = 0.0;                        // KH2 ticks (60 a second) of game time since the map was first drawn
    unsigned ticks_frame = 0;                  // the game frame they were last counted at
    Packet posed;                              // a piece's packet posed this frame (kept: not made again each one)
    std::vector<std::vector<Mat>> posed_bones; // each place's bones this frame
};

std::unordered_map<std::string, std::unique_ptr<Map>> maps; // by the game model's file@offset; null: none
Map *drawing = nullptr;
// the game frame a KH2 map was last drawn in; by map file, each group a `group` model names, the frame that model was
// last drawn in (0: never), its bit then shown while it was drawn in this frame or the last (drawn before or after the
// map); another map's groups of the same number are its own
unsigned map_frame = 0;
// said in the session log: the map's room model draws begun since the map was last drawn (one with no shape of the
// game's draws no map), and how many gaps were said
unsigned begun_undrawn = 0;
unsigned gaps_said = 0;
// the room model's matrix as the game gave it when the draw began
Mat begun_game{};
std::unordered_map<std::string, std::array<unsigned, 64>> group_frame;
std::unordered_map<std::string, std::array<bool, 64>> group_linked;
Mat position{}, projection{};
// the map drawn last, for the light colours: its room's units into the world (draw_to_world) as its draw began and as
// the map was drawn
const Map *lit_map = nullptr;
Mat begun_world{}, room_world{};
// a cutscene's room as the game draws it: its turn and shift from where the room stands (khdays_kh2_map_cutscene_room)
Mat cutscene_room = kIdentity;
unsigned cutscene_room_frame = 0;
// the camera a map was last drawn with: its eye in Days's world (the game's camera matrix inverted), the game frame
std::array<float, 3> drawn_eye{};
unsigned drawn_eye_frame = 0;
std::vector<std::uint32_t> ik_seen;   // (ik_ray's)
constexpr float kColorCell = 1000.0F; // KH2 units
constexpr std::uint32_t kSurfaceWater = 5U; // dk::ATTR_BIT's KIND_WATER

std::uint64_t cell_key(int x, int z)
{
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) | static_cast<std::uint32_t>(z);
}

// Each face of `faces` put in every square of kColorCell its corners' bounds on x and z touch
void bin_faces(const std::vector<kh2::CollisionFace> &faces,
               std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> &cells)
{
    for (std::size_t f = 0; f < faces.size(); ++f) {
        const auto &c = faces[f].corners;
        const float x0 = std::min({c[0][0], c[1][0], c[2][0]}), x1 = std::max({c[0][0], c[1][0], c[2][0]});
        const float z0 = std::min({c[0][2], c[1][2], c[2][2]}), z1 = std::max({c[0][2], c[1][2], c[2][2]});
        for (int x = static_cast<int>(std::floor(x0 / kColorCell)); x <= static_cast<int>(std::floor(x1 / kColorCell));
             ++x)
            for (int z = static_cast<int>(std::floor(z0 / kColorCell));
                 z <= static_cast<int>(std::floor(z1 / kColorCell)); ++z)
                cells[cell_key(x, z)].push_back(static_cast<std::uint32_t>(f));
    }
}

// the fog of the map drawn last (frame_package.h kh2_fog) and the game frame it was drawn in
std::array<float, 8> fog{};
unsigned fog_frame = 0;
// KH2's spot (frame_package.h kh2_spot) of the map drawn last and the game frame it was drawn in
std::array<float, 4> spot{};
unsigned spot_frame = 0;
// KH2's near and far planes (frame_package.h kh2_depth) of the map drawn last and the game frame it was drawn in
std::array<float, 4> depth_planes{}; // khdays_kh2_depth_line's
unsigned depth_frame = 0;

// The near plane, in KH2's units, KH2 draws area `name` (a map's file name: its world's two letters, then its area)
// with: kn::Projection::set (0xd9370) raises its near (1) to g_NearHosei, which dk::Area::start (0x43200) sets by
// 1000 x the world (WORLD::table 0x7e95d8: zz, es, tt ... eh) + the area. 3001 (di01) keeps the camera it had there
// (g_EventPatch, no kn::Camera::init): 4, the most areas' (assumed). A name of no world: 4.
float kh2_near_of(const std::string &file)
{
    static constexpr const char *kWorlds[] = {"zz", "es", "tt", "di", "hb", "bb", "he", "al", "mu", "po",
                                              "lk", "lm", "dc", "wi", "nm", "wm", "ca", "tr", "eh"};
    const std::string stem = std::filesystem::path(file).stem().string();
    int world = -1;
    for (int i = 0; i < 19 && stem.size() >= 4; ++i)
        if (std::tolower(static_cast<unsigned char>(stem[0])) == kWorlds[i][0] &&
            std::tolower(static_cast<unsigned char>(stem[1])) == kWorlds[i][1])
            world = i;
    if (world < 0 || std::isdigit(static_cast<unsigned char>(stem[2])) == 0 ||
        std::isdigit(static_cast<unsigned char>(stem[3])) == 0)
        return 4.0F;
    const int v = 1000 * world + (stem[2] - '0') * 10 + (stem[3] - '0');
    switch (v) {
    case 18029: return 12.0F;
    case 18017:
    case 18006:
    case 18004:
    case 8007:
    case 7010: return 16.0F;
    case 7014:
    case 6003: return 32.0F;
    case 18028:
    case 18027:
    case 18023:
    case 18018:
    case 18016:
    case 18012:
    case 18011:
    case 18010:
    case 14001:
    case 4027:
    case 4001:
    case 2014:
    case 2005:
    case 2004: return 8.0F;
    default: return 4.0F;
    }
}

Mat mul(const Mat &a, const Mat &b) // a * b as column vectors: b first, then a
{
    Mat out{};
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) {
            float sum = 0.0F;
            for (int k = 0; k < 4; ++k)
                sum += a[static_cast<std::size_t>(k * 4 + r)] * b[static_cast<std::size_t>(c * 4 + k)];
            out[static_cast<std::size_t>(c * 4 + r)] = sum;
        }
    return out;
}

// A UTF-8 path (the mods' finder's) as the file system's (model_parts.h u8)
std::filesystem::path u8(const std::string &path)
{
    return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

std::vector<std::uint8_t> read_mod_file(const std::string &relative, std::string &path_out)
{
    char path[512];
    if (!khdays_mods_find(relative.c_str(), path, static_cast<int>(sizeof(path))))
        return {};
    path_out = path;
    std::ifstream in(u8(path), std::ios::binary);
    return {(std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()};
}

// `lay <along> <up> [<from> <to>]` (KeptShape::lay): its lengths, then the part of the picture when said
bool parse_lay(std::istream &words, std::array<float, 4> &lay)
{
    if (!(words >> lay[0] >> lay[1]) || lay[0] <= 0.0F || lay[1] <= 0.0F)
        return false;
    const auto at = words.tellg();
    float from = 0.0F, to = 0.0F;
    if (words >> from >> to) {
        lay[2] = from, lay[3] = to;
        return from >= 0.0F && from < to && to <= 1.0F;
    }
    words.clear();
    words.seekg(at);
    return true;
}

// The settings: `map <file>`, `groups <mask>` (hexadecimal: bit n group n, as the area's BgFlag), `hide`
std::unique_ptr<Map> read_settings(const std::string &name)
{
    std::string path;
    const auto bytes = read_mod_file("graphics/" + name + ".kh2map.txt", path);
    if (bytes.empty())
        return nullptr;
    auto map = std::make_unique<Map>();
    std::istringstream lines(std::string(bytes.begin(), bytes.end()));
    std::string line;
    int number = 0;
    while (std::getline(lines, line)) {
        ++number;
        if (const auto hash = line.find('#'); hash != std::string::npos)
            line.erase(hash);
        std::istringstream words(line);
        std::string word, value;
        if (!(words >> word))
            continue;
        if (word == "glow") {
            map->glow = true;
        } else if (word == "effect_off") {
            std::size_t element = 0;
            const std::size_t before = map->effects_off.size();
            while (words >> element)
                map->effects_off.push_back(element);
            if (map->effects_off.size() == before || !words.eof())
                khdays_log("kh2 map: %s line %d: write `effect_off <element> ...` (its PAX's element numbers); the "
                           "elements before a word that is none kept off",
                           path.c_str(), number);
        } else if (word == "hide") {
            map->hide = true;
        } else if (word == "room" && (words >> value)) {
            map->room_map = value;
        } else if (word == "keep" && (words >> value)) {
            KeptShape kept{value, {}};
            bool read = true;
            for (std::string option; read && words >> option;) {
                if (option == "shift")
                    read = static_cast<bool>(words >> kept.shift[0] >> kept.shift[1] >> kept.shift[2]);
                else if (option == "dark")
                    read = static_cast<bool>(words >> kept.dark[0] >> kept.dark[1]) && kept.dark[1] > kept.dark[0];
                else if (option == "tex")
                    read = static_cast<bool>(words >> kept.texture) && kept.texture >= 0;
                else if (option == "tint")
                    read = static_cast<bool>(words >> kept.tint[0] >> kept.tint[1] >> kept.tint[2]);
                else if (option == "snap")
                    read = static_cast<bool>(words >> kept.snap) && kept.snap >= 0.0F && kept.snap < 0.5F;
                else if (option == "picture")
                    read = static_cast<bool>(words >> kept.picture);
                else if (option == "lay")
                    read = parse_lay(words, kept.lay);
                else if (option == "box")
                    read = kept.boxed = static_cast<bool>(words >> kept.box[0] >> kept.box[1] >> kept.box[2] >>
                                                          kept.box[3] >> kept.box[4] >> kept.box[5]);
                else
                    read = false;
            }
            if (read)
                map->keep.push_back(kept);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `keep <shape> [shift <x> <y> <z>] [box <x0> <y0> <z0> <x1> <y1> "
                    "<z1>] [dark <full> <none>] [tex <n>] [tint <r> <g> <b>] [snap <0 to 0.5>] [picture <file>] "
                    "[lay <along> <up> [<from> <to>]]` (the room's units; a lay's lengths over 0, from under to, both "
                    "0 to 1); %s not kept",
                    path.c_str(), number, value.c_str());
        } else if (word == "room_frame") {
            std::array<double, 5> f{};
            if (words >> f[0] >> f[1] >> f[2] >> f[3] >> f[4] && f[0] > 0.0) {
                map->room_frame = f;
                map->room_framed = true;
            } else {
                khdays_log("kh2 map: %s line %d: write `room_frame <scale> <turn degrees> <x> <y> <z>`; the map "
                           "drawn unmoved",
                           path.c_str(), number);
            }
        } else if (word == "hide_faces") {
            MapHide h;
            bool good = read_box(words, h.box);
            std::string next;
            if (good && words >> next && next != "tex") {
                std::istringstream first(next);
                good = first >> h.facing[0] && words >> h.facing[1] >> h.facing[2];
                next.clear();
                words >> next;
            }
            if (good && read_pictures(words, next, h.textures))
                map->hides.push_back(h);
            else
                khdays_log("kh2 map: %s line %d: write `hide_faces <x0> <y0> <z0> <x1> <y1> <z1> [<facing x y z>] [tex "
                           "<n> ...]` (the map's units); nothing hidden by it",
                           path.c_str(), number);
        } else if (word == "hide_shot") {
            MapShot shot;
            bool good = read_box(words, shot.camera) && read_box(words, shot.box);
            std::string next;
            if (good)
                words >> next;
            if (good && read_pictures(words, next, shot.textures) && map->shots.size() < kShotsMost)
                map->shots.push_back(shot);
            else
                khdays_log("kh2 map: %s line %d: write `hide_shot <camera x0> <y0> <z0> <x1> <y1> <z1> <x0> <y0> <z0> "
                           "<x1> <y1> <z1> [tex <n> ...]` (the map's units; at most %zu lines); nothing hidden by it",
                           path.c_str(), number, kShotsMost);
        } else if (word == "shot_rise") {
            ShotRise rise;
            if (words >> value && (value == "x" || value == "y" || value == "z") && read_box(words, rise.camera) &&
                words >> rise.low >> rise.high) {
                rise.axis = value[0] - 'x';
                map->climbs.push_back(rise);
            } else {
                khdays_log(
                    "kh2 map: %s line %d: write `shot_rise <x|y|z> <camera x0> <y0> <z0> <x1> <y1> <z1> <by at its "
                    "low end> <by at its high end>` (the room's units); not raised by it",
                    path.c_str(), number);
            }
        } else if (word == "scene_rise") {
            SceneRise rise;
            if (words >> rise.at >> rise.by)
                map->rises.push_back(rise);
            else
                khdays_log("kh2 map: %s line %d: write `scene_rise <placed y> <by>` (Days's units: the height a "
                           "cutscene puts the room model at, how much higher the map is drawn there); not raised by it",
                           path.c_str(), number);
        } else if (word == "map_frame") {
            std::string rest;
            std::getline(words, rest);
            if (khdays::assets::days::parse_map_frame(rest, &map->frame)) {
                map->map_framed = true;
                map->room_framed = true;
            } else {
                khdays_log("kh2 map: %s line %d: write `map_frame <scale x y z> <yaw> <pitch> <roll> <x> <y> <z>`, "
                           "the scales above 0; its room_frame kept",
                           path.c_str(), number);
            }
        } else if (word == "group" && (words >> value)) {
            char *end = nullptr;
            const long n = std::strtol(value.c_str(), &end, 10);
            std::string option;
            const bool unscrolled = (words >> option) && option == "unscrolled";
            if (end != value.c_str() && *end == '\0' && n >= 0 && n < 64 && (option.empty() || unscrolled)) {
                map->group = static_cast<int>(n);
                map->unscrolled = map->unscrolled || unscrolled;
                map->links.emplace_back(map->file, static_cast<int>(n));
            } else {
                khdays_log("kh2 map: %s line %d: write `group <n> [unscrolled]`, a group from 0 to 63", path.c_str(),
                           number);
            }
        } else if (word == "map" && (words >> value)) {
            map->file = value;
        } else if (word == "program" && (words >> value)) {
            char *end = nullptr;
            map->program = static_cast<int>(std::strtol(value.c_str(), &end, 16));
            if (end == value.c_str() || *end != '\0' || map->program < 0)
                khdays_log("kh2 map: %s line %d: write `program <id>` in hexadecimal (an area map program)",
                           path.c_str(), number),
                    map->program = -1;
        } else if (word == "groups" && (words >> value)) {
            char *end = nullptr;
            map->groups_said = true;
            map->groups = std::strtoull(value.c_str(), &end, 16);
            if (end == value.c_str() || *end != '\0')
                khdays_log("kh2 map: %s line %d: write `groups <mask>` in hexadecimal (bit n group n); all shown",
                           path.c_str(), number),
                    map->groups = ~0ULL;
        } else if (word == "ride_groups") {
            std::array<std::string, 3> masks;
            bool good = static_cast<bool>(words >> masks[0] >> masks[1] >> masks[2]);
            for (std::size_t k = 0; good && k < 3; ++k) {
                char *end = nullptr;
                map->ride_groups[k] = std::strtoull(masks[k].c_str(), &end, 16);
                good = end != masks[k].c_str() && *end == '\0';
            }
            map->ride = good;
            if (!good)
                khdays_log("kh2 map: %s line %d: write `ride_groups <before> <riding> <after>`, three masks in "
                           "hexadecimal (bit n group n); `groups` shown throughout",
                           path.c_str(), number);
        } else if (word == "ride_length") {
            if (!(words >> map->ride_length) || map->ride_length <= 0.0F) {
                map->ride_length = 0.0F;
                khdays_log("kh2 map: %s line %d: write `ride_length <n>`, above 0", path.c_str(), number);
            }
        } else if (word == "ride_switch") {
            float ticks = -1.0F;
            std::string mask;
            char *end = nullptr;
            std::uint64_t groups = 0;
            const bool good = (words >> ticks >> mask) && ticks >= 0.0F &&
                              ((groups = std::strtoull(mask.c_str(), &end, 16)), end != mask.c_str() && *end == '\0');
            if (good) {
                map->ride_switches.emplace_back(ticks, groups);
                std::sort(map->ride_switches.begin(), map->ride_switches.end());
            } else {
                khdays_log("kh2 map: %s line %d: write `ride_switch <at> <mask>` (the mask in hexadecimal); not "
                           "switched",
                           path.c_str(), number);
            }
        } else if (word == "ride_restart") {
            int group = -1;
            float ticks = -1.0F;
            if ((words >> group >> ticks) && group >= 0 && group < 64 && ticks >= 0.0F)
                map->ride_restarts.emplace_back(group, ticks);
            else
                khdays_log("kh2 map: %s line %d: write `ride_restart <group 0-63> <at>` (in the ride); not restarted",
                           path.c_str(), number);
        } else if (word == "ride_object") {
            RideObject o;
            bool good = static_cast<bool>(words >> o.model >> o.motions >> o.motion);
            std::string option;
            while (good && words >> option) {
                if (option == "at")
                    good = static_cast<bool>(words >> o.at[0] >> o.at[1] >> o.at[2]);
                else if (option == "fade")
                    good = (words >> o.fade) && o.fade >= 0.0F;
                else if (option == "from")
                    good = (words >> o.from) && o.from >= 0.0F;
                else if (option == "until")
                    good = (words >> o.until) && o.until >= 0.0F;
                else if (option == "play")
                    good = (words >> o.play_from >> o.play_until) && o.play_from >= 0.0F && o.play_until > o.play_from;
                else if (option == "hide_part")
                    good = (words >> o.hide_part) && o.hide_part >= 0 && o.hide_part < 32;
                else if (option == "fade_out")
                    good = (words >> o.fade_out) && o.fade_out >= 0.0F;
                else
                    good = false;
            }
            if (good)
                map->ride_objects.push_back(std::move(o));
            else
                khdays_log(
                    "kh2 map: %s line %d: write `ride_object <model> <motion set or -> <motion id> [at <x> <y> "
                    "<z>] [from <at>] [until <at>] [play <at> <at>] [fade <length>] [hide_part <n>] [fade_out <KH2 "
                    "ticks>]` (its place in KH2's world and units, the rest in the ride's); not drawn",
                    path.c_str(), number);
        } else if (word == "move_group") {
            std::string rest;
            std::getline(words, rest);
            khdays::assets::days::GroupMove m;
            if (khdays::assets::days::parse_group_move(rest, &m))
                map->moves.push_back(m);
            else
                khdays_log("kh2 map: %s line %d: write `move_group <group 0-63> <from x y z> <to x y z> <turn "
                           "degrees>` (the room's units); not moved",
                           path.c_str(), number);
        } else if (word == "stretch") {
            std::string rest;
            std::getline(words, rest);
            khdays::assets::days::MapStretch m;
            if (khdays::assets::days::parse_map_stretch(rest, &m))
                map->stretches.push_back(m);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `stretch [x|y|z] <at> <by> [over <length>] [drawn]` (the room's units; "
                    "`by` not 0); not stretched",
                    path.c_str(), number);
        } else if (word == "copy") {
            MapCopy c;
            if (words >> c.file && read_piece(words, c.piece) && !c.piece.joined)
                map->copies.push_back(c);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `copy <map> <x0> <y0> <z0> <x1> <y1> <z1> <from x y z> <to x y z> "
                    "<turn degrees> [scale <x> <y> <z>] [cut] [cutscene] [light] [apart <x> <z> ...] "
                    "[fade <x y z> <x y z>] [tex <n> ...]` (the maps' units; sizes not 0, below 0 mirrored); nothing copied",
                    path.c_str(), number);
        } else if (word == "move_part") {
            MapPiece piece;
            if (read_piece(words, piece) && !piece.cut && !piece.cutscene && !piece.light)
                map->parts.push_back(piece);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `move_part <x0> <y0> <z0> <x1> <y1> <z1> <from x y z> <to x y z> "
                    "<turn degrees> [scale <x> <y> <z>] [joined [apart <x> <z> ...]] [tex <n> ...]` (the map's "
                    "units; sizes not 0, below 0 mirrored); not moved",
                    path.c_str(), number);
        } else if (word == "hole") {
            MapHole hole;
            if (read_hole(words, hole))
                map->holes.push_back(hole);
            else
                khdays_log("kh2 map: %s line %d: write `hole <x|z> <x0> <y0> <z0> <x1> <y1> <z1>` (the way through, "
                           "the map's units); no opening made",
                           path.c_str(), number);
        } else if (word == "prop") {
            map->prop = true;
            if (!read_piece(words, map->prop_pieces.emplace_back()) || map->prop_pieces.back().cutscene ||
                map->prop_pieces.back().joined || map->prop_pieces.back().light) {
                khdays_log(
                    "kh2 map: %s line %d: write `prop <x0> <y0> <z0> <x1> <y1> <z1> <from x y z> <to x y "
                    "z> <turn degrees> [scale <x> <y> <z>] [cut] [tex <n> ...]` (the map's units, `to` the model's); "
                    "the game's model drawn",
                    path.c_str(), number);
                return nullptr;
            }
        } else if (word == "stretch_scale" || word == "stretch_warp" || word == "stretch_rise") {
            std::string rest;
            std::getline(words, rest);
            khdays::assets::days::MapStretch m;
            khdays::assets::days::MapWarp w;
            if (word == "stretch_scale" && khdays::assets::days::parse_map_scale(rest, &m))
                map->stretches.push_back(m);
            else if ((word == "stretch_warp" && khdays::assets::days::parse_map_warp(rest, &w)) ||
                     (word == "stretch_rise" && khdays::assets::days::parse_map_rise(rest, &w)))
                map->warps.push_back(w);
            else
                khdays_log("kh2 map: %s line %d: write `stretch_scale <x|z> <factor> <about>`, `stretch_warp <axis> "
                           "<across> <lo> <hi> <falloff> <from> <to> <from> <to> ...` or `stretch_rise <axis> <across> "
                           "<lo> <hi> <falloff> <at> <up> <at> <up> ...` (the room's units); left out",
                           path.c_str(), number);
        } else if (word == "stretch_tile") {
            for (std::string item; words >> item;) {
                std::pair<int, int> tile;
                if (read_ways(item, true, tile))
                    map->stretch_tiles.push_back(tile);
                else
                    khdays_log("kh2 map: %s line %d: write `stretch_tile <texture>[:s|:t|:none] ...`; %s left out",
                               path.c_str(), number, item.c_str());
            }
        } else if (word == "stretch_still") {
            MapStill still;
            if (read_still(words, still))
                map->stills.push_back(still);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `stretch_still <x0> <y0> <z0> <x1> <y1> <z1> tex <n>[:s|:t] ...` "
                    "(the map's units); stretched as the rest",
                    path.c_str(), number);
        } else if (word == "stretch_repeat") {
            MapRepeat r;
            const bool read = read_box(words, r.box) && words >> r.period && r.period > 0.0F;
            std::string next;
            words >> next;
            bool fine = true;
            if (next == "x" || next == "y" || next == "z") {
                r.axis = next[0] - 'x';
                next.clear();
                words >> next;
                if (next == "at") {
                    fine = static_cast<bool>(words >> r.at);
                    next.clear();
                    words >> next;
                }
                if (next == "from") {
                    fine = fine && static_cast<bool>(words >> r.from);
                    next.clear();
                    words >> next;
                }
            }
            if (read && fine && read_pictures(words, next, r.textures))
                map->repeats.push_back(r);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `stretch_repeat <x0> <y0> <z0> <x1> <y1> <z1> <period> "
                    "[x|y|z [at <place>] [from <place>]] [tex <n> ...]` (the map's units); stretched as the rest",
                    path.c_str(), number);
        } else if (word == "stretch_hold") {
            MapHold h;
            std::string axis, next;
            const bool read = words >> axis && (axis == "x" || axis == "y" || axis == "z") && read_box(words, h.box);
            h.axis = read ? axis[0] - 'x' : 1;
            words >> next;
            if (read && read_pictures(words, next, h.textures))
                map->holds.push_back(h);
            else
                khdays_log("kh2 map: %s line %d: write `stretch_hold <x|y|z> <x0> <y0> <z0> <x1> <y1> <z1> [tex <n> "
                           "...]` (the map's units); stretched as the rest",
                           path.c_str(), number);
        } else if (word == "stretch_light") {
            MapLight l;
            std::string next, axis;
            bool read = read_box(words, l.box);
            words >> next;
            if (read && next == "mirror") {
                read = words >> axis >> l.across && (axis == "x" || axis == "y" || axis == "z");
                l.mirror = axis == "x" ? 0 : axis == "y" ? 1 : 2;
                next.clear();
                words >> next;
            }
            if (read && read_pictures(words, next, l.textures))
                map->lights.push_back(l);
            else
                khdays_log("kh2 map: %s line %d: write `stretch_light <x0> <y0> <z0> <x1> <y1> <z1> [mirror <x|y|z> "
                           "<at>] [tex <n> ...]` (the map's units); lit as its own pieces",
                           path.c_str(), number);
        } else if (word == "stretch_even") {
            MapEven e;
            std::string axis, next;
            const bool read = words >> axis && (axis == "x" || axis == "z") && read_box(words, e.box);
            e.axis = axis == "x" ? 0 : 2;
            words >> next;
            const auto a = static_cast<std::size_t>(e.axis);
            if (read && e.box[a + 3] > e.box[a] && read_pictures(words, next, e.textures))
                map->evens.push_back(e);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `stretch_even <x|z> <x0> <y0> <z0> <x1> <y1> <z1> [tex <n> ...]` "
                    "(the map's units); stretched as the rest",
                    path.c_str(), number);
        } else if (word == "stretch_lay") {
            MapLay lay;
            if (read_lay(words, lay))
                map->lays.push_back(lay);
            else
                khdays_log("kh2 map: %s line %d: write `stretch_lay <x|z> <x0> <y0> <z0> <x1> <y1> <z1> <from> <to> "
                           "[<from> <to> ...] [across <from> <to> ...] [arch <at> <y> <at> <y> ...] [follow <y>] "
                           "[light] [tex <n> ...]` (the map's units, the first range's start under the last one's "
                           "end); stretched as the rest",
                           path.c_str(), number);
        } else if (word == "stretch_whole") {
            std::string rest;
            std::getline(words, rest);
            khdays::assets::days::StretchWhole w;
            if (khdays::assets::days::parse_stretch_whole(rest, &w))
                map->wholes.push_back(w);
            else
                khdays_log("kh2 map: %s line %d: write `stretch_whole <x0> <y0> <z0> <x1> <y1> <z1>` (the room's "
                           "units); stretched as the rest",
                           path.c_str(), number);
        } else {
            khdays_log(
                "kh2 map: %s line %d: `%s` not known; write `map <file>`, `groups <mask>`, `hide`, `group <n>`, "
                "`room <map>`, `keep <shape>`, `ride_groups`, `ride_object`, `move_group <group> <from x y z> <to x y z> "
                "<turn>`, `stretch [x|y|z] <at> <by> [over <length>] [drawn]`, `stretch_whole <box>`, "
                "`stretch_still <box> tex <n> ...`, `copy <map> <part>`, `move_part <part>`, "
                "`hole <x|z> <box>`, `prop <part>` (a part: `<box> <from> <to> <turn> [scale <x> <y> <z>] [cut] [tex "
                "<n> ...]`), `room_frame <scale> "
                "<turn> <x> <y> <z>`, `map_frame <scale x y z> <yaw> <pitch> <roll> <x> <y> <z>` or "
                "`hide_faces <x0> <y0> <z0> <x1> <y1> <z1> [<facing x y z>] [tex <n> ...]`, `hide_shot <camera box> "
                "<box> [tex <n> ...]`, `scene_rise <placed y> <by>`, `shot_rise <x|y|z> <camera box> <by> <by>`",
                path.c_str(), number, word.c_str());
        }
    }
    if (map->group >= 0) {
        for (const auto &[file, g] : map->links) {
            if (file.empty()) {
                khdays_log("kh2 map: %s links group %d to no map; write `map kh2map/<name>.map` before its `group` "
                           "line (the map whose group it is); the game's model drawn",
                           path.c_str(), g);
                return nullptr;
            }
            group_linked[file][static_cast<std::size_t>(g)] = true;
        }
        return map;
    }
    if (!map->hide && map->file.empty()) {
        khdays_log("kh2 map: %s names no map; write `map kh2map/<name>.map` (or `hide`); the game's model drawn",
                   path.c_str());
        return nullptr;
    }
    return map;
}

// A picture of the map registered as a texture the port draws (textures.h), its smaller copies made. The PC's HD
// pictures hold full-range alpha (tt08's: every opaque one 255 throughout, not the PS2's 0x80), so a texel's alpha is
// used as it is (the PS3 build's setTextureAlphaDoubleEnable is for PS2-range pictures). For the opaque pass its
// texels then solid or gone as KH2's alpha test there leaves them (TEST 0x5010d: As greater than 16 of 128, As the
// texel's / 255 times the vertices' `vertex_alpha`); for the alpha pass (`vertex_alpha` 0) blended.
// -1 when it cannot be had.
// `mark` (KH2's glare 3: kn::send_BG_KICK marks the texels whose HD alpha is over 0x80): those texels drawn take the
// alpha 255, the others drawn 254 at most (as solid), for the glow's shader (g3d_polygon.hlsli glow_at).
int register_picture(const std::string &key, const khdays::assets::DecodedTexture &picture, int vertex_alpha,
                     bool mark = false)
{
    const auto w = static_cast<std::uint32_t>(picture.width), h = static_cast<std::uint32_t>(picture.height);
    const std::size_t bytes = picture.rgba.size();
    auto *texels = static_cast<std::uint8_t *>(std::malloc(bytes + std::size_t{khdays_mips_words(w, h)} * 4U));
    if (texels == nullptr)
        return -1;
    std::memcpy(texels, picture.rgba.data(), bytes);
    for (std::size_t i = 3; i < bytes; i += 4) {
        const int raw = texels[i];
        int a = vertex_alpha <= 0 ? raw : raw * vertex_alpha > 16 * 255 ? 255 : 0;
        if (mark)
            a = raw > 0x80 ? (a > 0 ? 255 : 0) : std::min(a, 254);
        texels[i] = static_cast<std::uint8_t>(a);
    }
    // kept for as long as the port runs: the renderer reads it from any thread
    const int id = khdays_textures_add_info(
        key.c_str(), picture.width, picture.height, reinterpret_cast<const std::uint32_t *>(texels),
        KHDAYS_REPLACEMENT_ON_DEMAND | KHDAYS_REPLACEMENT_SMALLER | KHDAYS_REPLACEMENT_KH2);
    if (id < 0) {
        std::free(texels);
        return -1;
    }
    khdays_mips_make(texels, w, h, texels + bytes);
    return id;
}

// The same for a picture kept as its file holds it, on the card (texture_levels.h): its levels its file's alone
// (KH2's), KH2's alpha test made there with `vertex_alpha` (g3d_atlas.hlsli atlas_passes), one copy on the card
// for every vertex alpha and mark.
int register_levels(const std::string &key, const KhdaysTextureBlocks *levels, int vertex_alpha, bool mark = false)
{
    return khdays_textures_add_blocks(key.c_str(), levels, 0,
                                      static_cast<std::uint32_t>(std::clamp(vertex_alpha, 0, 255)) |
                                          (mark ? KHDAYS_KEY_GLARE : 0u));
}

// A map's HD picture at `found` (khdays_mods_find's): kept as its file holds it where it can be (`levels`), else
// read as RGBA (`texture`); throws when it cannot be read.
void read_map_picture(const char *found, const KhdaysTextureBlocks *&levels, khdays::assets::DecodedTexture &texture)
{
    levels = khdays_texture_levels_dds(found, nullptr, 0);
    if (levels == nullptr)
        texture = khdays::assets::read_dds(u8(found));
}

// A model of the map (the background or a sky) made into packets: its triangles at the room's size, each
// packet's picture by its texture's HD picture (-N.dds beside the map, in a folder of its name up to its first dot).
// `wanted`: the groups of those with a triangle that may reach a part's box alone (the others' pictures not read)
std::vector<Packet> make_packets(const std::vector<std::uint8_t> &data, const kh2::MapFile &file,
                                 const kh2::MapPart &part, const std::string &pictures, std::string &report,
                                 std::size_t number = 0, const std::unordered_map<int, int> *glare = nullptr,
                                 const std::vector<const MapPiece *> &wanted = {})
{
    // a piece (an object model): its corners left in their bones' space and KH2's units, posed each frame; its
    // groups translucent or added by their attribute (kn::ModelSKLRAWAttribute bits 1 and 27)
    const bool piece = part.name == "BOB";
    const auto model = kh2::read_model(data.data(), data.size(), file.entries[part.model_entry].offset);
    const auto textures = kh2::read_textures(data.data(), data.size(), file.entries[part.texture_entry].offset);
    struct Picture final {
        khdays::assets::DecodedTexture texture;
        const KhdaysTextureBlocks *levels = nullptr; // (kept as its file holds it: texture_levels.h)
        bool loaded = false;
        int glare = 1;                    // its HD picture's (the map's assets.txt; 1 when not said: none)
        std::unordered_map<int, int> ids; // by register_picture's vertex alpha (0 the alpha pass's)
    };
    std::unordered_map<int, Picture> by_texture;
    int missing = 0;
    std::uint32_t alpha_triangles = 0;
    std::vector<Packet> packets;
    packets.reserve(model.groups.size());
    const auto reaches = [](const kh2::Group &group, const MapPiece &piece_wanted) {
        return piece_wanted.takes(group.texture) &&
               std::any_of(group.triangles.begin(), group.triangles.end(), [&](const kh2::Triangle &t) {
                   for (std::size_t a = 0; a < 3; ++a) {
                       const auto v = [&](std::size_t c) { return t.corners[c].position[a] * kDaysPerKh2; };
                       if (std::max({v(0), v(1), v(2)}) < piece_wanted.box[a] ||
                           std::min({v(0), v(1), v(2)}) > piece_wanted.box[a + 3])
                           return false;
                   }
                   return true;
               });
    };
    for (const kh2::Group &group : model.groups) {
        if (!wanted.empty() &&
            std::none_of(wanted.begin(), wanted.end(), [&](const MapPiece *w) { return reaches(group, *w); }))
            continue;
        Packet packet;
        packet.alpha = piece ? (group.attribute & 0x2u) != 0 || (group.attribute & 0x8000000u) != 0 : group.transparent;
        packet.part = piece ? static_cast<int>((group.attribute >> 6) & 31u) : -1;
        packet.gs_alpha = piece                            ? ((group.attribute & 0x8000000u) != 0 ? 0x48u : 0x44u)
                          : (group.uv_option & 0x40u) != 0 ? 0x48u
                          : (group.uv_option & 0x80u) != 0 ? 0x42u
                                                           : 0x44u;
        if (packet.alpha) {
            packet.first = alpha_triangles;
            alpha_triangles += static_cast<std::uint32_t>(group.triangles.size());
        }
        // the opaque pass's alpha test takes the vertices' alpha in (one in all of a packet's on tt08): the least
        int vertex_alpha = 255;
        for (const kh2::Triangle &t : group.triangles)
            for (const kh2::Vertex &v : t.corners)
                vertex_alpha = std::min<int>(vertex_alpha, v.color[3]);
        const int picture_key = packet.alpha ? 0 : std::max(1, vertex_alpha);
        const bool known = group.texture >= 0 && static_cast<std::size_t>(group.texture) < textures.textures.size();
        const kh2::GsTexture *gs = known ? &textures.textures[static_cast<std::size_t>(group.texture)] : nullptr;
        if (gs != nullptr) {
            Picture &pic = by_texture[group.texture];
            if (!pic.loaded) {
                pic.loaded = true;
                const int hd = part.first_hd_picture + textures.hd_pictures[static_cast<std::size_t>(group.texture)];
                if (glare != nullptr)
                    if (const auto g = glare->find(hd); g != glare->end())
                        pic.glare = g->second;
                std::string path;
                char found[512];
                const std::string relative = pictures + "/-" + std::to_string(hd) + ".dds";
                try {
                    if (!khdays_mods_find(relative.c_str(), found, static_cast<int>(sizeof(found))))
                        throw std::runtime_error("no mod has it");
                    read_map_picture(found, pic.levels, pic.texture);
                } catch (const std::exception &e) {
                    ++missing;
                    khdays_log("kh2 map: %s: %s (%s); its packets drawn in their vertex colours", part.name.c_str(),
                               relative.c_str(), e.what());
                    pic.texture = {};
                }
            }
            if (pic.levels != nullptr || pic.texture.width > 0) {
                const auto [slot, added] = pic.ids.try_emplace(picture_key, -1);
                const std::string name = pictures + "/-" + std::to_string(group.texture) + "@" + part.name +
                                         std::to_string(number) + "#" + std::to_string(picture_key);
                if (added)
                    slot->second = pic.levels != nullptr
                                       ? register_levels(name, pic.levels, picture_key, pic.glare == 3)
                                       : register_picture(name, pic.texture, picture_key, pic.glare == 3);
                packet.replacement = slot->second;
                packet.glow = pic.glare == 2 ? KHDAYS_G3D_GLOW : pic.glare == 3 ? KHDAYS_G3D_GLOW_TEXELS : 0;
            }
            packet.specular = group.specular;
            packet.no_shadow = (group.uv_option & 1U) != 0;
            packet.texture = group.texture;
            packet.repeat_s = gs->wrap_u == 0 || gs->wrap_u == 3;
            packet.repeat_t = gs->wrap_v == 0 || gs->wrap_v == 3;
            // kn::ModelBG::drawCommon scrolls only a texture whose CLAMP's u mode is repeat or region repeat (0, 3)
            if (const auto index = group.scroll_index(); index && packet.repeat_s) {
                for (const kh2::UvScroll &scroll : textures.scrolls) {
                    if (scroll.index != static_cast<std::uint32_t>(*index))
                        continue;
                    // kn::UVScrollWork::play adds the speed to an accumulator each tick; getUValueF gives
                    // (acc * cw / tw) >> 16 & 0xfff over 4096 of the whole texture: the used region (cw of tw
                    // texels, what the HD picture covers) moved once each 2^28
                    packet.scroll_s = scroll.u / kScrollUnit * kTexels;
                    packet.scroll_t = scroll.v / kScrollUnit * kTexels;
                }
            }
        }
        packet.triangles.reserve(group.triangles.size());
        for (const kh2::Triangle &t : group.triangles) {
            Triangle out;
            out.two_sided = t.two_sided;
            for (std::size_t c = 0; c < 3; ++c) {
                const kh2::Vertex &v = t.corners[c];
                Corner &o = out.corners[c];
                const float scale = piece ? 1.0F : kDaysPerKh2;
                o.x = v.position[0] * scale;
                o.y = v.position[1] * scale;
                o.z = v.position[2] * scale;
                o.bone = v.bone; // (a blended vertex: its first bone's share; KH2's pieces have one bone each)
                const auto uv = gs != nullptr ? kh2::region_uv(*gs, v.uv[0], v.uv[1]) : v.uv;
                o.s = uv[0] * kTexels;
                o.t = uv[1] * kTexels;
                o.r = static_cast<float>(v.color[0]) / 128.0F;
                o.g = static_cast<float>(v.color[1]) / 128.0F;
                o.b = static_cast<float>(v.color[2]) / 128.0F;
                o.a = static_cast<float>(v.color[3]) / 128.0F;
                o.nx = v.normal[0];
                o.ny = v.normal[1];
                o.nz = v.normal[2];
                out.bright = out.bright || v.color[3] > 0x80;
            }
            packet.triangles.push_back(out);
        }
        packets.push_back(std::move(packet));
    }
    if (missing != 0)
        report += " " + std::to_string(missing) + " of " + part.name + "'s pictures missing;";
    return packets;
}

// Turns about x, then y, then z (radians): kh2_room.cpp's quaternion's order (Rz Ry Rx), column-major.
Mat turn_xyz(float x, float y, float z)
{
    const float cx = std::cos(x), sx = std::sin(x), cy = std::cos(y), sy = std::sin(y), cz = std::cos(z),
                sz = std::sin(z);
    return {cz * cy,
            sz * cy,
            -sy,
            0,
            cz * sy * sx - sz * cx,
            sz * sy * sx + cz * cx,
            cy * sx,
            0,
            cz * sy * cx + sz * sx,
            sz * sy * cx - cz * sx,
            cy * cx,
            0,
            0,
            0,
            0,
            1};
}

// translation * turn * scale
Mat place_of(const std::array<float, 3> &t, const Mat &turn, const std::array<float, 3> &s)
{
    Mat m = turn;
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r)
            m[static_cast<std::size_t>(c * 4 + r)] *= s[static_cast<std::size_t>(c)];
    m[12] = t[0];
    m[13] = t[1];
    m[14] = t[2];
    return m;
}

// A skeleton's joints at rest (each its parent's, then its own translation, turn and scale), model space
std::vector<kh2::Mat4> rest_pose(const kh2::MotionSkeleton &skeleton)
{
    std::vector<kh2::Mat4> out;
    for (const auto &j : skeleton.joints) {
        const Mat local =
            place_of({j.translation[0], j.translation[1], j.translation[2]},
                     turn_xyz(j.rotation[0], j.rotation[1], j.rotation[2]), {j.scale[0], j.scale[1], j.scale[2]});
        const bool parented = j.parent >= 0 && static_cast<std::size_t>(j.parent) < out.size();
        out.push_back(parented ? mul(out[static_cast<std::size_t>(j.parent)], local) : local);
    }
    return out;
}

// The map's pieces (BOB) and the placement table's rows (`out`), as kh2_room.cpp places them: a row in KH2's world
// axes (x, -y, -z of the models', turns x, -y, -z), its piece's bones and motion in the model's already; a row with
// no motion at y 1,000,000 waits for an event (left out)
int color_index_at(const Map &map, const std::array<float, 3> &p);

// Where the map's stretches and warps put the place `p` (the model's axes, KH2 units)
std::array<float, 3> stretched_place(const Map &map, std::array<float, 3> p)
{
    for (const khdays::assets::days::MapStretch &st : map.stretches) {
        float &v = p[static_cast<std::size_t>(st.axis)];
        v = static_cast<float>(st.apply(v * kDaysPerKh2) / kDaysPerKh2);
    }
    for (const khdays::assets::days::MapWarp &wp : map.warps) {
        const auto q = wp.apply({p[0] * kDaysPerKh2, p[1] * kDaysPerKh2, p[2] * kDaysPerKh2});
        p[0] = static_cast<float>(q[0] / kDaysPerKh2), p[2] = static_cast<float>(q[2] / kDaysPerKh2);
        p[1] = wp.rise ? static_cast<float>(q[1] / kDaysPerKh2) : p[1];
    }
    return p;
}

// The groups the area's map program `map.program` shows, from its BgFlag (YS::AREADATA::SETINDEX::parse_code: code
// 1, a 64-bit mask in two words) in the area's `map` entry (a BAR entry of type 0x0d: programs of a u16 id and a u16
// size, its bytes header and all, holding commands of a u16 code, a u16 count of words and the words)
void area_groups(Map &map, const std::string &area, std::string &report)
{
    std::string path;
    const auto data = read_mod_file(area, path);
    try {
        if (data.empty())
            throw std::runtime_error(area + " not in the mods (the HD tool copies it)");
        for (const kh2::BarEntry &e : kh2::bar_entries(data.data(), data.size(), 0)) {
            if (e.type != 0x0d || e.name.rfind("map", 0) != 0)
                continue;
            const auto u16 = [&](std::size_t at) { return static_cast<unsigned>(data[at] | data[at + 1] << 8); };
            const auto u32 = [&](std::size_t at) {
                return static_cast<std::uint32_t>(u16(at) | static_cast<std::uint32_t>(u16(at + 2)) << 16);
            };
            for (std::size_t p = e.offset; p + 4 <= e.offset + e.size;) {
                const unsigned id = u16(p), size = u16(p + 2);
                if (id == 0xffff || size < 4 || p + size > e.offset + e.size)
                    break;
                for (std::size_t c = p + 4; id == static_cast<unsigned>(map.program) && c + 4 <= p + size;) {
                    const unsigned code = u16(c), words = u16(c + 2);
                    if (code == 1 && words >= 2) {
                        map.groups = u32(c + 4) | static_cast<std::uint64_t>(u32(c + 8)) << 32;
                        char said[64];
                        std::snprintf(said, sizeof(said), " program %x's groups %llx;", id,
                                      static_cast<unsigned long long>(map.groups));
                        report += said;
                        return;
                    }
                    c += 4 + 4 * static_cast<std::size_t>(words);
                }
                p += size;
            }
        }
        throw std::runtime_error("its map entry has no program " + std::to_string(map.program) + " setting BgFlag");
    } catch (const std::exception &x) {
        report += std::string(" program not read (") + x.what() + "): all groups shown;";
    }
}

void load_pieces(Map &map, const std::vector<std::uint8_t> &data, const kh2::MapFile &file, const std::string &stem,
                 std::string &report)
{
    for (const kh2::MapPart &part : file.parts) {
        if (part.name != "BOB")
            continue;
        Piece piece;
        piece.packets = make_packets(data, file, part, stem, report, map.pieces.size(), &map.glare);
        for (const Packet &p : piece.packets)
            piece.opaque_triangles += p.alpha ? 0U : static_cast<std::uint32_t>(p.triangles.size());
        const std::size_t model = file.entries[part.model_entry].offset;
        piece.skeleton = kh2::read_model_skeleton(data.data(), data.size(), model);
        if (part.motion_entry) {
            // its motions, empty entries skipped (kh2_map.cpp read_motions), each after the 0x90 bytes KH2 keeps
            for (const kh2::BarEntry &e :
                 kh2::bar_entries(data.data(), data.size(), file.entries[*part.motion_entry].offset)) {
                if (e.type != kh2::kEntryMotion || e.size <= 0x90)
                    continue;
                try {
                    piece.motions.push_back(std::make_shared<kh2::Motion>(data.data(), data.size(), e.offset + 0x90));
                } catch (const std::exception &x) {
                    report += " piece " + std::to_string(map.pieces.size()) + "'s motion " +
                              std::to_string(piece.motions.size()) + " not read (" + x.what() + ");";
                    piece.motions.push_back(nullptr);
                }
            }
        }
        map.pieces.push_back(std::move(piece));
    }
    if (!file.placements)
        return;
    const auto rows = kh2::read_placements(data.data(), data.size(), file.entries[*file.placements].offset);
    for (std::size_t r = 0; r < rows.size(); ++r) {
        const kh2::Placement &row = rows[r];
        if (row.piece < 0 || static_cast<std::size_t>(row.piece) >= map.pieces.size()) {
            report += " placement " + std::to_string(r) + "'s piece " + std::to_string(row.piece) + " not in the map;";
            continue;
        }
        if (row.motion < 0 && std::fabs(row.position[1]) >= 1000000.0F)
            continue;
        const Piece &piece = map.pieces[static_cast<std::size_t>(row.piece)];
        PiecePlace place;
        place.piece = row.piece;
        const Mat turn = turn_xyz(row.rotation[0], -row.rotation[1], -row.rotation[2]);
        const Mat days{kDaysPerKh2, 0, 0, 0, 0, kDaysPerKh2, 0, 0, 0, 0, kDaysPerKh2, 0, 0, 0, 0, 1};
        place.foot = stretched_place(map, {row.position[0], -row.position[1], -row.position[2]});
        place.place = mul(days, place_of({place.foot[0], place.foot[1], place.foot[2]}, turn, row.scale));
        // (`stretch_scale`: squeezed about its foot as the map's corners about it are, the statues' legs with their
        // bodies)
        Mat squeeze = kIdentity;
        for (const khdays::assets::days::MapStretch &st : map.stretches)
            if (st.factor > 0.0)
                squeeze[st.axis == 0 ? 0 : 10] *= static_cast<float>(st.factor);
        if (squeeze != kIdentity) {
            for (std::size_t a = 0; a < 3; a += 2)
                squeeze[12 + a] = place.foot[a] * kDaysPerKh2 * (1.0F - squeeze[a * 5]);
            place.place = mul(squeeze, place.place);
        }
        place.mirrored = row.scale[0] * row.scale[1] * row.scale[2] < 0.0F;
        place.group = row.group;
        place.start_ticks = 2.0 * row.motion_offset;
        place.color_lit = (row.flags & 2U) != 0;
        place.spot = (row.flags & 1U) != 0;
        if (row.motion >= 0 && static_cast<std::size_t>(row.motion) < piece.motions.size() &&
            piece.motions[static_cast<std::size_t>(row.motion)] != nullptr) {
            place.motion = piece.motions[static_cast<std::size_t>(row.motion)];
            place.player = std::make_unique<kh2::MotionPlayer>(piece.skeleton);
        } else {
            if (row.motion >= 0)
                report += " placement " + std::to_string(r) + "'s motion " + std::to_string(row.motion) +
                          " not among its piece's: at rest;";
            place.rest = rest_pose(piece.skeleton);
        }
        map.places.push_back(std::move(place));
    }
}

bool in_box(const std::array<float, 6> &b, const Corner &c)
{
    return c.x >= b[0] && c.x <= b[3] && c.y >= b[1] && c.y <= b[4] && c.z >= b[2] && c.z <= b[5];
}

// Whether triangle `t` faces within 60 degrees of hide box `h`'s direction (any way when it has none): its front by
// its corners' order, (1 - 0) x (2 - 0), the way the port draws it (tt08's clock face +z, south)
bool facing(const MapHide &h, const Triangle &t)
{
    const std::array<float, 3> &f = h.facing;
    const float d = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (d <= 0.0F)
        return true;
    const Corner &a = t.corners[0], &p = t.corners[1], &q = t.corners[2];
    const float e0[3] = {p.x - a.x, p.y - a.y, p.z - a.z}, e1[3] = {q.x - a.x, q.y - a.y, q.z - a.z};
    const float n[3] = {e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2], e0[0] * e1[1] - e0[1] * e1[0]};
    const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    return l > 0.0F && (n[0] * f[0] + n[1] * f[1] + n[2] * f[2]) / (l * d) > 0.5F;
}

// The background's triangles one of the map's `hide_faces` lines holds taken out, before its draw entries count them
void take_out_hidden(Map &map, std::string &report)
{
    if (map.hides.empty())
        return;
    std::size_t taken = 0;
    for (Packet &p : map.background) {
        const auto end = std::remove_if(p.triangles.begin(), p.triangles.end(), [&](const Triangle &t) {
            return std::any_of(map.hides.begin(), map.hides.end(), [&](const MapHide &h) {
                return takes(h.textures, p.texture) && in_box(h.box, t.corners[0]) && in_box(h.box, t.corners[1]) &&
                       in_box(h.box, t.corners[2]) && facing(h, t);
            });
        });
        taken += static_cast<std::size_t>(p.triangles.end() - end);
        p.triangles.erase(end, p.triangles.end());
    }
    report += " " + std::to_string(taken) + " triangles hidden;";
}

// The background's triangles the map's `hide_shot` lines hold marked with them
void mark_shots(Map &map, std::string &report)
{
    if (map.shots.empty())
        return;
    std::size_t marked = 0;
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            for (std::size_t k = 0; k < map.shots.size(); ++k) {
                const MapShot &s = map.shots[k];
                if (takes(s.textures, p.texture) && in_box(s.box, t.corners[0]) && in_box(s.box, t.corners[1]) &&
                    in_box(s.box, t.corners[2]))
                    t.shots |= 1U << k;
            }
            marked += t.shots != 0 ? 1 : 0;
        }
    report += " " + std::to_string(marked) + " triangles hidden in some shots;";
}

// A corner's coordinate on an axis (0 x, 1 y, 2 z)
float &on_axis(Corner &c, int axis)
{
    return axis == 0 ? c.x : axis == 1 ? c.y : c.z;
}

// Corners between two: each value a share `f` of the way from `a` to `b`
Corner between(const Corner &a, const Corner &b, float f)
{
    const auto mix = [f](float u, float v) { return u + (v - u) * f; };
    Corner o = a;
    o.x = mix(a.x, b.x), o.y = mix(a.y, b.y), o.z = mix(a.z, b.z);
    o.s = mix(a.s, b.s), o.t = mix(a.t, b.t);
    o.r = mix(a.r, b.r), o.g = mix(a.g, b.g), o.b = mix(a.b, b.b), o.a = mix(a.a, b.a);
    o.nx = mix(a.nx, b.nx), o.ny = mix(a.ny, b.ny), o.nz = mix(a.nz, b.nz);
    return o;
}

// A polygon cut to one side of a line on an axis (the side at or under `at` when `below`)
std::vector<Corner> cut(const std::vector<Corner> &poly, int axis, float at, bool below)
{
    return cut_across(poly, [axis](Corner &c) -> float & { return on_axis(c, axis); }, between, at, below);
}

// A polygon's triangles (a fan), each as the triangle it came from but for its corners
void fan(const std::vector<Corner> &poly, const Triangle &from, std::vector<Triangle> &out)
{
    for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
        Triangle t = from;
        t.corners = {poly[0], poly[i], poly[i + 1]};
        out.push_back(t);
    }
}

// A part's triangles moved: corners, and the normals of a specular packet
void move_piece(const MapPiece &piece, std::vector<Triangle> &triangles)
{
    for (Triangle &t : triangles) {
        if (piece.mirrored())
            std::swap(t.corners[1], t.corners[2]);
        for (Corner &c : t.corners) {
            const auto at = piece.apply({c.x, c.y, c.z});
            const auto n = piece.normal({c.nx, c.ny, c.nz});
            c.x = static_cast<float>(at[0]), c.y = static_cast<float>(at[1]), c.z = static_cast<float>(at[2]);
            c.nx = static_cast<float>(n[0]), c.ny = static_cast<float>(n[1]), c.nz = static_cast<float>(n[2]);
            const float shade = piece.shade(c.x, c.y, c.z);
            c.r *= shade, c.g *= shade, c.b *= shade;
        }
    }
}

bool wholly_in(const MapPiece &piece, const Triangle &t)
{
    return std::all_of(t.corners.begin(), t.corners.end(), [&](const Corner &c) { return piece.holds(c.x, c.y, c.z); });
}

// The piece each triangle is of: triangles joined by the places of their corners (a thousandth of a unit) one piece,
// named by one of its triangles
std::vector<std::size_t> joined(const std::vector<Triangle *> &triangles)
{
    std::vector<std::size_t> root(triangles.size());
    const auto find = [&](std::size_t i) {
        while (root[i] != i)
            i = root[i] = root[root[i]];
        return i;
    };
    std::map<std::array<long, 3>, std::size_t> at;
    for (std::size_t i = 0; i < triangles.size(); ++i) {
        root[i] = i;
        for (const Corner &c : triangles[i]->corners) {
            const std::array<long, 3> key{std::lround(c.x * 1000.0F), std::lround(c.y * 1000.0F),
                                          std::lround(c.z * 1000.0F)};
            root[find(i)] = find(at.try_emplace(key, i).first->second);
        }
    }
    for (std::size_t i = 0; i < root.size(); ++i)
        root[i] = find(i);
    return root;
}

// The shape of each piece of joined triangles, by its name
std::map<std::size_t, PieceShape> shapes_of(const std::vector<Triangle *> &triangles,
                                            const std::vector<std::size_t> &piece_of)
{
    std::map<std::size_t, PieceShape> shapes;
    for (std::size_t i = 0; i < triangles.size(); ++i) {
        std::array<std::array<double, 3>, 3> t{};
        for (std::size_t k = 0; k < 3; ++k)
            t[k] = {triangles[i]->corners[k].x, triangles[i]->corners[k].y, triangles[i]->corners[k].z};
        shapes[piece_of[i]].add(t);
    }
    return shapes;
}

// `apart`: a packet's triangles of the part's own pieces of joined ones
std::vector<Triangle> own_pieces(const MapPiece &piece, std::vector<Triangle> triangles)
{
    std::vector<Triangle *> all;
    for (Triangle &t : triangles)
        all.push_back(&t);
    const std::vector<std::size_t> piece_of = joined(all);
    const std::map<std::size_t, PieceShape> shapes = shapes_of(all, piece_of);
    std::vector<Triangle> kept;
    for (std::size_t i = 0; i < all.size(); ++i)
        if (piece.own(shapes.at(piece_of[i])))
            kept.push_back(*all[i]);
    return kept;
}

// A part's triangles of a packet, as the part puts them
std::vector<Triangle> take_piece(const MapPiece &piece, const Packet &packet)
{
    std::vector<Triangle> kept;
    if (!piece.takes(packet.texture))
        return kept;
    for (const Triangle &t : packet.triangles) {
        if (wholly_in(piece, t)) {
            kept.push_back(t);
        } else if (piece.cut) {
            std::vector<Corner> poly(t.corners.begin(), t.corners.end());
            for (int a = 0; a < 3; ++a) {
                poly = cut(poly, a, piece.box[static_cast<std::size_t>(a)], false);
                poly = cut(poly, a, piece.box[static_cast<std::size_t>(a + 3)], true);
            }
            fan(poly, t, kept);
        }
    }
    if (!piece.apart.empty())
        kept = own_pieces(piece, std::move(kept));
    move_piece(piece, kept);
    return kept;
}

// `move_part`: each of the background's triangles wholly in a part's box (`joined`: each piece of joined ones) moved
// with it (the first that holds it) and left where it is by the stretches
void move_parts(Map &map, std::string &report)
{
    for (std::size_t k = 0; k < map.parts.size(); ++k) {
        const MapPiece &part = map.parts[k];
        std::vector<Triangle *> wanted;
        for (Packet &p : map.background)
            if (part.takes(p.texture))
                for (Triangle &t : p.triangles)
                    if (!t.held && (part.joined || wholly_in(part, t)))
                        wanted.push_back(&t);
        if (part.joined) {
            const std::vector<std::size_t> piece_of = joined(wanted);
            std::vector<char> out(wanted.size(), 0); // the pieces that reach out of the box, or are another's (`apart`)
            for (const auto &[first, shape] : shapes_of(wanted, piece_of))
                out[first] = part.own(shape) ? 0 : 1;
            for (std::size_t i = 0; i < wanted.size(); ++i)
                if (!wholly_in(part, *wanted[i]))
                    out[piece_of[i]] = 1;
            std::vector<Triangle *> whole;
            for (std::size_t i = 0; i < wanted.size(); ++i)
                if (out[piece_of[i]] == 0)
                    whole.push_back(wanted[i]);
            wanted = std::move(whole);
        }
        const std::size_t moved = wanted.size();
        for (Triangle *t : wanted) {
            std::vector<Triangle> one{*t};
            move_piece(part, one);
            *t = one[0];
            t->held = true;
        }
        report += " part " + std::to_string(k + 1) + " moved (" + std::to_string(moved) + " triangles);";
    }
}

// A hole's sides fade to this much of the wall's colours at their end (Days's own hidden passage's: its jambs' vertex
// colours go from 0.68 to 0.42, Beast's Castle's room 0, bb_06_16)
constexpr float kHoleEnd = 0.62F;

// `hole`: the background's walls cut open, their sides of the wall's own picture, carried on round the corner
void cut_holes(Map &map, std::string &report)
{
    const auto at = [](Corner &c, int axis) -> float & { return on_axis(c, axis); };
    for (const MapHole &hole : map.holes) {
        std::size_t cut_n = 0, sides = 0;
        const int across = hole.axis == 0 ? 2 : 0;
        for (Packet &p : map.background) {
            std::vector<Triangle> out;
            out.reserve(p.triangles.size());
            for (const Triangle &t : p.triangles) {
                HoleCut<Corner> made;
                if (!cut_hole(hole, t.corners, at, between, made)) {
                    out.push_back(t);
                    continue;
                }
                ++cut_n;
                for (const auto &poly : made.left)
                    fan(poly, t, out);
                if (p.alpha)
                    continue; // (a shadow's: no sides of its own)
                // how the picture's places go across the wall and up it
                Corner a = t.corners[0], b = t.corners[1], c = t.corners[2];
                const float u1 = at(b, across) - at(a, across), u2 = at(c, across) - at(a, across);
                const float v1 = b.y - a.y, v2 = c.y - a.y, det = u1 * v2 - u2 * v1;
                const auto grad = [&](float f0, float f1, float f2, bool up) {
                    return up ? (u1 * (f2 - f0) - u2 * (f1 - f0)) / det : (v2 * (f1 - f0) - v1 * (f2 - f0)) / det;
                };
                for (const auto &side : made.sides) {
                    const bool up = side.axis == 1;
                    const float ds = grad(a.s, b.s, c.s, up), dt = grad(a.t, b.t, c.t, up);
                    const auto behind = [&](Corner q) {
                        const float depth = std::fabs(on_axis(q, hole.axis) - made.behind) * (side.low ? -1.0F : 1.0F);
                        on_axis(q, hole.axis) = made.behind;
                        q.s += ds * depth, q.t += dt * depth;
                        q.r *= kHoleEnd, q.g *= kHoleEnd, q.b *= kHoleEnd;
                        return q;
                    };
                    fan({side.a, side.b, behind(side.b), behind(side.a)}, t, out);
                    ++sides;
                }
            }
            p.triangles = std::move(out);
        }
        report += " hole: " + std::to_string(cut_n) + " triangles cut, " + std::to_string(sides) + " sides made;";
    }
}

// A place moved as the stretches, then the warps, move the map's corners
std::array<double, 3> stretched(const Map &map, std::array<double, 3> p)
{
    for (const khdays::assets::days::MapStretch &st : map.stretches)
        p[static_cast<std::size_t>(st.axis)] = st.apply(p[static_cast<std::size_t>(st.axis)]);
    for (const khdays::assets::days::MapWarp &wp : map.warps)
        p = wp.apply(p);
    return p;
}

// Each triangle with another's corner on its edge (a T: KH2's maps have many) cut there where the stretch bends the
// edge, so the corner moved with its own triangles stays on it and nothing cracks. The part fanned about its middle.
void split_bends(Map &map, std::string &report)
{
    if (map.stretches.empty() && map.warps.empty())
        return;
    using P3 = std::array<double, 3>;
    const auto key = [](double x, double y, double z) {
        const auto cell = [](double v) { return static_cast<std::int64_t>(std::floor(v)) & 0x1fffff; };
        return (cell(x) << 42) | (cell(y) << 21) | cell(z);
    };
    const auto bends = [](const Triangle &t) { return !t.held && t.repeat < 0 && t.even[0] < 0 && t.even[1] < 0; };
    std::unordered_map<std::int64_t, std::vector<P3>> points;
    for (const Packet &p : map.background)
        for (const Triangle &t : p.triangles)
            if (bends(t))
                for (const Corner &c : t.corners)
                    points[key(c.x, c.y, c.z)].push_back({c.x, c.y, c.z});
    // whether a stretch's line or a warp's reach lies along the edge (else it moves the edge alike: no bend)
    const auto may_bend = [&map](P3 a, P3 b) {
        for (const khdays::assets::days::MapStretch &st : map.stretches) {
            const auto ax = static_cast<std::size_t>(st.axis);
            const double end = st.by < 0.0 ? st.at - st.over : st.at + st.over;
            if (st.factor == 0.0 && std::fmin(a[ax], b[ax]) <= std::fmax(st.at, end) + 0.005 &&
                std::fmax(a[ax], b[ax]) >= std::fmin(st.at, end) - 0.005)
                return true;
            a[ax] = st.apply(a[ax]), b[ax] = st.apply(b[ax]);
        }
        for (const khdays::assets::days::MapWarp &wp : map.warps) {
            const auto ax = static_cast<std::size_t>(wp.across);
            if (std::fmax(a[ax], b[ax]) >= wp.lo - wp.falloff && std::fmin(a[ax], b[ax]) <= wp.hi + wp.falloff &&
                std::fmax(a[1], b[1]) >= wp.y_lo && std::fmin(a[1], b[1]) <= wp.y_hi)
                return true;
        }
        return false;
    };
    std::size_t split = 0;
    for (Packet &p : map.background) {
        std::vector<Triangle> out;
        out.reserve(p.triangles.size());
        for (const Triangle &t : p.triangles) {
            std::vector<Corner> poly;
            bool cut_any = false;
            for (int e = 0; e < 3 && bends(t); ++e) {
                const Corner &ca = t.corners[static_cast<std::size_t>(e)];
                const Corner &cb = t.corners[static_cast<std::size_t>((e + 1) % 3)];
                poly.push_back(ca);
                const P3 a{ca.x, ca.y, ca.z}, b{cb.x, cb.y, cb.z};
                if (!may_bend(a, b))
                    continue;
                const P3 d{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                const double len2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
                if (len2 < 1e-6)
                    continue;
                const P3 sa = stretched(map, a), sb = stretched(map, b);
                std::vector<std::pair<double, P3>> on;
                // (the cells about the edge's box, a little past it: a corner just across a cell's side)
                const auto from = [&](std::size_t k) { return std::floor(std::fmin(a[k], b[k]) - 0.01); };
                const auto to = [&](std::size_t k) { return std::fmax(a[k], b[k]) + 0.01; };
                for (double x = from(0); x <= to(0); x += 1.0)
                    for (double y = from(1); y <= to(1); y += 1.0)
                        for (double z = from(2); z <= to(2); z += 1.0) {
                            const auto found = points.find(key(x, y, z));
                            if (found == points.end())
                                continue;
                            for (const P3 &q : found->second) {
                                const double f =
                                    ((q[0] - a[0]) * d[0] + (q[1] - a[1]) * d[1] + (q[2] - a[2]) * d[2]) / len2;
                                const double along = f * std::sqrt(len2);
                                if (along < 0.002 || along > std::sqrt(len2) - 0.002)
                                    continue;
                                const P3 off{a[0] + d[0] * f - q[0], a[1] + d[1] * f - q[1], a[2] + d[2] * f - q[2]};
                                if (off[0] * off[0] + off[1] * off[1] + off[2] * off[2] > 1e-6)
                                    continue;
                                // where the stretch takes it against where it takes the edge there
                                const P3 sq = stretched(map, q);
                                P3 gap{sq[0] - (sa[0] + (sb[0] - sa[0]) * f), sq[1] - (sa[1] + (sb[1] - sa[1]) * f),
                                       sq[2] - (sa[2] + (sb[2] - sa[2]) * f)};
                                const P3 sd{sb[0] - sa[0], sb[1] - sa[1], sb[2] - sa[2]};
                                const double sl2 = sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2];
                                const double g =
                                    sl2 > 0.0 ? (gap[0] * sd[0] + gap[1] * sd[1] + gap[2] * sd[2]) / sl2 : 0.0;
                                for (std::size_t k = 0; k < 3; ++k)
                                    gap[k] -= sd[k] * g; // (along the edge is no crack)
                                if (gap[0] * gap[0] + gap[1] * gap[1] + gap[2] * gap[2] < 1e-8)
                                    continue;
                                bool known = false;
                                for (const auto &[f2, q2] : on)
                                    known = known || std::fabs(f2 - f) < 1e-6;
                                if (!known)
                                    on.emplace_back(f, q);
                            }
                        }
                std::sort(on.begin(), on.end(), [](const auto &l, const auto &r) { return l.first < r.first; });
                for (const auto &[f, q] : on) {
                    Corner c = between(ca, cb, static_cast<float>(f));
                    c.x = static_cast<float>(q[0]), c.y = static_cast<float>(q[1]), c.z = static_cast<float>(q[2]);
                    poly.push_back(c);
                    cut_any = true;
                }
            }
            if (!cut_any) {
                out.push_back(t);
                continue;
            }
            const Corner middle = between(between(t.corners[0], t.corners[1], 0.5F), t.corners[2], 1.0F / 3.0F);
            for (std::size_t i = 0; i < poly.size(); ++i) {
                Triangle piece = t;
                piece.corners = {middle, poly[i], poly[(i + 1) % poly.size()]};
                out.push_back(piece);
            }
            ++split;
        }
        p.triangles = std::move(out);
    }
    if (split > 0)
        report += " " + std::to_string(split) + " triangles cut where another's corner lies on them;";
}

// `stretch_whole ... each`: each piece of joined triangles in the box moved as far as its own middle moves (or the
// point of `about` it is of)
void move_each(Map &map, std::string &report)
{
    for (const khdays::assets::days::StretchWhole &w : map.wholes) {
        if (!w.each)
            continue;
        std::vector<Triangle *> held;
        for (Packet &p : map.background)
            for (Triangle &t : p.triangles)
                if (!t.held && w.takes(p.texture) &&
                    std::all_of(t.corners.begin(), t.corners.end(),
                                [&](const Corner &c) { return w.holds(c.x, c.y, c.z); }))
                    held.push_back(&t);
        const std::vector<std::size_t> piece_of = joined(held);
        std::map<std::size_t, khdays::assets::days::StretchWhole> pieces;
        for (std::size_t i = 0; i < held.size(); ++i) {
            const auto [piece, fresh] = pieces.try_emplace(piece_of[i]);
            auto &box = piece->second.box;
            if (fresh)
                box = {INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
            for (const Corner &c : held[i]->corners) {
                const double v[3] = {c.x, c.y, c.z};
                for (std::size_t a = 0; a < 3; ++a) {
                    box[a] = std::fmin(box[a], v[a]);
                    box[a + 3] = std::fmax(box[a + 3], v[a]);
                }
            }
        }
        if (!w.about.empty())
            for (const auto &[first, shape] : shapes_of(held, piece_of)) {
                khdays::assets::days::StretchWhole &piece = pieces[first];
                piece.at =
                    *std::min_element(w.about.begin(), w.about.end(),
                                      [&s = shape](const auto &a, const auto &b) { return s.off(a) < s.off(b); });
                piece.follows = true;
            }
        for (std::size_t i = 0; i < held.size(); ++i) {
            const auto shift = pieces[piece_of[i]].shift(map.stretches);
            for (Corner &c : held[i]->corners) {
                c.x += static_cast<float>(shift[0]);
                c.z += static_cast<float>(shift[2]);
            }
            held[i]->held = true;
        }
        report += " " + std::to_string(held.size()) + " triangles moved in " + std::to_string(pieces.size()) +
                  " pieces of their own;";
    }
}

// `stretch_warp ... cut`: the triangles it moves cut at its heights, then at its knots, before the stretches (where they
// will put the knots)
void cut_at_knots(Map &map)
{
    for (const khdays::assets::days::MapWarp &wp : map.warps) {
        if (!wp.cut)
            continue;
        std::vector<float> knots; // (back through the stretches: the map's own places)
        for (const auto &k : wp.knots) {
            double v = k[0];
            for (auto st = map.stretches.rbegin(); st != map.stretches.rend(); ++st)
                v = st->axis == wp.axis ? st->undo(v) : v;
            knots.push_back(static_cast<float>(v));
        }
        const auto y_lo = static_cast<float>(wp.y_lo), y_hi = static_cast<float>(wp.y_hi);
        const auto cut_at = [&](int axis, float v) {
            for (Packet &p : map.background) {
                std::vector<Triangle> out;
                out.reserve(p.triangles.size());
                for (const Triangle &t : p.triangles) {
                    std::array<float, 3> lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};
                    bool reached = !t.held, near = false;
                    for (Corner c : t.corners) {
                        for (int a = 0; a < 3; ++a) {
                            lo[static_cast<std::size_t>(a)] = std::fmin(lo[static_cast<std::size_t>(a)], on_axis(c, a));
                            hi[static_cast<std::size_t>(a)] = std::fmax(hi[static_cast<std::size_t>(a)], on_axis(c, a));
                        }
                        double across = on_axis(c, wp.across);
                        for (const khdays::assets::days::MapStretch &st : map.stretches)
                            across = st.axis == wp.across ? st.apply(across) : across;
                        reached = reached && (wp.rise || wp.weight(across) > 0.0);
                        near = near || wp.weight(across) > 0.0; // (a rise's: a floor partly in its reach too)
                    }
                    reached = reached && near;
                    const auto along = static_cast<std::size_t>(wp.axis), on = static_cast<std::size_t>(axis);
                    reached = reached && hi[along] > knots.front() && lo[along] < knots.back();
                    reached = reached && (axis == 1 || (lo[1] >= y_lo && hi[1] <= y_hi));
                    if (!reached || lo[on] > v - 1e-3F || hi[on] < v + 1e-3F) {
                        out.push_back(t);
                        continue;
                    }
                    const std::vector<Corner> poly(t.corners.begin(), t.corners.end());
                    fan(cut(poly, axis, v, true), t, out);
                    fan(cut(poly, axis, v, false), t, out);
                }
                p.triangles = std::move(out);
            }
        };
        if (!wp.rise) { // (a rise draws out the walls over the floor it moves, up from their feet)
            cut_at(1, y_lo);
            cut_at(1, y_hi);
        }
        for (const float v : knots)
            cut_at(wp.axis, v);
    }
}

// How far the pieces `stretch_lay` lays go over what is beside them: their corners stand on others' edges, where a
// pixel could fall between
constexpr float kLayOver = 0.004F;

// A triangle's corners, colours and plane, for the light where a laid or copied corner is put (`light`)
struct LitFace final {
    std::array<std::array<float, 3>, 3> place{};
    std::array<std::array<float, 4>, 3> colour{};
    std::array<float, 3> normal{};
    float offset = 0.0F;
};

LitFace lit_face(const std::array<Corner, 3> &cs)
{
    LitFace l;
    for (std::size_t k = 0; k < 3; ++k) {
        l.place[k] = {cs[k].x, cs[k].y, cs[k].z};
        l.colour[k] = {cs[k].r, cs[k].g, cs[k].b, cs[k].a};
    }
    const auto &p = l.place;
    const float e1[3] = {p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]};
    const float e2[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
    l.normal = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    const float length = std::hypot(l.normal[0], l.normal[1], l.normal[2]);
    for (float &n : l.normal)
        n /= std::max(length, 1e-12F);
    l.offset = l.normal[0] * p[0][0] + l.normal[1] * p[0][1] + l.normal[2] * p[0][2];
    return l;
}

// A corner given the colours of the face of `faces` in `own`'s plane that holds it (or the nearest), within its own
void light_from(const std::vector<LitFace> &faces, const LitFace &own, Corner &c)
{
    // (the plane seen along its normal's largest axis)
    const std::size_t drop = std::fabs(own.normal[0]) > std::fabs(own.normal[1])
                                 ? (std::fabs(own.normal[0]) > std::fabs(own.normal[2]) ? 0 : 2)
                                 : (std::fabs(own.normal[1]) > std::fabs(own.normal[2]) ? 1 : 2);
    const std::size_t a = drop == 0 ? 1 : 0, b = drop == 2 ? 1 : 2;
    const float point[3] = {c.x, c.y, c.z}, u = point[a], v = point[b];
    float best = -INFINITY;
    std::array<float, 3> w{};
    const LitFace *in = nullptr;
    // (outside them all: the faces' nearest colours blended by how near, so a gap is lit from either side evenly)
    std::array<double, 4> sum{};
    double weights = 0.0;
    for (const LitFace &l : faces) {
        const float facing = l.normal[0] * own.normal[0] + l.normal[1] * own.normal[1] + l.normal[2] * own.normal[2];
        if (facing < 0.999F || std::fabs(l.offset - own.offset) > 1e-3F)
            continue;
        const auto &q = l.place;
        const float d = (q[1][a] - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (q[1][b] - q[0][b]);
        if (std::fabs(d) < 1e-9F)
            continue;
        const float b1 = ((u - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (v - q[0][b])) / d;
        const float b2 = ((q[1][a] - q[0][a]) * (v - q[0][b]) - (u - q[0][a]) * (q[1][b] - q[0][b])) / d;
        if (const float least = std::min({1.0F - b1 - b2, b1, b2}); least > best)
            best = least, w = {1.0F - b1 - b2, b1, b2}, in = &l;
        std::array<float, 3> near{std::max(0.0F, 1.0F - b1 - b2), std::max(0.0F, b1), std::max(0.0F, b2)};
        const float total = near[0] + near[1] + near[2];
        for (float &n : near)
            n /= total;
        const float du = near[0] * q[0][a] + near[1] * q[1][a] + near[2] * q[2][a] - u;
        const float dv = near[0] * q[0][b] + near[1] * q[1][b] + near[2] * q[2][b] - v;
        const double weight = 1.0 / std::pow(static_cast<double>(du * du + dv * dv) + 1e-6, 2.0);
        for (std::size_t i = 0; i < 4; ++i)
            sum[i] += weight * (near[0] * l.colour[0][i] + near[1] * l.colour[1][i] + near[2] * l.colour[2][i]);
        weights += weight;
    }
    if (in == nullptr)
        return;
    float *to[4] = {&c.r, &c.g, &c.b, &c.a};
    for (std::size_t i = 0; i < 4; ++i) {
        const auto &k = in->colour;
        *to[i] = best >= -1e-3F
                     ? std::clamp(w[0] * k[0][i] + w[1] * k[1][i] + w[2] * k[2][i],
                                  std::min({k[0][i], k[1][i], k[2][i]}), std::max({k[0][i], k[1][i], k[2][i]}))
                     : static_cast<float>(sum[i] / weights);
    }
}

// `stretch_lay`: each line's part of the background (cut to its box) taken out and laid anew, as its ranges say, where
// the stretches take its ends; the stretches then leave it
void lay_parts(Map &map, std::string &report)
{
    for (const MapLay &lay : map.lays) {
        const auto axis = static_cast<std::size_t>(lay.axis), other = axis == 0 ? std::size_t{2} : std::size_t{0};
        std::array<float, 6> box = lay.box;
        box[axis] = std::max(box[axis], static_cast<float>(lay.ranges.front()[0]));
        box[axis + 3] = std::min(box[axis + 3], static_cast<float>(lay.ranges.back()[1]));
        const auto slabs_along = [&](const MapLay &l, std::size_t a, std::size_t b) {
            return l.slabs([&](double at, double y) {
                std::array<double, 3> p{};
                p[a] = at, p[1] = y, p[b] = (lay.box[b] + lay.box[b + 3]) / 2.0;
                return stretched(map, p)[a];
            });
        };
        const auto slabs = slabs_along(lay, axis, other);
        // (`across`: the other axis's pieces, each slab's part of one laid as both say; else one piece left to the lines)
        const bool both = !lay.across.empty();
        std::vector<MapLay::Slab> slabs_across(1);
        if (both) {
            MapLay crosswise = lay;
            crosswise.axis = static_cast<int>(other), crosswise.ranges = lay.across;
            slabs_across = slabs_along(crosswise, other, axis);
            box[other] = std::max(box[other], static_cast<float>(lay.across.front()[0]));
            box[other + 3] = std::min(box[other + 3], static_cast<float>(lay.across.back()[1]));
        }
        // each triangle's part in the box, and what is left of it about that
        struct Taken final {
            std::size_t packet;
            Triangle from;
            std::vector<Corner> part;
        };
        std::vector<Taken> taken;
        float first = INFINITY, last = -INFINITY;
        for (std::size_t pk = 0; pk < map.background.size(); ++pk) {
            Packet &p = map.background[pk];
            if (!lay.takes(p.texture))
                continue;
            std::vector<Triangle> out;
            out.reserve(p.triangles.size());
            for (const Triangle &t : p.triangles) {
                std::vector<Corner> rest(t.corners.begin(), t.corners.end());
                std::vector<Triangle> about;
                for (int a = 0; a < 3 && !t.held; ++a)
                    for (const bool below : {false, true}) {
                        const float v = box[static_cast<std::size_t>(below ? a + 3 : a)];
                        fan(cut(rest, a, v, !below), t, about);
                        rest = cut(rest, a, v, below);
                    }
                if (t.held || rest.size() < 3) {
                    out.push_back(t);
                    continue;
                }
                for (Corner &c : rest) {
                    first = std::fmin(first, on_axis(c, static_cast<int>(other)));
                    last = std::fmax(last, on_axis(c, static_cast<int>(other)));
                }
                out.insert(out.end(), about.begin(), about.end());
                taken.push_back({pk, t, std::move(rest)});
            }
            p.triangles = std::move(out);
        }
        // (`light`) the taken triangles as the lines draw them out along the axis (in their own planes still)
        std::vector<LitFace> lit;
        for (const Taken &piece : taken) {
            if (!lay.light)
                break;
            LitFace &l = lit.emplace_back(lit_face(piece.from.corners));
            for (auto &p : l.place)
                for (const khdays::assets::days::MapStretch &st : map.stretches)
                    if (st.axis == lay.axis || (both && st.axis == static_cast<int>(other)))
                        p[static_cast<std::size_t>(st.axis)] =
                            static_cast<float>(st.apply(p[static_cast<std::size_t>(st.axis)]));
        }
        // the `stretch y` lines: the laid pieces raised as they move `follow`, else each corner by them
        const double rise = std::isnan(lay.follow) ? 0.0 : stretched(map, {0.0, lay.follow, 0.0})[1] - lay.follow;
        std::size_t laid = 0;
        // a slab's range on its axis, a little over its ends
        const auto range = [](const MapLay::Slab &s) {
            const double over = kLayOver * std::fabs((s.from[1] - s.from[0]) / (s.to[1] - s.to[0]));
            return std::array<float, 2>{static_cast<float>(std::min(s.from[0], s.from[1]) - over),
                                        static_cast<float>(std::max(s.from[0], s.from[1]) + over)};
        };
        for (std::size_t n = 0; n < taken.size(); ++n)
            for (std::size_t k = 0; k < slabs.size() * slabs_across.size(); ++k) {
                const MapLay::Slab &s = slabs[k / slabs_across.size()], &s2 = slabs_across[k % slabs_across.size()];
                const Taken &piece = taken[n];
                const auto r = range(s);
                std::vector<Corner> poly = cut(cut(piece.part, lay.axis, r[0], false), lay.axis, r[1], true);
                if (both) {
                    const auto r2 = range(s2);
                    poly = cut(cut(poly, static_cast<int>(other), r2[0], false), static_cast<int>(other), r2[1], true);
                }
                for (Corner &c : poly) {
                    float &v = on_axis(c, lay.axis);
                    const double f = (v - s.from[0]) / (s.from[1] - s.from[0]);
                    v = static_cast<float>(s.to[0] + (s.to[1] - s.to[0]) * f);
                    if (float &w = on_axis(c, static_cast<int>(other)); both)
                        w = static_cast<float>(s2.to[0] +
                                               (s2.to[1] - s2.to[0]) * (w - s2.from[0]) / (s2.from[1] - s2.from[0]));
                    if (lay.light)
                        light_from(lit, lit[n], c);
                    c.y += static_cast<float>(s.up[0] + (s.up[1] - s.up[0]) * f);
                    if (float &w = on_axis(c, static_cast<int>(other)); !lay.arch.empty()) // (a vault's ends)
                        w += w < first + kLayOver ? -kLayOver : w > last - kLayOver ? kLayOver : 0.0F;
                    for (const khdays::assets::days::MapStretch &st : map.stretches) // (the other lines' as the rest)
                        if (float &w = on_axis(c, static_cast<int>(other)); st.axis == static_cast<int>(other)) {
                            if (!both)
                                w = static_cast<float>(st.apply(w));
                        } else if (st.axis == 1 && std::isnan(lay.follow)) {
                            c.y = static_cast<float>(st.apply(c.y));
                        }
                    c.y += static_cast<float>(rise);
                }
                if ((s.from[1] < s.from[0]) != (both && s2.from[1] < s2.from[0])) // (turned over: its front kept)
                    std::reverse(poly.begin(), poly.end());
                Triangle put = piece.from;
                put.held = true;
                std::vector<Triangle> &out = map.background[piece.packet].triangles;
                const std::size_t before = out.size();
                fan(poly, put, out);
                laid += out.size() - before;
            }
        report += " " + std::to_string(taken.size()) + " triangles laid anew as " + std::to_string(laid) + ";";
    }
}

// `stretch_still`: where its triangles have their pictures before anything moves them, and their pictures put there after
std::vector<PicturePlace> still_pictures(Map &map)
{
    std::vector<PicturePlace> places;
    const auto place_of = [](const Triangle &t, int ways, PicturePlace &place) {
        std::array<std::array<float, 5>, 3> corners{};
        for (std::size_t k = 0; k < 3; ++k) {
            const Corner &c = t.corners[k];
            corners[k] = {c.x, c.y, c.z, c.s, c.t};
        }
        return picture_place(corners, ways, place);
    };
    for (const MapStill &still : map.stills)
        for (const auto &[texture, ways] : still.textures) {
            const auto in = [&](const Triangle &t, const Packet &p) {
                return texture == p.texture && !t.held && t.still < 0 &&
                       std::all_of(
                           t.corners.begin(), t.corners.end(), [&](const Corner &c) { return in_box(still.box, c); });
            };
            // (`like`: the one laying of the triangle holding the place, seen from above or along its plane; of those,
            // the one whose plane passes nearest it: a wall's place lies in a corner's return face too, seen so)
            int shared = -1;
            float nearest = 0.0F;
            for (const Packet &p : map.background)
                for (const Triangle &t : p.triangles) {
                    if (!still.like || !in(t, p))
                        continue;
                    const LitFace face = lit_face(t.corners);
                    const std::size_t drop = std::fabs(face.normal[1]) >= std::fabs(face.normal[0]) &&
                                                     std::fabs(face.normal[1]) >= std::fabs(face.normal[2])
                                                 ? 1
                                             : std::fabs(face.normal[0]) > std::fabs(face.normal[2]) ? 0
                                                                                                     : 2;
                    const std::size_t a = drop == 0 ? 1 : 0, b = drop == 2 ? 1 : 2;
                    const auto &q = face.place;
                    const float d =
                        (q[1][a] - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (q[1][b] - q[0][b]);
                    if (std::fabs(d) < 1e-9F)
                        continue;
                    const float u = still.at[a], v = still.at[b];
                    const float b1 = ((u - q[0][a]) * (q[2][b] - q[0][b]) - (q[2][a] - q[0][a]) * (v - q[0][b])) / d;
                    const float b2 = ((q[1][a] - q[0][a]) * (v - q[0][b]) - (u - q[0][a]) * (q[1][b] - q[0][b])) / d;
                    const float off = std::fabs(face.normal[0] * still.at[0] + face.normal[1] * still.at[1] +
                                                face.normal[2] * still.at[2] - face.offset);
                    PicturePlace place;
                    if (std::min({1.0F - b1 - b2, b1, b2}) >= -1e-4F && (shared < 0 || off < nearest) &&
                        place_of(t, ways, place)) {
                        if (shared < 0) {
                            shared = static_cast<int>(places.size());
                            places.push_back(place);
                        } else {
                            places[static_cast<std::size_t>(shared)] = place;
                        }
                        nearest = off;
                    }
                }
            for (Packet &p : map.background)
                for (Triangle &t : p.triangles) {
                    if (!in(t, p))
                        continue;
                    PicturePlace place;
                    if (shared >= 0) {
                        t.still = shared;
                    } else if (place_of(t, ways, place)) {
                        t.still = static_cast<int>(places.size());
                        places.push_back(place);
                    }
                }
        }
    return places;
}

void put_pictures_back(Map &map, const std::vector<PicturePlace> &places)
{
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            if (t.still < 0 || t.held)
                continue;
            const PicturePlace &place = places[static_cast<std::size_t>(t.still)];
            for (Corner &c : t.corners) {
                if ((place.ways & 1) != 0)
                    c.s = place.value(0, {c.x, c.y, c.z});
                if ((place.ways & 2) != 0)
                    c.t = place.value(1, {c.x, c.y, c.z});
            }
            p.repeat_s = p.repeat_s || (place.ways & 1) != 0;
            p.repeat_t = p.repeat_t || (place.ways & 2) != 0;
        }
}

// `stretch_hold` and `stretch_light`: their triangles marked (the map's own places); the light the lit ones take, the
// map's triangles of their pictures drawn out by the lines (each left by those its holds name)
std::vector<LitFace> mark_holds_and_lights(Map &map)
{
    std::vector<LitFace> light;
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            if (t.held)
                continue; // (a `move_part`'s)
            const auto holds = [&](const std::array<float, 6> &box, const std::vector<int> &textures) {
                return takes(textures, p.texture) &&
                       std::all_of(t.corners.begin(), t.corners.end(), [&](const Corner &c) { return in_box(box, c); });
            };
            for (const MapHold &h : map.holds)
                if (holds(h.box, h.textures))
                    t.hold |= static_cast<std::uint8_t>(1U << h.axis);
            for (std::size_t n = 0; n < map.lights.size(); ++n)
                if (t.relit < 0 && holds(map.lights[n].box, map.lights[n].textures)) {
                    t.relit = static_cast<std::int16_t>(n);
                    std::array<Corner, 3> drawn = t.corners;
                    for (Corner &c : drawn)
                        for (const khdays::assets::days::MapStretch &st : map.stretches)
                            if (((t.hold >> st.axis) & 1U) == 0)
                                on_axis(c, st.axis) = static_cast<float>(st.apply(on_axis(c, st.axis)));
                    light.push_back(lit_face(drawn));
                }
        }
    return light;
}

// The ways (1 s, 2 t) a packet's picture is carried on across a stretch: those named for its texture (`stretch_tile`),
// else those it is repeated on past one picture
int carried_on(const Map &map, const Packet &p)
{
    float lo[2] = {INFINITY, INFINITY}, hi[2] = {-INFINITY, -INFINITY};
    for (const Triangle &t : p.triangles)
        for (const Corner &c : t.corners) {
            lo[0] = std::fmin(lo[0], c.s), hi[0] = std::fmax(hi[0], c.s);
            lo[1] = std::fmin(lo[1], c.t), hi[1] = std::fmax(hi[1], c.t);
        }
    constexpr float kSlack = kTexels / 256.0F;
    int ways = (p.repeat_s && (lo[0] < -kSlack || hi[0] > kTexels + kSlack) ? 1 : 0) |
               (p.repeat_t && (lo[1] < -kSlack || hi[1] > kTexels + kSlack) ? 2 : 0);
    for (const auto &[texture, listed] : map.stretch_tiles)
        if (texture == p.texture)
            ways = listed == 0 ? 0 : ways | listed;
    return ways;
}

// The ways a packet's texture is named for (`stretch_tile`): its picture then repeated on them
int listed_ways(const Map &map, const Packet &p)
{
    int listed = 0;
    for (const auto &[texture, ways] : map.stretch_tiles)
        listed |= texture == p.texture ? ways : 0;
    return listed;
}

// The map drawn out along x, y or z (`stretch`): its corners past each line moved. A triangle across a line has its moved
// corners' picture places carried on along its own picture (its texels kept their size) on each way its packet tiles
// the picture (repeated, and its places past one picture's; every way for a `stretch_tile` texture, its picture then
// repeated), else the picture is drawn out with it: a packet within one picture is a part of a page of several (an
// atlas), whose neighbours carrying on would show. A triangle wholly in a `stretch_whole` box is moved as one, as far as
// the box's middle (or its `at` point). A `stretch_repeat` part across a line is cut there: its near side stays, its
// far side moves, and the gap is filled with copies of the slice of it before the line, each about a period wide. A
// `stretch_even` part is drawn out evenly along its axis, its picture with it.
void stretch_background(Map &map, std::string &report, const std::vector<int> &packet_group)
{
    if (map.stretches.empty() && map.warps.empty() && map.lays.empty())
        return;
    // a group's part: its bounds as its box (its middle what it follows)
    for (khdays::assets::days::StretchWhole &w : map.wholes) {
        if (w.group < 0)
            continue;
        std::array<double, 6> b{INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
        for (std::size_t pk = 0; pk < map.background.size() && pk < packet_group.size(); ++pk)
            if (packet_group[pk] == w.group)
                for (const Triangle &t : map.background[pk].triangles)
                    for (const Corner &c : t.corners) {
                        const double v[3] = {c.x, c.y, c.z};
                        for (std::size_t a = 0; a < 3; ++a) {
                            b[a] = std::fmin(b[a], v[a]);
                            b[a + 3] = std::fmax(b[a + 3], v[a]);
                        }
                    }
        if (b[0] <= b[3])
            w.box = b;
        else
            report += " stretch_whole group " + std::to_string(w.group) + ": the map has none;";
    }
    const std::vector<LitFace> drawn_light = mark_holds_and_lights(map);
    move_each(map, report);
    lay_parts(map, report);
    const std::vector<PicturePlace> still = still_pictures(map);
    cut_at_knots(map);
    const auto dot = [](const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    std::size_t moved_n = 0, across = 0, drawn_out = 0, whole_n = 0, repeated = 0;
    // the whole parts moved first, and the triangles of each repeated part marked (the map's own units)
    for (std::size_t pk = 0; pk < map.background.size(); ++pk)
        for (Triangle &t : map.background[pk].triangles) {
            const int group = pk < packet_group.size() ? packet_group[pk] : -1;
            if (t.held)
                continue; // (a `move_part`'s)
            for (const khdays::assets::days::StretchWhole &w : map.wholes) {
                const auto &cs = t.corners;
                const bool in =
                    !w.each && !w.faces && w.takes(map.background[pk].texture) &&
                    (w.group >= 0 ? group == w.group
                                  : w.holds(cs[0].x, cs[0].y, cs[0].z) && w.holds(cs[1].x, cs[1].y, cs[1].z) &&
                                        w.holds(cs[2].x, cs[2].y, cs[2].z));
                if (!in)
                    continue;
                const auto shift = w.shift(map.stretches);
                for (Corner &c : t.corners) {
                    c.x += static_cast<float>(shift[0]);
                    c.z += static_cast<float>(shift[2]);
                }
                t.held = true;
                ++whole_n;
                break;
            }
            const auto holds = [&](const std::array<float, 6> &box, const std::vector<int> &textures) {
                return !t.held && takes(textures, map.background[pk].texture) && in_box(box, t.corners[0]) &&
                       in_box(box, t.corners[1]) && in_box(box, t.corners[2]);
            };
            for (std::size_t r = 0; r < map.repeats.size() && t.repeat < 0; ++r)
                if (holds(map.repeats[r].box, map.repeats[r].textures))
                    t.repeat = static_cast<int>(r);
            for (std::size_t e = 0; e < map.evens.size(); ++e) {
                int &even = t.even[map.evens[e].axis == 0 ? 0 : 1];
                if (even < 0 && holds(map.evens[e].box, map.evens[e].textures))
                    even = static_cast<int>(e);
            }
        }
    split_bends(map, report);
    for (const khdays::assets::days::MapStretch &st : map.stretches) {
        const float at_line = static_cast<float>(st.at), by = static_cast<float>(st.by);
        // each repeated part's reach on the axis now (the lines before this one moved it): repeated when across
        std::vector<std::array<float, 2>> reach(map.repeats.size(), {INFINITY, -INFINITY});
        for (const Packet &p : map.background)
            for (const Triangle &t : p.triangles)
                if (t.repeat >= 0 && !t.held)
                    for (Corner c : t.corners) {
                        auto &r = reach[static_cast<std::size_t>(t.repeat)];
                        r[0] = std::fmin(r[0], on_axis(c, st.axis)), r[1] = std::fmax(r[1], on_axis(c, st.axis));
                    }
        for (Packet &p : map.background) {
            const int listed = listed_ways(map, p), ways = carried_on(map, p);
            const bool tiles_s = (ways & 1) != 0, tiles_t = (ways & 2) != 0;
            std::vector<Triangle> out;
            out.reserve(p.triangles.size());
            for (Triangle t : p.triangles) {
                if (t.held || ((t.hold >> st.axis) & 1U) != 0) {
                    out.push_back(t);
                    continue;
                }
                if (t.repeat >= 0 && st.factor == 0.0 && st.over == 0.0 &&
                    map.repeats[static_cast<std::size_t>(t.repeat)].axis == st.axis &&
                    !std::isnan(map.repeats[static_cast<std::size_t>(t.repeat)].from)) {
                    // (`from`: its slice there copied into the gap; a triangle across the line cut, its far side moved)
                    const MapRepeat &part = map.repeats[static_cast<std::size_t>(t.repeat)];
                    const float at = std::isnan(part.at) ? at_line : part.at;
                    const int n = std::max(1, static_cast<int>(std::lround(std::fabs(by) / part.period)));
                    const float q = std::fabs(by) / static_cast<float>(n);
                    const bool forward = by > 0.0F;
                    const float edge = forward ? part.from - q : part.from + q;
                    const std::vector<Corner> poly{t.corners[0], t.corners[1], t.corners[2]};
                    const std::vector<Corner> slice = cut(cut(poly, st.axis, std::min(edge, part.from), false), st.axis,
                                                          std::max(edge, part.from), true);
                    for (int k = 1; k <= n && slice.size() >= 3; ++k) {
                        std::vector<Corner> copy = slice;
                        for (Corner &c : copy) {
                            float &v = on_axis(c, st.axis);
                            v = at + (forward ? 1.0F : -1.0F) * static_cast<float>(k - 1) * q + (v - edge);
                        }
                        fan(copy, t, out);
                    }
                    float lo = INFINITY, hi = -INFINITY;
                    for (Corner c : t.corners)
                        lo = std::fmin(lo, on_axis(c, st.axis)), hi = std::fmax(hi, on_axis(c, st.axis));
                    if (slice.size() >= 3)
                        ++repeated;
                    if (lo < at && hi > at) {
                        std::vector<Corner> far = cut(poly, st.axis, at, !forward);
                        for (Corner &c : far)
                            on_axis(c, st.axis) += by;
                        fan(cut(poly, st.axis, at, forward), t, out);
                        fan(far, t, out);
                        continue;
                    }
                } else if (t.repeat >= 0 && st.factor == 0.0 && st.over == 0.0 &&
                           (map.repeats[static_cast<std::size_t>(t.repeat)].axis < 0 ||
                            map.repeats[static_cast<std::size_t>(t.repeat)].axis == st.axis)) {
                    const auto &r = reach[static_cast<std::size_t>(t.repeat)];
                    const MapRepeat &part = map.repeats[static_cast<std::size_t>(t.repeat)];
                    const float at = std::isnan(part.at) ? at_line : part.at;
                    if (r[0] < at && r[1] > at) {
                        // cut at the line; the far side moved; copies of the slice before the line across the gap
                        const float period = part.period;
                        const int n = std::max(1, static_cast<int>(std::lround(std::fabs(by) / period)));
                        const float q = std::fabs(by) / static_cast<float>(n);
                        const bool forward = by > 0.0F; // the far side is past the line
                        const std::vector<Corner> poly{t.corners[0], t.corners[1], t.corners[2]};
                        std::vector<Corner> near = cut(poly, st.axis, at, forward);
                        std::vector<Corner> far = cut(poly, st.axis, at, !forward);
                        for (Corner &c : far)
                            on_axis(c, st.axis) += by;
                        fan(near, t, out);
                        fan(far, t, out);
                        // (a part ending less than a period before the line: its slice drawn out to the period)
                        const float from = forward ? std::max(at - q, r[0]) : std::min(at + q, r[1]);
                        const float size = q / std::fabs(at - from);
                        std::vector<Corner> slice = cut(near, st.axis, from, !forward);
                        for (int k = 1; k <= n && slice.size() >= 3; ++k) {
                            std::vector<Corner> copy = slice;
                            for (Corner &c : copy) {
                                float &v = on_axis(c, st.axis);
                                v = at + (forward ? 1.0F : -1.0F) * static_cast<float>(k - 1) * q + (v - from) * size;
                            }
                            fan(copy, t, out);
                        }
                        ++repeated;
                        continue;
                    }
                }
                if (st.axis != 1 && t.even[st.axis == 0 ? 0 : 1] >= 0) { // (after the lines)
                    out.push_back(t);
                    continue;
                }
                // each corner moved (by `by`, or half on the line); all alike: the triangle moved whole
                float d[3];
                bool moved[3];
                for (int c = 0; c < 3; ++c) {
                    const float v = on_axis(t.corners[c], st.axis);
                    d[c] = static_cast<float>(st.apply(v) - v);
                    moved[c] = d[c] != 0.0F;
                }
                if (!moved[0] && !moved[1] && !moved[2]) {
                    out.push_back(t);
                    continue;
                }
                const Triangle before = t;
                for (int c = 0; c < 3; ++c)
                    on_axis(t.corners[c], st.axis) += d[c];
                if (d[0] == d[1] && d[1] == d[2]) {
                    ++moved_n;
                    out.push_back(t);
                    continue;
                }
                ++across;
                const Corner &a = before.corners[0], &b = before.corners[1], &c = before.corners[2];
                const float e1[3] = {b.x - a.x, b.y - a.y, b.z - a.z}, e2[3] = {c.x - a.x, c.y - a.y, c.z - a.z};
                const float d11 = dot(e1, e1), d12 = dot(e1, e2), d22 = dot(e2, e2), det = d11 * d22 - d12 * d12;
                if (!(tiles_s || tiles_t) || st.factor > 0.0 || st.drawn || std::fabs(det) < 1e-12F) {
                    ++drawn_out;
                    out.push_back(t);
                    continue;
                }
                for (int k = 0; k < 3; ++k) {
                    if (!moved[k])
                        continue;
                    Corner &o = t.corners[k];
                    const float q[3] = {o.x - a.x, o.y - a.y, o.z - a.z};
                    const float q1 = dot(q, e1), q2 = dot(q, e2);
                    const float u = (d22 * q1 - d12 * q2) / det, v = (d11 * q2 - d12 * q1) / det;
                    if (tiles_s)
                        o.s = a.s + u * (b.s - a.s) + v * (c.s - a.s);
                    if (tiles_t)
                        o.t = a.t + u * (b.t - a.t) + v * (c.t - a.t);
                }
                out.push_back(t);
            }
            p.triangles = std::move(out);
            // (its picture repeated where its places now run past it)
            p.repeat_s = p.repeat_s || (listed & 1) != 0;
            p.repeat_t = p.repeat_t || (listed & 2) != 0;
        }
    }
    // `stretch_even`: those parts' corners, left by the lines, between their ends' new places
    std::size_t evened = 0;
    for (Packet &p : map.background)
        for (Triangle &t : p.triangles) {
            for (const int e : t.even)
                if (e >= 0)
                    for (Corner &c : t.corners) {
                        const MapEven &even = map.evens[static_cast<std::size_t>(e)];
                        on_axis(c, even.axis) = even.apply(map.stretches, on_axis(c, even.axis));
                    }
            evened += t.even[0] >= 0 || t.even[1] >= 0 ? 1U : 0U;
        }
    if (!map.evens.empty())
        report += " " + std::to_string(evened) + " triangles drawn out evenly;";
    // `stretch_warp`: each corner remapped where it stands (after the stretches); a face drawn out carries its
    // picture on as a stretch's does
    std::size_t warped = 0;
    for (const khdays::assets::days::MapWarp &wp : map.warps)
        for (Packet &p : map.background) {
            const int listed = listed_ways(map, p), ways = carried_on(map, p);
            const bool tiles_s = (ways & 1) != 0, tiles_t = (ways & 2) != 0;
            for (Triangle &t : p.triangles) {
                // (a rise moves laid and whole parts too, their pictures drawn out: a place's height, not a remap
                // their own laying would undo; Olympus Coliseum's ring raised to Days's, its laid top and side band)
                if (t.held && !wp.rise)
                    continue;
                const Triangle before = t;
                bool moved[3]{};
                for (int c = 0; c < 3; ++c) {
                    Corner &o = t.corners[c];
                    const auto q = wp.apply({o.x, o.y, o.z});
                    const float y = wp.rise ? static_cast<float>(q[1]) : o.y;
                    moved[c] = static_cast<float>(q[0]) != o.x || y != o.y || static_cast<float>(q[2]) != o.z;
                    o.x = static_cast<float>(q[0]), o.y = y, o.z = static_cast<float>(q[2]);
                }
                if (!moved[0] && !moved[1] && !moved[2])
                    continue;
                ++warped;
                const Corner &a = before.corners[0], &b = before.corners[1], &c = before.corners[2];
                const float e1[3] = {b.x - a.x, b.y - a.y, b.z - a.z}, e2[3] = {c.x - a.x, c.y - a.y, c.z - a.z};
                const float d11 = dot(e1, e1), d12 = dot(e1, e2), d22 = dot(e2, e2), det = d11 * d22 - d12 * d12;
                if (!(tiles_s || tiles_t) || before.held || std::fabs(det) < 1e-12F)
                    continue;
                for (int k = 0; k < 3; ++k) {
                    if (!moved[k])
                        continue;
                    Corner &o = t.corners[k];
                    const float q[3] = {o.x - a.x, o.y - a.y, o.z - a.z};
                    const float q1 = dot(q, e1), q2 = dot(q, e2);
                    const float u = (d22 * q1 - d12 * q2) / det, v = (d11 * q2 - d12 * q1) / det;
                    if (tiles_s)
                        o.s = a.s + u * (b.s - a.s) + v * (c.s - a.s);
                    if (tiles_t)
                        o.t = a.t + u * (b.t - a.t) + v * (c.t - a.t);
                }
            }
            p.repeat_s = p.repeat_s || (listed & 1) != 0;
            p.repeat_t = p.repeat_t || (listed & 2) != 0;
        }
    if (!map.warps.empty())
        report += " " + std::to_string(warped) + " triangles warped;";
    put_pictures_back(map, still);
    // (each lit one cut on a grid of the room's places first: two beside each other then have corners at the same
    // places along their edge, and the light bends alike on both sides of it)
    constexpr float kLightGrid = 0.375F;
    std::size_t relit = 0;
    for (Packet &p : map.background) {
        std::vector<Triangle> out;
        out.reserve(p.triangles.size());
        for (Triangle &t : p.triangles) {
            if (t.relit < 0) {
                out.push_back(t);
                continue;
            }
            const LitFace own = lit_face(t.corners);
            // (`mirror`: the light of its image, a corner's and its plane's, the corners the other way round)
            const MapLight &light = map.lights[static_cast<std::size_t>(t.relit)];
            float plane = light.across;
            for (const khdays::assets::days::MapStretch &st : map.stretches)
                if (st.axis == light.mirror)
                    plane = static_cast<float>(st.apply(plane));
            const auto image = [&](Corner c) {
                if (light.mirror >= 0)
                    on_axis(c, light.mirror) = 2.0F * plane - on_axis(c, light.mirror);
                return c;
            };
            const LitFace seen =
                light.mirror < 0 ? own : lit_face({image(t.corners[0]), image(t.corners[2]), image(t.corners[1])});
            const auto &n = own.normal;
            const int drop = std::fabs(n[0]) > std::fabs(n[1]) ? (std::fabs(n[0]) > std::fabs(n[2]) ? 0 : 2)
                                                               : (std::fabs(n[1]) > std::fabs(n[2]) ? 1 : 2);
            std::vector<std::vector<Corner>> pieces{{t.corners.begin(), t.corners.end()}};
            for (int axis = 0; axis < 3; ++axis) {
                if (axis == drop)
                    continue;
                std::vector<std::vector<Corner>> next;
                for (std::vector<Corner> &poly : pieces) {
                    float lo = INFINITY, hi = -INFINITY;
                    for (Corner c : poly)
                        lo = std::fmin(lo, on_axis(c, axis)), hi = std::fmax(hi, on_axis(c, axis));
                    for (float at = std::floor(lo / kLightGrid + 1.0F) * kLightGrid; at < hi - 1e-4F;
                         at += kLightGrid) {
                        if (at <= lo + 1e-4F)
                            continue;
                        if (std::vector<Corner> below = cut(poly, axis, at, true); below.size() >= 3)
                            next.push_back(std::move(below));
                        poly = cut(poly, axis, at, false);
                    }
                    if (poly.size() >= 3)
                        next.push_back(std::move(poly));
                }
                pieces = std::move(next);
            }
            for (std::vector<Corner> &poly : pieces) {
                for (Corner &c : poly) {
                    Corner lit = image(c);
                    light_from(drawn_light, seen, lit);
                    c.r = lit.r, c.g = lit.g, c.b = lit.b, c.a = lit.a;
                }
                fan(poly, t, out);
            }
            ++relit;
        }
        p.triangles = std::move(out);
        for (Triangle &t : p.triangles)
            t.held = false, t.repeat = -1, t.even = {-1, -1}, t.still = -1, t.hold = 0, t.relit = -1;
    }
    if (!map.lights.empty())
        report += " " + std::to_string(relit) + " triangles lit anew;";
    report += " stretched: " + std::to_string(moved_n) + " triangles moved, " + std::to_string(across) +
              " drawn out (" + std::to_string(drawn_out) + " with their picture), " + std::to_string(whole_n) +
              " moved whole, " + std::to_string(repeated) + " cut and repeated;";
}

// Whether a step's effect stands on a face (dk::Octree::intersectFootPrint 0x6d454: setSelectMask(0xF, 4, not, water)
// in dk::OctCollFile::selectPolygon 0x9096c): not a STEP, and a WATER (kind 5) or stopping the player
bool steps_on(const kh2::CollisionFace &f)
{
    const std::uint32_t kind = f.surface & kh2::kSurfaceKind;
    return kind != kh2::kSurfaceStep && (kind == kSurfaceWater || (f.surface & kh2::kStopsPlayer) != 0);
}

// A collision face of the map's (KH2's units, the room's axes) stretched as its drawing is
void stretch_face(const Map &map, kh2::CollisionFace &f)
{
    // its group's `move_group` and a `move_part` holding it whole (kept from the stretches), as the room's collision
    // moves its own (kh2_collision.cpp): its steps where its floor is (a part sized by its texture's box alone, or
    // `joined`, is the drawing's: a face has no picture)
    for (const khdays::assets::days::GroupMove &m : map.moves)
        if (m.group == static_cast<int>(f.group))
            for (auto &c : f.corners) {
                const auto at = m.apply({c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2});
                for (std::size_t a = 0; a < 3; ++a)
                    c[a] = static_cast<float>(at[a] / kDaysPerKh2);
            }
    for (const MapPiece &part : map.parts) {
        if (part.joined || !std::all_of(f.corners.begin(), f.corners.end(), [&](const auto &c) {
                return part.holds(c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2);
            }))
            continue;
        for (auto &c : f.corners) {
            const auto at = part.apply({c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2});
            for (std::size_t a = 0; a < 3; ++a)
                c[a] = static_cast<float>(at[a] / kDaysPerKh2);
        }
        if (part.mirrored())
            std::swap(f.corners[1], f.corners[2]);
        return;
    }
    for (const khdays::assets::days::StretchWhole &w : map.wholes) {
        if (!w.textures.empty() || w.each)
            continue; // (drawing only: a face has no picture, and the floor in a forest's box stays the floor)
        bool in = w.group < 0 || static_cast<int>(f.group) == w.group;
        for (const auto &c : f.corners)
            in = in && (w.group >= 0 || w.holds(c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2));
        if (in) {
            const auto shift = w.shift(map.stretches);
            for (auto &c : f.corners) {
                c[0] += static_cast<float>(shift[0] / kDaysPerKh2);
                c[2] += static_cast<float>(shift[2] / kDaysPerKh2);
            }
            return;
        }
    }
    for (const khdays::assets::days::MapStretch &st : map.stretches)
        for (auto &c : f.corners) {
            float &v = c[static_cast<std::size_t>(st.axis)];
            v = static_cast<float>(st.apply(v * kDaysPerKh2) / kDaysPerKh2);
        }
    for (const khdays::assets::days::MapWarp &wp : map.warps)
        for (auto &c : f.corners) {
            const auto q = wp.apply({c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2});
            c[0] = static_cast<float>(q[0] / kDaysPerKh2), c[2] = static_cast<float>(q[2] / kDaysPerKh2);
            c[1] = wp.rise ? static_cast<float>(q[1] / kDaysPerKh2) : c[1];
        }
}

// `copy`: parts of maps (this one's own among them, as its file has it) drawn with this one, each in an entry of its
// own (group 0), after this map's stretch. A map is read from the mods as installed for its own room (its pictures from
// kh2map/<name>/), once for all the parts copied from it.
void load_copies(Map &map, std::string &report)
{
    // (`light`: the room's own surface, as stretched, for the colours where a copy is put)
    std::vector<LitFace> room;
    if (std::any_of(map.copies.begin(), map.copies.end(), [](const MapCopy &c) { return c.piece.light; }))
        for (const Packet &p : map.background)
            for (const Triangle &t : p.triangles)
                room.push_back(lit_face(t.corners));
    std::vector<std::string> done;
    for (const MapCopy &first : map.copies) {
        const std::string &from = first.file;
        if (std::find(done.begin(), done.end(), from) != done.end())
            continue;
        done.push_back(from);
        std::vector<const MapPiece *> pieces;
        for (const MapCopy &copy : map.copies)
            if (copy.file == from)
                pieces.push_back(&copy.piece);
        std::string path;
        const auto data = read_mod_file(from, path);
        if (data.empty()) {
            report += " copy from " + from + " not found (install that map's room);";
            continue;
        }
        try {
            const auto file = kh2::read_map(data.data(), data.size());
            const std::string stem = from.substr(0, from.find('.', from.rfind('/') + 1));
            std::vector<Packet> packets;
            for (const kh2::MapPart &part : file.parts)
                if (part.name == "MAP") {
                    std::unordered_map<int, int> glare;
                    for (Packet &p : make_packets(data, file, part, stem, report, 0, &glare, pieces))
                        packets.push_back(std::move(p));
                }
            std::size_t taken = 0, empty = 0;
            for (const MapPiece *piece : pieces) {
                kh2::DrawOctreeEntry entry;
                kh2::Box box{INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
                for (const Packet &p : packets) {
                    std::vector<Triangle> kept = take_piece(*piece, p);
                    if (kept.empty())
                        continue;
                    for (const Triangle &t : kept)
                        for (const Corner &c : t.corners) {
                            // (KH2's world axes: the room's (x, -y, -z) over kDaysPerKh2)
                            const float w[3] = {c.x / kDaysPerKh2, -c.y / kDaysPerKh2, -c.z / kDaysPerKh2};
                            for (std::size_t a = 0; a < 3; ++a) {
                                box[a] = std::fmin(box[a], w[a]);
                                box[3 + a] = std::fmax(box[3 + a], w[a]);
                            }
                        }
                    if (piece->cutscene)
                        for (Triangle &t : kept)
                            t.shots |= kCutsceneOnly;
                    if (piece->light)
                        for (Triangle &t : kept) {
                            const LitFace own = lit_face(t.corners);
                            for (Corner &c : t.corners)
                                light_from(room, own, c);
                        }
                    taken += kept.size();
                    Packet made = p;
                    made.triangles = std::move(kept);
                    entry.packets.push_back(static_cast<int>(map.background.size()));
                    map.background.push_back(std::move(made));
                }
                if (entry.packets.empty()) {
                    ++empty;
                    continue;
                }
                entry.box = box;
                map.octree.entries.push_back(entry);
            }
            report += " " + std::to_string(taken) + " triangles in " + std::to_string(pieces.size()) +
                      " parts copied from " + from + ";";
            if (empty != 0)
                report += " " + std::to_string(empty) + " of them with nothing in their box;";
        } catch (const std::exception &x) {
            report += " copy from " + from + " not read (" + x.what() + ");";
        }
    }
}

// A `ride_object` read: its .mdlx's object model (type 4) and pictures (type 7) a piece's packets (HD pictures in
// kh2map/<its name up to the first dot>/), its .mset's row `motion` (KH2's motion id, empty rows counted) its motion,
// its place a placement row's
void load_ride_object(RideObject &o, std::string &report)
{
    std::string path;
    const auto data = read_mod_file(o.model, path);
    if (data.empty()) {
        report += " ride object " + o.model + " not found;";
        return;
    }
    try {
        kh2::MapFile file;
        file.entries = kh2::bar_entries(data.data(), data.size(), 0);
        kh2::MapPart part;
        part.name = "BOB"; // (an object model, posed as a piece is)
        bool model = false, pictures = false;
        for (std::size_t i = 0; i < file.entries.size(); ++i) {
            const kh2::BarEntry &e = file.entries[i];
            if (e.type == kh2::kEntryModel && e.size != 0 && !model)
                part.model_entry = i, model = true;
            else if (e.type == kh2::kEntryTextures && e.size != 0 && !pictures)
                part.texture_entry = i, pictures = true;
        }
        if (!model || !pictures) {
            report += " ride object " + o.model + " has no model or no pictures;";
            return;
        }
        const std::string stem = o.model.substr(0, o.model.find('.', o.model.rfind('/') + 1));
        o.piece.packets = make_packets(data, file, part, stem, report);
        o.piece.skeleton = kh2::read_model_skeleton(data.data(), data.size(), file.entries[part.model_entry].offset);
        o.rest = rest_pose(o.piece.skeleton);
        if (o.motions != "-") {
            std::string set_path;
            const auto set = read_mod_file(o.motions, set_path);
            std::uint32_t rows = 0, at = 0;
            if (set.size() >= 16)
                std::memcpy(&rows, set.data() + 4, 4);
            if (o.motion >= 0 && static_cast<std::uint32_t>(o.motion) < rows)
                std::memcpy(&at, set.data() + 16 + 16 * static_cast<std::size_t>(o.motion) + 8, 4);
            if (at != 0 && at < set.size())
                for (const kh2::BarEntry &e : kh2::bar_entries(set.data(), set.size(), at))
                    if (e.type == kh2::kEntryMotion && e.size > 0x90) {
                        o.piece.motions.push_back(
                            std::make_shared<kh2::Motion>(set.data(), set.size(), e.offset + 0x90));
                        break;
                    }
            if (o.piece.motions.empty())
                report += " ride object " + o.model + ": no motion " + std::to_string(o.motion) + " in " + o.motions +
                          " (at rest);";
        }
        o.player = std::make_unique<kh2::MotionPlayer>(o.piece.skeleton);
        const Mat days{kDaysPerKh2, 0, 0, 0, 0, kDaysPerKh2, 0, 0, 0, 0, kDaysPerKh2, 0, 0, 0, 0, 1};
        o.place = mul(days, place_of({o.at[0], -o.at[1], -o.at[2]}, kIdentity, {1.0F, 1.0F, 1.0F}));
        report += " ride object " + o.model + ";";
    } catch (const std::exception &x) {
        o.piece.packets.clear();
        report += " ride object " + o.model + " not read (" + x.what() + ");";
    }
}

// A ride object's bones at `ticks` of the ride (its motion's time, held at its end; at rest with none)
void pose_ride_object(RideObject &o, float ticks)
{
    const std::vector<kh2::Mat4> *joints = &o.rest;
    if (!o.piece.motions.empty() && o.piece.motions[0] != nullptr) {
        const kh2::Motion &m = *o.piece.motions[0];
        o.player->evaluate(m, std::fmin(ticks, m.length_ticks()), kIdentity, nullptr);
        joints = &o.player->joints();
    }
    o.bones.resize(std::max<std::size_t>(joints->size(), 1));
    for (std::size_t j = 0; j < joints->size(); ++j)
        o.bones[j] = mul(o.place, (*joints)[j]);
    if (joints->empty())
        o.bones[0] = o.place;
}

} // namespace

Mat affine_inverse(const Mat &m);

namespace {

// A `prop`'s parts of the map read: their triangles as packets in the game model's own units (the game model's first shape
// tells, as it is drawn, where its joint has it)
void load_prop(Map &map, const char *game_file, u32 offset)
{
    map.loaded = true;
    std::string path, report;
    const auto data = read_mod_file(map.file, path);
    try {
        if (data.empty())
            throw std::runtime_error("not in the mods: run the HD tool (tools/hd/kh2_models.py)");
        const auto file = kh2::read_map(data.data(), data.size());
        const std::string stem = map.file.substr(0, map.file.find('.', map.file.rfind('/') + 1));
        std::vector<const MapPiece *> pieces;
        for (const MapPiece &piece : map.prop_pieces)
            pieces.push_back(&piece);
        std::size_t taken = 0;
        for (const kh2::MapPart &part : file.parts) {
            if (part.name != "MAP")
                continue;
            const std::vector<Packet> packets = make_packets(data, file, part, stem, report, 0, nullptr, pieces);
            for (std::size_t k = 0; k < pieces.size(); ++k) {
                const std::size_t before = taken;
                for (const Packet &p : packets) {
                    std::vector<Triangle> kept = take_piece(*pieces[k], p);
                    if (kept.empty())
                        continue;
                    taken += kept.size();
                    Packet made = p;
                    made.triangles = std::move(kept);
                    map.background.push_back(std::move(made));
                }
                if (taken == before)
                    throw std::runtime_error("nothing in the box of its `prop` " + std::to_string(k + 1));
            }
        }
        if (taken == 0)
            throw std::runtime_error("no MAP in it");
        std::vector<unsigned char> bmd0;
        std::size_t index = 0;
        if (!khdays_names_model_bmd0(game_file, offset, bmd0, index))
            throw std::runtime_error("its game model not in its file");
        const auto game = khdays::assets::decode_model_geometry(bmd0.data(), bmd0.size(), index);
        for (const auto &mesh : game.meshes) {
            if (mesh.vertices.empty() || mesh.vertices[0].joints[0] >= game.palette.size())
                continue;
            map.prop_rest = affine_inverse(game.palette[mesh.vertices[0].joints[0]]);
            break;
        }
        if (map.prop_rest[15] == 0.0F)
            throw std::runtime_error("its game model has no shape");
        khdays_log("kh2 map: a part of %s (%zu triangles) drawn in an object's place;%s", map.file.c_str(), taken,
                   report.c_str());
    } catch (const std::exception &e) {
        khdays_log("kh2 map: an object's part of %s not read (%s): the game's model drawn", map.file.c_str(), e.what());
        map.failed = true;
        map.background.clear();
    }
}

// The `keep ... dark`, `tex` and `tint` shapes read from the room's own model (its pictures from the ROM, or the map's)
// A kept shape's `lay` (KeptShape::lay): an upright triangle's picture laid anew into `out` (false, left as it is,
// when not upright). Along the face's outward side right to left, downwards from each multiple of `up`; with a part
// of the picture (`from` < `to`), cut into columns `along` wide, each laid over that part alone.
bool lay_upright(const Triangle &t, const std::array<float, 4> &lay, std::vector<Triangle> &out)
{
    const auto &c = t.corners;
    const float e1[3] = {c[1].x - c[0].x, c[1].y - c[0].y, c[1].z - c[0].z};
    const float e2[3] = {c[2].x - c[0].x, c[2].y - c[0].y, c[2].z - c[0].z};
    const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    const float across = std::hypot(n[0], n[2]);
    if (across <= 2.0F * std::fabs(n[1]) || across <= 0.0F)
        return false;
    const float dir[2] = {-n[2] / across, n[0] / across}; // (x, z)
    const auto along = [&](const Corner &p) { return (p.x * dir[0] + p.z * dir[1]) / lay[0]; };
    const bool part = lay[2] < lay[3];
    float lo = along(c[0]), hi = lo;
    for (const Corner &p : c)
        lo = std::min(lo, along(p)), hi = std::max(hi, along(p));
    const float first = part ? std::floor(lo + 1e-4F) : 0.0F, last = part ? std::ceil(hi - 1e-4F) : 1.0F;
    for (float k = first; k < last; k += 1.0F) {
        // (the triangle clipped to the column, Sutherland-Hodgman)
        std::vector<Corner> poly(c.begin(), c.end());
        for (int side = 0; part && side < 2 && !poly.empty(); ++side) {
            const float edge = side == 0 ? k : k + 1.0F;
            const auto keep = [&](const Corner &p) { return side == 0 ? along(p) >= edge : along(p) <= edge; };
            std::vector<Corner> next;
            for (std::size_t i = 0; i < poly.size(); ++i) {
                const Corner &a = poly[i], &b = poly[(i + 1) % poly.size()];
                if (keep(a))
                    next.push_back(a);
                if (keep(a) != keep(b)) {
                    const float f = (edge - along(a)) / (along(b) - along(a));
                    Corner m = a;
                    const auto mix = [f](float u, float v) { return u + (v - u) * f; };
                    m.x = mix(a.x, b.x), m.y = mix(a.y, b.y), m.z = mix(a.z, b.z);
                    m.r = mix(a.r, b.r), m.g = mix(a.g, b.g), m.b = mix(a.b, b.b), m.a = mix(a.a, b.a);
                    next.push_back(m);
                }
            }
            poly = std::move(next);
        }
        if (poly.size() < 3)
            continue;
        for (Corner &p : poly) {
            const float u = along(p);
            p.s = (part ? lay[2] + (lay[3] - lay[2]) * std::clamp(u - k, 0.0F, 1.0F) : u) * kTexels;
            p.t = -p.y / lay[1] * kTexels;
        }
        for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
            Triangle piece = t;
            piece.corners = {poly[0], poly[i], poly[i + 1]};
            out.push_back(piece);
        }
    }
    return true;
}

void load_marks(Map &map, const char *game_file, u32 offset)
{
    for (const KeptShape &kept : map.keep) {
        if (!kept.by_map())
            continue;
        const bool dark_alone = kept.dark[1] > 0.0F;
        const Packet *of_map = nullptr;
        for (const Packet &p : map.background)
            if (kept.texture >= 0 && p.texture == kept.texture && !p.alpha && p.replacement >= 0)
                of_map = &p;
        // (`picture`: a file of the mods, read once for every shape of the line)
        int own = -1;
        if (!kept.picture.empty()) {
            char found[512];
            try {
                if (!khdays_mods_find(kept.picture.c_str(), found, static_cast<int>(sizeof(found))))
                    throw std::runtime_error("no mod has it: run the HD tool (tools/hd/kh2_models.py) with --kh1");
                const KhdaysTextureBlocks *levels = nullptr;
                khdays::assets::DecodedTexture texture;
                read_map_picture(found, levels, texture);
                own = levels != nullptr ? register_levels(kept.picture, levels, 128)
                                        : register_picture(kept.picture, texture, 128);
            } catch (const std::exception &e) {
                khdays_log("kh2 map: keep %s: picture %s not read (%s): not drawn", kept.name.c_str(),
                           kept.picture.c_str(), e.what());
                continue;
            }
            if (own < 0)
                continue;
        }
        if (kept.texture >= 0 && of_map == nullptr) {
            khdays_log(
                "kh2 map: keep %s: the map's solid parts have no texture %d; name another after `tex`: not drawn",
                kept.name.c_str(), kept.texture);
            continue;
        }
        std::vector<unsigned char> bmd0;
        std::size_t index = 0, found = 0;
        if (!khdays_names_model_bmd0(game_file, offset, bmd0, index))
            break;
        try {
            const auto game = khdays::assets::decode_model_geometry(bmd0.data(), bmd0.size(), index);
            for (const auto &mesh : game.meshes) {
                khdays::assets::DecodedTexture picture;
                if (mesh.name != kept.name || !khdays_names_model_texture(game_file, mesh.texture_name, picture))
                    continue;
                // PS2 alpha: 0x80 is solid (the alpha pass's pictures)
                for (std::size_t i = 0; dark_alone && i + 3 < picture.rgba.size(); i += 4) {
                    const float light = (0.299F * static_cast<float>(picture.rgba[i]) +
                                         0.587F * static_cast<float>(picture.rgba[i + 1]) +
                                         0.114F * static_cast<float>(picture.rgba[i + 2])) /
                                        255.0F;
                    const float dark = std::clamp((kept.dark[1] - light) / (kept.dark[1] - kept.dark[0]), 0.0F, 1.0F);
                    picture.rgba[i + 3] = static_cast<std::uint8_t>(std::lround(dark * 128.0F));
                }
                MapMark mark;
                mark.shift = kept.shift;
                mark.packet.alpha = dark_alone;
                mark.packet.repeat_s = mark.packet.repeat_t = true;
                mark.packet.replacement = own >= 0            ? own
                                          : of_map != nullptr ? of_map->replacement
                                          : dark_alone ? register_picture(map.file + "#" + mesh.name + "_dark", picture,
                                                                          0 /* its alpha as it is */)
                                                       : register_picture(map.file + "#" + mesh.name, picture, 128);
                if (mark.packet.replacement < 0)
                    continue;
                const auto corner = [&](std::uint32_t at) {
                    const auto &v = mesh.vertices[at];
                    const auto &m = game.palette[v.joints[0]];
                    Corner c;
                    c.x = m[0] * v.position[0] + m[4] * v.position[1] + m[8] * v.position[2] + m[12];
                    c.y = m[1] * v.position[0] + m[5] * v.position[1] + m[9] * v.position[2] + m[13];
                    c.z = m[2] * v.position[0] + m[6] * v.position[1] + m[10] * v.position[2] + m[14];
                    const auto snapped = [&](float u) {
                        const float whole = std::round(u);
                        return std::fabs(u - whole) <= kept.snap ? whole : u;
                    };
                    c.s = snapped(v.texcoord[0] / static_cast<float>(picture.width)) * kTexels;
                    c.t = snapped(v.texcoord[1] / static_cast<float>(picture.height)) * kTexels;
                    c.r = static_cast<float>(v.color[0]) / 255.0F * kept.tint[0];
                    c.g = static_cast<float>(v.color[1]) / 255.0F * kept.tint[1];
                    c.b = static_cast<float>(v.color[2]) / 255.0F * kept.tint[2];
                    return c;
                };
                std::array<float, 6> box = kept.box;
                for (std::size_t a = 0; a < 3; ++a)
                    if (box[a] > box[a + 3])
                        std::swap(box[a], box[a + 3]);
                for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
                    Triangle made{{corner(mesh.indices[t]), corner(mesh.indices[t + 1]), corner(mesh.indices[t + 2])},
                                  true};
                    if (kept.boxed && !std::all_of(made.corners.begin(), made.corners.end(),
                                                   [&](const Corner &c) { return in_box(box, c); }))
                        continue;
                    if (kept.lay[0] <= 0.0F || !lay_upright(made, kept.lay, mark.packet.triangles))
                        mark.packet.triangles.push_back(made);
                }
                if (mark.packet.triangles.empty())
                    continue;
                map.marks.push_back(std::move(mark));
                ++found;
            }
        } catch (const std::exception &e) {
            khdays_log("kh2 map: the game's %s not read (%s)", kept.name.c_str(), e.what());
        }
        khdays_log("kh2 map: keep %s, %s: %zu of the game's shapes", kept.name.c_str(),
                   dark_alone ? "its dark alone" : "drawn by the map", found);
    }
}

void load(Map &map)
{
    map.loaded = true;
    std::string path;
    const auto data = read_mod_file(map.file, path);
    if (data.empty()) {
        khdays_log("kh2 map: %s not found in the mods: run the HD tool (tools/hd/kh2_models.py); the game's room "
                   "drawn",
                   map.file.c_str());
        map.failed = true;
        return;
    }
    try {
        const auto file = kh2::read_map(data.data(), data.size());
        const std::string stem = map.file.substr(0, map.file.find('.', map.file.rfind('/') + 1));
        std::string report;
        std::size_t triangles = 0;
        // each HD picture's glare (collection_archive.py's assets.txt: `-<n>.dds <word>`, bits 29-30)
        {
            std::string listing_path;
            const auto listing = read_mod_file(stem + "/assets.txt", listing_path);
            std::istringstream lines(std::string(listing.begin(), listing.end()));
            std::string name, word;
            while (lines >> name >> word)
                if (name.size() > 5 && name[0] == '-')
                    map.glare[std::atoi(name.c_str() + 1)] =
                        static_cast<int>((std::strtoul(word.c_str(), nullptr, 16) >> 29) & 3U);
            if (map.glow && listing.empty())
                report += " no " + stem + "/assets.txt: its glare not drawn (run the HD tool again);";
        }
        for (const kh2::MapPart &part : file.parts) {
            if (part.name == "MAP") {
                map.background = make_packets(data, file, part, stem, report, 0, &map.glare);
                take_out_hidden(map, report);
                mark_shots(map, report);
                // (the packets' groups, for `stretch_whole group`: the draw octree's entries name them)
                std::vector<int> packet_group;
                if (file.draw_octree && !map.stretches.empty()) {
                    const auto octree =
                        kh2::read_draw_octree(data.data(), data.size(), file.entries[*file.draw_octree].offset,
                                              file.entries[file.parts[0].model_entry].offset);
                    packet_group.assign(map.background.size(), -1);
                    for (const kh2::DrawOctreeEntry &e : octree.entries)
                        for (int pk : e.packets)
                            if (pk >= 0 && static_cast<std::size_t>(pk) < packet_group.size())
                                packet_group[static_cast<std::size_t>(pk)] = e.group;
                }
                move_parts(map, report);
                stretch_background(map, report, packet_group);
                cut_holes(map, report);
            } else if (part.name.rfind("SK", 0) == 0) {
                map.skies.push_back(make_packets(data, file, part, stem, report, 0, &map.glare));
                map.sky_names.push_back(part.name);
            }
        }
        load_pieces(map, data, file, stem, report);
        for (RideObject &o : map.ride_objects)
            load_ride_object(o, report);
        if (map.program >= 0 && !map.groups_said)
            area_groups(map, stem + ".ard", report);
        if (file.map_color)
            map.color = kh2::read_map_color(data.data(), data.size(), file.entries[*file.map_color].offset);
        if (file.pax) {
            std::string why;
            map.effects = fx::Effects::load(map.file, "kh2 map", why, file.hd_pictures);
            report += map.effects ? " " + std::to_string(map.effects->elements().size()) + " effect elements;"
                                  : " its effects not played (" + why + ");";
        }
        if (file.collision) {
            for (kh2::CollisionFace f :
                 kh2::read_collision(data.data(), data.size(), file.entries[*file.collision].offset)) {
                stretch_face(map, f);
                if ((f.surface & kh2::kSurfaceIk) != 0)
                    map.ik_faces.push_back(f);
                if (steps_on(f))
                    map.step_faces.push_back(f);
            }
            bin_faces(map.ik_faces, map.ik_cells);
            bin_faces(map.step_faces, map.step_cells);
            report += " " + std::to_string(map.ik_faces.size()) + " faces for feet, " +
                      std::to_string(map.step_faces.size()) + " for steps;";
        }
        if (file.color_collision) {
            map.color_faces = kh2::read_collision(data.data(), data.size(), file.entries[*file.color_collision].offset);
            for (kh2::CollisionFace &f : map.color_faces)
                stretch_face(map, f);
            bin_faces(map.color_faces, map.color_cells);
            report += " " + std::to_string(map.color_faces.size()) + " colour faces;";
        }
        // a piece lit by its place's colour takes it once, as it is made (dk::BgObj::BgObj: getOnPolygonInfo there)
        for (PiecePlace &place : map.places) {
            if (!place.color_lit || map.color_faces.empty())
                continue;
            const int index = color_index_at(map, {place.foot[0], place.foot[1] + 50.0F, place.foot[2]});
            for (std::size_t k = 0; k < 3; ++k)
                place.light[k] = static_cast<float>(map.color.on_colors[static_cast<std::size_t>(index)][k]) / 128.0F;
        }
        if (map.color.fog_on())
            report += " fog " + std::to_string(static_cast<int>(map.color.fog_near)) + ".." +
                      std::to_string(static_cast<int>(map.color.fog_far)) + " between " +
                      std::to_string(static_cast<int>(map.color.fog_min)) + " and " +
                      std::to_string(static_cast<int>(map.color.fog_max)) + ";";
        for (const Packet &p : map.background)
            triangles += p.triangles.size();
        if (file.draw_octree) {
            map.octree = kh2::read_draw_octree(data.data(), data.size(), file.entries[*file.draw_octree].offset,
                                               file.entries[file.parts[0].model_entry].offset);
        }
        // without an octree (or one whose entries list no packet): one entry of every packet, group 0
        std::size_t listed = 0;
        for (const auto &e : map.octree.entries)
            listed += e.packets.size();
        if (listed == 0) {
            map.octree = {};
            kh2::DrawOctreeEntry all;
            for (std::size_t p = 0; p < map.background.size(); ++p)
                all.packets.push_back(static_cast<int>(p));
            all.box = {-1e30F, -1e30F, -1e30F, 1e30F, 1e30F, 1e30F};
            map.octree.entries.push_back(all);
            report += " no draw octree: drawn whole;";
        }
        // `stretch`: the entries' boxes (KH2's world axes: x the room's, z the room's turned, over kDaysPerKh2) as
        // large as what they hold
        for (const khdays::assets::days::MapStretch &st : map.stretches)
            for (kh2::DrawOctreeEntry &e : map.octree.entries) {
                const float sign = st.axis == 0 ? 1.0F : -1.0F;
                const auto lo = static_cast<std::size_t>(st.axis);
                const float a = static_cast<float>(st.apply(sign * e.box[lo] * kDaysPerKh2) * sign / kDaysPerKh2);
                const float b = static_cast<float>(st.apply(sign * e.box[lo + 3] * kDaysPerKh2) * sign / kDaysPerKh2);
                e.box[lo] = std::fmin(a, b);
                e.box[lo + 3] = std::fmax(a, b);
            }
        load_copies(map, report);
        if (!map.stretches.empty() || !map.warps.empty() || !map.copies.empty() || !map.parts.empty() ||
            !map.holes.empty()) {
            // each entry's box grown to hold its packets' triangles as stretched (a `stretch_repeat` part's copies
            // stand past a box that ended before the line: culled with it), KH2's world axes (the room's x, -y, -z)
            for (kh2::DrawOctreeEntry &e : map.octree.entries)
                for (int p : e.packets)
                    for (const Triangle &t : map.background[static_cast<std::size_t>(p)].triangles)
                        for (const Corner &c : t.corners) {
                            const float w[3] = {c.x / kDaysPerKh2, -c.y / kDaysPerKh2, -c.z / kDaysPerKh2};
                            for (std::size_t a = 0; a < 3; ++a) {
                                e.box[a] = std::fmin(e.box[a], w[a]);
                                e.box[a + 3] = std::fmax(e.box[a + 3], w[a]);
                            }
                        }
            // the alpha pass's triangles numbered again in order (their effect keys): stretching and copying
            // changed how many each packet has
            std::uint32_t next = 0;
            for (Packet &p : map.background)
                if (p.alpha) {
                    p.first = next;
                    next += static_cast<std::uint32_t>(p.triangles.size());
                }
        }
        // (the opaque pass's polygons counted when their entry is left out; the alpha pass's are effect triangles,
        // found again by their own keys, g3d.h khdays_g3d_set_effect_key, none of the room's count)
        map.packet_entry.assign(map.background.size(), 0);
        for (std::size_t e = 0; e < map.octree.entries.size(); ++e)
            for (int p : map.octree.entries[e].packets)
                map.packet_entry[static_cast<std::size_t>(p)] = e;
        // `move_group`: its entries' packets (each listed by one entry alone) moved, corners in the room's units,
        // and its boxes (KH2's world axes: the room's (x, -y, -z) over kDaysPerKh2), so it is culled where it is
        for (const khdays::assets::days::GroupMove &m : map.moves) {
            std::size_t entries_moved = 0;
            for (kh2::DrawOctreeEntry &e : map.octree.entries) {
                if (e.group != m.group)
                    continue;
                ++entries_moved;
                for (int p : e.packets)
                    for (Triangle &t : map.background[static_cast<std::size_t>(p)].triangles)
                        for (Corner &c : t.corners) {
                            const auto at = m.apply({c.x, c.y, c.z});
                            const auto n = m.turned({c.nx, c.ny, c.nz});
                            c.x = static_cast<float>(at[0]), c.y = static_cast<float>(at[1]);
                            c.z = static_cast<float>(at[2]);
                            c.nx = static_cast<float>(n[0]), c.ny = static_cast<float>(n[1]);
                            c.nz = static_cast<float>(n[2]);
                        }
                kh2::Box box{1e30F, 1e30F, 1e30F, -1e30F, -1e30F, -1e30F};
                for (int k = 0; k < 8; ++k) {
                    const auto at =
                        m.apply({e.box[(k & 1) != 0 ? 3 : 0] * kDaysPerKh2, -e.box[(k & 2) != 0 ? 4 : 1] * kDaysPerKh2,
                                 -e.box[(k & 4) != 0 ? 5 : 2] * kDaysPerKh2});
                    const float w[3] = {static_cast<float>(at[0] / kDaysPerKh2),
                                        static_cast<float>(-at[1] / kDaysPerKh2),
                                        static_cast<float>(-at[2] / kDaysPerKh2)};
                    for (int a = 0; a < 3; ++a) {
                        box[a] = std::min(box[a], w[a]);
                        box[3 + a] = std::max(box[3 + a], w[a]);
                    }
                }
                e.box = box;
            }
            report += " group " + std::to_string(m.group) + " moved (" + std::to_string(entries_moved) + " entries);";
        }
        map.alpha_packets.clear();
        for (std::size_t p = 0; p < map.background.size(); ++p)
            if (map.background[p].alpha)
                map.alpha_packets.push_back(static_cast<int>(p));
        khdays_log("kh2 map: %s read: %zu packets (%zu of the alpha pass), %zu triangles, %zu draw entries, %zu skies, "
                   "%zu pieces in %zu places, groups %016llx;%s",
                   map.file.c_str(), map.background.size(), map.alpha_packets.size(), triangles,
                   map.octree.entries.size(), map.skies.size(), map.pieces.size(), map.places.size(),
                   static_cast<unsigned long long>(map.groups), report.c_str());
    } catch (const std::exception &e) {
        khdays_log("kh2 map: %s cannot be read (%s): extract it again; the game's room drawn", map.file.c_str(),
                   e.what());
        map.failed = true;
        map.background.clear();
        map.skies.clear();
        map.pieces.clear();
        map.places.clear();
    }
}

std::string key_of(const char *file, u32 offset)
{
    return std::string(file) + "@" + std::to_string(offset);
}

// The view's sides a point in clip space lies past, a bit each (models.cpp's past_sides)
unsigned past_sides(float x, float y, float w, float kx, float ky)
{
    return (x > kx * w ? 1u : 0u) | (x < -kx * w ? 2u : 0u) | (y > ky * w ? 4u : 0u) | (y < -ky * w ? 8u : 0u);
}

// A KH2 map reaches far past Days's far plane: the shaders give a pixel past z / w 0.999 its depth by its distance
// while a map is drawn (shaders/g3d_polygon.hlsli polygon_depth), the skies' too, as KH2's HD build sorts them.
// The packets' triangles sent through `m` (the room's units to the clip space): the opaque pass's as the port's
// polygons, those wholly past a side of the view counted, not made (`cull`), as a left out entry's are; the alpha
// pass's as KH2 effect triangles, blended as KH2 blends them, in the order sent.
struct Sender final {
    Mat m{};
    Mat view{}; // the background's model space to the view (a specular packet's normals turned by it)
    std::uint32_t attr = 0;
    std::array<float, 3> light{63.0F, 63.0F, 63.0F}; // the material's colour, 0..63 (khdays_g3d_light)
    bool cull = false;
    float kx = 1.0F, ky = 1.0F;
    double ticks = 0.0;        // KH2 ticks of game time: the scrolls'
    int sky = 0;               // a sky's (KHDAYS_G3D_SKY_DISTANCE; 0 not a sky)
    std::uint64_t key = 0;     // the alpha pass's effect key (a model's)
    float opacity = 1.0F;      // the alpha pass's corners' alpha times this (a `ride_object` fading)
    bool glow = false;         // its packets' glare drawn (the map's `glow`)
    std::uint32_t shots = 0;   // the `hide_shot` lines the camera is in now: their triangles left out
    std::uint32_t pending = 0; // left out, not yet counted (khdays_g3d_mod_skip)

    void skip(std::uint32_t n)
    {
        pending += n;
    }
    void flush_skips()
    {
        if (pending != 0)
            khdays_g3d_mod_skip(attr, pending);
        pending = 0;
    }
    // A triangle's corners in the clip space (`limit` the colour's most: 126, twice the GS's 0x80, KH2's MODULATE
    // for both passes: the HD build's TexColorScale.x 255 / 128, RSXDeviceImpl::flushContext); the view's sides
    // they all lie past
    unsigned place(const Packet &p, const Triangle &t, float limit, KhdaysG3dClipVertex (&v)[3]) const
    {
        const float ds = static_cast<float>(std::fmod(p.scroll_s * ticks, static_cast<double>(kTexels)));
        const float dt = static_cast<float>(std::fmod(p.scroll_t * ticks, static_cast<double>(kTexels)));
        unsigned past = 0xfu;
        for (std::size_t c = 0; c < 3; ++c) {
            const Corner &k = t.corners[c];
            KhdaysG3dClipVertex &o = v[c];
            o.x = m[0] * k.x + m[4] * k.y + m[8] * k.z + m[12];
            o.y = m[1] * k.x + m[5] * k.y + m[9] * k.z + m[13];
            o.z = m[2] * k.x + m[6] * k.y + m[10] * k.z + m[14];
            o.w = m[3] * k.x + m[7] * k.y + m[11] * k.z + m[15];
            past &= cull ? past_sides(o.x, o.y, o.w, kx, ky) : 0u;
            o.r = std::min(limit, light[0] * k.r);
            o.g = std::min(limit, light[1] * k.g);
            o.b = std::min(limit, light[2] * k.b);
            o.a = std::min(1.0F, k.a) * opacity;
            o.s = k.s + ds;
            o.t = k.t + dt;
            if (p.specular) {
                // the normal seen from the camera picks the picture's place, its used region's centre plus half
                // its size times the normal's x and y (kn::ModelSKL::drawNormal's SPECULARMATRIX row, the matrix
                // the view times the world: kn::ModelObj::draw); KH2's view y down, the room's up
                const float x = view[0] * k.nx + view[4] * k.ny + view[8] * k.nz;
                const float y = view[1] * k.nx + view[5] * k.ny + view[9] * k.nz;
                const float z = view[2] * k.nx + view[6] * k.ny + view[10] * k.nz;
                const float length = std::sqrt(x * x + y * y + z * z);
                if (length > 0.0F) {
                    o.s = (0.5F + 0.5F * x / length) * kTexels;
                    o.t = (0.5F - 0.5F * y / length) * kTexels;
                }
            }
        }
        return past;
    }

    // The packet as a batch (g3d.h KhdaysG3dBatch: what send makes, its triangles finished by the card); false when
    // it cannot be (then send it). `first` its first triangle in mesh `mesh`.
    bool send_batch(std::uint32_t mesh, std::uint32_t first, const Packet &p)
    {
        if (mesh == 0 || p.triangles.empty() || !khdays_g3d_batches_on())
            return false;
        KhdaysG3dBatchFrame f{};
        std::memcpy(f.m, m.data(), sizeof(f.m));
        for (int c = 0; c < 3; ++c)
            for (int r = 0; r < 3; ++r)
                f.view[c * 4 + r] = view[static_cast<std::size_t>(c * 4 + r)];
        f.light[0] = light[0];
        f.light[1] = light[1];
        f.light[2] = light[2];
        f.limit = 126.0F;
        f.ds = static_cast<float>(std::fmod(p.scroll_s * ticks, static_cast<double>(kTexels)));
        f.dt = static_cast<float>(std::fmod(p.scroll_t * ticks, static_cast<double>(kTexels)));
        f.kx = kx;
        f.ky = ky;
        f.shots = shots;
        f.cull = cull ? 1U : 0U;
        f.specular = p.specular ? 1U : 0U;
        if (checking_batches())
            check_batch(f, p);
        flush_skips();
        const std::uint32_t tex = p.replacement >= 0 ? (7u << 26) | (7u << 23) | (7u << 20) |
                                                           (p.repeat_t ? 1u << 17 : 0u) | (p.repeat_s ? 1u << 16 : 0u)
                                                     : 0u;
        if (khdays_g3d_mod_batch(mesh, first, static_cast<std::uint32_t>(p.triangles.size()), attr, tex, p.replacement,
                                 p.glow, glow ? 1 : 0, &f) == 0)
            return false;
        khdays::kh2_fx::count_sent("kh2 map (batched)", static_cast<unsigned>(p.triangles.size()), 0);
        return true;
    }

    // KHDAYS_CHECK_BATCHES: each triangle placed by khdays_g3d_batch_place as place() places it, said when not
    static bool checking_batches()
    {
        static const bool on = std::getenv("KHDAYS_CHECK_BATCHES") != nullptr;
        return on;
    }
    void check_batch(const KhdaysG3dBatchFrame &f, const Packet &p) const
    {
        static unsigned checked = 0, differ = 0;
        float tint[3] = {1.0F, 1.0F, 1.0F};
        const bool tinted = khdays_g3d_tint(tint) != 0;
        KhdaysG3dBatchFrame g = f;
        g.tinted = tinted ? 1U : 0U;
        std::memcpy(g.tint, tint, sizeof(tint));
        for (const Triangle &t : p.triangles) {
            KhdaysG3dClipVertex want[3], got[3];
            bool sent = (t.shots & shots) == 0 && place(p, t, 126.0F, want) == 0;
            for (KhdaysG3dClipVertex &o : want) {
                o.a = 1.0F;
                if (tinted) { // (khdays_g3d_mod_polygon's, a KH2 map's most 126)
                    o.r = o.r * tint[0] > 126.0F ? 126.0F : o.r * tint[0];
                    o.g = o.g * tint[1] > 126.0F ? 126.0F : o.g * tint[1];
                    o.b = o.b * tint[2] > 126.0F ? 126.0F : o.b * tint[2];
                }
            }
            KhdaysG3dMeshTriangle mt{};
            for (std::size_t c = 0; c < 3; ++c) {
                const Corner &k = t.corners[c];
                mt.corners[c] = {k.x, k.y, k.z, k.s, k.t, k.r, k.g, k.b, k.a, k.nx, k.ny, k.nz};
            }
            mt.shots = t.shots;
            const bool made = khdays_g3d_batch_place(&g, &mt, got) != 0;
            ++checked;
            if (made != sent || (sent && std::memcmp(want, got, sizeof(want)) != 0)) {
                if (differ++ < 20)
                    khdays_log("kh2 map: a batch's triangle differs from the polygon sent (%s, %s)",
                               made ? "made" : "left out", sent ? "sent" : "left out");
            }
            if (checked % 2000000U == 0U)
                khdays_log("kh2 map: batches checked, %u triangles, %u differ", checked, differ);
        }
    }

    void send(const Packet &p) // the opaque pass's: solid, its picture cut as KH2's alpha test cuts it
    {
        const std::uint32_t tex = p.replacement >= 0 ? (7u << 26) | (7u << 23) | (7u << 20) |
                                                           (p.repeat_t ? 1u << 17 : 0u) | (p.repeat_s ? 1u << 16 : 0u)
                                                     : 0u;
        unsigned sent = 0, left_out = 0;
        for (const Triangle &t : p.triangles) {
            KhdaysG3dClipVertex v[3];
            if ((t.shots & shots) != 0 || place(p, t, 126.0F, v) != 0) {
                ++pending;
                ++left_out;
                continue;
            }
            ++sent;
            for (KhdaysG3dClipVertex &o : v)
                o.a = 1.0F;
            flush_skips();
            const std::uint32_t a = (attr & ~0xc0u) | (t.two_sided ? 0xc0u : 0x80u);
            khdays_g3d_mod_glow(glow ? (t.bright ? KHDAYS_G3D_GLOW : p.glow) : 0);
            khdays_g3d_mod_polygon(v, 3, a, tex, p.replacement, 0, sky);
        }
        khdays_g3d_mod_glow(0);
        khdays::kh2_fx::count_sent(sky != 0 ? "kh2 map's sky" : "kh2 map", sent, left_out);
    }

    // The alpha pass's, after everything opaque in the order sent; a sky's tested at its distance against the sky's
    // opaque pass (KHDAYS_G3D_EFFECT_SKY). (An effect triangle's picture repeats, whatever the packet's wrap.)
    void send_alpha(const Packet &p) const
    {
        unsigned sent = 0, left_out = 0;
        for (std::size_t i = 0; i < p.triangles.size(); ++i) {
            const Triangle &t = p.triangles[i];
            KhdaysG3dClipVertex v[3];
            if ((t.shots & shots) != 0 || place(p, t, 126.0F, v) != 0) {
                ++left_out;
                continue;
            }
            // one side only as the port's polygons (g3d_geometry.c finish_mod_polygon): an effect's shows both
            const double det = static_cast<double>(v[0].x) *
                                   (static_cast<double>(v[1].y) * v[2].w - static_cast<double>(v[2].y) * v[1].w) -
                               static_cast<double>(v[1].x) *
                                   (static_cast<double>(v[0].y) * v[2].w - static_cast<double>(v[2].y) * v[0].w) +
                               static_cast<double>(v[2].x) *
                                   (static_cast<double>(v[0].y) * v[1].w - static_cast<double>(v[1].y) * v[0].w);
            if (!t.two_sided && det < 0.0)
                continue;
            khdays::kh2_fx::send_triangle(v, key, p.first + static_cast<std::uint32_t>(i), p.replacement, p.gs_alpha,
                                          KHDAYS_G3D_EFFECT_WORLD | (sky != 0 ? KHDAYS_G3D_EFFECT_SKY : 0), 0.0F);
            ++sent;
        }
        khdays::kh2_fx::send_flush();
        khdays::kh2_fx::count_sent(sky != 0 ? "kh2 map's sky (alpha)" : "kh2 map (alpha)", sent, left_out);
    }
};

// A motion's time at `ticks` of game time: once through, then again from its loop point (kn::MotionPrototype0's
// `ret`) on and on
float motion_time(const kh2::Motion &m, double ticks)
{
    const double length = m.length_ticks(), loop = m.loop_ticks();
    if (length <= 0.0 || ticks < length)
        return static_cast<float>(std::max(0.0, ticks));
    if (loop >= 0.0 && loop < length)
        return static_cast<float>(loop + std::fmod(ticks - loop, length - loop));
    return static_cast<float>(std::fmod(ticks, length));
}

// A piece's packet posed into the room: each corner through its bone's matrix (`bones`: the row's place times the
// joint's); a mirrored row's (a scale of -1: tt08's second gate) triangles turned over to keep their front
void pose_packet(const Packet &p, const std::vector<Mat> &bones, bool mirrored, Packet &out)
{
    out.replacement = p.replacement;
    out.alpha = p.alpha;
    out.gs_alpha = p.gs_alpha;
    out.first = p.first;
    out.repeat_s = p.repeat_s;
    out.repeat_t = p.repeat_t;
    out.scroll_s = p.scroll_s;
    out.scroll_t = p.scroll_t;
    out.triangles.resize(p.triangles.size());
    for (std::size_t i = 0; i < p.triangles.size(); ++i) {
        const Triangle &t = p.triangles[i];
        Triangle &o = out.triangles[i];
        o.two_sided = t.two_sided;
        o.bright = t.bright;
        for (std::size_t c = 0; c < 3; ++c) {
            const Corner &k = t.corners[c];
            const Mat &m =
                bones[static_cast<std::size_t>(k.bone) < bones.size() ? static_cast<std::size_t>(k.bone) : 0];
            Corner &d = o.corners[mirrored && c != 0 ? 3 - c : c];
            d = k;
            d.x = m[0] * k.x + m[4] * k.y + m[8] * k.z + m[12];
            d.y = m[1] * k.x + m[5] * k.y + m[9] * k.z + m[13];
            d.z = m[2] * k.x + m[6] * k.y + m[10] * k.z + m[14];
        }
    }
}

// The colour face what stands at `p` (the model's axes, KH2 units) stands on: the highest beneath it
// (dk::Octree::getOnPolygonInfo 0x6ddac: selectDownAllPolygon, getOnPolygon in s_colorTree), none when none is
const kh2::CollisionFace *color_face_at(const Map &map, const std::array<float, 3> &p)
{
    const auto cell = map.color_cells.find(
        cell_key(static_cast<int>(std::floor(p[0] / kColorCell)), static_cast<int>(std::floor(p[2] / kColorCell))));
    if (cell == map.color_cells.end())
        return nullptr;
    const kh2::CollisionFace *found = nullptr;
    float best = -1e30F;
    for (std::uint32_t f : cell->second) {
        const auto &c = map.color_faces[f].corners;
        // its plane's height at (x, z), if (x, z) is in it seen from above
        const float ax = c[1][0] - c[0][0], az = c[1][2] - c[0][2], bx = c[2][0] - c[0][0], bz = c[2][2] - c[0][2];
        const float d = ax * bz - az * bx;
        if (std::fabs(d) < 1e-6F)
            continue; // standing on its edge
        const float px = p[0] - c[0][0], pz = p[2] - c[0][2];
        const float u = (px * bz - pz * bx) / d, v = (ax * pz - az * px) / d;
        if (u < 0.0F || v < 0.0F || u + v > 1.0F)
            continue;
        const float y = c[0][1] + u * (c[1][1] - c[0][1]) + v * (c[2][1] - c[0][1]);
        if (y <= p[1] && y > best) {
            best = y;
            found = &map.color_faces[f];
        }
    }
    return found;
}

// The light colour index of what stands at `p`: its colour face's record's first byte, 0 when none is
// (getOnColorTable(.., 0))
int color_index_at(const Map &map, const std::array<float, 3> &p)
{
    const kh2::CollisionFace *f = color_face_at(map, p);
    return f != nullptr && f->color < 16 ? f->color : 0;
}

// KH2's floor level of what stands with its feet at `feet` (Days's world): its colour face's record's second byte
// (getOnPolygonInfo's OnFloorLevel, 0 with none), from half a metre over its feet as light(); -1 when no KH2 map is
// drawn (character_shadow.h khdays_shadow_set_level_at)
int shadow_level_at(const float feet[3]);

// The alpha (of 128) of the light colour what stands with its feet at `feet` takes (its colour face's: OnColor's,
// OBJ+0x8bf), moved toward it by KH2's steps: 16 a channel each KH2 tick (YS::OBJ::move_at_bg 0x46fdb4), at once for
// a new caster or one unseen half a second, as models.cpp's fade_light moves the tint; -1 when no KH2 map is drawn
// (character_shadow.h khdays_shadow_set_light_alpha_of)
float shadow_light_alpha_of(std::uintptr_t owner, const float feet[3]);

} // namespace

Mat affine_inverse(const Mat &m);

bool ik_ray(const std::array<float, 3> &from, const std::array<float, 3> &to, std::array<float, 3> &hit)
{
    const unsigned now = khdays_link_frame();
    if (lit_map == nullptr || lit_map->ik_faces.empty() || map_frame == 0 || now - map_frame > 1U)
        return false;
    // Days's world in the map's own units (as light(): the map's place undone, its frame too when it is drawn in the
    // room's frame), then KH2's, the model's axes; the hit's fraction along the ray is the same in both
    const Mat back = affine_inverse(room_world);
    const auto point = [&](const std::array<float, 3> &p, float w) {
        std::array<float, 3> q{};
        for (std::size_t r = 0; r < 3; ++r)
            q[r] = (back[r] * p[0] + back[4 + r] * p[1] + back[8 + r] * p[2] + w * back[12 + r]) / kDaysPerKh2;
        return q;
    };
    const std::array<float, 3> a = point(from, 1.0F);
    const std::array<float, 3> d = point({to[0] - from[0], to[1] - from[1], to[2] - from[2]}, 0.0F);
    float best = 2.0F;
    const float xs[2] = {a[0], a[0] + d[0]}, zs[2] = {a[2], a[2] + d[2]};
    std::vector<std::uint32_t> &seen = ik_seen;
    seen.clear();
    for (int x = static_cast<int>(std::floor(std::min(xs[0], xs[1]) / kColorCell));
         x <= static_cast<int>(std::floor(std::max(xs[0], xs[1]) / kColorCell)); ++x)
        for (int z = static_cast<int>(std::floor(std::min(zs[0], zs[1]) / kColorCell));
             z <= static_cast<int>(std::floor(std::max(zs[0], zs[1]) / kColorCell)); ++z) {
            const auto cell = lit_map->ik_cells.find(cell_key(x, z));
            if (cell == lit_map->ik_cells.end())
                continue;
            for (std::uint32_t f : cell->second) {
                const kh2::CollisionFace &face = lit_map->ik_faces[f];
                if (face.group < 64 && ((lit_map->groups_now >> face.group) & 1U) == 0)
                    continue;
                // the segment against the triangle, either side (Moller and Trumbore)
                const auto &c = face.corners;
                const float e1[3] = {c[1][0] - c[0][0], c[1][1] - c[0][1], c[1][2] - c[0][2]};
                const float e2[3] = {c[2][0] - c[0][0], c[2][1] - c[0][1], c[2][2] - c[0][2]};
                const float p[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2],
                                    d[0] * e2[1] - d[1] * e2[0]};
                const float det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
                if (std::fabs(det) < 1e-9F)
                    continue;
                const float tv[3] = {a[0] - c[0][0], a[1] - c[0][1], a[2] - c[0][2]};
                const float u = (tv[0] * p[0] + tv[1] * p[1] + tv[2] * p[2]) / det;
                if (u < 0.0F || u > 1.0F)
                    continue;
                const float q[3] = {tv[1] * e1[2] - tv[2] * e1[1], tv[2] * e1[0] - tv[0] * e1[2],
                                    tv[0] * e1[1] - tv[1] * e1[0]};
                const float v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) / det;
                if (v < 0.0F || u + v > 1.0F)
                    continue;
                const float t = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) / det;
                if (t >= 0.0F && t <= 1.0F && t < best)
                    best = t;
            }
        }
    if (best > 1.0F)
        return false;
    for (std::size_t k = 0; k < 3; ++k)
        hit[k] = from[k] + (to[k] - from[k]) * best;
    return true;
}

namespace {
// YS::OBJ::footprint's ground table (LS_29_ground_table 0x72b428): a ground kind's bit in a PAX record's Category (0:
// none plays), by dk::DbgGround's kind (STONE 1, DIRT 3, DIRT_SP 4, SAND 5, SAND_SP 6, LAWN 10, GRASS 11, DRYGRASS 12,
// WATER 13, DEEPWATER 14, SNOW 15, ROOF_SP 22)
constexpr std::array<std::uint8_t, 24> kStepGround{0, 1, 0,  2,  3, 4, 5, 0, 0, 0, 6,  7,
                                                   8, 9, 10, 11, 0, 0, 0, 0, 0, 0, 12, 0};
std::uint32_t step_seed = 0;

// The highest step face (shown) under `p` (the map's axes, KH2's units) from `up` over it to `down` under it, facing
// up (dk::Ray::intersectPolygon 0x751c0 takes a face only from its front): its height into `y`. Null with none.
// `floors`: only the faces that stop the player (what a character's own collision stands on: no water surface).
const kh2::CollisionFace *step_face(const Map &map, const std::array<float, 3> &p, float up, float down, float &y,
                                    bool floors = false)
{
    const auto cell = map.step_cells.find(
        cell_key(static_cast<int>(std::floor(p[0] / kColorCell)), static_cast<int>(std::floor(p[2] / kColorCell))));
    if (cell == map.step_cells.end())
        return nullptr;
    const kh2::CollisionFace *best = nullptr;
    for (std::uint32_t i : cell->second) {
        const kh2::CollisionFace &f = map.step_faces[i];
        if ((f.group < 64 && ((map.groups_now >> f.group) & 1U) == 0) ||
            (floors && (f.surface & kh2::kStopsPlayer) == 0))
            continue;
        const auto &c = f.corners;
        const float ux = c[1][0] - c[0][0], uy = c[1][1] - c[0][1], uz = c[1][2] - c[0][2];
        const float vx = c[2][0] - c[0][0], vy = c[2][1] - c[0][1], vz = c[2][2] - c[0][2];
        const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        if (!(ny > 0.0F))
            continue;
        // inside on the floor plan (each edge's side, as its normal's y over 0 winds it), then its plane's height
        const auto side = [&](std::size_t a, std::size_t b) {
            return (c[b][2] - c[a][2]) * (p[0] - c[a][0]) - (c[b][0] - c[a][0]) * (p[2] - c[a][2]);
        };
        if (side(0, 1) < 0.0F || side(1, 2) < 0.0F || side(2, 0) < 0.0F)
            continue;
        const float h = c[0][1] - (nx * (p[0] - c[0][0]) + nz * (p[2] - c[0][2])) / ny;
        if (h <= p[1] + up && h >= p[1] - down && (best == nullptr || h > y)) {
            best = &f;
            y = h;
        }
    }
    return best;
}
} // namespace

bool step(int action, const std::array<float, 3> &body, const std::array<float, 3> *foot,
          const std::array<float, 3> *toes, const std::array<float, 3> &facing)
{
    const unsigned now = khdays_link_frame();
    if (lit_map == nullptr || lit_map->effects == nullptr || map_frame == 0 || now - map_frame > 1U)
        return false;
    // (the map drawn last is one of `maps`, which own it: its effects run there)
    Map &map = *const_cast<Map *>(lit_map);
    const Mat back = affine_inverse(room_world);
    const auto into = [&](const std::array<float, 3> &p, float w) {
        std::array<float, 3> q{};
        for (std::size_t r = 0; r < 3; ++r)
            q[r] = (back[r] * p[0] + back[4 + r] * p[1] + back[8 + r] * p[2] + w * back[12 + r]) / kDaysPerKh2;
        return q;
    };
    // the ground: KH2's is the face the object's own collision stands on (YS::OBJ::get_ground 0x471814: OnGround of
    // the OnPolygonInfo YS::OBJ::move_at_bg fills, dk::Octree::getOnPolygonInfo's m_ground of its OnPolyId); here the
    // floor under where it stands, a face that stops the player (a water surface over it, ground 0 in tt36, is none)
    const std::array<float, 3> at = into(body, 1.0F);
    float ground_y = 0.0F;
    const kh2::CollisionFace *ground = step_face(map, at, 50.0F, 100.0F, ground_y, true);
    const std::uint8_t bit = ground != nullptr && ground->color < kStepGround.size() ? kStepGround[ground->color] : 0;
    if (bit == 0 || action < -32 || action > 31)
        return false;
    // ryj::PAX::search_id 0x2b5f64: the first record whose Category has both bits, then ryj::PAX::start 0x2b57e4
    // starts the first record of its Id
    const std::uint64_t want = (1ULL << bit) | (1ULL << static_cast<unsigned>(action + 32));
    const auto &elements = map.effects->elements();
    std::size_t found = elements.size();
    for (std::size_t i = 0; i < elements.size() && found == elements.size(); ++i)
        if (elements[i].has_record && (elements[i].category & want) == want)
            found = i;
    if (found == elements.size())
        return false;
    for (std::size_t i = 0; i < found; ++i)
        if (elements[i].has_record && elements[i].id == elements[found].id) {
            found = i;
            break;
        }
    // actions 0-19 on a foot (even the left): the floor under it from the object's height (YS::BG::GetFootPrintPos
    // 0x40d920: 50 over to 100 under), facing from the foot to its toes on the floor plan; others where it stands,
    // facing as it faces (YS::MATH::VectorToAngle 0x4c1168: x from the pitch, y about the up axis)
    std::array<float, 3> place = at, dir = into(facing, 0.0F);
    if (action >= 0 && action <= 19 && foot != nullptr && toes != nullptr) {
        const std::array<float, 3> f = into(*foot, 1.0F), t = into(*toes, 1.0F);
        float y = 0.0F;
        if (step_face(map, {f[0], at[1], f[2]}, 50.0F, 100.0F, y) == nullptr)
            return false;
        place = {f[0], y, f[2]};
        dir = {t[0] - f[0], 0.0F, t[2] - f[2]};
    }
    // KH2's axes (y and z the other way) for the angles
    const float kx = dir[0], ky = -dir[1], kz = -dir[2];
    const float flat = std::sqrt(kx * kx + kz * kz);
    if (!(flat > 0.0F) && ky == 0.0F)
        return false;
    Mat turn = turn_xyz(std::atan2(-ky, flat), std::atan2(kx, kz), 0.0F);
    for (std::size_t c = 0; c < 3; ++c) { // (as a group's elements: KH2's world turned into the room's)
        turn[c * 4 + 1] = -turn[c * 4 + 1];
        turn[c * 4 + 2] = -turn[c * 4 + 2];
    }
    try {
        MapEffect e(*map.effects, found, 0x53000000U | (step_seed++ & 0xffffffU));
        e.world = place_of(place, turn, elements[found].scale);
        map.effect_runs.push_back(std::move(e));
    } catch (const std::exception &x) {
        khdays_log("kh2 map: %s's step effect %zu not played (%s)", map.file.c_str(), found, x.what());
        return false;
    }
    return true;
}

Mat affine_inverse(const Mat &m);
Mat draw_to_world();

bool light(float rgb[3], int *index_out, float at_out[3])
{
    const unsigned now = khdays_link_frame();
    if (lit_map == nullptr || lit_map->color_faces.empty() || map_frame == 0 || now - map_frame > 1U)
        return false;
    // the model's origin in the room's units: into the world as its draw places it (an enemy's FlushP has its camera
    // and base in the projection: its position matrix alone is no view), then the room's place there undone
    Mat place{}, vector{}, proj{};
    khdays_g3d_matrices(place.data(), vector.data(), proj.data());
    const Mat world = mul(draw_to_world(), place);
    const Mat back = affine_inverse(room_world);
    const auto at = [&](int r) {
        return back[r] * world[12] + back[4 + r] * world[13] + back[8 + r] * world[14] + back[12 + r];
    };
    const float x = at(0), y = at(1), z = at(2);
    // from half a metre over its feet (a Days model stands on its origin), in the map's model axes
    const int index = color_index_at(*lit_map, {x / kDaysPerKh2, y / kDaysPerKh2 + 50.0F, z / kDaysPerKh2});
    // (KHDAYS_TRACE_KH2_LIGHT is said by the caller, each model's own: models.cpp)
    if (index_out != nullptr)
        *index_out = index;
    if (at_out != nullptr) {
        at_out[0] = x;
        at_out[1] = y;
        at_out[2] = z;
    }
    const kh2::Rgba &color = lit_map->color.on_colors[static_cast<std::size_t>(index)];
    for (int k = 0; k < 3; ++k)
        rgb[k] = static_cast<float>(color[static_cast<std::size_t>(k)]) / 128.0F;
    return true;
}

namespace {
int shadow_level_at(const float feet[3])
{
    const unsigned now = khdays_link_frame();
    if (lit_map == nullptr || map_frame == 0 || now - map_frame > 1U)
        return -1;
    const Mat back = affine_inverse(room_world);
    std::array<float, 3> q{};
    for (std::size_t r = 0; r < 3; ++r)
        q[r] = (back[r] * feet[0] + back[4 + r] * feet[1] + back[8 + r] * feet[2] + back[12 + r]) / kDaysPerKh2;
    q[1] += 50.0F;
    const kh2::CollisionFace *f = color_face_at(*lit_map, q);
    return f != nullptr ? f->level : 0;
}

struct FadedAlpha {
    float alpha = 0.0F;
    unsigned frame = 0;
};
std::unordered_map<std::uintptr_t, FadedAlpha> faded_alphas;

float shadow_light_alpha_of(std::uintptr_t owner, const float feet[3])
{
    const unsigned now = khdays_link_frame();
    if (lit_map == nullptr || map_frame == 0 || now - map_frame > 1U)
        return -1.0F;
    const Mat back = affine_inverse(room_world);
    std::array<float, 3> q{};
    for (std::size_t r = 0; r < 3; ++r)
        q[r] = (back[r] * feet[0] + back[4 + r] * feet[1] + back[8 + r] * feet[2] + back[12 + r]) / kDaysPerKh2;
    q[1] += 50.0F; // (from half a metre over its feet, as light())
    const kh2::CollisionFace *f = color_face_at(*lit_map, q);
    const int index = f != nullptr && f->color < 16 ? f->color : 0; // (getOnColorTable(.., 0) with none)
    const float target = static_cast<float>(lit_map->color.on_colors[static_cast<std::size_t>(index)][3]) / 128.0F;
    if (faded_alphas.size() > 1024)
        for (auto it = faded_alphas.begin(); it != faded_alphas.end();)
            it = now - it->second.frame > 600U ? faded_alphas.erase(it) : std::next(it);
    const auto [it, fresh] = faded_alphas.try_emplace(owner);
    FadedAlpha &a = it->second;
    const double ticks = static_cast<double>(now - a.frame) * khdays_link_frame_seconds() * 60.0;
    const float step = static_cast<float>(ticks) * 16.0F / 128.0F;
    a.alpha = fresh || now < a.frame || ticks > 30.0 ? target : a.alpha + std::clamp(target - a.alpha, -step, step);
    a.frame = now;
    return a.alpha;
}
} // namespace

// A `room_frame`'s matrix (column vectors): p' = s Ry(turn) p + t, x' = cos x + sin z, z' = -sin x + cos z
Mat fit_matrix(const std::array<double, 5> &f)
{
    const double a = f[1] * 3.14159265358979323846 / 180.0;
    const auto s = static_cast<float>(f[0]), c = static_cast<float>(std::cos(a)), n = static_cast<float>(std::sin(a));
    Mat m{};
    m[0] = s * c;
    m[2] = -s * n;
    m[5] = s;
    m[8] = s * n;
    m[10] = s * c;
    m[12] = static_cast<float>(f[2]);
    m[13] = static_cast<float>(f[3]);
    m[14] = static_cast<float>(f[4]);
    m[15] = 1.0F;
    return m;
}

// A map's frame (its place in the room: days::MapFrame, rows of a 3x4) as a matrix of ours (column-major)
Mat frame_matrix(const khdays::assets::days::MapFrame &f)
{
    const auto r = f.matrix();
    Mat m{};
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < 3; ++j)
            m[j * 4 + i] = static_cast<float>(r[4 * i + j]);
        m[12 + i] = static_cast<float>(r[4 * i + 3]);
    }
    m[15] = 1.0F;
    return m;
}

// The space the draw now going on places its position matrix in, into the world (models.cpp draw_space's): after
// Flush the position started at camera x base, after FlushP at identity with camera and base in the projection, after
// Gfx_ApplyBaseTransform at the model's place in the world
Mat draw_to_world()
{
    float base[16], camera[16];
    const int flushed = khdays_g3d_base(base);
    if (khdays_g3d_camera_in_projection() != 0)
        return kIdentity;
    if (flushed == 2) {
        Mat m{};
        std::copy(base, base + 16, m.begin());
        return m;
    }
    if (khdays_g3d_camera(camera) == 0)
        return kIdentity;
    Mat c{};
    std::copy(camera, camera + 16, c.begin());
    return affine_inverse(c);
}

// An affine matrix's inverse (column vectors)
Mat affine_inverse(const Mat &m)
{
    const auto at = [&](int r, int c) { return m[static_cast<std::size_t>(c * 4 + r)]; };
    const float det = at(0, 0) * (at(1, 1) * at(2, 2) - at(1, 2) * at(2, 1)) -
                      at(0, 1) * (at(1, 0) * at(2, 2) - at(1, 2) * at(2, 0)) +
                      at(0, 2) * (at(1, 0) * at(2, 1) - at(1, 1) * at(2, 0));
    Mat out{};
    if (det == 0.0F)
        return out;
    const auto put = [&](int r, int c, float v) { out[static_cast<std::size_t>(c * 4 + r)] = v / det; };
    put(0, 0, at(1, 1) * at(2, 2) - at(1, 2) * at(2, 1));
    put(0, 1, at(0, 2) * at(2, 1) - at(0, 1) * at(2, 2));
    put(0, 2, at(0, 1) * at(1, 2) - at(0, 2) * at(1, 1));
    put(1, 0, at(1, 2) * at(2, 0) - at(1, 0) * at(2, 2));
    put(1, 1, at(0, 0) * at(2, 2) - at(0, 2) * at(2, 0));
    put(1, 2, at(0, 2) * at(1, 0) - at(0, 0) * at(1, 2));
    put(2, 0, at(1, 0) * at(2, 1) - at(1, 1) * at(2, 0));
    put(2, 1, at(0, 1) * at(2, 0) - at(0, 0) * at(2, 1));
    put(2, 2, at(0, 0) * at(1, 1) - at(0, 1) * at(1, 0));
    for (int r = 0; r < 3; ++r)
        out[static_cast<std::size_t>(12 + r)] =
            -(out[static_cast<std::size_t>(r)] * m[12] + out[static_cast<std::size_t>(4 + r)] * m[13] +
              out[static_cast<std::size_t>(8 + r)] * m[14]);
    out[15] = 1.0F;
    return out;
}

bool claims(const char *file, u32 offset)
{
    // the world's archive served without the maps (off in the settings, a multiplayer session): the game's rooms
    if (file == nullptr || !khdays_kh2_maps_live())
        return false;
    const std::string key = key_of(file, offset);
    auto it = maps.find(key);
    if (it == maps.end()) {
        char name[160];
        std::unique_ptr<Map> map;
        if (khdays_names_model(file, offset, name, static_cast<int>(sizeof(name))))
            map = read_settings(name);
        it = maps.emplace(key, std::move(map)).first;
    }
    Map *map = it->second.get();
    if (map == nullptr)
        return false;
    const bool room_drawn = map_frame != 0 && khdays_link_frame() - map_frame <= 1U;
    if (map->group >= 0) // a map's group in this model's place, while a map is drawn
        return room_drawn;
    // (an object's, while the room is drawn as that map)
    const std::string &in = map->room_map.empty() && map->prop ? map->file : map->room_map;
    if (!in.empty() && (!room_drawn || lit_map == nullptr || lit_map->file != in))
        return false;
    if (map->prop) { // its parts of a map
        if (!map->loaded)
            load_prop(*map, file, offset);
        return !map->failed;
    }
    if (!map->hide && !map->loaded) {
        load(*map);
        if (!map->failed)
            load_marks(*map, file, offset);
    }
    return map->hide || !map->failed;
}

// How much higher a cutscene's map is drawn (`scene_rise`, `shot_rise`), the room model `placed` (a hundredth of a unit
// tells its height: the scene's own number) and the camera at `eye` when it is `known`
float risen(const Map &map, const Mat &placed, const std::array<float, 3> &eye, bool known)
{
    float by = 0.0F;
    for (const SceneRise &rise : map.rises)
        if (std::fabs(placed[13] - rise.at) < 0.01F)
            by += rise.by;
    if (!known || map.climbs.empty())
        return by;
    const Mat back = affine_inverse(placed);
    std::array<float, 3> at{};
    for (std::size_t r = 0; r < 3; ++r)
        at[r] = back[r] * eye[0] + back[4 + r] * eye[1] + back[8 + r] * eye[2] + back[12 + r];
    Corner c;
    c.x = at[0], c.y = at[1], c.z = at[2];
    for (const ShotRise &rise : map.climbs) {
        if (!in_box(rise.camera, c))
            continue;
        const auto axis = static_cast<std::size_t>(rise.axis);
        const float low = rise.camera[axis], high = rise.camera[axis + 3];
        by += rise.low + (rise.high - rise.low) * (at[axis] - low) / std::max(high - low, 1e-3F);
    }
    return by;
}

void begin(const char *file, u32 offset, float ride)
{
    const auto it = maps.find(key_of(file, offset));
    drawing = it != maps.end() ? it->second.get() : nullptr;
    if (drawing != nullptr) {
        drawing->closed_now = false;
        // (a draw without the room model's animation keeps the ride where it was, said once)
        if (ride >= 0.0F)
            drawing->ride_now = ride;
        else if (drawing->ride && !drawing->ride_unknown_said) {
            drawing->ride_unknown_said = true;
            khdays_log("kh2 map: %s drawn without its room model's animation: its ride kept as it was",
                       drawing->file.c_str());
        }
    }
    if (drawing != nullptr && drawing->group < 0 && !drawing->hide && !drawing->prop)
        ++begun_undrawn;
    float vector[16];
    khdays_g3d_matrices(position.data(), vector, projection.data());
    if (drawing != nullptr && drawing->prop) {
        drawing->prop_placed = false; // (where the game has the object: its first shape's matrix, shape())
        return;
    }
    // (its kept shapes: shifted from the room model's place as the game gave it)
    begun_game = position;
    // a cutscene's room (its stage) drawn where the scene puts it, its scale taken out: the room's turn and shift. The
    // room stands with no turn at the world's origin (assumed: the cutscene renders' stage places, op 1.2 on actor 13)
    if (drawing != nullptr && drawing->group < 0 && !drawing->hide && khdays_kh2_cutscene() != 0 &&
        khdays_g3d_camera_in_projection() == 0) {
        Mat placed = mul(draw_to_world(), begun_game);
        for (int c = 0; c < 3; ++c) {
            const float l = std::hypot(placed[c * 4], placed[c * 4 + 1], placed[c * 4 + 2]);
            for (int r = 0; r < 3 && l > 0.0F; ++r)
                placed[c * 4 + r] /= l;
        }
        cutscene_room = placed;
        cutscene_room_frame = khdays_link_frame();
    }
    // `room_frame`: the map's draws, lights and feet in the room's frame by the fit undone (or by its `map_frame`)
    if (drawing != nullptr && drawing->room_framed) {
        position = mul(position, drawing->map_framed ? frame_matrix(drawing->frame)
                                                     : affine_inverse(fit_matrix(drawing->room_frame)));
    } else if (drawing != nullptr) {
        // the places are the room's own, so the map is drawn in the room's frame, put there by its room's collision
        // settings' `map_frame`
        if (const auto frame = khdays::kh2_collision::map_frame(drawing->file)) {
            const auto &f = *frame;
            if (!drawing->frame_told) {
                drawing->frame_told = true;
                khdays_log("kh2 map: %s drawn in its room's frame: scale %.6f %.6f %.6f, turned %.4f %.4f %.4f "
                           "degrees, at %.4f %.4f %.4f",
                           drawing->file.c_str(), f.scale[0], f.scale[1], f.scale[2], f.turn[0], f.turn[1], f.turn[2],
                           f.shift[0], f.shift[1], f.shift[2]);
            }
            position = mul(position, frame_matrix(f));
        }
    }
    begun_world = mul(draw_to_world(), position);
    {
        float camera[16];
        if (khdays_g3d_camera(camera) != 0) {
            Mat c{};
            std::copy(camera, camera + 16, c.begin());
            const Mat world = affine_inverse(c);
            const std::array<float, 3> eye{world[12], world[13], world[14]};
            // a cutscene's camera said as it moves (half a unit, at most twice a second): where its shots stand
            static std::array<float, 3> said{1e9F, 1e9F, 1e9F};
            static unsigned said_frame;
            const unsigned now = khdays_link_frame();
            if (khdays_kh2_cutscene() != 0 && now - said_frame >= 30U &&
                std::hypot(eye[0] - said[0], eye[1] - said[1], eye[2] - said[2]) > 0.5F) {
                said = eye;
                said_frame = now;
                khdays_log("kh2 map: a cutscene's camera at %.3f %.3f %.3f (Days's world), %s drawn", eye[0], eye[1],
                           eye[2], drawing != nullptr ? drawing->file.c_str() : "a map");
            }
            drawn_eye = eye;
            drawn_eye_frame = now;
        }
    }
    // `scene_rise`, `shot_rise`: the map's height in this cutscene, or in its shot
    if (drawing != nullptr && khdays_kh2_cutscene() != 0) {
        const Mat placed = mul(draw_to_world(), begun_game);
        const float by = risen(*drawing, placed, drawn_eye, drawn_eye_frame == khdays_link_frame());
        if (by != 0.0F) {
            begun_world[13] += by;
            position = mul(affine_inverse(draw_to_world()), begun_world);
        }
    }
    // KHDAYS_TRACE_KH2_PLACES: where each map is drawn (its origin in Days's world), every 60th draw
    static const bool trace = std::getenv("KHDAYS_TRACE_KH2_PLACES") != nullptr;
    static unsigned draws;
    if (trace && drawing != nullptr && draws++ % 60 == 0)
        khdays_log("kh2 map: %s drawn with its origin at %.3f %.3f %.3f (Days's world), its x axis %.3f %.3f %.3f",
                   drawing->file.c_str(), static_cast<double>(begun_world[12]), static_cast<double>(begun_world[13]),
                   static_cast<double>(begun_world[14]), static_cast<double>(begun_world[0]),
                   static_cast<double>(begun_world[1]), static_cast<double>(begun_world[2]));
}

void shape(const KhdaysG3dMaterial &material)
{
    if (drawing != nullptr && drawing->prop && !drawing->prop_placed) {
        // its joint as the game's animation has it now (a door sliding): the shape's matrix, its rest undone
        drawing->prop_placed = true;
        float vector[16];
        khdays_g3d_matrices(position.data(), vector, projection.data());
        position = mul(position, drawing->prop_rest);
        return;
    }
    // A `group` model's shape: closed when not wholly see-through and, `unscrolled`, its picture where it lies, as the
    // game's material set it just now: Days's shutter is drawn open too, its texture scrolled half a picture to its
    // clear half (wd_tt#7's BTA0: shutter_open2 0.5, shutter_close 0; Ov002_BuildModelSlot binds animation 0 or 2 by
    // the gate's link row; NNS loads the scroll as the texture matrix, NNSi_G3dSendTexMtxMode0)
    Map *map = drawing;
    if (map == nullptr || map->group < 0)
        return;
    float tm[16];
    khdays_g3d_texture_matrix(tm);
    const unsigned texgen = material.tex >> 30;
    // TEXCOORD's mode adds rows 2 and 3 to s and t (g3d_geometry.c command 0x22), in 16ths of a texel
    const float ds = (tm[8] + tm[12]) / 16.0F, dt = (tm[9] + tm[13]) / 16.0F;
    const bool scrolled = texgen == 1u && (std::fabs(ds) >= 1.0F || std::fabs(dt) >= 1.0F);
    const bool closed = ((material.attr >> 16) & 31u) != 0u && (!map->unscrolled || !scrolled);
    map->closed_now = map->closed_now || closed;
    char state[96];
    std::snprintf(state, sizeof(state), "texgen %u, its texture moved %.1f, %.1f texels, alpha %u: %s", texgen, ds, dt,
                  (material.attr >> 16) & 31u, closed ? "closed" : "open");
    if (map->last_state != state) {
        map->last_state = state;
        khdays_log("kh2 map: %s group %d's game model drawn: %s", map->links.front().first.c_str(), map->group, state);
    }
}

bool camera_eye(std::array<float, 3> &eye)
{
    if (drawn_eye_frame == 0 || khdays_link_frame() - drawn_eye_frame > 2U)
        return false;
    eye = drawn_eye;
    return true;
}

// A kept shape's move in the room model's own units: its line's shift; false: none
bool kept_move(const std::array<float, 3> &shift, Mat &m)
{
    m = kIdentity;
    if (shift[0] == 0.0F && shift[1] == 0.0F && shift[2] == 0.0F)
        return false;
    for (std::size_t k = 0; k < 3; ++k)
        m[12 + k] = shift[k];
    return true;
}

// A `prop` drawn: its part of the map by the game object's own matrix, as the map's own triangles are drawn (KH2's
// vertex colours alone, the room's fog), its polygons see-through as the game's material has them
// pppKeLnsLpTOtFunc's test (kh2_effect.cpp flare_seen): the part of an 8 x 4 grid over the rectangle at `at` (the
// effects' view, `view` with its scale taken out into `scale`) that the eye sees past the map's opaque triangles drawn
// this frame. Its characters, pieces and see-through pass not in it (KH2 reads its depth buffer, all of them in it)
float flare_seen(const Map &map, const fx::Matrix &view, const std::array<float, 3> &scale,
                 const std::array<float, 3> &at, float half_x, float half_y)
{
    using V = std::array<float, 3>;
    // the view's point in the background's corners' space: the effects' world (the room's axes, KH2's units)
    // in Days's units (make_packets: a background's corners times kDaysPerKh2, a piece's not)
    const auto room = [&](float x, float y, float z) {
        const V q{x - view[12], y - view[13], z - view[14]};
        V p{};
        for (std::size_t i = 0; i < 3; ++i)
            p[i] = (q[0] * view[i * 4] + q[1] * view[i * 4 + 1] + q[2] * view[i * 4 + 2]) / scale[i] * kDaysPerKh2;
        return p;
    };
    const auto minus = [](const V &a, const V &b) { return V{a[0] - b[0], a[1] - b[1], a[2] - b[2]}; };
    const auto dot = [](const V &a, const V &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const auto cross = [](const V &a, const V &b) {
        return V{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    };
    constexpr int kAcross = 8, kDown = 4;
    const V eye = room(0, 0, 0), middle = room(at[0], at[1], at[2]);
    std::array<V, kAcross * kDown> rays{};
    for (int j = 0; j < kDown; ++j)
        for (int i = 0; i < kAcross; ++i) {
            const float u = (2.0F * static_cast<float>(i) + 1.0F) / kAcross - 1.0F;
            const float v = (2.0F * static_cast<float>(j) + 1.0F) / kDown - 1.0F;
            rays[static_cast<std::size_t>(j * kAcross + i)] =
                minus(room(at[0] + u * half_x, at[1] + v * half_y, at[2]), eye);
        }
    const V way = minus(middle, eye);
    const float length = std::sqrt(dot(way, way));
    if (length <= 0.0F)
        return 1.0F;
    const V unit{way[0] / length, way[1] / length, way[2] / length};
    const float smallest = std::min({scale[0], scale[1], scale[2]});
    const float spread = // the grid's radius a unit away (half_x, half_y in the view's KH2 units)
        std::hypot(half_x, half_y) * kDaysPerKh2 / std::max(smallest, 1e-6F) / length;
    std::array<bool, kAcross * kDown> hidden{};
    int seen = kAcross * kDown;
    const auto &entries = map.octree.entries;
    for (std::size_t e = 0; e < entries.size() && seen > 0; ++e) {
        if (e >= map.shown_entries.size() || map.shown_entries[e] == 0)
            continue;
        for (int pi : entries[e].packets) {
            const Packet &packet = map.background[static_cast<std::size_t>(pi)];
            if (packet.alpha)
                continue;
            for (const Triangle &t : packet.triangles) {
                const V a{t.corners[0].x, t.corners[0].y, t.corners[0].z};
                const V b{t.corners[1].x, t.corners[1].y, t.corners[1].z};
                const V c{t.corners[2].x, t.corners[2].y, t.corners[2].z};
                // left out unless its bounding ball comes near the grid's cone
                const V mid{(a[0] + b[0] + c[0]) / 3.0F, (a[1] + b[1] + c[1]) / 3.0F, (a[2] + b[2] + c[2]) / 3.0F};
                const float r =
                    std::sqrt(std::max({dot(minus(a, mid), minus(a, mid)), dot(minus(b, mid), minus(b, mid)),
                                        dot(minus(c, mid), minus(c, mid))}));
                const V to = minus(mid, eye);
                const float along = dot(to, unit);
                if (along < -r || along > length + r)
                    continue;
                const float off2 = dot(to, to) - along * along;
                const float reach = r + std::max(along, 0.0F) * spread;
                if (off2 > reach * reach)
                    continue;
                const V e1 = minus(b, a), e2 = minus(c, a), s = minus(eye, a);
                for (std::size_t k = 0; k < rays.size(); ++k) { // (Moller-Trumbore, either side, before the grid)
                    if (hidden[k])
                        continue;
                    const V h = cross(rays[k], e2);
                    const float det = dot(e1, h);
                    if (std::abs(det) < 1e-12F)
                        continue;
                    const float f = 1.0F / det, u = f * dot(s, h);
                    if (u < 0.0F || u > 1.0F)
                        continue;
                    const V qv = cross(s, e1);
                    const float v = f * dot(rays[k], qv);
                    if (v < 0.0F || u + v > 1.0F)
                        continue;
                    const float d = f * dot(e2, qv);
                    if (d > 1e-4F && d < 1.0F) {
                        hidden[k] = true;
                        --seen;
                    }
                }
            }
        }
    }
    return static_cast<float>(seen) / static_cast<float>(kAcross * kDown);
}

void draw_prop(const Map &map, const KhdaysG3dMaterial &material)
{
    const bool fogged = lit_map != nullptr && lit_map->color.fog_on();
    khdays_g3d_mod_kh2_fog(fogged ? 1 : 0);
    khdays_g3d_mod_kh2_map(1);
    Sender sender;
    sender.m = mul(projection, position);
    sender.view = position;
    sender.attr = (fogged ? material.attr & ~0x8000u : material.attr) & ~0x30u;
    sender.glow = lit_map != nullptr && lit_map->glow;
    sender.cull = (khdays_host_graphics_flags() & KHDAYS_HOST_NO_CULLING) == 0 &&
                  khdays_g3d_mod_cull_sides(&sender.kx, &sender.ky) != 0;
    for (const Packet &p : map.background)
        if (!p.alpha)
            sender.send(p);
    sender.flush_skips();
    // (two statues of one model are two draws: their triangles' keys by where each stands)
    const Mat world = mul(draw_to_world(), position);
    sender.key =
        (static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(&map)) * 0x9e3779b97f4a7c15ULL) ^
        cell_key(static_cast<int>(std::lround(world[12] * 8.0F)), static_cast<int>(std::lround(world[14] * 8.0F)));
    sender.opacity = static_cast<float>((material.attr >> 16) & 31u) / 31.0F;
    for (const Packet &p : map.background)
        if (p.alpha)
            sender.send_alpha(p);
    khdays_g3d_mod_kh2_map(0);
    khdays_g3d_mod_kh2_fog(0);
}

void end(const KhdaysG3dMaterial &material)
{
    Map *map = drawing;
    drawing = nullptr;
    // a `group` model seen when a shape of it was drawn closed (shape())
    if (map != nullptr && map->group >= 0 && map->closed_now)
        for (const auto &[file, g] : map->links)
            group_frame[file][static_cast<std::size_t>(g)] = khdays_link_frame();
    if (map == nullptr || map->hide || map->failed || map->group >= 0)
        return;
    if (map->prop) {
        draw_prop(*map, material);
        return;
    }
    const unsigned now = khdays_link_frame();
    // a map not drawn for more than a frame, said (the first 200)
    if (map_frame != 0 && now - map_frame > 1U && lit_map == map && gaps_said < 200U) {
        ++gaps_said;
        khdays_log("kh2 map: %s drawn again after %u game frames without it (%u of its room model's draws had no "
                   "shape of the game's)",
                   map->file.c_str(), now - map_frame - 1U, begun_undrawn > 0U ? begun_undrawn - 1U : 0U);
    }
    begun_undrawn = 0;
    map_frame = now;
    lit_map = map;
    room_world = begun_world;
    // a `group` model's group shown while the game draws that model (its settings read when it first does: a group
    // linked so must be left out of the map's `groups`), each change said in the session log
    std::uint64_t groups = map->groups;
    // the lift's (`ride_groups`): before its ride (the room model's animation at its start, or not given yet), riding,
    // after (at its end); its ticks the progress times the longest `ride_object` motion's length (360 with none)
    const bool riding = map->ride && map->ride_now > 0.0F && map->ride_now < 1.0F;
    float ride_length = 0.0F;
    for (const RideObject &o : map->ride_objects)
        if (!o.piece.motions.empty() && o.piece.motions[0] != nullptr)
            ride_length = std::fmax(ride_length, o.piece.motions[0]->length_ticks());
    if (map->ride_length > 0.0F)
        ride_length = map->ride_length;
    const float ride_ticks = std::fmax(0.0F, map->ride_now) * (ride_length > 0.0F ? ride_length : 360.0F);
    std::uint64_t restarted = 0; // `ride_restart`'s groups whose tick the ride passed since the last draw
    if (map->ride) {
        const int state = map->ride_now <= 0.0F ? 0 : map->ride_now >= 1.0F ? 2 : 1;
        for (const auto &[group, at] : map->ride_restarts)
            if (state != 0 && map->ride_ticks_last < at && ride_ticks >= at)
                restarted |= 1ULL << group;
        map->ride_ticks_last = state == 0 ? 0.0F : ride_ticks;
        groups = map->ride_groups[static_cast<std::size_t>(state)];
        // riding: the last `ride_switch` the ride's ticks have reached
        int switched = -1;
        for (std::size_t k = 0; state == 1 && k < map->ride_switches.size(); ++k)
            if (ride_ticks >= map->ride_switches[k].first)
                switched = static_cast<int>(k);
        if (switched >= 0)
            groups = map->ride_switches[static_cast<std::size_t>(switched)].second;
        if (state == 1 && switched != map->ride_switch_said) {
            map->ride_switch_said = switched;
            if (switched >= 0)
                khdays_log("kh2 map: %s riding from %.0f: groups %llx", map->file.c_str(),
                           static_cast<double>(map->ride_switches[static_cast<std::size_t>(switched)].first),
                           static_cast<unsigned long long>(groups));
        } else if (state != 1) {
            map->ride_switch_said = -2;
        }
        if (state != map->ride_said) {
            map->ride_said = state;
            static const char *const said[3] = {"before its ride", "riding", "after its ride"};
            khdays_log("kh2 map: %s %s: groups %llx", map->file.c_str(), said[state],
                       static_cast<unsigned long long>(groups));
        }
    }
    const auto linked = group_linked.find(map->file);
    const std::array<unsigned, 64> &frames = group_frame[map->file];
    for (std::size_t g = 0; linked != group_linked.end() && g < 64; ++g) {
        if (!linked->second[g])
            continue;
        const bool drawn = frames[g] != 0 && now - frames[g] <= 1U;
        groups = drawn ? groups | (1ULL << g) : groups & ~(1ULL << g);
        if (drawn != map->linked_shown[g]) {
            map->linked_shown[g] = drawn;
            khdays_log("kh2 map: %s group %zu %s (its game model %s)", map->file.c_str(), g, drawn ? "shown" : "hidden",
                       drawn ? "drawn closed" : "not drawn, see-through or scrolled open");
        }
    }
    map->groups_now = groups;

    // the map's effects: a group's elements started as it is shown (dk::Map::create, dk::Map::setVisibleGroup:
    // ryj::PAX::start_group), placed as their records say (KH2's world axes the room's as a piece's, in its
    // centimetres); a group hidden stops its own
    if (map->effects != nullptr) {
        const std::uint64_t started = (groups & ~map->effect_groups) | (restarted & groups),
                            stopped = map->effect_groups & ~groups;
        const auto &elements = map->effects->elements();
        for (MapEffect &e : map->effect_runs)
            if (elements[e.element].group < 64 && ((stopped >> elements[e.element].group) & 1U) != 0)
                e.run.stop();
        for (std::size_t i = 0; i < elements.size(); ++i) {
            const kh2::EffectElement &el = elements[i];
            if (!el.has_record || el.group >= 64 || ((started >> el.group) & 1U) == 0 ||
                std::find(map->effects_off.begin(), map->effects_off.end(), i) != map->effects_off.end())
                continue;
            try {
                MapEffect e(*map->effects, i, static_cast<std::uint32_t>(i));
                // KH2's world turned into the room's (y and z the other way), the element's own space left KH2's:
                // the effects' camera takes effects in KH2's axes (kh2_effects_fit.h weapon_camera)
                Mat turn = turn_xyz(el.rotate[0], el.rotate[1], el.rotate[2]);
                for (std::size_t c = 0; c < 3; ++c) {
                    turn[c * 4 + 1] = -turn[c * 4 + 1];
                    turn[c * 4 + 2] = -turn[c * 4 + 2];
                }
                // (`stretch`: its place moved as the map's corners there are; the room's z is KH2's turned)
                std::array<float, 3> at = stretched_place(*map, {el.translate[0], -el.translate[1], -el.translate[2]});
                for (const khdays::assets::days::GroupMove &m : map->moves) { // (`move_group`: with its group)
                    if (m.group != static_cast<int>(el.group))
                        continue;
                    const auto to = m.apply({at[0] * kDaysPerKh2, at[1] * kDaysPerKh2, at[2] * kDaysPerKh2});
                    for (std::size_t a = 0; a < 3; ++a)
                        at[a] = static_cast<float>(to[a] / kDaysPerKh2);
                    for (std::size_t c = 0; c < 3; ++c) {
                        const auto v = m.turned({turn[c * 4], turn[c * 4 + 1], turn[c * 4 + 2]});
                        for (std::size_t a = 0; a < 3; ++a)
                            turn[c * 4 + a] = static_cast<float>(v[a]);
                    }
                }
                e.world = place_of({at[0], at[1], at[2]}, turn, el.scale);
                map->effect_runs.push_back(std::move(e));
            } catch (const std::exception &x) {
                khdays_log("kh2 map: %s's effect %zu not played (%s)", map->file.c_str(), i, x.what());
            }
        }
        map->effect_groups = groups;
    }

    // KH2's fog (dk::MapColor::setFog: kn::VU1Draw::setFogRange, setFogLimiter) on the map's draws, in place of the
    // room's DS fog; its distances in the renderer's w (the DS's 0x1000 one): a KH2 unit 0.01 of the room's, the
    // room's to the view's by its matrix's scale, the view's depth to w by the projection's
    const bool fogged = map->color.fog_on();
    if (fogged) {
        const float view_scale =
            std::sqrt(position[0] * position[0] + position[1] * position[1] + position[2] * position[2]);
        const float w_scale = std::fabs(projection[11]);
        // a lens narrower than KH2's cameras ever are fogs by how near it shows things, not how far its eye stands
        // (he04's Sora memory: the upper screen's shot from 1024 units with a long lens, past the fog's end); a view
        // without depth (orthographic) is not fogged. The narrowest lens fogged as it is (10 degrees) is assumed.
        const float lens = std::fabs(projection[5]) > kLongLens ? std::fabs(projection[5]) / kLongLens : 1.0F;
        const float w_per_kh2 = kDaysPerKh2 * view_scale * w_scale * 4096.0F * lens;
        const bool deep = w_scale > 1e-4F;
        if (!map->fog_said || (lens > 1.0F && !map->lens_said) || (!deep && !map->flat_said)) {
            map->fog_said = true;
            map->lens_said = map->lens_said || lens > 1.0F;
            map->flat_said = map->flat_said || !deep;
            khdays_log("kh2 map: %s fog in w: room to view %.4f, view depth to w %.4f, lens %.1f: %.1f a KH2 unit%s",
                       map->file.c_str(), static_cast<double>(view_scale), static_cast<double>(w_scale),
                       static_cast<double>(lens), static_cast<double>(w_per_kh2),
                       deep ? "" : " (a view without depth: not fogged)");
        }
        fog = {2.0F, // the whole world's: KH2 fogs its characters and effects too
               map->color.fog_near * w_per_kh2,
               map->color.fog_far * w_per_kh2,
               deep ? map->color.fog_min : 0.0F,
               deep ? map->color.fog_max : 0.0F,
               static_cast<float>(map->color.fog_color[0]) / 255.0F,
               static_cast<float>(map->color.fog_color[1]) / 255.0F,
               static_cast<float>(map->color.fog_color[2]) / 255.0F};
        fog_frame = now;
    }
    // KH2's depth planes in the list's w: its near the area's, its far 4,000,000 (kn::Camera::init 0xda0e0;
    // g_FarHosei only in an event's or a gumi battle's camera), a KH2 unit's w the map's clip space's own (its w row's
    // length: the camera and the map's frame in it). The world's depth while a map is drawn is KH2's
    // (native3d.hlsl kh2_depth_at); a view without depth has none
    {
        const Mat clip = mul(projection, position);
        const float w_per_kh2 =
            kDaysPerKh2 * std::sqrt(clip[3] * clip[3] + clip[7] * clip[7] + clip[11] * clip[11]) * 4096.0F;
        if (w_per_kh2 > 0.0F && khdays_kh2_depth_line(clip.data(), kh2_near_of(map->file) * w_per_kh2,
                                                      4000000.0F * w_per_kh2, depth_planes.data()) != 0) {
            depth_frame = now;
        } else if (!map->depth_said) {
            map->depth_said = true;
            khdays_log("kh2 map: %s's view is not a perspective KH2's depth can follow: the world keeps Days's depth",
                       map->file.c_str());
        }
    }
    khdays_g3d_mod_kh2_fog(fogged ? 1 : 0);
    khdays_g3d_mod_kh2_map(1);
    Sender sender;
    sender.m = mul(projection, position);
    sender.view = position;
    // the room's attributes, its faces the triangle's; opaque (alpha 31): the map is the whole room, and the material
    // it is drawn in place of may fade on its own (tt08's in place of Days's sky, tt_08_1, which fades in over 60
    // game frames as the room is entered: the whole map with it)
    sender.attr = fogged ? material.attr & ~0x8000u : material.attr;
    sender.attr = (sender.attr & ~(31u << 16)) | (31u << 16);
    // modulated (the GS's TFX MODULATE: the picture times the vertex colour over 0x80), whatever the room's mode: a
    // toon or highlight room's would take its colours from Days's toon table
    sender.attr &= ~0x30u;
    // KH2 draws its background in its vertex colours alone (VU1CODE_BG: no lights), not the room material's lighting
    sender.light = {63.0F, 63.0F, 63.0F};
    sender.glow = map->glow;
    sender.cull = (khdays_host_graphics_flags() & KHDAYS_HOST_NO_CULLING) == 0 &&
                  khdays_g3d_mod_cull_sides(&sender.kx, &sender.ky) != 0;
    // KH2's ticks (60 a second) of the game's time: a game frame is two V-blanks or more (khdays_link_frame_seconds)
    if (map->ticks_frame == 0 || now < map->ticks_frame)
        map->ticks_frame = now;
    map->ticks += static_cast<double>(now - map->ticks_frame) * khdays_link_frame_seconds() * 60.0;
    map->ticks_frame = now;
    sender.ticks = map->ticks;

    if (khdays_kh2_cutscene() == 0)
        sender.shots |= kCutsceneOnly;
    // the `hide_shot` lines a cutscene's camera is in, its place taken into the map's by its draw's world undone
    if (!map->shots.empty() && khdays_kh2_cutscene() != 0 && drawn_eye_frame == now) {
        const Mat back = affine_inverse(begun_world);
        Corner eye;
        eye.x = back[0] * drawn_eye[0] + back[4] * drawn_eye[1] + back[8] * drawn_eye[2] + back[12];
        eye.y = back[1] * drawn_eye[0] + back[5] * drawn_eye[1] + back[9] * drawn_eye[2] + back[13];
        eye.z = back[2] * drawn_eye[0] + back[6] * drawn_eye[1] + back[10] * drawn_eye[2] + back[14];
        for (std::size_t k = 0; k < map->shots.size(); ++k)
            if (in_box(map->shots[k].camera, eye))
                sender.shots |= 1U << k;
    }

    // the effect keys of this map's alpha pass: the background's, then each sky's
    const std::uint64_t key =
        (static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(map)) * 0x9e3779b97f4a7c15ULL) | 1ULL;

    // the skies first, placed as the background is: dk::Map::create makes each at the origin, unturned, scale 1, and
    // dk::OctDrawFile::drawSkyObject draws it by that and the scene's camera (tt13's holds ground and cards a few
    // dozen units past its exits, not only a dome). KH2 draws a sky's opaque pass, then its alpha pass, its depth
    // written, before the map, which is tested against it (the HD build's Z clear clears nothing:
    // kn::send_VU1DRAW_CLEARZBUFFER): each pixel's depth its distance (KHDAYS_G3D_SKY_DISTANCE), as the map's far
    // pixels'. Sky 0 is never fogged: dk::Sky::Sky gives a sky of type 0 DrawParam flag 2, a fixed fog of 0xff
    // (none, kn::DrawParam::setPacket); sky 1 takes the map's
    Sender skies = sender;
    skies.cull = false;
    skies.sky = KHDAYS_G3D_SKY_DISTANCE;
    for (std::size_t s = 0; s < map->skies.size(); ++s) {
        skies.key = key + 2 * (s + 1);
        khdays_g3d_mod_kh2_fog(fogged && map->sky_names[s] != "SK0" ? 1 : 0);
        for (const Packet &p : map->skies[s])
            if (!p.alpha)
                skies.send(p);
        for (const Packet &p : map->skies[s])
            if (p.alpha)
                skies.send_alpha(p);
    }

    khdays_g3d_mod_kh2_fog(fogged ? 1 : 0);

    // the background by its draw entries: an entry of a group shown and not wholly past a side of the view drawn,
    // as KH2's dk::OctDrawFile::drawTree finds them (its box in KH2's world axes: the model's (x, -y, -z)); their
    // opaque packets then in the model's order, as kn::ModelBG draws its packets the found groups flag
    // (setDisplayFlag 0xf1f20, from drawTree's table): a decal after the wall it lies on (its Z test less or equal),
    // whichever entry the octree reaches first; the alpha pass's after all of them in KH2's order
    if (!map->mesh_tried && khdays_g3d_batches_on()) {
        map->mesh_tried = true;
        std::vector<KhdaysG3dMeshTriangle> mesh;
        for (const Packet &p : map->background) {
            map->mesh_first.push_back(static_cast<std::uint32_t>(mesh.size()));
            for (const Triangle &t : p.triangles) {
                KhdaysG3dMeshTriangle mt{};
                for (std::size_t c = 0; c < 3; ++c) {
                    const Corner &k = t.corners[c];
                    mt.corners[c] = {k.x, k.y, k.z, k.s, k.t, k.r, k.g, k.b, k.a, k.nx, k.ny, k.nz};
                }
                mt.bits = (t.two_sided ? KHDAYS_G3D_MESH_TWO_SIDED : 0U) | (t.bright ? KHDAYS_G3D_MESH_BRIGHT : 0U);
                mt.shots = t.shots;
                mesh.push_back(mt);
            }
        }
        map->mesh = khdays_g3d_mesh_add(mesh.data(), static_cast<std::int32_t>(mesh.size()));
        if (map->mesh == 0)
            map->mesh_first.clear();
    }
    const auto &entries = map->octree.entries;
    std::vector<char> &shown_entries = map->shown_entries;
    shown_entries.assign(entries.size(), 0);
    map->shadow_entries.assign(entries.size(), -1);
    constexpr int kUnlisted = -3, kLeftOut = -2;          // a packet's: in no entry, or its entry not drawn
    std::vector<int> &packet_shadow = map->packet_shadow; // else its entry's shadow entry (-1 none)
    packet_shadow.assign(map->background.size(), kUnlisted);
    for (std::size_t e = 0; e < entries.size(); ++e) {
        const kh2::DrawOctreeEntry &entry = entries[e];
        bool shown = entry.group < 64 && ((groups >> entry.group) & 1u) != 0;
        if (shown && sender.cull) {
            unsigned past = 0xfu;
            for (int c = 0; c < 8 && past != 0; ++c) {
                const float x = entry.box[(c & 1) != 0 ? 3 : 0] * kDaysPerKh2;
                const float y = -entry.box[(c & 2) != 0 ? 4 : 1] * kDaysPerKh2;
                const float z = -entry.box[(c & 4) != 0 ? 5 : 2] * kDaysPerKh2;
                const Mat &m = sender.m;
                past &= past_sides(m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13],
                                   m[3] * x + m[7] * y + m[11] * z + m[15], sender.kx, sender.ky);
            }
            shown = past == 0;
        }
        if (!shown) {
            for (int p : entry.packets)
                packet_shadow[static_cast<std::size_t>(p)] = kLeftOut;
            continue;
        }
        shown_entries[e] = 1;
        float corners[8][4];
        for (int c = 0; c < 8; ++c) {
            const float x = entry.box[(c & 1) != 0 ? 3 : 0] * kDaysPerKh2;
            const float y = -entry.box[(c & 2) != 0 ? 4 : 1] * kDaysPerKh2;
            const float z = -entry.box[(c & 4) != 0 ? 5 : 2] * kDaysPerKh2;
            for (int r = 0; r < 4; ++r)
                corners[c][r] = sender.m[r] * x + sender.m[4 + r] * y + sender.m[8 + r] * z + sender.m[12 + r];
        }
        const int shadow_entry = khdays_shadow_entry(entry.floor, corners);
        map->shadow_entries[e] = shadow_entry;
        for (int p : entry.packets)
            packet_shadow[static_cast<std::size_t>(p)] = shadow_entry;
    }
    for (std::size_t p = 0; p < map->background.size(); ++p) {
        const Packet &packet = map->background[p];
        if (packet.alpha || packet_shadow[p] == kUnlisted)
            continue;
        if (packet_shadow[p] == kLeftOut) {
            sender.skip(static_cast<std::uint32_t>(packet.triangles.size()));
            continue;
        }
        khdays_shadow_entry_again(packet.no_shadow ? -1 : packet_shadow[p]);
        if (!sender.send_batch(map->mesh, map->mesh_first.empty() ? 0U : map->mesh_first[p], packet))
            sender.send(packet);
    }
    khdays_shadow_entry_end();
    khdays_shadow_set_level_at(shadow_level_at);
    khdays_shadow_set_light_alpha_of(shadow_light_alpha_of);

    // KH2's spot (dk::Octree::calcSpotSize, dk::OctDrawFile::drawOneObject, dk::SpotBlend): outside an event, a piece
    // flagged a spot whose origin is nearer the view than the player's feet is drawn translucent about the player, in
    // a square 1.6 times the player's 2 metres on screen, its top a quarter of it over the head, KH2's mask over it
    // (shaders/g3d_polygon.hlsli kh2_spot_alpha); the player's place taken into the map's by its draw's world undone
    float player_w = 0.0F;
    std::array<float, 4> spot_now{};
    if (float at[3]; khdays_kh2_cutscene() == 0 && khdays_link_position(at) != 0) {
        // the feet in the map's space, and 2 metres over them there (KH2's 200 units, calcSpotSize's)
        const Mat back = affine_inverse(begun_world);
        std::array<float, 3> feet{};
        for (std::size_t r = 0; r < 3; ++r)
            feet[r] = back[r] * at[0] + back[4 + r] * at[1] + back[8 + r] * at[2] + back[12 + r];
        const auto clip = [&](float x, float y, float z) {
            std::array<float, 4> c{};
            for (std::size_t r = 0; r < 4; ++r)
                c[r] = sender.m[r] * x + sender.m[4 + r] * y + sender.m[8 + r] * z + sender.m[12 + r];
            return c;
        };
        const std::array<float, 4> f = clip(feet[0], feet[1], feet[2]);
        const std::array<float, 4> h = clip(feet[0], feet[1] + 200.0F * kDaysPerKh2, feet[2]);
        if (f[3] > 0.0F && h[3] > 0.0F) {
            // the DS's pixels (the viewport the whole screen, y down)
            const float fx = (f[0] / f[3] + 1.0F) * 128.0F, fy = (1.0F - f[1] / f[3]) * 96.0F;
            const float hy = (1.0F - h[1] / h[3]) * 96.0F;
            const float tall = fy - hy;
            if (tall > 0.0F) {
                player_w = f[3];
                spot_now = {fx, hy + 0.4F * tall, 0.8F * tall, 0.8F * tall};
            }
        }
    }
    bool any_spotted = false;
    // the spot's place among KH2's effects: its nearest piece's depth (dk::OctDrawFile::drawSpot 0xac4a8 writes each
    // spotted piece's calcObjZ into its SpotBlend's key as drawObjectAll goes far to near, so the nearest's stays)
    float spot_order = player_w;
    for (const PiecePlace &place : map->places)
        if (place.spot && player_w > 0.0F && place.group >= 0 && place.group < 64 &&
            ((groups >> place.group) & 1U) != 0)
            spot_order = std::min(spot_order, mul(sender.m, place.place)[15]);

    // the pieces (BOB) in their places, posed by their motions (kn::ModelObj: dk::ObjEntry), after the background
    std::vector<std::vector<Mat>> &posed_bones = map->posed_bones;
    posed_bones.resize(map->places.size());
    for (std::size_t r = 0; r < map->places.size(); ++r) {
        PiecePlace &place = map->places[r];
        const std::vector<kh2::Mat4> *joints = &place.rest;
        if (place.motion != nullptr) {
            const kh2::Mat4 identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            place.player->evaluate(*place.motion, motion_time(*place.motion, map->ticks + place.start_ticks), identity,
                                   nullptr);
            joints = &place.player->joints();
        }
        std::vector<Mat> &bones = posed_bones[r];
        bones.resize(joints->size());
        for (std::size_t j = 0; j < joints->size(); ++j)
            bones[j] = mul(place.place, (*joints)[j]);
        if (bones.empty())
            bones.push_back(place.place);
        const Piece &piece = map->pieces[static_cast<std::size_t>(place.piece)];
        place.spotted = false;
        // its group's hidden: its polygons counted, not made; lit by its place's colour (row flag 2)
        if (place.group < 0 || place.group >= 64 || ((groups >> place.group) & 1U) == 0) {
            sender.skip(piece.opaque_triangles);
            continue;
        }
        // seen through about the player (row flag 1): its origin's depth, calcObjZ's, nearer than the feet's
        place.spotted = place.spot && player_w > 0.0F && mul(sender.m, place.place)[15] < player_w;
        if (place.spotted && !map->spot_said) {
            map->spot_said = true;
            khdays_log("kh2 map: %s: placement %zu seen through about the player (KH2's spot), at %.1f %.1f, half "
                       "%.1f DS pixels",
                       map->file.c_str(), r, static_cast<double>(spot_now[0]), static_cast<double>(spot_now[1]),
                       static_cast<double>(spot_now[2]));
        }
        any_spotted = any_spotted || place.spotted;
        khdays_g3d_mod_kh2_spot(place.spotted ? 1 : 0, spot_order);
        const std::array<float, 3> light = sender.light;
        for (std::size_t k = 0; k < 3; ++k)
            sender.light[k] = light[k] * place.light[k];
        for (const Packet &p : piece.packets)
            if (!p.alpha) {
                pose_packet(p, bones, place.mirrored, map->posed);
                sender.send(map->posed);
            }
        sender.light = light;
        khdays_g3d_mod_kh2_spot(0, 0.0F);
    }
    if (any_spotted) {
        spot = spot_now;
        spot_frame = now;
    }

    // the lift's objects (`ride_object`), while its ride runs between their `from` and `until`: each its motion's
    // start to end over its `play` span (held before and after), faded in from its `from` and out once gone
    for (RideObject &o : map->ride_objects) {
        const bool on =
            riding && !o.piece.packets.empty() && ride_ticks >= o.from && (o.until < 0.0F || ride_ticks < o.until);
        if (on)
            o.gone_at = -1.0;
        else if (o.on && o.fade_out > 0.0F) {
            o.gone_at = map->ticks;
            o.gone_from = o.opacity;
        }
        if (map->ride_now <= 0.0F)
            o.gone_at = -1.0; // (the ride back at its start)
        o.on = on;
        const double gone = map->ticks - o.gone_at;
        o.opacity = on ? (o.fade > 0.0F ? std::fmin(1.0F, (ride_ticks - o.from) / o.fade) : 1.0F)
                    : o.gone_at >= 0.0 && gone < o.fade_out
                        ? o.gone_from * static_cast<float>(1.0 - gone / static_cast<double>(o.fade_out))
                        : 0.0F;
    }
    for (RideObject &o : map->ride_objects) {
        if (o.opacity <= 0.0F)
            continue;
        const float p0 = o.play_from >= 0.0F ? o.play_from : o.from;
        const float p1 = o.play_until >= 0.0F ? o.play_until
                         : o.until >= 0.0F    ? o.until
                                              : (map->ride_length > 0.0F ? map->ride_length : ride_length);
        const float length =
            !o.piece.motions.empty() && o.piece.motions[0] != nullptr ? o.piece.motions[0]->length_ticks() : 0.0F;
        pose_ride_object(o,
                         p1 > p0 ? length * std::fmin(1.0F, std::fmax(0.0F, (ride_ticks - p0) / (p1 - p0))) : length);
        const std::uint32_t attr = sender.attr;
        if (o.opacity < 1.0F) {
            const auto alpha = static_cast<std::uint32_t>(std::fmax(1.0F, std::round(31.0F * o.opacity)));
            sender.attr = (attr & ~(31u << 16)) | (alpha << 16);
        }
        for (const Packet &p : o.piece.packets)
            if (!p.alpha && (o.hide_part < 0 || p.part != o.hide_part)) {
                pose_packet(p, o.bones, false, map->posed);
                sender.send(map->posed);
            }
        sender.attr = attr;
    }
    sender.flush_skips();

    sender.key = key;
    // (in its entry's shadows, as KH2 draws a shadow over the alpha parts too: kn::ModelObj::drawShadow_ 0x124178)
    for (int p : map->alpha_packets) {
        const std::size_t e = map->packet_entry[static_cast<std::size_t>(p)];
        const Packet &packet = map->background[static_cast<std::size_t>(p)];
        if (shown_entries[e] != 0) {
            khdays_shadow_entry_again(packet.no_shadow ? -1 : map->shadow_entries[e]);
            sender.send_alpha(packet);
        }
    }
    khdays_shadow_entry_end();
    for (std::size_t r = 0; r < map->places.size(); ++r) {
        const PiecePlace &place = map->places[r];
        if (place.group < 0 || place.group >= 64 || ((groups >> place.group) & 1U) == 0)
            continue;
        const std::array<float, 3> light = sender.light;
        for (std::size_t k = 0; k < 3; ++k)
            sender.light[k] = light[k] * place.light[k];
        sender.key = key + 2 * (map->skies.size() + 1 + r);
        khdays_g3d_mod_kh2_spot(place.spotted ? 1 : 0, spot_order);
        for (const Packet &p : map->pieces[static_cast<std::size_t>(place.piece)].packets)
            if (p.alpha) {
                pose_packet(p, posed_bones[r], place.mirrored, map->posed);
                sender.send_alpha(map->posed);
            }
        khdays_g3d_mod_kh2_spot(0, 0.0F);
        sender.light = light;
    }
    for (std::size_t k = 0; k < map->ride_objects.size(); ++k) {
        const RideObject &o = map->ride_objects[k];
        if (o.opacity <= 0.0F)
            continue;
        sender.key = key + 2 * (map->skies.size() + 1 + map->places.size() + k);
        sender.opacity = o.opacity;
        for (const Packet &p : o.piece.packets)
            if (p.alpha && (o.hide_part < 0 || p.part != o.hide_part)) {
                pose_packet(p, o.bones, false, map->posed);
                sender.send_alpha(map->posed);
            }
        sender.opacity = 1.0F;
    }

    // the game's shapes the map draws itself (`keep ... dark`, `tex`, `tint`), where the game has them
    for (std::size_t i = 0; i < map->marks.size(); ++i) {
        const MapMark &mark = map->marks[i];
        Mat move{};
        kept_move(mark.shift, move);
        Sender marked = sender;
        marked.view = mul(begun_game, move);
        marked.m = mul(projection, marked.view);
        marked.key = key + 0x1000U + i;
        if (mark.packet.alpha) {
            marked.send_alpha(mark.packet);
        } else {
            marked.send(mark.packet);
            marked.flush_skips();
        }
    }

    khdays_g3d_mod_kh2_map(0); // (its effects are KH2 effects, tested as theirs)

    // the map's effects, run for the game's frames on the room's camera (the KH2 effects' own: kh2_fx_play.h)
    if (map->effects != nullptr && !map->effect_runs.empty()) {
        fx::Matrix view{}, proj{};
        std::copy(position.begin(), position.end(), view.begin()); // (column vectors' memory: row vectors')
        std::copy(projection.begin(), projection.end(), proj.begin());
        kh2::EffectCamera camera = khdays::kh2_effects::weapon_camera(view, proj, kDaysPerKh2);
        // the view's scale (the room model's, a `map_frame`'s) moved into each effect's world: KH2's view has none,
        // and the pieces it draws facing the screen (the sun, a lens flare) take the view's place of their source
        // but not its scale, so they were drawn that much smaller or larger than the map about them
        std::array<float, 3> scale{};
        for (std::size_t r = 0; r < 3; ++r) {
            const float *row = &camera.view[r * 4];
            scale[r] = std::sqrt(row[0] * row[0] + row[1] * row[1] + row[2] * row[2]);
            if (scale[r] <= 0.0F)
                scale[r] = 1.0F;
            for (std::size_t c = 0; c < 3; ++c)
                camera.view[r * 4 + c] /= scale[r];
        }
        if (!map->effect_scale_said) {
            map->effect_scale_said = true;
            khdays_log("kh2 map: %s's effects drawn at %.4f %.4f %.4f times KH2's size (the view's scale)",
                       map->file.c_str(), static_cast<double>(scale[0]), static_cast<double>(scale[1]),
                       static_cast<double>(scale[2]));
        }
        // KH2 tests a flare against its depth buffer: the card tests it against the frame's (gpu_raster3d.c
        // test_flares), its answer a frame or more later, kept by the run and line; until it comes (or without the
        // card), against the map's own opaque triangles here
        std::uint32_t run = 0;
        camera.seen = [&](std::uint32_t line, const std::array<float, 3> &at, float half_x, float half_y) {
            const std::uint32_t key = 0x464c0000U | (run & 0xffU) << 8 | (line & 0xffU);
            const fx::Matrix &p = camera.projection; // (row vectors: Days's clip space, effects' `units` 1 here)
            float centre[4];
            for (std::size_t j = 0; j < 4; ++j)
                centre[j] = at[0] * p[j] + at[1] * p[4 + j] + at[2] * p[8 + j] + p[12 + j];
            khdays_g3d_flare_test(key, centre, half_x * p[0], half_y * p[5]);
            float seen = 0.0F;
            return khdays_host_flare_seen(key, &seen) ? seen : flare_seen(*map, camera.view, scale, at, half_x, half_y);
        };
        for (MapEffect &e : map->effect_runs) {
            run = static_cast<std::uint32_t>(&e - map->effect_runs.data());
            // a record with flag 8 takes the map's light colour under it each frame, with 0x10 alone that colour's
            // grey (ryj::PAX::MANAGER::exec 0x2b7948, set_bg_color 0x2b6c20: dk::Octree::getColorInfo down from its
            // place, its point lights not read here); one bound to an object (flag 1) its object's: none on a map
            if (const kh2::EffectElement &el = map->effects->elements()[e.element];
                el.has_record && (el.flags & 1U) == 0 && (el.flags & 0x18U) != 0) {
                // (from 1 cm over its place: a step's place is its floor's, which a colour face may lie on)
                const int index = color_index_at(*map, {e.world[12], e.world[13] + 1.0F, e.world[14]});
                const kh2::Rgba &c = map->color.on_colors[static_cast<std::size_t>(index)];
                std::array<float, 4> colour{c[0] / 128.0F, c[1] / 128.0F, c[2] / 128.0F, 1.0F};
                if ((el.flags & 8U) == 0) // (KH2's grey: 0.30 r + 0.59 g + 0.11 b)
                    colour[0] = colour[1] = colour[2] = 0.30F * colour[0] + 0.59F * colour[1] + 0.11F * colour[2];
                e.run.set_colour(colour);
            }
            camera.world = e.world;
            for (std::size_t r = 0; r < 3; ++r)
                for (std::size_t c = 0; c < 3; ++c)
                    camera.world[r * 4 + c] *= scale[c];
            for (std::size_t c = 0; c < 3; ++c)
                camera.world[12 + c] *= scale[c];
            fx::advance(e.run, e.clock, camera, e.draws);
            if (e.run.done())
                e.draws.clear();
            // (weapon_camera's clip space is Days's already: scaled again, their w put them in front of the far walls)
            fx::submit(*map->effects, map->effects->elements()[e.element].block, e.draws, 1.0F, false);
        }
        map->effect_runs.erase(std::remove_if(map->effect_runs.begin(), map->effect_runs.end(),
                                              [](const MapEffect &e) { return e.run.done(); }),
                               map->effect_runs.end());
    }
    khdays_g3d_mod_kh2_fog(0);
    khdays_g3d_mod_kh2_map(0);
}

std::vector<KeptShape> kept_shapes(const char *file, u32 offset)
{
    const auto it = maps.find(key_of(file, offset));
    if (it == maps.end() || it->second == nullptr || it->second->group >= 0)
        return {};
    std::vector<KeptShape> kept = it->second->keep; // (some are drawn by the map itself: load_marks())
    kept.erase(std::remove_if(kept.begin(), kept.end(), [](const KeptShape &k) { return k.by_map(); }), kept.end());
    return kept;
}

bool kept_shape_move(const std::array<float, 3> &shift, float out[16])
{
    Mat m{};
    if (drawing == nullptr || !kept_move(shift, m))
        return false;
    // the current matrix C (the room model's B times the shape's node) times x is B m B^-1 C: the shape moved in the
    // room's frame, whatever node and scale it is drawn under
    float now[16], vector[16], projected[16];
    khdays_g3d_matrices(now, vector, projected);
    Mat current{};
    std::copy(now, now + 16, current.begin());
    const Mat x = mul(affine_inverse(current), mul(begun_game, mul(m, mul(affine_inverse(begun_game), current))));
    std::copy(x.begin(), x.end(), out);
    return true;
}

} // namespace khdays::kh2_map

extern "C" int khdays_kh2_map_glow(void)
{
    using namespace khdays::kh2_map;
    return lit_map != nullptr && lit_map->glow && map_frame != 0 && khdays_link_frame() - map_frame <= 1U ? 1 : 0;
}

extern "C" int khdays_kh2_map_cutscene_room(float out[16])
{
    using namespace khdays::kh2_map;
    if (cutscene_room_frame == 0 || khdays_link_frame() - cutscene_room_frame > 1U || khdays_kh2_cutscene() == 0)
        return 0;
    std::copy(cutscene_room.begin(), cutscene_room.end(), out);
    return 1;
}

extern "C" int khdays_kh2_map_spot(float out[4])
{
    using namespace khdays::kh2_map;
    if (spot_frame == 0 || khdays_link_frame() - spot_frame > 1U)
        return 0;
    std::copy(spot.begin(), spot.end(), out);
    return 1;
}

extern "C" int khdays_kh2_map_depth(float out[4])
{
    using namespace khdays::kh2_map;
    if (depth_frame == 0 || khdays_link_frame() - depth_frame > 1U)
        return 0;
    std::copy(depth_planes.begin(), depth_planes.end(), out);
    return 1;
}

extern "C" int khdays_kh2_map_fog(float out[8])
{
    using namespace khdays::kh2_map;
    if (fog_frame == 0 || khdays_link_frame() - fog_frame > 1U)
        return 0;
    std::copy(fog.begin(), fog.end(), out);
    return 1;
}
