#include "khdays/assets/days_collision_build.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <tuple>
#include <utility>

namespace khdays::assets::days {

namespace {

constexpr int kDx[4] = {-1, 1, -1, 1};
constexpr int kDz[4] = {-1, -1, 1, 1};
constexpr std::uint16_t kLast = 0x8000, kSkip = 0x4000;
constexpr std::size_t kSplitAbove = 8;

// The surface tags a collision material's own name gives its faces: a name as a room's export writes one --
// `ground`, `wall` or `ceiling`, then names (`wall nohit`; KH2's maps' floors and walls are named so) -- gives
// those of its names that are surface tags. Gates and walls that open stay the rules': the modder places them.
std::vector<std::string> tags_in_name(const std::string& material) {
    std::vector<std::string> words;
    for (std::size_t at = 0; at < material.size();) {
        const std::size_t end = std::min(material.find(' ', at), material.size());
        if (end > at)
            words.push_back(material.substr(at, end - at));
        at = end + 1;
    }
    std::vector<std::string> tags;
    if (words.empty() || (words[0] != "ground" && words[0] != "wall" && words[0] != "ceiling"))
        return tags;
    for (std::size_t k = 1; k < words.size(); ++k) {
        if (std::find(kSurfaceTags.begin(), kSurfaceTags.end(), words[k]) != kSurfaceTags.end())
            tags.push_back(words[k]);
    }
    return tags;
}

struct Square {
    std::int64_t x = 0, z = 0, size = 0;
    Square child(int c) const {
        return {x + kDx[c] * size / 4, z + kDz[c] * size / 4, size / 2};
    }
    bool holds(const std::array<std::int32_t, 4>& b) const {
        return x - size / 2 <= b[0] && b[2] <= x + size / 2 && z - size / 2 <= b[1] && b[3] <= z + size / 2;
    }
    bool meets(const std::array<std::int64_t, 4>& q) const {
        return x - size / 2 <= q[2] && q[0] <= x + size / 2 && z - size / 2 <= q[3] && q[1] <= z + size / 2;
    }
};

// Each node's square, by walking down from the root; false when a node is
// reached twice or a child index is outside the tree.
bool squares(const RoomCollision& c, std::vector<Square>* out) {
    out->assign(c.nodes.size(), Square{});
    if (c.nodes.empty())
        return true;
    std::vector<bool> seen(c.nodes.size(), false);
    std::vector<std::size_t> todo{0};
    (*out)[0] = {c.root(0), c.root(1), c.root(2)};
    seen[0] = true;
    while (!todo.empty()) {
        const std::size_t k = todo.back();
        todo.pop_back();
        for (int ch = 0; ch < 4; ++ch) {
            const std::int32_t n = c.nodes[k].children[static_cast<std::size_t>(ch)];
            if (n < 0)
                continue;
            if (static_cast<std::size_t>(n) >= c.nodes.size() || seen[static_cast<std::size_t>(n)])
                return false;
            seen[static_cast<std::size_t>(n)] = true;
            (*out)[static_cast<std::size_t>(n)] = (*out)[k].child(ch);
            todo.push_back(static_cast<std::size_t>(n));
        }
    }
    return std::all_of(seen.begin(), seen.end(), [](bool b) { return b; });
}

// The faces of node `k`'s run in list `l` (indices).
std::vector<std::size_t> run(const RoomCollision& c, std::size_t k, int l) {
    std::vector<std::size_t> out;
    const auto& faces = c.faces[static_cast<std::size_t>(l)];
    const std::int16_t first = c.nodes[k].first[static_cast<std::size_t>(l)];
    if (first < 0)
        return out;
    for (std::size_t j = static_cast<std::size_t>(first); j < faces.size(); ++j) {
        out.push_back(j);
        if (faces[j].flags & kLast)
            break;
    }
    return out;
}

using FaceKey = std::tuple<std::array<std::int32_t, 4>, std::array<std::array<std::int32_t, 3>, 4>, std::uint16_t>;
FaceKey key_of(const RoomFace& f) {
    return {f.bounds, f.v, f.corners};
}

bool overlaps(const RoomFace& f, const std::array<std::int64_t, 4>& q) {
    return f.bounds[0] <= q[2] && q[0] <= f.bounds[2] && f.bounds[1] <= q[3] && q[1] <= f.bounds[3];
}

// The faces of list `l` the walk visits for box `q` whose bounds meet it.
std::multiset<FaceKey> walk(const RoomCollision& c, const std::vector<Square>& sq, int l,
                            const std::array<std::int64_t, 4>& q) {
    std::multiset<FaceKey> found;
    if (c.nodes.empty())
        return found;
    std::vector<std::size_t> todo{0};
    while (!todo.empty()) {
        const std::size_t k = todo.back();
        todo.pop_back();
        if (!sq[k].meets(q))
            continue;
        for (const auto j : run(c, k, l)) {
            const RoomFace& f = c.faces[static_cast<std::size_t>(l)][j];
            if (!(f.flags & kSkip) && overlaps(f, q))
                found.insert(key_of(f));
        }
        for (int ch = 0; ch < 4; ++ch) {
            const std::int32_t n = c.nodes[k].children[static_cast<std::size_t>(ch)];
            if (n >= 0 && (c.nodes[k].flags >> (4 * l + ch) & 1))
                todo.push_back(static_cast<std::size_t>(n));
        }
    }
    return found;
}

}  // namespace

std::string check_tree(const RoomCollision& c) {
    const std::size_t total = c.faces[0].size() + c.faces[1].size() + c.faces[2].size();
    if (c.nodes.empty())
        return total == 0 ? std::string() : "faces with no tree";
    if (c.nodes[0].parent != -1)
        return "the root has a parent";
    std::vector<Square> sq;
    if (!squares(c, &sq))
        return "children reached twice, outside the tree, or nodes not reached";
    const std::int64_t smallest = c.root(3);
    for (std::size_t k = 0; k < c.nodes.size(); ++k) {
        int level = 0;
        for (std::int64_t size = sq[k].size; size < c.root(2) && level < 64; size *= 2)
            ++level;
        if (level >= kTreeLevels)
            return "node " + std::to_string(k) + ": deeper than the walk's " + std::to_string(kTreeLevels) + " levels";
    }
    std::vector<std::vector<int>> owners[3];
    for (int l = 0; l < 3; ++l)
        owners[l].assign(c.faces[static_cast<std::size_t>(l)].size(), {});
    for (std::size_t k = 0; k < c.nodes.size(); ++k) {
        const RoomNode& n = c.nodes[k];
        if ((n.flags & 0xf000) != 0)
            return "node " + std::to_string(k) + ": flags 12-15 set on disk";
        for (int ch = 0; ch < 4; ++ch) {
            const std::int32_t m = n.children[static_cast<std::size_t>(ch)];
            if (m >= 0 && c.nodes[static_cast<std::size_t>(m)].parent != static_cast<std::int32_t>(k)) {
                return "node " + std::to_string(m) + ": not its parent's child";
            }
            if (m >= 0 && sq[k].size <= smallest)
                return "node " + std::to_string(k) + ": children below the smallest size";
        }
        for (int l = 0; l < 3; ++l) {
            for (const auto j : run(c, k, l)) {
                owners[l][j].push_back(static_cast<int>(k));
                if (!sq[k].holds(c.faces[static_cast<std::size_t>(l)][j].bounds)) {
                    return "list " + std::to_string(l) + " face " + std::to_string(j) + ": outside its node's square";
                }
            }
            const auto r = run(c, k, l);
            if (!r.empty() && !(c.faces[static_cast<std::size_t>(l)][r.back()].flags & kLast)) {
                return "node " + std::to_string(k) + " list " + std::to_string(l) + ": a run not closed";
            }
        }
    }
    for (int l = 0; l < 3; ++l) {
        for (std::size_t j = 0; j < owners[l].size(); ++j) {
            if (owners[l][j].size() != 1) {
                return "list " + std::to_string(l) + " face " + std::to_string(j) + ": in " +
                       std::to_string(owners[l][j].size()) + " runs";
            }
        }
    }
    // the flags: per list, the children whose subtree holds faces of it
    std::vector<int> order;
    std::vector<std::size_t> todo{0};
    while (!todo.empty()) {
        const std::size_t k = todo.back();
        todo.pop_back();
        order.push_back(static_cast<int>(k));
        for (const auto m : c.nodes[k].children) {
            if (m >= 0)
                todo.push_back(static_cast<std::size_t>(m));
        }
    }
    std::vector<std::array<bool, 3>> holds(c.nodes.size(), {false, false, false});
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        const std::size_t k = static_cast<std::size_t>(*it);
        std::uint16_t want = 0;
        for (int l = 0; l < 3; ++l) {
            holds[k][static_cast<std::size_t>(l)] = !run(c, k, l).empty();
            for (int ch = 0; ch < 4; ++ch) {
                const std::int32_t m = c.nodes[k].children[static_cast<std::size_t>(ch)];
                if (m >= 0 && holds[static_cast<std::size_t>(m)][static_cast<std::size_t>(l)]) {
                    want = static_cast<std::uint16_t>(want | 1u << (4 * l + ch));
                    holds[k][static_cast<std::size_t>(l)] = true;
                }
            }
        }
        if (want != c.nodes[k].flags)
            return "node " + std::to_string(k) + ": flags not as its children hold";
    }
    return {};
}

void build_tree(RoomCollision* c, std::int32_t centre_x, std::int32_t centre_z, std::int32_t size,
                std::int32_t smallest, std::array<std::vector<std::size_t>, 3>* order) {
    c->set_root(centre_x, centre_z, size, smallest);
    struct Item {
        int list;
        RoomFace face;
        std::size_t index;  // in its list before
    };
    std::vector<Item> all;
    for (int l = 0; l < 3; ++l) {
        const auto& list = c->faces[static_cast<std::size_t>(l)];
        for (std::size_t j = 0; j < list.size(); ++j)
            all.push_back({l, list[j], j});
    }
    std::array<std::vector<RoomFace>, 3> faces;
    if (order != nullptr) {
        for (auto& o : *order)
            o.clear();
    }
    std::vector<RoomNode> nodes;
    // depth first, the node's own faces first; children in order 0-3
    std::function<std::size_t(std::vector<Item>&, const Square&, std::int32_t)> make = [&](std::vector<Item>& items,
                                                                                           const Square& s,
                                                                                           std::int32_t parent) {
        const std::size_t k = nodes.size();
        nodes.push_back(RoomNode{});
        nodes[k].parent = parent;
        std::vector<Item> stay;
        std::array<std::vector<Item>, 4> down;
        if (items.size() > kSplitAbove && s.size > smallest) {
            for (auto& it : items) {
                int to = -1;
                for (int ch = 0; ch < 4 && to < 0; ++ch) {
                    if (s.child(ch).holds(it.face.bounds))
                        to = ch;
                }
                (to < 0 ? stay : down[static_cast<std::size_t>(to)]).push_back(std::move(it));
            }
        } else {
            stay = std::move(items);
        }
        for (int l = 0; l < 3; ++l) {
            bool any = false;
            for (const auto& it : stay) {
                if (it.list != l)
                    continue;
                if (!any)
                    nodes[k].first[static_cast<std::size_t>(l)] =
                        static_cast<std::int16_t>(faces[static_cast<std::size_t>(l)].size());
                any = true;
                RoomFace f = it.face;
                f.flags = static_cast<std::uint16_t>(f.flags & kSkip);
                faces[static_cast<std::size_t>(l)].push_back(f);
                if (order != nullptr)
                    (*order)[static_cast<std::size_t>(l)].push_back(it.index);
            }
            if (any)
                faces[static_cast<std::size_t>(l)].back().flags |= kLast;
        }
        for (int ch = 0; ch < 4; ++ch) {
            if (down[static_cast<std::size_t>(ch)].empty())
                continue;
            std::array<bool, 3> lists{false, false, false};
            for (const auto& it : down[static_cast<std::size_t>(ch)])
                lists[static_cast<std::size_t>(it.list)] = true;
            const std::size_t m = make(down[static_cast<std::size_t>(ch)], s.child(ch), static_cast<std::int32_t>(k));
            nodes[k].children[static_cast<std::size_t>(ch)] = static_cast<std::int32_t>(m);
            for (int l = 0; l < 3; ++l) {
                if (lists[static_cast<std::size_t>(l)])
                    nodes[k].flags = static_cast<std::uint16_t>(nodes[k].flags | 1u << (4 * l + ch));
            }
        }
        return k;
    };
    if (!all.empty())
        make(all, Square{centre_x, centre_z, size}, -1);
    c->faces = std::move(faces);
    c->nodes = std::move(nodes);
}

