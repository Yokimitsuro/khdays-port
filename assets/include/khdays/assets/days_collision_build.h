// A Days room's collision quadtree: what the game's walk relies on, built from faces, and compared; and a
// room's collision made from a model (docs/FORMATS.md, "Mission worlds"; docs/STUDIO.md, "Rooms").
#pragma once

#include "khdays/assets/days_collision.h"
#include "khdays/assets/plan_grid.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace khdays::assets::days {

// Empty when `c`'s tree keeps every rule above, else the first broken.
std::string check_tree(const RoomCollision& c);

// A new tree over `c`'s faces (each list reordered by node): each face in the
// deepest node whose square holds it, a node split while it holds more than
// eight faces and is larger than `smallest`; the root and smallest size set in
// the header. Every face's flags keep their 0x4000 (skipped) bit. `order`,
// when given, receives per list each face's index before.
void build_tree(RoomCollision* c, std::int32_t centre_x, std::int32_t centre_z, std::int32_t size,
                std::int32_t smallest, std::array<std::vector<std::size_t>, 3>* order = nullptr);

// The deepest the game's walk goes: `CollCast_TestModel` keeps eight frames
// (`data_027e06e4`), one per level from the root's; a ninth would be written
// over the hit record after them.
constexpr int kTreeLevels = 8;

// Empty when, for a grid of boxes over the root square and for each list,
// the walk over `a` and over `b` finds the same faces (by their corners and
// bounds) and each finds every face whose bounds meet the box; else the first
// difference.
std::string compare_walks(const RoomCollision& a, const RoomCollision& b);

// The face's plane into `f->planes` as the game's data holds it: its normal
// from (v1 - v0) x (v2 - v0) normalised to 4096 = 1, its distance at v0
// (`RoomPoly_BuildPlanes`); the edges' planes zero, as on disk -- the game
// makes them when it loads the room (`Coll_ResolveModelBlobPointers`).
void compute_planes(int list, RoomFace* f);

// A collision model given as triangles in the game's units (1 = 4096 in
// 20.12), each turned so that (b - a) x (c - a) points to the side a
// character stands on (glTF's front, counter-clockwise), with its material.
struct CollisionSource {
    std::vector<std::array<std::array<float, 3>, 3>> triangles;
    std::vector<std::string> materials;  // one per triangle (may be empty)
    // one per triangle (may be empty: none): left out of the collision, nothing stands on it or
    // stops at it -- a translucent material's of the visible model (glows, glass, a fog layer)
    std::vector<char> passable;
    // one per triangle (may be empty: all 0): only triangles of one key are joined into a face, which keeps
    // it (CollisionReport::face_triangles) -- a KH2 face's who-it-stops flags (rooms/kh2_collision.cpp)
    std::vector<std::uint32_t> keys;
    // one per triangle (may be empty): a ground's kind (its slot 3, the game's material byte at +0x83: KH2's
    // GROUND_* numbering), -1 the nearest original ground's
    std::vector<int> ground_kinds;
};

struct CollisionRules {
    // a face whose unit normal's y is above this is a ground, below its
    // negative a ceiling, else a wall; 0x333 / 4096 (78.5 degrees from flat)
    // is where `Actor_ResolveMove` steps onto a surface
    float ground_limit = 0x333 / 4096.0f;
    // names (surface tags `nohit` ..., `gate%02d`, `col_wall%02d` ...) the
    // faces made of a material's triangles, or of one triangle, take
    std::map<std::string, std::vector<std::string>> names_by_material;
    std::map<std::size_t, std::vector<std::string>> names_by_triangle;
    // the original's gates and walls that open which no new face takes are
    // kept where the game had them (their faces copied), but these
    std::set<std::string> drop_original;
    // the original's faces (list 0 grounds, 1 walls, 2 ceilings; index) kept as the game has them beside the new ones:
    // what the new model lacks (an invisible fence of the room's own)
    std::set<std::pair<int, std::size_t>> keep_faces;
    // a kept face's shift (20.12) after the room's move: onto the new model's surface it would stand behind
    std::map<std::pair<int, std::size_t>, std::array<std::int32_t, 3>> keep_shifts;
    // placement markers moved: by name, x, y, z (20.12) and the facing word
    std::map<std::string, std::array<std::int32_t, 4>> markers;
};

