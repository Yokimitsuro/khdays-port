// What stands in a map: its feet, steps, light and shadow by the map's collision.
#include "drawing.h"
#include "geometry.h"
#include "loading.h"
#include "map.h"
#include "../kh1_steps.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iterator>
#include <unordered_map>
#include <utility>
#include <vector>

extern "C" {
#include "../../core/session_log.h"
#include "../../scripts/game_link.h"
}

namespace khdays::kh2_map {

namespace {

constexpr float kColorCell = 1000.0F; // KH2 units

} // namespace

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

namespace {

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

} // namespace

// The light colour index of what stands at `p`: its colour face's record's first byte, 0 when none is
// (getOnColorTable(.., 0))
int color_index_at(const Map &map, const std::array<float, 3> &p)
{
    const kh2::CollisionFace *f = color_face_at(map, p);
    return f != nullptr && f->color < 16 ? f->color : 0;
}

// The colour what stands at `p` is in: the map's `ground_colour`, else its face's; -1 over none
int standing_colour(const Map &map, const std::array<float, 3> &p)
{
    if (map.ground_colour >= 0)
        return map.ground_colour;
    const kh2::CollisionFace *f = color_face_at(map, p);
    return f == nullptr ? -1 : f->color < 16 ? f->color : 0;
}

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
    static std::vector<std::uint32_t> seen;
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

// The map whose effects steps start (the one drawn last, of `maps`, which own it: its effects run there), null none
Map *step_map()
{
    const unsigned now = khdays_link_frame();
    if (lit_map == nullptr || lit_map->effects == nullptr || map_frame == 0 || now - map_frame > 1U)
        return nullptr;
    return const_cast<Map *>(lit_map);
}

// A point (`w` 1) or a direction (0) of Days's world in the map's axes, KH2's units
std::array<float, 3> into_map(const Mat &back, const std::array<float, 3> &p, float w)
{
    std::array<float, 3> q{};
    for (std::size_t r = 0; r < 3; ++r)
        q[r] = (back[r] * p[0] + back[4 + r] * p[1] + back[8 + r] * p[2] + w * back[12 + r]) / kDaysPerKh2;
    return q;
}

// The height of the highest of `faces` crossed by the upright line under (p.x, top, p.z), seen from above
const kh2::CollisionFace *face_below(const std::vector<kh2::CollisionFace> &faces, const std::array<float, 3> &p,
                                     float top, float &y)
{
    const kh2::CollisionFace *found = nullptr;
    for (const kh2::CollisionFace &f : faces) {
        const auto &c = f.corners;
        const float ax = c[1][0] - c[0][0], az = c[1][2] - c[0][2], bx = c[2][0] - c[0][0], bz = c[2][2] - c[0][2];
        const float d = ax * bz - az * bx;
        if (std::fabs(d) < 1e-6F)
            continue;
        const float px = p[0] - c[0][0], pz = p[2] - c[0][2];
        const float u = (px * bz - pz * bx) / d, v = (ax * pz - az * px) / d;
        const float h = c[0][1] + u * (c[1][1] - c[0][1]) + v * (c[2][1] - c[0][1]);
        if (u >= 0.0F && v >= 0.0F && u + v <= 1.0F && h <= top && (found == nullptr || h > y)) {
            found = &f;
            y = h;
        }
    }
    return found;
}

// What stands with its feet at `p` in a KH1 room is on (sub_1402998A0): in water, whose surface KH1 looks for from 500
// over it down (sub_140196A70), its ground by the water's depth over the floor; else its floor's kind
struct Kh1Ground {
    int kind = 0;
    bool wet = false;
    float water = 0.0F, floor = 0.0F;
};
Kh1Ground kh1_ground(const Map &map, const std::array<float, 3> &p)
{
    Kh1Ground out;
    out.floor = p[1];
    if (const kh2::CollisionFace *f = color_face_at(map, {p[0], p[1] + 50.0F, p[2]}); f != nullptr)
        out.kind = khdays::kh1_steps::ground_kind(f->surface);
    out.wet = face_below(map.water_faces, p, p[1] + 500.0F, out.water) != nullptr && out.water >= p[1];
    if (out.wet)
        out.kind = khdays::kh1_steps::water_ground(out.water - p[1]);
    return out;
}

// KH1's sub_1402C23E0: the element for `ground` and `events` at `place` (in water at its surface), turned as the
// character faces and in its ground's colour, `after` 60ths of a second from now. False with none for them. (On other
// grounds KH1 tilts it to the floor too: Days's floors under KH1's rooms are near level, left upright here.)
bool kh1_start(Map &map, const Kh1Ground &ground, std::uint32_t events, std::array<float, 3> place,
               const std::array<float, 3> &dir, float after)
{
    const auto &elements = map.effects->elements();
    const std::size_t found = khdays::kh1_steps::find(elements, ground.kind, events);
    if (found == elements.size())
        return false;
    place[1] = ground.wet ? ground.water : ground.floor;
    const int colour = std::max(standing_colour(map, {place[0], ground.floor + 50.0F, place[2]}), 0);
    Mat turn = turn_xyz(0.0F, std::atan2(dir[0], -dir[2]), 0.0F); // (KH1's z the other way)
    for (std::size_t c = 0; c < 3; ++c) {
        turn[c * 4 + 1] = -turn[c * 4 + 1];
        turn[c * 4 + 2] = -turn[c * 4 + 2];
    }
    try {
        MapEffect e(*map.effects, found, 0x53000000U | (step_seed++ & 0xffffffU));
        e.world = place_of(place, turn, elements[found].scale);
        const kh2::Rgba &c = map.color.on_colors[static_cast<std::size_t>(colour)];
        e.run.set_colour({c[0] / 128.0F, c[1] / 128.0F, c[2] / 128.0F, 1.0F});
        e.run.set_kh1(true);
        e.wait = after;
        e.waited = khdays_link_frame();
        map.effect_runs.push_back(std::move(e));
    } catch (const std::exception &x) {
        khdays_log("kh2 map: %s's step effect %zu not played (%s)", map.file.c_str(), found, x.what());
        return false;
    }
    return true;
}

// Who stood in the water at its last draw, and how long still there (60ths of a second)
struct Wader {
    unsigned seen = 0;
    bool wet = false;
    float still = 0.0F;
};
std::unordered_map<const void *, Wader> waders;

} // namespace

