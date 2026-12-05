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

std::array<double, 3> Similarity::apply(const std::array<double, 3>& p) const {
    const double c = std::cos(turn), s = std::sin(turn);
    return {scale * (c * p[0] + s * p[2]) + shift[0], scale * p[1] + shift[1],
            scale * (-s * p[0] + c * p[2]) + shift[2]};
}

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
    return falloff > 0.0 && off < falloff ? 1.0 - off / falloff : 0.0;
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

std::array<double, 3> MapWarp::apply(const std::array<double, 3>& p) const {
    const double w = p[1] >= y_lo && p[1] <= y_hi ? weight(p[static_cast<std::size_t>(across)]) : 0.0;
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

std::vector<MapWarp::Face> MapWarp::pieces(const Face& face) const {
    const auto along = static_cast<std::size_t>(axis);
    bool reached = false, within = rise;
    for (const auto& c : face) {
        reached = reached || weight(c[static_cast<std::size_t>(across)]) > 0.0;
        within = within && c[1] >= y_lo && c[1] <= y_hi;
    }
    if (!reached || !within)
        return {face};
    constexpr float kOn = 1e-3F;  // a corner this near a knot is on it
    std::vector<Face> out{face};
    for (const auto& knot : knots) {
        const auto at = static_cast<float>(knot[0]);
        std::vector<Face> next;
        for (const Face& f : out)
            for (const float side : {1.0F, -1.0F}) {
                std::vector<std::array<float, 3>> poly;
                bool any = false;
                for (std::size_t i = 0; i < 3; ++i) {
                    const auto &a = f[i], &b = f[(i + 1) % 3];
                    const float da = side * (a[along] - at), db = side * (b[along] - at);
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
        out = std::move(next);
    }
    return out;
}

bool parse_map_warp(const std::string& words, MapWarp* out) {
    std::istringstream in(words);
    MapWarp w;
    std::string axis, across;
    if (!(in >> axis >> across >> w.lo >> w.hi >> w.falloff) || (axis != "x" && axis != "z") ||
        (across != "x" && across != "z") || axis == across)
        return false;
    w.axis = axis == "x" ? 0 : 2;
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
    std::size_t i = 0;
    const auto number = [&items](std::size_t at, double* v) {
        std::istringstream n(items[at]);
        return static_cast<bool>(n >> *v);
    };
    for (std::array<double, 2> k{}; i + 1 < items.size() && items[i] != "y"; i += 2) {
        if (!number(i, &k[0]) || !number(i + 1, &k[1]))
            return false;
        w.knots.push_back(k);
    }
    if (i < items.size()) {
        if (items[i] != "y" || i + 3 != items.size() || !number(i + 1, &w.y_lo) || !number(i + 2, &w.y_hi))
            return false;
        if (w.y_lo > w.y_hi)
            std::swap(w.y_lo, w.y_hi);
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

MapFrame MapFrame::undoing(const Similarity& f) {
    // p = Ry(-turn) (p' - shift) / scale
    MapFrame m;
    const double s = f.scale > 0.0 ? f.scale : 1.0;
    m.scale = {1.0 / s, 1.0 / s, 1.0 / s};
    m.turn = {-f.turn * 180.0 / 3.14159265358979323846, 0.0, 0.0};
    const double c = std::cos(-f.turn), n = std::sin(-f.turn);
    m.shift = {-(c * f.shift[0] + n * f.shift[2]) / s, -f.shift[1] / s, -(-n * f.shift[0] + c * f.shift[2]) / s};
    return m;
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

std::int32_t Similarity::apply_facing(std::int32_t facing) const {
    // a way (sin h, cos h) turned: (sin (h + turn), cos (h + turn))
    const double steps = turn / (2.0 * 3.14159265358979323846) * 65536.0;
    return static_cast<std::int32_t>((static_cast<std::int64_t>(facing) + std::llround(steps)) & 0xffff) |
           (facing & ~0xffff);
}

void transform_collision(RoomCollision* c, const Similarity& f) {
    if (c == nullptr || f.identity())
        return;
    const auto moved = [&](const std::array<std::int32_t, 3>& v) {
        const auto p = f.apply({v[0] / 4096.0, v[1] / 4096.0, v[2] / 4096.0});
        return std::array<std::int32_t, 3>{static_cast<std::int32_t>(std::lround(p[0] * 4096.0)),
                                           static_cast<std::int32_t>(std::lround(p[1] * 4096.0)),
                                           static_cast<std::int32_t>(std::lround(p[2] * 4096.0))};
    };
    for (int l = 0; l < 3; ++l) {
        for (RoomFace& face : c->faces[static_cast<std::size_t>(l)]) {
            for (std::size_t k = 0; k < face.corners && k < face.v.size(); ++k)
                face.v[k] = moved(face.v[k]);
            face.bounds = bounds_of(face);
            compute_planes(l, &face);
        }
    }
    auto m = markers(*c);
    for (Marker& marker : m) {
        marker.place = moved(marker.place);
        marker.extra = f.apply_facing(marker.extra);
    }
    set_markers(c, m);
}

namespace {

// The thin-plate spline's kernel, r^2 log r, from r^2
double spline_kernel(double r2) {
    return r2 > 1e-12 ? 0.5 * r2 * std::log(r2) : 0.0;
}

// `a` (n x n, row-major) x = `b` (n x 2) in place by elimination; false when singular
bool solve(std::vector<double>& a, std::vector<std::array<double, 2>>& b) {
    const std::size_t n = b.size();
    for (std::size_t c = 0; c < n; ++c) {
        std::size_t best = c;
        for (std::size_t r = c + 1; r < n; ++r)
            if (std::fabs(a[r * n + c]) > std::fabs(a[best * n + c]))
                best = r;
        if (std::fabs(a[best * n + c]) < 1e-9)
            return false;
        if (best != c) {
            for (std::size_t k = 0; k < n; ++k)
                std::swap(a[c * n + k], a[best * n + k]);
            std::swap(b[c], b[best]);
        }
        for (std::size_t r = 0; r < n; ++r) {
            if (r == c)
                continue;
            const double m = a[r * n + c] / a[c * n + c];
            if (m == 0.0)
                continue;
            for (std::size_t k = c; k < n; ++k)
                a[r * n + k] -= m * a[c * n + k];
            b[r][0] -= m * b[c][0];
            b[r][1] -= m * b[c][1];
        }
    }
    for (std::size_t c = 0; c < n; ++c) {
        b[c][0] /= a[c * n + c];
        b[c][1] /= a[c * n + c];
    }
    return true;
}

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

RoomMove::RoomMove(const Similarity& fit, std::vector<Pin> pins) : fit_(fit), pins_(std::move(pins)) {
    const std::size_t n = pins_.size();
    if (n == 0)
        return;
    // what the fit misses at each pin, spread by a spline exact at every pin: its affine part (1, x, z) with three
    // pins or more not in a line, else a constant (the misses' mean)
    std::vector<std::array<double, 2>> miss(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto p = fit_.apply({pins_[i].x, 0.0, pins_[i].z});
        miss[i] = {pins_[i].map_x - p[0], pins_[i].map_z - p[2]};
    }
    for (const std::size_t terms : {std::size_t{3}, std::size_t{1}}) {
        if (n < terms)
            continue;
        const std::size_t size = n + terms;
        std::vector<double> a(size * size, 0.0);
        std::vector<std::array<double, 2>> b(size, {0.0, 0.0});
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                const double dx = pins_[i].x - pins_[j].x, dz = pins_[i].z - pins_[j].z;
                a[i * size + j] = spline_kernel(dx * dx + dz * dz);
            }
            const double row[3] = {1.0, pins_[i].x, pins_[i].z};
            for (std::size_t k = 0; k < terms; ++k) {
                a[i * size + n + k] = row[k];
                a[(n + k) * size + i] = row[k];
            }
            b[i] = miss[i];
        }
        if (!solve(a, b))
            continue;
        weights_.assign(b.begin(), b.begin() + static_cast<std::ptrdiff_t>(n));
        affine_ = {};
        for (std::size_t k = 0; k < terms; ++k)
            affine_[k] = b[n + k];
        return;
    }
    // (pins all at one place: the misses' mean)
    weights_.assign(n, {0.0, 0.0});
    affine_ = {};
    for (const auto& m : miss) {
        affine_[0][0] += m[0] / static_cast<double>(n);
        affine_[0][1] += m[1] / static_cast<double>(n);
    }
}

void RoomMove::set_grounds(GroundTriangles room, GroundTriangles map) {
    room_grounds_ = std::move(room);
    map_grounds_ = std::move(map);
}

std::array<double, 2> RoomMove::plan(double x, double z) const {
    const auto p = fit_.apply({x, 0.0, z});
    std::array<double, 2> out{p[0], p[2]};
    if (pins_.empty())
        return out;
    for (std::size_t k = 0; k < 2; ++k)
        out[k] += affine_[0][k] + affine_[1][k] * x + affine_[2][k] * z;
    for (std::size_t i = 0; i < pins_.size(); ++i) {
        const double dx = x - pins_[i].x, dz = z - pins_[i].z;
        const double u = spline_kernel(dx * dx + dz * dz);
        out[0] += weights_[i][0] * u;
        out[1] += weights_[i][1] * u;
    }
    return out;
}

std::array<double, 3> RoomMove::apply_flat(const std::array<double, 3>& p) const {
    const auto q = plan(p[0], p[2]);
    return {q[0], fit_.scale * p[1] + fit_.shift[1], q[1]};
}

namespace {
// Whether two points are one (a step's point read in 20.12 from what the settings wrote in decimals)
bool same_point(const std::array<double, 3>& a, const std::array<double, 3>& b) {
    constexpr double kNear = 0.002;
    return std::fabs(a[0] - b[0]) < kNear && std::fabs(a[1] - b[1]) < kNear && std::fabs(a[2] - b[2]) < kNear;
}
}  // namespace

std::array<double, 3> RoomMove::apply(const std::array<double, 3>& p) const {
    return apply_standing(p, std::numeric_limits<double>::infinity());
}

namespace {
// How far over the room's ground a place hangs rather than stands (a choice: over every mission's places in the rooms made
// from KH2's maps, those whose floor the map has more than 0.35 higher or lower are all under 1.5 up)
constexpr double kHangs = 2.0;
}  // namespace

std::array<double, 3> RoomMove::apply_standing(const std::array<double, 3>& p, double most) const {
    for (const Placed& h : places_)
        if (same_point(p, h.at))
            return h.map;
    auto out = apply_flat(p);
    // its height over the room's ground it stands over, scaled as the fit scales the room, over the map's ground at
    // its new place (the one nearest where the fit puts the room's: the same floor of several). Scaled: a shadow glob
    // set on a wall finds the face nearest it (Ov294_TickEnemyAi), at the same place on the map's wall
    double room_ground = 0, map_ground = 0;
    if (!ground_below(room_grounds_, p[0], p[2], p[1], &room_ground))
        return out;
    const double expected = fit_.scale * room_ground + fit_.shift[1];
    if (!ground_nearest(map_grounds_, out[0], out[2], expected, &map_ground))
        return out;
    constexpr double kReach = 4.0;  // further: not the same floor (a pit, a roof): the fit's height
    if (std::fabs(map_ground - expected) > kReach)
        return out;
    ground_below(map_grounds_, out[0], out[2], map_ground, &map_ground);  // (on top of a plate lying on it)
    const double over = std::min(p[1] - room_ground, most);
    // what hangs over the ground (a glob on a wall, a flier) keeps the room's height, as the walls about it do, the
    // floor under it being no measure of it; but no nearer the map's floor than what still stands on one
    out[1] = over > kHangs ? std::max(out[1], map_ground + fit_.scale * kHangs) : map_ground + fit_.scale * over;
    return out;
}

void RoomMove::jacobian(double x, double z, double j[2][2]) const {
    constexpr double h = 0.05;
    const auto x0 = plan(x - h, z), x1 = plan(x + h, z), z0 = plan(x, z - h), z1 = plan(x, z + h);
    for (std::size_t k = 0; k < 2; ++k) {
        j[k][0] = (x1[k] - x0[k]) / (2 * h);
        j[k][1] = (z1[k] - z0[k]) / (2 * h);
    }
}

double RoomMove::turn_at(double x, double z) const {
    if (pins_.empty())
        return fit_.turn;
    // the rotation nearest the plan's change there: for s Ry(t), j = s [[cos, sin], [-sin, cos]]
    double j[2][2];
    jacobian(x, z, j);
    return std::atan2(j[0][1] - j[1][0], j[0][0] + j[1][1]);
}

double RoomMove::scale_at(double x, double z) const {
    if (pins_.empty())
        return fit_.scale;
    double j[2][2];
    jacobian(x, z, j);
    return std::sqrt(std::fabs(j[0][0] * j[1][1] - j[0][1] * j[1][0]));
}

double RoomMove::length_scale(const std::array<double, 3>& p) const {
    for (const Grown& g : growths_)
        if (same_point(p, g.at))
            return g.factor;
    return scale_at(p[0], p[2]);
}

std::int32_t RoomMove::apply_facing(std::int32_t facing, double x, double z) const {
    Similarity turn = fit_;
    turn.turn = turn_at(x, z);
    return turn.apply_facing(facing);
}

std::array<double, 3> RoomMove::unapply(const std::array<double, 3>& p) const {
    // the fit's inverse, then Newton's steps on the plan
    const double c = std::cos(fit_.turn), s = std::sin(fit_.turn);
    const double mx = (p[0] - fit_.shift[0]) / fit_.scale, mz = (p[2] - fit_.shift[2]) / fit_.scale;
    double x = c * mx - s * mz, z = s * mx + c * mz;
    for (int step = 0; step < 16 && !pins_.empty(); ++step) {
        const auto q = plan(x, z);
        const double ex = q[0] - p[0], ez = q[1] - p[2];
        if (ex * ex + ez * ez < 1e-12)
            break;
        double j[2][2];
        jacobian(x, z, j);
        const double det = j[0][0] * j[1][1] - j[0][1] * j[1][0];
        if (std::fabs(det) < 1e-9)
            break;
        x -= (j[1][1] * ex - j[0][1] * ez) / det;
        z -= (-j[1][0] * ex + j[0][0] * ez) / det;
    }
    return {x, (p[1] - fit_.shift[1]) / fit_.scale, z};
}

std::array<double, 3> RoomMove::unapply_grounded(const std::array<double, 3>& p) const {
    for (const Placed& h : places_)
        if (same_point(p, h.map))
            return h.at;
    auto out = unapply(p);
    const auto hung = out;  // (at the room's height by the fit)
    // apply()'s rule the other way: its height over the map's ground, over the room's ground at the room's place
    double map_ground = 0, room_ground = 0;
    if (!ground_below(map_grounds_, p[0], p[2], p[1], &map_ground))
        return out;
    const double expected = (map_ground - fit_.shift[1]) / fit_.scale;
    if (!ground_nearest(room_grounds_, out[0], out[2], expected, &room_ground))
        return out;
    constexpr double kReach = 4.0;
    if (std::fabs(room_ground - expected) > kReach / fit_.scale)
        return out;
    ground_below(room_grounds_, out[0], out[2], room_ground, &room_ground);
    out[1] = room_ground + (p[1] - map_ground) / fit_.scale;
    // (apply() may pick another of the map's grounds where two lie near: one step towards what it gives)
    const auto back = apply(out);
    out[1] += p[1] - back[1];
    // standing first: a roof the map has lower is under the room's, where the same point would hang over the street
    const auto misses = [&](const std::array<double, 3>& q) { return std::fabs(apply(q)[1] - p[1]) > 1e-6; };
    return misses(out) && !misses(hung) ? hung : out;
}

void transform_collision(RoomCollision* c, const RoomMove& m) {
    if (c == nullptr || (m.identity() && !m.grounded()))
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
            for (std::size_t k = 0; k < face.corners && k < face.v.size(); ++k)
                face.v[k] = fx(m.apply_flat(units(face.v[k])));
            face.bounds = bounds_of(face);
            compute_planes(l, &face);
        }
    }
    auto ms = markers(*c);
    for (Marker& marker : ms) {
        const auto at = units(marker.place);
        const bool arrival = marker.name.rfind("pent", 0) == 0;
        marker.place = fx(arrival ? m.apply_standing(at, kArrivalHeight) : m.apply(at));
        marker.extra = m.apply_facing(marker.extra, at[0], at[2]);
    }
    set_markers(c, ms);
}

void compute_planes(int list, RoomFace* f) {
    (void)list;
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
                used[u] = true;
                pieces.push_back({{x, p, y, q}, t, {a.index, tris[u].index}});
                joined = true;
                break;
            }
        }
        if (!joined)
            pieces.push_back({{a.id[0], a.id[1], a.id[2]}, t, {a.index}});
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
            // slot 3 and the last word (its colour for a character on it): the nearest original ground's, the kind
            // the source's if given
            const Vec3d mid = {(static_cast<double>(f.bounds[0]) + f.bounds[2]) / 2, static_cast<double>(f.v[0][1]),
                               (static_cast<double>(f.bounds[1]) + f.bounds[3]) / 2};
            double best = -1;
            for (const auto& g : original.faces[kGround]) {
                const Vec3d gm = {(static_cast<double>(g.bounds[0]) + g.bounds[2]) / 2, static_cast<double>(g.v[0][1]),
                                  (static_cast<double>(g.bounds[1]) + g.bounds[3]) / 2};
                const Vec3d d{gm[0] - mid[0], gm[1] - mid[1], gm[2] - mid[2]};
                if (best < 0 || dot(d, d) < best) {
                    best = dot(d, d);
                    f.slots[3] = g.slots[3];
                    f.extra = g.extra;
                }
            }
            if (tri.kind >= 0)
                f.slots[3] = static_cast<std::uint8_t>(tri.kind);
        }
        compute_planes(list, &f);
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
            compute_planes(l, &g);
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