// A map's group moved (`move_group <group> <from x y z> <to x y z> <turn degrees>` in its settings, the room's units):
// turned about y around `from` (x' = cos x + sin z, z' = -sin x + cos z), then put with `from` at `to`. Room 10's tt36 shutter, from its
// north arch to the south-east one, where Days's own stands (docs/KH2_MAPS.md).
struct GroupMove {
    int group = -1;
    std::array<double, 3> from{}, to{};
    double turn = 0.0;                                                   // radians
    std::array<double, 3> apply(const std::array<double, 3>& p) const;   // a point
    std::array<double, 3> turned(const std::array<double, 3>& v) const;  // a direction
};
// The words after `move_group` (group, from, to, turn in degrees); false when one is missing or the group is not 0-63.
bool parse_group_move(const std::string& words, GroupMove* out);

// A map stretched along x or z (`stretch [x|z] <at> <by>` in its settings, the room's units, x when not said): its
// corners past `at` on `by`'s side (west or north for a negative `by`) moved `by` along that axis, the faces across
// `at` drawn out between; several apply in order, each on the map as the ones before it left it. Beast's Castle's
// rooms 2 and 3: bb08's west hall made as wide as Days's (docs/KH2_MAPS.md).
struct MapStretch {
    int axis = 0;  // 0 x, 1 y (a line alone: a room built taller; not `stretch_whole`'s, which follow x and z), 2 z
    double at = 0.0, by = 0.0;
    // `stretch_scale <x|z> <factor> <about>`: the map scaled along the axis about `at` in place of a line (a room built
    // deeper than the map as a whole: Beast's Castle's room 7's corridor); 0 a line
    double factor = 0.0;
    // `over <length>`: drawn out evenly over that much past `at` on `by`'s side, not opened at the line (a forecourt
    // made deeper, its sides' bends kept: Twilight Town's room 9); 0 a line
    double over = 0.0;
    // `squeeze` (with `over`): that stretch of the map made `by` shorter in place of longer, what lies past it moved
    // back toward the line (a KH1 room wider than Days's: Wonderland's room 0's landing); `by` under `over`
    bool squeeze = false;
    // `drawn`: its faces' pictures drawn out with them, never carried on (a stretch whose every corner moves, an
    // `over`'s, slides a carried picture by the least of its corners' moves; a `stretch_scale` is always drawn)
    bool drawn = false;
    // A corner on the line (within float's error of it) moves half as far: a map symmetric about the line stays
    // symmetric about its new middle (a ceiling's ridge or an arch's top there, Beast's Castle's west hall)
    bool on_line(double x) const {
        return x >= at - 0.005 && x <= at + 0.005;
    }
    bool moves(double x) const {
        return by < 0.0 ? x < at - 0.005 : x > at + 0.005;
    }
    double apply(double x) const {
        if (factor > 0.0)
            return at + (x - at) * factor;
        if (over > 0.0)
            return x + (squeeze ? -by : by) * std::clamp((by < 0.0 ? at - x : x - at) / over, 0.0, 1.0);
        return moves(x) ? x + by : on_line(x) ? x + by / 2.0 : x;
    }
    // The place apply() puts at `x` (the line itself for one in the gap it opens)
    double undo(double x) const {
        if (factor > 0.0)
            return at + (x - at) / factor;
        if (over > 0.0) {
            const double past = by < 0.0 ? at - x : x - at, length = over + (squeeze ? -1.0 : 1.0) * std::fabs(by);
            return past <= 0.0 ? x : past >= length ? x - (squeeze ? -by : by) : at + (x - at) * over / length;
        }
        return moves(x - by) ? x - by : moves(x) ? at : x;
    }
};
// The words after `stretch`; false when one is missing or `by` is 0.
bool parse_map_stretch(const std::string& words, MapStretch* out);
// The words after `stretch_scale` (axis, factor, about); false when one is missing or the factor is not over 0.
bool parse_map_scale(const std::string& words, MapStretch* out);