void wade(const void *who, const std::array<float, 3> &body, const std::array<std::array<float, 3>, 2> *feet,
          const std::array<float, 3> &facing, bool grounded, bool still)
{
    Map *map = step_map();
    if (map == nullptr || map->water_faces.empty())
        return;
    const unsigned now = khdays_link_frame();
    const Mat back = affine_inverse(room_world);
    const std::array<float, 3> at = into_map(back, body, 1.0F), dir = into_map(back, facing, 0.0F);
    const Kh1Ground ground = kh1_ground(*map, at);
    Wader &w = waders[who];
    const bool followed = w.seen != 0 && now - w.seen <= 2U;
    // from the air into water deep enough to wade in (sub_14029A3C0, sub_1402C21D0)
    if (followed && ground.wet && !w.wet && !grounded && ground.kind != khdays::kh1_steps::kShallow)
        kh1_start(*map, ground, khdays::kh1_steps::kSplash, at, dir, 0.0F);
    const float before = w.still;
    w.still = !followed || !still || !ground.wet
                  ? 0.0F
                  : w.still + static_cast<float>(2.0 * fx::steps_per_frame() * (now - w.seen));
    if (w.still > before)
        if (const int foot = khdays::kh1_steps::idle_foot(before, w.still); foot >= 0)
            kh1_start(*map, ground, khdays::kh1_steps::event_bits(khdays::kh1_steps::kIdle),
                      feet != nullptr ? into_map(back, (*feet)[static_cast<std::size_t>(foot)], 1.0F) : at, dir, 0.0F);
    w.wet = ground.wet;
    w.seen = now;
    if (waders.size() > 64)
        std::erase_if(waders, [&](const auto &e) { return now - e.second.seen > 600U; });
}