std::string compare_walks(const RoomCollision& a, const RoomCollision& b) {
    std::vector<Square> sa, sb;
    if (!squares(a, &sa) || !squares(b, &sb))
        return "a tree that cannot be walked";
    const std::int64_t x0 = a.root(0) - a.root(2) / 2, z0 = a.root(1) - a.root(2) / 2, span = a.root(2);
    const int cells = 16;
    for (int i = 0; i < cells; ++i) {
        for (int j = 0; j < cells; ++j) {
            // a box of a cell, and a point at its corner (as a ray straight down)
            const std::int64_t qx = x0 + span * i / cells, qz = z0 + span * j / cells;
            for (const std::array<std::int64_t, 4> q :
                 {std::array<std::int64_t, 4>{qx, qz, qx + span / cells, qz + span / cells},
                  std::array<std::int64_t, 4>{qx, qz, qx, qz}}) {
                for (int l = 0; l < 3; ++l) {
                    std::multiset<FaceKey> every;
                    for (const auto& f : a.faces[static_cast<std::size_t>(l)]) {
                        if (!(f.flags & kSkip) && overlaps(f, q))
                            every.insert(key_of(f));
                    }
                    if (walk(a, sa, l, q) != every)
                        return "the first tree's walk misses faces of list " + std::to_string(l);
                    if (walk(b, sb, l, q) != every)
                        return "the second tree's walk finds other faces of list " + std::to_string(l);
                }
            }
        }
    }
    return {};
}

