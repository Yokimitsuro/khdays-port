// A mission world's archive and a room's collision: synthetic archives read and written back byte for byte, trees
// checked, built from faces and walked; collision made from a model; a room
// replaced in a mod and given back. Every file made here.
#include "test.h"

#include "core/rooms/kh2_room_move.h"
#include "core/rooms/room_change.h"
#include "core/rooms/room_collision.h"
#include "core/rooms/room_music.h"
#include "core/rooms/worlds.h"

#include "khdays/assets/gltf_export.h"

#include <cmath>
#include <fstream>
#include <iterator>

using namespace studio;

namespace {

using Bytes = std::vector<std::uint8_t>;

void add16(Bytes& d, std::uint32_t v) {
    d.push_back(static_cast<std::uint8_t>(v & 0xFF));
    d.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}
void add32(Bytes& d, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        d.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF));
}
void put32(Bytes& d, std::size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        d[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF);
}

constexpr std::int32_t kUnit = 4096;  // 1.0 in 20.12

// A flat square face (ground or ceiling) or an upright one (wall), corners in units.
RoomFace face(int x0, int z0, int x1, int z1, int y0 = 0, int y1 = 0) {
    RoomFace f;
    f.corners = 4;
    f.v = {{{x0 * kUnit, y0 * kUnit, z0 * kUnit},
            {x1 * kUnit, y0 * kUnit, z0 * kUnit},
            {x1 * kUnit, y1 * kUnit, z1 * kUnit},
            {x0 * kUnit, y1 * kUnit, z1 * kUnit}}};
    f.bounds = {std::min(x0, x1) * kUnit, std::min(z0, z1) * kUnit, std::max(x0, x1) * kUnit, std::max(z0, z1) * kUnit};
    f.planes[0] = 7;  // stored planes are kept as they are
    return f;
}

NamedRecord named(const char* text) {
    NamedRecord r;
    for (std::size_t i = 0; i < 8 && text[i] != '\0'; ++i)
        r.name[i] = text[i];
    return r;
}

// A room: one ground, two walls, one ceiling, two named records, one 0x18
// record, the tree as built over a 32-unit root.
RoomCollision room() {
    RoomCollision c;
    c.header.assign(0xb0, 0);
    c.header[0x70] = 2;  // the resource flags, kept
    c.records18.assign(0x18, 0x5a);
    RoomFace g = face(-4, -4, 4, 4);
    g.slots[0] = 1;
    g.extra = 0x00137fff;
    c.faces[kGround] = {g};
    RoomFace w = face(-4, -4, 4, -4, 0, 3);
    w.slots[0] = 0;
    c.faces[kWall] = {w, face(4, -4, 4, 4, 0, 3)};
    c.faces[kCeiling] = {face(-2, -2, 2, 2, 3, 3)};
    c.named = {named("nohit"), named("gate01")};
    build_tree(&c, 0, 0, 32 * kUnit, 2 * kUnit);
    return c;
}

// A P2 container of `entries` (each stored as given, none compressed).
Bytes p2(const std::vector<Bytes>& entries) {
    P2File p;
    p.base = 0x200;
    p.head.assign(0x200, 0);
    p.head[0] = 'P';
    p.head[1] = '2';
    p.head[2] = static_cast<std::uint8_t>(entries.size());
    put32(p.head, 0xc, 0x200);
    for (const auto& e : entries) {
        P2Entry entry;
        entry.data = e;
        p.entries.push_back(entry);
    }
    return write_p2(p);
}

// Two rooms: room 0 (id 7) with one link and one object (member 3), its
// collision at 2; room 1 (id 9) with no links, an object at the empty entry 4,
// its collision the empty entry 4.
Bytes room_table() {
    Bytes t;
    t.push_back(2);
    t.push_back(0xff);
    t.push_back(0xff);
    t.push_back(0);
    add32(t, 0x0c);
    add32(t, 0x0c + 0x30);
    // room 0 at 0x0c: header, then its object at +0x24 and its link row at +0x28 (offsets from the room)
    for (const std::uint8_t b : {std::uint8_t{7}, std::uint8_t{1}, std::uint8_t{1}, std::uint8_t{2}})
        t.push_back(b);
    for (int k = 0; k < 4; ++k)
        add32(t, 0);
    add32(t, 0xa000);
    add32(t, 0x32000);
    add32(t, 0x28);  // link rows
    add32(t, 0x24);  // object 0
    add32(t, 0x0380);
    for (const std::uint8_t b : {std::uint8_t{3}, std::uint8_t{1}, std::uint8_t{0}, std::uint8_t{0xff}})
        t.push_back(b);
    add16(t, 0x0003);
    add16(t, 0x0100);
    // room 1 at 0x3c
    for (const std::uint8_t b : {std::uint8_t{9}, std::uint8_t{0}, std::uint8_t{1}, std::uint8_t{4}})
        t.push_back(b);
    for (int k = 0; k < 4; ++k)
        add32(t, 0);
    add32(t, 0);
    add32(t, 0);
    add32(t, 0x24);
    add32(t, 0x24);
    add32(t, 0x0480);
    return t;
}

Bytes gate_models() {
    Bytes g;
    add32(g, 1);
    g.push_back(3);
    g.push_back(0);
    g.push_back(0);
    g.push_back(0);
    for (int part = 0; part < 5; ++part) {
        g.push_back(static_cast<std::uint8_t>(part));
        g.push_back(1);
        add16(g, 0x7fff);
        add32(g, 0);
        for (int b = 0; b < 8; ++b)
            g.push_back(0);
        add32(g, static_cast<std::uint32_t>(part * kUnit));
        add32(g, 0);
        add32(g, static_cast<std::uint32_t>(-part * kUnit));
    }
    return g;
}

}  // namespace

TEST(a_room_collision_reads_back_byte_for_byte) {
    const RoomCollision c = room();
    CHECK(check_tree(c).empty());
    const Bytes data = write_collision(c);
    RoomCollision back;
    std::string why;
    CHECK(parse_collision(data, &back, &why));
    CHECK(back.faces[kGround].size() == 1 && back.faces[kWall].size() == 2 && back.faces[kCeiling].size() == 1);
    CHECK(back.named.size() == 2 && back.named[1].text() == "gate01" && back.records18.size() == 0x18);
    CHECK(back.faces[kGround][0].extra == 0x00137fff && back.faces[kGround][0].planes[0] == 7 &&
          back.header[0x70] == 2);
    CHECK(back.root(2) == 32 * kUnit && back.root(3) == 2 * kUnit);
    CHECK(write_collision(back) == data);
    // the sections as the game lays them: the 0x18 records at 0xb0, the (empty) pointer table and the tree after them
    CHECK(data[0x76] == 1 && data[0x94] == 0xb0 && data[0x98] == 0xc8 && data[0x9c] == 0xc8);
}

TEST(a_world_archive_reads_back_entry_for_entry) {
    const Bytes collision = write_collision(room());
    const Bytes file = p2({room_table(), gate_models(), collision, Bytes(64, 0x11), Bytes()});
    World w;
    std::string why;
    CHECK(parse_world(file, "zz", &w, &why));
    CHECK(w.rooms.size() == 2 && w.gate_models.size() == 1);
    const WorldRoom& r0 = w.rooms[0];
    CHECK(r0.id == 7 && r0.collision_member == 2 && r0.budget == 0xa000);
    CHECK(r0.links.size() == 1 && r0.links[0].key == 3 && r0.links[0].target == 1 && r0.links[0].gate_state == -1 &&
          r0.links[0].flags == 3 && r0.links[0].radius == 0x100);
    CHECK(r0.objects.size() == 1 && r0.objects[0].member == 3 && r0.objects[0].flags == 0x80);
    const WorldRoom& r1 = w.rooms[1];
    CHECK(r1.id == 9 && r1.collision_member == 4 && r1.objects.size() == 1 && r1.objects[0].member == 4);
    CHECK(w.archive.entries[4].data.empty());
    CHECK(w.gate_models[0].key == 3 && w.gate_models[0].parts[2].member == 1 &&
          w.gate_models[0].parts[2].turn == 0x7fff);
    CHECK(w.gate_models[0].parts[2].scale[0] == 2 * kUnit && w.gate_models[0].parts[2].scale[2] == -2 * kUnit);
    // nothing changed: every entry the same
    P2File back;
    CHECK(parse_p2(write_world(w, {}), &back, &why));
    CHECK(back.entries.size() == 5);
    for (std::size_t e = 0; e < back.entries.size(); ++e)
        CHECK(back.entries[e].data == w.archive.entries[e].data);
    // a collision replaced: only that entry differs
    RoomCollision other = room();
    other.faces[kGround][0].slots[0] = 0;
    const Bytes replaced = write_collision(other);
    CHECK(parse_p2(write_world(w, {{2, replaced}}), &back, &why));
    CHECK(back.entries[2].data == replaced && back.entries[3].data == w.archive.entries[3].data);
}

