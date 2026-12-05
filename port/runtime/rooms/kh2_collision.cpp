// A room's collision made from a KINGDOM HEARTS II map's own (kh2_collision.h, docs/KH2_MAPS.md "The collision").
#include "kh2_collision.h"
#include "kh2_collision_cast.h"
#include "kh2_map_parts.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>

#include "khdays/assets/days_collision_build.h"
#include "khdays/assets/kh2_map.h"
#include "khdays/assets/kh2_room.h"

extern "C" {
#include "../core/game_memory.h"
#include "../core/rom.h" // khdays_mods_find
#include "../core/session_log.h"
}

namespace khdays::kh2_collision {
namespace {

namespace kh2 = khdays::assets::kh2;
namespace days = khdays::assets::days;

constexpr float kDaysPerKh2 = 0.01F; // as the map is drawn (kh2_map.cpp)
// A face's key: who it stops, KH2's bits (kh2::kStopsPlayer ...), or CH_'s, the camera's; or the game's alone (a gate's,
// a wall's that opens: on and off as Days turns it)
constexpr std::uint16_t kStops = 0xF0, kCamera = 0x100, kAlways = 0x200;
// Such a face of the game's the camera passes (`name ... camera_passes`)
constexpr std::uint16_t kCameraPasses = 0x400;
// KH2's own, kept for the body's pass (kh2_body.cpp): a face of kind WALL (its attribute's low four bits 2); one the
// body's pass skips (attribute bit 0x100000, `nohit_floor`: dk::OctCollFile::collideWithWorld); one of kind FLOOR (1)
constexpr std::uint16_t kWallKind = 0x800, kNoBody = 0x1000, kFloorKind = 0x2000;
// A ground of the game's kept naming nothing (`keep grounds`: Olympus Coliseum's platforms): also a floor of the body's
// pass, which alone lands a mover (Days's floor pass after it is kept for objects only, kh2_body.cpp)
constexpr std::uint16_t kKeptGround = 0x4000;

std::filesystem::path u8(const std::string &path)
{
    return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

std::vector<unsigned char> read_mod_file(const std::string &relative, std::string &path_out)
{
    char path[512];
    if (!khdays_mods_find(relative.c_str(), path, static_cast<int>(sizeof(path))))
        return {};
    path_out = path;
    std::ifstream in(u8(path), std::ios::binary);
    return {(std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()};
}

// The settings: `map <file>`, `groups <mask>` (hexadecimal: the groups whose faces are kept, all when not said),
// `wall <group> <name>` (that group's faces kept whatever `groups` says, named so: a Days gate's wall, col_wall<key>,
// which the game turns on and off with its gate), `keep <name> <x0> <z0> <x1> <z1>` (the game's faces naming it whose
// corners lie in that box, the room's own units, kept beside the map's: what the map lacks; `keep walls`, `grounds`
// or `ceilings` those naming nothing; `shift <x> <y> <z>` after it moves them on the map), `pin <x> <z> <map x>
// <map z>` (a point of the room's floor plan and where it is on the map, both the room's units: what `fit` misses),
// `place <x> <y> <z> <map x> <map y> <map z>` (a place read exactly at that point of the room put there on the map),
// `grow <x> <y> <z> <factor>` (a place read exactly there: its lengths times the factor, not the move's own scale),
// `drop <x0> <z0> <x1> <z1> [<y0> <y1>]` (the map's faces wholly in that box of the map, the room's units, between
// the heights when said, left out, the camera's too: a wall the map puts across a way the room keeps open;
// `bodies` at the end: not what stops attacks alone), `name
// <name> <x0> <z0> <x1> <z1>` (the map's faces wholly in that box named so and stopping everyone, as a `wall`
// group's: the map's own wall at its exit made the room's gate; `camera_passes`: not the camera, which the map's
// own, behind it, stops), `solid <x0> <y0> <z0> <x1> <y1> <z1>` (the map's
// faces wholly in that box stopping everyone, those facing up of kind FLOOR: a floor KH2's player never stands on,
// of kind WALL there; the camera's too), `move_group <group> <from x y z> <to x y z> <turn>` (that group's faces
// moved: days::GroupMove, as the map's settings draw it),
// `move_part <x0> <y0> <z0> <x1> <y1> <z1> <by x y z>` (its walls wholly in that box moved: a tree's, where the map's
// settings move its drawing), `fence <y0> <y1> <x> <z> <x> <z> ...` (invisible walls along that line of the map, which
// stop bodies and the camera as KH2's own do: in the place of those of a part moved, `drop ... bodies`),
// `hole <x|z> <x0> <y0> <z0> <x1> <y1> <z1> [<name>]` (an opening through the map's walls, as the map's settings cut
// it, its sides walls; named, what was in it kept as that gate's wall, as `name` keeps one),
// `map_frame <sx> <sy> <sz> <yaw> <pitch> <roll> <x> <y> <z>` (the map's place in the room while the maps are not
// scaled: days::MapFrame; else the cutscene frame undone)
struct Keep final {
    std::string name;
    double x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    std::array<double, 3> shift{}; // `shift <x> <y> <z>`: on the map after the move (the room's units)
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
    bool camera_passes = false; // (CH_'s own wall behind it stops the camera, as in KH2)
};
// A box with heights: `solid`'s (faces made to stop everyone, those facing up, `rests`, landed on), `drop`'s (every
// height when it says none)
struct TallBox final {
    Box plan;
    double y0 = -1e9, y1 = 1e9;
    bool bodies = false; // `drop`'s: the faces that stop a body, and CH_'s, alone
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

bool dropped(const std::vector<TallBox> &drops, const kh2::CollisionFace &f, bool for_camera)
{
    const bool body = for_camera || (f.surface & (kStops & ~kh2::kStopsAttack)) != 0;
    return std::any_of(drops.begin(), drops.end(), [&](const TallBox &d) { return (body || !d.bodies) && d.holds(f); });
}

// `move_part`: how far the map's walls wholly in a box move with a part its drawing moves (a tree)
struct Moved final {
    TallBox box;
    std::array<double, 3> by{};
};
// `fence`: a line of invisible walls on the map
struct Fence final {
    double y0 = 0, y1 = 0;
    std::vector<std::array<double, 2>> line;
    std::vector<kh2::CollisionFace> faces(std::uint8_t group) const
    {
        std::vector<kh2::CollisionFace> out;
        for (std::size_t k = 0; k + 1 < line.size(); ++k) {
            const auto at = [&](std::size_t n, double y) {
                return std::array<float, 3>{static_cast<float>(line[n][0] / kDaysPerKh2),
                                            static_cast<float>(y / kDaysPerKh2),
                                            static_cast<float>(line[n][1] / kDaysPerKh2)};
            };
            kh2::CollisionFace f;
            f.surface = (kStops & ~kh2::kStopsAttack) | kh2::kSurfaceWall;
            f.group = group;
            f.corners = {at(k, y0), at(k + 1, y0), at(k + 1, y1)};
            out.push_back(f);
            f.corners = {at(k, y0), at(k + 1, y1), at(k, y1)};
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
    std::map<int, std::string> walls;
    std::vector<Keep> keeps;
    days::Similarity fit; // `fit`: the game's room onto the map (its exits, markers; docs/KH2_MAP_ROOMS.md)
    std::vector<days::Pin> pins;
    std::vector<days::Placed> places;
    std::vector<days::Grown> growths;
    std::vector<TallBox> drops;
    std::vector<NamedBox> named;
    std::vector<TallBox> solids;
    std::vector<Opening> holes;
    std::vector<Moved> parts;  // `move_part`
    std::vector<Fence> fences; // `fence`
    // `cutscene_frame`: the frame the map is drawn by (undone) while a cutscene keeps the room's own places; the fit's
    // when not given (docs/KH2_MAP_ROOMS.md, "Cutscenes")
    bool cutscene_framed = false;
    days::Similarity cutscene;
    std::vector<days::GroupMove> moves;      // `move_group`: a group's faces moved (as the map's settings draw it)
    std::vector<days::MapStretch> stretches; // `stretch`: the map drawn out along x (as the map's settings draw it)
    std::vector<days::StretchWhole> wholes;  // `stretch_whole <box>`: parts of it moved whole
    std::vector<days::MapWarp> warps;        // `stretch_warp`: places remapped after the stretches
    // `map_frame`: the map's place in the room while the maps are not scaled (else the cutscene frame undone)
    bool map_framed = false;
    days::MapFrame frame;
};

// The map's place in the room while the maps are not scaled: `map_frame`, else `cutscene_frame` undone, else `fit`'s
days::MapFrame frame_of(const Settings &s)
{
    if (s.map_framed)
        return s.frame;
    return days::MapFrame::undoing(s.cutscene_framed ? s.cutscene : s.fit);
}

// The game's faces each `keep` asks for (before the fit moves them: the box is in the room's own units); `keep walls`
// its walls naming nothing (a wall the map opens: room 11's under Days's shutters), `keep grounds` and `keep ceilings`
// its grounds and ceilings so. A shifted line's faces are shifted, and its name's own copy (a gate's) not kept.
void keep_faces(const days::RoomCollision &c, const std::vector<Keep> &keeps, days::CollisionRules &rules)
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
                bool names = false;
                for (std::size_t p = 0; p < 4; ++p)
                    names = names || (days::slot_names(l, p) && f.slots[p] < c.named.size() &&
                                      (plain || c.named[f.slots[p]].text() == k.name));
                if (plain)
                    names = !names;
                bool inside = names && f.corners > 0;
                for (std::size_t j = 0; inside && j < f.corners && j < 4; ++j)
                    inside = f.v[j][0] >= x0 && f.v[j][0] <= x1 && f.v[j][2] >= z0 && f.v[j][2] <= z1;
                if (!inside)
                    continue;
                out.insert({l, i});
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
    std::istringstream lines(std::string(bytes.begin(), bytes.end()));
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
        } else if (word == "groups" && (words >> value)) {
            out.groups = std::strtoull(value.c_str(), &end, 16);
            if (end == value.c_str() || *end != '\0') {
                khdays_log("kh2 collision: %s line %d: write `groups <mask>` in hexadecimal; all kept", path.c_str(),
                           number);
                out.groups = ~0ULL;
            }
        } else if (word == "fit") {
            double scale = 0, turn = 0, x = 0, y = 0, z = 0;
            if (words >> scale >> turn >> x >> y >> z && scale > 0.0) {
                out.fit.scale = scale;
                out.fit.turn = turn * 3.14159265358979323846 / 180.0;
                out.fit.shift = {x, y, z};
            } else {
                khdays_log("kh2 collision: %s line %d: write `fit <scale> <turn degrees> <x> <y> <z>`; not moved",
                           path.c_str(), number);
            }
        } else if (word == "cutscene_frame") {
            double scale = 0, turn = 0, x = 0, y = 0, z = 0;
            if (words >> scale >> turn >> x >> y >> z && scale > 0.0) {
                out.cutscene.scale = scale;
                out.cutscene.turn = turn * 3.14159265358979323846 / 180.0;
                out.cutscene.shift = {x, y, z};
                out.cutscene_framed = true;
            } else {
                khdays_log("kh2 collision: %s line %d: write `cutscene_frame <scale> <turn degrees> <x> <y> <z>`; the "
                           "fit's used in cutscenes",
                           path.c_str(), number);
            }
        } else if (word == "wall" && (words >> value >> name)) {
            const long g = std::strtol(value.c_str(), &end, 10);
            if (end != value.c_str() && *end == '\0' && g >= 0 && g < 256)
                out.walls[static_cast<int>(g)] = name;
            else
                khdays_log("kh2 collision: %s line %d: write `wall <group> <name>`, a group from 0 to 255",
                           path.c_str(), number);
        } else if (word == "pin") {
            days::Pin pin;
            if (words >> pin.x >> pin.z >> pin.map_x >> pin.map_z)
                out.pins.push_back(pin);
            else
                khdays_log("kh2 collision: %s line %d: write `pin <x> <z> <map x> <map z>` (the room's units); left "
                           "out",
                           path.c_str(), number);
        } else if (word == "place") {
            days::Placed h;
            if (words >> h.at[0] >> h.at[1] >> h.at[2] >> h.map[0] >> h.map[1] >> h.map[2])
                out.places.push_back(h);
            else
                khdays_log("kh2 collision: %s line %d: write `place <x> <y> <z> <map x> <map y> <map z>` (the "
                           "room's units); left out",
                           path.c_str(), number);
        } else if (word == "grow") {
            days::Grown g;
            if (words >> g.at[0] >> g.at[1] >> g.at[2] >> g.factor)
                out.growths.push_back(g);
            else
                khdays_log("kh2 collision: %s line %d: write `grow <x> <y> <z> <factor>` (the room's units); its "
                           "lengths left to the move's scale",
                           path.c_str(), number);
        } else if (word == "drop") {
            TallBox d;
            bool good = static_cast<bool>(words >> d.plan.x0 >> d.plan.z0 >> d.plan.x1 >> d.plan.z1);
            std::string next;
            if (good && words >> next && next != "bodies") {
                std::istringstream y(next);
                good = y >> d.y0 && words >> d.y1;
                next.clear();
                words >> next;
            }
            d.bodies = next == "bodies";
            good = good && (next.empty() || d.bodies);
            if (good)
                out.drops.push_back(d);
            else
                khdays_log(
                    "kh2 collision: %s line %d: write `drop <x0> <z0> <x1> <z1> [<y0> <y1>] [bodies]` (the map's, the "
                    "room's units); nothing left out",
                    path.c_str(), number);
        } else if (word == "name") {
            NamedBox n;
            bool good(words >> n.name >> n.box.x0 >> n.box.z0 >> n.box.x1 >> n.box.z1);
            if (std::string passes; good && words >> passes)
                good = n.camera_passes = passes == "camera_passes";
            if (good)
                out.named.push_back(n);
            else
                khdays_log("kh2 collision: %s line %d: write `name <name> <x0> <z0> <x1> <z1> [camera_passes]` (the "
                           "map's, the room's units); nothing named",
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
            if (words >> m.box.plan.x0 >> m.box.y0 >> m.box.plan.z0 >> m.box.plan.x1 >> m.box.y1 >> m.box.plan.z1 >>
                m.by[0] >> m.by[1] >> m.by[2])
                out.parts.push_back(m);
            else
                khdays_log("kh2 collision: %s line %d: write `move_part <x0> <y0> <z0> <x1> <y1> <z1> <by x y z>` (the "
                           "map's, the room's units); its walls not moved",
                           path.c_str(), number);
        } else if (word == "fence") {
            Fence fence;
            words >> fence.y0 >> fence.y1;
            for (std::array<double, 2> p{}; words >> p[0] >> p[1];)
                fence.line.push_back(p);
            if (fence.line.size() > 1 && fence.y1 > fence.y0)
                out.fences.push_back(fence);
            else
                khdays_log("kh2 collision: %s line %d: write `fence <y0> <y1> <x> <z> <x> <z> ...` (the map's, the "
                           "room's units; two points or more); no wall put there",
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
        } else if (word == "keep") {
            Keep k;
            std::string option;
            if (words >> k.name >> k.x0 >> k.z0 >> k.x1 >> k.z1 &&
                (!(words >> option) || (option == "shift" && words >> k.shift[0] >> k.shift[1] >> k.shift[2])))
                out.keeps.push_back(k);
            else
                khdays_log("kh2 collision: %s line %d: write `keep <name> <x0> <z0> <x1> <z1> [shift <x> <y> <z>]` "
                           "(the room's units); none kept",
                           path.c_str(), number);
        } else if (word == "map_frame") {
            std::string rest;
            std::getline(words, rest);
            if (days::parse_map_frame(rest, &out.frame))
                out.map_framed = true;
            else
                khdays_log("kh2 collision: %s line %d: write `map_frame <scale x y z> <yaw> <pitch> <roll> <x> <y> "
                           "<z>` (scales above 0, degrees, the room's units); the cutscene frame used",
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
                    "kh2 collision: %s line %d: write `stretch [x|y|z] <at> <by> [over <length>] [drawn]` (the room's "
                    "units, as the map's settings; `by` not 0); not stretched",
                    path.c_str(), number);
        } else if (word == "stretch_scale" || word == "stretch_warp" || word == "stretch_rise") {
            std::string rest;
            std::getline(words, rest);
            days::MapStretch m;
            days::MapWarp w;
            if (word == "stretch_scale" && days::parse_map_scale(rest, &m))
                out.stretches.push_back(m);
            else if ((word == "stretch_warp" && days::parse_map_warp(rest, &w)) ||
                     (word == "stretch_rise" && days::parse_map_rise(rest, &w)))
                out.warps.push_back(w);
            else
                khdays_log("kh2 collision: %s line %d: write `stretch_scale <x|z> <factor> <about>`, `stretch_warp "
                           "<axis> <across> <lo> <hi> <falloff> <from> <to> ...` or `stretch_rise <axis> <across> <lo> "
                           "<hi> <falloff> <at> <up> ...` (as the map's settings); left out",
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
            khdays_log("kh2 collision: %s line %d: `%s` not known; write `map <file>`, `groups <mask>`, "
                       "`wall <group> <name>`, `keep <name> <x0> <z0> <x1> <z1>`, `fit <scale> <turn> <x> <y> <z>`, "
                       "`pin <x> <z> <map x> <map z>`, `place <x> <y> <z> <map x> <map y> <map z>`, "
                       "`grow <x> <y> <z> <factor>`, `drop <x0> <z0> <x1> <z1> [<y0> <y1>] [bodies]`, "
                       "`name <name> <x0> <z0> <x1> <z1> [camera_passes]`, "
                       "`solid <x0> <y0> <z0> <x1> <y1> <z1>`, `hole <x|z> <x0> <y0> <z0> <x1> <y1> <z1> [<name>]`, "
                       "`move_group <group> <from x y z> <to x y z> <turn>`, `move_part <box> <by x y z>`, "
                       "`fence <y0> <y1> <x> <z> <x> <z> ...`, "
                       "`map_frame <scale x y z> <yaw> <pitch> "
                       "<roll> <x> <y> <z>` or `cutscene_frame <scale> <turn> <x> <y> <z>`",
                       path.c_str(), number, word.c_str());
        }
    }
    return true;
}

// The map's ID_ and CH_ as the triangles of a collision: each face of a group kept that stops someone
// (kh2::days_collision_material, chosen), in the room's units, its material its name, its key who it stops (KH2's
// bits, kCamera for CH_'s, kAlways for a wall that opens) and a floor's ground kind; a wall also from its back as the
// studio's import makes one (room_change.cpp collision_source: within 60 degrees of upright)
days::CollisionSource source_of(const std::vector<unsigned char> &data, const Settings &s, days::CollisionRules &rules,
                                std::string &report)
{
    const auto file = kh2::read_map(data.data(), data.size());
    if (!file.collision)
        throw std::runtime_error("the map has no collision (entry 0x06, ID_)");
    days::CollisionSource source;
    std::size_t left_out = 0, hidden = 0, cut = 0, named = 0, camera = 0, read = 0, moved = 0, solid = 0, opened = 0;
    // the places a ledge may be caught: the corners of KH2's dangle faces (dk::OctCollFile::getDanglePoint: mask
    // 0x400, any kind, their nearest edge); every other ground is `nocatch` for Days's climb (Ov022_FindClimbTarget)
    const auto id_faces = kh2::read_collision(data.data(), data.size(), file.entries[*file.collision].offset);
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
    const auto take = [&](const std::vector<kh2::CollisionFace> &faces, bool for_camera, bool fences = false) {
        read += faces.size();
        for (const kh2::CollisionFace &f : faces) {
            const auto wall_name = for_camera ? s.walls.end() : s.walls.find(f.group);
            std::string give = wall_name != s.walls.end() ? wall_name->second : std::string();
            bool camera_passes = false;
            for (const NamedBox &n : s.named)
                if (!for_camera && n.box.holds(f)) {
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
            bool rested = false; // a `solid` floor: the camera's too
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
            if (const auto part =
                    std::find_if(s.parts.begin(), s.parts.end(), [&](const Moved &m) { return m.box.holds(f); });
                !fences && part != s.parts.end() && !rests(f))
                for (auto &c : t)
                    for (std::size_t k = 0; k < 3; ++k)
                        c[k] += static_cast<float>(part->by[k]);
            bool whole = false;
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
                for (auto &c : face) {
                    const auto q = wp.apply({c[0], c[1], c[2]});
                    c = {static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2])};
                }
            };
            for (const days::MapWarp &wp : s.warps) {
                std::vector<days::MapWarp::Face> next;
                for (const auto &piece : pieces)
                    for (auto &part : wp.pieces(piece)) {
                        warp(wp, part);
                        next.push_back(part);
                    }
                pieces = std::move(next);
                warp(wp, t);
            }
            using Point = std::array<float, 3>;
            const auto add = [&](const std::array<Point, 3> &tri, std::uint32_t who, const std::string &name) {
                if (!name.empty()) {
                    rules.names_by_triangle[source.triangles.size()].push_back(name);
                    ++named;
                }
                source.triangles.push_back(tri);
                source.materials.push_back(material);
                source.passable.push_back(0);
                source.keys.push_back(who);
                source.ground_kinds.push_back(who == kCamera ? -1 : f.color);
                camera += who == kCamera ? 1U : 0U;
            };
            // a wall also from its back
            const auto add_sides = [&](const std::array<Point, 3> &tri, std::uint32_t who, const std::string &name) {
                add(tri, who, name);
                const Point &a = tri[0], &b = tri[1], &c = tri[2];
                const float e0[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                const float e1[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                const float n[3] = {e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2],
                                    e0[0] * e1[1] - e0[1] * e1[0]};
                const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (material.rfind("wall", 0) == 0 && length > 0.0F && std::fabs(n[1] / length) < 0.5F)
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
            for (const auto &piece : pieces) {
                add_sides(piece, key, give);
                // (CH_ has no floor where KH2's player never stands: the camera would sink through this one)
                if (rested && give.empty())
                    add(piece, kCamera, give);
            }
        }
    };
    take(id_faces, false);
    if (file.camera_collision)
        take(kh2::read_collision(data.data(), data.size(), file.entries[*file.camera_collision].offset), true);
    for (const Fence &fence : s.fences) {
        // (of a group kept, whichever)
        const auto faces = fence.faces(static_cast<std::uint8_t>(std::countr_zero(s.groups)));
        take(faces, false, true);
        take(faces, true, true);
    }
    report = std::to_string(read) + " faces: " + std::to_string(source.triangles.size()) + " triangles taken (" +
             std::to_string(camera) + " the camera's), " + std::to_string(left_out) + " left out by their flags, " +
             std::to_string(hidden) + " of groups not shown, " + std::to_string(cut) + " in `drop` boxes, " +
             std::to_string(named) + " named as walls that open, " + std::to_string(solid) +
             " made to stop everyone (`solid`), " + std::to_string(opened) + " cut open (`hole`), " +
             std::to_string(moved) + " moved with their group (`move_group`), " + std::to_string(caught) +
             " grounds a ledge may be caught on, " + std::to_string(uncaught) + " nocatch";
    return source;
}

// A room made: its counts and first corners as the game holds it (Room::matches), and each face's key
// What tells one room's collision from another's: its counts (grounds, walls, ceilings, named records: header +0x7c
// ...) and each list's first face's first corner
struct Print final {
    std::array<std::uint16_t, 4> counts{};
    std::array<std::array<std::int32_t, 3>, 3> first{};
    bool operator==(const Print &) const = default;
};

struct Room final {
    std::string name; // wd_<code> #<member>, for the log
    Print print;
    std::array<std::vector<std::uint16_t>, 3> keys;
    bool camera_passes = false;                 // a face of the game's among them the camera passes
    std::shared_ptr<const days::RoomMove> move; // its own frame onto the map's (settings `fit`, `pin`)
    std::string map;                            // its settings' `map` (kh2map/<name>.map)
    std::optional<days::Similarity> cutscene;   // its settings' `cutscene_frame`
    days::MapFrame frame;                       // the map's place in the room while not scaled (frame_of)
    bool framed = false;                        // made in that frame (the maps not scaled), the room's own places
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
std::map<std::string, Room> rooms; // by name
std::vector<Held> held;            // the rooms the game holds, by their blob
thread_local int caster = KHDAYS_KH2_CAST_ENEMY;

Room make_room(const std::string &name, const std::vector<unsigned char> &blob, const days::CollisionReport &built,
               const days::CollisionSource &source, const days::RoomCollision &made)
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
            if (l == 0 && triangles.empty() && i < made.faces[0].size()) {
                bool names = false;
                for (std::size_t p = 0; p < 4; ++p)
                    names = names || (days::slot_names(0, p) && made.faces[0][i].slots[p] < made.named.size());
                if (!names)
                    key = static_cast<std::uint16_t>(key | kKeptGround | kFloorKind);
            }
            r.keys[l].push_back(key);
            r.camera_passes = r.camera_passes || (key & kCameraPasses) != 0;
        }
    }
    return r;
}

// The room `model` is (a blob the game holds: one of ours, else none), found again when its print changes
Held *find_held(KhdaysRef model)
{
    const Print now = print_held(model);
    for (Held &h : held) {
        if (h.model == model && h.print == now)
            return &h;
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

bool stops(std::uint16_t key, int who)
{
    if ((key & kAlways) != 0)
        return who != KHDAYS_KH2_CAST_CAMERA || (key & kCameraPasses) == 0;
    switch (who) {
    case KHDAYS_KH2_CAST_PLAYER: return (key & kh2::kStopsPlayer) != 0;
    case KHDAYS_KH2_CAST_ATTACK: return (key & kh2::kStopsAttack) != 0;
    case KHDAYS_KH2_CAST_CAMERA: return (key & kCamera) != 0;
    case KHDAYS_KH2_CAST_GAME: return false;
    default: return (key & kh2::kStopsEnemy) != 0;
    }
}

} // namespace

namespace {
std::map<std::string, std::map<std::size_t, std::shared_ptr<const days::RoomMove>>> made_fits; // by world, member
// ... the maps framed: each room's heights alone put on its map's floor
std::map<std::string, std::map<std::size_t, std::shared_ptr<const days::RoomMove>>> made_framed_fits;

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
// what stands on one stays on it, not put on the map's ground under it. `fit` (none when framed: the room's frame)
days::GroundTriangles kept_grounds(const days::RoomCollision &c, const days::CollisionRules &rules,
                                   const days::Similarity *fit)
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
            return fit != nullptr ? fit->apply(p) : p;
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
    if (h->body != nullptr)
        return h->body;
    auto made = std::make_shared<BodyRoom>();
    made->model = model;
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
    return made;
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

bool floor_kind(std::uint16_t key)
{
    return (key & kFloorKind) != 0;
}

std::map<std::size_t, std::shared_ptr<const days::RoomMove>> fits(const std::string &code, bool framed)
{
    std::lock_guard<std::mutex> hold(lock);
    const auto &made = framed ? made_framed_fits : made_fits;
    const auto found = made.find(code);
    return found == made.end() ? std::map<std::size_t, std::shared_ptr<const days::RoomMove>>{} : found->second;
}

std::optional<days::Similarity> cutscene_frame(const std::string &map)
{
    std::lock_guard<std::mutex> hold(lock);
    for (const auto &[name, room] : rooms) {
        if (room.map != map)
            continue;
        if (room.cutscene)
            return room.cutscene;
        if (room.move != nullptr && !room.move->identity())
            return room.move->fit();
    }
    return std::nullopt;
}

std::optional<days::MapFrame> map_frame(const std::string &map)
{
    std::lock_guard<std::mutex> hold(lock);
    // the room the game took up last on it first: rooms sharing a map need not share its frame (Olympus Coliseum's room
    // 0 and its battle rooms, the same room model on he00 at two heights)
    for (auto h = held.rbegin(); h != held.rend(); ++h)
        if (h->room != nullptr && h->room->map == map)
            return h->room->frame;
    for (const auto &[name, room] : rooms)
        if (room.map == map)
            return room.frame;
    return std::nullopt;
}

std::shared_ptr<const days::RoomMove> map_move(const std::string &map)
{
    std::lock_guard<std::mutex> hold(lock);
    for (const auto &[name, room] : rooms)
        if (room.map == map && room.move != nullptr && !room.move->identity())
            return room.move;
    return nullptr;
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
    return h->room == nullptr || h->room->move == nullptr || (h->room->move->identity() && !h->room->move->grounded())
               ? nullptr
               : h->room->move;
}

std::map<std::size_t, std::vector<unsigned char>>
replacements(const std::string &code, std::size_t members,
             const std::function<std::vector<unsigned char>(std::size_t)> &unpacked, bool framed)
{
    std::map<std::size_t, std::vector<unsigned char>> out;
    for (std::size_t m = 1; m < members; ++m) {
        Settings s;
        std::string path;
        const std::string relative = "graphics/mi/wd/wd_" + code + "#" + std::to_string(m) + "/collision.kh2map.txt";
        if (!read_settings(relative, s, path))
            continue;
        if (s.map.empty()) {
            khdays_log("kh2 collision: %s names no map; write `map kh2map/<name>.map`; the game's collision kept",
                       path.c_str());
            continue;
        }
        std::string map_path;
        const auto data = read_mod_file(s.map, map_path);
        if (data.empty()) {
            khdays_log("kh2 collision: %s (from %s) not found in the mods: run the HD tool; the game's collision "
                       "kept",
                       s.map.c_str(), path.c_str());
            continue;
        }
        try {
            days::RoomCollision original, made;
            std::string why, report;
            if (!days::parse_collision(unpacked(m), &original, &why))
                throw std::runtime_error("the game's collision #" + std::to_string(m) + " cannot be read: " + why);
            days::CollisionRules rules;
            keep_faces(original, s.keeps, rules);
            std::shared_ptr<days::RoomMove> move;
            days::CollisionSource source;
            const days::MapFrame frame = frame_of(s);
            if (framed) {
                // the map put in the room by its frame (its `name`d exit walls with it): the room's places where Days
                // has them on its floor plan, each at its height over the room's ground over the map's ground under it
                // (a map's levels need not stand at Days's: tt07's upper level 0.56 under Days's, its lower 0.6 over)
                source = source_of(data, s, rules, report);
                for (auto &t : source.triangles)
                    for (auto &c : t) {
                        const auto p = frame.apply({c[0], c[1], c[2]});
                        c = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
                    }
                move = std::make_shared<days::RoomMove>(days::Similarity{}, std::vector<days::Pin>{});
                days::GroundTriangles grounds = map_grounds(source);
                for (const auto &t : kept_grounds(original, rules, nullptr))
                    grounds.push_back(t);
                move->set_grounds(room_grounds(original), std::move(grounds));
                // (a `place` is about the map -- a gate's thorns with its wall there -- so framed as the map is)
                std::vector<days::Placed> placed = s.places;
                for (days::Placed &p : placed)
                    p.map = frame.apply(p.map);
                move->set_places(placed);
                days::transform_collision(&original, *move);
            } else {
                // the game's exits, walls that open and markers where they stand on the map
                source = source_of(data, s, rules, report);
                move = std::make_shared<days::RoomMove>(s.fit, s.pins);
                days::GroundTriangles grounds = map_grounds(source);
                for (const auto &t : kept_grounds(original, rules, &s.fit))
                    grounds.push_back(t);
                move->set_grounds(room_grounds(original), std::move(grounds));
                move->set_places(s.places);
                move->set_growths(s.growths);
                days::transform_collision(&original, *move);
            }
            days::CollisionReport built;
            if (!days::build_collision(source, original, rules, &made, &built, &why))
                throw std::runtime_error(why);
            out[m] = days::write_collision(made);
            {
                const std::string name = "wd_" + code + " #" + std::to_string(m) + (framed ? " (framed)" : "");
                Room room = make_room(name, out[m], built, source, made);
                room.move = move;
                room.map = s.map;
                room.frame = frame;
                room.framed = framed;
                if (s.cutscene_framed)
                    room.cutscene = s.cutscene;
                std::lock_guard<std::mutex> hold(lock);
                held.clear(); // (its Room's address may move)
                rooms[name] = std::move(room);
                if (!move->identity() || move->grounded())
                    (framed ? made_framed_fits : made_fits)[code][m] = move;
            }
            khdays_log("kh2 collision: wd_%s #%zu made from %s (%s): %zu grounds, %zu walls, %zu ceilings, %zu "
                       "bytes",
                       code.c_str(), m, s.map.c_str(), report.c_str(), built.faces[0], built.faces[1], built.faces[2],
                       out[m].size());
            for (const days::RoomWarning &w : built.warnings)
                khdays_log("kh2 collision: wd_%s #%zu: %s", code.c_str(), m, days::warning_text(w).c_str());
        } catch (const std::exception &e) {
            khdays_log("kh2 collision: wd_%s #%zu not made from %s (%s); the game's collision kept", code.c_str(), m,
                       s.map.c_str(), e.what());
        }
    }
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
    if (h->applied == who) {
        if (h->off_list < 0)
            return;
        const KhdaysRef off =
            checked_rd32(model + kc::kListAt[static_cast<std::size_t>(h->off_list)]) +
            static_cast<unsigned>(h->off_index) * kc::kFaceSize[static_cast<std::size_t>(h->off_list)] + kc::kFaceFlags;
        if ((checked_rd16(off) & kc::kFaceOff) != 0)
            return;
    }
    h->off_list = h->off_index = -1;
    for (std::size_t l = 0; l < 3; ++l) {
        const KhdaysRef list = checked_rd32(model + kc::kListAt[l]);
        const auto &keys = h->room->keys[l];
        for (std::size_t i = 0; i < keys.size(); ++i) {
            if ((keys[i] & kc::kAlways) != 0)
                continue;
            const KhdaysRef flags = list + static_cast<unsigned>(i) * kc::kFaceSize[l] + kc::kFaceFlags;
            if (!khdays_game_ram(flags))
                break;
            const unsigned was = rd16(flags);
            const unsigned now = kc::stops(keys[i], who) ? (was & ~unsigned{kc::kFaceOff}) : (was | kc::kFaceOff);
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
