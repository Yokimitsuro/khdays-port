#include "core/rooms/kh2_room_move.h"

#include "khdays/assets/kh2_effect.h"
#include "khdays/assets/kh2_map.h"
#include "khdays/assets/kh2_room.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

namespace studio {

namespace fs = std::filesystem;
namespace kh2 = khdays::assets::kh2;
namespace days = khdays::assets::days;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr float kDaysPerKh2 = 0.01f;  // as the port draws the map (kh2_map.cpp)

std::vector<std::uint8_t> read_file(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

fs::path in_mods(const std::vector<Mod>& mods, const std::string& relative) {
    std::error_code ec;
    for (const Mod& m : mods) {
        const fs::path p = m.dir / fs::path(std::u8string(relative.begin(), relative.end()));
        if (fs::is_regular_file(p, ec))
            return p;
    }
    return {};
}

using P2 = std::array<double, 2>;

// Points on triangles, about `step` apart (a lattice over each), with their triangle's way in the floor plan
void sample(const std::array<std::array<double, 3>, 3>& t, double step, double ylo, double yhi, std::vector<P2>* points,
            std::vector<P2>* ways) {
    const double e0[3] = {t[1][0] - t[0][0], t[1][1] - t[0][1], t[1][2] - t[0][2]};
    const double e1[3] = {t[2][0] - t[0][0], t[2][1] - t[0][1], t[2][2] - t[0][2]};
    const double n[3] = {e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2], e0[0] * e1[1] - e0[1] * e1[0]};
    const double len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (len <= 0 || std::fabs(n[1] / len) > 0.3)
        return;  // not upright
    const double flat = std::hypot(n[0], n[2]);
    if (flat <= 0)
        return;
    const P2 way{n[0] / flat, n[2] / flat};
    const double longest = std::max({std::hypot(e0[0], e0[1], e0[2]), std::hypot(e1[0], e1[1], e1[2]),
                                     std::hypot(t[2][0] - t[1][0], t[2][1] - t[1][1], t[2][2] - t[1][2])});
    const int k = std::max(1, static_cast<int>(std::ceil(longest / step)));
    for (int i = 0; i <= k; ++i)
        for (int j = 0; i + j <= k; ++j) {
            const double a = static_cast<double>(i) / k, b = static_cast<double>(j) / k;
            const double y = t[0][1] + a * e0[1] + b * e1[1];
            if (y < ylo || y > yhi)
                continue;
            points->push_back({t[0][0] + a * e0[0] + b * e1[0], t[0][2] + a * e0[2] + b * e1[2]});
            ways->push_back(way);
        }
}

// The nearest of a cloud's points, by a flat grid of cells as large as the farthest looked at
class Near {
public:
    Near(const std::vector<P2>& q, double reach) : q_(q), size_(0.25), reach_(reach) {
        if (q.empty())
            return;
        lo_ = q[0];
        P2 hi = q[0];
        for (const P2& p : q) {
            lo_ = {std::min(lo_[0], p[0]), std::min(lo_[1], p[1])};
            hi = {std::max(hi[0], p[0]), std::max(hi[1], p[1])};
        }
        w_ = static_cast<long>((hi[0] - lo_[0]) / size_) + 1;
        h_ = static_cast<long>((hi[1] - lo_[1]) / size_) + 1;
        start_.assign(static_cast<std::size_t>(w_ * h_) + 1, 0);
        for (const P2& p : q)
            ++start_[static_cast<std::size_t>(cell(p)) + 1];
        for (std::size_t i = 1; i < start_.size(); ++i)
            start_[i] += start_[i - 1];
        order_.resize(q.size());
        std::vector<std::size_t> fill(start_.begin(), start_.end() - 1);
        for (std::size_t i = 0; i < q.size(); ++i)
            order_[fill[static_cast<std::size_t>(cell(q[i]))]++] = i;
    }
    // the distance (infinite past `reach`) and which: rings of cells about the point, out to where nothing nearer can be
    double operator()(const P2& p, std::size_t* which) const {
        if (q_.empty())
            return 1e300;
        const long cx = static_cast<long>(std::floor((p[0] - lo_[0]) / size_));
        const long cz = static_cast<long>(std::floor((p[1] - lo_[1]) / size_));
        const long rings = static_cast<long>(std::ceil(reach_ / size_));
        double best = 1e300;
        for (long r = 0; r <= rings; ++r) {
            for (long a = cx - r; a <= cx + r; ++a)
                for (long b = cz - r; b <= cz + r; ++b) {
                    if ((std::labs(a - cx) != r && std::labs(b - cz) != r) || a < 0 || b < 0 || a >= w_ || b >= h_)
                        continue;  // (the ring's own cells)
                    const std::size_t c = static_cast<std::size_t>(b * w_ + a);
                    for (std::size_t k = start_[c]; k < start_[c + 1]; ++k) {
                        const P2& o = q_[order_[k]];
                        const double d = (o[0] - p[0]) * (o[0] - p[0]) + (o[1] - p[1]) * (o[1] - p[1]);
                        if (d < best) {
                            best = d;
                            *which = order_[k];
                        }
                    }
                }
            if (best < 1e299 && std::sqrt(best) <= static_cast<double>(r) * size_)
                break;  // the next ring is farther than what was found
        }
        return best < reach_ * reach_ ? std::sqrt(best) : 1e300;
    }

private:
    long cell(const P2& p) const {
        return static_cast<long>((p[1] - lo_[1]) / size_) * w_ + static_cast<long>((p[0] - lo_[0]) / size_);
    }
    const std::vector<P2>& q_;
    double size_, reach_;
    P2 lo_{0, 0};
    long w_ = 0, h_ = 0;
    std::vector<std::size_t> start_, order_;
};

struct Clouds {
    std::vector<P2> room, room_ways;  // the room's walls, its own frame
    std::vector<P2> map, map_ways;    // the map's
    std::vector<P2> floor;            // the room's floor, for the bend
    std::array<double, 4> floor_box{1e300, 1e300, -1e300, -1e300};
};

Clouds clouds(const RoomCollision& room, const Kh2MapGeometry& map, const Similarity& fit, PinSearch search) {
    Clouds c;
    if (search.heights[0] > search.heights[1]) {  // the room's floors' heights, on the map
        double lo = 1e300, hi = -1e300;
        for (const RoomFace& f : room.faces[kGround])
            for (std::size_t k = 0; k < f.corners && k < f.v.size(); ++k) {
                lo = std::min(lo, f.v[k][1] / 4096.0);
                hi = std::max(hi, f.v[k][1] / 4096.0);
            }
        if (lo > hi)
            lo = hi = 0;
        search.heights = {lo * fit.scale + fit.shift[1] - 1.0, hi * fit.scale + fit.shift[1] + 3.0};
    }
    const double ylo = (search.heights[0] - fit.shift[1]) / fit.scale,
                 yhi = (search.heights[1] - fit.shift[1]) / fit.scale;
    for (const RoomFace& f : room.faces[kWall])
        for (std::size_t k = 2; k < f.corners && k < f.v.size(); ++k) {
            const auto at = [&](std::size_t j) {
                return std::array<double, 3>{f.v[j][0] / 4096.0, f.v[j][1] / 4096.0, f.v[j][2] / 4096.0};
            };
            sample({at(0), at(k - 1), at(k)}, 0.25, ylo, yhi, &c.room, &c.room_ways);
        }
    for (const RoomFace& f : room.faces[kGround])
        for (std::size_t k = 2; k < f.corners && k < f.v.size(); ++k) {
            for (const std::size_t j : {std::size_t{0}, k - 1, k}) {
                c.floor_box[0] = std::min(c.floor_box[0], f.v[j][0] / 4096.0);
                c.floor_box[1] = std::min(c.floor_box[1], f.v[j][2] / 4096.0);
                c.floor_box[2] = std::max(c.floor_box[2], f.v[j][0] / 4096.0);
                c.floor_box[3] = std::max(c.floor_box[3], f.v[j][2] / 4096.0);
            }
            // a lattice over the floor (its points' plan)
            const auto& a = f.v[0];
            const auto& b = f.v[k - 1];
            const auto& d = f.v[k];
            const double longest =
                std::max({std::hypot(b[0] - a[0], b[2] - a[2]), std::hypot(d[0] - a[0], d[2] - a[2])}) / 4096.0;
            const int n = std::max(1, static_cast<int>(std::ceil(longest / 1.0)));
            for (int i = 0; i <= n; ++i)
                for (int j = 0; i + j <= n; ++j) {
                    const double u = static_cast<double>(i) / n, v = static_cast<double>(j) / n;
                    c.floor.push_back({(a[0] + u * (b[0] - a[0]) + v * (d[0] - a[0])) / 4096.0,
                                       (a[2] + u * (b[2] - a[2]) + v * (d[2] - a[2])) / 4096.0});
                }
        }
    // the map's walls about where the room lands
    std::array<double, 4> box{1e300, 1e300, -1e300, -1e300};
    const RoomMove flat(fit, {});
    for (const P2& p : c.room) {
        const auto q = flat.plan(p[0], p[1]);
        box = {std::min(box[0], q[0]), std::min(box[1], q[1]), std::max(box[2], q[0]), std::max(box[3], q[1])};
    }
    for (const auto& t : map.walls) {
        std::array<std::array<double, 3>, 3> d{};
        bool near = false;
        for (std::size_t j = 0; j < 3; ++j) {
            for (std::size_t k = 0; k < 3; ++k)
                d[j][k] = t[j][k];
            near =
                near || (d[j][0] > box[0] - 5 && d[j][0] < box[2] + 5 && d[j][2] > box[1] - 5 && d[j][2] < box[3] + 5);
        }
        if (near)
            sample(d, 0.15, search.heights[0], search.heights[1], &c.map, &c.map_ways);
    }
    return c;
}

struct Local {
    bool ok = false;
    P2 miss{0, 0};
    double hold = 0, median = 0;  // how well both ways are held (0 .. 0.5); the walls' median distance after
};

// The translation taking `points` (moved, the map's frame) onto the map's walls nearest, point to line
Local align(const std::vector<P2>& points, const Near& near, const Clouds& c) {
    constexpr double kTrim = 1.2;
    Local out;
    P2 t{0, 0};
    for (int round = 0; round < 12; ++round) {
        double a00 = 0, a01 = 0, a11 = 0, b0 = 0, b1 = 0;
        int kept = 0;
        for (const P2& p : points) {
            std::size_t j = 0;
            const P2 moved{p[0] + t[0], p[1] + t[1]};
            if (near(moved, &j) >= kTrim)
                continue;
            const P2& n = c.map_ways[j];
            const double r = (c.map[j][0] - moved[0]) * n[0] + (c.map[j][1] - moved[1]) * n[1];
            a00 += n[0] * n[0];
            a01 += n[0] * n[1];
            a11 += n[1] * n[1];
            b0 += n[0] * r;
            b1 += n[1] * r;
            ++kept;
        }
        if (kept < 20)
            return out;
        const double tr = a00 + a11, det = a00 * a11 - a01 * a01;
        const double smallest = tr / 2 - std::sqrt(std::max(0.0, tr * tr / 4 - det));
        out.hold = smallest / kept;
        if (out.hold < 0.08 || std::fabs(det) < 1e-12)
            return out;  // it slides along its walls
        const P2 dt{(a11 * b0 - a01 * b1) / det, (a00 * b1 - a01 * b0) / det};
        t = {t[0] + dt[0], t[1] + dt[1]};
        if (std::hypot(dt[0], dt[1]) < 1e-4)
            break;
    }
    std::vector<double> d;
    for (const P2& p : points) {
        std::size_t j = 0;
        const double e = near({p[0] + t[0], p[1] + t[1]}, &j);
        if (e < kTrim)
            d.push_back(e);
    }
    if (d.empty())
        return out;
    std::nth_element(d.begin(), d.begin() + static_cast<std::ptrdiff_t>(d.size() / 2), d.end());
    out.median = d[d.size() / 2];
    out.miss = t;
    out.ok = true;
    return out;
}

// The room's walls' distances to the map's (capped at 1: a wall the map lacks counts at most that)
struct Score {
    double mean = 0, median = 0, quarter = 0;
};
Score score(const RoomMove& m, const Clouds& c, const Near& near) {
    Score s;
    std::vector<double> d;
    d.reserve(c.room.size());
    for (const P2& p : c.room) {
        std::size_t j = 0;
        d.push_back(std::min(1.0, near(m.plan(p[0], p[1]), &j)));
    }
    if (d.empty())
        return s;
    for (const double e : d) {
        s.mean += e;
        s.quarter += e < 0.25 ? 1 : 0;
    }
    s.mean /= static_cast<double>(d.size());
    s.quarter /= static_cast<double>(d.size());
    std::nth_element(d.begin(), d.begin() + static_cast<std::ptrdiff_t>(d.size() / 2), d.end());
    s.median = d[d.size() / 2];
    return s;
}

// How much the plan bends the floor: its stretch across its two ways at worst (infinite where it folds)
double bend(const RoomMove& m, const Clouds& c) {
    double worst = 1;
    constexpr double h = 0.05;
    for (const P2& p : c.floor) {
        const auto x0 = m.plan(p[0] - h, p[1]), x1 = m.plan(p[0] + h, p[1]);
        const auto z0 = m.plan(p[0], p[1] - h), z1 = m.plan(p[0], p[1] + h);
        const double a = (x1[0] - x0[0]) / (2 * h), b = (z1[0] - z0[0]) / (2 * h);
        const double cc = (x1[1] - x0[1]) / (2 * h), d = (z1[1] - z0[1]) / (2 * h);
        const double det = a * d - b * cc;
        if (det <= 0)
            return 1e300;
        const double tr = a * a + b * b + cc * cc + d * d;
        const double root = std::sqrt(std::max(0.0, tr * tr / 4 - det * det));
        const double big = std::sqrt(tr / 2 + root), small = std::sqrt(std::max(1e-12, tr / 2 - root));
        worst = std::max(worst, big / small);
    }
    return worst;
}

std::string fixed(double v, int digits = 2) {
    std::ostringstream o;
    o.setf(std::ios::fixed);
    o.precision(digits);
    o << v;
    return o.str();
}

}  // namespace