TEST(a_tree_is_built_from_faces_and_walked_as_the_game_walks_it) {
    // 40 small grounds on a grid, a few walls across them: one node holding all, then built
    RoomCollision flat;
    flat.header.assign(0xb0, 0);
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j < 5; ++j)
            flat.faces[kGround].push_back(face(-16 + 4 * i, -10 + 4 * j, -13 + 4 * i, -7 + 4 * j));
    }
    for (int i = 0; i < 6; ++i)
        flat.faces[kWall].push_back(face(-15 + 5 * i, 0, -12 + 5 * i, 0, 0, 2));
    flat.faces[kCeiling].push_back(face(-30, -30, 30, 30, 4, 4));  // across the whole room: stays at the root
    RoomCollision one = flat;
    one.set_root(0, 0, 64 * kUnit, 2 * kUnit);
    RoomNode root;
    root.first = {0, 0, 0};
    one.nodes = {root};
    for (auto& list : one.faces)
        list.back().flags = 0x8000;
    CHECK(check_tree(one).empty());
    RoomCollision built = flat;
    build_tree(&built, 0, 0, 64 * kUnit, 2 * kUnit);
    CHECK(check_tree(built).empty());
    CHECK(built.nodes.size() > 1);
    CHECK(built.nodes[0].first[kCeiling] == 0);  // the big ceiling at the root
    CHECK(compare_walks(one, built).empty());
    // a broken tree is told: a run not closed, a face outside its node, flags wrong
    RoomCollision open = built;
    for (auto& f : open.faces[kGround])
        f.flags = 0;
    CHECK(!check_tree(open).empty());
    RoomCollision flags = built;
    flags.nodes[0].flags = 0;
    CHECK(!check_tree(flags).empty());
    CHECK(!compare_walks(one, flags).empty());
}

namespace {

using Point = std::array<float, 3>;

// Two triangles of a quad whose corners turn counter-clockwise seen from its front.
void quad(CollisionSource* s, Point a, Point b, Point c, Point d, const char* material = "") {
    s->triangles.push_back({a, b, c});
    s->triangles.push_back({a, c, d});
    s->materials.push_back(material);
    s->materials.push_back(material);
}

double area(const RoomFace& f) {
    double sum = 0;
    for (std::size_t i = 1; i + 1 < f.corners; ++i) {
        const double ax = f.v[i][0] - f.v[0][0], az = f.v[i][2] - f.v[0][2];
        const double bx = f.v[i + 1][0] - f.v[0][0], bz = f.v[i + 1][2] - f.v[0][2];
        sum += std::abs(ax * bz - az * bx) / 2;
    }
    return sum / (static_cast<double>(kUnit) * kUnit);
}

}  // namespace

TEST(a_collision_is_made_from_a_model_as_the_game_reads_it) {
    const RoomCollision original = room();
    CollisionRules rules;
    rules.drop_original = {"gate01"};  // here only the model's faces
    CollisionReport report;
    std::string why;

    // one quad -> one ground face of four corners, its plane the game's
    CollisionSource floor;
    quad(&floor, {-3, 0, -3}, {-3, 0, 3}, {3, 0, 3}, {3, 0, -3});
    RoomCollision built;
    CHECK(build_collision(floor, original, rules, &built, &report, &why));
    CHECK(built.faces[kGround].size() == 1 && built.faces[kWall].empty() && built.faces[kCeiling].empty());
    CHECK(built.faces[kGround][0].corners == 4);
    CHECK(built.faces[kGround][0].planes[2] == 0x00 && built.faces[kGround][0].planes[3] == 0x10);  // normal y 4096
    CHECK(check_collision(built, original).empty());
    // (+0x70: the ground kinds its grounds use, here the original's one)
    CHECK(built.records18 == original.records18);
    CHECK(built.header[0x70] == (1U << built.faces[kGround][0].slots[3] & 0xffU));
    // the original's ground kind and last word on the new ground
    CHECK(built.faces[kGround][0].slots[3] == original.faces[kGround][0].slots[3]);
    CHECK(built.faces[kGround][0].extra == 0x00137fff);
    // gate01 is on no face now: said
    bool told = false;
    for (const auto& w : report.warnings)
        told = told || (w.kind == RoomWarning::gate_unplaced && w.args[0] == "gate01");
    CHECK(told);

    // a box seen from outside: its top a ground, its bottom a ceiling, four walls
    CollisionSource box;
    quad(&box, {-2, 4, -2}, {-2, 4, 2}, {2, 4, 2}, {2, 4, -2});
    quad(&box, {-2, 0, -2}, {2, 0, -2}, {2, 0, 2}, {-2, 0, 2});
    quad(&box, {2, 0, -2}, {2, 4, -2}, {2, 4, 2}, {2, 0, 2});
    quad(&box, {-2, 0, -2}, {-2, 0, 2}, {-2, 4, 2}, {-2, 4, -2});
    quad(&box, {-2, 0, 2}, {2, 0, 2}, {2, 4, 2}, {-2, 4, 2});
    quad(&box, {-2, 0, -2}, {-2, 4, -2}, {2, 4, -2}, {2, 0, -2});
    CHECK(build_collision(box, original, rules, &built, &report, &why));
    CHECK(built.faces[kGround].size() == 1 && built.faces[kWall].size() == 4 && built.faces[kCeiling].size() == 1);
    for (const auto& list : built.faces) {
        for (const auto& f : list)
            CHECK(f.corners == 4);
    }
    CHECK(check_collision(built, original).empty());

    // a flat hexagon -> convex pieces of at most four corners covering it
    CollisionSource hexagon;
    Point h[6];
    for (int i = 0; i < 6; ++i) {
        const float a = -static_cast<float>(i) * 3.14159265f / 3.0f;  // clockwise in x/z: counter-clockwise from above
        h[i] = {4.0f * std::cos(a), 1.0f, 4.0f * std::sin(a)};
    }
    for (int i = 1; i + 1 < 6; ++i) {
        hexagon.triangles.push_back({h[0], h[i], h[i + 1]});
        hexagon.materials.push_back("");
    }
    CHECK(build_collision(hexagon, original, rules, &built, &report, &why));
    CHECK(built.faces[kWall].empty() && built.faces[kCeiling].empty());
    CHECK(built.faces[kGround].size() == 2);
    double total = 0;
    for (const auto& f : built.faces[kGround])
        total += area(f);
    CHECK(std::abs(total - 6 * 16 * std::sqrt(3.0) / 4) < 0.01);
    CHECK(check_collision(built, original).empty());

    // a slope past the ground limit is a wall, one below it a ground
    CollisionSource steep, gentle;
    const float rise80 = 4.0f * std::tan(80.0f * 3.14159265f / 180.0f),
                rise70 = 4.0f * std::tan(70.0f * 3.14159265f / 180.0f);
    quad(&steep, {0, 0, -2}, {0, 0, 2}, {4, rise80, 2}, {4, rise80, -2});
    quad(&gentle, {0, 0, -2}, {0, 0, 2}, {4, rise70, 2}, {4, rise70, -2});
    CHECK(build_collision(steep, original, rules, &built, &report, &why));
    CHECK(built.faces[kWall].size() == 1 && built.faces[kGround].empty());
    CHECK(build_collision(gentle, original, rules, &built, &report, &why));
    CHECK(built.faces[kGround].size() == 1);
}