// A map warped along one axis near a place on another (`stretch_warp <axis> <across> <lo> <hi> <falloff> <from> <to>
// ...`, the room's units, after its stretches): each corner's coordinate on `axis` remapped piecewise linearly through
// the knots (from -> to; the ends' shifts held past them), wholly where its `across` coordinate is within lo..hi and
// fading to none `falloff` beyond. A function of place, so corners shared by faces move alike and nothing cracks: a
// doorway widened in its wall, the wall beside it pressed, what meets it bent a little (Beast's Castle's room 7).
// `axis` may be y: heights remapped (a window's hole in one wall made its window's height, its neighbours' bands kept).
struct MapWarp {
    int axis = 2, across = 0;
    double lo = 0.0, hi = 0.0, falloff = 0.0;
    std::vector<std::array<double, 2>> knots;  // sorted by `from`
    // `y <lo> <hi>` after the knots: only corners this high (an end wall's window, not its vault: Beast's Castle's room 7)
    double y_lo = -1e30, y_hi = 1e30;
    // `x|z <lo> <hi>` there too: only corners within these on that axis (a height warp kept to one doorway's hole)
    int side = -1;
    double side_lo = -1e30, side_hi = 1e30;
    // `tex <n> ...` last (before `cut`): only the drawing's triangles of these pictures, the collision (having none)
    // leaving the warp out; `tex not <n> ...`: all but these, the collision taking it (a timber's foot moved, the
    // hearth's edging and the floor at its very corner not: Bizarre Room)
    std::vector<int> textures;
    bool textures_not = false;
    bool takes(int texture) const;  // whether the warp moves the drawing's triangles of this picture
    bool drawing_only() const {
        return !textures.empty() && !textures_not;
    }
    // `cut` at the end (drawing only): the triangles cut at the knots first, so that each follows the remap exactly (a
    // wall behind a vault's arch, its corners beside the arch's: Beast's Castle's west hall)
    bool cut = false;
    // `stretch_rise`: the corners' heights moved in place of their coordinate on `axis`, each knot (a place on it, how far
    // up there): a floor's slope put on the room's (Twilight Town's room 5's low passage)
    bool rise = false;
    // `whole` at the end (before `cut`): no fade; each triangle (face) warped wholly or not at all, by its middle on
    // `across`, its corners on the edge going with it (a door's height warp beside wall tiles that share its frame's
    // edge: the Bizarre Room's south door, no sheared strip)
    bool whole = false;
    // `stretch_pins`: in place of knots, the plan bent so that each pin (a place x z, where it goes) lands there and
    // what is between follows smoothly (a thin plate through them, `bend` its weights); on the sides of `plan` (x0 z0
    // x1 z1) nothing leaves them, eased to that over `ease`, so a room's walls stay flat
    std::vector<std::array<double, 4>> pins;
    std::vector<std::array<double, 2>> bend;  // one a pin, then the plane's three (1, x, z)
    std::array<double, 4> plan{};
    double ease = 1.0;
    std::array<double, 2> bent(double x, double z) const;  // how far the pins move a place
    // `stretch_corners`: in place of knots, the map's corners at each place (x z) put at x z and so far up (x, z, to x,
    // up, to z), every other corner left: a floor's strip sunk to the room's (the Tea Party Garden's path)
    std::vector<std::array<double, 5>> corners;
    // `stretch_ground`: in place of knots, how far up the map is put over a grid of the plan (its first place x z, its
    // step, its columns; rows along x, z rising), even between its places and nothing past them: an uneven floor and
    // what stands on it put on the room's heights (the desert before the Cave of Wonders)
    std::vector<double> ups;
    std::array<double, 2> grid{};
    double step = 1.0;
    std::size_t columns = 0;
    double raised(double x, double z) const;  // how far up the grid puts a place
    bool by_places() const {                  // pins, corners or a grid: no knots, no reach across
        return !pins.empty() || !corners.empty() || !ups.empty();
    }
    double weight(double a) const;
    bool within(const std::array<double, 3>& p) const;  // inside the heights and the side's limits
    double remap(double v) const;
    std::array<double, 3> apply(const std::array<double, 3>& p) const;
    // A `whole` warp's: whether a triangle (face) whose middle on `across` is this is warped
    bool takes_whole(double middle) const {
        return middle >= lo && middle <= hi;
    }
    // `apply` with the full weight (a `whole` warp's triangle taken): only the heights and the side's limits asked
    std::array<double, 3> apply_full(const std::array<double, 3>& p) const;
    // A collision triangle cut: a rise's wholly within its heights at its knots, and with `at_fade` (a floor's) where
    // the weight fades, so that a corner on a neighbour's edge stays on it (one as it is when it does not reach it)
    using Face = std::array<std::array<float, 3>, 3>;
    std::vector<Face> pieces(const Face& face, bool at_fade = false) const;
};
// The words after `stretch_warp` (then optionally `y <lo> <hi>` and `x|z <lo> <hi>`, then `whole`, `cut`); false when
// one is missing or fewer than two knots are given.
bool parse_map_warp(const std::string& words, MapWarp* out);
// The words after `stretch_rise`, as `stretch_warp`'s; its drawn triangles are always cut at the knots.
bool parse_map_rise(const std::string& words, MapWarp* out);
// The words after `stretch_pins`: `<x0> <z0> <x1> <z1> <ease> [y <lo> <hi>] <x> <z> <to x> <to z> ...`; false when one
// is missing, fewer than three pins are given, or they lie on one line or twice on one place.
bool parse_map_pins(const std::string& words, MapWarp* out);
// The words after `stretch_corners`: `[y <lo> <hi>] <x> <z> <to x> <up> <to z> ...`; false when one is missing.
bool parse_map_corners(const std::string& words, MapWarp* out);
// The words after `stretch_ground`: `[y <lo> <hi>] <x0> <z0> <step> <columns> <up> ...`, two whole rows or more (`y`:
// the corners between those heights alone); false otherwise.
bool parse_map_ground(const std::string& words, MapWarp* out);
// `lay_ground`: the map's own ground laid on the room's: cut along the edges of the faces given (the room's ground on
// the map, its heights) and put on them, after the stretches, as exactly as they are given (a ground bent at its own
// corners alone, as the stretches bend it, stands off the room's between them, and a figure's feet off it).
struct GroundLay {
    using Point = std::array<double, 3>;
    using Plan = std::vector<std::array<double, 2>>;  // a polygon of the floor plan, x z
    double reach = 0.5;                               // a corner further above or below the faces than this is left
    double fade = 0.0;          // past the `walk` polygon: how far out its ground is the map's own again
    std::vector<int> textures;  // the drawing's pictures that are ground (a collision knows its own)
    Plan walk;
    Plan bare;  // in there (something of the map's stands on it) the map's own again, `kBareIn` in
    // where another ground covers it: what is under the faces there is left (the pit the sand is drawn over)
    Plan pit;
    // `flat`: what is steeper than `kFlat` (a rim's side, its top's picture on it) is no ground: not laid, but where it
    // meets the ground laid it goes with it, cut along the same edges (what the drawing does: follow_ground)
    bool flat = false;
    static constexpr double kFlat = 0.5;      // the least of its normal that is up
    std::vector<std::array<Point, 3>> faces;  // `lay_ground_face`
    double weight(double x, double z) const;  // 1 on the faces, 0 the map's own
    Point put(const Point& p) const;
    // A triangle cut along the faces' edges: triangles whose corners are shares of its three, every corner on another's
    // side one of both (a pixel falls between else); none when no face reaches it
    std::vector<std::array<Point, 3>> cut(const std::array<Point, 3>& t) const;
    // Where the corner of a piece at that share of the triangle is put: the same for each triangle it is a corner of
    Point corner(const std::array<Point, 3>& t, const Point& share) const;
    bool takes(const std::array<Point, 3>& t) const;  // whether it is ground by `flat`
    // Where the faces' sides cross a side of the ground: the same places `cut` cuts it at, rising from 0 to 1
    std::vector<double> crossings(const Point& a, const Point& b) const;

private:
    std::vector<std::size_t> near(const PlanGrid::Box& at) const;  // the faces that may reach a box
    PlanGrid grid;
};
// The words after `lay_ground`: `<reach> <fade> [flat] [tex <n> ...] walk <x> <z> ... [bare <x> <z>
// ...] [pit <x> <z> ...]` (polygons of three corners or more); false when one is missing.
bool parse_ground_lay(const std::string& words, GroundLay* out);
// The words after `lay_ground_face`: `<x> <y> <z> <x> <y> <z> <x> <y> <z>`, not upright; false otherwise.
bool parse_ground_face(const std::string& words, GroundLay* out);
// A part kept whole as a map is stretched (`stretch_whole <x0> <y0> <z0> <x1> <y1> <z1>`, the room's units): its
// triangles (faces) wholly in the box moved as one, as far as the box's middle moves (one centred on a stretch's line:
// half its way). Beast's Castle's west hall's chandeliers and its north wall's emblem.
struct StretchWhole {
    std::array<double, 6> box{};
    // `stretch_whole group <n> [at <x> <z>]`: the map's group n moved whole in place of a box's triangles (its bounds
    // set in `box` as it is read, for its middle); -1 a box's
    int group = -1;
    // `at <x> <z>`: the point it follows in place of the box's middle (a part not centred in the box it needs)
    bool follows = false;
    std::array<double, 2> at{};
    // `tex <n> ...` (drawing only): the box's triangles of these pictures alone (furniture against a wall, not the wall)
    std::vector<int> textures;
    // `each` (drawing only): each piece of joined triangles in the box by its own middle (a forest's trees, cards of
    // two triangles)
    bool each = false;
    // `each about <x> <z> [<x> <z> ...]`: each piece as far as the one of those points it is of moves (a tree's loose
    // cards with its trunk: each by its own middle pulls the tree apart)
    std::vector<std::array<double, 2>> about;
    // `faces`: collision faces alone, nothing drawn (a box that holds some of the floor's drawn triangles too)
    bool faces = false;
    bool holds(double x, double y, double z) const;
    bool takes(int texture) const;
    std::array<double, 3> shift(const std::vector<MapStretch>& stretches) const;  // how far (x, 0, z)
};
// The words after `stretch_whole` (the box or `group <n>`, then optionally `tex <n> ...` and `at <x> <z>`,
// `each` or `each about <x> <z> ...`, or `faces`); false when one is missing.
bool parse_stretch_whole(const std::string& words, StretchWhole* out);