fs::path find_in_mods(const std::vector<Mod>& mods, const std::string& relative) {
    return in_mods(mods, relative);
}

std::string kh2_room_settings_path(const std::string& code, int member) {
    return "graphics/mi/wd/wd_" + code + "#" + std::to_string(member) + "/collision.kh2map.txt";
}

bool parse_kh2_room_settings(const std::string& text, Kh2RoomSettings* out, std::string* why) {
    std::istringstream lines(text);
    std::string line;
    int number = 0;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        out->lines.push_back(line);
        ++number;
        std::string body = line.substr(0, line.find('#'));
        std::istringstream words(body);
        std::string word;
        if (!(words >> word))
            continue;
        if (word == "map") {
            words >> out->map;
        } else if (word == "groups") {
            std::string v;
            words >> v;
            out->groups = std::strtoull(v.c_str(), nullptr, 16);
        } else if (word == "cutscene_frame") {
            double s = 0, t = 0, x = 0, y = 0, z = 0;
            if (words >> s >> t >> x >> y >> z && s > 0) {
                out->has_cutscene = true;
                out->cutscene.scale = s;
                out->cutscene.turn = t * kPi / 180.0;
                out->cutscene.shift = {x, y, z};
            }
        } else if (word == "map_frame") {
            std::string rest;
            std::getline(words, rest);
            if (khdays::assets::days::parse_map_frame(rest, &out->frame)) {
                out->has_frame = true;
            } else if (why != nullptr) {
                *why = "line " + std::to_string(number) +
                       ": write `map_frame <scale x y z> <yaw> <pitch> <roll> <x> <y> <z>`, the scales above 0";
                return false;
            }
        } else if (word == "fit" || word == "room_frame") {
            double s = 0, t = 0, x = 0, y = 0, z = 0;
            if (words >> s >> t >> x >> y >> z && s > 0) {
                out->has_fit = true;
                out->fit.scale = s;
                out->fit.turn = t * kPi / 180.0;
                out->fit.shift = {x, y, z};
            } else if (why != nullptr) {
                *why = "line " + std::to_string(number) + ": write `" + word + " <scale> <turn> <x> <y> <z>`";
                return false;
            }
        } else if (word == "pin") {
            Pin p;
            if (words >> p.x >> p.z >> p.map_x >> p.map_z) {
                out->pins.push_back(p);
            } else if (why != nullptr) {
                *why = "line " + std::to_string(number) + ": write `pin <x> <z> <map x> <map z>`";
                return false;
            }
        } else if (word == "drop") {
            std::array<double, 6> d{0, 0, 0, 0, -1e9, 1e9};
            double low = 0;
            bool good = static_cast<bool>(words >> d[0] >> d[1] >> d[2] >> d[3]);
            if (good && words >> low) {
                d[4] = low;
                good = static_cast<bool>(words >> d[5]);
            }
            if (good) {
                out->drops.push_back(d);
            } else if (why != nullptr) {
                *why = "line " + std::to_string(number) + ": write `drop <x0> <z0> <x1> <z1> [<y0> <y1>]`";
                return false;
            }
        } else if (word == "place") {
            khdays::assets::days::Placed h;
            if (words >> h.at[0] >> h.at[1] >> h.at[2] >> h.map[0] >> h.map[1] >> h.map[2]) {
                out->places.push_back(h);
            } else if (why != nullptr) {
                *why = "line " + std::to_string(number) + ": write `place <x> <y> <z> <map x> <map y> <map z>`";
                return false;
            }
        } else if (word == "grow") {
            khdays::assets::days::Grown g;
            if (words >> g.at[0] >> g.at[1] >> g.at[2] >> g.factor) {
                out->growths.push_back(g);
            } else if (why != nullptr) {
                *why = "line " + std::to_string(number) + ": write `grow <x> <y> <z> <factor>`";
                return false;
            }
        }
    }
    return true;
}