namespace {

using Vec3d = std::array<double, 3>;
using Fx3 = std::array<std::int32_t, 3>;

Vec3d sub(const Fx3& a, const Fx3& b) {
    return {static_cast<double>(a[0]) - b[0], static_cast<double>(a[1]) - b[1], static_cast<double>(a[2]) - b[2]};
}
Vec3d cross(const Vec3d& a, const Vec3d& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double dot(const Vec3d& a, const Vec3d& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
double length(const Vec3d& a) {
    return std::sqrt(dot(a, a));
}

// A plane of the face's 0x3c bytes: slot 0 the face's, 1-4 its edges'.
void put_plane(RoomFace* f, int slot, const Vec3d& direction, const Fx3& at) {
    const double l = length(direction);
    std::int16_t n[3] = {0, 0, 0};
    if (l > 0) {
        for (std::size_t k = 0; k < 3; ++k)
            n[k] = static_cast<std::int16_t>(std::lround(direction[k] / l * 4096.0));
    }
    const std::int64_t sum = static_cast<std::int64_t>(at[0]) * n[0] + static_cast<std::int64_t>(at[1]) * n[1] +
                             static_cast<std::int64_t>(at[2]) * n[2];
    const std::int32_t d = static_cast<std::int32_t>(sum >> 12);
    std::uint8_t* o = f->planes.data() + 12 * slot;
    for (int k = 0; k < 3; ++k) {
        o[2 * k] = static_cast<std::uint8_t>(n[k] & 0xff);
        o[2 * k + 1] = static_cast<std::uint8_t>((n[k] >> 8) & 0xff);
    }
    o[6] = o[7] = 0;
    for (int k = 0; k < 4; ++k)
        o[8 + k] = static_cast<std::uint8_t>((static_cast<std::uint32_t>(d) >> (8 * k)) & 0xff);
}

Vec3d face_normal(const RoomFace& f) {
    return cross(sub(f.v[1], f.v[0]), sub(f.v[2], f.v[0]));
}

// Whether a face of 3-4 corners is convex and has area, turning one way
// about its normal (v1 - v0) x (v2 - v0).
bool convex(const RoomFace& f) {
    const Vec3d n = face_normal(f);
    if (length(n) <= 0)
        return false;
    const std::size_t m = f.corners;
    for (std::size_t i = 0; i < m; ++i) {
        const Vec3d a = sub(f.v[(i + 1) % m], f.v[i]), b = sub(f.v[(i + 2) % m], f.v[(i + 1) % m]);
        if (dot(cross(a, b), n) <= 0)
            return false;
    }
    return true;
}

// The height of ground `g` over the point (x, z), when its corners hold that point in plan (a fan of triangles)
std::optional<double> height_under(const RoomFace& g, double x, double z) {
    const auto at = [&](std::size_t k) {
        return Vec3d{static_cast<double>(g.v[k][0]), static_cast<double>(g.v[k][1]), static_cast<double>(g.v[k][2])};
    };
    for (std::size_t k = 1; k + 1 < g.corners; ++k) {
        const Vec3d a = at(0), b = at(k), c = at(k + 1);
        const double d = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2]);
        if (std::fabs(d) < 1e-9)
            continue;
        const double u = ((x - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (z - a[2])) / d;
        const double v = ((b[0] - a[0]) * (z - a[2]) - (x - a[0]) * (b[2] - a[2])) / d;
        if (u >= -1e-6 && v >= -1e-6 && u + v <= 1 + 1e-6)
            return a[1] + u * (b[1] - a[1]) + v * (c[1] - a[1]);
    }
    return std::nullopt;
}

// Whether the face's normal as the game works it at load lies along `unit` (RoomPoly_BuildPlanes and
// RoomPoly_BuildPlanesVertical: VEC_CrossProduct of v1 - v0 and v2 - v0, each term (+ 0x800) >> 12). Three corners
// near a line give it next to nothing, its sign rounding's: a floor facing down, walked through. `off` gets how far
// (1/4096 of a unit) the plane it makes of it through v0 lies from the face's other corners at most: a normal near
// enough still stands a figure off a long face's far end (al room 3's dune, 0.28 over its sand).
constexpr double kGameNormalHolds = 0.99;
constexpr double kGamePlaneOff = 0.01 * 4096.0;  // the most two triangles joined may be off so
bool game_normal_holds(const RoomFace& f, const Vec3d& unit, double* off) {
    std::array<std::int64_t, 3> a{}, b{};
    for (std::size_t k = 0; k < 3; ++k) {
        a[k] = std::int64_t{f.v[1][k]} - f.v[0][k];
        b[k] = std::int64_t{f.v[2][k]} - f.v[0][k];
    }
    const Vec3d c{static_cast<double>((a[1] * b[2] - a[2] * b[1] + 0x800) >> 12),
                  static_cast<double>((a[2] * b[0] - a[0] * b[2] + 0x800) >> 12),
                  static_cast<double>((a[0] * b[1] - a[1] * b[0] + 0x800) >> 12)};
    const double l = length(c);
    if (!(l > 0) || dot(c, unit) < kGameNormalHolds * l)
        return false;
    *off = 0.0;
    for (std::size_t k = 1; k < f.corners; ++k)
        *off = std::max(*off, std::fabs(dot(sub(f.v[k], f.v[0]), c)) / l);
    return true;
}

// Tri_SqrDistToPoint's determinant for the triangle (a, b, c) as the game works it ((e0.e0 e1.e1 - (e0.e1)^2) >> 12
// in 20.12, a 32-bit number): past 2^31 it wraps, and Ov107_CollectSphereContacts (an enemy's wall push-out, a shadow
// glob's wall) misses the face. Walls are kept to a sixteenth of that (KH2's 30-unit walls were 30 times it).
constexpr double kWallDetBound = 134217728.0;
double game_det(const Fx3& a, const Fx3& b, const Fx3& c) {
    const Vec3d e0 = sub(b, a), e1 = sub(c, a);
    const double a00 = dot(e0, e0) / 4096, a11 = dot(e1, e1) / 4096, a01 = dot(e0, e1) / 4096;
    return std::fabs(a00 * a11 - a01 * a01) / 4096;
}

std::array<std::int32_t, 4> bounds_of(const RoomFace& f) {
    std::array<std::int32_t, 4> b{f.v[0][0], f.v[0][2], f.v[0][0], f.v[0][2]};
    for (std::size_t i = 1; i < f.corners; ++i) {
        b[0] = std::min(b[0], f.v[i][0]);
        b[1] = std::min(b[1], f.v[i][2]);
        b[2] = std::max(b[2], f.v[i][0]);
        b[3] = std::max(b[3], f.v[i][2]);
    }
    return b;
}

bool is_gate(const std::string& name) {
    return name.size() == 6 && name.rfind("gate", 0) == 0 && std::isdigit(static_cast<unsigned char>(name[4])) &&
           std::isdigit(static_cast<unsigned char>(name[5]));
}

// Whether point (x, z) is inside face `g` seen from above (either winding).
bool holds_point(const RoomFace& g, double x, double z) {
    int sign = 0;
    for (std::size_t i = 0; i < g.corners; ++i) {
        const auto& a = g.v[i];
        const auto& b = g.v[(i + 1) % g.corners];
        const double c =
            (static_cast<double>(b[0]) - a[0]) * (z - a[2]) - (static_cast<double>(b[2]) - a[2]) * (x - a[0]);
        const int s = c > 0 ? 1 : c < 0 ? -1 : 0;
        if (s != 0 && sign != 0 && s != sign)
            return false;
        if (s != 0)
            sign = s;
    }
    return true;
}

// Whether point `p` is within 0.15 units of face f, over it.
bool near_face(const RoomFace& f, const Vec3d& p) {
    if (f.corners < 3)
        return false;
    const Vec3d n = face_normal(f);
    const double len = length(n);
    if (len <= 0)
        return false;
    const Vec3d d{p[0] - f.v[0][0], p[1] - f.v[0][1], p[2] - f.v[0][2]};
    if (std::abs(dot(n, d)) / len > 614.0)
        return false;
    for (std::size_t i = 0; i < f.corners; ++i) {
        const auto& a = f.v[i];
        const auto& b = f.v[(i + 1) % f.corners];
        const Vec3d edge{static_cast<double>(b[0]) - a[0], static_cast<double>(b[1]) - a[1],
                         static_cast<double>(b[2]) - a[2]};
        const Vec3d to{p[0] - a[0], p[1] - a[1], p[2] - a[2]};
        if (dot(cross(edge, to), n) < 0)
            return false;
    }
    return true;
}

}  // namespace

std::array<double, 3> GroupMove::turned(const std::array<double, 3>& v) const {
    const double c = std::cos(turn), s = std::sin(turn);
    return {c * v[0] + s * v[2], v[1], -s * v[0] + c * v[2]};
}

std::array<double, 3> GroupMove::apply(const std::array<double, 3>& p) const {
    const auto v = turned({p[0] - from[0], p[1] - from[1], p[2] - from[2]});
    return {v[0] + to[0], v[1] + to[1], v[2] + to[2]};
}

bool parse_group_move(const std::string& words, GroupMove* out) {
    std::istringstream in(words);
    GroupMove m;
    double degrees = 0.0;
    if (!(in >> m.group >> m.from[0] >> m.from[1] >> m.from[2] >> m.to[0] >> m.to[1] >> m.to[2] >> degrees) ||
        m.group < 0 || m.group > 63)
        return false;
    m.turn = degrees * 3.14159265358979323846 / 180.0;
    *out = m;
    return true;
}

bool StretchWhole::holds(double x, double y, double z) const {
    if (group >= 0)
        return false;  // (a group's part: its faces by their group)
    const double p[3] = {x, y, z};
    for (std::size_t a = 0; a < 3; ++a)
        if (p[a] < std::min(box[a], box[3 + a]) || p[a] > std::max(box[a], box[3 + a]))
            return false;
    return true;
}

bool StretchWhole::takes(int texture) const {
    return textures.empty() || std::find(textures.begin(), textures.end(), texture) != textures.end();
}

std::array<double, 3> StretchWhole::shift(const std::vector<MapStretch>& stretches) const {
    const std::array<double, 3> from{follows ? at[0] : (box[0] + box[3]) / 2.0, (box[1] + box[4]) / 2.0,
                                     follows ? at[1] : (box[2] + box[5]) / 2.0};
    std::array<double, 3> to = from;
    for (const MapStretch& s : stretches)
        to[static_cast<std::size_t>(s.axis)] = s.apply(to[static_cast<std::size_t>(s.axis)]);
    return {to[0] - from[0], 0.0, to[2] - from[2]};
}

bool parse_stretch_whole(const std::string& words, StretchWhole* out) {
    std::istringstream in(words);
    StretchWhole w;
    std::string first;
    if (!(in >> first))
        return false;
    if (first == "group") {
        if (!(in >> w.group) || w.group < 0 || w.group > 63)
            return false;
    } else {
        std::istringstream number(first);
        if (!(number >> w.box[0]))
            return false;
        for (std::size_t i = 1; i < w.box.size(); ++i)
            if (!(in >> w.box[i]))
                return false;
    }
    std::string word;
    if (in >> word && word == "tex") {
        for (std::string item; in >> item;) {
            if (item == "at" || item == "each") {
                word = item;
                break;
            }
            std::istringstream number(item);
            int texture = 0;
            if (!(number >> texture))
                return false;
            w.textures.push_back(texture);
        }
        if (w.textures.empty())
            return false;
    }
    if (word == "at") {
        if (!(in >> w.at[0] >> w.at[1]))
            return false;
        w.follows = true;
    } else if (word == "each") {
        w.each = true;
        if (in >> word) {
            std::array<double, 2> p{};
            while (word == "about" && in >> p[0]) {
                if (!(in >> p[1]))
                    return false;
                w.about.push_back(p);
            }
            if (w.about.empty() || !in.eof())
                return false;
        }
    } else if (word == "faces") {
        w.faces = true;
    } else if (!word.empty() && word != "tex") {
        return false;
    }
    *out = w;
    return true;
}

bool parse_map_scale(const std::string& words, MapStretch* out) {
    std::istringstream in(words);
    MapStretch s;
    std::string axis;
    if (!(in >> axis >> s.factor >> s.at) || (axis != "x" && axis != "z") || !(s.factor > 0.0))
        return false;
    s.axis = axis == "x" ? 0 : 2;
    *out = s;
    return true;
}

double MapWarp::weight(double a) const {
    if (a >= lo && a <= hi)
        return 1.0;
    const double off = a < lo ? lo - a : a - hi;
    return !whole && falloff > 0.0 && off < falloff ? 1.0 - off / falloff : 0.0;
}

bool MapWarp::takes(int texture) const {
    return textures.empty() || (std::find(textures.begin(), textures.end(), texture) != textures.end()) != textures_not;
}

bool MapWarp::within(const std::array<double, 3>& p) const {
    if (p[1] < y_lo || p[1] > y_hi)
        return false;
    return side < 0 || (p[static_cast<std::size_t>(side)] >= side_lo && p[static_cast<std::size_t>(side)] <= side_hi);
}

double MapWarp::remap(double v) const {
    if (knots.empty())
        return v;
    if (v <= knots.front()[0])
        return v + (knots.front()[1] - knots.front()[0]);
    for (std::size_t i = 1; i < knots.size(); ++i)
        if (v <= knots[i][0]) {
            const auto &a = knots[i - 1], &b = knots[i];
            const double f = (v - a[0]) / (b[0] - a[0]);
            return a[1] + (b[1] - a[1]) * f;
        }
    return v + (knots.back()[1] - knots.back()[0]);
}

namespace {
// How far up a rise's knots (sorted by place) move what is at `v`; the ends' held past them
double risen(const std::vector<std::array<double, 2>>& knots, double v) {
    if (knots.empty())
        return 0.0;
    for (std::size_t i = 0; i < knots.size(); ++i)
        if (v <= knots[i][0]) {
            if (i == 0 || knots[i][0] <= knots[i - 1][0])
                return knots[i][1];
            const double f = (v - knots[i - 1][0]) / (knots[i][0] - knots[i - 1][0]);
            return knots[i - 1][1] + (knots[i][1] - knots[i - 1][1]) * f;
        }
    return knots.back()[1];
}
}  // namespace

namespace {
// The thin plate's r^2 log r, from r^2
double plate(double r2) {
    return r2 > 1e-18 ? 0.5 * r2 * std::log(r2) : 0.0;
}
}  // namespace

std::array<double, 2> MapWarp::bent(double x, double z) const {
    constexpr double kPast = 2.0;  // past the plan, what its side does, gone this far out
    const double px = std::clamp(x, plan[0], plan[2]), pz = std::clamp(z, plan[1], plan[3]);
    const double past = std::max(std::fabs(x - px), std::fabs(z - pz));
    if (past >= kPast || bend.size() != pins.size() + 3)
        return {0.0, 0.0};
    const std::size_t n = pins.size();
    std::array<double, 2> by{};
    for (std::size_t k = 0; k < 2; ++k)
        by[k] = bend[n][k] + bend[n + 1][k] * px + bend[n + 2][k] * pz;
    for (std::size_t i = 0; i < n; ++i) {
        const double dx = px - pins[i][0], dz = pz - pins[i][1], r = plate(dx * dx + dz * dz);
        by[0] += bend[i][0] * r;
        by[1] += bend[i][1] * r;
    }
    const double out = 1.0 - past / kPast;
    by[0] *= out * std::clamp(std::min(px - plan[0], plan[2] - px) / ease, 0.0, 1.0);
    by[1] *= out * std::clamp(std::min(pz - plan[1], plan[3] - pz) / ease, 0.0, 1.0);
    return by;
}

double MapWarp::raised(double x, double z) const {
    const std::size_t rows = columns > 0 ? ups.size() / columns : 0;
    const double u = (x - grid[0]) / step, v = (z - grid[1]) / step;
    if (rows < 2 || columns < 2 || !(u >= 0.0) || !(v >= 0.0) || u > static_cast<double>(columns - 1) ||
        v > static_cast<double>(rows - 1))
        return 0.0;
    const std::size_t i = std::min(static_cast<std::size_t>(u), columns - 2);
    const std::size_t j = std::min(static_cast<std::size_t>(v), rows - 2);
    const double s = u - static_cast<double>(i), t = v - static_cast<double>(j);
    const double* at = &ups[j * columns + i];
    return (at[0] * (1.0 - s) + at[1] * s) * (1.0 - t) + (at[columns] * (1.0 - s) + at[columns + 1] * s) * t;
}

std::array<double, 3> MapWarp::apply_full(const std::array<double, 3>& p) const {
    if (!within(p))
        return p;
    if (!ups.empty())
        return {p[0], p[1] + raised(p[0], p[2]), p[2]};
    if (!corners.empty()) {
        // a corner this near one named is it (the room's units), the nearest: a picture a hand before its wall, both
        // named, keeps its own place (laid on the wall's, the two z-fought: the Tea Party Garden's trees)
        constexpr double kAt = 0.02;
        const std::array<double, 5>* best = nullptr;
        double least = INFINITY;
        for (const auto& c : corners) {
            const double dx = std::fabs(p[0] - c[0]), dz = std::fabs(p[2] - c[1]);
            if (dx < kAt && dz < kAt && dx * dx + dz * dz < least) {
                least = dx * dx + dz * dz;
                best = &c;
            }
        }
        return best == nullptr ? p : std::array<double, 3>{(*best)[2], p[1] + (*best)[3], (*best)[4]};
    }
    if (!pins.empty()) {
        const auto by = bent(p[0], p[2]);
        return {p[0] + by[0], p[1], p[2] + by[1]};
    }
    std::array<double, 3> out = p;
    const double v = p[static_cast<std::size_t>(axis)];
    if (rise)
        out[1] += risen(knots, v);
    else
        out[static_cast<std::size_t>(axis)] = remap(v);
    return out;
}

std::array<double, 3> MapWarp::apply(const std::array<double, 3>& p) const {
    if (by_places())
        return apply_full(p);
    const double w = within(p) ? weight(p[static_cast<std::size_t>(across)]) : 0.0;
    if (w <= 0.0)
        return p;
    std::array<double, 3> out = p;
    const double v = p[static_cast<std::size_t>(axis)];
    if (rise)
        out[1] += w * risen(knots, v);
    else
        out[static_cast<std::size_t>(axis)] = v + w * (remap(v) - v);
    return out;
}

std::vector<MapWarp::Face> MapWarp::pieces(const Face& face, bool at_fade) const {
    if (by_places())
        return {face};
    const auto along = static_cast<std::size_t>(axis);
    bool reached = false, within = true;
    for (const auto& c : face) {
        reached = reached || weight(c[static_cast<std::size_t>(across)]) > 0.0;
        within = within && this->within({c[0], c[1], c[2]});
    }
    if (!reached || !(rise ? within : at_fade))
        return {face};
    constexpr float kOn = 1e-3F;  // a corner this near a knot is on it
    std::vector<Face> out{face};
    const auto split = [&out](std::size_t on, float at) {
        std::vector<Face> next;
        for (const Face& f : out) {
            if (std::all_of(f.begin(), f.end(), [&](const auto& c) { return std::fabs(c[on] - at) <= kOn; })) {
                next.push_back(f);  // (lies in the cut)
                continue;
            }
            for (const float side : {1.0F, -1.0F}) {
                std::vector<std::array<float, 3>> poly;
                bool any = false;
                for (std::size_t i = 0; i < 3; ++i) {
                    const auto &a = f[i], &b = f[(i + 1) % 3];
                    const float da = side * (a[on] - at), db = side * (b[on] - at);
                    if (da >= -kOn)
                        poly.push_back(a);
                    any = any || da > kOn;
                    if ((da > kOn && db < -kOn) || (da < -kOn && db > kOn)) {
                        const float t = da / (da - db);
                        poly.push_back({a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t});
                    }
                }
                for (std::size_t i = 1; any && i + 1 < poly.size(); ++i)
                    next.push_back({poly[0], poly[i], poly[i + 1]});
            }
        }
        out = std::move(next);
    };
    for (const auto& knot : knots)
        if (rise && within)
            split(along, static_cast<float>(knot[0]));
    // every warp's where its weight starts to fade: a corner of KH1's lying on a neighbour's edge (a T, as where its
    // floors meet a part's box) stays on that edge after the warp only where the weight is even along it
    const auto on = static_cast<std::size_t>(across);
    for (const double at : {lo - falloff, lo, hi, hi + falloff})
        if (at_fade && ((falloff > 0.0 && !whole) || at == lo || at == hi))
            split(on, static_cast<float>(at));
    return out;
}

bool parse_map_warp(const std::string& words, MapWarp* out) {
    std::istringstream in(words);
    MapWarp w;
    std::string axis, across;
    if (!(in >> axis >> across >> w.lo >> w.hi >> w.falloff) || (axis != "x" && axis != "y" && axis != "z") ||
        (across != "x" && across != "z") || axis == across)
        return false;
    w.axis = axis == "x" ? 0 : axis == "y" ? 1 : 2;
    w.across = across == "x" ? 0 : 2;
    if (w.lo > w.hi)
        std::swap(w.lo, w.hi);
    std::vector<std::string> items;
    for (std::string item; in >> item;)
        items.push_back(item);
    if (!items.empty() && items.back() == "cut") {
        w.cut = true;
        items.pop_back();
    }
    if (!items.empty() && items.back() == "whole") {
        w.whole = true;
        items.pop_back();
    }
    for (std::size_t t = 0; t < items.size(); ++t)
        if (items[t] == "tex") {
            w.textures_not = t + 1 < items.size() && items[t + 1] == "not";
            for (std::size_t k = t + (w.textures_not ? 2 : 1); k < items.size(); ++k) {
                std::istringstream n(items[k]);
                int texture = 0;
                if (!(n >> texture) || !n.eof())
                    return false;
                w.textures.push_back(texture);
            }
            if (w.textures.empty())
                return false;
            items.resize(t);
            break;
        }
    std::size_t i = 0;
    const auto number = [&items](std::size_t at, double* v) {
        std::istringstream n(items[at]);
        return static_cast<bool>(n >> *v);
    };
    const auto limit = [](const std::string& word) { return word == "x" || word == "y" || word == "z"; };
    for (std::array<double, 2> k{}; i + 1 < items.size() && !limit(items[i]); i += 2) {
        if (!number(i, &k[0]) || !number(i + 1, &k[1]))
            return false;
        w.knots.push_back(k);
    }
    for (; i < items.size(); i += 3) {  // `y <lo> <hi>`, `x|z <lo> <hi>`
        double lo = 0.0, hi = 0.0;
        if (!limit(items[i]) || i + 2 >= items.size() || !number(i + 1, &lo) || !number(i + 2, &hi))
            return false;
        if (lo > hi)
            std::swap(lo, hi);
        if (items[i] == "y") {
            w.y_lo = lo, w.y_hi = hi;
        } else {
            w.side = items[i] == "x" ? 0 : 2;
            w.side_lo = lo, w.side_hi = hi;
        }
    }
    if (w.knots.size() < 2)
        return false;
    std::sort(w.knots.begin(), w.knots.end(), [](const auto& a, const auto& b) { return a[0] < b[0]; });
    *out = w;
    return true;
}

bool parse_map_rise(const std::string& words, MapWarp* out) {
    MapWarp w;
    if (!parse_map_warp(words, &w))
        return false;
    w.rise = w.cut = true;
    *out = w;
    return true;
}

bool parse_map_pins(const std::string& words, MapWarp* out) {
    std::istringstream in(words);
    MapWarp w;
    w.lo = -1e30, w.hi = 1e30;  // (everywhere across: the plan's sides end it)
    if (!(in >> w.plan[0] >> w.plan[1] >> w.plan[2] >> w.plan[3] >> w.ease) || !(w.ease > 0.0) ||
        !(w.plan[0] < w.plan[2]) || !(w.plan[1] < w.plan[3]))
        return false;
    if ((in >> std::ws).peek() == 'y') {
        std::string word;
        if (!(in >> word >> w.y_lo >> w.y_hi) || word != "y" || !(w.y_lo < w.y_hi))
            return false;
    }
    for (std::array<double, 4> p{}; in >> p[0];) {
        if (!(in >> p[1] >> p[2] >> p[3]))
            return false;
        w.pins.push_back(p);
    }
    if (!in.eof() || w.pins.size() < 3)
        return false;
    // the plate through the pins: their moves from its weights and plane, those sums and moments nothing
    const std::size_t n = w.pins.size(), size = n + 3;
    std::vector<std::vector<double>> m(size, std::vector<double>(size + 2, 0.0));
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            const double dx = w.pins[i][0] - w.pins[j][0], dz = w.pins[i][1] - w.pins[j][1];
            m[i][j] = plate(dx * dx + dz * dz);
        }
        m[i][n] = m[n][i] = 1.0;
        m[i][n + 1] = m[n + 1][i] = w.pins[i][0];
        m[i][n + 2] = m[n + 2][i] = w.pins[i][1];
        m[i][size] = w.pins[i][2] - w.pins[i][0];
        m[i][size + 1] = w.pins[i][3] - w.pins[i][1];
    }
    for (std::size_t c = 0; c < size; ++c) {
        std::size_t best = c;
        for (std::size_t r = c + 1; r < size; ++r)
            if (std::fabs(m[r][c]) > std::fabs(m[best][c]))
                best = r;
        if (std::fabs(m[best][c]) < 1e-9)
            return false;
        std::swap(m[c], m[best]);
        for (std::size_t r = 0; r < size; ++r) {
            const double f = r == c ? 0.0 : m[r][c] / m[c][c];
            for (std::size_t k = c; f != 0.0 && k < size + 2; ++k)
                m[r][k] -= f * m[c][k];
        }
    }
    for (std::size_t i = 0; i < size; ++i)
        w.bend.push_back({m[i][size] / m[i][i], m[i][size + 1] / m[i][i]});
    *out = w;
    return true;
}

