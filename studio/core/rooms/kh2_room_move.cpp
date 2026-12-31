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
constexpr float kDaysPerKh2 = 0.01f;  // as the port draws the map (kh2_map/map.h)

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
        } else if (word == "room_frame") {
            std::array<double, 5> f{};
            if (words >> f[0] >> f[1] >> f[2] >> f[3] >> f[4] && f[0] > 0) {
                out->has_room_frame = true;
                out->room_frame = f;
            } else if (why != nullptr) {
                *why = "line " + std::to_string(number) + ": write `room_frame <scale> <turn> <x> <y> <z>`";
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
                if (s.map.empty() || (!s.has_room_frame && !s.has_frame))
                    continue;
                s.drawn_only = true;
                *out = std::move(s);
                return true;
            }
        }
    }
    return false;
}

khdays::assets::days::MapFrame kh2_room_frame(const Kh2RoomSettings& s) {
    if (s.has_frame || !s.has_room_frame)
        return s.frame;
    // `room_frame` (p' = scale Ry(turn) p + shift: the room onto the map) undone: p = Ry(-turn) (p' - shift) / scale
    const double sc = s.room_frame[0], turn = s.room_frame[1] * kPi / 180.0;
    const std::array<double, 3> shift{s.room_frame[2], s.room_frame[3], s.room_frame[4]};
    khdays::assets::days::MapFrame m;
    m.scale = {1.0 / sc, 1.0 / sc, 1.0 / sc};
    m.turn = {-s.room_frame[1], 0.0, 0.0};
    const double co = std::cos(-turn), si = std::sin(-turn);
    m.shift = {-(co * shift[0] + si * shift[2]) / sc, -shift[1] / sc, -(-si * shift[0] + co * shift[2]) / sc};
    return m;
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
    // with none: after `room_frame` (a model's), else after `map`, else at the end
    std::string after = "";
    for (const std::string& l : s.lines)
        if (first(l) == "room_frame")
            after = "room_frame";
    if (after.empty())
        for (const std::string& l : s.lines)
            if (first(l) == "map")
                after = "map";
    const std::string note =
        s.drawn_only
            ? "# map_frame (the studio's Map fit): the map's place in the room, in place of room_frame -- its scale\n"
              "# on x, y and z, its turn about y, x and z (degrees), and where it stands (docs/KH2_MAP_ROOMS.md).\n"
            : "# map_frame (the studio's Map fit): the map's place in the room -- its scale on x, y and z, its turn\n"
              "# about y, x and z (degrees), and where it stands (docs/KH2_MAP_ROOMS.md).\n";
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
    // (its lines as they stand now: it may have been edited by hand since the room was read)
    Kh2RoomSettings now;
    std::string reason;
    const auto bytes = read_file(s.file);
    if (!parse_kh2_room_settings(std::string(bytes.begin(), bytes.end()), &now, &reason) || now.lines.empty()) {
        if (why != nullptr) {
            const auto name = s.file.u8string();
            *why = std::string(name.begin(), name.end()) + ": " + (reason.empty() ? "could not be read" : reason) +
                   "; put it right, then save again";
        }
        return false;
    }
    now.drawn_only = s.drawn_only;
    fs::copy_file(s.file, fs::path(s.file).concat(".bak"), fs::copy_options::overwrite_existing, ec);
    std::ofstream o(s.file, std::ios::binary);
    const std::string text = kh2_room_settings_with_frame(now, frame);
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
        // its effects' places: each element's translate (KH2's centimetres, the map's (x, -y, -z), as kh2_map/draw.cpp)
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
    if (map.ends_with(".bin")) {
        if (why != nullptr)
            *why = map + " is a KINGDOM HEARTS map: this window shows KINGDOM HEARTS II's only; the room is shown as "
                         "Days's";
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

Kh2MapGeometry framed_kh2_map(const Kh2MapGeometry& map, const khdays::assets::days::MapFrame& frame) {
    Kh2MapGeometry out = map;
    const auto put = [&](std::array<float, 3>& p) {
        const auto q = frame.apply({p[0], p[1], p[2]});
        p = {static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2])};
    };
    for (auto* list : {&out.grounds, &out.walls, &out.ceilings})
        for (auto& t : *list)
            for (auto& c : t)
                put(c);
    for (auto& e : out.effects)
        put(e);
    return out;
}

RoomMove kh2_room_move(const Kh2RoomSettings& s, const RoomCollision& room, const Kh2MapGeometry& framed) {
    RoomMove m;
    if (s.drawn_only)
        return m;
    GroundTriangles map_grounds;
    for (const auto& t : framed.grounds) {
        std::array<std::array<double, 3>, 3> d{};
        for (std::size_t c = 0; c < 3; ++c)
            for (std::size_t k = 0; k < 3; ++k)
                d[c][k] = t[c][k];
        map_grounds.push_back(d);
    }
    m.set_grounds(room_ground_triangles(room), std::move(map_grounds));
    // (a `place` is about the map, so framed as the map is: kh2_collision.cpp replacements)
    std::vector<khdays::assets::days::Placed> placed = s.places;
    const auto frame = kh2_room_frame(s);
    for (auto& p : placed)
        p.map = frame.apply(p.map);
    m.set_places(std::move(placed));
    return m;
}

}  // namespace studio