bool find_kh2_room_settings(const std::vector<Mod>& mods, const std::string& code, int member, Kh2RoomSettings* out,
                            std::string* why) {
    if (why != nullptr)
        why->clear();
    const fs::path file = in_mods(mods, kh2_room_settings_path(code, member));
    if (file.empty())
        return false;
    const auto bytes = read_file(file);
    *out = {};
    out->file = file;
    std::string reason;
    if (!parse_kh2_room_settings(std::string(bytes.begin(), bytes.end()), out, &reason)) {
        if (why != nullptr) {
            const auto name = file.u8string();
            *why = std::string(name.begin(), name.end()) + ": " + reason;
        }
        return false;
    }
    return true;
}

bool find_kh2_drawn_settings(const std::vector<Mod>& mods, const std::string& code, const std::vector<int>& members,
                             Kh2RoomSettings* out, std::string* why) {
    if (why != nullptr)
        why->clear();
    std::error_code ec;
    for (const int member : members) {
        const std::string folder = "graphics/mi/wd/wd_" + code + "#" + std::to_string(member) + "/mdl";
        for (const Mod& m : mods) {
            const fs::path dir = m.dir / fs::path(std::u8string(folder.begin(), folder.end()));
            if (!fs::is_directory(dir, ec))
                continue;
            std::vector<fs::path> files;
            for (const auto& e : fs::directory_iterator(dir, ec)) {
                const auto name = e.path().filename().u8string();
                const std::u8string tail = u8".kh2map.txt";
                if (e.is_regular_file(ec) && name.size() > tail.size() &&
                    name.compare(name.size() - tail.size(), tail.size(), tail) == 0)
                    files.push_back(e.path());
            }
            std::sort(files.begin(), files.end());
            for (const fs::path& file : files) {
                const auto bytes = read_file(file);
                Kh2RoomSettings s;
                s.file = file;
                std::string reason;
                if (!parse_kh2_room_settings(std::string(bytes.begin(), bytes.end()), &s, &reason)) {
                    if (why != nullptr) {
                        const auto name = file.u8string();
                        *why = std::string(name.begin(), name.end()) + ": " + reason;
                    }
                    return false;
                }
                if (s.map.empty() || (!s.has_fit && !s.has_frame))
                    continue;
                s.drawn_only = true;
                s.has_fit = true;  // (only a map_frame: an unmoved fit, the room's places shown where they are)
                *out = std::move(s);
                return true;
            }
        }
    }
    return false;
}