bool parse_map_corners(const std::string& words, MapWarp* out) {
    std::istringstream in(words);
    MapWarp w;
    w.lo = -1e30, w.hi = 1e30;  // (everywhere across)
    w.rise = true;              // (heights moved too, as a rise: laid and whole parts with the rest)
    if ((in >> std::ws).peek() == 'y') {
        std::string word;
        if (!(in >> word >> w.y_lo >> w.y_hi) || word != "y" || !(w.y_lo < w.y_hi))
            return false;
    }
    for (std::array<double, 5> c{}; in >> c[0];) {
        if (!(in >> c[1] >> c[2] >> c[3] >> c[4]))
            return false;
        w.corners.push_back(c);
    }
    if (!in.eof() || w.corners.empty())
        return false;
    *out = w;
    return true;
}

bool parse_map_ground(const std::string& words, MapWarp* out) {
    std::istringstream in(words);
    MapWarp w;
    w.lo = -1e30, w.hi = 1e30;  // (everywhere across: past the grid it moves nothing)
    w.rise = true;
    // (`y <lo> <hi>` first: the ground and what is low on it, not the beams over it)
    if ((in >> std::ws).peek() == 'y') {
        std::string word;
        if (!(in >> word >> w.y_lo >> w.y_hi) || word != "y" || !(w.y_lo < w.y_hi))
            return false;
    }
    int columns = 0;
    if (!(in >> w.grid[0] >> w.grid[1] >> w.step >> columns) || !(w.step > 0.0) || columns < 2)
        return false;
    w.columns = static_cast<std::size_t>(columns);
    for (double up = 0.0; in >> up;)
        w.ups.push_back(up);
    if (!in.eof() || w.ups.size() % w.columns != 0 || w.ups.size() < 2 * w.columns)
        return false;
    *out = w;
    return true;
}

namespace {

constexpr double kBareIn = 1.0;    // how far into a `bare` polygon the ground is the map's own
constexpr double kPitDeep = 0.03;  // how far under the faces what a `pit`'s cover hides is

// How far a place lies from a polygon's sides, below 0 inside it
double off_plan(const GroundLay::Plan& plan, double x, double z) {
    double best = INFINITY;
    bool in = false;
    for (std::size_t i = 0, j = plan.size() - 1; i < plan.size(); j = i++) {
        const auto &a = plan[i], &b = plan[j];
        const double ex = b[0] - a[0], ez = b[1] - a[1], l = ex * ex + ez * ez;
        const double t = l > 0.0 ? std::clamp(((x - a[0]) * ex + (z - a[1]) * ez) / l, 0.0, 1.0) : 0.0;
        best = std::min(best, std::hypot(x - a[0] - ex * t, z - a[1] - ez * t));
        if ((a[1] > z) != (b[1] > z) && x < ex * (z - a[1]) / ez + a[0])
            in = !in;
    }
    return in ? -best : best;
}

// Twice the plan's area of three places, above 0 one way round
double plan_turn(const GroundLay::Point& a, const GroundLay::Point& b, const GroundLay::Point& c) {
    return (b[0] - a[0]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[0] - a[0]);
}

}  // namespace

double GroundLay::weight(double x, double z) const {
    const double out = off_plan(walk, x, z);
    double w = out <= 0.0 ? 1.0 : fade > 0.0 ? std::max(0.0, 1.0 - out / fade) : 0.0;
    if (!bare.empty() && w > 0.0)
        w *= std::clamp(1.0 + off_plan(bare, x, z) / kBareIn, 0.0, 1.0);
    return w;
}

std::vector<std::size_t> GroundLay::near(const PlanGrid::Box& at) const {
    return grid.near(at, faces.size(), [this](std::size_t i) {
        const auto& f = faces[i];
        return PlanGrid::Box{std::min({f[0][0], f[1][0], f[2][0]}), std::min({f[0][2], f[1][2], f[2][2]}),
                             std::max({f[0][0], f[1][0], f[2][0]}), std::max({f[0][2], f[1][2], f[2][2]})};
    });
}

GroundLay::Point GroundLay::put(const Point& p) const {
    const double w = weight(p[0], p[2]);
    if (w <= 0.0)
        return p;
    constexpr double kEdge = 3e-3;  // this near a face's side is on it (two faces' corners, written short, may part)
    double at = INFINITY;
    for (const std::size_t i : near({p[0], p[2], p[0], p[2]})) {
        const auto& f = faces[i];
        const double all = plan_turn(f[0], f[1], f[2]);
        const double a = plan_turn(p, f[1], f[2]) / all, b = plan_turn(f[0], p, f[2]) / all, c = 1.0 - a - b;
        const auto past = [&](double share, const Point& from, const Point& to) {
            return -share * std::fabs(all) > kEdge * std::hypot(to[0] - from[0], to[2] - from[2]);
        };
        if (past(a, f[1], f[2]) || past(b, f[2], f[0]) || past(c, f[0], f[1]))
            continue;
        const double y = a * f[0][1] + b * f[1][1] + c * f[2][1];
        if (std::fabs(y - p[1]) < std::fabs(at - p[1]))
            at = y;
    }
    if (!(std::fabs(at - p[1]) <= reach) || (!pit.empty() && at - p[1] > kPitDeep && off_plan(pit, p[0], p[2]) < 0.0))
        return p;
    return {p[0], p[1] + w * (at - p[1]), p[2]};
}

GroundLay::Point GroundLay::corner(const std::array<Point, 3>& t, const Point& share) const {
    Point p{};
    for (std::size_t i = 0; i < 3; ++i) {
        if (share[i] == 1.0)
            return put(t[i]);
        for (std::size_t k = 0; k < 3; ++k)
            p[k] += share[i] * t[i][k];
    }
    // (on a grid far under a pixel: two triangles work out a place of the side they share each its own way)
    constexpr double kGrid = 1024.0;
    p[0] = std::round(p[0] * kGrid) / kGrid, p[2] = std::round(p[2] * kGrid) / kGrid;
    return put(p);
}

bool GroundLay::takes(const std::array<Point, 3>& t) const {
    if (!flat)
        return true;
    Point u{}, v{};
    for (std::size_t k = 0; k < 3; ++k)
        u[k] = t[1][k] - t[0][k], v[k] = t[2][k] - t[0][k];
    const double x = u[1] * v[2] - u[2] * v[1], y = u[2] * v[0] - u[0] * v[2], z = u[0] * v[1] - u[1] * v[0];
    return std::fabs(y) > kFlat * std::hypot(x, y, z);
}

std::vector<double> GroundLay::crossings(const Point& a, const Point& b) const {
    constexpr double kOn = 1e-4;
    std::vector<double> out;
    for (const std::size_t i :
         near({std::min(a[0], b[0]), std::min(a[2], b[2]), std::max(a[0], b[0]), std::max(a[2], b[2])}))
        for (std::size_t k = 0; k < 3; ++k) {
            const Point &p = faces[i][k], &q = faces[i][(k + 1) % 3];
            const double l = std::hypot(q[0] - p[0], q[2] - p[2]);
            const double da = plan_turn(p, q, a) / l, db = plan_turn(p, q, b) / l;
            if (!((da > kOn && db < -kOn) || (da < -kOn && db > kOn)))
                continue;
            const double s = da / (da - db), x = a[0] + (b[0] - a[0]) * s, z = a[2] + (b[2] - a[2]) * s;
            const double along = ((x - p[0]) * (q[0] - p[0]) + (z - p[2]) * (q[2] - p[2])) / l;
            if (along >= -kOn && along <= l + kOn)
                out.push_back(s);
        }
    std::sort(out.begin(), out.end());
    const double near = 1e-3 / std::max(std::hypot(b[0] - a[0], b[2] - a[2]), 1e-9);
    out.erase(std::unique(out.begin(), out.end(), [near](double s, double t) { return t - s < near; }), out.end());
    return out;
}