TEST(a_big_wall_is_cut_to_fit_the_games_wall_test) {
    // a wall of 30 by 30 units (tt07's): whole, Tri_SqrDistToPoint's 32-bit det wraps and an enemy's wall test misses
    // it; cut, every triangle the game takes of its faces (v0 v1 v2, v0 v2 v3) fits within a sixteenth of 2^31
    const RoomCollision original = room();
    CollisionRules rules;
    rules.drop_original = {"gate01"};
    CollisionSource wall;
    quad(&wall, {0, 0, -27.6f}, {0, 30, -27.6f}, {0, 30, 2.64f}, {0, 0, 2.64f});
    quad(&wall, {-15, 0, -15}, {-15, 0, 15}, {15, 0, 15}, {15, 0, -15});  // a ground as big: left whole
    RoomCollision built;
    CollisionReport report;
    std::string why;
    CHECK(build_collision(wall, original, rules, &built, &report, &why));
    CHECK(built.faces[kGround].size() == 1);
    CHECK(built.faces[kWall].size() > 2);
    const auto det = [](const RoomFace& f, std::size_t b, std::size_t c) {
        double e0[3], e1[3];
        for (std::size_t k = 0; k < 3; ++k) {
            e0[k] = static_cast<double>(f.v[b][k]) - f.v[0][k];
            e1[k] = static_cast<double>(f.v[c][k]) - f.v[0][k];
        }
        const double a00 = (e0[0] * e0[0] + e0[1] * e0[1] + e0[2] * e0[2]) / 4096,
                     a11 = (e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2]) / 4096,
                     a01 = (e0[0] * e1[0] + e0[1] * e1[1] + e0[2] * e1[2]) / 4096;
        return std::abs(a00 * a11 - a01 * a01) / 4096;
    };
    double total = 0;  // the pieces' own area (each fan triangle's, a unit 4096)
    for (const auto& f : built.faces[kWall]) {
        for (std::size_t c = 2; c < f.corners; ++c) {
            CHECK(det(f, c - 1, c) <= 134217728.0);
            double e0[3], e1[3];
            for (std::size_t k = 0; k < 3; ++k) {
                e0[k] = (static_cast<double>(f.v[c - 1][k]) - f.v[0][k]) / kUnit;
                e1[k] = (static_cast<double>(f.v[c][k]) - f.v[0][k]) / kUnit;
            }
            total += std::sqrt(std::pow(e0[1] * e1[2] - e0[2] * e1[1], 2) + std::pow(e0[2] * e1[0] - e0[0] * e1[2], 2) +
                               std::pow(e0[0] * e1[1] - e0[1] * e1[0], 2)) /
                     2;
        }
    }
    CHECK(std::abs(total - 30.0 * 30.24) < 0.05);
    // every piece from the wall's own two triangles (0 and 1), none from the ground's
    for (const auto& from : report.face_triangles[kWall]) {
        CHECK(!from.empty());
        for (const std::size_t t : from)
            CHECK(t < 2);
    }
    CHECK(check_collision(built, original).empty());
}

TEST(a_faces_first_corners_give_the_game_its_normal) {
    // the game's normal (RoomPoly_BuildPlanes: v1 - v0 cross v2 - v0, each term (+ 0x800) >> 12) of a quad whose first
    // three corners lie nearly on a line is none: the floor walked through (the Bizarre Room's, wd_aw#15)
    const RoomCollision original = room();
    CollisionRules rules;
    rules.drop_original = {"gate01"};
    const auto at = [](int x, int z) { return Point{2.0f + x / 4096.0f, 0.0f, z / 4096.0f}; };
    const Point a = at(0, 0), b = at(-2000, -3001), c = at(-4001, -6003), d = at(-4001, -3001);
    // (a b d) and (b c d), joined across b-d into (a b c d): a, b and c 1001 / 4096^2 off a line
    CollisionSource floor;
    floor.triangles = {{a, b, d}, {b, c, d}};
    floor.materials = {"", ""};
    RoomCollision built;
    CollisionReport report;
    std::string why;
    CHECK(build_collision(floor, original, rules, &built, &report, &why));
    CHECK(built.faces[kGround].size() == 1 && built.faces[kGround][0].corners == 4);
    for (const auto& f : built.faces[kGround]) {
        std::int64_t e0[3], e1[3];
        for (std::size_t k = 0; k < 3; ++k) {
            e0[k] = std::int64_t{f.v[1][k]} - f.v[0][k];
            e1[k] = std::int64_t{f.v[2][k]} - f.v[0][k];
        }
        const std::int64_t x = (e0[1] * e1[2] - e0[2] * e1[1] + 0x800) >> 12,
                           y = (e0[2] * e1[0] - e0[0] * e1[2] + 0x800) >> 12,
                           z = (e0[0] * e1[1] - e0[1] * e1[0] + 0x800) >> 12;
        CHECK(y > 0 && x == 0 && z == 0);
    }
    CHECK(std::abs(area(built.faces[kGround][0]) - 0.5 * 12012003 / (4096.0 * 4096)) < 1e-6);  // both triangles'
}

TEST(a_ground_takes_the_colour_of_the_original_ground_under_it) {
    // the colour a character on it is drawn in: the original ground under the new one's middle, not the one whose own
    // middle is nearest (a small dark hearth beside a big floor gave the floor before the hearth its shade)
    RoomCollision original = room();
    RoomFace hearth = face(5, 5, 6, 6);
    hearth.extra = 0x00120421;
    original.faces[kGround].push_back(hearth);
    build_tree(&original, 0, 0, 32 * kUnit, 2 * kUnit);
    CollisionRules rules;
    rules.drop_original = {"gate01"};
    CollisionSource floor;
    quad(&floor, {2, 0, 2}, {2, 0, 4}, {4, 0, 4}, {4, 0, 2});  // its middle (3, 3): 3.5 from the hearth's, 4.2 from
                                                               // the floor's, on the floor
    quad(&floor, {5.25f, 0, 5.25f}, {5.25f, 0, 5.75f}, {5.75f, 0, 5.75f}, {5.75f, 0, 5.25f});  // on the hearth
    RoomCollision built;
    CollisionReport report;
    std::string why;
    CHECK(build_collision(floor, original, rules, &built, &report, &why));
    CHECK(built.faces[kGround].size() == 2);
    for (const auto& f : built.faces[kGround])
        CHECK(f.extra == (f.v[0][0] < 5 * kUnit ? 0x00137fffu : 0x00120421u));
}

TEST(the_original_gates_stay_where_no_new_face_takes_them) {
    const RoomCollision original = room();
    CollisionSource floor;
    quad(&floor, {-3, 0, -3}, {-3, 0, 3}, {3, 0, 3}, {3, 0, -3});
    RoomCollision built;
    CollisionReport report;
    std::string why;
    CHECK(build_collision(floor, original, CollisionRules{}, &built, &report, &why));
    // gate01's ground copied as the game had it, beside the new one; said
    CHECK(built.faces[kGround].size() == 2);
    int kept = 0;
    for (std::size_t j = 0; j < built.faces[kGround].size(); ++j) {
        const RoomFace& f = built.faces[kGround][j];
        if (f.slots[0] == 1) {
            ++kept;
            CHECK(f.v == original.faces[kGround][0].v && f.extra == original.faces[kGround][0].extra);
            CHECK(report.face_triangles[kGround][j].empty());
        } else {
            CHECK(report.face_triangles[kGround][j] == std::vector<std::size_t>({0, 1}));
        }
    }
    CHECK(kept == 1);
    bool said = false;
    for (const auto& w : report.warnings)
        said = said || (w.kind == RoomWarning::name_kept && w.args[0] == "gate01");
    CHECK(said);
    CHECK(check_collision(built, original).empty());
    // a marker moved lands where it was put
    CollisionRules rules;
    rules.drop_original = {"gate01"};
    const auto before = markers(original);
    CHECK(before.size() == 1);
    rules.markers[before[0].name] = {kUnit, 0, -kUnit, 16384};
    CHECK(build_collision(floor, original, rules, &built, &report, &why));
    const auto after = markers(built);
    CHECK((after.size() == 1 && after[0].place == std::array<std::int32_t, 3>{kUnit, 0, -kUnit} &&
           after[0].extra == 16384));
    for (const auto& w : report.warnings)
        CHECK(w.kind != RoomWarning::marker_floating);  // over the new floor
}