// A map's place in a Days room (`map_frame <sx> <sy> <sz> <yaw> <pitch> <roll> <x> <y> <z>`, the room's units and
// degrees): a point of the map (the room's units, the map at KH2's 0.01) taken into the room as
// p' = shift + Ry(yaw) Rx(pitch) Rz(roll) (scale * p), Ry as GroupMove's turn. What the maps are drawn and collide by
// (docs/KH2_MAP_ROOMS.md).
struct MapFrame {
    std::array<double, 3> scale{1.0, 1.0, 1.0};
    std::array<double, 3> turn{};  // yaw, pitch, roll in degrees
    std::array<double, 3> shift{};
    // rows x, y, z of the 3x4 matrix: the axes' three columns, then the shift
    std::array<double, 12> matrix() const;
    std::array<double, 3> apply(const std::array<double, 3>& p) const;
};
// The words after `map_frame`; false when one is missing or a scale is not above 0.
bool parse_map_frame(const std::string& words, MapFrame* out);
// The settings line for `f` (`map_frame ...`, enough digits to read back the same frame).
std::string map_frame_line(const MapFrame& f);

// A point of the room put on the map by hand (both the room's units): a place read exactly there goes exactly there,
// whatever the grounds say (a shadow glob under a roof's edge the map's lower roof would leave showing).
struct Placed {
    std::array<double, 3> at{}, map{};
};