std::string kh2_room_settings_with_pins(const Kh2RoomSettings& s, const std::vector<Pin>& pins) {
    std::string pin_text;
    for (const Pin& p : pins)
        pin_text += "pin " + fixed(p.x) + " " + fixed(p.z) + " " + fixed(p.map_x, 3) + " " + fixed(p.map_z, 3) + "\n";
    std::string out;
    bool placed = false;
    for (const std::string& line : s.lines) {
        std::istringstream words(line.substr(0, line.find('#')));
        std::string word;
        if (words >> word && word == "pin") {
            if (!placed)
                out += pin_text;
            placed = true;
            continue;
        }
        out += line + "\n";
    }
    if (!placed)
        out += pin_text;
    return out;
}

bool write_kh2_room_pins(const Kh2RoomSettings& s, const std::vector<Pin>& pins, std::string* why) {
    std::error_code ec;
    if (s.file.empty()) {
        if (why != nullptr)
            *why = "the room has no KH2 settings to hold pins: add its collision.kh2map.txt first";
        return false;
    }
    fs::copy_file(s.file, fs::path(s.file).concat(".bak"), fs::copy_options::overwrite_existing, ec);
    std::ofstream o(s.file, std::ios::binary);
    const std::string text = kh2_room_settings_with_pins(s, pins);
    o.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!o) {
        if (why != nullptr) {
            const auto name = s.file.u8string();
            *why = "could not write " + std::string(name.begin(), name.end()) + ": is it open in another program?";
        }
        return false;
    }
    return true;
}