TEST(the_original_faces_asked_for_are_kept_beside_the_new_ones) {
    RoomCollision original = room();
    RoomFace fence = face(2, -2, 2, 2, 0, 3);  // an upright wall at x 2 named nohit
    fence.v = {{{2 * kUnit, 0, -2 * kUnit},
                {2 * kUnit, 0, 2 * kUnit},
                {2 * kUnit, 3 * kUnit, 2 * kUnit},
                {2 * kUnit, 3 * kUnit, -2 * kUnit}}};
    fence.slots[1] = 0;
    original.faces[kWall][1] = fence;
    build_tree(&original, 0, 0, 32 * kUnit, 2 * kUnit);
    CollisionSource floor;
    quad(&floor, {-3, 0, -3}, {-3, 0, 3}, {3, 0, 3}, {3, 0, -3});
    CollisionRules rules;
    rules.drop_original = {"gate01"};
    rules.keep_faces = {{kWall, 1}, {kWall, 1}};
    RoomCollision built;
    CollisionReport report;
    std::string why;
    CHECK(build_collision(floor, original, rules, &built, &report, &why));
    int kept = 0;
    for (const RoomFace& f : built.faces[kWall])
        kept += f.v == original.faces[kWall][1].v && f.slots == original.faces[kWall][1].slots ? 1 : 0;
    CHECK(kept == 1);  // copied once, as the game has it
    CHECK(check_collision(built, original).empty());
    rules.keep_faces = {{kWall, 2}};  // a face the room does not have
    CHECK(!build_collision(floor, original, rules, &built, &report, &why));
}

TEST(a_rooms_places_keep_their_plan_and_their_height_over_the_maps_ground) {
    using khdays::assets::days::GroundTriangles;
    using khdays::assets::days::RoomMove;
    RoomMove move;
    // the room's ground flat at 0; the map's a slope rising 0.5 a unit eastwards, and a roof at 6 over it
    const GroundTriangles room = {{{{-20, 0, -20}, {20, 0, -20}, {20, 0, 20}}},
                                  {{{-20, 0, -20}, {20, 0, 20}, {-20, 0, 20}}}};
    GroundTriangles map = {{{{-20, -10, -20}, {20, 10, -20}, {20, 10, 20}}},
                           {{{-20, -10, -20}, {20, 10, 20}, {-20, -10, 20}}},
                           {{{-20, 6, -20}, {20, 6, -20}, {20, 6, 20}}},
                           {{{-20, 6, -20}, {20, 6, 20}, {-20, 6, 20}}}};
    CHECK(move.apply({2, 1, 3}) == (std::array<double, 3>{2, 1, 3}));  // no grounds: as it is
    move.set_grounds(room, map);
    const auto stands = move.apply({2, 0, 3});  // on the ground: on the map's slope there
    CHECK(stands[0] == 2 && stands[2] == 3 && std::fabs(stands[1] - 1.0) < 1e-6);
    CHECK(std::fabs(move.apply({2, 1.5, 3})[1] - 2.5) < 1e-6);  // 1.5 over it: 1.5 over the slope, not snapped
    // hanging (over 2 up): its own height whatever the slope under it, but 2 over the slope at least
    CHECK(std::fabs(move.apply({2, 5, 3})[1] - 5.0) < 1e-6);
    CHECK(std::fabs(move.apply({8, 2.5, 3})[1] - 6.0) < 1e-6);
    // standing: no higher over it than asked, a point lower kept as it is
    CHECK(std::fabs(move.apply_standing({2, 0.3, 3}, 0.06)[1] - 1.06) < 1e-6);
    CHECK(move.apply_standing({2, 0.02, 3}, 0.06) == move.apply({2, 0.02, 3}));
    // a place put on the map by hand comes back to it from the room's point the editor stores
    for (const std::array<double, 3> on_map :
         {std::array<double, 3>{1.0, 0.5 * 1.0, 2.0}, {-4.0, -2.0 + 1.2, 6.0}, {-4.0, 3.9, 6.0}}) {
        const auto there = move.apply(move.unapply_grounded(on_map));
        CHECK(std::fabs(there[0] - on_map[0]) < 1e-4 && std::fabs(there[1] - on_map[1]) < 1e-4 &&
              std::fabs(there[2] - on_map[2]) < 1e-4);
    }
    CHECK(move.apply({30, 0, 3}) == (std::array<double, 3>{30, 0, 3}));  // past every ground: as it is
    // a point put on the map by hand goes exactly there and comes back; a point beside it moves as before
    const auto beside = move.apply({4.01, 2.0, 5.0});
    move.set_places({{{4.0, 2.0, 5.0}, {7.0, 1.25, -3.0}}});
    CHECK(move.apply({4.0, 2.0, 5.0}) == (std::array<double, 3>{7.0, 1.25, -3.0}));
    CHECK(move.unapply_grounded({7.0, 1.25, -3.0}) == (std::array<double, 3>{4.0, 2.0, 5.0}));
    CHECK(move.apply({4.01, 2.0, 5.0}) == beside);

    // a plate lying on the map's floor is stood on; a ground under furniture (a table's foot 0.24 up under its top at
    // 0.64: the miniature's table cylinder and examine point) is not
    RoomMove table;
    const auto square = [](double y, double half) {
        return GroundTriangles{{{{-half, y, -half}, {half, y, -half}, {half, y, half}}},
                               {{{-half, y, -half}, {half, y, half}, {-half, y, half}}}};
    };
    GroundTriangles under = square(0, 20), plate = square(0, 20);
    for (const auto& t : square(0.239, 0.3))
        under.push_back(t), plate.push_back(t);
    for (const auto& t : square(0.64, 0.6))
        under.push_back(t);
    table.set_grounds(square(0, 20), under);
    CHECK(std::fabs(table.apply({0, 0.739, 0})[1] - 0.739) < 1e-6);
    table.set_grounds(square(0, 20), plate);
    CHECK(std::fabs(table.apply({0, 0.0, 0})[1] - 0.239) < 1e-6);
}

TEST(a_moved_group_turns_about_its_from_point_and_lands_on_its_to_point) {
    using khdays::assets::days::GroupMove;
    using khdays::assets::days::parse_group_move;
    GroupMove m;
    CHECK(parse_group_move(" 1  -0.15 9 -15.9  18 4 21.3  180", &m));
    CHECK(m.group == 1);
    // `from` lands on `to`; a point a unit east and in front of it ends a unit west and behind (turned half round)
    const auto at = m.apply({-0.15, 9.0, -15.9});
    CHECK(std::fabs(at[0] - 18.0) < 1e-9 && std::fabs(at[1] - 4.0) < 1e-9 && std::fabs(at[2] - 21.3) < 1e-9);
    const auto east = m.apply({0.85, 10.0, -14.9});
    CHECK(std::fabs(east[0] - 17.0) < 1e-9 && std::fabs(east[1] - 5.0) < 1e-9 && std::fabs(east[2] - 20.3) < 1e-9);
    const auto n = m.turned({0.0, 0.0, 1.0});
    CHECK(std::fabs(n[2] + 1.0) < 1e-9);
    // a missing number or a group past 63 is no move
    CHECK(!parse_group_move("1 0 0 0 1 1 1", &m));
    CHECK(!parse_group_move("64 0 0 0 1 1 1 0", &m));
}