bool step(int action, const std::array<float, 3> &body, const std::array<float, 3> *foot,
          const std::array<float, 3> *toes, const std::array<float, 3> &facing)
{
    Map *drawn = step_map();
    if (drawn == nullptr)
        return false;
    Map &map = *drawn;
    const Mat back = affine_inverse(room_world);
    const auto into = [&](const std::array<float, 3> &p, float w) { return into_map(back, p, w); };
    if (map.kh1) {
        const std::array<float, 3> stands = into(body, 1.0F), dir = into(facing, 0.0F);
        const Kh1Ground on = kh1_ground(map, stands);
        const std::array<float, 3> foot_at = foot != nullptr ? into(*foot, 1.0F) : stands;
        bool any = false;
        for (const khdays::kh1_steps::Event &e : khdays::kh1_steps::events_of(action))
            any |= kh1_start(map, on, khdays::kh1_steps::event_bits(e.action), e.foot ? foot_at : stands, dir, e.after);
        return any;
    }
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

float light_step()
{
    return (lit_map != nullptr && lit_map->kh1 ? 4.0F : 16.0F) / 128.0F;
}

bool lights_effects()
{
    return lit_map == nullptr || !lit_map->kh1;
}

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
    // from half a metre over its feet (a Days model stands on its origin), KH1's from a metre (sub_1402998A0), in the
    // map's model axes; KH1 keeps an actor's last colour over no face
    const int under = standing_colour(
        *lit_map, {x / kDaysPerKh2, y / kDaysPerKh2 + (lit_map->kh1 ? 100.0F : 50.0F), z / kDaysPerKh2});
    if (under < 0 && lit_map->kh1) {
        rgb[0] = rgb[1] = rgb[2] = 1.0F;
        if (index_out != nullptr)
            *index_out = kNoGroundUnder;
        return true;
    }
    const int index = std::max(under, 0); // (getOnColorTable(.., 0) with none)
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

// KH2's floor level of what stands with its feet at `feet` (Days's world): its colour face's record's second byte
// (getOnPolygonInfo's OnFloorLevel, 0 with none), from half a metre over its feet as light(); -1 when no KH2 map is
// drawn (character_shadow.h khdays_shadow_set_level_at)
int shadow_level_at(const float feet[3])
{
    const unsigned now = khdays_link_frame();
    // (a KH1 room has no floor levels: KH1 takes the faces in the caster's box, sub_1402BD6F0; its pieces' faces carry
    // the port's own mark as their level, and the Doorknob, its ground the door's, lost the floor every other list)
    if (lit_map == nullptr || lit_map->kh1 || map_frame == 0 || now - map_frame > 1U)
        return -1;
    const Mat back = affine_inverse(room_world);
    std::array<float, 3> q{};
    for (std::size_t r = 0; r < 3; ++r)
        q[r] = (back[r] * feet[0] + back[4 + r] * feet[1] + back[8 + r] * feet[2] + back[12 + r]) / kDaysPerKh2;
    q[1] += 50.0F;
    const kh2::CollisionFace *f = color_face_at(*lit_map, q);
    return f != nullptr ? f->level : 0;
}

namespace {

struct FadedAlpha {
    float alpha = 0.0F;
    unsigned frame = 0;
};
std::unordered_map<std::uintptr_t, FadedAlpha> faded_alphas;

} // namespace

// The alpha (of 128) of the light colour what stands with its feet at `feet` takes (its colour face's: OnColor's,
// OBJ+0x8bf), moved toward it by KH2's steps: 16 a channel each KH2 tick (YS::OBJ::move_at_bg 0x46fdb4), at once for
// a new caster or one unseen half a second, as models.cpp's fade_light moves the tint; -1 when no KH2 map is drawn
// (character_shadow.h khdays_shadow_set_light_alpha_of)
float shadow_light_alpha_of(std::uintptr_t owner, const float feet[3])
{
    const unsigned now = khdays_link_frame();
    if (lit_map == nullptr || lit_map->color_faces.empty() || map_frame == 0 || now - map_frame > 1U)
        return -1.0F;
    const Mat back = affine_inverse(room_world);
    std::array<float, 3> q{};
    for (std::size_t r = 0; r < 3; ++r)
        q[r] = (back[r] * feet[0] + back[4 + r] * feet[1] + back[8 + r] * feet[2] + back[12 + r]) / kDaysPerKh2;
    q[1] += lit_map->kh1 ? 100.0F : 50.0F; // (as light())
    const int under = standing_colour(*lit_map, q);
    const int index = std::max(under, 0); // (getOnColorTable(.., 0) with none)
    // (KH1's shadow takes it as KH2's: the actor's +883 / 128, times 64 of 128; sub_1402BD6F0, sub_1402BDA80)
    const float target = static_cast<float>(lit_map->color.on_colors[static_cast<std::size_t>(index)][3]) / 128.0F;
    if (faded_alphas.size() > 1024)
        for (auto it = faded_alphas.begin(); it != faded_alphas.end();)
            it = now - it->second.frame > 600U ? faded_alphas.erase(it) : std::next(it);
    const auto [it, fresh] = faded_alphas.try_emplace(owner);
    FadedAlpha &a = it->second;
    if (under < 0 && lit_map->kh1 && !fresh) { // (KH1 keeps the last over no face)
        a.frame = now;
        return a.alpha;
    }
    const double ticks = static_cast<double>(now - a.frame) * khdays_link_frame_seconds() * 60.0;
    const float step = static_cast<float>(ticks) * light_step();
    a.alpha = fresh || now < a.frame || ticks > 30.0 ? target : a.alpha + std::clamp(target - a.alpha, -step, step);
    a.frame = now;
    return a.alpha;
}

} // namespace khdays::kh2_map