khdays::assets::days::MapFrame kh2_room_frame(const Kh2RoomSettings& s) {
    if (s.has_frame)
        return s.frame;
    return khdays::assets::days::MapFrame::undoing(s.has_cutscene ? s.cutscene : s.fit);
}

std::string kh2_room_settings_with_frame(const Kh2RoomSettings& s, const khdays::assets::days::MapFrame& frame) {
    const std::string line = khdays::assets::days::map_frame_line(frame);
    const auto first = [](const std::string& l) {
        std::istringstream words(l.substr(0, l.find('#')));
        std::string word;
        words >> word;
        return word;
    };
    bool has = false;
    for (const std::string& l : s.lines)
        has = has || first(l) == "map_frame";
    // with none: after `cutscene_frame`, else after `fit` (`room_frame` in a model's), else at the end
    std::string after = "";
    for (const std::string& l : s.lines)
        if (first(l) == "cutscene_frame")
            after = "cutscene_frame";
    if (after.empty())
        for (const std::string& l : s.lines)
            if (first(l) == "fit" || first(l) == "room_frame")
                after = first(l);
    const std::string note =
        s.drawn_only
            ? "# map_frame (the studio's Map fit): the map's place in the room, in place of room_frame -- its scale\n"
              "# on x, y and z, its turn about y, x and z (degrees), and where it stands (docs/KH2_MAP_ROOMS.md).\n"
            : "# map_frame (the studio's Map fit): the map's place in the room while the port's KH2 scaled maps are "
              "off --\n"
              "# its scale on x, y and z, its turn about y, x and z (degrees), and where it stands "
              "(docs/KH2_MAP_ROOMS.md).\n";
    std::string out;
    bool placed = false;
    for (const std::string& l : s.lines) {
        if (first(l) == "map_frame") {
            out += line + "\n";
            placed = true;
            continue;
        }
        out += l + "\n";
        if (!has && !placed && !after.empty() && first(l) == after) {
            out += note + line + "\n";
            placed = true;
        }
    }
    if (!placed)
        out += note + line + "\n";
    return out;
}

