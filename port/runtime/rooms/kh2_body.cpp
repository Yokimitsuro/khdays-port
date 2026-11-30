// KH2's body collision in a room made from a KINGDOM HEARTS II map (kh2_body.h, docs/KH2_MAPS.md "The body"): a
// character's move resolved as KH2's YS::OBJ::move_at_bg does it -- its sphere swept and pushed out of the map's faces
// in 3D (dk::OctCollFile::collisionSphere), its ground found by a ray down (collisionDown) and taken as KH2's calcOnPos
// does. The game's own faces (gates, col_walls) and its objects stay Days's casts'.
#include "kh2_body.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <unordered_map>
#include <vector>

#include "kh2_collision.h"

extern "C" {
#include "../core/game_memory.h"
#include "../core/session_log.h"
#include "kh2_collision_cast.h"
// the game's own (rewritten: DS references for pointers; the game's thread's stack is in the window)
int Actor_ResolveMove(KhdaysRef pos, KhdaysRef move, KhdaysRef mover);
KhdaysRef GetTrackEntryBase(int index);
int Mover_ResolveFloor(KhdaysRef pos, KhdaysRef mover, KhdaysRef fall);
int GetFrameRateMode(void);
void Srt_SetTranslation(KhdaysRef srt, KhdaysRef place);
int Ov107_UpdateCollisionSphere(int actor);
void khdays_models_actor_ground(void *mover); // (mods/models.h: the feet's IKAdjust follows the movers it hears of)
}