std::vector<std::array<GroundLay::Point, 3>> GroundLay::cut(const std::array<Point, 3>& t) const {
    // (a triangle is cut by each face it meets alone, so two that share a side are cut at the same places of it)
    constexpr double kOn = 1e-4, kSmall = 1e-6;  // a corner this near a side is on it; a piece of no area
    using Piece = std::vector<Point>;
    const auto place = [&t](const Point& s) {
        Point p{};
        for (std::size_t k = 0; k < 3; ++k)
            p[k] = s[0] * t[0][k] + s[1] * t[1][k] + s[2] * t[2][k];
        return p;
    };
    const auto area = [&](const Piece& piece) {
        double sum = 0.0;
        for (std::size_t i = 1; i + 1 < piece.size(); ++i)
            sum += plan_turn(place(piece[0]), place(piece[i]), place(piece[i + 1]));
        return std::fabs(sum);
    };
    const auto side = [&](const Piece& from, const Point& a, const Point& b, double way) {
        const double l = std::hypot(b[0] - a[0], b[2] - a[2]);
        Piece out;
        for (std::size_t i = 0; i < from.size(); ++i) {
            const Point &p = from[i], &q = from[(i + 1) % from.size()];
            const double dp = way * plan_turn(a, b, place(p)) / l, dq = way * plan_turn(a, b, place(q)) / l;
            if (dp >= -kOn)
                out.push_back(p);
            if ((dp > kOn && dq < -kOn) || (dp < -kOn && dq > kOn)) {
                const double s = dp / (dp - dq);
                out.push_back({p[0] + (q[0] - p[0]) * s, p[1] + (q[1] - p[1]) * s, p[2] + (q[2] - p[2]) * s});
            }
        }
        return out;
    };
    const Piece whole{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}};
    const double all = area(whole);
    if (all < kSmall)
        return {};
    bool reached = false;
    for (const auto& c : t)
        reached = reached || weight(c[0], c[2]) > 0.0;
    reached = reached || weight((t[0][0] + t[1][0] + t[2][0]) / 3.0, (t[0][2] + t[1][2] + t[2][2]) / 3.0) > 0.0;
    if (!reached)
        return {};
    std::vector<Piece> out;
    double covered = 0.0;
    const std::vector<std::size_t> reaching =
        near({std::min({t[0][0], t[1][0], t[2][0]}), std::min({t[0][2], t[1][2], t[2][2]}),
              std::max({t[0][0], t[1][0], t[2][0]}), std::max({t[0][2], t[1][2], t[2][2]})});
    for (const std::size_t i : reaching) {
        const auto& f = faces[i];
        const double way = plan_turn(f[0], f[1], f[2]) > 0.0 ? 1.0 : -1.0;
        Piece piece = whole;
        for (std::size_t k = 0; k < 3 && piece.size() >= 3; ++k)
            piece = side(piece, f[k], f[(k + 1) % 3], way);
        if (piece.size() < 3 || area(piece) < kSmall)
            continue;
        covered += area(piece);
        out.push_back(std::move(piece));
    }
    if (out.empty())
        return {};
    // past the faces (where its weight is to be none): what is left, outside each in turn
    if (covered < all * (1.0 - 1e-4) - kSmall) {
        std::vector<Piece> left{whole};
        for (const std::size_t i : reaching) {
            const auto& f = faces[i];
            const double way = plan_turn(f[0], f[1], f[2]) > 0.0 ? 1.0 : -1.0;
            std::vector<Piece> next;
            for (const Piece& from : left) {
                Piece in = from;
                std::vector<Piece> past;
                for (std::size_t k = 0; k < 3 && in.size() >= 3; ++k) {
                    if (Piece o = side(in, f[k], f[(k + 1) % 3], -way); o.size() >= 3 && area(o) >= kSmall)
                        past.push_back(std::move(o));
                    in = side(in, f[k], f[(k + 1) % 3], way);
                }
                if (in.size() < 3 || area(in) < kSmall)
                    next.push_back(from);
                else
                    next.insert(next.end(), past.begin(), past.end());
            }
            left = std::move(next);
        }
        out.insert(out.end(), left.begin(), left.end());
    }
    // a piece's corner on another's side made one of that side too, such a piece fanned about its middle
    std::vector<std::array<Point, 3>> triangles;
    for (const Piece& piece : out) {
        Piece with;
        for (std::size_t i = 0; i < piece.size(); ++i) {
            const Point &p = piece[i], &q = piece[(i + 1) % piece.size()];
            const Point a = place(p), b = place(q);
            const double ex = b[0] - a[0], ez = b[2] - a[2], l = std::hypot(ex, ez);
            with.push_back(p);
            std::vector<std::pair<double, Point>> on;
            for (const Piece& other : out)
                for (const Point& share : other) {
                    const Point c = place(share);
                    const double s = l > 0.0 ? ((c[0] - a[0]) * ex + (c[2] - a[2]) * ez) / (l * l) : 0.0;
                    if (s * l > 1e-3 && (1.0 - s) * l > 1e-3 &&
                        std::hypot(c[0] - a[0] - ex * s, c[2] - a[2] - ez * s) < 1e-3)
                        on.emplace_back(s, share);
                }
            std::sort(on.begin(), on.end());
            double last = -1.0;
            for (const auto& [s, share] : on) {
                if ((s - last) * l > 1e-3)
                    with.push_back(share);
                last = s;
            }
        }
        if (with.size() == piece.size()) {
            // (fanned from its corner least in x, then z, whichever the triangle names first: a picture blended over
            // another on the same triangles is cut into the same, or the two fight)
            std::size_t from = 0;
            for (std::size_t i = 1; i < piece.size(); ++i) {
                const Point a = place(piece[i]), b = place(piece[from]);
                if (a[0] < b[0] - kOn || (a[0] < b[0] + kOn && a[2] < b[2]))
                    from = i;
            }
            for (std::size_t i = 1; i + 1 < piece.size(); ++i)
                triangles.push_back(
                    {piece[from], piece[(from + i) % piece.size()], piece[(from + i + 1) % piece.size()]});
            continue;
        }
        Point middle{};
        for (const Point& c : piece)
            for (std::size_t k = 0; k < 3; ++k)
                middle[k] += c[k] / static_cast<double>(piece.size());
        for (std::size_t i = 0; i < with.size(); ++i)
            triangles.push_back({middle, with[i], with[(i + 1) % with.size()]});
    }
    return triangles;
}

bool parse_ground_lay(const std::string& words, GroundLay* out) {
    std::istringstream in(words);
    GroundLay g;
    if (!(in >> g.reach >> g.fade) || !(g.reach > 0.0) || g.fade < 0.0)
        return false;
    GroundLay::Plan* plan = nullptr;
    bool pictures = false;
    for (std::string item; in >> item;) {
        if (item == "flat") {
            g.flat = true;
            continue;
        }
        if (item == "tex" || item == "walk" || item == "bare" || item == "pit") {
            pictures = item == "tex";
            plan = item == "walk" ? &g.walk : item == "bare" ? &g.bare : item == "pit" ? &g.pit : nullptr;
            continue;
        }
        char* end = nullptr;
        const double value = std::strtod(item.c_str(), &end);
        if (end == item.c_str() || *end != '\0')
            return false;
        if (pictures) {
            g.textures.push_back(static_cast<int>(value));
        } else if (double z = 0.0; plan != nullptr && in >> z) {
            plan->push_back({value, z});
        } else {
            return false;
        }
    }
    const auto good = [](const GroundLay::Plan& p) { return p.empty() || p.size() >= 3; };
    if (g.walk.size() < 3 || !good(g.bare) || !good(g.pit))
        return false;
    *out = g;
    return true;
}

bool parse_ground_face(const std::string& words, GroundLay* out) {
    std::istringstream in(words);
    std::array<GroundLay::Point, 3> f{};
    for (auto& c : f)
        for (double& v : c)
            if (!(in >> v))
                return false;
    std::string more;
    if (in >> more || std::fabs(plan_turn(f[0], f[1], f[2])) < 1e-6)
        return false;
    out->faces.push_back(f);
    return true;
}

bool parse_map_stretch(const std::string& words, MapStretch* out) {
    std::istringstream in(words);
    MapStretch s;
    std::string first;
    if (!(in >> first))
        return false;
    if (first == "x" || first == "y" || first == "z") {
        s.axis = first[0] - 'x';
        if (!(in >> s.at))
            return false;
    } else {
        std::istringstream number(first);
        if (!(number >> s.at))
            return false;
    }
    if (!(in >> s.by) || s.by == 0.0)
        return false;
    std::string word;
    if (in >> word && word == "over") {
        if (!(in >> s.over) || !(s.over > 0.0))
            return false;
        word.clear();
        in >> word;
        if (word == "squeeze") {
            if (!(std::fabs(s.by) < s.over))
                return false;
            s.squeeze = true;
            word.clear();
            in >> word;
        }
    }
    if (!word.empty() && word != "drawn")
        return false;
    s.drawn = !word.empty();
    if (in >> word)
        return false;
    *out = s;
    return true;
}

std::array<double, 12> MapFrame::matrix() const {
    constexpr double kDegrees = 3.14159265358979323846 / 180.0;
    const double cy = std::cos(turn[0] * kDegrees), sy = std::sin(turn[0] * kDegrees);
    const double cp = std::cos(turn[1] * kDegrees), sp = std::sin(turn[1] * kDegrees);
    const double cr = std::cos(turn[2] * kDegrees), sr = std::sin(turn[2] * kDegrees);
    // Ry (x' = c x + s z, z' = -s x + c z), Rx (y' = c y - s z, z' = s y + c z), Rz (x' = c x - s y, y' = s x + c y)
    const double ry[3][3] = {{cy, 0, sy}, {0, 1, 0}, {-sy, 0, cy}};
    const double rx[3][3] = {{1, 0, 0}, {0, cp, -sp}, {0, sp, cp}};
    const double rz[3][3] = {{cr, -sr, 0}, {sr, cr, 0}, {0, 0, 1}};
    double yx[3][3]{}, r[3][3]{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                yx[i][j] += ry[i][k] * rx[k][j];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                r[i][j] += yx[i][k] * rz[k][j];
    std::array<double, 12> m{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j)
            m[static_cast<std::size_t>(4 * i + j)] = r[i][j] * scale[static_cast<std::size_t>(j)];
        m[static_cast<std::size_t>(4 * i + 3)] = shift[static_cast<std::size_t>(i)];
    }
    return m;
}

std::array<double, 3> MapFrame::apply(const std::array<double, 3>& p) const {
    const auto m = matrix();
    std::array<double, 3> out{};
    for (std::size_t i = 0; i < 3; ++i)
        out[i] = m[4 * i] * p[0] + m[4 * i + 1] * p[1] + m[4 * i + 2] * p[2] + m[4 * i + 3];
    return out;
}

bool parse_map_frame(const std::string& words, MapFrame* out) {
    std::istringstream in(words);
    MapFrame m;
    if (!(in >> m.scale[0] >> m.scale[1] >> m.scale[2] >> m.turn[0] >> m.turn[1] >> m.turn[2] >> m.shift[0] >>
          m.shift[1] >> m.shift[2]) ||
        !(m.scale[0] > 0.0 && m.scale[1] > 0.0 && m.scale[2] > 0.0))
        return false;
    *out = m;
    return true;
}

std::string map_frame_line(const MapFrame& f) {
    char line[256];
    std::snprintf(line, sizeof(line), "map_frame %.6f %.6f %.6f %.4f %.4f %.4f %.4f %.4f %.4f", f.scale[0], f.scale[1],
                  f.scale[2], f.turn[0], f.turn[1], f.turn[2], f.shift[0], f.shift[1], f.shift[2]);
    return line;
}