bool write_kh2_room_frame(const Kh2RoomSettings& s, const khdays::assets::days::MapFrame& frame, std::string* why) {
    std::error_code ec;
    if (s.file.empty()) {
        if (why != nullptr)
            *why = "the room has no KH2 settings to hold its frame: add its collision.kh2map.txt first";
        return false;
    }
    fs::copy_file(s.file, fs::path(s.file).concat(".bak"), fs::copy_options::overwrite_existing, ec);
    std::ofstream o(s.file, std::ios::binary);
    const std::string text = kh2_room_settings_with_frame(s, frame);
    o.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!o) {
        if (why != nullptr) {
            const auto name = s.file.u8string();
            *why = "could not write " + std::string(name.begin(), name.end()) + ": is it open in another program?";
        }
        return false;
    }
    return true;
}

bool kh2_map_geometry(const std::vector<std::uint8_t>& data, std::uint64_t groups, Kh2MapGeometry* out,
                      std::string* why) {
    *out = {};
    try {
        const auto file = kh2::read_map(data.data(), data.size());
        if (!file.collision) {
            if (why != nullptr)
                *why = "the map has no collision (ID_)";
            return false;
        }
        for (const kh2::CollisionFace& f :
             kh2::read_collision(data.data(), data.size(), file.entries[*file.collision].offset)) {
            if (f.group >= 64 || ((groups >> f.group) & 1U) == 0)
                continue;
            const std::string m = kh2::days_collision_material(f, true);
            std::array<std::array<float, 3>, 3> t{};
            for (std::size_t c = 0; c < 3; ++c)
                for (std::size_t k = 0; k < 3; ++k)
                    t[c][k] = f.corners[c][k] * kDaysPerKh2;
            if (m.rfind("ground", 0) == 0)
                out->grounds.push_back(t);
            else if (m.rfind("wall", 0) == 0)
                out->walls.push_back(t);
            else if (m.rfind("ceiling", 0) == 0)
                out->ceilings.push_back(t);
        }
        // its effects' places: each element's translate (KH2's centimetres, the map's (x, -y, -z), as kh2_map.cpp)
        if (file.pax) {
            const auto& pax = file.entries[*file.pax];
            if (pax.offset + pax.size <= data.size())
                for (const kh2::EffectElement& el : kh2::read_effect_elements(data.data() + pax.offset, pax.size))
                    out->effects.push_back({el.translate[0] * kDaysPerKh2, -el.translate[1] * kDaysPerKh2,
                                            -el.translate[2] * kDaysPerKh2});
        }
    } catch (const std::exception& e) {
        if (why != nullptr)
            *why = e.what();
        return false;
    }
    return true;
}

void drop_kh2_faces(Kh2MapGeometry* map, const std::vector<std::array<double, 6>>& drops) {
    if (map == nullptr || drops.empty())
        return;
    const auto inside = [&](const std::array<std::array<float, 3>, 3>& t) {
        for (const auto& d : drops) {
            bool all = true;
            for (const auto& c : t)
                all = all && c[0] >= std::min(d[0], d[2]) && c[0] <= std::max(d[0], d[2]) &&
                      c[2] >= std::min(d[1], d[3]) && c[2] <= std::max(d[1], d[3]) && c[1] >= std::min(d[4], d[5]) &&
                      c[1] <= std::max(d[4], d[5]);
            if (all)
                return true;
        }
        return false;
    };
    for (auto* list : {&map->grounds, &map->walls, &map->ceilings})
        list->erase(std::remove_if(list->begin(), list->end(), inside), list->end());
}