TEST(a_warp_keeps_to_its_heights_and_a_whole_part_to_its_pictures) {
    using khdays::assets::days::MapWarp;
    using khdays::assets::days::StretchWhole;
    MapWarp w;
    CHECK(khdays::assets::days::parse_map_warp("z x 25 27 0 -2 -2 0 3 4 4 y -1 13", &w));
    CHECK(w.knots.size() == 3 && w.y_lo == -1.0 && w.y_hi == 13.0);
    // within the slab and under 13 remapped; over it (a vault) or outside the slab left
    CHECK(std::fabs(w.apply({26.0, 5.0, -1.0})[2] - 0.5) < 1e-9);
    CHECK(w.apply({26.0, 14.0, -1.0})[2] == -1.0 && w.apply({20.0, 5.0, -1.0})[2] == -1.0);
    CHECK(!w.cut && khdays::assets::days::parse_map_warp("z x 25 27 0 -2 -2 4 4 y -1 13 cut", &w) && w.cut);
    CHECK(!khdays::assets::days::parse_map_warp("z x 25 27 0 -2 -2 0 3 4 y -1 13", &w));  // a knot's half
    CHECK(!khdays::assets::days::parse_map_warp("z x 25 27 0 -2 -2 0 3 y -1", &w));       // a height missing
    // `tex`: only those pictures' triangles, the collision leaving it; `tex not`: all but those, the collision taking it
    MapWarp only, but;
    CHECK(khdays::assets::days::parse_map_warp("z x 25 27 0 -2 -2 4 4 y -1 13 tex 22 cut", &only) && only.cut);
    CHECK(only.drawing_only() && only.takes(22) && !only.takes(4) && only.y_hi == 13.0);
    CHECK(khdays::assets::days::parse_map_warp("z x 25 27 0 -2 -2 4 4 tex not 4 25", &but) && !but.drawing_only());
    CHECK(!but.takes(4) && !but.takes(25) && but.takes(22));
    CHECK(!khdays::assets::days::parse_map_warp("z x 25 27 0 -2 -2 4 4 tex", &w));      // no picture named
    CHECK(!khdays::assets::days::parse_map_warp("z x 25 27 0 -2 -2 4 4 tex not", &w));  // nor here
    // a rise: the heights moved, none at its ends, fading past its slab; a floor across a knot cut there
    MapWarp r;
    CHECK(khdays::assets::days::parse_map_rise("z x 0 10 4 2 0 6 -1 10 0 y -5 -3", &r) && r.rise && r.cut);
    CHECK(std::fabs(r.apply({5.0, -4.0, 4.0})[1] + 4.5) < 1e-9 && r.apply({5.0, -4.0, 4.0})[2] == 4.0);
    CHECK(std::fabs(r.apply({12.0, -4.0, 6.0})[1] + 4.5) < 1e-9 && r.apply({5.0, -4.0, 11.0})[1] == -4.0);
    CHECK(r.apply({5.0, 0.0, 6.0})[1] == 0.0);
    const auto parts = r.pieces({{{0.0F, -4.0F, 0.0F}, {10.0F, -4.0F, 0.0F}, {0.0F, -4.0F, 8.0F}}});
    double area = 0.0;
    for (const auto& p : parts) {
        area += 0.5 * std::fabs((p[1][0] - p[0][0]) * (p[2][2] - p[0][2]) - (p[2][0] - p[0][0]) * (p[1][2] - p[0][2]));
        for (const double knot : {2.0, 6.0}) {
            const auto [lo, hi] = std::minmax({p[0][2], p[1][2], p[2][2]});
            CHECK(hi <= knot + 1e-3 || lo >= knot - 1e-3);
        }
    }
    CHECK(parts.size() > 1 && std::fabs(area - 40.0) < 1e-3);
    CHECK(r.pieces({{{0.0F, -4.0F, 0.0F}, {10.0F, 0.0F, 0.0F}, {0.0F, -4.0F, 8.0F}}}).size() == 1);  // a wall
    // a floor (`at_fade`) cut where any warp's weight fades (a corner on a neighbour's edge, a T, kept on it)
    MapWarp fade;
    CHECK(khdays::assets::days::parse_map_warp("x z -10 -5 1 -4 -4 4 6", &fade) && !fade.rise);
    const auto faded = fade.pieces({{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -8.0F}, {2.0F, 0.0F, -8.0F}}}, true);
    double faded_area = 0.0;
    for (const auto& p : faded) {
        faded_area +=
            0.5 * std::fabs((p[1][0] - p[0][0]) * (p[2][2] - p[0][2]) - (p[2][0] - p[0][0]) * (p[1][2] - p[0][2]));
        for (const double bound : {-5.0, -4.0}) {
            const auto [lo, hi] = std::minmax({p[0][2], p[1][2], p[2][2]});
            CHECK(hi <= bound + 1e-3 || lo >= bound - 1e-3);
        }
    }
    CHECK(faded.size() > 1 && std::fabs(faded_area - 8.0) < 1e-3);
    CHECK(fade.pieces({{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -3.0F}, {2.0F, 0.0F, -3.0F}}}, true).size() ==
          1);                                                                                          // not reached
    CHECK(fade.pieces({{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -8.0F}, {2.0F, 0.0F, -8.0F}}}).size() == 1);  // not a floor
    // pins: each place put where it says, the plan's sides kept (eased over 2), nothing two past them nor over the heights
    MapWarp pins;
    CHECK(khdays::assets::days::parse_map_pins("-10 -10 10 10 2 y -1 13 0 0 1 2 5 0 5 1 0 5 -1 5 -5 -5 -5 -5", &pins));
    CHECK(pins.pins.size() == 4 && pins.y_hi == 13.0 && !pins.drawing_only());
    const auto put = pins.apply({5.0, 3.0, 0.0});
    CHECK(std::fabs(put[0] - 5.0) < 1e-9 && put[1] == 3.0 && std::fabs(put[2] - 1.0) < 1e-9);
    CHECK(std::fabs(pins.apply({0.0, 0.0, 0.0})[0] - 1.0) < 1e-9 && pins.apply({0.0, 14.0, 0.0})[0] == 0.0);
    CHECK(pins.apply({10.0, 0.0, 3.0})[0] == 10.0 && pins.apply({3.0, 0.0, -10.0})[2] == -10.0);
    CHECK(pins.apply({13.0, 0.0, 13.0})[0] == 13.0 && pins.apply({13.0, 0.0, 13.0})[2] == 13.0);
    CHECK(pins.pieces({{{0.0F, 0.0F, 0.0F}, {5.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 5.0F}}}, true).size() == 1);  // uncut
    CHECK(!khdays::assets::days::parse_map_pins("-10 -10 10 10 2 0 0 1 2 5 0 5 1", &pins));                // two pins
    CHECK(!khdays::assets::days::parse_map_pins("-10 -10 10 10 2 0 0 1 2 1 0 2 1 2 0 3 1", &pins));  // on one line
    CHECK(!khdays::assets::days::parse_map_pins("-10 -10 10 10 2 0 0 1 2 5 0 5 1 0 5 -1", &pins));   // a half pin
    khdays::assets::days::MapStretch line;
    CHECK(khdays::assets::days::parse_map_stretch("-16.5 -5.39", &line));
    for (const double x : {-20.0, -16.5, -10.0})
        CHECK(std::fabs(line.undo(line.apply(x)) - x) < 1e-9);
    // `over`: evenly over that much past the line, all of it beyond
    for (const char* words : {"z 17 6.5 over 8", "z 17 -6.5 over 8"}) {
        CHECK(khdays::assets::days::parse_map_stretch(words, &line) && line.axis == 2 && line.over == 8.0);
        const double side = line.by < 0.0 ? -1.0 : 1.0;
        CHECK(line.apply(17.0 - side) == 17.0 - side);
        CHECK(std::fabs(line.apply(17.0 + side * 4.0) - 17.0 - side * 7.25) < 1e-9);
        CHECK(std::fabs(line.apply(17.0 + side * 9.0) - 17.0 - side * 15.5) < 1e-9);
        for (const double z : {10.0, 14.0, 17.0, 20.0, 26.0})
            CHECK(std::fabs(line.undo(line.apply(z)) - z) < 1e-9);
    }
    // `squeeze`: that stretch of the map shorter by `by`, what lies past it moved back
    for (const char* words : {"z 17 2 over 8 squeeze drawn", "z 17 -2 over 8 squeeze"}) {
        CHECK(khdays::assets::days::parse_map_stretch(words, &line) && line.squeeze && line.over == 8.0);
        const double side = line.by < 0.0 ? -1.0 : 1.0;
        CHECK(line.apply(17.0 - side) == 17.0 - side);
        CHECK(std::fabs(line.apply(17.0 + side * 4.0) - 17.0 - side * 3.0) < 1e-9);
        CHECK(std::fabs(line.apply(17.0 + side * 9.0) - 17.0 - side * 7.0) < 1e-9);
        for (const double z : {10.0, 14.0, 17.0, 20.0, 26.0})
            CHECK(std::fabs(line.undo(line.apply(z)) - z) < 1e-9);
    }
    CHECK(!khdays::assets::days::parse_map_stretch("z 17 8 over 8 squeeze", &line));
    CHECK(!khdays::assets::days::parse_map_stretch("z 17 2 squeeze", &line));
    CHECK(!khdays::assets::days::parse_map_stretch("z 17 6.5 over", &line));
    CHECK(!khdays::assets::days::parse_map_stretch("z 17 6.5 for 8", &line));
    StretchWhole s;
    CHECK(khdays::assets::days::parse_stretch_whole("0 0 0 1 1 1 tex 16 20 at 0.5 2", &s));
    CHECK(s.textures.size() == 2 && s.takes(20) && !s.takes(1) && s.follows && s.at[1] == 2.0);
    CHECK(khdays::assets::days::parse_stretch_whole("0 0 0 1 1 1", &s) && s.takes(1));
    CHECK(!s.faces && khdays::assets::days::parse_stretch_whole("0 0 0 1 1 1 faces", &s) && s.faces);
    CHECK(khdays::assets::days::parse_stretch_whole("0 0 0 9 9 9 tex 28 30 each about 2 18 5 24", &s) && s.each);
    CHECK(s.about.size() == 2 && s.textures.size() == 2);
    CHECK(s.about[1][1] == 24.0);
    CHECK(!khdays::assets::days::parse_stretch_whole("0 0 0 1 1 1 tex 28 each about 2", &s));
    CHECK(!khdays::assets::days::parse_stretch_whole("0 0 0 1 1 1 tex 28 each near 2 3", &s));
    CHECK(khdays::assets::days::parse_stretch_whole("0 0 0 1 1 1 tex 28 each", &s) && s.about.empty());
    CHECK(!khdays::assets::days::parse_stretch_whole("0 0 0 1 1 1 tex", &s));
    CHECK(!khdays::assets::days::parse_stretch_whole("0 0 0 1 1 1 near 1 2", &s));
}