// Ground triangles (the room's units), for a point's height over the ground under it.
using GroundTriangles = std::vector<std::array<std::array<double, 3>, 3>>;

// A room's places put on its map's ground (docs/KH2_MAP_ROOMS.md, "Heights"): the map stands in the room by its
// frame, so a point keeps its place on the floor plan; its height as it stands over the room's ground goes over the
// map's ground there (a flier keeps its height above it).
class RoomMove {
public:
    // the room's own grounds and the map's: heights kept over the ground (none: as they are)
    void set_grounds(GroundTriangles room, GroundTriangles map);
    // the points put on the map by hand (apply() takes each exactly there, unapply_grounded() back)
    void set_places(std::vector<Placed> places) {
        places_ = std::move(places);
    }
    const std::vector<Placed>& places() const {
        return places_;
    }
    // the room's grounds and the map's given: the room's places put on the map's floor under them
    bool grounded() const {
        return !room_grounds_.empty() && !map_grounds_.empty();
    }

    // a point with its height over the ground kept; one hanging more than 2 over it at its own height
    std::array<double, 3> apply(const std::array<double, 3>& p) const;
    // as apply(), its height over the ground no more than `most` (the room's units)
    std::array<double, 3> apply_standing(const std::array<double, 3>& p, double most) const;
    // a point on the map back in the room with its height over the ground kept: what apply() takes back to `p`
    // (a place put on the map by hand, stored as the room's)
    std::array<double, 3> unapply_grounded(const std::array<double, 3>& p) const;

private:
    GroundTriangles room_grounds_, map_grounds_;
    std::vector<Placed> places_;
};

