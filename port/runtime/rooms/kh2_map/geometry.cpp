// The maps' matrices, corners and triangles.
#include "geometry.h"
#include "map.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <unordered_map>
#include <vector>

namespace khdays::kh2_map {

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
    struct Hash {
        std::size_t operator()(const std::array<long, 3> &k) const
        {
            const auto part = [](long v) { return static_cast<std::size_t>(static_cast<unsigned long>(v)); };
            return part(k[0]) * 73856093U ^ part(k[1]) * 19349663U ^ part(k[2]) * 83492791U;
        }
    };
    std::unordered_map<std::array<long, 3>, std::size_t, Hash> at;
    at.reserve(triangles.size());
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

} // namespace khdays::kh2_map