bool load_kh2_map_geometry(const std::vector<Mod>& mods, const std::string& map, std::uint64_t groups,
                           Kh2MapGeometry* out, std::string* why) {
    const fs::path file = in_mods(mods, map);
    if (file.empty()) {
        if (why != nullptr)
            *why = map + " is in none of the mods: run the HD tool (it installs the KH2 maps into HD PACK/kh2map)";
        return false;
    }
    return kh2_map_geometry(read_file(file), groups, out, why);
}

GroundTriangles room_ground_triangles(const RoomCollision& c) {
    GroundTriangles out;
    for (const RoomFace& f : c.faces[kGround]) {
        const auto at = [&](std::size_t k) {
            return std::array<double, 3>{f.v[k][0] / 4096.0, f.v[k][1] / 4096.0, f.v[k][2] / 4096.0};
        };
        for (std::size_t k = 2; k < f.corners && k < f.v.size(); ++k)
            out.push_back({at(0), at(k - 1), at(k)});
    }
    return out;
}

RoomMove kh2_room_move(const Kh2RoomSettings& s, const std::vector<Pin>& pins, const RoomCollision& room,
                       const Kh2MapGeometry& map) {
    RoomMove m(s.fit, pins);
    GroundTriangles map_grounds;
    for (const auto& t : map.grounds) {
        std::array<std::array<double, 3>, 3> d{};
        for (std::size_t c = 0; c < 3; ++c)
            for (std::size_t k = 0; k < 3; ++k)
                d[c][k] = t[c][k];
        map_grounds.push_back(d);
    }
    m.set_grounds(room_ground_triangles(room), std::move(map_grounds));
    m.set_places(s.places);
    m.set_growths(s.growths);
    return m;
}

PinFound measure_pins(const RoomCollision& room, const Kh2MapGeometry& map, const Similarity& fit,
                      const std::vector<Pin>& pins, const PinSearch& search) {
    const Clouds c = clouds(room, map, fit, search);
    const Near near(c.map, 1.25);
    PinFound out;
    out.pins = pins;
    out.before_median = score(RoomMove(fit, {}), c, near).median;
    const RoomMove m(fit, pins);
    const Score s = score(m, c, near);
    out.after_median = s.median;
    out.within_quarter = s.quarter;
    out.worst_stretch = bend(m, c);
    return out;
}