TEST(a_map_frame_puts_the_map_in_the_room_and_reads_back_from_its_line) {
    using khdays::assets::days::MapFrame;
    // a frame of its own: each axis scaled, then rolled, pitched and turned, then moved
    MapFrame f;
    f.scale = {2.0, 0.5, 1.0};
    f.turn = {90.0, 0.0, 0.0};
    f.shift = {1.0, 2.0, 3.0};
    const auto q = f.apply({1.0, 4.0, 0.0});  // scaled (2, 2, 0), turned a quarter about y: x' = z, z' = -x
    CHECK(std::fabs(q[0] - 1.0) < 1e-9 && std::fabs(q[1] - 4.0) < 1e-9 && std::fabs(q[2] - 1.0) < 1e-9);
    MapFrame read;
    const std::string line = khdays::assets::days::map_frame_line(f);
    CHECK(line.rfind("map_frame ", 0) == 0);
    CHECK(khdays::assets::days::parse_map_frame(line.substr(10), &read));
    CHECK(read.scale == f.scale && read.turn == f.turn && read.shift == f.shift);
    CHECK(!khdays::assets::days::parse_map_frame("1 0 1 0 0 0 0 0 0", &read));  // a scale of 0
}

TEST(a_drawn_only_maps_settings_are_found_by_the_rooms_models_and_take_their_frame_after_room_frame) {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "khdays_drawn_only_map_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    const fs::path mdl = root / "HD PACK" / "graphics" / "mi" / "wd" / "wd_tt#47" / "mdl";
    fs::create_directories(mdl);
    std::ofstream(mdl / "tt_95_1.kh2map.txt", std::ios::binary)
        << "# a note\nmap kh2map/tt08.map\ngroups 67\nroom_frame 0.855548 -0.158 0.3582 -0.0450 0.2865\nglow\n";
    const std::vector<Mod> mods{{"HD PACK", root / "HD PACK"}};
    Kh2RoomSettings s;
    std::string why;
    CHECK(!find_kh2_room_settings(mods, "tt", 49, &s, &why) && why.empty());  // no collision settings
    CHECK(!find_kh2_drawn_settings(mods, "tt", {46}, &s, &why) && why.empty());
    CHECK(find_kh2_drawn_settings(mods, "tt", {45, 47}, &s, &why));
    CHECK(s.drawn_only && s.has_room_frame && s.map == "kh2map/tt08.map" && s.groups == 0x67);
    CHECK(std::fabs(s.room_frame[0] - 0.855548) < 1e-9 && std::fabs(s.room_frame[4] - 0.2865) < 1e-9);
    // its frame: the room_frame undone until a map_frame is saved, which goes right after room_frame
    khdays::assets::days::MapFrame f = kh2_room_frame(s);
    CHECK(std::fabs(f.scale[0] - 1.0 / 0.855548) < 1e-9);
    f.scale = {1.1, 1.2, 1.3};
    CHECK(write_kh2_room_frame(s, f, &why));
    Kh2RoomSettings again;
    CHECK(find_kh2_drawn_settings(mods, "tt", {47}, &again, &why) && again.has_frame);
    CHECK(again.frame.scale == f.scale && kh2_room_frame(again).scale == f.scale);
    const std::string text = kh2_room_settings_with_frame(again, f);
    const auto at_room = text.find("room_frame 0.855548"), at_frame = text.find("map_frame ");
    CHECK(at_room != std::string::npos && at_frame > at_room && at_frame < text.find("glow"));
    CHECK(text.find("in place of room_frame") != std::string::npos);
    fs::remove_all(root, ec);
}

TEST(names_given_to_a_model_land_in_their_slots) {
    const RoomCollision original = room();
    CollisionRules rules;
    rules.names_by_material["stone"] = {"slide"};
    rules.names_by_triangle[0] = {"gate01"};
    rules.names_by_triangle[1] = {"gate01"};
    CollisionSource s;
    quad(&s, {-3, 0, -3}, {-3, 0, 3}, {3, 0, 3}, {3, 0, -3}, "stone");  // triangles 0, 1: gate01 and slide
    quad(&s, {3, 0, -3}, {3, 0, 3}, {9, 0, 3}, {9, 0, -3}, "stone");    // slide only: not joined with the gate's
    RoomCollision built;
    CollisionReport report;
    std::string why;
    CHECK(build_collision(s, original, rules, &built, &report, &why));
    CHECK(built.faces[kGround].size() == 2);
    // every name the room had, and the new one after them
    CHECK(built.named.size() == 3 && built.named[2].text() == "slide");
    int gates = 0, slides = 0;
    for (const auto& f : built.faces[kGround]) {
        if (f.slots[0] == 1)
            ++gates;  // gate01 is the room's second record
        if (f.slots[1] == 2)
            ++slides;
    }
    CHECK(gates == 1 && slides == 2);
    for (const auto& w : report.warnings)
        CHECK(w.kind != RoomWarning::gate_unplaced);
    CHECK(check_collision(built, original).empty());
    // a face given three names besides a gate is refused, the triangle named
    rules.names_by_material["stone"] = {"slide", "nohit", "nocam"};
    CHECK(!build_collision(s, original, rules, &built, &report, &why));
    CHECK(why.find("triangle") != std::string::npos);
}