namespace {

namespace kc = khdays::kh2_collision;

unsigned verbose_passes = 0; // (KHDAYS_TRACE_KH2_BODY) passes still said each, after a mover's room changed
// (KHDAYS_TRACE_KH2_BODY) each mover's place as its last pass wrote it, 20.12: a change by the game itself is said
std::unordered_map<KhdaysRef, std::array<std::int32_t, 3>> written_place;

// The player's body (P_EX110.mdlx's collision entry 0x17, its first record of type 0 or 4: YS::OBJ::set_clsn): a
// sphere of radius 90 whose centre is 115 (Hofs) above the feet, Height 90; KH2 units, 0.01 of ours as the map is drawn.
constexpr double kPlayerRadius = 0.90, kPlayerCentre = 1.15, kPlayerHeight = 0.90;
// what a push puts between the sphere and a face (dk::Sphere: SLIDE_EPS_SIZE 0.008 KH2 units)
constexpr double kEps = 0.00008;
// how far over a face's plane the feet may stand and still be on it (the game's places are 1 / 4096 a unit)
constexpr double kOnPlane = 0.001;
// the most hits one pass takes on the ground before the step is given up ("atarisugi"); passes a step
constexpr int kMostHits = 10, kPasses = 5;
// how far the ground ray reaches above the feet beyond the centre: the move's drop, at most 100 for the player
constexpr double kPlayerDropReach = 1.0;
// a moving body's ground snap below the feet: KH2's centre less its Height less 1 (calcOnPos), the player's
constexpr double kPlayerSnap = kPlayerCentre - kPlayerHeight - 0.01;
// a mover's two wall blocks (the actor's collWallA and collWallB, Ov022_MayActOnHit, Ov022_TrackWallPress): each a
// hit record (+0 model, +4 face, +8 object, +0xc distance), the contact point +0x98, +0xa4 2 in contact
constexpr std::array<unsigned, 2> kWallBlocks{0x198, 0x240};

using V = std::array<double, 3>;

V add(const V &a, const V &b)
{
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
V sub(const V &a, const V &b)
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
V mul(const V &a, double s)
{
    return {a[0] * s, a[1] * s, a[2] * s};
}
double dot(const V &a, const V &b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
V cross(const V &a, const V &b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double length(const V &a)
{
    return std::sqrt(dot(a, a));
}
V normal_of(const kc::BodyFace &f)
{
    return {f.n[0], f.n[1], f.n[2]};
}
V corner(const kc::BodyFace &f, int c)
{
    return {f.v[c][0], f.v[c][1], f.v[c][2]};
}

// whether `p` (on the face's plane) lies inside its corners (convex: every edge turns the same way about its normal)
bool inside(const kc::BodyFace &f, const V &p)
{
    const V n = normal_of(f);
    int sign = 0;
    for (int c = 0; c < f.count; ++c) {
        const V a = corner(f, c), b = corner(f, (c + 1) % f.count);
        const double s = dot(cross(sub(b, a), sub(p, a)), n);
        const int side = s > 1e-9 ? 1 : s < -1e-9 ? -1 : 0;
        if (side != 0 && sign != 0 && side != sign)
            return false;
        if (side != 0)
            sign = side;
    }
    return true;
}

// the point of the face's edges nearest `p`
V nearest_edge(const kc::BodyFace &f, const V &p)
{
    V best{};
    double best_d = 1e30;
    for (int c = 0; c < f.count; ++c) {
        const V a = corner(f, c), b = corner(f, (c + 1) % f.count), ab = sub(b, a);
        const double l2 = dot(ab, ab);
        const double t = l2 > 0.0 ? std::clamp(dot(sub(p, a), ab) / l2, 0.0, 1.0) : 0.0;
        const V q = add(a, mul(ab, t));
        const double d = length(sub(p, q));
        if (d < best_d) {
            best_d = d;
            best = q;
        }
    }
    return best;
}

struct Body final {
    double radius = kPlayerRadius, centre = kPlayerCentre; // the sphere's radius, its centre above the feet
    double height = kPlayerHeight;                         // KH2's Height (the capsule's sphere below)
    // KH2's pass mode (CollisionParam::InStatus bits 29-30, collideWithWorld): 1 a capsule (a body record's of type
    // other than 0: YS::OBJ::set_clsn), its second sphere lower against all but floors; 0 the sphere alone
    int mode = 1;
    // a sphere on its feet (Days's: an enemy's, a large piece's) lifted straight up out of a floor facing up, as Days
    // lifts one onto its floor ray's ground (Ov107_AiState_ResolveContacts), not pushed down its slope
    bool lift = false;
    // landed on any ground, KH2's kind WALL too: a Days enemy has no slide, and waits for its ground bit after a fall
    // (Ov115_AiDecelUntilAnimEnd: +0x17a or +0x17c bit 0)
    bool any_ground = false;
    double snap = kPlayerSnap;            // a grounded move's reach down
    double drop_reach = kPlayerDropReach; // the ground ray's reach above the centre for a fall
    int who = KHDAYS_KH2_CAST_PLAYER;
};

struct Contacts final {
    bool wall = false, ceiling = false, ground = false, undone = false;
    double above = 0.0; // the feet over the ground's plane, in the air
    V wall_n{}, ceiling_n{};
    double wall_d = 0.0;
    const kc::BodyFace *ground_face = nullptr;
    std::array<const kc::BodyFace *, 2> walls{}; // the first two walls met (the mover's wall blocks)
};

// The faces a move may meet: those the body's pass takes for `who`, whose box meets the swept sphere's (1.5 radii out)
std::vector<const kc::BodyFace *> near(const kc::BodyRoom &room, const V &a, const V &b, const Body &body)
{
    std::vector<const kc::BodyFace *> out;
    const double m = 1.5 * body.radius;
    for (const kc::BodyFace &f : room.faces) {
        if (!kc::body_stops(f.key, body.who))
            continue;
        bool meets = true;
        for (std::size_t k = 0; k < 3 && meets; ++k)
            meets = f.hi[k] >= std::min(a[k], b[k]) - m && f.lo[k] <= std::max(a[k], b[k]) + m;
        if (meets)
            out.push_back(&f);
    }
    return out;
}

// One pass of the sphere about `c` against the faces (dk::OctCollFile::collideWithWorld): each face it overlaps from
// its front pushes it out along the face's normal (Sphere::testPlane, testFace), then the edges of those it overlaps
// past their corners (testEdge). In mode 1 a face not of kind FLOOR first meets the capsule's second sphere, as far
// below as KH2 puts it (pushes not counted). The hits; -1 for too many on the ground.
int pass(V &c, const std::vector<const kc::BodyFace *> &faces, const Body &body, bool air, Contacts &got)
{
    int hits = 0;
    std::vector<const kc::BodyFace *> edges;
    const auto note = [&](const kc::BodyFace &f) {
        const V n = normal_of(f);
        if (n[1] < -0.5) {
            got.ceiling = true;
            got.ceiling_n = n;
        } else if (std::fabs(n[1]) < 0.5) {
            got.wall = true;
            got.wall_n = n;
            got.wall_d = f.d;
            for (const kc::BodyFace *&w : got.walls) {
                if (w == &f)
                    break;
                if (w == nullptr) {
                    w = &f;
                    break;
                }
            }
        }
    };
    // the sphere about `at` pushed out of the face's plane: whether it was
    const auto plane = [&](V &at, const kc::BodyFace &f) {
        const V n = normal_of(f);
        const double d = dot(n, at) - f.d;
        if (d < 0.0 || d > body.radius)
            return 0;
        const V foot = sub(at, mul(n, d));
        if (!inside(f, foot))
            return -1;
        if (body.lift && n[1] > 0.5 && kc::floor_kind(f.key))
            at[1] += (body.radius + kEps - d) / n[1];
        else
            at = add(foot, mul(n, body.radius + kEps));
        return 1;
    };
    const auto edge = [&](V &at, const kc::BodyFace &f) {
        if (dot(normal_of(f), at) - f.d < 0.0)
            return false;
        const V e = nearest_edge(f, at);
        const V away = sub(at, e);
        const double l = length(away);
        if (l >= body.radius || l <= 0.0)
            return false;
        at = add(e, mul(away, (body.radius + kEps) / l));
        return true;
    };
    // the capsule's second sphere below the centre (collideWithWorld: in the air Hofs less half the Height, on the
    // ground the radius; at an edge, in the air alone, Hofs less 1.02 Heights)
    const double low = air ? body.centre - 0.5 * body.height : body.radius;
    const double low_edge = body.centre - 1.02 * body.height;
    for (const kc::BodyFace *f : faces) {
        if (body.mode == 1 && !kc::floor_kind(f->key)) {
            V s = sub(c, {0.0, low, 0.0});
            if (plane(s, *f) > 0) {
                c = add(s, {0.0, low, 0.0});
                note(*f);
            }
        }
        const int hit = plane(c, *f);
        if (hit < 0) {
            edges.push_back(f);
            continue;
        }
        if (hit > 0) {
            note(*f);
            ++hits;
            if (hits >= kMostHits && !air)
                return -1;
        }
    }
    for (const kc::BodyFace *f : edges) {
        if (body.mode == 1 && !kc::floor_kind(f->key) && air) {
            V s = sub(c, {0.0, low_edge, 0.0});
            if (edge(s, *f)) {
                c = add(s, {0.0, low_edge, 0.0});
                note(*f);
            }
        }
        if (edge(c, *f)) {
            note(*f);
            ++hits;
            if (hits >= kMostHits && !air)
                return -1;
        }
    }
    return hits;
}

// Whether the segment a-b passes through a face from its front (the pass's last check: the move undone)
bool crosses(const std::vector<const kc::BodyFace *> &faces, const V &a, const V &b)
{
    for (const kc::BodyFace *f : faces) {
        const V n = normal_of(*f);
        const double da = dot(n, a) - f->d, db = dot(n, b) - f->d;
        if (da < 0.0 || db >= 0.0)
            continue;
        const V p = add(a, mul(sub(b, a), da / (da - db)));
        if (inside(*f, p))
            return true;
    }
    return false;
}

// The sphere's centre moved by `move` (OctCollFile::collisionSphere): in steps of at most its radius, each step's
// passes until none hits (at most five); the whole move undone when its path crosses a face
V sweep(const kc::BodyRoom &room, const V &from, const V &move, const Body &body, bool air, Contacts &got)
{
    const V to = add(from, move);
    const auto faces = near(room, from, to, body);
    if (faces.empty())
        return to;
    const int steps = static_cast<int>(length(move) / body.radius) + 1;
    const V step = mul(move, 1.0 / steps);
    V c = from;
    for (int s = 0; s < steps; ++s) {
        const V start = c;
        c = add(c, step);
        for (int p = 0; p < kPasses; ++p) {
            const int hits = pass(c, faces, body, air, got);
            if (hits < 0) {
                c = start;
                break;
            }
            if (hits == 0)
                break;
        }
    }
    if (crosses(faces, from, c)) {
        got.undone = true;
        return from;
    }
    return c;
}

// The ground under the feet (OctCollFile::collisionDown): a ray down at their place from the centre (and the fall's
// reach) above them to three centres below, the first face it meets facing up
const kc::BodyFace *ground(const kc::BodyRoom &room, const V &feet, double top, double bottom, const Body &body,
                           double &y)
{
    const kc::BodyFace *best = nullptr;
    for (const kc::BodyFace &f : room.faces) {
        if (f.n[1] <= 0.0 || !kc::body_stops(f.key, body.who))
            continue;
        if (feet[0] < f.lo[0] - 1e-6 || feet[0] > f.hi[0] + 1e-6 || feet[2] < f.lo[2] - 1e-6 ||
            feet[2] > f.hi[2] + 1e-6)
            continue;
        const double on = (f.d - f.n[0] * feet[0] - f.n[2] * feet[2]) / f.n[1];
        if (on > top || on < bottom || (best != nullptr && on <= y))
            continue;
        if (!inside(f, {feet[0], on, feet[2]}))
            continue;
        best = &f;
        y = on;
    }
    return best;
}

struct Landed final {
    V feet{};
    bool air = true;
    const kc::BodyFace *face = nullptr; // the ground under, landed on or not
    double ground_y = 0.0;              // its height under the feet
};

// A move of the feet from `from` by `move` (YS::OBJ::move_at_bg): the sphere swept, the ground found and taken
// (Octree::calcOnPos): in the air it lands only when the move goes down and reaches the face (on one of kind WALL,
// staying in the air); on the ground it follows a face no lower than its snap below.
Landed resolve(const kc::BodyRoom &room, const V &from, const V &move, const Body &body, bool air, bool walls,
               bool floors, Contacts &got)
{
    Landed out;
    const V up{0.0, body.centre, 0.0};
    const V c = walls ? sweep(room, add(from, up), move, body, air, got) : add(add(from, up), move);
    out.feet = sub(c, up);
    if (!floors)
        return out;
    const double drop = std::min(std::fabs(move[1]), body.drop_reach);
    double y = 0.0;
    out.face = ground(room, out.feet, out.feet[1] + body.centre + drop, out.feet[1] - 3.0 * body.centre, body, y);
    if (out.face == nullptr)
        return out;
    out.ground_y = y;
    if (air) {
        const V n = normal_of(*out.face);
        const double above = dot(n, out.feet) - out.face->d;
        got.above = above;
        // a sphere lifted straight out of a slope (body.lift) rests with its feet over the plane, its centre a radius
        // from it: landed there, its feet kept (a Days enemy on tt06's slope held in the air for good before)
        const bool resting = body.lift && above + body.centre * n[1] <= body.radius + kEps + kOnPlane;
        if (move[1] > 0.0 || (above > kOnPlane && !resting))
            return out;
        if (!resting)
            out.feet[1] = y;
        out.air = kc::wall_kind(out.face->key) && !body.any_ground;
    } else {
        if (y < from[1] + std::min(move[1], 0.0) - body.snap)
            return out;
        out.feet[1] = y;
        out.air = false;
    }
    got.ground = !out.air;
    got.ground_face = out.face;
    return out;
}

V read_v(KhdaysRef at)
{
    return {static_cast<std::int32_t>(rd32(at)) / 4096.0, static_cast<std::int32_t>(rd32(at + 4)) / 4096.0,
            static_cast<std::int32_t>(rd32(at + 8)) / 4096.0};
}
void write_v(KhdaysRef at, const V &v)
{
    for (unsigned k = 0; k < 3; ++k)
        wr32(at + 4 * k, static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(v[k] * 4096.0))));
}
void write_v(std::int32_t *to, const V &v)
{
    for (int k = 0; k < 3; ++k)
        to[k] = static_cast<std::int32_t>(std::lround(v[static_cast<std::size_t>(k)] * 4096.0));
}

const kc::BodyFace *face_of(const kc::BodyRoom &room, KhdaysRef ref)
{
    for (const kc::BodyFace &f : room.faces) {
        if (f.ref == ref)
            return &f;
    }
    return nullptr;
}

constexpr unsigned kMoverWords = 0x440 / 4; // a Mover, to its timer (+0x43c)

} // namespace

extern "C" int khdays_kh2_mover_step(void *mover_host, void *disp_host, void *pos_host, int collide)
{
    // Mover (Mover_Step): +0 its owner (+0xa8 its place, +0x148 its radius), +4 flags (4 on the floor, 2 a wall, 8 a
    // ceiling, 0x10 gravity), +0x38 vertical speed (0x80000000 resting), +0x3c gravity, +0x40 the fastest fall, +0x46
    // its slot, +0x48 the floor's hit record (+0 model, +4 face, +8 object), +0xe0 the floor's point, +0xec 2 a floor
    // under, +0x438 its time scale
    if (mover_host == nullptr || disp_host == nullptr || pos_host == nullptr)
        return 0;
    const KhdaysRef mover = KHDAYS_REF(mover_host);
    const int slot = static_cast<short>(rd16(mover + 0x46));
    if (slot < 0)
        return 0;
    const auto room = kc::body_room(GetTrackEntryBase(slot));
    // KHDAYS_TRACE_KH2_BODY: each mover's room as it changes (none: the game's own pass), and every pass of its first
    // 90 in a room (else every 15th: verbose_passes)
    static const bool tracing = std::getenv("KHDAYS_TRACE_KH2_BODY") != nullptr;
    if (tracing) {
        static std::unordered_map<KhdaysRef, const void *> room_of;
        const void *now = room.get();
        const auto [it, fresh] = room_of.try_emplace(mover, now);
        if (fresh || it->second != now) {
            it->second = now;
            verbose_passes = 90;
            const KhdaysRef owner = rd32(mover);
            khdays_log("kh2 body: mover 0x%08x (slot %d, world 0x%08x) %s; at %.2f %.2f %.2f, flags 0x%x, speed %d",
                       mover, slot, GetTrackEntryBase(slot),
                       room != nullptr ? "in one of our rooms" : "in none of ours: the game's own pass",
                       khdays_game_ram(owner + 0xb4) ? static_cast<std::int32_t>(rd32(owner + 0xa8)) / 4096.0 : 0.0,
                       khdays_game_ram(owner + 0xb4) ? static_cast<std::int32_t>(rd32(owner + 0xac)) / 4096.0 : 0.0,
                       khdays_game_ram(owner + 0xb4) ? static_cast<std::int32_t>(rd32(owner + 0xb0)) / 4096.0 : 0.0,
                       rd32(mover + 4), static_cast<std::int32_t>(rd32(mover + 0x38)));
        }
        // player 0's session marker as it changes (Ov002_WriteSessionMarker: *data_ov002_0207fa00 + 0x8bcc, +4 its
        // markers, 0x44 each: place, owner, kind, name), and a mover the game moved itself since this pass last wrote it
        const KhdaysRef root = khdays_game_ram(0x0207fa00u) ? rd32(0x0207fa00u) : 0;
        const KhdaysRef markers = root != 0 && khdays_game_ram(root + 0x8bd0) ? rd32(root + 0x8bd0) : 0;
        if (markers != 0 && khdays_game_ram(markers + 0x44)) {
            static std::array<std::uint32_t, 5> said{};
            const std::array<std::uint32_t, 5> marker{rd32(markers), rd32(markers + 4), rd32(markers + 8),
                                                      rd32(markers + 0xc), rd32(markers + 0x10)};
            if (marker != said) {
                said = marker;
                char name[0x31] = {};
                for (unsigned k = 0; k < 0x30; ++k)
                    name[k] = static_cast<char>(rd8(markers + 0x14 + k));
                khdays_log("kh2 body: player 0's session marker now %.3f %.3f %.3f, owner %d, kind %d, name '%s'",
                           static_cast<std::int32_t>(marker[0]) / 4096.0, static_cast<std::int32_t>(marker[1]) / 4096.0,
                           static_cast<std::int32_t>(marker[2]) / 4096.0, static_cast<std::int32_t>(marker[3]),
                           static_cast<std::int32_t>(marker[4]), name);
            }
        }
        const KhdaysRef placed = rd32(mover);
        if (const auto last = written_place.find(mover);
            last != written_place.end() && khdays_game_ram(placed + 0xb4)) {
            const std::array<std::int32_t, 3> at{static_cast<std::int32_t>(rd32(placed + 0xa8)),
                                                 static_cast<std::int32_t>(rd32(placed + 0xac)),
                                                 static_cast<std::int32_t>(rd32(placed + 0xb0))};
            if (at != last->second)
                khdays_log(
                    "kh2 body: mover 0x%08x moved by the game from %.3f %.3f %.3f to %.3f %.3f %.3f (flags 0x%x, "
                    "speed %d)",
                    mover, last->second[0] / 4096.0, last->second[1] / 4096.0, last->second[2] / 4096.0, at[0] / 4096.0,
                    at[1] / 4096.0, at[2] / 4096.0, rd32(mover + 4), static_cast<std::int32_t>(rd32(mover + 0x38)));
        }
    }
    if (room == nullptr)
        return 0;
    const KhdaysRef owner = rd32(mover);
    if (!khdays_game_ram(owner + 0x14c))
        return 0;
    auto *disp = static_cast<std::int32_t *>(disp_host);
    auto *pos = static_cast<std::int32_t *>(pos_host);
    const std::int32_t asked[3] = {disp[0], disp[1], disp[2]};
    // the game's own faces (gates: an exit's press, col_walls) and its objects first, as Days meets them
    if (collide != 0) {
        for (const unsigned block : kWallBlocks)
            wr32(mover + block + 0xa4, 0);
        const int was = khdays_kh2_collision_scope(KHDAYS_KH2_CAST_GAME);
        Actor_ResolveMove(owner + 0xa8, KHDAYS_REF(disp), mover);
        khdays_kh2_collision_scope_end(was);
    }
    Body body;
    const int radius = static_cast<std::int32_t>(rd32(owner + 0x148));
    // a character's (the player's 0xd00, a party member's 0x900: Days's own ring for one, Mover_ResolveFloor) KH2's
    // player's body; a larger piece its own sphere on its feet, lifted out of floors (the port's choice, as no body
    // record says)
    if (radius > 0xd00) {
        body.radius = radius / 4096.0;
        body.centre = body.radius;
        body.mode = 0;
        body.lift = true;
    }
    const V off{room->offset[0], room->offset[1], room->offset[2]};
    const V from = add(read_v(owner + 0xa8), off);
    V move{disp[0] / 4096.0, disp[1] / 4096.0, disp[2] / 4096.0};
    std::uint32_t flags = rd32(mover + 4);
    const bool gravity = (flags & 0x10) != 0;
    std::int32_t speed = static_cast<std::int32_t>(rd32(mover + 0x38));
    const bool resting = gravity && speed == static_cast<std::int32_t>(0x80000000u);
    const bool air = gravity && !resting;
    std::int32_t fall = 0;
    if (air) { // the fall as Mover_Step integrates it
        const std::int64_t k = GetFrameRateMode() == 1 ? 0x1800 : 0x1000;
        const auto fx = [](std::int64_t a, std::int64_t b) { return (a * b + 0x800) >> 12; };
        std::int64_t g = fx(static_cast<std::int32_t>(rd32(mover + 0x3c)), k);
        const std::int32_t scale = static_cast<std::int32_t>(rd32(mover + 0x438));
        if (speed < 0 && scale != 0x1000)
            g = fx(g, scale);
        fall = static_cast<std::int32_t>(fx(speed, k));
        move[1] += fall / 4096.0;
        const std::int64_t most = static_cast<std::int32_t>(rd32(mover + 0x40));
        speed = static_cast<std::int32_t>(std::max<std::int64_t>(speed - g, -most));
    } else if (resting) { // on the ground: the move along it, its length kept (YS::OBJ::calc_land_movement)
        const kc::BodyFace *under = face_of(*room, rd32(mover + 0x4c));
        const double l = length(move);
        if (under != nullptr && l > 0.0) {
            const V n = normal_of(*under);
            const V along = sub(move, mul(n, dot(move, n)));
            const double la = length(along);
            if (la > 0.0)
                move = mul(along, l / la);
        }
    }
    Contacts got;
    Landed to = resolve(*room, from, move, body, air, collide != 0, gravity, got);
    // the game's own objects (a box's top, a shadow glob pushing out, a platform): Days's own floor pass, as Mover_Step
    // runs it after its walls, with the room's faces as the player's (its ring of unit rays, which skip objects, must
    // find the room's floor before its last ray meets one); kept where it met an object at or above KH2's ground,
    // else the mover put back as it was
    bool days_floor = false;
    if (gravity && collide != 0) {
        std::array<std::uint32_t, kMoverWords> was{};
        for (unsigned k = 0; k < kMoverWords; ++k)
            was[k] = rd32(mover + 4 * k);
        std::int32_t at[3];
        write_v(at, sub(V{to.feet[0], from[1] + disp[1] / 4096.0, to.feet[2]}, off));
        wr32(mover + 0x38, static_cast<std::uint32_t>(speed)); // (as Mover_Step leaves it before the pass)
        std::int32_t days_fall = fall;
        const int scope = khdays_kh2_collision_scope(KHDAYS_KH2_CAST_PLAYER);
        const int landed = Mover_ResolveFloor(KHDAYS_REF(at), mover, resting ? mover + 0x38 : KHDAYS_REF(&days_fall));
        khdays_kh2_collision_scope_end(scope);
        // an object: +0xec 1 (within 0.25 over it), or 2 with it in the floor's hit record (+0x50: landed from higher)
        const int state = static_cast<std::int32_t>(rd32(mover + 0xec));
        const bool met = state == 1 || (state == 2 && rd32(mover + 0x50) != 0);
        double y = at[1] / 4096.0 + off[1];
        if (landed == 0 && !resting)
            y += days_fall / 4096.0; // (not landed: the fall goes on, as Mover_Step's)
        // KHDAYS_TRACE_KH2_BODY: the game's floor pass, every 15th, and each that met something
        static const bool trace = std::getenv("KHDAYS_TRACE_KH2_BODY") != nullptr;
        static unsigned passes;
        const bool keep = met && (to.air || y >= to.feet[1] - 0.01);
        if (trace && (verbose_passes > 0 || passes++ % 15 == 0 || met))
            khdays_log("kh2 body: mover 0x%08x game floor pass at %.2f %.2f %.2f (%s, fall %.3f): landed %d, state %d, "
                       "object 0x%08x, flags 0x%x, its y %.3f against KH2's %.3f (%s): %s",
                       mover, at[0] / 4096.0, at[1] / 4096.0, at[2] / 4096.0, resting ? "resting" : "in the air",
                       fall / 4096.0, landed, static_cast<int>(rd32(mover + 0xec)), rd32(mover + 0x50), rd32(mover + 4),
                       y, to.feet[1], to.air ? "in the air" : "on it", keep ? "kept" : "undone");
        if (keep) {
            days_floor = true;
            to.feet[1] = y;
            to.air = landed == 0;
        } else {
            for (unsigned k = 0; k < kMoverWords; ++k)
                wr32(mover + 4 * k, was[k]);
        }
    }
    write_v(pos, sub(to.feet, off));
    if (tracing)
        written_place[mover] = {pos[0], pos[1], pos[2]};
    if (days_floor) {
        flags = rd32(mover + 4); // (Days's pass's: 4 on its floor, 0x80 pushed off it)
        if (got.wall)
            flags |= 2;
    } else {
        flags &= ~(4u | 8u);
        if (got.wall)
            flags |= 2;
        if (gravity) {
            if (!to.air) {
                speed = static_cast<std::int32_t>(0x80000000u);
                flags |= 4;
                // landed: the slide off a ledge or a sliding floor ends (flag 0x80, the slide +0x20), as
                // Mover_ResolveFloor ends it on landing; a slide Days's own floor pass began (kept above) went on
                // for good, Mover_Step moving the mover by it every frame
                flags &= ~0x80u;
                for (unsigned k = 0; k < 3; ++k)
                    wr32(mover + 0x20 + 4 * k, 0);
            } else {
                if (resting)
                    speed = 0; // (walked off: falling from rest)
                if (got.ceiling && speed > 0) {
                    speed = 0;
                    flags |= 8;
                }
            }
            wr32(mover + 0x38, static_cast<std::uint32_t>(speed));
            // a ground of the room's ground list alone: the actor's +0x6c, whose +0x84 Days lights the model by
            // (func_ov022_020965b8: RGB555); a leaning wall KH2 stands on has none there (the next face's bounds:
            // Roxas black mid-jump on tt37, 0x1000 read as 0,0,4)
            if (to.face != nullptr && to.face->list == 0) {
                wr32(mover + 0x48, room->model);
                wr32(mover + 0x4c, to.face->ref);
                wr32(mover + 0x50, 0);
                write_v(mover + 0xe0, sub(V{to.feet[0], to.ground_y, to.feet[2]}, off));
                wr32(mover + 0xec, 2);
            } else {
                wr32(mover + 0xec, 0);
            }
        }
    }
    wr32(mover + 4, flags);
    // KH2's walls met in the wall blocks the game's pass left free (Ov022_MayActOnHit: a swing's wall hit)
    if (collide != 0) {
        const V c = add(to.feet, {0.0, body.centre, 0.0});
        std::size_t next = 0;
        for (const unsigned block : kWallBlocks) {
            const KhdaysRef at = mover + block;
            if (rd32(at + 0xa4) == 2)
                continue; // (the game's own face: a gate's, a col_wall's)
            while (next < got.walls.size() && got.walls[next] == nullptr)
                ++next;
            if (next >= got.walls.size())
                break;
            const kc::BodyFace &w = *got.walls[next++];
            const V n = normal_of(w);
            wr32(at, room->model);
            wr32(at + 4, w.ref);
            wr32(at + 8, 0);
            wr32(at + 0xc, 0);
            write_v(at + 0x98, sub(sub(c, mul(n, dot(n, c) - w.d)), off));
            wr32(at + 0xa4, 2);
        }
    }
    // its ground told to the models' feet (IKAdjust), as Mover_ResolveFloor does for every mover with gravity
    if (gravity)
        khdays_models_actor_ground(mover_host);
    // KHDAYS_TRACE_KH2_BODY: each mover's place, ground and contacts, every 15th move (each of verbose_passes)
    static const bool trace = std::getenv("KHDAYS_TRACE_KH2_BODY") != nullptr;
    static unsigned moves;
    if (trace && (verbose_passes > 0 || moves++ % 15 == 0))
        khdays_log("kh2 body: mover 0x%08x from %.2f %.2f %.2f at %.2f %.2f %.2f asked %.3f %.3f moved %.3f %.3f %.3f "
                   "(speed %d, flags 0x%x): %s, ground %s%s%s",
                   mover, from[0], from[1], from[2], to.feet[0], to.feet[1], to.feet[2], asked[0] / 4096.0,
                   asked[2] / 4096.0, move[0], move[1], move[2], speed, flags, to.air ? "in the air" : "on it",
                   to.face != nullptr ? (kc::wall_kind(to.face->key) ? "of kind WALL" : "a floor") : "none",
                   got.wall ? ", a wall" : "", got.ceiling ? ", a ceiling" : "");
    if (verbose_passes > 0)
        --verbose_passes;
    if (trace && (got.undone || (to.air && to.face != nullptr && move[1] < 0.0 && got.above <= 0.01)))
        khdays_log("kh2 body: mover 0x%08x: move undone %d, feet %.4f over the ground's plane (sphere %.2f, %.2f up)",
                   mover, got.undone ? 1 : 0, got.above, body.radius, body.centre);
    static int told;
    if (told++ == 0)
        khdays_log(
            "kh2 body: movers resolved by KH2's body collision (the first's sphere: radius %.2f, centre %.2f up)",
            body.radius, body.centre);
    return 1;
}

extern "C" int khdays_kh2_enemy_step(void *self_host)
{
    // an enemy (Ov107_AiState_IntegrateVelocity): +0 flags, +4 its scene (+0x7c its world), +0x60 flags (4 no walls,
    // 0x10 no ceiling, 8 no ground), +0x74 its sphere's centre, +0x80 its radius, +0xfc this tick's move, +0x114 a
    // wall's normal, +0x120 its distance, +0x124 the ground's normal (ints), +0x130 a ceiling's, +0x140 the ground's
    // face, +0x17a contacts (1 ground, 4 wall, 8 ceiling), +0x180 the centre on the ground
    if (self_host == nullptr)
        return 0;
    const KhdaysRef self = KHDAYS_REF(self_host);
    const KhdaysRef scene = rd32(self + 4);
    if (!khdays_game_ram(scene + 0x80))
        return 0;
    const auto room = kc::body_room(rd32(scene + 0x7c));
    if (room == nullptr)
        return 0;
    const unsigned no = rd16(self + 0x60) & 0xff;
    Body body;
    body.who = KHDAYS_KH2_CAST_ENEMY;
    body.radius = static_cast<std::int32_t>(rd32(self + 0x80)) / 4096.0;
    if (body.radius <= 0.0)
        return 0;
    body.centre = body.radius;
    body.mode = 0; // (Days's sphere on its feet: lifted out of floors, as Days keeps it on them)
    body.lift = true;
    body.any_ground = true;
    body.drop_reach = 1e9;
    const V off{room->offset[0], room->offset[1], room->offset[2]};
    const V centre = add(read_v(self + 0x74), off);
    const V move = read_v(self + 0xfc);
    std::uint8_t contacts = static_cast<std::uint8_t>(rd8(self + 0x17a) & ~8u);
    const bool air = (contacts & 1) == 0 || move[1] != 0.0; // (on the ground it falls by no gravity)
    Contacts got;
    const Landed to =
        resolve(*room, sub(centre, {0.0, body.centre, 0.0}), move, body, air, (no & 4) == 0, (no & 8) == 0, got);
    const V now = add(to.feet, {0.0, body.centre, 0.0});
    write_v(self + 0xfc, sub(now, centre));
    if (got.wall) {
        contacts |= 4;
        write_v(self + 0x114, got.wall_n);
        wr32(self + 0x120, static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(got.wall_d * 4096.0))));
    }
    if (got.ceiling && (no & 0x10) == 0) {
        contacts |= 8;
        for (unsigned k = 0; k < 3; ++k)
            wr32(self + 0x130 + 4 * k,
                 static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(got.ceiling_n[k] * 4096.0))));
    }
    if (got.ground) {
        contacts |= 1;
        wr32(self + 0x140, got.ground_face->ref);
        for (unsigned k = 0; k < 3; ++k)
            wr32(self + 0x124 + 4 * k,
                 static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(got.ground_face->n[k] * 4096.0))));
        write_v(self + 0x180, sub(now, off));
    }
    wr8(self + 0x17a, contacts);
    // KHDAYS_TRACE_KH2_BODY: each enemy's step, every 15th
    static const bool trace = std::getenv("KHDAYS_TRACE_KH2_BODY") != nullptr;
    static unsigned steps;
    if (trace && steps++ % 15 == 0)
        khdays_log(
            "kh2 body: enemy 0x%08x (+0 0x%04x, +0x60 0x%04x, mode %d) at %.2f %.2f %.2f moved %.3f %.3f %.3f to "
            "%.3f %.3f %.3f: %s, ground %s, contacts 0x%02x%s (sphere %.2f)",
            static_cast<unsigned>(self), rd16(self), rd16(self + 0x60), static_cast<int>(rd32(self + 0x50)), centre[0],
            centre[1], centre[2], move[0], move[1], move[2], now[0] - centre[0], now[1] - centre[1], now[2] - centre[2],
            air ? "in the air" : "on it",
            to.face != nullptr ? (kc::wall_kind(to.face->key) ? "of kind WALL" : "a floor") : "none", contacts,
            got.undone ? ", undone" : "", body.radius);
    return 1;
}