// The ground of `grounds` under (x, z) a point at height `y` stands on: the highest no higher than y + 0.25, else the
// lowest above; false when none is under (x, z).
bool ground_below(const GroundTriangles& grounds, double x, double z, double y, double* out);
// The ground of `grounds` under (x, z) nearest to height `y`; false when none is under it.
bool ground_nearest(const GroundTriangles& grounds, double x, double z, double y, double* out);

// An arrival point (`pentKK_i`) moved stands on the floor, no higher over it than this: Days sets them a level 0.05 or
// 0.06 up, standing over a level floor (Twilight Town's rooms 3 and 7), over room 8's coarse sloping forest up to 0.34
constexpr double kArrivalHeight = 0.06;

// `c`'s markers put on the map's ground by `m` (their height over the ground kept; an arrival point's no more than
// kArrivalHeight), its faces' bounds and planes made again.
void transform_collision(RoomCollision* c, const RoomMove& m);

// What a made room should tell the modder (the window says it in their
// language, the command line in English: warning_text).
struct RoomWarning {
    enum Kind {
        dropped,           // {0} triangles of no area left out
        too_big,           // {0} bytes, {2} times the game's largest room ({1})
        no_ground,         // nothing to stand on
        gate_unplaced,     // gate {0} on no face: its exit cannot be taken
        wall_unplaced,     // col_wall {0} on no face
        name_kept,         // {0} kept where the game had it (its faces copied)
        marker_floating,   // marker {0} has no ground under it
        collision_shared,  // room {0} uses the same collision
        model_shared,      // room {0} draws model {1} too
        passable,          // {0} triangles of translucent materials left out
        marker_in_wall,    // marker {0} stands in a wall ({1} {2} {3})
    } kind;
    std::vector<std::string> args;
};
std::string warning_text(const RoomWarning& w);

struct CollisionReport {
    std::array<std::size_t, 3> faces{};  // grounds, walls, ceilings made
    std::size_t nodes = 0;
    std::size_t bytes = 0;     // the room's collision as written
    std::size_t dropped = 0;   // triangles of no area at the game's precision
    std::size_t passable = 0;  // triangles left out as passable (CollisionSource::passable)
    std::vector<RoomWarning> warnings;
    // per list and face (as written), the source triangles it was made of;
    // none for a face kept from the original
    std::array<std::vector<std::vector<std::size_t>>, 3> face_triangles;
};

// The game's largest room collision (`mi/wd/wd_*`, 77,624 bytes). A room's
// collision comes from the game's sub heap, which the port no longer bounds by
// the DS's 4 MB (1.25 GB of address space, memory given as used);
// a larger collision is said -- a simpler collision model is lighter -- not
// refused.
constexpr std::size_t kLargestShippedCollision = 77624;

// A room's collision made from `source` over the original room's: its header, markers and named
// records kept, the faces new (coplanar neighbours joined into convex quads, classified, named by
// `rules` and by their material's own name -- one named as a room's export names its collision,
// `ground`, `wall` or `ceiling` then names, gives the surface tags among them), the tree built over
// them. False with the reason (docs/STUDIO.md, "Rooms").
bool build_collision(const CollisionSource& source, const RoomCollision& original, const CollisionRules& rules,
                     RoomCollision* out, CollisionReport* report, std::string* why);

// The height of the highest ground of `c` under (x, z) no higher than `top`
// (20.12); false when no ground is under it.
bool ground_under(const RoomCollision& c, double x, double z, double top, double* y);

// Empty when `built` is what the game can read in place of `original` (read back the same, faces
// convex with 3-4 corners and buildable planes, slots naming records, the tree as the walk wants, every
// name kept); else the first problem.
std::string check_collision(const RoomCollision& built, const RoomCollision& original);

}  // namespace khdays::assets::days
