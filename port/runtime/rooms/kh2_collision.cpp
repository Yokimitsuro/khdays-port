// A room's collision made from a KINGDOM HEARTS II map's own (kh2_collision.h, docs/KH2_MAPS.md "The collision").
#include "kh2_collision.h"
#include "kh1_drawn_ground.h"
#include "kh2_collision_cast.h"
#include "kh2_map_parts.h"
#include "kh2_placements.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <thread>
#include <tuple>
#include <unordered_map>

#include "khdays/assets/days_collision_build.h"
#include "khdays/assets/plan_mesh.h"
#include "khdays/assets/kh1_map.h"
#include "khdays/assets/kh2_map.h"
#include "khdays/assets/kh2_room.h"

extern "C" {
#include "../core/game_memory.h"
#include "../core/rom.h" // khdays_mods_find
#include "../core/session_log.h"
}

namespace khdays::kh2_collision {
namespace {

namespace kh1 = khdays::assets::kh1;
namespace kh2 = khdays::assets::kh2;
namespace days = khdays::assets::days;

constexpr float kDaysPerKh2 = 0.01F; // as the map is drawn (kh2_map/map.h)
// A face's key: who it stops, KH2's bits (kh2::kStopsPlayer ...), or CH_'s, the camera's; or the game's alone (a gate's,
// a wall's that opens: on and off as Days turns it)
constexpr std::uint16_t kStops = 0xF0, kCamera = 0x100, kAlways = 0x200;
// Beside who it stops: the camera's too, from its front (a CH_ face on it, corner for corner)
constexpr std::uint16_t kCameraToo = 0x1;
// Such a face of the game's the camera passes (`name ... camera_passes`, or named so: eye_passes)
constexpr std::uint16_t kCameraPasses = 0x400;
// KH2's own, kept for the body's pass (kh2_body.cpp): a face of kind WALL (its attribute's low four bits 2); one the
// body's pass skips (attribute bit 0x100000, `nohit_floor`: dk::OctCollFile::collideWithWorld); one of kind FLOOR (1)
constexpr std::uint16_t kWallKind = 0x800, kNoBody = 0x1000, kFloorKind = 0x2000;
// A ground of the game's kept naming nothing (`keep grounds`: Olympus Coliseum's platforms): also a floor of the body's
// pass, which alone lands a mover (Days's floor pass after it is kept for objects only, kh2_body.cpp). A ceiling of its
// kept so too (`keep ceilings`): Days's walls' pass has none, and a jump went up through nm room 7's bridge
constexpr std::uint16_t kKeptGround = 0x4000;
// A KH1 face its sweep (sub_140195180) never pushes the sphere out of, its ground search alone takes (type 0, KH1's
// ground alone: a stair's tread, a curb's top); the port's mark on such a face's surface, which KH2 leaves clear
constexpr std::uint16_t kGroundAlone = 0x8000;
constexpr std::uint32_t kKh1GroundAlone = 0x40000000U;
// A KH1 face that holds no body (passed, flag 0x200, or of a type kh1_body_face gives none: nm00_01's clock house
// treads, type 7), held as a stair's (type 0: its grounds the ground search's alone, its risers nothing) only inside a
// `solid` box; the port's mark, which KH2 leaves clear
constexpr std::uint32_t kKh1Passed = 0x20000000U;

// A KH2 ground kind (dk::DbgGround::getGroundName's 0-30) as Days's material byte, whose footsteps are
// Ov022_LookUpSlotCue's data_ov022_020b2654: 0 DIRT 1 STONE 2 WOOD 3 SAND 4 GRASS 5 METAL 6 WATER 7 CARPET 8 BOARD
// 9 CLOTH 10 GLASS, 11-13 none, SAND LAST in world 4 (eh): KH2's LAST, The World That Never Was's floor, is 3 there.
// KH2's NULL (no step, YS::OBJ::footstep) is 11; a kind Days has no surface of (ROOF, BONE, PAPER ...) -1, the
// room's own nearest ground's (docs/KH2_MAPS.md, "Footsteps").
int days_ground(int kh2)
{
    static constexpr std::array<std::int8_t, 31> kDays{
        11, 1, 1, 0, 0,  3,  3,  2,  8,  2,  4,  4,  4,  6,  6, -1, // NULL ... SNOW
        5,  5, 7, 9, -1, -1, -1, -1, -1, 10, -1, -1, -1, -1, 3};    // METAL ... LAST
    return kh2 >= 0 && kh2 < static_cast<int>(kDays.size()) ? kDays[static_cast<std::size_t>(kh2)] : -1;
}

// A KH1 ground kind (a face's flags >> 18 & 15, sub_140191D30: footstep.bin's row, sub_140295E00) as Days's material
// byte: KH1 names none, so each takes Days's own room's nearest ground (-1), what Days plays there; but 10, which
// KH1's movers also take while wading (sub_1402998A0: 10 to 12 by depth; assumed water), is Days's WATER 6
int kh1_ground(int kh1)
{
    return kh1 >= 10 && kh1 <= 12 ? 6 : -1;
}

std::filesystem::path u8(const std::string &path)
{
    return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

// Where this thread's room notes the files it looks for (replacements' `read`)
thread_local std::vector<FileRead> *noted = nullptr;

std::vector<unsigned char> read_mod_file(const std::string &relative, std::string &path_out)
{
    char path[512];
    const bool found = khdays_mods_find(relative.c_str(), path, static_cast<int>(sizeof(path))) != 0;
    if (noted != nullptr)
        noted->push_back(file_read(relative, found ? path : ""));
    if (!found)
        return {};
    path_out = path;
    std::ifstream in(u8(path), std::ios::binary);
    return {(std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()};
}

// The settings: `map <file>`, `groups <mask>` (hexadecimal: the groups whose faces are kept, all when not said),
// `wall <group> <name>` (that group's faces kept whatever `groups` says, named so: a Days gate's wall, col_wall<key>,
// which the game turns on and off with its gate), `keep <name> <x0> <z0> <x1> <z1>` (the game's faces naming it whose
// corners lie in that box, the room's own units, kept beside the map's: what the map lacks; `keep walls`, `grounds`
// or `ceilings` those naming nothing; `y <y0> <y1>` those between the heights; `shift <x> <y> <z>` after it moves them
// on the map; `except <x0> <z0> <x1> <z1>` not those wholly in that box), `catch <x0> <z0> <x1> <z1> [y <y0> <y1>]` (the grounds there a ledge may be caught on: catch_grounds),
// `bank_drawn <picture> <groups> [whole <y> <x0> <z0> <x1> <z1>] [by <x> <y> <z>] <x> <z> ...` (kh1_drawn_ground.h),
// `place <x> <y> <z> <map x> <map y> <map z>` (a place read exactly at that point of the room put there on the map),
// `drop <x0> <z0> <x1> <z1> [<y0> <y1>]` (the map's faces wholly in that box of the map, the room's units, between
// the heights when said, left out, the camera's too: a wall the map puts across a way the room keeps open;
// `bodies` at the end: not what stops attacks alone; `camera`: the camera's alone; `camera_walls <over>`:
// of those, the walls (normal's y to 0.5) taller than that, where Days's own walls stand for it; `walls`: the map's
// walls alone; `unseen`: KH1's walls the camera passes alone, where it draws nothing), `name
// <name> <x0> <z0> <x1> <z1>` (the map's faces wholly in that box named so and stopping everyone, as a `wall`
// group's: the map's own wall at its exit made the room's gate; `camera_passes`: not the camera, which the map's
// own, behind it, stops), `solid <x0> <y0> <z0> <x1> <y1> <z1>` (the map's
// faces wholly in that box stopping everyone, those facing up of kind FLOOR: a floor KH2's player never stands on,
// of kind WALL there; the camera's too), `move_group <group> <from x y z> <to x y z> <turn>` (that group's faces
// moved: days::GroupMove, as the map's settings draw it),
// `move_part <x0> <y0> <z0> <x1> <y1> <z1> <by x y z>` (its walls wholly in that box moved: a tree's, where the map's
// settings move its drawing; or the drawing's own `move_part` line, `joined`: the faces wholly in the box, uncut,
// `joined pieces`: of a KH1 map, the pieces of joined faces wholly in it, the camera's too, `gone`: left out),
// `move_pieces`, `move_faces` (the same of the pieces or faces named by a corner or a middle), `drop_faces` (those
// faces left out), `include <file>` (another settings file's lines), `stretch_mesh`, its faces and its levels,
// `stretch_pins`, `stretch_corners`, `stretch_ground`, `lay_ground`, `lay_ground_face` (as the map's settings'
// own: what no part takes),
// `fence <y0> <y1> <x> <z> <x> <z> ...
// [bodies]` (invisible walls along that line of the map, which stop bodies and the camera as KH2's own do, `bodies`
// not the camera: in the place of those of a part moved, `drop ... bodies`; the pins leave them),
// `hole <x|z> <x0> <y0> <z0> <x1> <y1> <z1> [<name>]` (an opening through the map's walls, as the map's settings cut
// it, its sides walls; named, what was in it kept as that gate's wall, as `name` keeps one),
// `map_frame <sx> <sy> <sz> <yaw> <pitch> <roll> <x> <y> <z>` (the map's place in the room: days::MapFrame; none, the
// map at the room's own origin)
struct Keep final {
    std::string name;
    double x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    double y0 = -1e5, y1 = 1e5;                // `y <y0> <y1>`: those between these heights alone
    std::array<double, 3> shift{};             // `shift <x> <y> <z>`: on the map after the move (the room's units)
    std::vector<std::array<double, 4>> except; // `except <x0> <z0> <x1> <z1>`: a face wholly in one not kept
    bool camera_passes = false;                // `camera_passes`: not the camera's (a fence seen through)
};
struct Box final {
    double x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    // whether every corner of the map's face `f` lies in it (the room's units: KH2's times kDaysPerKh2)
    bool holds(const kh2::CollisionFace &f) const
    {
        bool inside = true;
        for (const auto &c : f.corners) {
            const double x = c[0] * kDaysPerKh2, z = c[2] * kDaysPerKh2;
            inside = inside && x >= std::min(x0, x1) && x <= std::max(x0, x1) && z >= std::min(z0, z1) &&
                     z <= std::max(z0, z1);
        }
        return inside;
    }
};
struct NamedBox final {
    std::string name;
    Box box;
    double y0 = -1e9, y1 = 1e9; // `y <y0> <y1>`: only faces between these heights (a chair's back over its seat)
    bool camera_passes = false; // (CH_'s own wall behind it stops the camera, as in KH2)
    bool holds(const kh2::CollisionFace &f) const
    {
        return box.holds(f) && std::all_of(f.corners.begin(), f.corners.end(), [this](const auto &c) {
                   const double y = c[1] * kDaysPerKh2;
                   return y >= y0 && y <= y1;
               });
    }
};
// A box with heights: `solid`'s (faces made to stop everyone, those facing up, `rests`, landed on), `drop`'s (every
// height when it says none)
struct TallBox final {
    Box plan;
    double y0 = -1e9, y1 = 1e9;
    bool bodies = false;      // `drop`'s: the faces that stop a body, and CH_'s, alone
    bool camera = false;      // `drop`'s: the camera's alone (low or thin things it passes over)
    double camera_walls = -1; // `drop`'s: the camera's walls taller than this alone (its own tops stay); none under 0
    bool walls = false; // `drop`'s: its walls alone, its floors and ceilings kept (the game's own walls in their place)
    bool ropes = false; // `drop`'s: KH1's rope ladders alone (its faces of type 11, kh1_body_face's of kind WALL)
    bool unseen = false; // `drop`'s: the faces that stop a body and not the camera (KH1's flag 8: nothing drawn there)
    bool holds(const kh2::CollisionFace &f) const
    {
        return plan.holds(f) && std::all_of(f.corners.begin(), f.corners.end(), [this](const auto &c) {
                   const double y = c[1] * kDaysPerKh2;
                   return y >= std::min(y0, y1) && y <= std::max(y0, y1);
               });
    }
};

// Whether a face looks up enough to rest on (kh2_body.cpp's own floors: their normal's y over 0.5)
bool rests(const kh2::CollisionFace &f)
{
    const auto &c = f.corners;
    std::array<float, 3> u{}, v{};
    for (std::size_t k = 0; k < 3; ++k) {
        u[k] = c[1][k] - c[0][k];
        v[k] = c[2][k] - c[0][k];
    }
    const float x = u[1] * v[2] - u[2] * v[1], y = u[2] * v[0] - u[0] * v[2], z = u[0] * v[1] - u[1] * v[0];
    return y > 0.5F * std::sqrt(x * x + y * y + z * z);
}
bool faces_up(const kh2::CollisionFace &f)
{
    const auto &c = f.corners;
    return (c[1][2] - c[0][2]) * (c[2][0] - c[0][0]) > (c[1][0] - c[0][0]) * (c[2][2] - c[0][2]);
}
// Whether a face stands as a wall (its normal's y to 0.5), taller than `over` (the map's, the room's units)
bool wall_over(const kh2::CollisionFace &f, double over)
{
    kh2::CollisionFace other = f;
    std::swap(other.corners[1], other.corners[2]);
    const auto [lo, hi] = std::minmax({f.corners[0][1], f.corners[1][1], f.corners[2][1]});
    return !rests(f) && !rests(other) && (hi - lo) * kDaysPerKh2 > over;
}
bool dropped(const std::vector<TallBox> &drops, const kh2::CollisionFace &f, bool for_camera)
{
    const bool body = for_camera || (f.surface & (kStops & ~kh2::kStopsAttack)) != 0;
    return std::any_of(drops.begin(), drops.end(), [&](const TallBox &d) {
        const bool seen = for_camera || (f.surface & kh2::kStopsAttack) != 0;
        return (body || !d.bodies) && (for_camera || !d.camera) && !(seen && d.unseen) && d.holds(f) &&
               (d.camera_walls < 0 || wall_over(f, d.camera_walls)) && (!d.walls || wall_over(f, 0)) &&
               (!d.ropes || (f.surface & kh2::kSurfaceKind) == kh2::kSurfaceWall);
    });
}

// `move_part`: how far the map's walls wholly in a box move with a part its drawing moves (a tree); with the drawing's
// own line (`piece`), every face wholly in its box moved as the drawing moves its triangles, the stretches leaving it
// (a floor drawn larger: Beast's Castle's room 2's plaza, its stone grounds with it)
// With the drawing's `joined`: the faces wholly in the box as they are, none cut at its sides nor left joined to it
// (an object KH1 gives faces of its own: the Lotus Forest's lily pads, each under another's edge), with `apart` those
// whose middle is nearer `from` than any of the others' places.
struct Moved final {
    TallBox box;
    std::array<double, 3> by{};
    std::optional<khdays::kh2_map::MapPiece> piece;
    bool own_faces() const
    {
        return piece && piece->joined;
    }
    // Whether a face (its middle's x and z) is this part's, not another's of `apart`
    bool nearest(double x, double z) const
    {
        const auto off = [&](double ax, double az) { return std::hypot(x - ax, z - az); };
        return std::all_of(piece->apart.begin(), piece->apart.end(), [&](const auto &o) {
            return off(piece->move.from[0], piece->move.from[2]) < off(o[0], o[1]);
        });
    }
    // `... pieces`: not the faces in the box each by itself, but the pieces of joined faces wholly in it (a house, not
    // the hedge behind it), the camera's too, as the drawing's `joined` takes its triangles (tag_pieces)
    bool pieces = false;
    // `... floors_stay [<within>]`: the floor its box holds (flat, up, within 0.25 of its bottom, or that: a
    // miniature's smaller) left; `... stay <x|y|z> <at>`: its faces flat on that plane (the room's wall behind a piece
    // against it) left
    bool floors_stay = false;
    double floors_within = 0.25;
    std::vector<std::pair<int, double>> stays;
};
// `fence`: a line of invisible walls on the map; `bodies`: not the camera's (the map's own walls stand there);
// `attacks`: stops attacks alone, a drawn wall the map's collision stands off (a weapon's hits, a shadow glob on it).
// `crate`: the line shut and a ground laid over it, a thing of its own (one crate of a pile KH1 hulls as one);
// `wedge`: a crate whose corners are each as high as `tops` says (a slope: a ship's bowsprit)
struct Fence final {
    double y0 = 0, y1 = 0;
    bool bodies = false;
    bool attacks = false;
    bool camera = false; // (`camera`: the camera's alone, bodies pass: a drawn wall off the room's own)
    bool seen = false;   // (`seen`: a drawn wall, attacks stopped as well as bodies and the camera)
    bool crate = false;
    std::vector<std::array<double, 2>> line;
    std::vector<double> tops;
    std::vector<kh2::CollisionFace> faces(std::uint8_t group) const
    {
        std::vector<kh2::CollisionFace> out;
        const auto at = [&](std::size_t n, double y) {
            const std::array<double, 2> &p = line[n % line.size()];
            return std::array<float, 3>{static_cast<float>(p[0] / kDaysPerKh2), static_cast<float>(y / kDaysPerKh2),
                                        static_cast<float>(p[1] / kDaysPerKh2)};
        };
        const auto top = [&](std::size_t n) { return at(n, tops.empty() ? y1 : tops[n % line.size()]); };
        double area = 0.0; // (its sign: which way round the line goes, so the ground faces up)
        for (std::size_t k = 0; k < line.size(); ++k) {
            const std::array<double, 2> &a = line[k], &b = line[(k + 1) % line.size()];
            area += a[1] * b[0] - a[0] * b[1];
        }
        for (std::size_t k = 1; crate && k + 1 < line.size(); ++k) {
            kh2::CollisionFace f;
            f.surface = kStops | 1U; // (kind FLOOR)
            f.group = group;
            f.corners = {top(0), top(area > 0.0 ? k : k + 1), top(area > 0.0 ? k + 1 : k)};
            out.push_back(f);
        }
        for (std::size_t k = 0; k + (crate ? 0 : 1) < line.size(); ++k) {
            kh2::CollisionFace f;
            f.surface = (attacks         ? kh2::kStopsAttack
                         : crate || seen ? kStops
                                         : kStops & ~kh2::kStopsAttack) |
                        kh2::kSurfaceWall;
            f.group = group;
            f.corners = {at(k, y0), at(k + 1, y0), top(k + 1)};
            out.push_back(f);
            f.corners = {at(k, y0), top(k + 1), top(k)};
            out.push_back(f);
        }
        return out;
    }
};
struct Opening final {
    khdays::kh2_map::MapHole hole;
    std::string name; // the gate's whose wall what was in it is; empty: gone
};
struct Settings final {
    std::string map;
    std::uint64_t groups = ~0ULL;
    int kh1_area = 0; // `kh1_area`: a KH1 room's area (its .wdt record), whose event faces are on
    // `objects <area> <program> <item<n>> ...`: those KH1 pieces' own collision (kh1map/<area>.ard), each where its
    // `kh1_place <name> <x y z> <turn> [scale <s> | scale <x> <y> <z>]` puts it, as the drawing's settings place them
    std::string kh1_ard;
    int kh1_program = 0;
    std::vector<std::string> kh1_pieces;
    struct Kh1Place final {
        std::array<float, 3> to{};
        float turn = 0.0F;
        std::array<float, 3> scale{1.0F, 1.0F, 1.0F};            // (`scale <s>`, or one an axis: the map's x, y, z)
        std::array<std::vector<std::array<double, 2>>, 3> knots; // (`knots <x|y|z> <a> <b> ...`, as the drawing's)
    };
    std::map<std::string, Kh1Place> kh1_places;
    std::map<int, std::string> walls;
    std::vector<Keep> keeps;
    std::vector<Keep> catches; // `catch`: the boxes a ledge may be caught in (Keep's, its name unused)
    std::vector<days::Placed> places;
    std::vector<TallBox> drops;
    // `script_off <group> ...`: a KH1 room's faces of those script groups (+11, 100 and up) left out, as its script
    // switches them off: an object's other state (aw00_02's bed lying down, 202)
    std::vector<int> scripts_off;
    std::vector<NamedBox> named;
    std::vector<TallBox> solids;
    std::vector<Opening> holes;
    std::vector<Moved> parts;                         // `move_part`
    std::vector<khdays::kh2_map::NamedPieces> pieces; // `move_pieces`: pieces of joined faces told by a corner
    // `move_faces`: faces told by their middle, before them; `drop_faces`: left out (its piece `gone`)
    std::vector<khdays::kh2_map::NamedPieces> faces;
    bool named_only = false;   // `drop_faces others`: those no such line names left out
    std::vector<Fence> fences; // `fence`
    // `bank`: faces walked on and run into as they are drawn (a hill kept the map's own shape), each from its front
    std::vector<kh2::CollisionFace> hills;
    std::vector<kh2::CollisionFace> fronts;          // (`bank front`: hills whose upright faces have no back)
    std::vector<khdays::kh2_map::DrawnGround> drawn; // `bank_drawn`: `bank`s of the map's own drawn faces
    // `camera_bank`: faces drawn as ground nobody walks on, which stop the camera alone (from above)
    std::vector<kh2::CollisionFace> banks;
    std::vector<days::GroupMove> moves;      // `move_group`: a group's faces moved (as the map's settings draw it)
    std::vector<days::MapStretch> stretches; // `stretch`: the map drawn out along x (as the map's settings draw it)
    std::vector<days::StretchWhole> wholes;  // `stretch_whole <box>`: parts of it moved whole
    std::vector<days::MapWarp> warps;        // `stretch_warp`: places remapped after the stretches
    days::PlanMesh mesh;                     // `stretch_mesh`: the plan laid out again, after the warps
    days::GroundLay lay;                     // `lay_ground`: the map's ground laid on the room's, after them
    // `map_frame`: the map's place in the room (docs/KH2_MAP_ROOMS.md)
    bool map_framed = false;
    days::MapFrame frame;
};

// The game's faces each `keep` asks for (before the fit moves them: the box is in the room's own units); `keep walls`
// its walls naming nothing (a wall the map opens: room 11's under Days's shutters), `keep grounds` and `keep ceilings`
// its grounds (but for surface tags) and ceilings so. A shifted line's faces are shifted, and its name's own copy (a gate's) not kept.
// `passed`: those the camera passes.
void keep_faces(const days::RoomCollision &c, const std::vector<Keep> &keeps, days::CollisionRules &rules,
                std::set<std::pair<int, std::size_t>> *passed = nullptr)
{
    std::set<std::pair<int, std::size_t>> &out = rules.keep_faces;
    for (const Keep &k : keeps) {
        const bool shifted = k.shift != std::array<double, 3>{};
        std::array<std::int32_t, 3> shift{};
        for (std::size_t a = 0; a < 3; ++a)
            shift[a] = static_cast<std::int32_t>(std::lround(k.shift[a] * 4096.0));
        const double x0 = std::min(k.x0, k.x1) * 4096.0, x1 = std::max(k.x0, k.x1) * 4096.0;
        const double z0 = std::min(k.z0, k.z1) * 4096.0, z1 = std::max(k.z0, k.z1) * 4096.0;
        const int list = k.name == "grounds" ? 0 : k.name == "walls" ? 1 : k.name == "ceilings" ? 2 : -1;
        const bool plain = list >= 0;
        for (int l = plain ? list : 0; l < (plain ? list + 1 : 3); ++l) {
            const auto &faces = c.faces[static_cast<std::size_t>(l)];
            for (std::size_t i = 0; i < faces.size(); ++i) {
                const days::RoomFace &f = faces[i];
                // (a ground's surface tag names no gate: Olympus Coliseum's platform tops are part `nocatch`, which
                // were left out and fallen through)
                bool names = false;
                for (std::size_t p = 0; p < 4; ++p) {
                    const std::string name = days::slot_names(l, p) && f.slots[p] < c.named.size()
                                                 ? c.named[f.slots[p]].text()
                                                 : std::string();
                    const bool tag = l == 0 && std::find(days::kSurfaceTags.begin(), days::kSurfaceTags.end(), name) !=
                                                   days::kSurfaceTags.end();
                    names = names || (!name.empty() && (plain ? !tag : name == k.name));
                }
                if (plain)
                    names = !names;
                bool inside = names && f.corners > 0;
                for (std::size_t j = 0; inside && j < f.corners && j < 4; ++j)
                    inside = f.v[j][0] >= x0 && f.v[j][0] <= x1 && f.v[j][2] >= z0 && f.v[j][2] <= z1 &&
                             f.v[j][1] >= k.y0 * 4096.0 && f.v[j][1] <= k.y1 * 4096.0;
                // (`except`: a face wholly in one of its boxes left to the map: Days's wall across a way it opens)
                for (const auto &e : k.except) {
                    bool in = inside;
                    for (std::size_t j = 0; in && j < f.corners && j < 4; ++j)
                        in = f.v[j][0] >= std::min(e[0], e[2]) * 4096.0 && f.v[j][0] <= std::max(e[0], e[2]) * 4096.0 &&
                             f.v[j][2] >= std::min(e[1], e[3]) * 4096.0 && f.v[j][2] <= std::max(e[1], e[3]) * 4096.0;
                    inside = inside && !in;
                }
                if (!inside)
                    continue;
                out.insert({l, i});
                if (k.camera_passes && passed != nullptr)
                    passed->insert({l, i});
                if (shifted)
                    rules.keep_shifts[{l, static_cast<std::size_t>(i)}] = shift;
            }
        }
        if (shifted && !plain)
            rules.drop_original.insert(k.name);
    }
}

bool read_settings(const std::string &relative, Settings &out, std::string &path)
{
    const auto bytes = read_mod_file(relative, path);
    if (bytes.empty())
        return false;
    std::string other;
    std::istringstream lines(khdays::kh2_map::with_includes(
        std::string(bytes.begin(), bytes.end()),
        [&](const std::string &file) {
            const auto more = read_mod_file(file, other);
            return std::string(more.begin(), more.end());
        },
        [&](const std::string &file) {
            khdays_log("kh2 collision: %s: `include %s`: no graphics/%s in the mods (run the HD tool again); left out",
                       path.c_str(), file.c_str(), file.c_str());
        }));
    std::string line;
    int number = 0;
    while (std::getline(lines, line)) {
        ++number;
        if (const auto hash = line.find('#'); hash != std::string::npos)
            line.erase(hash);
        std::istringstream words(line);
        std::string word, value, name;
        if (!(words >> word))
            continue;
        char *end = nullptr;
        if (word == "map" && (words >> value)) {
            out.map = value;
        } else if (word == "kh1_area" && (words >> out.kh1_area)) {
        } else if (word == "groups" && (words >> value)) {
            out.groups = std::strtoull(value.c_str(), &end, 16);
            if (end == value.c_str() || *end != '\0') {
                khdays_log("kh2 collision: %s line %d: write `groups <mask>` in hexadecimal; all kept", path.c_str(),
                           number);
                out.groups = ~0ULL;
            }
        } else if (word == "wall" && (words >> value >> name)) {
            const long g = std::strtol(value.c_str(), &end, 10);
            if (end != value.c_str() && *end == '\0' && g >= 0 && g < 256)
                out.walls[static_cast<int>(g)] = name;
            else
                khdays_log("kh2 collision: %s line %d: write `wall <group> <name>`, a group from 0 to 255",
                           path.c_str(), number);
        } else if (word == "place") {
            days::Placed h;
            if (words >> h.at[0] >> h.at[1] >> h.at[2] >> h.map[0] >> h.map[1] >> h.map[2])
                out.places.push_back(h);
            else
                khdays_log("kh2 collision: %s line %d: write `place <x> <y> <z> <map x> <map y> <map z>` (the "
                           "room's units); left out",
                           path.c_str(), number);
        } else if (word == "script_off") {
            const std::size_t before = out.scripts_off.size();
            for (int g = 0; words >> g;)
                out.scripts_off.push_back(g);
            if (out.scripts_off.size() == before || !words.eof())
                khdays_log("kh2 collision: %s line %d: write `script_off <group> ...` (a KH1 room's script groups, "
                           "100 and up); the rest left in",
                           path.c_str(), number);
        } else if (word == "drop") {
            TallBox d;
            bool good = static_cast<bool>(words >> d.plan.x0 >> d.plan.z0 >> d.plan.x1 >> d.plan.z1);
            std::string next;
            if (good && words >> next && next != "bodies" && next != "camera" && next != "unseen" &&
                next != "camera_walls" && next != "walls" && next != "ropes") {
                std::istringstream y(next);
                good = y >> d.y0 && words >> d.y1;
                next.clear();
                words >> next;
            }
            d.bodies = next == "bodies";
            const bool walls = next == "camera_walls";
            d.camera = next == "camera" || walls;
            d.unseen = next == "unseen";
            d.walls = next == "walls";
            d.ropes = next == "ropes";
            good = good && (next.empty() || d.bodies || d.camera || d.unseen || d.walls || d.ropes) &&
                   (!walls || (words >> d.camera_walls && d.camera_walls >= 0));
            if (good)
                out.drops.push_back(d);
            else
                khdays_log(
                    "kh2 collision: %s line %d: write `drop <x0> <z0> <x1> <z1> [<y0> <y1>] [bodies|camera|unseen|"
                    "walls|ropes|camera_walls <over>]` (the map's, the room's units); nothing left out",
                    path.c_str(), number);
        } else if (word == "name") {
            NamedBox n;
            bool good(words >> n.name >> n.box.x0 >> n.box.z0 >> n.box.x1 >> n.box.z1);
            for (std::string option; good && words >> option;) {
                if (option == "camera_passes")
                    n.camera_passes = true;
                else
                    good = option == "y" && words >> n.y0 >> n.y1 && n.y0 <= n.y1;
            }
            if (good)
                out.named.push_back(n);
            else
                khdays_log("kh2 collision: %s line %d: write `name <name> <x0> <z0> <x1> <z1> [y <y0> <y1>] "
                           "[camera_passes]` (the map's, the room's units); nothing named",
                           path.c_str(), number);
        } else if (word == "solid") {
            TallBox b;
            if (words >> b.plan.x0 >> b.y0 >> b.plan.z0 >> b.plan.x1 >> b.y1 >> b.plan.z1)
                out.solids.push_back(b);
            else
                khdays_log("kh2 collision: %s line %d: write `solid <x0> <y0> <z0> <x1> <y1> <z1>` (the map's, the "
                           "room's units); its faces stop who KH2's do",
                           path.c_str(), number);
        } else if (word == "move_part") {
            Moved m;
            std::string rest;
            std::getline(words, rest);
            {
                std::istringstream all(rest);
                std::string kept, w;
                while (all >> w) {
                    double at = 0.0;
                    if (w == "pieces") {
                        m.pieces = true;
                    } else if (w == "floors_stay") {
                        m.floors_stay = true;
                        const auto back = all.tellg();
                        if (double within = 0.0; all >> within && within > 0.0)
                            m.floors_within = within;
                        else {
                            all.clear();
                            all.seekg(back);
                        }
                    } else if (std::string a;
                               w == "stay" && all >> a >> at && a.size() == 1 && a[0] >= 'x' && a[0] <= 'z')
                        m.stays.emplace_back(a[0] - 'x', at);
                    else
                        kept += " " + w;
                }
                rest = kept;
            }
            std::istringstream whole(rest), part(rest);
            khdays::kh2_map::MapPiece piece;
            if (khdays::kh2_map::read_piece(whole, piece) && !piece.cut && !piece.cutscene && !piece.light &&
                !piece.fades && (piece.joined || (piece.apart.empty() && piece.textures.empty())) &&
                (!m.pieces || piece.joined)) {
                m.piece = piece;
                out.parts.push_back(m);
            } else if (!m.pieces &&
                       part >> m.box.plan.x0 >> m.box.y0 >> m.box.plan.z0 >> m.box.plan.x1 >> m.box.y1 >>
                           m.box.plan.z1 >> m.by[0] >> m.by[1] >> m.by[2] &&
                       !(part >> rest))
                out.parts.push_back(m);
            else
                khdays_log("kh2 collision: %s line %d: write `move_part <x0> <y0> <z0> <x1> <y1> <z1> <by x y z>` (its "
                           "walls moved) or the drawing's `move_part <box> <from x y z> <to x y z> <turn> [scale <x> "
                           "<y> <z>] [tilt <deg>]` without `tex` (its faces moved as drawn; the map's units; `joined "
                           "[apart <x> <z> ...]`: those wholly in the box, uncut; `joined pieces`: the pieces of "
                           "joined faces wholly in it), then optionally `floors_stay [<within>]` and `stay <x|y|z> "
                           "<at>`; not moved",
                           path.c_str(), number);
        } else if (word == "drop_faces") {
            khdays::kh2_map::NamedPieces named;
            if (line.find("others") != std::string::npos) {
                out.named_only = true;
            } else if (khdays::kh2_map::read_places(words, named.at)) {
                named.piece.gone = true;
                out.faces.push_back(std::move(named));
            } else {
                khdays_log("kh2 collision: %s line %d: write `drop_faces <x y z> ...` (the map's units; each a face's "
                           "middle) or `drop_faces others`; kept",
                           path.c_str(), number);
            }
        } else if (word == "move_pieces" || word == "move_faces") {
            khdays::kh2_map::NamedPieces named;
            if (khdays::kh2_map::read_named_pieces(words, named))
                (word == "move_faces" ? out.faces : out.pieces).push_back(named);
            else
                khdays_log("kh2 collision: %s line %d: write `%s <from x y z> <to x y z> <turn degrees> "
                           "[scale <x> <y> <z>] at <x y z> ...`; left out",
                           path.c_str(), number, word.c_str());
        } else if (word == "wedge") {
            Fence wedge;
            wedge.crate = true;
            bool good = static_cast<bool>(words >> wedge.y0);
            for (std::array<double, 3> p{}; good && words >> p[0] >> p[1] >> p[2];) {
                wedge.line.push_back({p[0], p[2]});
                wedge.tops.push_back(p[1]);
                good = p[1] > wedge.y0;
            }
            if (good && words.eof() && wedge.line.size() > 2)
                out.fences.push_back(wedge);
            else
                khdays_log("kh2 collision: %s line %d: write `wedge <y0> <x> <y> <z> ...` (the map's, the room's "
                           "units: its foot, then its top's corners about it, three or more, each over the foot); "
                           "nothing put there",
                           path.c_str(), number);
        } else if (word == "fence" || word == "crate") {
            Fence fence;
            fence.crate = word == "crate";
            words >> fence.y0 >> fence.y1;
            for (std::array<double, 2> p{}; words >> p[0] >> p[1];)
                fence.line.push_back(p);
            bool good = fence.line.size() > (fence.crate ? 2U : 1U) && fence.y1 > fence.y0;
            if (std::string option; !words.eof()) { // (what is no number)
                words.clear();
                words >> option;
                fence.bodies = option == "bodies", fence.attacks = option == "attacks",
                fence.camera = option == "camera", fence.seen = option == "seen";
                good = good && (fence.bodies || fence.attacks || fence.camera || fence.seen);
            }
            if (good)
                out.fences.push_back(fence);
            else
                khdays_log(
                    "kh2 collision: %s line %d: write `fence <y0> <y1> <x> <z> <x> <z> ... "
                    "[bodies|attacks|camera|seen]` (the map's, the room's units; two points or more) or `crate <y0> <y1> <x> <z> ...` (its corners "
                    "about it, three or more); nothing put there",
                    path.c_str(), number);
        } else if (word == "camera_bank" || word == "bank") {
            std::vector<std::array<float, 3>> at;
            const std::streampos start = words.tellg();
            std::string option;
            const bool front = word == "bank" && (words >> option) && option == "front";
            if (!front) {
                words.clear();
                words.seekg(start);
            }
            const bool good = khdays::kh2_map::read_places(words, at) && at.size() % 3 == 0;
            for (std::size_t k = 0; good && k < at.size(); k += 3) {
                kh2::CollisionFace f;
                for (std::size_t c = 0; c < 3; ++c)
                    for (std::size_t a = 0; a < 3; ++a)
                        f.corners[c][a] = at[k + c][a] / kDaysPerKh2;
                if (word == "bank") { // (its front as given: a hill's overhang has faces looking down)
                    f.surface = kStops | (rests(f) ? 1U : kh2::kSurfaceWall);
                    (front ? out.fronts : out.hills).push_back(f);
                    continue;
                }
                if (!faces_up(f))
                    std::swap(f.corners[1], f.corners[2]);
                out.banks.push_back(f);
            }
            if (!good)
                khdays_log("kh2 collision: %s line %d: write `%s <x y z> <x y z> <x y z> ...` (the map's, the room's "
                           "units; three corners a face; `bank front`: walls stopping from their front alone); "
                           "nothing put there",
                           path.c_str(), number, word.c_str());
        } else if (word == "bank_drawn") {
            khdays::kh2_map::DrawnGround ground;
            if (khdays::kh2_map::parse_drawn_ground(words, ground))
                out.drawn.push_back(std::move(ground));
            else
                khdays_log(
                    "kh2 collision: %s line %d: write `bank_drawn <picture> <groups, hexadecimal> [whole <y> <x0> "
                    "<z0> <x1> <z1>] [by <x> <y> <z>] <x> <z> <x> <z> <x> <z> ...` (the plan of the ground taken, the room's "
                    "units, three points or more, convex); left out",
                    path.c_str(), number);
        } else if (word == "hole") {
            Opening h;
            if (khdays::kh2_map::read_hole(words, h.hole)) {
                words >> h.name;
                out.holes.push_back(h);
            } else {
                khdays_log("kh2 collision: %s line %d: write `hole <x|z> <x0> <y0> <z0> <x1> <y1> <z1> [<name>]` (the "
                           "way through, the map's units); no opening made",
                           path.c_str(), number);
            }
        } else if (word == "objects") {
            std::string piece;
            const bool good = static_cast<bool>(words >> out.kh1_ard >> out.kh1_program);
            while (good && words >> piece)
                out.kh1_pieces.push_back(piece);
            if (!good || out.kh1_pieces.empty())
                khdays_log("kh2 collision: %s line %d: write `objects <area> <program> <item<n>> ...` (as the "
                           "drawing's settings: the KH1 pieces whose own collision is taken); none taken",
                           path.c_str(), number);
        } else if (word == "kh1_place") {
            std::string piece, option;
            Settings::Kh1Place place;
            bool good = static_cast<bool>(words >> piece >> place.to[0] >> place.to[1] >> place.to[2] >> place.turn);
            while (good && words >> option) {
                if (option == "knots" || option == "tile") {
                    good = option == "tile" || khdays::kh2_map::read_knots(words, place.knots); // (`tile`: drawing's)
                    continue;
                }
                good = option == "scale" && (words >> place.scale[0]) && place.scale[0] > 0.0F;
                place.scale[1] = place.scale[2] = place.scale[0];
                const std::streampos at = words.tellg();
                float sy = 0.0F, sz = 0.0F;
                if (good && words >> sy) {
                    good = (words >> sz) && sy > 0.0F && sz > 0.0F;
                    place.scale[1] = sy;
                    place.scale[2] = sz;
                } else if (good) {
                    words.clear();
                    words.seekg(at);
                }
            }
            const bool knotted =
                std::any_of(place.knots.begin(), place.knots.end(), [](const auto &k) { return !k.empty(); });
            if (good && !(knotted && place.turn != 0.0F)) {
                place.turn = static_cast<float>(place.turn * 3.14159265358979323846 / 180.0);
                out.kh1_places[piece] = place;
            } else {
                khdays_log(
                    "kh2 collision: %s line %d: write `kh1_place <name> <x> <y> <z> <turn degrees> [scale <s> | scale <x> "
                    "<y> <z>] [knots <x|y|z> <a> <b> ...]` (the map's units, as the drawing's; the scales above 0, "
                    "the knots rising, a knotted piece not turned); left where KH1 has it",
                    path.c_str(), number);
            }
        } else if (word == "keep") {
            Keep k;
            std::string option;
            bool good = static_cast<bool>(words >> k.name >> k.x0 >> k.z0 >> k.x1 >> k.z1);
            while (good && words >> option) {
                std::array<double, 4> e{};
                if (option == "except" && (good = static_cast<bool>(words >> e[0] >> e[1] >> e[2] >> e[3])))
                    k.except.push_back(e);
                else if (option == "camera_passes")
                    k.camera_passes = true;
                else if (option != "except")
                    good = option == "shift" ? static_cast<bool>(words >> k.shift[0] >> k.shift[1] >> k.shift[2])
                                             : option == "y" && words >> k.y0 >> k.y1 && k.y0 <= k.y1;
            }
            if (good)
                out.keeps.push_back(k);
            else
                khdays_log("kh2 collision: %s line %d: write `keep <name> <x0> <z0> <x1> <z1> [y <y0> <y1>] "
                           "[shift <x> <y> <z>] [except <x0> <z0> <x1> <z1> ...] [camera_passes]` (the room's units); "
                           "none kept",
                           path.c_str(), number);
        } else if (word == "catch") {
            Keep k;
            bool good = static_cast<bool>(words >> k.x0 >> k.z0 >> k.x1 >> k.z1);
            if (std::string option; good && words >> option)
                good = option == "y" && words >> k.y0 >> k.y1 && k.y0 <= k.y1;
            if (good)
                out.catches.push_back(k);
            else
                khdays_log("kh2 collision: %s line %d: write `catch <x0> <z0> <x1> <z1> [y <y0> <y1>]` (the room's "
                           "units, where the map stands in it); no ledge caught there",
                           path.c_str(), number);
        } else if (word == "map_frame") {
            std::string rest;
            std::getline(words, rest);
            if (days::parse_map_frame(rest, &out.frame))
                out.map_framed = true;
            else
                khdays_log("kh2 collision: %s line %d: write `map_frame <scale x y z> <yaw> <pitch> <roll> <x> <y> "
                           "<z>` (scales above 0, degrees, the room's units); the map at the room's origin",
                           path.c_str(), number);
        } else if (word == "move_group") {
            std::string rest;
            std::getline(words, rest);
            days::GroupMove m;
            if (days::parse_group_move(rest, &m))
                out.moves.push_back(m);
            else
                khdays_log("kh2 collision: %s line %d: write `move_group <group 0-63> <from x y z> <to x y z> <turn "
                           "degrees>` (the room's units, as the map's settings); not moved",
                           path.c_str(), number);
        } else if (word == "stretch") {
            std::string rest;
            std::getline(words, rest);
            days::MapStretch m;
            if (days::parse_map_stretch(rest, &m))
                out.stretches.push_back(m);
            else
                khdays_log(
                    "kh2 collision: %s line %d: write `stretch [x|y|z] <at> <by> [over <length> [squeeze]] [drawn]` "
                    "(the room's units, as the map's settings; `by` not 0, under the length when squeezed); not "
                    "stretched",
                    path.c_str(), number);
        } else if (word == "stretch_scale" || word == "stretch_warp" || word == "stretch_rise" ||
                   word == "stretch_pins" || word == "stretch_corners" || word == "stretch_ground") {
            std::string rest;
            std::getline(words, rest);
            days::MapStretch m;
            days::MapWarp w;
            if (word == "stretch_scale" && days::parse_map_scale(rest, &m))
                out.stretches.push_back(m);
            else if ((word == "stretch_warp" && days::parse_map_warp(rest, &w)) ||
                     (word == "stretch_rise" && days::parse_map_rise(rest, &w)) ||
                     (word == "stretch_pins" && days::parse_map_pins(rest, &w)) ||
                     (word == "stretch_corners" && days::parse_map_corners(rest, &w)) ||
                     (word == "stretch_ground" && days::parse_map_ground(rest, &w)))
                out.warps.push_back(w);
            else
                khdays_log("kh2 collision: %s line %d: write `stretch_scale <x|z> <factor> <about>`, `stretch_warp "
                           "<axis> <across> <lo> <hi> <falloff> <from> <to> ...`, `stretch_rise <axis> <across> <lo> "
                           "<hi> <falloff> <at> <up> ...`, `stretch_pins <x0> <z0> <x1> <z1> <ease> [y <lo> <hi>] "
                           "<x> <z> <to x> <to z> ...`, `stretch_corners [y <lo> <hi>] <x> <z> <to x> <up> <to z> "
                           "...` or `stretch_ground [y <lo> <hi>] <x0> <z0> <step> <columns> <up> ...` (as the map's "
                           "settings); left out",
                           path.c_str(), number);
        } else if (word == "stretch_mesh" || word == "stretch_mesh_faces") {
            std::string rest;
            std::getline(words, rest);
            if (!(word == "stretch_mesh" ? days::parse_mesh_points(rest, &out.mesh)
                                         : days::parse_mesh_faces(rest, &out.mesh)))
                khdays_log("kh2 collision: %s line %d: write `stretch_mesh <x> <z> <to x> <up> <to z> ...`, then "
                           "`stretch_mesh_faces <i> <j> <k> ...` (as the map's settings); left out",
                           path.c_str(), number);
        } else if (word == "stretch_mesh_levels") {
            std::string rest;
            std::getline(words, rest);
            if (!days::parse_mesh_levels(rest, &out.mesh))
                khdays_log(
                    "kh2 collision: %s line %d: write `stretch_mesh_levels <point> <n> <height> <up> ... ...` (as "
                    "the map's settings); left out",
                    path.c_str(), number);
        } else if (word == "stretch_mesh_lean") {
            std::string rest;
            std::getline(words, rest);
            if (!days::parse_mesh_leans(rest, &out.mesh))
                khdays_log("kh2 collision: %s line %d: write `stretch_mesh_lean <point> <n> <height> <x> <z> ... ...` "
                           "(as the map's settings); left out",
                           path.c_str(), number);
        } else if (word == "stretch_mesh_tile") {
            continue; // (the drawing's pictures)
        } else if (word == "lay_ground" || word == "lay_ground_face") {
            std::string rest;
            std::getline(words, rest);
            if (!(word == "lay_ground" ? days::parse_ground_lay(rest, &out.lay)
                                       : days::parse_ground_face(rest, &out.lay)))
                khdays_log("kh2 collision: %s line %d: write `lay_ground <reach> <fade> [flat] [tex <n> "
                           "...] walk <x> <z> ... [bare <x> <z> ...] [pit <x> <z> ...]`, then each `lay_ground_face "
                           "<x y z> <x y z> <x y z>` (as the map's settings); left out",
                           path.c_str(), number);
        } else if (word == "stretch_whole") {
            std::string rest;
            std::getline(words, rest);
            days::StretchWhole w;
            if (days::parse_stretch_whole(rest, &w))
                out.wholes.push_back(w);
            else
                khdays_log("kh2 collision: %s line %d: write `stretch_whole <x0> <y0> <z0> <x1> <y1> <z1>` (the room's "
                           "units, as the map's settings); stretched as the rest",
                           path.c_str(), number);
        } else {
            khdays_log(
                "kh2 collision: %s line %d: `%s` not known; write `map <file>`, `groups <mask>`, "
                "`wall <group> <name>`, `keep <name> <x0> <z0> <x1> <z1>`, "
                "`place <x> <y> <z> <map x> <map y> <map z>`, `drop <x0> <z0> <x1> <z1> [<y0> <y1>] [bodies|camera]`, "
                "`script_off <group> ...`, "
                "`name <name> <x0> <z0> <x1> <z1> [camera_passes]`, "
                "`solid <x0> <y0> <z0> <x1> <y1> <z1>`, `hole <x|z> <x0> <y0> <z0> <x1> <y1> <z1> [<name>]`, "
                "`move_group <group> <from x y z> <to x y z> <turn>`, `move_part <box> <by x y z>`, "
                "`fence <y0> <y1> <x> <z> <x> <z> ... [bodies]`, "
                "`map_frame <scale x y z> <yaw> <pitch> <roll> <x> <y> <z>`",
                path.c_str(), number, word.c_str());
        }
    }
    return true;
}

// KH1's face flags as its queries read them (docs/KH2_MAPS.md, "KH1 collision"; verified in the PC exe):
// off: bit 0, or bits 1-2 (no query takes them); or an event face (+10) of another area (sub_140191040)
// walls: the sweep (sub_140195180, mode 4) stops at all but types 0, 2-7, 9, 10, 12, 13; grounds: mode 8 takes all
// but types 5, 7, 9; a body's mover (bits 2-6 zero: nothing sets them) passes bit 9; the camera (sub_140196560:
// mode 7, sub_140192900) every type but bit 3; ledges: bit 0x400 (sub_1402C9FB0); type 11 grounds set it airborne.
// A KH1 piece's face (its `level`, which KH1's faces leave 0): placed as its drawing is, a model of its own outside the
// stretches, warps and parts (kh2_map/kh1_room.cpp's pieces)
constexpr std::uint8_t kKh1Piece = 0xFF;
constexpr std::uint8_t kLeftOut = 0xFE; // (`drop_faces`: to be left out)

// A KH1 face as a body's (KH2's ID_): false when it stops no body; `camera_meets` whether KH1's camera meets it
bool kh1_body_face(const kh1::CollisionFace &f, std::uint8_t group, kh2::CollisionFace &as, bool &camera_meets)
{
    const std::uint32_t type = (f.flags >> 4) & 0xFU;
    camera_meets = false;
    if ((f.flags & 7U) != 0)
        return false;
    const bool passed = (f.flags & 0x200U) != 0;
    const bool ground = type != 5 && type != 7 && type != 9 && !passed;
    const bool wall =
        !passed && type != 0 && type != 9 && type != 10 && type != 12 && type != 13 && !(type >= 2 && type <= 7);
    camera_meets = (f.flags & 8U) == 0;
    as = {};
    as.corners = f.corners;
    as.group = group;
    as.color = static_cast<std::uint8_t>((f.flags >> 18) & 0xFU); // (KH1's ground kind: kh1_ground)
    const auto &c = as.corners; // (KH1's units as KH2's: the room's scale is kDaysPerKh2, as the model's)
    const std::array<double, 3> e0{c[1][0] - c[0][0], c[1][1] - c[0][1], c[1][2] - c[0][2]};
    const std::array<double, 3> e1{c[2][0] - c[0][0], c[2][1] - c[0][1], c[2][2] - c[0][2]};
    const std::array<double, 3> n{e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2],
                                  e0[0] * e1[1] - e0[1] * e1[0]};
    const double length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    const bool floor = length > 0.0 && n[1] / length > 0x333 / 4096.0; // (days_collision_material's ground)
    if (!(floor ? ground : wall))
        return false;
    as.surface = kh2::kStopsPlayer | kh2::kStopsEnemy | kh2::kStopsFlyingEnemy |
                 (camera_meets ? kh2::kStopsAttack : 0U) | (type == 11 ? kh2::kSurfaceWall : 1U) |
                 (f.flags & kh2::kSurfaceDangle) | (wall ? 0U : kKh1GroundAlone);
    return true;
}

// A KH1 room's collision (.bin) as KH2's faces: those that stop a body and those the camera meets (KH2's CH_). The
// camera's are the room's own too, as KH1's are where a .bin has no tenth entry (sub_140180AB0, sub_1401919D0). Not
// that entry, a hull for KH1's camera: coarse and before the walls, the player walked past it, and it held the KH2
// camera off behind it, onto the player (docs/KH2_MAPS.md, "Camera").
void kh1_faces(const std::vector<unsigned char> &data, const Settings &s, std::vector<kh2::CollisionFace> &body,
               std::vector<kh2::CollisionFace> &camera)
{
    const auto group = static_cast<std::uint8_t>(std::countr_zero(s.groups)); // (KH1's faces have no draw group)
    for (const kh1::CollisionFace &f : kh1::read_collision(data.data(), data.size())) {
        if (f.trigger != 0 && f.group >= 1 && f.group <= 99 && f.group != s.kh1_area + 1)
            continue;
        if (std::find(s.scripts_off.begin(), s.scripts_off.end(), f.group) != s.scripts_off.end())
            continue;
        if ((f.flags & 7U) != 0)
            continue;
        kh2::CollisionFace as;
        bool camera_meets = false;
        if (kh1_body_face(f, group, as, camera_meets)) {
            body.push_back(as);
        } else { // (a stair's, for a `solid` box to take)
            kh1::CollisionFace held = f;
            held.flags &= ~0x2F0U;
            bool meets = false;
            if (kh1_body_face(held, group, as, meets)) {
                as.surface |= kKh1Passed;
                body.push_back(as);
            }
        }
        // (the camera's query meets a body's faces too: KH2's camera takes CH_ alone, so they are its CH_ as well)
        if (camera_meets) {
            as.corners = f.corners;
            as.group = group;
            camera.push_back(as);
        }
    }
}

// `objects`: the KH1 pieces' own collision, posed where `kh1_place` puts them as the drawing does (load_kh1_objects),
// their faces a body's by the room's rules, and the camera's (KH1's meets objects' faces besides the room's)
void kh1_piece_faces(const Settings &s, std::vector<kh2::CollisionFace> &body, std::vector<kh2::CollisionFace> &camera,
                     std::string &report)
{
    if (s.kh1_pieces.empty())
        return;
    const std::string ard_name = s.map.substr(0, s.map.find_last_of('/') + 1) + s.kh1_ard + ".ard";
    std::string path;
    const auto ard = read_mod_file(ard_name, path);
    if (ard.empty()) {
        report += " no " + ard_name + ": its pieces stop nothing (run the HD tool again);";
        return;
    }
    std::vector<kh1::Actor> actors;
    try {
        actors = kh1::read_actors(ard.data(), ard.size(), s.kh1_program);
    } catch (const std::exception &e) {
        report += " " + ard_name + ": " + e.what() + ";";
        return;
    }
    const auto group = static_cast<std::uint8_t>(std::countr_zero(s.groups));
    for (const std::string &name : s.kh1_pieces) {
        const auto a = khdays::kh2_map::named_actor(actors, name);
        if (a == actors.end() || !a->piece) {
            report += " " + name + ": no piece of program " + std::to_string(s.kh1_program) + ";";
            continue;
        }
        kh1::Actor placed = *a;
        float turn = 0.0F;
        const Settings::Kh1Place *how = nullptr;
        if (const auto p = s.kh1_places.find(name); p != s.kh1_places.end()) {
            how = &p->second;
            for (std::size_t k = 0; k < 3; ++k) {
                placed.scale[k] *= p->second.scale[k];
                placed.position[k] = (k == 0 ? 1.0F : -1.0F) * p->second.to[k] / kDaysPerKh2;
            }
            turn = p->second.turn;
        }
        days::StretchWhole whole;
        whole.follows = true;
        whole.at = {placed.position[0] * kDaysPerKh2, -placed.position[2] * kDaysPerKh2};
        const auto shift = whole.shift(s.stretches);
        std::size_t taken = 0;
        std::vector<kh1::CollisionFace> faces;
        try {
            faces = kh1::read_piece_collision(ard.data(), ard.size(), placed, turn);
        } catch (const std::exception &e) {
            report += " " + name + ": its collision not read (" + e.what() + ");";
            continue;
        }
        for (kh1::CollisionFace &f : faces) {
            // (`knots`: the map's places, as the drawing's, its corners upright already; a knotted piece is not
            // turned) moved whole as far as the stretches move its place, as the drawing moves it (its `wholes`)
            for (auto &corner : f.corners) {
                for (std::size_t k = 0; how != nullptr && k < 3; ++k)
                    corner[k] =
                        static_cast<float>(khdays::kh2_map::knot_place(how->knots[k], corner[k] * kDaysPerKh2)) /
                        kDaysPerKh2;
                corner[0] += static_cast<float>(shift[0]) / kDaysPerKh2;
                corner[2] += static_cast<float>(shift[2]) / kDaysPerKh2;
            }
            kh2::CollisionFace as;
            bool camera_meets = false;
            if (kh1_body_face(f, group, as, camera_meets)) {
                as.level = kKh1Piece;
                body.push_back(as);
                ++taken;
            }
            // the camera's too: KH1's (sub_140196560 -> sub_14018A1B0, sub_14018A410 mode 1) meets an object's faces of
            // every type but 0, whatever their bits
            if (((f.flags >> 4) & 0xFU) != 0) {
                kh2::CollisionFace c;
                c.corners = f.corners;
                c.group = group;
                c.level = kKh1Piece;
                camera.push_back(c);
            }
        }
        report += " " + name + ": " + std::to_string(taken) + " faces;";
    }
}

// `bank_drawn`: the drawn faces of a KH1 map's hill (kh1_drawn_ground.h), as `bank` takes faces written out
void drawn_hills(const std::vector<unsigned char> &bin, const Settings &s, std::vector<kh2::CollisionFace> &hills,
                 std::string &report)
{
    if (s.drawn.empty())
        return;
    using khdays::kh2_map::DrawnGround;
    const std::string stem = s.map.substr(0, s.map.size() - 4);
    const auto entries = kh1::bin_entries(bin.data(), bin.size());
    std::string path;
    const auto img = read_mod_file(stem + ".img", path);
    char name[32] = "";
    if (entries.size() > kh1::kModelEntry)
        std::snprintf(name, sizeof(name), "/bin/-%x.mvbl", entries[kh1::kModelEntry].offset);
    const auto mvbl = read_mod_file(stem + name, path);
    if (img.empty() || mvbl.empty()) {
        report += " no " + stem + ".img or " + name + ": its hill stops nothing (run the HD tool again);";
        return;
    }
    const kh1::RawRoom room = kh1::read_room(mvbl.data(), mvbl.size(), img.data(), img.size(), bin.data(), bin.size());
    std::size_t taken = 0;
    for (const DrawnGround &ground : s.drawn) {
        std::vector<DrawnGround::Face> faces;
        for (const kh1::RawMesh &mesh : room.meshes) {
            if (((ground.groups >> mesh.group) & 1U) == 0)
                continue;
            for (const kh1::RawItem &item : mesh.items) {
                if (item.texture != ground.picture)
                    continue;
                for (const auto &tri : kh1::strip_triangles(item.vertices)) {
                    DrawnGround::Face &f = faces.emplace_back();
                    for (std::size_t c = 0; c < 3; ++c) {
                        const auto &p = item.vertices[tri[c]].position;
                        f[c] = {p[0] * kDaysPerKh2, -p[1] * kDaysPerKh2, -p[2] * kDaysPerKh2};
                    }
                }
            }
        }
        for (const DrawnGround::Face &made : khdays::kh2_map::drawn_ground(faces, s.mesh, s.lay, ground)) {
            kh2::CollisionFace f;
            for (std::size_t c = 0; c < 3; ++c)
                for (std::size_t a = 0; a < 3; ++a)
                    f.corners[c][a] = static_cast<float>(made[c][a] / kDaysPerKh2);
            f.surface = kStops | (rests(f) ? 1U : kh2::kSurfaceWall);
            hills.push_back(f);
            ++taken;
        }
    }
    report += " " + std::to_string(taken) + " drawn faces walked on (`bank_drawn`);";
}

// The piece of joined faces each is of (KH1's units, cm: their corners within half of one), by one number a piece
std::vector<std::size_t> joined_faces(const std::vector<kh2::CollisionFace> &faces)
{
    std::map<std::array<long, 3>, std::size_t> ids;
    std::vector<std::size_t> up;
    const auto root = [&](std::size_t i) {
        while (up[i] != i)
            i = up[i] = up[up[i]];
        return i;
    };
    const auto corner = [&](const std::array<float, 3> &c) {
        const auto [at, made] = ids.try_emplace(
            std::array<long, 3>{std::lround(c[0] * 2.0F), std::lround(c[1] * 2.0F), std::lround(c[2] * 2.0F)},
            up.size());
        if (made)
            up.push_back(up.size());
        return at->second;
    };
    std::vector<std::size_t> first;
    for (const kh2::CollisionFace &f : faces) {
        const std::size_t a = corner(f.corners[0]), b = corner(f.corners[1]), c = corner(f.corners[2]);
        up[root(b)] = root(a);
        up[root(c)] = root(a);
        first.push_back(a);
    }
    for (std::size_t &i : first)
        i = root(i);
    return first;
}

// `move_pieces`: each piece of joined faces with a corner at a line's place put as its drawing is, the stretches
// leaving it; `move_faces`, before it: each face whose middle is at one (a house KH1's collision has joined to its
// ground); `drop_faces`: such faces left out (KH1's ground where the room's own is kept), `others` those no line names
void move_named(std::vector<kh2::CollisionFace> &faces, const Settings &s)
{
    if (s.pieces.empty() && s.faces.empty() && !s.named_only)
        return;
    const auto room = [](const std::array<float, 3> &c) {
        return std::array<float, 3>{c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2};
    };
    const std::vector<khdays::kh2_map::NamedPieces> named = khdays::kh2_map::dropped_first(s.faces);
    std::vector<const khdays::kh2_map::MapPiece *> mover(faces.size());
    if (!s.faces.empty()) {
        const khdays::kh2_map::NamedCorners middles(named);
        for (std::size_t i = 0; i < faces.size(); ++i) {
            const auto &c = faces[i].corners;
            std::array<float, 3> middle{};
            for (std::size_t k = 0; k < 3; ++k)
                middle[k] = (c[0][k] + c[1][k] + c[2][k]) / 3.0F;
            if (const int n = middles.line(room(middle)); n >= 0)
                mover[i] = &named[static_cast<std::size_t>(n)].piece;
        }
    }
    if (!s.pieces.empty()) {
        const std::vector<std::size_t> piece_of = joined_faces(faces);
        const khdays::kh2_map::NamedCorners corners(s.pieces);
        std::map<std::size_t, int> line;
        for (std::size_t i = 0; i < faces.size(); ++i)
            for (const auto &c : faces[i].corners)
                if (const int n = corners.line(room(c)); n >= 0)
                    line.try_emplace(piece_of[i], n);
        for (std::size_t i = 0; i < faces.size(); ++i)
            if (const auto found = line.find(piece_of[i]); found != line.end() && mover[i] == nullptr)
                mover[i] = &s.pieces[static_cast<std::size_t>(found->second)].piece;
    }
    for (std::size_t i = 0; i < faces.size(); ++i) {
        if (mover[i] == nullptr && s.named_only && faces[i].level == 0)
            faces[i].level = kLeftOut;
        if (mover[i] == nullptr || faces[i].level != 0)
            continue;
        if (mover[i]->gone) {
            faces[i].level = kLeftOut;
            continue;
        }
        for (auto &c : faces[i].corners) {
            const auto at = room(c);
            const auto to = mover[i]->apply({at[0], at[1], at[2]});
            for (std::size_t k = 0; k < 3; ++k)
                c[k] = static_cast<float>(to[k] / kDaysPerKh2);
        }
        if (mover[i]->mirrored())
            std::swap(faces[i].corners[1], faces[i].corners[2]);
        faces[i].level = kKh1Piece;
    }
    std::erase_if(faces, [](const kh2::CollisionFace &f) { return f.level == kLeftOut; });
}

// `move_part ... joined pieces`: the faces of each joined piece (corner to corner) wholly in such a part's box tagged
// with it (their `level`, which KH1's faces leave 0: the part's number, from 1), the first such part's
void tag_pieces(std::vector<kh2::CollisionFace> &faces, const Settings &s)
{
    if (std::none_of(s.parts.begin(), s.parts.end(), [](const Moved &m) { return m.pieces; }))
        return;
    const std::vector<std::size_t> first = joined_faces(faces);
    std::map<std::size_t, std::array<float, 6>> bounds;
    for (std::size_t i = 0; i < faces.size(); ++i) {
        auto &b =
            bounds.try_emplace(first[i], std::array<float, 6>{1e9F, 1e9F, 1e9F, -1e9F, -1e9F, -1e9F}).first->second;
        for (const auto &c : faces[i].corners)
            for (std::size_t k = 0; k < 3; ++k) {
                b[k] = std::fmin(b[k], c[k] * kDaysPerKh2);
                b[k + 3] = std::fmax(b[k + 3], c[k] * kDaysPerKh2);
            }
    }
    for (std::size_t i = 0; i < faces.size(); ++i) {
        const auto &b = bounds.at(first[i]);
        for (std::size_t p = 0; p < s.parts.size() && p < kKh1Piece - 1 && faces[i].level == 0; ++p) {
            bool within = s.parts[p].pieces;
            for (std::size_t k = 0; k < 3 && within; ++k)
                within = b[k] >= s.parts[p].piece->box[k] - 0.001F && b[k + 3] <= s.parts[p].piece->box[k + 3] + 0.001F;
            if (within)
                faces[i].level = static_cast<std::uint8_t>(p + 1);
        }
    }
}

// Each face crossing a `move_part` box's side (the drawing's whole objects) cut along it, so that each piece goes
// with what it lies in: KH1's coarse faces run on from one object to the next (one armrest top across two armchairs,
// a chair's back over both) where its drawing's triangles do not
void cut_at_parts(std::vector<kh2::CollisionFace> &faces, const Settings &s)
{
    using Point = std::array<float, 3>;
    for (const Moved &m : s.parts) {
        if (!m.piece || m.own_faces())
            continue;
        std::array<float, 6> box{};
        for (std::size_t k = 0; k < 6; ++k)
            box[k] = m.piece->box[k] / kDaysPerKh2;
        for (std::size_t plane = 0; plane < 6; ++plane) {
            const std::size_t axis = plane % 3;
            const float at = box[plane];
            std::vector<kh2::CollisionFace> next;
            next.reserve(faces.size());
            for (const kh2::CollisionFace &f : faces) {
                bool overlaps = true; // (its bounds meet the box's on the other two axes)
                for (std::size_t a = 0; a < 3 && overlaps; ++a) {
                    if (a == axis)
                        continue;
                    const float lo = std::fmin(f.corners[0][a], std::fmin(f.corners[1][a], f.corners[2][a]));
                    const float hi = std::fmax(f.corners[0][a], std::fmax(f.corners[1][a], f.corners[2][a]));
                    overlaps = hi > box[a] && lo < box[a + 3];
                }
                float d[3];
                bool below = false, above = false;
                for (std::size_t c = 0; c < 3; ++c) {
                    d[c] = f.corners[c][axis] - at;
                    below = below || d[c] < -0.01F;
                    above = above || d[c] > 0.01F;
                }
                if (!overlaps || !below || !above) {
                    next.push_back(f);
                    continue;
                }
                // the polygon on each side, in the face's own order (its facing kept), each fanned into triangles
                std::vector<Point> side[2];
                // (a corner on the side, within 0.01, in both pieces: once in one alone, the other lost its share)
                const auto on = [](float v) { return v > 0.01F ? 1 : v < -0.01F ? -1 : 0; };
                for (std::size_t c = 0; c < 3; ++c) {
                    const Point &a = f.corners[c], &b = f.corners[(c + 1) % 3];
                    const float da = d[c], db = d[(c + 1) % 3];
                    if (on(da) >= 0)
                        side[1].push_back(a);
                    if (on(da) <= 0)
                        side[0].push_back(a);
                    if (on(da) * on(db) < 0) {
                        const float share = da / (da - db);
                        const Point x{a[0] + (b[0] - a[0]) * share, a[1] + (b[1] - a[1]) * share,
                                      a[2] + (b[2] - a[2]) * share};
                        side[0].push_back(x);
                        side[1].push_back(x);
                    }
                }
                for (const auto &poly : side)
                    for (std::size_t k = 1; k + 1 < poly.size(); ++k) {
                        kh2::CollisionFace piece = f;
                        piece.corners = {poly[0], poly[k], poly[k + 1]};
                        next.push_back(piece);
                    }
            }
            faces = std::move(next);
        }
    }
}

// Each floor with another floor's corner on one of its edges (a T: KH1's coarse faces, cut_at_parts's cuts) made a fan
// about its middle through those corners, so the stretches and warps, which move corners alone, keep the two joined: a
// floor left straight under a bent neighbour opened a slit a body's ground ray fell through (a fall on flat floor)
void close_t_junctions(std::vector<kh2::CollisionFace> &faces)
{
    using Point = std::array<float, 3>;
    constexpr float kCell = 64.0F, kOn = 0.02F; // (KH1's units, cm)
    const auto cell_of = [](float x, float z) {
        return (static_cast<std::int64_t>(std::floor(x / kCell)) << 32) ^
               static_cast<std::uint32_t>(static_cast<std::int32_t>(std::floor(z / kCell)));
    };
    const auto floor_of = [](const kh2::CollisionFace &f) { return f.level != kKh1Piece && rests(f); };
    std::unordered_map<std::int64_t, std::vector<Point>> grid;
    for (const kh2::CollisionFace &f : faces)
        if (floor_of(f))
            for (const Point &c : f.corners)
                grid[cell_of(c[0], c[2])].push_back(c);
    std::vector<kh2::CollisionFace> out;
    out.reserve(faces.size());
    for (const kh2::CollisionFace &f : faces) {
        if (!floor_of(f)) {
            out.push_back(f);
            continue;
        }
        std::vector<Point> poly;
        bool added = false;
        for (std::size_t e = 0; e < 3; ++e) {
            const Point &a = f.corners[e], &b = f.corners[(e + 1) % 3];
            poly.push_back(a);
            const Point d{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
            const float dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
            if (dd < 1e-6F)
                continue;
            std::vector<std::pair<float, Point>> on;
            const auto x0 = std::floor(std::fmin(a[0], b[0]) / kCell), x1 = std::floor(std::fmax(a[0], b[0]) / kCell);
            const auto z0 = std::floor(std::fmin(a[2], b[2]) / kCell), z1 = std::floor(std::fmax(a[2], b[2]) / kCell);
            for (float cx = x0; cx <= x1; ++cx)
                for (float cz = z0; cz <= z1; ++cz) {
                    const auto it = grid.find(cell_of(cx * kCell, cz * kCell));
                    if (it == grid.end())
                        continue;
                    for (const Point &p : it->second) {
                        const float t = ((p[0] - a[0]) * d[0] + (p[1] - a[1]) * d[1] + (p[2] - a[2]) * d[2]) / dd;
                        const float len = std::sqrt(dd);
                        if (t * len <= kOn || (1.0F - t) * len <= kOn)
                            continue;
                        const Point q{a[0] + d[0] * t - p[0], a[1] + d[1] * t - p[1], a[2] + d[2] * t - p[2]};
                        if (q[0] * q[0] + q[1] * q[1] + q[2] * q[2] > kOn * kOn)
                            continue;
                        if (std::none_of(on.begin(), on.end(), [&](const auto &o) { return o.first == t; }))
                            on.emplace_back(t, p);
                    }
                }
            std::sort(on.begin(), on.end(), [](const auto &l, const auto &r) { return l.first < r.first; });
            for (const auto &[t, p] : on)
                poly.push_back(p);
            added = added || !on.empty();
        }
        if (!added) {
            out.push_back(f);
            continue;
        }
        const Point mid{(f.corners[0][0] + f.corners[1][0] + f.corners[2][0]) / 3.0F,
                        (f.corners[0][1] + f.corners[1][1] + f.corners[2][1]) / 3.0F,
                        (f.corners[0][2] + f.corners[1][2] + f.corners[2][2]) / 3.0F};
        for (std::size_t k = 0; k < poly.size(); ++k) {
            kh2::CollisionFace piece = f;
            piece.corners = {mid, poly[k], poly[(k + 1) % poly.size()]};
            out.push_back(piece);
        }
    }
    faces = std::move(out);
}

// What close_t_junctions leaves, once moved (a corner a warp cut into one floor alone): each body floor's corner
// within kCrack of another's edge, off it, at its height, filled by the triangle the two ends make with it, upward
// (a slit a body's ground ray fell through; one lying over the floor beside it is the same ground twice)
std::size_t fill_floor_cracks(days::CollisionSource &source, days::CollisionRules &rules)
{
    using Point = std::array<float, 3>;
    // (the room's units; corners looked up on a fine grid, whole floors on a coarse one)
    constexpr float kCell = 0.5F, kCover = 2.0F, kCrack = 0.08F, kHeight = 0.02F;
    const auto cell_of = [](float x, float z, float size) {
        return (static_cast<std::int64_t>(std::floor(x / size)) << 32) ^
               static_cast<std::uint32_t>(static_cast<std::int32_t>(std::floor(z / size)));
    };
    const auto up = [](const Point &a, const Point &b, const Point &c) {
        const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
        const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
        const float x = uy * vz - uz * vy, y = uz * vx - ux * vz, z = ux * vy - uy * vx;
        return y / std::max(1e-12F, std::sqrt(x * x + y * y + z * z));
    };
    std::vector<std::size_t> floors;
    std::unordered_map<std::int64_t, std::vector<Point>> grid;
    std::unordered_map<std::int64_t, std::vector<std::size_t>> cover; // (each floor in the cells its bounds meet)
    for (std::size_t i = 0; i < source.triangles.size(); ++i) {
        const auto &t = source.triangles[i];
        if (source.keys[i] == kCamera || source.materials[i].rfind("ground", 0) != 0 || up(t[0], t[1], t[2]) <= 0.5F)
            continue;
        floors.push_back(i);
        for (const Point &c : t)
            grid[cell_of(c[0], c[2], kCell)].push_back(c);
        const float lx = std::fmin(t[0][0], std::fmin(t[1][0], t[2][0])),
                    hx = std::fmax(t[0][0], std::fmax(t[1][0], t[2][0]));
        const float lz = std::fmin(t[0][2], std::fmin(t[1][2], t[2][2])),
                    hz = std::fmax(t[0][2], std::fmax(t[1][2], t[2][2]));
        for (float cx = std::floor(lx / kCover); cx <= std::floor(hx / kCover); ++cx)
            for (float cz = std::floor(lz / kCover); cz <= std::floor(hz / kCover); ++cz)
                cover[cell_of(cx * kCover, cz * kCover, kCover)].push_back(i);
    }
    // whether a floor already holds that point (its plan, at its height)
    const auto covered = [&](const Point &q) {
        const auto it = cover.find(cell_of(q[0], q[2], kCover));
        if (it == cover.end())
            return false;
        for (const std::size_t j : it->second) {
            const auto &t = source.triangles[j];
            float s[3];
            for (std::size_t k = 0; k < 3; ++k) {
                const Point &u = t[k], &v = t[(k + 1) % 3];
                s[k] = (v[0] - u[0]) * (q[2] - u[2]) - (v[2] - u[2]) * (q[0] - u[0]);
            }
            const bool in = (s[0] >= 0 && s[1] >= 0 && s[2] >= 0) || (s[0] <= 0 && s[1] <= 0 && s[2] <= 0);
            if (in && std::fabs((t[0][1] + t[1][1] + t[2][1]) / 3.0F - q[1]) < 0.1F)
                return true;
        }
        return false;
    };
    std::set<std::array<std::int64_t, 3>> seen;
    std::size_t filled = 0;
    for (const std::size_t i : floors)
        for (std::size_t e = 0; e < 3; ++e) {
            const Point a = source.triangles[i][e], b = source.triangles[i][(e + 1) % 3];
            const float dx = b[0] - a[0], dz = b[2] - a[2], dd = dx * dx + dz * dz;
            if (dd < 1e-6F)
                continue;
            const float len = std::sqrt(dd);
            const auto x0 = std::floor((std::fmin(a[0], b[0]) - kCrack) / kCell);
            const auto x1 = std::floor((std::fmax(a[0], b[0]) + kCrack) / kCell);
            const auto z0 = std::floor((std::fmin(a[2], b[2]) - kCrack) / kCell);
            const auto z1 = std::floor((std::fmax(a[2], b[2]) + kCrack) / kCell);
            for (float cx = x0; cx <= x1; ++cx)
                for (float cz = z0; cz <= z1; ++cz) {
                    const auto it = grid.find(cell_of(cx * kCell, cz * kCell, kCell));
                    if (it == grid.end())
                        continue;
                    for (const Point &p : it->second) {
                        const float t = ((p[0] - a[0]) * dx + (p[2] - a[2]) * dz) / dd;
                        if (t * len <= 0.01F || (1.0F - t) * len <= 0.01F)
                            continue;
                        const float off = std::fabs((p[0] - a[0]) * dz - (p[2] - a[2]) * dx) / len;
                        if (off < 1e-6F || off > kCrack || std::fabs(a[1] + (b[1] - a[1]) * t - p[1]) > kHeight)
                            continue;
                        const auto key = [](const Point &q) {
                            return static_cast<std::int64_t>(std::lround(q[0] * 1000.0F)) * 1000003 +
                                   std::lround(q[2] * 1000.0F);
                        };
                        if (!seen.insert({key(a) + key(b), key(a) ^ key(b), key(p)}).second)
                            continue;
                        // (sampled along the slit from both ends to the corner, halfway across: a long wedge's
                        // corner end may lie under other slivers, its open middle not)
                        bool open = false;
                        for (const Point &end : {a, b})
                            for (const float k : {0.25F, 0.5F, 0.75F, 1.0F}) {
                                const Point x{end[0] + (p[0] - end[0]) * k, end[1] + (p[1] - end[1]) * k,
                                              end[2] + (p[2] - end[2]) * k};
                                const float u = ((x[0] - a[0]) * dx + (x[2] - a[2]) * dz) / dd;
                                const Point mid{(x[0] + a[0] + dx * u) * 0.5F, (x[1] + a[1] + (b[1] - a[1]) * u) * 0.5F,
                                                (x[2] + a[2] + dz * u) * 0.5F};
                                open = open || !covered(mid);
                            }
                        if (!open)
                            continue;
                        std::array<Point, 3> tri{a, p, b};
                        if (up(a, p, b) < 0.0F)
                            tri = {a, b, p};
                        source.triangles.push_back(tri);
                        source.materials.push_back(source.materials[i]);
                        source.passable.push_back(0);
                        source.keys.push_back(source.keys[i]);
                        source.ground_kinds.push_back(source.ground_kinds[i]);
                        if (const auto names = rules.names_by_triangle.find(i); names != rules.names_by_triangle.end())
                            rules.names_by_triangle[source.triangles.size() - 1] = names->second;
                        ++filled;
                    }
                }
        }
    return filled;
}

struct Cleaned final {
    std::size_t merged = 0, empty = 0, twice = 0;
};

// A KH1 map's triangles once cut, moved and filled, cleaned: a sliver (under kSliver high) merged into its neighbours
// by moving its corner onto its long edge (a needle's short edge joined), every triangle sharing that corner moving
// with it; then those with no area left or folded over and a triangle repeated (same corners and winding, key and material) dropped
Cleaned clean_triangles(days::CollisionSource &source, days::CollisionRules &rules)
{
    using Point = std::array<float, 3>;
    constexpr float kSliver = 0.001F, kGone = 1e-5F; // (the room's units)
    const auto key_of = [](const Point &p) {
        return std::array<std::int64_t, 3>{std::llround(p[0] * 1e5), std::llround(p[1] * 1e5),
                                           std::llround(p[2] * 1e5)};
    };
    const auto shape = [](const std::array<Point, 3> &t, float &least, int &apex, int &shortest) {
        float len[3], longest = 0.0F;
        int across = 0;
        for (int e = 0; e < 3; ++e) {
            const Point &a = t[e], &b = t[(e + 1) % 3];
            len[e] = std::hypot(b[0] - a[0], b[1] - a[1], b[2] - a[2]);
            if (len[e] > longest)
                longest = len[e], across = e;
        }
        const Point u{t[1][0] - t[0][0], t[1][1] - t[0][1], t[1][2] - t[0][2]};
        const Point v{t[2][0] - t[0][0], t[2][1] - t[0][1], t[2][2] - t[0][2]};
        const float twice = std::hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]);
        least = longest > 0.0F ? twice / longest : 0.0F;
        apex = (across + 2) % 3;
        shortest = static_cast<int>(std::min_element(len, len + 3) - len);
        return len[shortest];
    };
    Cleaned done;
    for (int round = 0; round < 8; ++round) {
        std::map<std::array<std::int64_t, 3>, Point> moves; // (a corner's place to where it goes)
        for (const auto &t : source.triangles) {
            float least = 0.0F;
            int apex = 0, shortest = 0;
            const float short_len = shape(t, least, apex, shortest);
            if (!(least < kSliver) || least < kGone)
                continue;
            if (short_len < kSliver) { // (a needle: its short edge's far end onto its near one)
                const Point &a = t[shortest], &b = t[(shortest + 1) % 3];
                if (moves.count(key_of(a)) == 0 && moves.count(key_of(b)) == 0)
                    moves.emplace(key_of(b), a);
                continue;
            }
            const Point &p = t[apex], &a = t[(apex + 1) % 3], &b = t[(apex + 2) % 3];
            const Point d{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
            const float s = ((p[0] - a[0]) * d[0] + (p[1] - a[1]) * d[1] + (p[2] - a[2]) * d[2]) /
                            (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            if (moves.count(key_of(p)) == 0 && moves.count(key_of(a)) == 0 && moves.count(key_of(b)) == 0)
                moves.emplace(key_of(p), Point{a[0] + d[0] * s, a[1] + d[1] * s, a[2] + d[2] * s});
        }
        if (moves.empty())
            break;
        done.merged += moves.size();
        for (auto &t : source.triangles)
            for (Point &c : t)
                if (const auto to = moves.find(key_of(c)); to != moves.end())
                    c = to->second;
    }
    std::set<std::tuple<std::array<std::array<std::int64_t, 3>, 3>, std::uint32_t, std::string>> seen;
    std::vector<std::size_t> kept;
    kept.reserve(source.triangles.size());
    for (std::size_t i = 0; i < source.triangles.size(); ++i) {
        float least = 0.0F;
        int apex = 0, shortest = 0;
        shape(source.triangles[i], least, apex, shortest);
        const auto &t = source.triangles[i];
        const float up = (t[1][2] - t[0][2]) * (t[2][0] - t[0][0]) - (t[1][0] - t[0][0]) * (t[2][2] - t[0][2]);
        // (and a floor a merge folded over, under kSliver high: the floors it folds over cover its ground)
        if (least < kGone || (up < 0.0F && source.materials[i].rfind("ground", 0) == 0)) {
            ++done.empty;
            continue;
        }
        std::array<std::array<std::int64_t, 3>, 3> corners{};
        for (std::size_t c = 0; c < 3; ++c)
            corners[c] = key_of(source.triangles[i][c]);
        // (turned to start at its least corner, its winding kept: a wall's back is its own triangle)
        std::rotate(corners.begin(), std::min_element(corners.begin(), corners.end()), corners.end());
        if (!seen.emplace(corners, i < source.keys.size() ? source.keys[i] : 0U, source.materials[i]).second) {
            ++done.twice;
            continue;
        }
        kept.push_back(i);
    }
    if (kept.size() == source.triangles.size())
        return done;
    days::CollisionSource out;
    std::map<std::size_t, std::vector<std::string>> names;
    for (const std::size_t i : kept) {
        if (const auto n = rules.names_by_triangle.find(i); n != rules.names_by_triangle.end())
            names[out.triangles.size()] = n->second;
        out.triangles.push_back(source.triangles[i]);
        out.materials.push_back(source.materials[i]);
        if (i < source.passable.size())
            out.passable.push_back(source.passable[i]);
        if (i < source.keys.size())
            out.keys.push_back(source.keys[i]);
        if (i < source.ground_kinds.size())
            out.ground_kinds.push_back(source.ground_kinds[i]);
    }
    source = std::move(out);
    rules.names_by_triangle = std::move(names);
    return done;
}

// `catch`: the grounds whose middle lies in one of its boxes (the room's own units, the map placed) lose the `nocatch`
// every ground away from KH2's dangle faces has (Ov022_FindClimbTarget): a KH1 room's, which marks no ledge, are caught
// where Days's are. How many
std::size_t catch_grounds(days::CollisionSource &source, const Settings &s)
{
    static const std::string kTag = " nocatch";
    std::size_t count = 0;
    for (std::size_t i = 0; i < source.triangles.size() && i < source.materials.size(); ++i) {
        std::string &m = source.materials[i];
        const std::size_t at = m.find(kTag);
        if (at == std::string::npos)
            continue;
        std::array<double, 3> middle{};
        for (const auto &c : source.triangles[i]) {
            const auto p = s.frame.apply({c[0], c[1], c[2]});
            for (std::size_t k = 0; k < 3; ++k)
                middle[k] += p[k] / 3.0;
        }
        if (std::any_of(s.catches.begin(), s.catches.end(), [&](const Keep &b) {
                return middle[0] >= std::min(b.x0, b.x1) && middle[0] <= std::max(b.x0, b.x1) &&
                       middle[2] >= std::min(b.z0, b.z1) && middle[2] <= std::max(b.z0, b.z1) && middle[1] >= b.y0 &&
                       middle[1] <= b.y1;
            })) {
            m.erase(at, kTag.size());
            ++count;
        }
    }
    return count;
}

// The map's ID_ and CH_ as the triangles of a collision: each face of a group kept that stops someone
// (kh2::days_collision_material, chosen), in the room's units, its material its name, its key who it stops (KH2's
// bits, kCamera for CH_'s, kAlways for a wall that opens) and a floor's ground kind; a wall also from its back as the
// studio's import makes one (room_change.cpp collision_source: within 60 degrees of upright)
days::CollisionSource source_of(const std::vector<unsigned char> &data, const Settings &s, days::CollisionRules &rules,
                                std::string &report)
{
    const bool kh1 = s.map.size() > 4 && s.map.ends_with(".bin");
    std::vector<kh2::CollisionFace> id_faces, ch_faces;
    if (kh1) {
        kh1_faces(data, s, id_faces, ch_faces);
        move_named(id_faces, s);
        move_named(ch_faces, s);
        tag_pieces(id_faces, s);
        tag_pieces(ch_faces, s);
        kh1_piece_faces(s, id_faces, ch_faces, report);
        cut_at_parts(id_faces, s);
        cut_at_parts(ch_faces, s);
        close_t_junctions(id_faces);
        close_t_junctions(ch_faces);
    } else {
        const auto file = kh2::read_map(data.data(), data.size());
        if (!file.collision)
            throw std::runtime_error("the map has no collision (entry 0x06, ID_)");
        id_faces = kh2::read_collision(data.data(), data.size(), file.entries[*file.collision].offset);
        if (file.camera_collision)
            ch_faces = kh2::read_collision(data.data(), data.size(), file.entries[*file.camera_collision].offset);
    }
    days::CollisionSource source;
    std::size_t left_out = 0, hidden = 0, cut = 0, named = 0, camera = 0, read = 0, moved = 0, solid = 0, opened = 0,
                laid = 0;
    // the places a ledge may be caught: the corners of KH2's dangle faces (dk::OctCollFile::getDanglePoint: mask
    // 0x400, any kind, their nearest edge); every other ground is `nocatch` for Days's climb (Ov022_FindClimbTarget)
    std::set<std::array<long, 3>> dangle_corners;
    const auto corner_key = [](const std::array<float, 3> &c) {
        return std::array<long, 3>{std::lround(c[0]), std::lround(c[1]), std::lround(c[2])};
    };
    for (const kh2::CollisionFace &f : id_faces) {
        if ((f.surface & kh2::kSurfaceDangle) != 0)
            for (const auto &c : f.corners)
                dangle_corners.insert(corner_key(c));
    }
    std::size_t caught = 0, uncaught = 0;
    // `stretch_whole group`: the group's faces' bounds its box (its middle what it follows), the room's units
    std::vector<days::StretchWhole> wholes = s.wholes;
    for (days::StretchWhole &w : wholes) {
        if (w.group < 0)
            continue;
        std::array<double, 6> b{INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
        for (const kh2::CollisionFace &f : id_faces)
            if (static_cast<int>(f.group) == w.group)
                for (const auto &c : f.corners)
                    for (std::size_t a = 0; a < 3; ++a) {
                        b[a] = std::fmin(b[a], c[a] * kDaysPerKh2);
                        b[a + 3] = std::fmax(b[a + 3], c[a] * kDaysPerKh2);
                    }
        if (b[0] <= b[3])
            w.box = b;
    }
    // the bodies' triangles made, by their corners: a camera's on one is marked there, not made again
    std::map<std::array<std::array<float, 3>, 3>, std::size_t> stopped;
    const auto take = [&](const std::vector<kh2::CollisionFace> &faces, bool for_camera, bool fences = false,
                          bool front = false) {
        read += faces.size();
        for (const kh2::CollisionFace &f : faces) {
            const auto wall_name = for_camera ? s.walls.end() : s.walls.find(f.group);
            std::string give = wall_name != s.walls.end() ? wall_name->second : std::string();
            bool camera_passes = false;
            for (const NamedBox &n : s.named)
                if (!for_camera && n.holds(f)) {
                    give = n.name;
                    camera_passes = n.camera_passes;
                }
            const bool shown = f.group < 64 && ((s.groups >> f.group) & 1U) != 0;
            if (!shown && give.empty()) {
                ++hidden;
                continue;
            }
            if (!fences && dropped(s.drops, f, for_camera)) {
                ++cut;
                continue;
            }
            // (CH_'s faces stop the camera alone: dk::Octree's camera tree, taken whatever their bits)
            kh2::CollisionFace as = f;
            as.surface &= ~kKh1Passed;
            bool rested = false; // a `solid` floor: the camera's too
            if (!for_camera && (f.surface & kKh1Passed) != 0 &&
                std::none_of(s.solids.begin(), s.solids.end(), [&](const TallBox &b) { return b.holds(f); })) {
                ++left_out; // (a KH1 face bodies pass, outside every `solid` box)
                continue;
            }
            if (for_camera)
                as.surface = kh2::kStopsPlayer | kh2::kStopsAttack | 1U; // a floor's kind: none a slide
            else if (std::any_of(s.solids.begin(), s.solids.end(), [&](const TallBox &b) { return b.holds(f); })) {
                // (such a floor is of kind WALL, 0x82, as the walls about it: a body falling on one never lands)
                as.surface |= kStops;
                rested = rests(f);
                if (rested)
                    as.surface = (as.surface & ~kh2::kSurfaceKind) | 1U;
                ++solid;
            }
            std::string material = kh2::days_collision_material(as, true);
            if (material.empty()) {
                ++left_out;
                continue;
            }
            std::uint32_t key = for_camera ? kCamera : (as.surface & kStops);
            if (!for_camera && (as.surface & kh2::kSurfaceKind) == kh2::kSurfaceWall)
                key |= kWallKind;
            if (!for_camera && (as.surface & kh2::kSurfaceKind) == 1U)
                key |= kFloorKind;
            if (!for_camera && (f.surface & 0x100000U) != 0)
                key |= kNoBody;
            if (!for_camera && (f.surface & kKh1GroundAlone) != 0)
                key |= kGroundAlone;
            if (!for_camera && material.rfind("ground", 0) == 0) {
                bool near_dangle = (f.surface & kh2::kSurfaceDangle) != 0;
                for (const auto &c : f.corners)
                    near_dangle = near_dangle || dangle_corners.count(corner_key(c)) != 0;
                if (!near_dangle)
                    material += " nocatch";
                ++(near_dangle ? caught : uncaught);
            }
            if (!give.empty())
                key = camera_passes ? kAlways | kCameraPasses : kAlways;
            std::array<std::array<float, 3>, 3> t{};
            for (std::size_t c = 0; c < 3; ++c)
                for (std::size_t k = 0; k < 3; ++k)
                    t[c][k] = f.corners[c][k] * kDaysPerKh2;
            for (const days::GroupMove &m : s.moves)
                if (m.group == f.group) {
                    for (auto &c : t) {
                        const auto p = m.apply({c[0], c[1], c[2]});
                        c = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
                    }
                    ++moved;
                }
            bool whole = kh1 && f.level == kKh1Piece;   // left by the stretches
            const auto kept_out = [&](const Moved &m) { // (`floors_stay`, `stay`: the part leaves the face)
                if (m.floors_stay && rests(f) && std::all_of(t.begin(), t.end(), [&](const auto &c) {
                        return c[1] <= m.piece->box[1] + m.floors_within;
                    }))
                    return true;
                for (const auto &[a, at] : m.stays)
                    if (std::all_of(t.begin(), t.end(), [&](const auto &c) {
                            return std::fabs(c[static_cast<std::size_t>(a)] - at) < 0.02;
                        }))
                        return true;
                return false;
            };
            // (in a KH1 map, a corner of a face no part takes on a part's side, where a face cut there went on into the
            // box: put where the part puts it, after the stretches, so the two stay joined; a hood's front cut at a
            // fireplace's top opened a slit the player slid into. Not where parts that meet there part: each its own)
            std::array<std::optional<std::array<double, 3>>, 3> pinned{};
            const auto in_piece = [&](const Moved &m) {
                if (kept_out(m) || (m.own_faces() && !m.nearest((t[0][0] + t[1][0] + t[2][0]) / 3.0,
                                                                (t[0][2] + t[1][2] + t[2][2]) / 3.0)))
                    return false;
                // (within 0.001: a piece cut_at_parts cut on the box's side lies a rounding over it, and was left)
                const auto near_holds = [&](const auto &c) {
                    const auto &b = m.piece->box;
                    for (std::size_t k = 0; k < 3; ++k)
                        if (c[k] < b[k] - 0.001F || c[k] > b[k + 3] + 0.001F)
                            return false;
                    return true;
                };
                return m.piece && std::all_of(t.begin(), t.end(), near_holds);
            };
            const bool tagged = kh1 && !fences && f.level != 0 && !whole; // (`pieces`: tag_pieces)
            if (const auto part = tagged ? s.parts.begin() + (f.level - 1)
                                         : std::find_if(s.parts.begin(), s.parts.end(),
                                                        [&](const Moved &m) {
                                                            return !m.pieces &&
                                                                   (m.piece ? in_piece(m) : m.box.holds(f));
                                                        });
                !whole && !fences && part != s.parts.end() && part->piece) {
                if (part->piece->gone)
                    continue;
                // (in a KH1 map, a corner on its part's side but inside another's box goes with that one, as its
                // neighbour across the side does: nested boxes of other heights (a fireplace's side on an oven) tore
                // KH1's coarse faces cut at their sides apart, a slit the player fell through)
                const auto mover = [&](const std::array<float, 3> &c) -> const khdays::kh2_map::MapPiece & {
                    const auto &b = part->piece->box;
                    bool side = false;
                    for (std::size_t k = 0; k < 3; ++k)
                        side = side || std::fabs(c[k] - b[k]) < 0.02F || std::fabs(c[k] - b[k + 3]) < 0.02F;
                    if (!side || !kh1 || part->own_faces())
                        return *part->piece;
                    for (const Moved &m : s.parts) {
                        if (&m == &*part || !m.piece || m.own_faces())
                            continue;
                        const auto &o = m.piece->box;
                        bool within = true;
                        for (std::size_t k = 0; k < 3 && within; ++k)
                            within = c[k] > o[k] + 0.02F && c[k] < o[k + 3] - 0.02F;
                        if (within)
                            return *m.piece;
                    }
                    return *part->piece;
                };
                for (auto &c : t) {
                    const auto q = mover(c).apply({c[0], c[1], c[2]});
                    c = {static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2])};
                }
                if (part->piece->mirrored())
                    std::swap(t[1], t[2]);
                whole = true;
                ++moved;
            } else if (!whole && !fences && part != s.parts.end() && !rests(f)) {
                for (auto &c : t)
                    for (std::size_t k = 0; k < 3; ++k)
                        c[k] += static_cast<float>(part->by[k]);
            } else if (!whole && !fences && part == s.parts.end() && kh1) {
                const auto on_box = [](const std::array<float, 3> &c, const std::array<float, 6> &b, bool &side) {
                    bool in = true;
                    side = false;
                    for (std::size_t k = 0; k < 3; ++k) {
                        in = in && c[k] >= b[k] - 0.02F && c[k] <= b[k + 3] + 0.02F;
                        side = side || std::fabs(c[k] - b[k]) < 0.02F || std::fabs(c[k] - b[k + 3]) < 0.02F;
                    }
                    return in;
                };
                for (std::size_t i = 0; i < 3; ++i)
                    for (const Moved &m : s.parts) {
                        bool side = false;
                        if (!m.piece || m.own_faces() || kept_out(m) || !on_box(t[i], m.piece->box, side) || !side)
                            continue;
                        const auto to = m.piece->apply({t[i][0], t[i][1], t[i][2]});
                        const bool apart = std::any_of(s.parts.begin(), s.parts.end(), [&](const Moved &o) {
                            bool other_side = false;
                            if (&o == &m || !o.piece || o.own_faces() || !on_box(t[i], o.piece->box, other_side))
                                return false;
                            const auto there = o.piece->apply({t[i][0], t[i][1], t[i][2]});
                            return std::fabs(there[0] - to[0]) + std::fabs(there[1] - to[1]) +
                                       std::fabs(there[2] - to[2]) >
                                   0.05;
                        });
                        if (!apart)
                            pinned[i] = to;
                        break;
                    }
            }
            for (const days::StretchWhole &w : wholes)
                if (!whole &&
                    (w.group >= 0 ? static_cast<int>(f.group) == w.group
                                  : w.holds(t[0][0], t[0][1], t[0][2]) && w.holds(t[1][0], t[1][1], t[1][2]) &&
                                        w.holds(t[2][0], t[2][1], t[2][2]))) {
                    whole = true;
                    const auto shift = w.shift(s.stretches);
                    for (auto &c : t) {
                        c[0] += static_cast<float>(shift[0]);
                        c[2] += static_cast<float>(shift[2]);
                    }
                }
            for (const days::MapStretch &st : s.stretches)
                for (auto &c : t)
                    if (!whole)
                        c[static_cast<std::size_t>(st.axis)] =
                            static_cast<float>(st.apply(c[static_cast<std::size_t>(st.axis)]));
            // (`stretch_rise`: cut at its knots, each piece following the floor as drawn)
            std::vector<days::MapWarp::Face> pieces{t};
            const auto warp = [](const days::MapWarp &wp, days::MapWarp::Face &face) {
                const auto across = static_cast<std::size_t>(wp.across); // (a `whole` warp's face by its middle)
                if (wp.whole && !wp.takes_whole((face[0][across] + face[1][across] + face[2][across]) / 3.0))
                    return;
                for (auto &c : face) {
                    const auto q = wp.whole ? wp.apply_full({c[0], c[1], c[2]}) : wp.apply({c[0], c[1], c[2]});
                    c = {static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2])};
                }
            };
            for (const days::MapWarp &wp : s.warps) {
                // (a face a part moved is held as the drawing holds its triangles: no warp but a rise,
                // kh2_map/stretch.cpp; a floor cut where a warp fades, its ground kept whole about KH1's T corners)
                // (nor a fence by pins, which put the map where the fences stand)
                if ((whole && !wp.rise) || wp.drawing_only() || (fences && wp.by_places()))
                    continue; // (a warp of pictures: the drawing's alone)
                std::vector<days::MapWarp::Face> next;
                for (const auto &piece : pieces)
                    for (auto &part : wp.pieces(piece, !wp.rise && rests(f))) {
                        warp(wp, part);
                        next.push_back(part);
                    }
                pieces = std::move(next);
                warp(wp, t);
            }
            if (!s.mesh.empty() && !whole && !fences) { // (`stretch_mesh`: cut along its edges as the drawing is)
                std::vector<days::MapWarp::Face> next;
                const auto put = [&s](const days::PlanMesh::Point &p) {
                    const auto q = s.mesh.put(p);
                    return std::array<float, 3>{static_cast<float>(q[0]), static_cast<float>(q[1]),
                                                static_cast<float>(q[2])};
                };
                for (const auto &piece : pieces) {
                    std::array<days::PlanMesh::Point, 3> at{};
                    for (std::size_t c = 0; c < 3; ++c)
                        at[c] = {piece[c][0], piece[c][1], piece[c][2]};
                    const auto cut_up = s.mesh.cut(at);
                    if (cut_up.empty())
                        next.push_back({put(at[0]), put(at[1]), put(at[2])});
                    for (const auto &shares : cut_up) {
                        days::MapWarp::Face &made = next.emplace_back();
                        for (std::size_t c = 0; c < 3; ++c)
                            made[c] = put(days::PlanMesh::corner(at, shares[c]));
                    }
                }
                pieces = std::move(next);
                for (auto &corner : t)
                    corner = put({corner[0], corner[1], corner[2]});
            }
            // (`lay_ground`: the map's ground, of a KH1 map its ground alone (sand, not the rocks on it), as drawn)
            // (a KH1 one's however steep, as drawn: left out, a steep face kept corners the ones beside it had moved)
            if (!s.lay.faces.empty() && !fences && (kh1 ? (f.surface & kKh1GroundAlone) != 0 : rests(f))) {
                std::vector<days::MapWarp::Face> next;
                for (const auto &piece : pieces) {
                    std::array<days::GroundLay::Point, 3> at{};
                    for (std::size_t c = 0; c < 3; ++c)
                        at[c] = {piece[c][0], piece[c][1], piece[c][2]};
                    const auto cut_up = s.lay.takes(at) ? s.lay.cut(at) : decltype(s.lay.cut(at)){};
                    if (cut_up.empty())
                        next.push_back(piece);
                    for (const auto &shares : cut_up) {
                        days::MapWarp::Face &made = next.emplace_back();
                        for (std::size_t c = 0; c < 3; ++c) {
                            const auto p = s.lay.corner(at, shares[c]);
                            made[c] = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
                        }
                    }
                }
                pieces = std::move(next);
            }
            for (std::size_t i = 0; i < 3; ++i) {
                if (!pinned[i])
                    continue;
                const std::array<float, 3> to{static_cast<float>((*pinned[i])[0]), static_cast<float>((*pinned[i])[1]),
                                              static_cast<float>((*pinned[i])[2])};
                for (auto &piece : pieces)
                    for (auto &c : piece)
                        if (std::fabs(c[0] - t[i][0]) < 1e-4F && std::fabs(c[1] - t[i][1]) < 1e-4F &&
                            std::fabs(c[2] - t[i][2]) < 1e-4F)
                            c = to;
                t[i] = to;
            }
            using Point = std::array<float, 3>;
            const auto add = [&](const std::array<Point, 3> &tri, std::uint32_t who, const std::string &name) {
                if (who == kCamera) {
                    if (const auto body = stopped.find(tri); body != stopped.end()) {
                        source.keys[body->second] |= kCameraToo;
                        ++camera;
                        return;
                    }
                } else if ((who & kAlways) == 0) {
                    stopped.emplace(tri, source.triangles.size());
                }
                if (!name.empty()) {
                    rules.names_by_triangle[source.triangles.size()].push_back(name);
                    ++named;
                }
                source.triangles.push_back(tri);
                source.materials.push_back(material);
                source.passable.push_back(0);
                source.keys.push_back(who);
                source.ground_kinds.push_back(who == kCamera ? -1 : kh1 ? kh1_ground(f.color) : days_ground(f.color));
                camera += who == kCamera ? 1U : 0U;
            };
            // a wall also from its back, but not the camera's: KH2's and KH1's meet one from its front alone
            // (dk::Ray::intersectPolygon, sub_140190080), and the camera was pulled onto a player past one by its back
            const auto add_sides = [&](const std::array<Point, 3> &tri, std::uint32_t who, const std::string &name) {
                add(tri, who, name);
                const Point &a = tri[0], &b = tri[1], &c = tri[2];
                const float e0[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                const float e1[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                const float n[3] = {e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2],
                                    e0[0] * e1[1] - e0[1] * e1[0]};
                const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (!front && (who != kCamera || fences) && material.rfind("wall", 0) == 0 && length > 0.0F &&
                    std::fabs(n[1] / length) < 0.5F)
                    add({a, c, b}, who, name);
            };
            // `hole`: the face cut about the first opening across it, what was in that its gate's wall, its sides
            bool holed = false;
            for (const Opening &o : s.holes) {
                khdays::kh2_map::HoleCut<Point> made;
                const auto at = [](Point &p, int axis) -> float & { return p[static_cast<std::size_t>(axis)]; };
                const auto mix = [](const Point &a, const Point &b, float share) {
                    return Point{a[0] + (b[0] - a[0]) * share, a[1] + (b[1] - a[1]) * share,
                                 a[2] + (b[2] - a[2]) * share};
                };
                if (holed || !khdays::kh2_map::cut_hole(o.hole, t, at, mix, made))
                    continue;
                holed = true;
                ++opened;
                const auto fan = [&](const std::vector<Point> &poly, std::uint32_t who, const std::string &name) {
                    for (std::size_t k = 1; k + 1 < poly.size(); ++k)
                        add_sides({poly[0], poly[k], poly[k + 1]}, who, name);
                };
                for (const auto &poly : made.left)
                    fan(poly, key, give);
                if (!o.name.empty() && !for_camera)
                    fan(made.taken, kAlways, o.name);
                for (const auto &side : made.sides) {
                    if (side.axis == 1 && side.low)
                        continue; // (the floor's own)
                    Point a = side.a, b = side.b;
                    at(a, o.hole.axis) = at(b, o.hole.axis) = made.behind;
                    fan({side.a, side.b, b, a}, key, give);
                }
            }
            if (holed)
                continue;
            const bool floor_face = rests(f); // (a mirrored part's turned back: its corners swapped above)
            for (const auto &piece : pieces) {
                const Point &a = piece[0], &b = piece[1], &c = piece[2];
                const float e0[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                const float e1[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                const float n[3] = {e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2],
                                    e0[0] * e1[1] - e0[1] * e1[0]};
                if (n[0] * n[0] + n[1] * n[1] + n[2] * n[2] < 1e-12F)
                    continue; // (closed by a warp: a wall's band the room cuts away)
                // a floor a warp folded over (one corner in its band, past its neighbours' edge): the two it folds
                // over cover its ground, and face down it would hold a body falling there
                if (floor_face && n[1] < 0.0F)
                    continue;
                // a KH1 wall a warp laid past a floor's slope (rests: a cut band squashed at the rail's top): KH1
                // has it upright, and lying it would push a body up as a floor that holds no one (no ground)
                const float n_len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (kh1 && !for_camera && material.rfind("ground", 0) != 0 && n[1] > 0.5F * n_len) {
                    ++laid;
                    continue;
                }
                add_sides(piece, key, give);
                // (CH_ has no floor where KH2's player never stands: the camera would sink through this one)
                if (rested && give.empty())
                    add(piece, kCamera, give);
            }
        }
    };
    take(id_faces, false);
    if (!ch_faces.empty())
        take(ch_faces, true);
    for (const Fence &fence : s.fences) {
        // (of a group kept, whichever)
        const auto faces = fence.faces(static_cast<std::uint8_t>(std::countr_zero(s.groups)));
        if (!fence.camera)
            take(faces, false, true);
        if (!fence.bodies && !fence.attacks)
            take(faces, true, true);
    }
    std::vector<kh2::CollisionFace> hills = s.hills;
    if (kh1)
        drawn_hills(data, s, hills, report);
    for (kh2::CollisionFace &f : hills)
        f.group = static_cast<std::uint8_t>(std::countr_zero(s.groups));
    take(hills, false, true);
    take(hills, true, true);
    std::vector<kh2::CollisionFace> fronts = s.fronts;
    for (kh2::CollisionFace &f : fronts)
        f.group = static_cast<std::uint8_t>(std::countr_zero(s.groups));
    take(fronts, false, true, true);
    take(fronts, true, true, true);
    std::vector<kh2::CollisionFace> banks = s.banks;
    for (kh2::CollisionFace &f : banks)
        f.group = static_cast<std::uint8_t>(std::countr_zero(s.groups));
    take(banks, true, true);
    const std::size_t by_box = s.catches.empty() ? 0 : catch_grounds(source, s);
    caught += by_box;
    uncaught -= std::min(uncaught, by_box);
    if (kh1) {
        report += " " + std::to_string(fill_floor_cracks(source, rules)) + " floor cracks filled,";
        const Cleaned cleaned = clean_triangles(source, rules);
        report += " " + std::to_string(cleaned.merged) + " sliver corners merged, " + std::to_string(cleaned.empty) +
                  " triangles with no area or folded and " + std::to_string(cleaned.twice) + " repeated dropped, " +
                  std::to_string(laid) + " walls laid flat dropped,";
    }
    report += " " + std::to_string(read) + " faces: " + std::to_string(source.triangles.size()) + " triangles taken (" +
              std::to_string(camera) + " the camera's), " + std::to_string(left_out) + " left out by their flags, " +
              std::to_string(hidden) + " of groups not shown, " + std::to_string(cut) + " in `drop` boxes, " +
              std::to_string(named) + " named as walls that open, " + std::to_string(solid) +
              " made to stop everyone (`solid`), " + std::to_string(opened) + " cut open (`hole`), " +
              std::to_string(moved) + " moved with their group (`move_group`), " + std::to_string(caught) +
              " grounds a ledge may be caught on, " + std::to_string(uncaught) + " nocatch";
    return source;
}

// What tells one room's collision from another's: its counts (grounds, walls, ceilings, named records: header +0x7c
// ...) and each list's first face's first corner
struct Print final {
    std::array<std::uint16_t, 4> counts{};
    std::array<std::array<std::int32_t, 3>, 3> first{};
    bool operator==(const Print &) const = default;
};

// Whether a face of this key stops a caster (KHDAYS_KH2_CAST_*)
bool stops(std::uint16_t key, int who)
{
    if ((key & kAlways) != 0)
        return who != KHDAYS_KH2_CAST_CAMERA || (key & kCameraPasses) == 0;
    switch (who) {
    case KHDAYS_KH2_CAST_PLAYER: return (key & kh2::kStopsPlayer) != 0;
    case KHDAYS_KH2_CAST_ATTACK:
    case KHDAYS_KH2_CAST_GLOB: return (key & kh2::kStopsAttack) != 0;
    case KHDAYS_KH2_CAST_CAMERA: return (key & (kCamera | kCameraToo)) != 0;
    case KHDAYS_KH2_CAST_GAME: return false;
    default: return (key & kh2::kStopsEnemy) != 0;
    }
}

struct Room final {
    std::string name; // wd_<code> #<member>, for the log
    Print print;
    std::array<std::vector<std::uint16_t>, 3> keys;
    std::array<std::vector<std::uint8_t>, 3> stops; // whom each stops, a bit a caster; 0xff the game's own faces
    bool camera_passes = false;                 // a face of the game's among them the camera passes
    std::shared_ptr<const days::RoomMove> move; // its heights onto the map's ground (`place`s, kept grounds)
    std::string map;                            // its settings' `map` (kh2map/<name>.map)
    days::MapFrame frame;                       // the map's place in the room (`map_frame`)
    std::vector<std::string> models;            // the room's models by the game's table, "/wd_<code>#<member>/" each
};

constexpr std::array<unsigned, 3> kListAt{0xa0, 0xa4, 0xa8}; // the lists (resolved: references)
constexpr std::array<unsigned, 3> kFaceSize{0x88, 0x84, 0x84};
constexpr unsigned kCountsAt = 0x7c, kFaceFlags = 0x10, kFaceCorners = 0x50;
constexpr std::uint16_t kFaceOff = 0x4000; // the walkers skip it (Ov002_SetWidgetHidden's)

// `word(at)`: the collision's 32-bit word at `at` from its start (the lists' references resolved or not: `list(l)`)
Print print_of(const std::function<std::uint16_t(unsigned)> &half, const std::function<std::int32_t(unsigned)> &word,
               const std::function<unsigned(std::size_t)> &list)
{
    Print p;
    for (std::size_t k = 0; k < 4; ++k)
        p.counts[k] = half(kCountsAt + 2 * static_cast<unsigned>(k));
    for (std::size_t l = 0; l < 3; ++l)
        for (unsigned k = 0; k < 3; ++k)
            p.first[l][k] = p.counts[l] != 0 ? word(list(l) + kFaceCorners + 4 * k) : 0;
    return p;
}

Print print_held(KhdaysRef model)
{
    return print_of([&](unsigned at) { return checked_rd16(model + at); },
                    [&](unsigned at) { return static_cast<std::int32_t>(checked_rd32(at)); },
                    [&](std::size_t l) { return checked_rd32(model + kListAt[l]); });
}

// A room as the game holds it (Coll_ResolveModelBlobPointers's): the room it is, which faces are off for whom
struct Held final {
    KhdaysRef model = 0;
    Print print;
    const Room *room = nullptr;
    int applied = -1; // the caster whose faces are on
    // a face turned off for it, still off while the blob is the one we chose in (the room loaded again at the same
    // place has every face on): list, index; -1 none
    int off_list = -1, off_index = -1;
    std::shared_ptr<const BodyRoom> body; // its faces as the body's pass reads them, made at first ask
};

std::mutex lock;
std::weak_ptr<const BodyRoom> last_body; // the room body_room last gave (ground_colour_under's)
std::map<std::string, Room> rooms;       // by name
std::vector<Held> held;                  // the rooms the game holds, by their blob
thread_local int caster = KHDAYS_KH2_CAST_ENEMY;

// Whether the game's own face `i` of list `l` is one the camera's eye goes through, as kh2_camera_hooks.c's eye_passes
// tells by the tags of its slots 1 and 2 (nohit, nocam, sicon: the walls nothing is drawn on)
bool eye_passes(const days::RoomCollision &room, std::size_t l, std::size_t i)
{
    for (std::size_t p = 1; p < 3 && i < room.faces[l].size(); ++p) {
        const std::size_t slot = room.faces[l][i].slots[p];
        const std::string text = slot < room.named.size() ? room.named[slot].text() : "";
        if (text == "nohit" || text == "nocam" || text == "sicon")
            return true;
    }
    return false;
}

// `passed`: the kept faces the camera passes, by their corners as they stand in the room made
using Corners = decltype(days::RoomFace::v);
Room make_room(const std::string &name, const std::vector<unsigned char> &blob, const days::CollisionReport &built,
               const days::CollisionSource &source, const days::RoomCollision &made,
               const std::array<std::set<Corners>, 3> &passed)
{
    Room r;
    r.name = name;
    const auto s32 = [&](unsigned at) {
        return at + 4 <= blob.size() ? static_cast<std::int32_t>(blob[at] | (blob[at + 1] << 8) | (blob[at + 2] << 16) |
                                                                 (static_cast<std::uint32_t>(blob[at + 3]) << 24))
                                     : 0;
    };
    r.print = print_of([&](unsigned at) { return static_cast<std::uint16_t>(blob[at] | (blob[at + 1] << 8)); }, s32,
                       [&](std::size_t l) { return static_cast<unsigned>(s32(kListAt[l])); }); // (offsets on disk)
    for (std::size_t l = 0; l < 3; ++l) {
        for (const auto &triangles : built.face_triangles[l]) {
            // one of the original's (a gate's, a wall's that opens) the game's alone
            std::uint16_t key = triangles.empty() ? kAlways : 0;
            for (const std::size_t t : triangles)
                key = static_cast<std::uint16_t>(key | (t < source.keys.size() ? source.keys[t] : kAlways));
            const std::size_t i = r.keys[l].size();
            if (l != 1 && triangles.empty() && i < made.faces[l].size()) {
                // (a surface tag is no gate: Olympus Coliseum's platform tops half `nocatch`, which fell through)
                bool names = false;
                for (std::size_t p = 0; p < 4; ++p) {
                    const std::size_t slot = made.faces[l][i].slots[p];
                    names = names || (days::slot_names(static_cast<int>(l), p) && slot < made.named.size() &&
                                      std::find(days::kSurfaceTags.begin(), days::kSurfaceTags.end(),
                                                made.named[slot].text()) == days::kSurfaceTags.end());
                }
                if (!names)
                    key = static_cast<std::uint16_t>(key | kKeptGround | (l == 0 ? kFloorKind : 0));
            }
            if (triangles.empty() && i < made.faces[l].size() && passed[l].count(made.faces[l][i].v) != 0)
                key = static_cast<std::uint16_t>(key | kCameraPasses);
            r.camera_passes = r.camera_passes || (key & kCameraPasses) != 0;
            if (triangles.empty() && eye_passes(made, l, i))
                key = static_cast<std::uint16_t>(key | kCameraPasses); // (its casts go past it themselves)
            r.keys[l].push_back(key);
            std::uint8_t whom = 0;
            for (int who = 0; who < 7; ++who)
                whom = static_cast<std::uint8_t>(whom | (stops(key, who) ? 1U << who : 0U));
            r.stops[l].push_back((key & kAlways) != 0 ? std::uint8_t{0xff} : whom);
        }
    }
    return r;
}

// The room `model` is (a blob the game holds: one of ours, else none), found again when its print changes
Held *find_held(KhdaysRef model)
{
    const Print now = print_held(model);
    for (auto it = held.begin(); it != held.end(); ++it) {
        // (moved last: map_frame takes the room taken up last; a room loaded again at its old place after a cutscene
        // on a room sharing its map was found here, left behind that room's, and its map drawn in that room's frame)
        if (it->model == model && it->print == now) {
            std::rotate(it, std::next(it), held.end());
            return &held.back();
        }
    }
    std::erase_if(held, [&](const Held &h) { return h.model == model; });
    Held h;
    h.model = model;
    h.print = now;
    for (const auto &[name, room] : rooms) {
        if (room.print == now && room.keys[0].size() == now.counts[0] && room.keys[1].size() == now.counts[1] &&
            room.keys[2].size() == now.counts[2]) {
            h.room = &room;
            khdays_log("kh2 collision: %s held at 0x%08x: its faces chosen by who casts", name.c_str(), model);
            break;
        }
    }
    if (held.size() > 32)
        held.erase(held.begin());
    held.push_back(h);
    return &held.back();
}


// by world, member: each room's heights put on its map's floor
std::map<std::string, std::map<std::size_t, std::shared_ptr<const days::RoomMove>>> made_fits;

// The walls built that lean told to the game's wall test (khdays_kh2_leaning_wall) by their plane's spare half, which
// RoomPoly_BuildPlanes leaves as it is; the game's own faces, kept, are tested as it does
void mark_leaning(days::RoomCollision &made, const days::CollisionReport &built)
{
    constexpr std::size_t kWalls = 1, kSpare = 6;
    for (std::size_t i = 0; i < made.faces[kWalls].size() && i < built.face_triangles[kWalls].size(); ++i) {
        days::RoomFace &f = made.faces[kWalls][i];
        std::array<double, 3> a{}, b{};
        for (std::size_t k = 0; k < 3; ++k)
            a[k] = f.v[1][k] - f.v[0][k], b[k] = f.v[2][k] - f.v[0][k];
        const bool leans = a[2] * b[0] - a[0] * b[2] != 0.0; // (its normal's height, no unit)
        if (leans && !built.face_triangles[kWalls][i].empty())
            f.planes[kSpare] = 1;
    }
}

// The room's grounds (its own frame) and the map's (the triangles of `source` named a ground that stop someone)
days::GroundTriangles room_grounds(const days::RoomCollision &c)
{
    days::GroundTriangles out;
    for (const days::RoomFace &f : c.faces[0]) {
        const auto at = [&](std::size_t k) {
            return std::array<double, 3>{f.v[k][0] / 4096.0, f.v[k][1] / 4096.0, f.v[k][2] / 4096.0};
        };
        for (std::size_t k = 2; k < f.corners && k < f.v.size(); ++k)
            out.push_back({at(0), at(k - 1), at(k)});
    }
    return out;
}

// The grounds of the game's kept beside the map's (`keep`: Olympus Coliseum's platforms), where the map has them:
// what stands on one stays on it, not put on the map's ground under it
days::GroundTriangles kept_grounds(const days::RoomCollision &c, const days::CollisionRules &rules)
{
    days::GroundTriangles out;
    for (const auto &[l, i] : rules.keep_faces) {
        if (l != 0 || i >= c.faces[0].size())
            continue;
        const days::RoomFace &f = c.faces[0][i];
        const auto moved = rules.keep_shifts.find({0, i});
        const auto at = [&](std::size_t k) {
            std::array<double, 3> p{};
            for (std::size_t a = 0; a < 3; ++a)
                p[a] = (f.v[k][a] + (moved != rules.keep_shifts.end() ? moved->second[a] : 0)) / 4096.0;
            return p;
        };
        for (std::size_t k = 2; k < f.corners && k < f.v.size(); ++k)
            out.push_back({at(0), at(k - 1), at(k)});
    }
    return out;
}

days::GroundTriangles map_grounds(const days::CollisionSource &source)
{
    days::GroundTriangles out;
    for (std::size_t t = 0; t < source.triangles.size(); ++t) {
        if (source.materials[t].rfind("ground", 0) != 0 || (source.keys[t] & kCamera) != 0)
            continue;
        std::array<std::array<double, 3>, 3> tri{};
        for (std::size_t c = 0; c < 3; ++c)
            for (std::size_t k = 0; k < 3; ++k)
                tri[c][k] = source.triangles[t][c][k];
        out.push_back(tri);
    }
    return out;
}
} // namespace

std::shared_ptr<const BodyRoom> body_room(std::uint32_t world)
{
    // a ModelGroup: +4 its models, the first the room's blob (Collision_RunSphereCast's); a blob's +0x64 what a cast
    // adds to a place (CollCast_SetupModelSpace), its face lists +0xa0.. (a face: +0x12 its corner count, +0x14 its
    // normal s16 4096 = 1, +0x1c its distance n . p >> 12, +0x50 its corners)
    if (world == 0 || !khdays_game_ram(world + 8))
        return nullptr;
    const KhdaysRef models = rd32(world + 4);
    if (models == 0 || !khdays_game_ram(models))
        return nullptr;
    const KhdaysRef model = rd32(models);
    if (model == 0 || !khdays_game_ram(model + 0xb0))
        return nullptr;
    std::lock_guard<std::mutex> hold(lock);
    if (rooms.empty())
        return nullptr;
    Held *h = find_held(model);
    if (h->room == nullptr)
        return nullptr;
    if (h->body != nullptr) {
        last_body = h->body;
        return h->body;
    }
    auto made = std::make_shared<BodyRoom>();
    made->model = model;
    made->kh1 = h->room->map.ends_with(".bin");
    if (made->kh1)
        made->camera_reach = kCameraReach;
    for (unsigned k = 0; k < 3; ++k)
        made->offset[k] = static_cast<std::int32_t>(rd32(model + 0x64 + 4 * k)) / 4096.0;
    for (std::size_t l = 0; l < 3; ++l) {
        const KhdaysRef list = checked_rd32(model + kListAt[l]);
        const auto &keys = h->room->keys[l];
        for (std::size_t i = 0; i < keys.size(); ++i) {
            const KhdaysRef at = list + static_cast<unsigned>(i) * kFaceSize[l];
            if (!khdays_game_ram(at + kFaceSize[l] - 1))
                break;
            BodyFace f;
            f.ref = at;
            f.list = static_cast<int>(l);
            f.key = keys[i];
            f.count = std::clamp(static_cast<int>(rd16(at + 0x12)), 0, 4);
            for (unsigned k = 0; k < 3; ++k)
                f.n[k] = static_cast<short>(rd16(at + 0x14 + 2 * k)) / 4096.0;
            f.d = static_cast<std::int32_t>(rd32(at + 0x1c)) / 4096.0;
            for (int c = 0; c < f.count; ++c) {
                for (unsigned k = 0; k < 3; ++k) {
                    const double v =
                        static_cast<std::int32_t>(rd32(at + kFaceCorners + 12 * static_cast<unsigned>(c) + 4 * k)) /
                        4096.0;
                    f.v[c][k] = v;
                    f.lo[k] = c == 0 ? v : std::min(f.lo[k], v);
                    f.hi[k] = c == 0 ? v : std::max(f.hi[k], v);
                }
            }
            if (f.count >= 3)
                made->faces.push_back(f);
        }
    }
    khdays_log("kh2 collision: %s's %zu faces taken for KH2's body collision", h->room->name.c_str(),
               made->faces.size());
    h->body = made;
    last_body = made;
    return made;
}

bool ground_colour_under(const double at[3], float rgb[3])
{
    std::shared_ptr<const BodyRoom> room;
    {
        std::lock_guard<std::mutex> hold(lock);
        room = last_body.lock();
    }
    if (room == nullptr)
        return false;
    const double x = at[0] + room->offset[0], y = at[1] + room->offset[1], z = at[2] + room->offset[2];
    const BodyFace *found = nullptr;
    double top = -1e30;
    for (const BodyFace &f : room->faces) {
        if (f.list != 0 || std::fabs(f.n[1]) < 1e-3 || x < f.lo[0] || x > f.hi[0] || z < f.lo[2] || z > f.hi[2])
            continue;
        double sign = 0.0;
        bool inside = true;
        for (int c = 0; c < f.count && inside; ++c) {
            const double *a = f.v[c], *b = f.v[(c + 1) % f.count];
            const double cross = (b[0] - a[0]) * (z - a[2]) - (b[2] - a[2]) * (x - a[0]);
            if (std::fabs(cross) < 1e-12)
                continue;
            if (sign == 0.0)
                sign = cross;
            else if ((cross > 0.0) != (sign > 0.0))
                inside = false;
        }
        const double h = (f.d - f.n[0] * x - f.n[2] * z) / f.n[1];
        if (inside && h <= y + 0.05 && h > top) {
            top = h;
            found = &f;
        }
    }
    if (found == nullptr || !khdays_game_ram(found->ref + 0x85))
        return false;
    const unsigned colour = rd16(found->ref + 0x84);
    if (colour == 0) // (0 keeps the colour a character had: none of its own)
        return false;
    rgb[0] = static_cast<float>(colour & 31U) / 31.0F;
    rgb[1] = static_cast<float>((colour >> 5) & 31U) / 31.0F;
    rgb[2] = static_cast<float>((colour >> 10) & 31U) / 31.0F;
    return true;
}

bool camera_face(std::uint16_t key)
{
    return stops(key, KHDAYS_KH2_CAST_CAMERA);
}

bool body_stops(std::uint16_t key, int who)
{
    // the body's pass (dk::OctCollFile::collisionSphere, collisionDown): KH2's faces that stop `who` but those it
    // skips; the game's own (a gate's, a col_wall's) are Days's, as the game turns them
    if ((key & kKeptGround) != 0)
        return who != KHDAYS_KH2_CAST_CAMERA && who != KHDAYS_KH2_CAST_GAME;
    return (key & (kAlways | kNoBody | kCamera)) == 0 && stops(key, who);
}

bool wall_kind(std::uint16_t key)
{
    return (key & kWallKind) != 0;
}

bool game_face(std::uint16_t key)
{
    return (key & kAlways) != 0;
}

bool floor_kind(std::uint16_t key)
{
    return (key & kFloorKind) != 0;
}

bool ground_alone(std::uint16_t key)
{
    return (key & kGroundAlone) != 0;
}

std::map<std::size_t, std::shared_ptr<const days::RoomMove>> fits(const std::string &code)
{
    std::lock_guard<std::mutex> hold(lock);
    const auto found = made_fits.find(code);
    return found == made_fits.end() ? std::map<std::size_t, std::shared_ptr<const days::RoomMove>>{} : found->second;
}

std::optional<days::MapFrame> map_frame(const std::string &map, const std::string &model)
{
    std::lock_guard<std::mutex> hold(lock);
    // the rooms the game's table gives this model: rooms sharing a map need not share its frame (Wonderland's room 1
    // and the small room 5 on aw00_02), and a scene may load a room's model alone, no stage to tell the room by
    const auto has_model = [&](const Room &room) {
        return std::any_of(room.models.begin(), room.models.end(),
                           [&](const std::string &m) { return model.find(m) != std::string::npos; });
    };
    const bool told = std::any_of(rooms.begin(), rooms.end(),
                                  [&](const auto &r) { return r.second.map == map && has_model(r.second); });
    const auto fits_model = [&](const Room &room) { return room.map == map && (!told || has_model(room)); };
    // of those a cutscene's stage's own first (kh2_placements.cpp stage_member: the collision member the event stands
    // on), then the room the game took up last: rooms may share a model too (Olympus Coliseum's 0 and 5)
    const int stage = khdays_kh2_cutscene() != 0 ? khdays_kh2_stage_member() : -1;
    if (stage >= 0) {
        const std::string suffix = " #" + std::to_string(stage);
        for (const auto &[name, room] : rooms)
            if (fits_model(room) && name.size() > suffix.size() &&
                name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
                return room.frame;
    }
    for (auto h = held.rbegin(); h != held.rend(); ++h)
        if (h->room != nullptr && fits_model(*h->room))
            return h->room->frame;
    for (const auto &[name, room] : rooms)
        if (fits_model(room))
            return room.frame;
    return std::nullopt;
}

std::shared_ptr<const days::RoomMove> held_move(std::uint32_t world)
{
    if (world == 0 || !khdays_game_ram(world + 4))
        return nullptr;
    const KhdaysRef models = rd32(world + 4);
    if (models == 0 || !khdays_game_ram(models))
        return nullptr;
    const KhdaysRef model = rd32(models);
    if (model == 0 || !khdays_game_ram(model))
        return nullptr;
    std::lock_guard<std::mutex> hold(lock);
    if (rooms.empty())
        return nullptr;
    const Held *h = find_held(model);
    return h->room == nullptr || h->room->move == nullptr || !h->room->move->grounded() ? nullptr : h->room->move;
}

// The models of each room by its collision's member, from the world's room table (its archive's member 0, u8 count, the
// records' offsets from +4; a record: +2 its objects' count, +3 its collision's member, their offsets from +0x20; an
// object: +1 its model's member), as map_frame looks for them in a model's name
static std::map<std::size_t, std::vector<std::string>> room_models(const std::string &code,
                                                                   const std::vector<unsigned char> &table)
{
    std::map<std::size_t, std::vector<std::string>> out;
    const auto word = [&](std::size_t at) {
        return at + 4 <= table.size() ? table[at] | (table[at + 1] << 8) | (table[at + 2] << 16) |
                                            (static_cast<std::size_t>(table[at + 3]) << 24)
                                      : table.size();
    };
    for (std::size_t r = 0; !table.empty() && r < table[0]; ++r) {
        const std::size_t at = word(4 + 4 * r);
        if (at + 0x20 > table.size())
            break;
        for (std::size_t k = 0; k < table[at + 2]; ++k)
            if (const std::size_t object = at + word(at + 0x20 + 4 * k); object + 2 <= table.size())
                out[table[at + 3]].push_back("/wd_" + code + "#" + std::to_string(table[object + 1]) + "/");
    }
    return out;
}

std::map<std::size_t, std::vector<unsigned char>>
replacements(const std::string &code, std::size_t members,
             const std::function<std::vector<unsigned char>(std::size_t)> &unpacked, std::vector<FileRead> *read)
{
    std::map<std::size_t, std::vector<unsigned char>> out;
    const auto models = room_models(code, unpacked(0));
    const auto make = [&](std::size_t m) {
        Settings s;
        std::string path;
        const std::string relative = "graphics/mi/wd/wd_" + code + "#" + std::to_string(m) + "/collision.kh2map.txt";
        try {
            if (!read_settings(relative, s, path))
                return;
            if (s.map.empty()) {
                khdays_log("kh2 collision: %s names no map; write `map kh2map/<name>.map`; the game's collision kept",
                           path.c_str());
                return;
            }
            std::string map_path;
            const auto data = read_mod_file(s.map, map_path);
            if (data.empty()) {
                khdays_log("kh2 collision: %s (from %s) not found in the mods: run the HD tool; the game's collision "
                           "kept",
                           s.map.c_str(), path.c_str());
                return;
            }
            days::RoomCollision original, made;
            std::string why, report;
            if (!days::parse_collision(unpacked(m), &original, &why))
                throw std::runtime_error("the game's collision #" + std::to_string(m) + " cannot be read: " + why);
            days::CollisionRules rules;
            std::set<std::pair<int, std::size_t>> through;
            keep_faces(original, s.keeps, rules, &through);
            std::shared_ptr<days::RoomMove> move;
            days::CollisionSource source;
            if (!s.map_framed)
                khdays_log("kh2 collision: %s has no `map_frame`; the map stands at the room's origin (write "
                           "`map_frame <scale x y z> <yaw> <pitch> <roll> <x> <y> <z>`, docs/KH2_MAP_ROOMS.md)",
                           path.c_str());
            const days::MapFrame frame = s.frame;
            // the map put in the room by its frame (its `name`d exit walls with it): the room's places where Days
            // has them on its floor plan, each at its height over the room's ground over the map's ground under it
            // (a map's levels need not stand at Days's: tt07's upper level 0.56 under Days's, its lower 0.6 over)
            source = source_of(data, s, rules, report);
            for (auto &t : source.triangles)
                for (auto &c : t) {
                    const auto p = frame.apply({c[0], c[1], c[2]});
                    c = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
                }
            move = std::make_shared<days::RoomMove>();
            days::GroundTriangles grounds = map_grounds(source);
            for (const auto &t : kept_grounds(original, rules))
                grounds.push_back(t);
            move->set_grounds(room_grounds(original), std::move(grounds));
            // (a `place` is about the map -- a gate's thorns with its wall there -- so framed as the map is)
            std::vector<days::Placed> placed = s.places;
            for (days::Placed &p : placed)
                p.map = frame.apply(p.map);
            move->set_places(placed);
            days::transform_collision(&original, *move);
            days::CollisionReport built;
            if (!days::build_collision(source, original, rules, &made, &built, &why))
                throw std::runtime_error(why);
            mark_leaning(made, built);
            std::vector<unsigned char> blob = days::write_collision(made);
            const std::size_t bytes = blob.size();
            {
                const std::string name = "wd_" + code + " #" + std::to_string(m);
                std::array<std::set<Corners>, 3> passed;
                for (const auto &[l, i] : through) {
                    const days::RoomFace &f = original.faces[static_cast<std::size_t>(l)][i];
                    Corners v = f.v;
                    if (const auto by = rules.keep_shifts.find({l, i}); by != rules.keep_shifts.end())
                        for (std::size_t c = 0; c < f.corners && c < v.size(); ++c)
                            for (std::size_t a = 0; a < 3; ++a)
                                v[c][a] += by->second[a];
                    passed[static_cast<std::size_t>(l)].insert(v);
                }
                Room room = make_room(name, blob, built, source, made, passed);
                room.move = move;
                room.map = s.map;
                room.frame = frame;
                if (const auto of = models.find(m); of != models.end())
                    room.models = of->second;
                std::lock_guard<std::mutex> hold(lock);
                held.clear(); // (its Room's address may move)
                rooms[name] = std::move(room);
                if (move->grounded())
                    made_fits[code][m] = move;
                out[m] = std::move(blob);
            }
            khdays_log("kh2 collision: wd_%s #%zu made from %s (%s): %zu grounds, %zu walls, %zu ceilings, %zu "
                       "bytes",
                       code.c_str(), m, s.map.c_str(), report.c_str(), built.faces[0], built.faces[1], built.faces[2],
                       bytes);
            for (const days::RoomWarning &w : built.warnings)
                khdays_log("kh2 collision: wd_%s #%zu: %s", code.c_str(), m, days::warning_text(w).c_str());
        } catch (const std::exception &e) {
            khdays_log("kh2 collision: wd_%s #%zu not made from %s (%s); the game's collision kept", code.c_str(), m,
                       s.map.c_str(), e.what());
        }
    };
    // (each room's from its own files alone: several at once, half the machine's threads at most)
    std::atomic<std::size_t> next{1};
    const auto work = [&] {
        std::vector<FileRead> mine;
        noted = read != nullptr ? &mine : nullptr;
        for (std::size_t m = next++; m < members; m = next++)
            make(m);
        noted = nullptr;
        if (read != nullptr) {
            std::lock_guard<std::mutex> hold(lock);
            read->insert(read->end(), mine.begin(), mine.end());
        }
    };
    std::vector<std::thread> others;
    const unsigned count = std::clamp(std::thread::hardware_concurrency() / 2U, 1U, 8U);
    for (unsigned k = 1; k < count && k + 1 < members; ++k)
        others.emplace_back(work);
    work();
    for (std::thread &t : others)
        t.join();
    return out;
}

} // namespace khdays::kh2_collision

namespace kc = khdays::kh2_collision;

namespace {
// The game's faces that are on but for the camera's casts (`camera_passes`): off in its scope alone, so the game, which
// turns such a face on and off by the same flag, always finds it as it left it. Their flags' references.
thread_local std::vector<KhdaysRef> passed;

void restore_passed()
{
    for (const KhdaysRef flags : passed)
        wr16(flags, rd16(flags) & ~unsigned{kc::kFaceOff});
    passed.clear();
}

void let_camera_pass(const kc::Held &h, KhdaysRef model)
{
    if (!passed.empty())
        return;
    for (std::size_t l = 0; l < 3; ++l) {
        const KhdaysRef list = checked_rd32(model + kc::kListAt[l]);
        const auto &keys = h.room->keys[l];
        for (std::size_t i = 0; i < keys.size(); ++i) {
            const KhdaysRef flags = list + static_cast<unsigned>(i) * kc::kFaceSize[l] + kc::kFaceFlags;
            if ((keys[i] & kc::kCameraPasses) == 0 || !khdays_game_ram(flags) || (rd16(flags) & kc::kFaceOff) != 0)
                continue;
            wr16(flags, rd16(flags) | kc::kFaceOff);
            passed.push_back(flags);
        }
    }
}
} // namespace

extern "C" int khdays_kh2_collision_scope(int who)
{
    const int was = kc::caster;
    if (was != KHDAYS_KH2_CAST_GLOB || who != KHDAYS_KH2_CAST_ENEMY)
        kc::caster = who;
    return was;
}

extern "C" void khdays_kh2_collision_scope_end(int previous)
{
    restore_passed();
    kc::caster = previous;
}

extern "C" void khdays_kh2_collision_model_ref(KhdaysRef model)
{
    if (model == 0 || !khdays_game_ram(model))
        return;
    const int who = kc::caster;
    std::lock_guard<std::mutex> hold(kc::lock);
    if (kc::rooms.empty())
        return;
    kc::Held *h = kc::find_held(model);
    if (h->room == nullptr)
        return;
    if (who != KHDAYS_KH2_CAST_CAMERA)
        restore_passed();
    else if (h->room->camera_passes)
        let_camera_pass(*h, model);
    if (h->applied == who && h->off_list < 0)
        return;
    // (the faces still as they were left: only those that stop one of the two casters are turned)
    bool left = false;
    if (h->applied >= 0 && h->off_list >= 0) {
        const KhdaysRef off =
            checked_rd32(model + kc::kListAt[static_cast<std::size_t>(h->off_list)]) +
            static_cast<unsigned>(h->off_index) * kc::kFaceSize[static_cast<std::size_t>(h->off_list)] + kc::kFaceFlags;
        left = (checked_rd16(off) & kc::kFaceOff) != 0;
        if (left && h->applied == who)
            return;
    }
    const unsigned bit = 1U << who, before = left ? 1U << h->applied : 0U;
    h->off_list = h->off_index = -1;
    for (std::size_t l = 0; l < 3; ++l) {
        const KhdaysRef list = checked_rd32(model + kc::kListAt[l]);
        const auto &whom = h->room->stops[l];
        for (std::size_t i = 0; i < whom.size(); ++i) {
            if (whom[i] == 0xffU)
                continue;
            const bool on = (whom[i] & bit) != 0;
            if (left && on == ((whom[i] & before) != 0)) {
                if (!on && h->off_list < 0)
                    h->off_list = static_cast<int>(l), h->off_index = static_cast<int>(i);
                continue;
            }
            const KhdaysRef flags = list + static_cast<unsigned>(i) * kc::kFaceSize[l] + kc::kFaceFlags;
            if (!khdays_game_ram(flags))
                break;
            const unsigned was = rd16(flags);
            const unsigned now = on ? (was & ~unsigned{kc::kFaceOff}) : (was | kc::kFaceOff);
            if (now != was)
                wr16(flags, now);
            if ((now & kc::kFaceOff) != 0 && h->off_list < 0) {
                h->off_list = static_cast<int>(l);
                h->off_index = static_cast<int>(i);
            }
        }
    }
    h->applied = who;
}

extern "C" void khdays_kh2_leaning_wall(int normal_y, int start_y, int end_y, int *start, int *end)
{
    const auto along = [&](int y) { return static_cast<int>((static_cast<std::int64_t>(normal_y) * y + 0x800) >> 12); };
    *start += along(start_y);
    *end += along(end_y);
}

extern "C" int khdays_kh2_collision_face_stops(KhdaysRef model, KhdaysRef face, int who)
{
    if (model == 0 || !khdays_game_ram(model))
        return -1;
    std::lock_guard<std::mutex> hold(kc::lock);
    if (kc::rooms.empty())
        return -1;
    const kc::Held *h = kc::find_held(model);
    if (h->room == nullptr)
        return -1;
    for (std::size_t l = 0; l < 3; ++l) {
        const KhdaysRef list = checked_rd32(model + kc::kListAt[l]);
        const auto &keys = h->room->keys[l];
        if (face < list || face >= list + static_cast<unsigned>(keys.size()) * kc::kFaceSize[l])
            continue;
        const std::uint16_t key = keys[(face - list) / kc::kFaceSize[l]];
        if (who == KHDAYS_KH2_CAST_CLOTH)
            return l == 0 && kc::floor_kind(key) && kc::body_stops(key, KHDAYS_KH2_CAST_PLAYER) ? 1 : 0;
        return (key & kc::kAlways) != 0 ? -1 : kc::stops(key, who) ? 1 : 0;
    }
    return -1;
}

// Whether the game has this face of its own turned off now (a gate open, a col_wall not up)
static bool turned_off(const kc::BodyFace &f)
{
    return f.ref != 0 && khdays_game_ram(f.ref + kc::kFaceFlags + 2) &&
           (rd16(f.ref + kc::kFaceFlags) & kc::kFaceOff) != 0;
}

bool kc::game_ground(std::uint32_t model, std::uint32_t face)
{
    if (model == 0 || face == 0 || !khdays_game_ram(model))
        return false;
    std::lock_guard<std::mutex> hold(kc::lock);
    if (kc::rooms.empty())
        return false;
    const kc::Held *h = kc::find_held(model);
    if (h->room == nullptr)
        return false;
    const KhdaysRef list = checked_rd32(model + kc::kListAt[0]);
    const auto &keys = h->room->keys[0];
    if (face < list || face >= list + static_cast<unsigned>(keys.size()) * kc::kFaceSize[0])
        return false;
    return (keys[(face - list) / kc::kFaceSize[0]] & kc::kAlways) != 0;
}

extern "C" int khdays_kh2_collision_camera_line(KhdaysRef world, const int from[3], const double motion[3],
                                                double *fraction, double normal[3], int *ceiling)
{
    const std::shared_ptr<const kc::BodyRoom> room = kc::body_room(world);
    if (room == nullptr)
        return -1;
    double p[3], m[3];
    for (int k = 0; k < 3; ++k) {
        p[k] = from[k] / 4096.0 + room->offset[k];
        m[k] = motion[k] / 4096.0;
    }
    const auto hit = kc::camera_line(*room, p, m, turned_off);
    if (!hit)
        return 0;
    *fraction = hit->fraction;
    std::copy(hit->face->n, hit->face->n + 3, normal);
    *ceiling = hit->face->list == 2 ? 1 : 0;
    return 1;
}

extern "C" int khdays_kh2_collision_camera_keep(KhdaysRef world, int eye[3])
{
    const std::shared_ptr<const kc::BodyRoom> room = kc::body_room(world);
    if (room == nullptr)
        return 0;
    double p[3];
    for (int k = 0; k < 3; ++k)
        p[k] = eye[k] / 4096.0 + room->offset[k];
    if (!kc::camera_keep(*room, p, turned_off))
        return 0;
    for (int k = 0; k < 3; ++k)
        eye[k] = static_cast<int>(std::lround((p[k] - room->offset[k]) * 4096.0));
    return 1;
}

extern "C" void khdays_kh2_collision_cast_ref(KhdaysRef world)
{
    if (world == 0 || !khdays_game_ram(world + 4))
        return;
    const KhdaysRef models = rd32(world + 4);
    if (models != 0 && khdays_game_ram(models))
        khdays_kh2_collision_model_ref(rd32(models));
}

extern "C" void khdays_kh2_collision_cast(void *world)
{
    if (world != nullptr)
        khdays_kh2_collision_cast_ref(KHDAYS_REF(world));
}

extern "C" void khdays_kh2_collision_model(void *model)
{
    if (model != nullptr)
        khdays_kh2_collision_model_ref(KHDAYS_REF(model));
}