extern "C" void khdays_kh2_enemy_contacts(void *self_host)
{
    // after Ov107_AiState_ResolveContacts (run with the game's own faces alone): KH2's faces push the enemy out
    // (a pass of its sphere where it stands) and give its ground as that routine does: +0x13c its distance below the
    // centre, +0x140 its face, +0x124 its normal, a sunk one lifted onto it; +0x50 its mode (1 moving), +0xa0 its
    // transform (+0xb0 its place), +0x17c bit 0 standing
    if (self_host == nullptr)
        return;
    const KhdaysRef self = KHDAYS_REF(self_host);
    const KhdaysRef scene = rd32(self + 4);
    if (!khdays_game_ram(scene + 0x80))
        return;
    const auto room = kc::body_room(rd32(scene + 0x7c));
    if (room == nullptr)
        return;
    Body body;
    body.who = KHDAYS_KH2_CAST_ENEMY;
    body.radius = static_cast<std::int32_t>(rd32(self + 0x80)) / 4096.0;
    body.centre = body.radius;
    body.mode = 0;
    body.lift = true;
    if (body.radius <= 0.0)
        return;
    const unsigned no = rd16(self + 0x60) & 0xff;
    const V off{room->offset[0], room->offset[1], room->offset[2]};
    const V centre = add(read_v(self + 0x74), off);
    V c = centre;
    Contacts got;
    const bool moving = static_cast<std::int32_t>(rd32(self + 0x50)) == 1 && (no & 1) != 0 && (rd16(self) & 0x80) == 0;
    // as Days's two sphere passes: the walls unless +0x60 bit 4, the floors unless +0 bit 0x100 (a flier's too)
    const bool walls = (no & 4) == 0, floors = (rd16(self) & 0x100) == 0;
    if (moving && (walls || floors)) {
        std::vector<const kc::BodyFace *> faces;
        for (const kc::BodyFace *f : near(*room, c, c, body)) {
            if (normal_of(*f)[1] > 0.5 ? floors : walls)
                faces.push_back(f);
        }
        for (int p = 0; p < kPasses; ++p) {
            if (pass(c, faces, body, true, got) <= 0)
                break;
        }
    }
    const auto place = [&](const V &by) {
        V at = read_v(self + 0xb0);
        at = add(at, by);
        std::int32_t to[3];
        write_v(to, at);
        Srt_SetTranslation(self + 0xa0, KHDAYS_REF(to));
        Ov107_UpdateCollisionSphere(static_cast<int>(self));
    };
    if (length(sub(c, centre)) > 0.0)
        place(sub(c, centre));
    if (got.wall)
        wr8(self + 0x17a, static_cast<std::uint8_t>(rd8(self + 0x17a) | 4));
    double y = 0.0;
    const kc::BodyFace *f = ground(*room, c, c[1], c[1] - 50.0, body, y);
    if (f == nullptr) {
        write_v(self + 0x124, V{0.0, 1.0, 0.0});
        wr32(self + 0x13c, 0);
        wr32(self + 0x140, 0);
        return;
    }
    const double below = c[1] - y;
    static const bool trace = std::getenv("KHDAYS_TRACE_KH2_BODY") != nullptr;
    static unsigned passes;
    if (trace && passes++ % 15 == 0)
        khdays_log("kh2 body: enemy 0x%08x contacts: pushed %.3f, ground %.3f below the centre (%s), %s", self,
                   length(sub(c, centre)), below, kc::wall_kind(f->key) ? "of kind WALL" : "a floor",
                   moving ? "moving" : "not moving");
    wr32(self + 0x13c, static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(below * 4096.0))));
    wr32(self + 0x140, f->ref);
    for (unsigned k = 0; k < 3; ++k)
        wr32(self + 0x124 + 4 * k,
             static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(f->n[k] * 4096.0))));
    // (any ground, as Days's ray takes it: KH2's kind WALL too)
    if (moving && below <= body.radius + 0.01)
        wr8(self + 0x17c, static_cast<std::uint8_t>(rd8(self + 0x17c) | 1));
    if ((no & 8) == 0 && below < body.radius)
        place({0.0, body.radius - below, 0.0});
}