namespace {

// Each height of a ground of `grounds` under (x, z)
template <typename Take> void grounds_under(const GroundTriangles& grounds, double x, double z, Take take) {
    for (const auto& t : grounds) {
        const double d = (t[1][2] - t[2][2]) * (t[0][0] - t[2][0]) + (t[2][0] - t[1][0]) * (t[0][2] - t[2][2]);
        if (std::fabs(d) < 1e-12)
            continue;  // (upright: no ground)
        const double a = ((t[1][2] - t[2][2]) * (x - t[2][0]) + (t[2][0] - t[1][0]) * (z - t[2][2])) / d;
        const double b = ((t[2][2] - t[0][2]) * (x - t[2][0]) + (t[0][0] - t[2][0]) * (z - t[2][2])) / d;
        const double c = 1.0 - a - b;
        constexpr double kEdge = -1e-6;
        if (a < kEdge || b < kEdge || c < kEdge)
            continue;
        take(a * t[0][1] + b * t[1][1] + c * t[2][1]);
    }
}

}  // namespace

bool ground_below(const GroundTriangles& grounds, double x, double z, double y, double* out) {
    constexpr double kAbove = 0.25;  // a point set a little into its ground still stands on it
    bool below = false, above = false;
    double best_below = 0, best_above = 0;
    grounds_under(grounds, x, z, [&](double h) {
        if (h <= y + kAbove) {
            if (!below || h > best_below)
                best_below = h;
            below = true;
        } else {
            if (!above || h < best_above)
                best_above = h;
            above = true;
        }
    });
    if (below || above)
        *out = below ? best_below : best_above;
    return below || above;
}

bool ground_nearest(const GroundTriangles& grounds, double x, double z, double y, double* out) {
    bool found = false;
    grounds_under(grounds, x, z, [&](double h) {
        if (!found || std::fabs(h - y) < std::fabs(*out - y))
            *out = h;
        found = true;
    });
    return found;
}

void RoomMove::set_grounds(GroundTriangles room, GroundTriangles map) {
    room_grounds_ = std::move(room);
    map_grounds_ = std::move(map);
}

namespace {
// Whether two points are one (a step's point read in 20.12 from what the settings wrote in decimals)
bool same_point(const std::array<double, 3>& a, const std::array<double, 3>& b) {
    constexpr double kNear = 0.002;
    return std::fabs(a[0] - b[0]) < kNear && std::fabs(a[1] - b[1]) < kNear && std::fabs(a[2] - b[2]) < kNear;
}

// How far over the room's ground a place hangs rather than stands (a choice: over every mission's places in the rooms
// made from KH2's maps, those whose floor the map has more than 0.35 higher or lower are all under 1.5 up)
constexpr double kHangs = 2.0;
// Further between the two grounds: not the same floor (a pit, a roof), the height kept
constexpr double kReach = 4.0;
// A ground with another this near over it is under furniture, not a plate to stand on (a choice: under a body's height)
constexpr double kCovered = 1.0;
}  // namespace

std::array<double, 3> RoomMove::apply(const std::array<double, 3>& p) const {
    return apply_standing(p, std::numeric_limits<double>::infinity());
}

std::array<double, 3> RoomMove::apply_standing(const std::array<double, 3>& p, double most) const {
    for (const Placed& h : places_)
        if (same_point(p, h.at))
            return h.map;
    auto out = p;
    // its height over the room's ground it stands over, over the map's ground at the same place (the one nearest the
    // room's: the same floor of several)
    double room_ground = 0, map_ground = 0;
    if (!ground_below(room_grounds_, p[0], p[2], p[1], &room_ground))
        return out;
    if (!ground_nearest(map_grounds_, p[0], p[2], room_ground, &map_ground))
        return out;
    if (std::fabs(map_ground - room_ground) > kReach)
        return out;
    // on top of a plate lying on it, but not on a ground under furniture (KH1's table foot, 0.24 up under its top,
    // took the miniature's table cylinder 0.24 up: the player stood 0.889 on a 0.64 table)
    double plate = map_ground;
    if (ground_below(map_grounds_, p[0], p[2], map_ground, &plate) && plate > map_ground) {
        bool covered = false;
        grounds_under(map_grounds_, p[0], p[2],
                      [&](double h) { covered = covered || (h > plate + 1e-3 && h < plate + kCovered); });
        if (!covered)
            map_ground = plate;
    }
    const double over = std::min(p[1] - room_ground, most);
    // what hangs over the ground (a glob on a wall, a flier) keeps the room's height, as the walls about it do, the
    // floor under it being no measure of it; but no nearer the map's floor than what still stands on one
    out[1] = over > kHangs ? std::max(out[1], map_ground + kHangs) : map_ground + over;
    return out;
}

std::array<double, 3> RoomMove::unapply_grounded(const std::array<double, 3>& p) const {
    for (const Placed& h : places_)
        if (same_point(p, h.map))
            return h.at;
    auto out = p;
    const auto hung = out;  // (at its own height)
    // apply()'s rule the other way: its height over the map's ground, over the room's ground at the same place
    double map_ground = 0, room_ground = 0;
    if (!ground_below(map_grounds_, p[0], p[2], p[1], &map_ground))
        return out;
    if (!ground_nearest(room_grounds_, out[0], out[2], map_ground, &room_ground))
        return out;
    if (std::fabs(room_ground - map_ground) > kReach)
        return out;
    ground_below(room_grounds_, out[0], out[2], room_ground, &room_ground);
    out[1] = room_ground + (p[1] - map_ground);
    // (apply() may pick another of the map's grounds where two lie near: one step towards what it gives)
    const auto back = apply(out);
    out[1] += p[1] - back[1];
    // standing first: a roof the map has lower is under the room's, where the same point would hang over the street
    const auto misses = [&](const std::array<double, 3>& q) { return std::fabs(apply(q)[1] - p[1]) > 1e-6; };
    return misses(out) && !misses(hung) ? hung : out;
}

void transform_collision(RoomCollision* c, const RoomMove& m) {
    if (c == nullptr || !m.grounded())
        return;
    const auto fx = [](const std::array<double, 3>& p) {
        return std::array<std::int32_t, 3>{static_cast<std::int32_t>(std::lround(p[0] * 4096.0)),
                                           static_cast<std::int32_t>(std::lround(p[1] * 4096.0)),
                                           static_cast<std::int32_t>(std::lround(p[2] * 4096.0))};
    };
    const auto units = [](const std::array<std::int32_t, 3>& v) {
        return std::array<double, 3>{v[0] / 4096.0, v[1] / 4096.0, v[2] / 4096.0};
    };
    for (int l = 0; l < 3; ++l) {
        for (RoomFace& face : c->faces[static_cast<std::size_t>(l)]) {
            face.bounds = bounds_of(face);
            compute_planes(&face);
        }
    }
    auto ms = markers(*c);
    for (Marker& marker : ms) {
        const auto at = units(marker.place);
        const bool arrival = marker.name.rfind("pent", 0) == 0;
        marker.place = fx(arrival ? m.apply_standing(at, kArrivalHeight) : m.apply(at));
    }
    set_markers(c, ms);
}

void compute_planes(RoomFace* f) {
    f->planes.fill(0);
    put_plane(f, 0, face_normal(*f), f->v[0]);
}