PinFound find_pins(const RoomCollision& room, const Kh2MapGeometry& map, const Similarity& fit,
                   const std::vector<Pin>& start, const PinSearch& search, const std::atomic<bool>* cancel) {
    const Clouds c = clouds(room, map, fit, search);
    const Near near(c.map, 1.25);
    PinFound out;
    out.before_median = score(RoomMove(fit, {}), c, near).median;
    std::vector<Pin> chosen = start;
    // with fewer than three pins the plan cannot bend: one pin shifts the whole room by its miss (RoomMove's mean),
    // which only helps a room the fit misses as a whole. Anchors at the floor's corners first, each where the fit puts
    // it: the fit kept where it is right, each pin found bending the plan about itself alone
    if (chosen.size() < 3 && c.floor_box[0] <= c.floor_box[2]) {
        const RoomMove flat(fit, {});
        for (const double x : {c.floor_box[0], c.floor_box[2]})
            for (const double z : {c.floor_box[1], c.floor_box[3]}) {
                const auto q = flat.plan(x, z);
                chosen.push_back({x, z, q[0], q[1]});
            }
        out.log.push_back("anchored at the floor's four corners where the fit puts them");
    }
    const auto stopped = [&] { return cancel != nullptr && cancel->load(); };
    // the room's walls within `radius` of a spot, where the plan puts them (each planned once a plan)
    std::vector<P2> planned(c.room.size());
    const auto plan_all = [&](const RoomMove& m) {
        for (std::size_t i = 0; i < c.room.size(); ++i)
            planned[i] = m.plan(c.room[i][0], c.room[i][1]);
    };
    const auto around = [&](double x, double z, std::vector<P2>* moved) {
        moved->clear();
        for (std::size_t i = 0; i < c.room.size(); ++i) {
            const P2& p = c.room[i];
            if ((p[0] - x) * (p[0] - x) + (p[1] - z) * (p[1] - z) < search.radius * search.radius)
                moved->push_back(planned[i]);
        }
        return moved->size() >= 40;
    };
    for (int round = 0; round < search.rounds && !stopped(); ++round) {
        RoomMove warp(fit, chosen);
        plan_all(warp);
        struct Spot {
            double x, z;
            Local l;
        };
        std::vector<Spot> spots;
        std::vector<P2> moved;
        for (double x = c.floor_box[0]; x <= c.floor_box[2] + 1e-9; x += search.step)
            for (double z = c.floor_box[1]; z <= c.floor_box[3] + 1e-9; z += search.step)
                if (around(x, z, &moved)) {
                    const Local l = align(moved, near, c);
                    if (l.ok)
                        spots.push_back({x, z, l});
                }
        std::vector<std::pair<double, std::size_t>> good;
        for (std::size_t i = 0; i < spots.size(); ++i) {
            const Spot& s = spots[i];
            if (s.l.median > search.tight || s.l.hold < 0.15)
                continue;
            std::vector<P2> neighbours;
            for (const Spot& o : spots)
                if (&o != &s &&
                    (o.x - s.x) * (o.x - s.x) + (o.z - s.z) * (o.z - s.z) <= 2.1 * search.step * search.step &&
                    o.l.median < 0.12)
                    neighbours.push_back(o.l.miss);
            if (neighbours.size() < 2)
                continue;
            std::vector<double> xs, zs;
            for (const P2& n : neighbours) {
                xs.push_back(n[0]);
                zs.push_back(n[1]);
            }
            std::nth_element(xs.begin(), xs.begin() + static_cast<std::ptrdiff_t>(xs.size() / 2), xs.end());
            std::nth_element(zs.begin(), zs.begin() + static_cast<std::ptrdiff_t>(zs.size() / 2), zs.end());
            if (std::hypot(s.l.miss[0] - xs[xs.size() / 2], s.l.miss[1] - zs[zs.size() / 2]) > 0.3)
                continue;
            good.push_back({s.l.median, i});
        }
        std::sort(good.begin(), good.end());
        out.log.push_back("round " + std::to_string(round + 1) + ": " + std::to_string(spots.size()) +
                          " spots aligned, " + std::to_string(good.size()) + " held (walls within " +
                          fixed(search.tight) + ", both ways, as their neighbours)");
        int added = 0;
        double current = score(warp, c, near).mean;
        for (const auto& [median, i] : good) {
            if (stopped())
                break;
            const Spot& s = spots[i];
            if (std::hypot(s.l.miss[0], s.l.miss[1]) < 0.05)
                continue;  // right here already
            bool crowded = false;
            for (const Pin& p : chosen)
                crowded =
                    crowded || (p.x - s.x) * (p.x - s.x) + (p.z - s.z) * (p.z - s.z) < search.spacing * search.spacing;
            if (crowded)
                continue;
            const auto q = warp.plan(s.x, s.z);
            std::vector<Pin> trial = chosen;
            trial.push_back({s.x, s.z, q[0] + s.l.miss[0], q[1] + s.l.miss[1]});
            const RoomMove tried(fit, trial);
            const double bent = bend(tried, c);
            if (bent > search.stretch) {
                out.log.push_back("refused " + fixed(s.x) + " " + fixed(s.z) + ": bends the floor " + fixed(bent));
                continue;
            }
            if (score(tried, c, near).mean >= current) {
                out.log.push_back("refused " + fixed(s.x) + " " + fixed(s.z) + ": the walls match no better");
                continue;
            }
            chosen = trial;
            current = score(tried, c, near).mean;
            ++added;
        }
        // each pin corrected by what its spot still misses, by the same rules
        warp = RoomMove(fit, chosen);
        plan_all(warp);
        for (Pin& p : chosen) {
            if (stopped() || !around(p.x, p.z, &moved))
                continue;
            const Local l = align(moved, near, c);
            if (!l.ok || l.median >= search.tight || l.hold < 0.15 || std::hypot(l.miss[0], l.miss[1]) >= 0.6)
                continue;
            const double before = score(warp, c, near).mean;
            p.map_x += l.miss[0];
            p.map_z += l.miss[1];
            const RoomMove tried(fit, chosen);
            if (bend(tried, c) > search.stretch || score(tried, c, near).mean >= before) {
                p.map_x -= l.miss[0];
                p.map_z -= l.miss[1];
            } else {
                warp = tried;
                plan_all(warp);
            }
        }
        const Score s = score(warp, c, near);
        out.log.push_back("round " + std::to_string(round + 1) + ": " + std::to_string(added) + " added, " +
                          std::to_string(chosen.size()) + " pins; walls' median " + fixed(s.median, 3) + ", " +
                          fixed(s.quarter * 100, 0) + "% within 0.25; bend " + fixed(bend(warp, c)));
    }
    const RoomMove m(fit, chosen);
    const Score s = score(m, c, near);
    out.pins = chosen;
    out.after_median = s.median;
    out.within_quarter = s.quarter;
    out.worst_stretch = bend(m, c);
    return out;
}

}  // namespace studio