TEST(a_material_named_as_the_export_names_it_gives_its_surface_tags) {
    const RoomCollision original = room();
    CollisionSource s;
    quad(&s, {-3, 0, -3}, {-3, 0, 3}, {3, 0, 3}, {3, 0, -3}, "ground nohit slide");  // both tags
    quad(&s, {3, 0, -3}, {3, 0, 3}, {9, 0, 3}, {9, 0, -3}, "wall gate06 brick");     // neither a tag: none
    quad(&s, {9, 0, -3}, {9, 0, 3}, {15, 0, 3}, {15, 0, -3}, "nohit");               // no list word: none
    CollisionRules rules;
    rules.drop_original = {"gate01"};  // (else the room's gate ground is copied in)
    RoomCollision built;
    CollisionReport report;
    std::string why;
    CHECK(build_collision(s, original, rules, &built, &report, &why));
    CHECK(built.faces[kGround].size() == 3);  // the list still by its facing: "wall" names it, it faces up
    // the room's own nohit (record 0) taken, slide added after its records
    CHECK(built.named.size() == 3 && built.named[2].text() == "slide");
    int tagged = 0, plain = 0;
    for (const auto& f : built.faces[kGround]) {
        if (f.slots[1] == 0 && f.slots[2] == 2)
            ++tagged;
        if (f.slots[1] == 0xff && f.slots[2] == 0xff)
            ++plain;
    }
    CHECK(tagged == 1 && plain == 2);
    CHECK(check_collision(built, original).empty());
}

TEST(a_wide_room_keeps_its_tree_within_the_walk) {
    // tiny grounds over 400 units: the tree stops at the eighth level
    CollisionSource s;
    for (int i = 0; i < 100; ++i) {
        for (int j = 0; j < 100; ++j) {
            const float x = -200.0f + 4.0f * static_cast<float>(i), z = -200.0f + 4.0f * static_cast<float>(j);
            quad(&s, {x, 0, z}, {x, 0, z + 1}, {x + 1, 0, z + 1}, {x + 1, 0, z});
        }
    }
    RoomCollision built;
    CollisionReport report;
    std::string why;
    CHECK(build_collision(s, room(), CollisionRules{}, &built, &report, &why));
    CHECK(built.root(2) >= 400 * kUnit && built.root(2) / built.root(3) <= 128);
    CHECK(check_tree(built).empty());
    CHECK(check_collision(built, room()).empty());
    // more than the game's largest room: said, not refused
    bool told = false;
    for (const auto& w : report.warnings)
        told = told || w.kind == RoomWarning::too_big;
    CHECK(told == (report.bytes > kLargestShippedCollision));
}

TEST(a_room_change_reads_back_as_written) {
    RoomReplacement r;
    r.world = "tt";
    r.room = 3;
    r.model = "my room.glb";
    r.collision = "walls.gltf";
    r.place.scale = 2.5f;
    r.place.turn = {0, 90, 0};
    r.place.move = {1.5f, -2, 3};
    r.ground_limit = 0.5f;
    r.objects[7] = ObjectUse::keep;
    r.objects[8] = ObjectUse::hide;
    r.drop_original = {"col_wall01"};
    r.markers["pent06_0"] = {-4096, 410, -3277, 16384};
    r.gate_points[{6, 0}] = {1, 2, 3};
    r.names_by_material["Stone Floor"] = {"slide", "nocam"};
    r.names_by_triangle[12] = {"gate01"};
    r.keep_collision = true;
    const auto dir = studio_test::scratch("room_change_text");
    const auto file = dir / "3.txt";
    studio_test::write(file, change_text(r));
    RoomReplacement back;
    std::string why;
    CHECK(read_change(file, &back, &why));
    CHECK(back.world == "tt" && back.room == 3 && back.model == "my room.glb" && back.collision == "walls.gltf");
    CHECK(back.place.scale == 2.5f && back.place.turn[1] == 90 && back.place.move[0] == 1.5f &&
          back.place.move[1] == -2);
    CHECK(back.ground_limit == 0.5f && back.objects.size() == 2 && back.objects[8] == ObjectUse::hide);
    CHECK(back.names_by_material["Stone Floor"] == std::vector<std::string>({"slide", "nocam"}));
    CHECK(back.names_by_triangle[12] == std::vector<std::string>({"gate01"}));
    CHECK(back.drop_original.count("col_wall01") == 1 && back.markers["pent06_0"][3] == 16384);
    CHECK((back.gate_points[{6, 0}] == std::array<std::int32_t, 3>{1, 2, 3}));
    CHECK(back.keep_collision);
    CHECK(change_text(back) == change_text(r));
    // not a change of this studio, or a word it does not know: refused, said where
    studio_test::write(file, "something else\n");
    CHECK(!read_change(file, &back, &why));
    studio_test::write(file, change_text(r) + "teleport 1 2 3\n");
    CHECK(!read_change(file, &back, &why) && why.find("line") != std::string::npos);
}

TEST(a_model_is_placed_scaled_turned_then_moved) {
    namespace assets = khdays::assets;
    assets::ImportedModel m;
    assets::NeutralMesh mesh;
    assets::NeutralVertex v;
    v.position = {1, 0, 0};
    v.normal = {1, 0, 0};
    mesh.vertices = {v, v, v};
    mesh.indices = {0, 1, 2};
    m.model.meshes = {mesh};
    RoomPlacement p;
    p.scale = 2;
    p.turn = {0, 90, 0};
    p.move = {1, 0, 0};
    place_model(&m, p);
    const auto& q = m.model.meshes[0].vertices[0];
    CHECK(std::abs(q.position[0] - 1) < 1e-5f && std::abs(q.position[1]) < 1e-5f &&
          std::abs(q.position[2] + 2) < 1e-5f);
    CHECK(std::abs(q.normal[2] + 2) < 1e-5f);  // turned as the point (its length comes back in the importer's units)
    // a mesh drawn both sides: a steep face stands both ways, a floor one way
    m.model.meshes[0].double_sided = true;
    m.model.meshes[0].vertices[0].position = {0, 0, 0};
    m.model.meshes[0].vertices[1].position = {1, 0, 0};
    m.model.meshes[0].vertices[2].position = {0, 1, 0};  // upright
    CHECK(collision_source(m).triangles.size() == 2);
    m.model.meshes[0].vertices[2].position = {0, 0, 1};  // flat
    CHECK(collision_source(m).triangles.size() == 1);
}

