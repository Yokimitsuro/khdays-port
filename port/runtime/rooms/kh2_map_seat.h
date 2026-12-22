// `move_pieces ... seat <reach>` (docs/KH2_MAPS.md): where a moved piece's open foot goes to meet the ground it is put
// on. KH1's walls and stones have no underside: the edges one face alone has, at the bottom of it, are their foot,
// shaped to KH1's own slope there.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

namespace khdays::kh2_map {

class FootSeat final {
public:
    using Point = std::array<double, 3>;
    using Face = std::array<Point, 3>;
    using Key = std::array<long, 3>;
    static constexpr double kUnder = 0.05; // how far into the ground a foot is put

    static Key key(const Point &p)
    {
        return {std::lround(p[0] * 1000.0), std::lround(p[1] * 1000.0), std::lround(p[2] * 1000.0)};
    }

    // `ground(x, z, y, reach)`: the ground's height there nearest to y, NaN when none is within the reach.
    // The foot corners that go down, each with its new height; one that is in the ground already stays
    template <typename Ground>
    static std::map<Key, double> lowered(const std::vector<Face> &piece, double reach, const Ground &ground)
    {
        std::map<std::pair<Key, Key>, std::vector<std::pair<std::size_t, std::size_t>>> sides;
        for (std::size_t f = 0; f < piece.size(); ++f)
            for (std::size_t k = 0; k < 3; ++k) {
                Key a = key(piece[f][k]), b = key(piece[f][(k + 1) % 3]);
                if (b < a)
                    std::swap(a, b);
                sides[{a, b}].push_back({f, k});
            }
        std::map<Key, double> to;
        std::vector<std::pair<Point, Point>> feet;
        for (const auto &[ends, of] : sides) {
            if (of.size() != 1 || ends.first == ends.second)
                continue;
            const Face &t = piece[of[0].first];
            const Point &a = t[of[0].second], &b = t[(of[0].second + 1) % 3], &c = t[(of[0].second + 2) % 3];
            const double run = std::hypot(b[0] - a[0], b[2] - a[2]), rise = std::fabs(b[1] - a[1]);
            if (rise > run || c[1] < (a[1] + b[1]) / 2.0 + 0.02)
                continue; // (a side's edge, or a top's)
            feet.push_back({a, b});
            to.try_emplace(key(a), a[1]);
            to.try_emplace(key(b), b[1]);
        }
        // each foot edge under the ground all along it: what it lacks anywhere taken off both its ends
        for (int pass = 0; pass < 6; ++pass)
            for (const auto &[a, b] : feet) {
                double &ya = to.at(key(a)), &yb = to.at(key(b)), lack = 0.0;
                const auto over = [&, &a = a, &b = b](double s) { // (0 where no ground is within the reach)
                    const double g =
                        ground(a[0] + (b[0] - a[0]) * s, a[2] + (b[2] - a[2]) * s, a[1] + (b[1] - a[1]) * s, reach);
                    return std::isnan(g) ? 0.0 : std::max(ya + (yb - ya) * s - (g - kUnder), 0.0);
                };
                ya -= over(0.0), yb -= over(1.0);
                constexpr int kPlaces = 12;
                for (int i = 1; i < kPlaces; ++i)
                    lack = std::max(lack, over(static_cast<double>(i) / kPlaces));
                ya -= lack, yb -= lack;
            }
        for (auto at = to.begin(); at != to.end();)
            at = static_cast<double>(at->first[1]) / 1000.0 - at->second < 1e-3 ? to.erase(at) : std::next(at);
        return to;
    }
};

} // namespace khdays::kh2_map