bool build_collision(const CollisionSource& source, const RoomCollision& original, const CollisionRules& rules,
                     RoomCollision* out, CollisionReport* report, std::string* why) {
    auto fail = [&](const std::string& m) {
        if (why != nullptr)
            *why = m;
        return false;
    };
    CollisionReport r;
    if (original.header.size() != 0xb0)
        return fail("the room has no collision in the game's data to replace");

    // the corners at the game's precision, welded
    std::map<Fx3, int> id_of;
    std::vector<Fx3> points;
    auto weld = [&](const std::array<float, 3>& p, int* id) {
        Fx3 q{};
        for (std::size_t k = 0; k < 3; ++k) {
            const double v = std::round(static_cast<double>(p[k]) * 4096.0);
            if (!(std::fabs(v) < 1073741824.0))
                return false;  // past 2^18 units: no
            q[k] = static_cast<std::int32_t>(v);
        }
        const auto found = id_of.emplace(q, static_cast<int>(points.size()));
        if (found.second)
            points.push_back(q);
        *id = found.first->second;
        return true;
    };
    struct Tri {
        std::array<int, 3> id{};
        Vec3d unit{};
        int list = kWall;
        std::vector<std::string> names;
        std::size_t index = 0;
        std::uint32_t key = 0;
        int kind = -1;
    };
    std::vector<Tri> tris;
    std::map<std::string, std::vector<std::string>> tags_of;  // tags_in_name's, by material
    for (std::size_t t = 0; t < source.triangles.size(); ++t) {
        if (t < source.passable.size() && source.passable[t] != 0) {
            ++r.passable;
            continue;
        }
        Tri tri;
        tri.index = t;
        tri.key = t < source.keys.size() ? source.keys[t] : 0;
        tri.kind = t < source.ground_kinds.size() ? source.ground_kinds[t] : -1;
        for (std::size_t k = 0; k < 3; ++k) {
            if (!weld(source.triangles[t][k], &tri.id[k]))
                return fail("triangle " + std::to_string(t) + " lies too far for the game's numbers");
        }
        const Vec3d n =
            cross(sub(points[static_cast<std::size_t>(tri.id[1])], points[static_cast<std::size_t>(tri.id[0])]),
                  sub(points[static_cast<std::size_t>(tri.id[2])], points[static_cast<std::size_t>(tri.id[0])]));
        const double l = length(n);
        if (tri.id[0] == tri.id[1] || tri.id[1] == tri.id[2] || tri.id[0] == tri.id[2] || l <= 0) {
            ++r.dropped;
            continue;
        }
        tri.unit = {n[0] / l, n[1] / l, n[2] / l};
        tri.list = tri.unit[1] > rules.ground_limit ? kGround : tri.unit[1] < -rules.ground_limit ? kCeiling : kWall;
        std::set<std::string> names;
        if (t < source.materials.size()) {
            const auto m = rules.names_by_material.find(source.materials[t]);
            if (m != rules.names_by_material.end())
                names.insert(m->second.begin(), m->second.end());
            auto own = tags_of.find(source.materials[t]);
            if (own == tags_of.end())
                own = tags_of.emplace(source.materials[t], tags_in_name(source.materials[t])).first;
            names.insert(own->second.begin(), own->second.end());
        }
        const auto byt = rules.names_by_triangle.find(t);
        if (byt != rules.names_by_triangle.end())
            names.insert(byt->second.begin(), byt->second.end());
        tri.names.assign(names.begin(), names.end());
        for (const auto& name : tri.names) {
            if (name.empty() || name.size() > 12)
                return fail("the name \"" + name + "\" is not 1-12 characters");
        }
        tris.push_back(std::move(tri));
    }

    // walls cut until each fits the game's wall test (game_det): each pass halves the longest edge of every wall
    // triangle still over, and every wall triangle on that edge with it (no T-junction between walls)
    for (int pass = 0; pass < 24; ++pass) {
        const auto det_of = [&](const Tri& t) {
            return game_det(points[static_cast<std::size_t>(t.id[0])], points[static_cast<std::size_t>(t.id[1])],
                            points[static_cast<std::size_t>(t.id[2])]);
        };
        const auto edge = [](int a, int b) { return std::make_pair(std::min(a, b), std::max(a, b)); };
        std::set<std::pair<int, int>> cut;
        for (const Tri& t : tris) {
            if (t.list != kWall || det_of(t) <= kWallDetBound)
                continue;
            std::size_t longest = 0;
            double most = -1;
            for (std::size_t k = 0; k < 3; ++k) {
                const Vec3d e =
                    sub(points[static_cast<std::size_t>(t.id[(k + 1) % 3])], points[static_cast<std::size_t>(t.id[k])]);
                if (dot(e, e) > most) {
                    most = dot(e, e);
                    longest = k;
                }
            }
            cut.insert(edge(t.id[longest], t.id[(longest + 1) % 3]));
        }
        if (cut.empty())
            break;
        std::map<std::pair<int, int>, int> middles;
        const auto middle = [&](int a, int b) {
            const auto found = middles.find(edge(a, b));
            if (found != middles.end())
                return found->second;
            Fx3 q{};
            for (std::size_t k = 0; k < 3; ++k) {
                const std::int64_t sum =
                    std::int64_t{points[static_cast<std::size_t>(a)][k]} + points[static_cast<std::size_t>(b)][k];
                q[k] = static_cast<std::int32_t>(sum >= 0 ? (sum + 1) / 2 : -((-sum + 1) / 2));
            }
            const auto made = id_of.emplace(q, static_cast<int>(points.size()));
            if (made.second)
                points.push_back(q);
            middles.emplace(edge(a, b), made.first->second);
            return made.first->second;
        };
        std::vector<Tri> next;
        for (const Tri& t : tris) {
            std::array<int, 3> m{-1, -1, -1};  // edge k (id k to k + 1)'s middle
            int marked = 0;
            for (std::size_t k = 0; t.list == kWall && k < 3; ++k) {
                if (cut.count(edge(t.id[k], t.id[(k + 1) % 3])) != 0) {
                    m[k] = middle(t.id[k], t.id[(k + 1) % 3]);
                    ++marked;
                }
            }
            const auto piece = [&](int a, int b, int c) {
                Tri p = t;
                p.id = {a, b, c};
                next.push_back(std::move(p));
            };
            if (marked == 0) {
                next.push_back(t);
            } else if (marked == 3) {
                piece(t.id[0], m[0], m[2]);
                piece(m[0], t.id[1], m[1]);
                piece(m[2], m[1], t.id[2]);
                piece(m[0], m[1], m[2]);
            } else {
                // turned so that edge 0 (a b) is cut, and edge 1 (b c) too when two are
                std::size_t turn = 0;
                while (!(m[turn] >= 0 && (marked == 1 || m[(turn + 1) % 3] >= 0)))
                    ++turn;
                const int a = t.id[turn], b = t.id[(turn + 1) % 3], c = t.id[(turn + 2) % 3];
                if (marked == 1) {
                    piece(a, m[turn], c);
                    piece(m[turn], b, c);
                } else {
                    const int ab = m[turn], bc = m[(turn + 1) % 3];
                    piece(ab, b, bc);
                    piece(a, ab, bc);
                    piece(a, bc, c);
                }
            }
        }
        tris = std::move(next);
    }

    // coplanar neighbours of one kind and names joined into convex quads:
    // triangle (x, p, q) and its neighbour across p-q, (q, p, y), make (x, p, y, q)
    std::map<std::pair<int, int>, std::vector<std::size_t>> by_edge;  // directed edge -> triangles
    for (std::size_t t = 0; t < tris.size(); ++t) {
        for (std::size_t k = 0; k < 3; ++k)
            by_edge[{tris[t].id[k], tris[t].id[(k + 1) % 3]}].push_back(t);
    }
    std::vector<bool> used(tris.size(), false);
    struct Piece {
        std::vector<int> ids;
        std::size_t tri;
        std::vector<std::size_t> sources;  // the triangles' indices in the source
    };
    std::vector<Piece> pieces;
    for (std::size_t t = 0; t < tris.size(); ++t) {
        if (used[t])
            continue;
        used[t] = true;
        const Tri& a = tris[t];
        bool joined = false;
        for (std::size_t k = 0; k < 3 && !joined; ++k) {
            const int p = a.id[k], q = a.id[(k + 1) % 3], x = a.id[(k + 2) % 3];
            const auto across = by_edge.find({q, p});
            if (across == by_edge.end())
                continue;
            for (const std::size_t u : across->second) {
                if (used[u] || tris[u].list != a.list || tris[u].names != a.names || tris[u].key != a.key ||
                    tris[u].kind != a.kind)
                    continue;
                if (dot(tris[u].unit, a.unit) < 1.0 - 1e-9)
                    continue;
                int y = -1;
                for (const int id : tris[u].id) {
                    if (id != p && id != q)
                        y = id;
                }
                if (y < 0)
                    continue;
                // the fourth corner on the first's plane (within 2 / 4096 of a unit)
                const Vec3d off = sub(points[static_cast<std::size_t>(y)], points[static_cast<std::size_t>(x)]);
                if (std::fabs(dot(off, a.unit)) > 2.0)
                    continue;
                RoomFace probe;
                probe.corners = 4;
                const int quad[4] = {x, p, y, q};
                for (std::size_t c = 0; c < 4; ++c)
                    probe.v[c] = points[static_cast<std::size_t>(quad[c])];
                if (!convex(probe))
                    continue;
                // its corners from the one whose order the game's plane fits best by, and (a wall's two triangles as
                // the game takes them, v0 v1 v2 and v0 v2 v3) within its wall test
                int first = -1;
                double least = kGamePlaneOff;
                for (int turn = 0; turn < 4; ++turn) {
                    RoomFace turned = probe;
                    for (std::size_t c = 0; c < 4; ++c)
                        turned.v[c] = probe.v[(c + static_cast<std::size_t>(turn)) % 4];
                    double miss = 0.0;
                    if (!game_normal_holds(turned, a.unit, &miss) || miss >= least)
                        continue;
                    if (a.list == kWall && (game_det(turned.v[0], turned.v[1], turned.v[2]) > kWallDetBound ||
                                            game_det(turned.v[0], turned.v[2], turned.v[3]) > kWallDetBound))
                        continue;
                    first = turn;
                    least = miss;
                }
                if (first < 0)
                    continue;
                std::vector<int> ids(4);
                for (std::size_t c = 0; c < 4; ++c)
                    ids[c] = quad[(c + static_cast<std::size_t>(first)) % 4];
                used[u] = true;
                pieces.push_back({ids, t, {a.index, tris[u].index}});
                joined = true;
                break;
            }
        }
        if (joined)
            continue;
        // alone: from the corner the game's plane fits best by, else left out (a sliver of no area to it)
        int first = -1;
        double least = INFINITY;
        for (int turn = 0; turn < 3; ++turn) {
            RoomFace turned;
            turned.corners = 3;
            for (std::size_t c = 0; c < 3; ++c)
                turned.v[c] = points[static_cast<std::size_t>(a.id[(c + static_cast<std::size_t>(turn)) % 3])];
            double miss = 0.0;
            if (game_normal_holds(turned, a.unit, &miss) && miss < least) {
                first = turn;
                least = miss;
            }
        }
        if (first < 0) {
            ++r.dropped;
            continue;
        }
        const auto f0 = static_cast<std::size_t>(first);
        pieces.push_back({{a.id[f0], a.id[(f0 + 1) % 3], a.id[(f0 + 2) % 3]}, t, {a.index}});
    }

    // the names: the original's records, then any new one
    RoomCollision c;
    c.header = original.header;
    c.records18 = original.records18;
    c.named = original.named;
    // its whole name's (up to 12); a name of 8 also the first whose 8 are those, as names were read before the 12
    auto record_of = [&](const std::string& name) -> int {
        for (std::size_t k = 0; k < c.named.size(); ++k) {
            if (c.named[k].text() == name)
                return static_cast<int>(k);
        }
        for (std::size_t k = 0; name.size() == 8 && k < c.named.size(); ++k) {
            if (std::string(c.named[k].name.data(), c.named[k].name.size()) == name)
                return static_cast<int>(k);
        }
        NamedRecord n;
        n.set_text(name);
        c.named.push_back(n);
        return static_cast<int>(c.named.size() - 1);
    };

    // each piece a face
    std::array<std::vector<std::vector<std::size_t>>, 3> sources;
    for (const Piece& piece : pieces) {
        const Tri& tri = tris[piece.tri];
        RoomFace f;
        f.corners = static_cast<std::uint16_t>(piece.ids.size());
        for (std::size_t k = 0; k < piece.ids.size(); ++k)
            f.v[k] = points[static_cast<std::size_t>(piece.ids[k])];
        f.bounds = bounds_of(f);
        const int list = tri.list;
        std::vector<int> gates, others;
        for (const auto& name : tri.names)
            (is_gate(name) ? gates : others).push_back(record_of(name));
        if (gates.size() > 1 || others.size() > 2) {
            return fail("triangle " + std::to_string(tri.index) + " is given " + std::to_string(tri.names.size()) +
                        " names: a face holds one gate and two others");
        }
        if (!gates.empty())
            f.slots[0] = static_cast<std::uint8_t>(gates[0]);
        for (std::size_t k = 0; k < others.size(); ++k)
            f.slots[1 + k] = static_cast<std::uint8_t>(others[k]);
        if (list == kGround) {
            // slot 3 and the last word (its colour for a character on it): the original ground's under the face's
            // middle, the nearest in height (one whose middle was nearest put the hearth's shade on the floor before
            // it); with none under it, the one whose middle is nearest; the kind the source's if given
            Vec3d mid{};
            for (std::size_t k = 0; k < f.corners; ++k)
                for (std::size_t a = 0; a < 3; ++a)
                    mid[a] += static_cast<double>(f.v[k][a]) / f.corners;
            double best = -1;
            for (const auto& g : original.faces[kGround])
                if (const auto y = height_under(g, mid[0], mid[2]); y && (best < 0 || std::fabs(*y - mid[1]) < best)) {
                    best = std::fabs(*y - mid[1]);
                    f.slots[3] = g.slots[3];
                    f.extra = g.extra;
                }
            double nearest = -1;
            for (const auto& g : original.faces[kGround]) {
                if (best >= 0 && best < 0x2000)  // (under it within half a metre: taken)
                    break;
                const Vec3d gm = {(static_cast<double>(g.bounds[0]) + g.bounds[2]) / 2, static_cast<double>(g.v[0][1]),
                                  (static_cast<double>(g.bounds[1]) + g.bounds[3]) / 2};
                const Vec3d d{gm[0] - mid[0], gm[1] - mid[1], gm[2] - mid[2]};
                if (nearest < 0 || dot(d, d) < nearest) {
                    nearest = dot(d, d);
                    f.slots[3] = g.slots[3];
                    f.extra = g.extra;
                }
            }
            if (tri.kind >= 0)
                f.slots[3] = static_cast<std::uint8_t>(tri.kind);
        }
        compute_planes(&f);
        c.faces[static_cast<std::size_t>(list)].push_back(f);
        sources[static_cast<std::size_t>(list)].push_back(piece.sources);
    }
    if (c.named.size() > 0xff)
        return fail("more than 255 names");

    // the original's gates and walls that open that no new face takes: kept where the game had them
    for (std::size_t k = 0; k < original.named.size(); ++k) {
        const std::string name = original.named[k].text();
        if (!is_gate(name) && name.rfind("col_wall", 0) != 0)
            continue;
        if (rules.drop_original.count(name) != 0)
            continue;
        bool taken = false;
        for (int l = 0; l < 3 && !taken; ++l) {
            for (const auto& f : c.faces[static_cast<std::size_t>(l)]) {
                for (std::size_t p = 0; p < 4; ++p)
                    taken = taken || (slot_names(l, p) && f.slots[p] == k);
            }
        }
        if (taken)
            continue;
        bool any = false;
        for (int l = 0; l < 3; ++l) {
            for (const auto& f : original.faces[static_cast<std::size_t>(l)]) {
                bool names = false;
                for (std::size_t p = 0; p < 4; ++p)
                    names = names || (slot_names(l, p) && f.slots[p] == k);
                if (!names)
                    continue;
                // a face naming two kept names is copied once
                bool copied = false;
                for (const auto& g : c.faces[static_cast<std::size_t>(l)])
                    copied = copied || (g.v == f.v && g.slots == f.slots);
                if (copied)
                    continue;
                RoomFace g = f;
                g.flags = static_cast<std::uint16_t>(g.flags & ~0x8000u);
                c.faces[static_cast<std::size_t>(l)].push_back(g);
                sources[static_cast<std::size_t>(l)].push_back({});
                any = true;
            }
        }
        if (any)
            r.warnings.push_back({RoomWarning::name_kept, {name}});
    }
    // the original's faces asked for, kept as the game has them (shifted when asked)
    for (const auto& [l, i] : rules.keep_faces) {
        if (l < 0 || l > 2 || i >= original.faces[static_cast<std::size_t>(l)].size())
            return fail("a face kept that the room does not have");
        RoomFace g = original.faces[static_cast<std::size_t>(l)][i];
        const auto shift = rules.keep_shifts.find({l, i});
        if (shift != rules.keep_shifts.end()) {
            for (std::size_t k = 0; k < g.corners && k < g.v.size(); ++k)
                for (std::size_t a = 0; a < 3; ++a)
                    g.v[k][a] += shift->second[a];
            g.bounds = bounds_of(g);
            compute_planes(&g);
        }
        bool copied = false;
        for (const auto& h : c.faces[static_cast<std::size_t>(l)])
            copied = copied || (h.v == g.v && h.slots == g.slots);
        if (copied)
            continue;
        g.flags = static_cast<std::uint16_t>(g.flags & ~0x8000u);
        c.faces[static_cast<std::size_t>(l)].push_back(g);
        sources[static_cast<std::size_t>(l)].push_back({});
    }
    // the markers moved
    if (!rules.markers.empty()) {
        auto list = markers(c);
        for (auto& m : list) {
            const auto moved = rules.markers.find(m.name);
            if (moved == rules.markers.end())
                continue;
            m.place = {moved->second[0], moved->second[1], moved->second[2]};
            m.extra = moved->second[3];
        }
        set_markers(&c, list);
    }
    for (int l = 0; l < 3; ++l) {
        if (c.faces[static_cast<std::size_t>(l)].size() > 0x7fff) {
            return fail("more than 32,767 faces of one kind (a node's first face is a 16-bit number)");
        }
    }
    const std::size_t total = c.faces[0].size() + c.faces[1].size() + c.faces[2].size();
    if (total == 0)
        return fail("no face: the model has no triangle with area");

    // the tree over a power-of-two square holding every face
    std::int64_t lo[2] = {INT64_MAX, INT64_MAX}, hi[2] = {INT64_MIN, INT64_MIN};
    for (const auto& list : c.faces) {
        for (const auto& f : list) {
            lo[0] = std::min<std::int64_t>(lo[0], f.bounds[0]);
            lo[1] = std::min<std::int64_t>(lo[1], f.bounds[1]);
            hi[0] = std::max<std::int64_t>(hi[0], f.bounds[2]);
            hi[1] = std::max<std::int64_t>(hi[1], f.bounds[3]);
        }
    }
    const std::int64_t extent = std::max(hi[0] - lo[0], hi[1] - lo[1]) + 2;
    std::int64_t smallest = original.root(3) > 0 ? original.root(3) : 8192;
    std::int64_t size = smallest * 2;
    while (size < extent)
        size *= 2;
    if (size > (std::int64_t{1} << 30))
        return fail("the room is wider than the game's numbers hold");
    smallest = std::max(smallest, size >> (kTreeLevels - 1));
    std::array<std::vector<std::size_t>, 3> order;
    build_tree(&c, static_cast<std::int32_t>((lo[0] + hi[0]) / 2), static_cast<std::int32_t>((lo[1] + hi[1]) / 2),
               static_cast<std::int32_t>(size), static_cast<std::int32_t>(smallest), &order);
    for (int l = 0; l < 3; ++l) {
        for (const std::size_t before : order[static_cast<std::size_t>(l)]) {
            r.face_triangles[static_cast<std::size_t>(l)].push_back(sources[static_cast<std::size_t>(l)][before]);
        }
    }

    // what the modder should know
    r.faces = {c.faces[0].size(), c.faces[1].size(), c.faces[2].size()};
    r.nodes = c.nodes.size();
    r.bytes = write_collision(c).size();
    if (r.dropped > 0)
        r.warnings.push_back({RoomWarning::dropped, {std::to_string(r.dropped)}});
    if (r.passable > 0)
        r.warnings.push_back({RoomWarning::passable, {std::to_string(r.passable)}});
    if (r.bytes > kLargestShippedCollision) {
        const std::size_t times = (r.bytes + kLargestShippedCollision / 2) / kLargestShippedCollision;
        r.warnings.push_back(
            {RoomWarning::too_big,
             {std::to_string(r.bytes), std::to_string(kLargestShippedCollision), std::to_string(times)}});
    }
    if (c.faces[kGround].empty())
        r.warnings.push_back({RoomWarning::no_ground, {}});
    for (std::size_t k = 0; k < original.named.size(); ++k) {
        const std::string name = original.named[k].text();
        bool on = false;
        for (int l = 0; l < 3 && !on; ++l) {
            for (const auto& f : c.faces[static_cast<std::size_t>(l)]) {
                for (std::size_t p = 0; p < 4; ++p)
                    on = on || (slot_names(l, p) && f.slots[p] == k);
            }
        }
        if (!on && (is_gate(name) || name.rfind("col_wall", 0) == 0)) {
            r.warnings.push_back({is_gate(name) ? RoomWarning::gate_unplaced : RoomWarning::wall_unplaced, {name}});
        }
    }
    for (const auto& m : markers(c)) {
        // a ground under it: a ground face holding its x/z, at most a unit above it
        bool under = false;
        for (const auto& g : c.faces[kGround]) {
            if (m.place[0] < g.bounds[0] || m.place[0] > g.bounds[2] || m.place[2] < g.bounds[1] ||
                m.place[2] > g.bounds[3])
                continue;
            if (!holds_point(g, m.place[0], m.place[2]))
                continue;
            const Vec3d n = face_normal(g);
            if (n[1] == 0)
                continue;
            const double y = g.v[0][1] - (n[0] * (m.place[0] - g.v[0][0]) + n[2] * (m.place[2] - g.v[0][2])) / n[1];
            if (y <= m.place[1] + 4096.0)
                under = true;
        }
        if (!under)
            r.warnings.push_back({RoomWarning::marker_floating, {m.name}});
        // a wall through its body, half a unit above its feet
        const Vec3d body{static_cast<double>(m.place[0]), m.place[1] + 2048.0, static_cast<double>(m.place[2])};
        bool in_wall = false;
        for (const auto& w : c.faces[kWall])
            in_wall = in_wall || near_face(w, body);
        if (in_wall) {
            char at[3][32];
            for (int k = 0; k < 3; ++k)
                std::snprintf(at[k], sizeof(at[k]), "%.2f", m.place[static_cast<std::size_t>(k)] / 4096.0);
            r.warnings.push_back({RoomWarning::marker_in_wall, {m.name, at[0], at[1], at[2]}});
        }
    }
    // +0x70: the ground kinds (0-14) its grounds use, as every Days room's (the footsteps Ov002_LoadPeerIntoSlot
    // loads, data_ov002_0207e610; one not loaded is not heard)
    std::uint32_t kinds = 0;
    for (const auto& g : c.faces[kGround])
        if (g.slots[3] <= 14)
            kinds |= 1u << g.slots[3];
    for (std::size_t b = 0; b < 2; ++b)
        c.header[0x70 + b] = static_cast<std::uint8_t>(kinds >> (8 * b) | (b == 1 ? c.header[0x71] & 0x80 : 0));
    *out = std::move(c);
    if (report != nullptr)
        *report = std::move(r);
    return true;
}