TEST(a_room_is_saved_into_a_mod_and_given_back) {
    namespace assets = khdays::assets;
    namespace fs = std::filesystem;
    const auto dir = studio_test::scratch("room_save");
    // the player's copy: world zz (two rooms, room 0's collision at entry 2, its model entry 3)
    const Bytes original = write_collision(room());
    studio_test::write(dir / "nitrofs" / "mi" / "wd" / "wd_zz", [&] {
        const Bytes f = p2({room_table(), gate_models(), original, Bytes(64, 0x11), Bytes()});
        return std::string(f.begin(), f.end());
    }());
    // the graphics dump names entry 3's model
    studio_test::write(dir / "dump" / "mi" / "wd" / "wd_zz#3" / "mdl" / "zz_room.gltf", "{}");
    // the modder's model: a floor of 10 x 10
    assets::NeutralModel floor;
    assets::NeutralMesh mesh;
    mesh.material_name = "floor";
    for (const auto& p : std::vector<std::array<float, 3>>{{-5, 0, -5}, {-5, 0, 5}, {5, 0, 5}, {5, 0, -5}}) {
        assets::NeutralVertex v;
        v.position = p;
        v.normal = {0, 1, 0};
        mesh.vertices.push_back(v);
    }
    mesh.indices = {0, 1, 2, 0, 2, 3};
    floor.meshes = {mesh};
    studio_test::write(dir / "in" / "floor.gltf", assets::to_gltf(floor, {}));
    // a model the modder replaced by hand in the same world: never touched
    const fs::path mod = dir / "mods" / "Test";
    studio_test::write(mod / "graphics" / "mi" / "wd" / "wd_zz#9" / "mdl" / "own.gltf", "{}");

    RoomReplacement r;
    r.world = "zz";
    r.room = 0;
    r.gate_points[{3, 2}] = {5 * kUnit, kUnit, 6 * kUnit};  // gate model 3's third point moved
    WorldOutcome o;
    std::string why;
    CHECK(save_change(dir / "nitrofs", dir / "dump", mod, r, dir / "in" / "floor.gltf", {}, &o, &why));
    std::error_code ec;
    CHECK(fs::exists(mod / "studio" / "rooms" / "zz" / "0.txt", ec) &&
          fs::exists(mod / "studio" / "rooms" / "zz" / "0" / "floor.gltf", ec));
    CHECK(fs::exists(mod / "graphics" / "mi" / "wd" / "wd_zz#3" / "mdl" / "zz_room.gltf", ec));
    World w;
    CHECK(load_world(mod / "files", "zz", &w, &why));
    RoomCollision made, before;
    CHECK(parse_collision(w.archive.entries[2].data, &made, &why) && parse_collision(original, &before, &why));
    CHECK(made.faces[kGround].size() == 2 && made.faces[kWall].empty());  // the floor and gate01's ground, kept
    CHECK(check_collision(made, before).empty());
    CHECK(w.archive.entries[3].data == Bytes(64, 0x11) && w.rooms.size() == 2);
    CHECK((w.gate_models[0].parts[2].position == std::array<std::int32_t, 3>{5 * kUnit, kUnit, 6 * kUnit}));
    CHECK(w.gate_models[0].parts[2].scale[0] == 2 * kUnit &&
          w.gate_models[0].parts[1].scale[0] == kUnit);  // the rest as it was
    // saved again from what the mod holds: the same archive
    std::ifstream first(mod / "files" / "mi" / "wd" / "wd_zz", std::ios::binary);
    const std::string once((std::istreambuf_iterator<char>(first)), std::istreambuf_iterator<char>());
    first.close();
    CHECK(write_world_outputs(dir / "nitrofs", dir / "dump", mod, "zz", &o, &why));
    std::ifstream second(mod / "files" / "mi" / "wd" / "wd_zz", std::ios::binary);
    CHECK(std::string((std::istreambuf_iterator<char>(second)), std::istreambuf_iterator<char>()) == once);
    second.close();

    // only the look replaced: the game's own collision stays as it was, the model still the modder's
    r.keep_collision = true;
    CHECK(save_change(dir / "nitrofs", dir / "dump", mod, r, dir / "in" / "floor.gltf", {}, &o, &why));
    World kept;
    CHECK(load_world(mod / "files", "zz", &kept, &why));
    CHECK(kept.archive.entries[2].data == original);
    CHECK(fs::exists(mod / "graphics" / "mi" / "wd" / "wd_zz#3" / "mdl" / "zz_room.gltf", ec));
    r.keep_collision = false;

    // given back: everything it wrote gone, the modder's own model kept
    CHECK(revert_change(dir / "nitrofs", dir / "dump", mod, "zz", 0, &o, &why));
    CHECK(o.removed);
    CHECK(!fs::exists(mod / "files" / "mi" / "wd" / "wd_zz", ec));
    CHECK(!fs::exists(mod / "graphics" / "mi" / "wd" / "wd_zz#3", ec));
    CHECK(!fs::exists(mod / "studio" / "rooms" / "zz", ec));
    CHECK(fs::exists(mod / "graphics" / "mi" / "wd" / "wd_zz#9" / "mdl" / "own.gltf", ec));
    // a room with no collision in the game's data cannot be replaced
    r.room = 1;
    CHECK(!save_change(dir / "nitrofs", dir / "dump", mod, r, dir / "in" / "floor.gltf", {}, &o, &why));
}

TEST(a_model_made_from_the_room_lines_up_with_it_again) {
    // the room's points: an L of points on the floor and up a wall
    std::vector<std::array<float, 3>> room;
    for (int i = 0; i < 20; ++i) {
        room.push_back({static_cast<float>(i) * 0.5f, 0.0f, 0.0f});
        room.push_back({0.0f, static_cast<float>(i) * 0.25f, 1.0f});
        room.push_back({3.0f, 0.0f, static_cast<float>(i) * 0.3f});
    }
    // the model: the same points, turned -90 degrees about x (as a 3D program's root node can) and in centimetres
    khdays::assets::ImportedModel model;
    khdays::assets::NeutralMesh mesh;
    for (const auto& q : room) {
        khdays::assets::NeutralVertex v;
        v.position = {q[0] * 100.0f, q[2] * 100.0f, -q[1] * 100.0f};  // y up becomes z, scaled by 100
        mesh.vertices.push_back(v);
    }
    model.model.meshes.push_back(mesh);
    const RoomAlignment a = align_with_room(room, model);
    CHECK(a.share > 0.99 && a.verdict == RoomAlignment::turned &&
          a.as_is < 0.05);  // as it is, only the origin falls on the room
    CHECK(std::fabs(a.place.scale - 0.01f) < 1e-6f);
    // under that placement the model's points are the room's
    khdays::assets::ImportedModel placed = model;
    place_model(&placed, a.place);
    CHECK(std::fabs(placed.model.meshes[0].vertices[1].position[1] - room[1][1]) < 1e-3f);
    CHECK(std::fabs(placed.model.meshes[0].vertices[1].position[2] - room[1][2]) < 1e-3f);
    // nothing in common: no share
    khdays::assets::ImportedModel other;
    khdays::assets::NeutralMesh far;
    khdays::assets::NeutralVertex v;
    v.position = {123.4f, 56.7f, 89.1f};
    far.vertices.push_back(v);
    other.model.meshes.push_back(far);
    CHECK(align_with_room(room, other).verdict == RoomAlignment::unrelated);
}

// A room's music: a game room's in sounds/rooms/<world>/, an added room's in its folder; one file a field (or battle),
// the one of another extension taken away when another is chosen; only WAV, FLAC and Ogg taken.
TEST(room_music_kept_in_the_mod) {
    namespace fs = std::filesystem;
    const fs::path dir = studio_test::scratch("room_music");
    const fs::path mod = dir / "mod";
    std::error_code ec;
    fs::remove_all(mod, ec);
    const auto write = [&](const char* name) {
        std::ofstream(dir / name, std::ios::binary) << "RIFF";
        return dir / name;
    };
    const RoomMusicPlace game = game_room_music(mod, "tt", 3);
    CHECK(game.folder == mod / "sounds" / "rooms" / "tt" && game.field == "3" && game.battle == "3_battle");
    CHECK(room_music_file(game, false).empty());
    std::string why;
    CHECK(room_music_set(game, false, write("song.WAV"), &why));
    CHECK(room_music_file(game, false) == game.folder / "3.wav");
    CHECK(room_music_file(game, true).empty());
    CHECK(room_music_set(game, false, write("song.ogg"), &why));
    CHECK(room_music_file(game, false) == game.folder / "3.ogg" && !fs::exists(game.folder / "3.wav"));
    CHECK(!room_music_set(game, true, write("song.mp3"), &why) && !why.empty());
    CHECK(room_music_set(game, true, write("fight.flac"), &why));
    CHECK(room_music_file(game, true) == game.folder / "3_battle.flac");
    CHECK(room_music_remove(game, false, &why) && room_music_file(game, false).empty());
    CHECK(room_music_file(game, true) == game.folder / "3_battle.flac");
    const RoomMusicPlace added = added_room_music(mod / "rooms" / "tt" / "street");
    CHECK(room_music_set(added, false, write("song.wav"), &why));
    CHECK(room_music_file(added, false) == mod / "rooms" / "tt" / "street" / "music.wav");
    CHECK(room_music_remove(added, true, &why));  // none there: no failure
}