std::string warning_text(const RoomWarning& w) {
    auto arg = [&](std::size_t k) { return k < w.args.size() ? w.args[k] : std::string(); };
    switch (w.kind) {
    case RoomWarning::dropped: return arg(0) + " triangles of no area at the game's precision left out";
    case RoomWarning::too_big:
        return "the collision is " + arg(0) + " bytes, " + arg(2) + " times the game's largest room (" + arg(1) +
               "); the port's memory takes it, but a simpler collision model is lighter";
    case RoomWarning::no_ground: return "no ground: a character falls through everything";
    case RoomWarning::gate_unplaced: return arg(0) + " is on no face: its exit cannot be taken";
    case RoomWarning::wall_unplaced: return arg(0) + " is on no face: the wall it opens is not there";
    case RoomWarning::name_kept: return arg(0) + " kept where the game had it (its faces copied from the original)";
    case RoomWarning::marker_floating: return "marker " + arg(0) + " has no ground under it";
    case RoomWarning::collision_shared: return "room " + arg(0) + " uses the same collision: it changes too";
    case RoomWarning::model_shared:
        return "room " + arg(0) + " draws model " + arg(1) + " too: it changes there as well";
    case RoomWarning::passable:
        return arg(0) +
               " triangles of translucent materials left out of the collision: nothing stands on them or stops at them";
    case RoomWarning::marker_in_wall:
        return "marker " + arg(0) + " stands in a wall (at " + arg(1) + " " + arg(2) + " " + arg(3) + ")";
    }
    return {};
}

bool ground_under(const RoomCollision& c, double x, double z, double top, double* y) {
    bool found = false;
    for (const auto& g : c.faces[kGround]) {
        if (x < g.bounds[0] || x > g.bounds[2] || z < g.bounds[1] || z > g.bounds[3] || g.corners < 3)
            continue;
        int sign = 0;
        bool inside = true;
        for (std::size_t i = 0; i < g.corners && inside; ++i) {
            const auto& a = g.v[i];
            const auto& b = g.v[(i + 1) % g.corners];
            const double cz =
                (static_cast<double>(b[0]) - a[0]) * (z - a[2]) - (static_cast<double>(b[2]) - a[2]) * (x - a[0]);
            const int s = cz > 0 ? 1 : cz < 0 ? -1 : 0;
            if (s != 0 && sign != 0 && s != sign)
                inside = false;
            if (s != 0)
                sign = s;
        }
        if (!inside)
            continue;
        const double e0[3] = {static_cast<double>(g.v[1][0]) - g.v[0][0], static_cast<double>(g.v[1][1]) - g.v[0][1],
                              static_cast<double>(g.v[1][2]) - g.v[0][2]};
        const double e1[3] = {static_cast<double>(g.v[2][0]) - g.v[0][0], static_cast<double>(g.v[2][1]) - g.v[0][1],
                              static_cast<double>(g.v[2][2]) - g.v[0][2]};
        const double n[3] = {e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2],
                             e0[0] * e1[1] - e0[1] * e1[0]};
        if (n[1] == 0)
            continue;
        const double h = g.v[0][1] - (n[0] * (x - g.v[0][0]) + n[2] * (z - g.v[0][2])) / n[1];
        if (h <= top && (!found || h > *y)) {
            *y = h;
            found = true;
        }
    }
    return found;
}

std::string check_collision(const RoomCollision& built, const RoomCollision& original) {
    const auto bytes = write_collision(built);
    RoomCollision back;
    std::string why;
    if (!parse_collision(bytes, &back, &why))
        return "it does not read back: " + why;
    if (write_collision(back) != bytes)
        return "it does not write back the same";
    if (built.header.size() != 0xb0)
        return "no header";
    if ((built.header[0x75] & 0x80) != 0)
        return "the header says its pointers are resolved";
    for (int l = 0; l < 3; ++l) {
        const auto& list = built.faces[static_cast<std::size_t>(l)];
        if (list.size() > 0x7fff)
            return "more faces of one kind than a node can point at";
        for (std::size_t j = 0; j < list.size(); ++j) {
            const RoomFace& f = list[j];
            const std::string at = "list " + std::to_string(l) + " face " + std::to_string(j);
            if (f.corners < 3 || f.corners > 4)
                return at + ": " + std::to_string(f.corners) + " corners";
            if (f.bounds != bounds_of(f))
                return at + ": bounds not its corners'";
            if (!convex(f))
                return at + ": not convex, or no area (no plane the game can build)";
            for (std::size_t p = 0; p < 4; ++p) {
                if (slot_names(l, p) && f.slots[p] != 0xff && f.slots[p] >= built.named.size())
                    return at + ": a slot past the names";
            }
        }
    }
    const std::string tree = check_tree(built);
    if (!tree.empty())
        return "the tree: " + tree;
    for (const auto& n : original.named) {
        bool kept = false;
        for (const auto& m : built.named)
            kept = kept || m.text() == n.text();
        if (!kept)
            return "the room's name " + n.text() + " is gone";
    }
    return {};
}

}  // namespace khdays::assets::days
