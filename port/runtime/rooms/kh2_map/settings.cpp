// A map's settings read (`graphics/<file>/mdl/<model>.kh2map.txt`): each line's meaning is told at its field in map.h.
#include "geometry.h"
#include "loading.h"
#include "map.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <istream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

extern "C" {
#include "../../core/session_log.h"
}

namespace khdays::kh2_map {

namespace {

// A KH1 eye strip's frame as a setting gives it: from 0, or `none` (-1: the model's own picture)
bool strip_frame(const std::string &given, int *frame)
{
    if (given == "none") {
        *frame = -1;
        return true;
    }
    std::size_t used = 0;
    try {
        *frame = std::stoi(given, &used);
    } catch (const std::exception &) {
        return false;
    }
    return used == given.size() && *frame >= 0;
}

// The rest of a part's line: `tex <n> ...` or nothing (`word`: its first word, read already)
bool read_pictures(std::istream &words, const std::string &word, std::vector<int> &textures)
{
    if (word.empty())
        return true;
    for (int n = 0; words >> n;)
        textures.push_back(n);
    return word == "tex" && !textures.empty() && words.eof();
}

// `lay <along> <up> [<from> <to>]` (KeptShape::lay): its lengths, then the part of the picture when said
bool parse_lay(std::istream &words, std::array<float, 4> &lay)
{
    if (!(words >> lay[0] >> lay[1]) || lay[0] <= 0.0F || lay[1] <= 0.0F)
        return false;
    const auto at = words.tellg();
    float from = 0.0F, to = 0.0F;
    if (words >> from >> to) {
        lay[2] = from, lay[3] = to;
        return from >= 0.0F && from < to && to <= 1.0F;
    }
    words.clear();
    words.seekg(at);
    return true;
}

} // namespace

// The settings: `map <file>`, `groups <mask>` (hexadecimal: bit n group n, as the area's BgFlag), `hide`
std::unique_ptr<Map> read_settings(const std::string &name)
{
    std::string path;
    const auto bytes = read_mod_file("graphics/" + name + ".kh2map.txt", path);
    if (bytes.empty())
        return nullptr;
    auto map = std::make_unique<Map>();
    std::string other;
    std::istringstream lines(with_includes(
        std::string(bytes.begin(), bytes.end()),
        [&](const std::string &file) {
            const auto more = read_mod_file(file, other);
            return std::string(more.begin(), more.end());
        },
        [&](const std::string &file) {
            khdays_log("kh2 map: %s: `include %s`: no graphics/%s in the mods (run the HD tool again); left out",
                       path.c_str(), file.c_str(), file.c_str());
        }));
    std::string line;
    int number = 0;
    while (std::getline(lines, line)) {
        ++number;
        if (const auto hash = line.find('#'); hash != std::string::npos)
            line.erase(hash);
        std::istringstream words(line);
        std::string word, value;
        if (!(words >> word))
            continue;
        if (word == "glow") {
            map->glow = true;
        } else if (word == "effect_off") {
            std::size_t element = 0;
            const std::size_t before = map->effects_off.size();
            while (words >> element)
                map->effects_off.push_back(element);
            if (map->effects_off.size() == before || !words.eof())
                khdays_log("kh2 map: %s line %d: write `effect_off <element> ...` (its PAX's element numbers); the "
                           "elements before a word that is none kept off",
                           path.c_str(), number);
        } else if (word == "kh1_effect_off") {
            std::uint32_t key = 0;
            const std::size_t before = map->kh1_effects_off.size();
            while (words >> key)
                map->kh1_effects_off.push_back(key);
            if (map->kh1_effects_off.size() == before || !words.eof())
                khdays_log(
                    "kh2 map: %s line %d: write `kh1_effect_off <key> ...` (the keys of the .bin's effect places, "
                    "docs/KH2_MAPS.md \"KH1 effects\"); the keys before a word that is none kept off",
                    path.c_str(), number);
        } else if (word == "kh1_effect_behind") {
            std::uint32_t key = 0;
            const std::size_t before = map->kh1_effects_behind.size();
            while (words >> key)
                map->kh1_effects_behind.push_back(key);
            if (map->kh1_effects_behind.size() == before || !words.eof())
                khdays_log("kh2 map: %s line %d: write `kh1_effect_behind <key> ...` (the keys of the .bin's effect "
                           "places, docs/KH2_MAPS.md \"KH1 effects\"); the keys before a word that is none drawn so",
                           path.c_str(), number);
        } else if (word == "kh1_effect_place") {
            Kh1EffectPlacing placing;
            bool good = static_cast<bool>(words >> placing.key >> placing.element >> placing.at[0] >> placing.at[1] >>
                                          placing.at[2]);
            for (std::string more; good && words >> more;)
                if (more == "size")
                    good = static_cast<bool>(words >> placing.size) && placing.size > 0.0F;
                else if (more == "over")
                    placing.over = true;
                else
                    good = false;
            if (good)
                map->kh1_effect_places.push_back(placing);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `kh1_effect_place <key> <element> <x> <y> <z> [size <s>] [over]` "
                    "(an effect place's key and element number, as the log's \"KH1 effect\" lines name them, "
                    "docs/KH2_MAPS.md \"KH1 effects\", where it starts in the room's units, "
                    "how many times as large, and `over` to draw it over what is drawn); left out",
                    path.c_str(), number);
        } else if (word == "kh1_script_effect") {
            std::uint32_t key = 0;
            const std::size_t before = map->kh1_script_effects.size();
            while (words >> key)
                map->kh1_script_effects.push_back(key);
            if (map->kh1_script_effects.size() == before || !words.eof())
                khdays_log("kh2 map: %s line %d: write `kh1_script_effect <key> ...` (the keys of the .bin's entry 8, "
                           "docs/KH2_MAPS.md \"KH1 effects\"); the keys before a word that is none started",
                           path.c_str(), number);
        } else if (word == "hide") {
            map->hide = true;
        } else if (word == "unfogged") {
            map->unfogged = true;
        } else if (word == "fog_limits") {
            float least = 0.0F, most = 0.0F;
            if (words >> least >> most && least >= 0.0F && most > 0.0F && least <= most && most <= 255.0F)
                map->fog_limits = {least, most};
            else
                khdays_log(
                    "kh2 map: %s line %d: write `fog_limits <least> <most>` (0 to 255, the least first: how much "
                    "of its own colour a thing keeps in the fog); the map's own limits kept",
                    path.c_str(), number);
        } else if (word == "tint") {
            if (words >> map->tint[0] >> map->tint[1] >> map->tint[2])
                map->tinted = true;
            else
                khdays_log("kh2 map: %s line %d: write `tint <r> <g> <b>` (1 the model's own colours); left in the "
                           "map's light",
                           path.c_str(), number);
        } else if (word == "wear") {
            Map::Wear worn;
            const auto times = [](int n) { return n == 1 || n == 2 || n == 4; };
            std::string last;
            if ((words >> worn.texture >> worn.file) &&
                ((words >> std::ws).eof() ||
                 ((words >> worn.across >> worn.down) && times(worn.across) && times(worn.down) &&
                  (!(words >> last) || (worn.joined = last == "joined")))))
                map->wear.push_back(std::move(worn));
            else
                khdays_log("kh2 map: %s line %d: write `wear <the game's texture> <a mods' picture> [<times across it> "
                           "<times down it> [joined]]` (1, 2 or 4 times); the game's own drawn",
                           path.c_str(), number);
        } else if (word == "edge") {
            ShapeEdge edge;
            if (read_shape_edge(words, edge))
                map->edges.push_back(std::move(edge));
            else
                khdays_log("kh2 map: %s line %d: write `edge <a mods' picture> <how wide> <how tall, the map's units> "
                           "<the `game_shapes` that are tops> ...`; their edges left as they are",
                           path.c_str(), number);
        } else if (word == "waves") {
            ShapeWaves waves;
            if (read_shape_waves(words, waves))
                map->waves.push_back(std::move(waves));
            else
                khdays_log(
                    "kh2 map: %s line %d: write `waves <the texture of the map's waves up a hull> <how wide> <how "
                    "tall> <that of its waves on the water> <how wide> <how far out> <the `game_shapes`> ...` "
                    "(the map's units); no waves about them",
                    path.c_str(), number);
        } else if (word == "shift") {
            if (words >> map->shift[0] >> map->shift[1] >> map->shift[2])
                map->shifted = true;
            else
                khdays_log("kh2 map: %s line %d: write `shift <x> <y> <z>` (the model's own units, its own axes); "
                           "not moved",
                           path.c_str(), number);
        } else if (word == "room" && (words >> value)) {
            map->room_map = value;
        } else if (word == "keep" && (words >> value)) {
            KeptShape kept{value, {}};
            bool read = true;
            for (std::string option; read && words >> option;) {
                if (option == "shift")
                    read = static_cast<bool>(words >> kept.shift[0] >> kept.shift[1] >> kept.shift[2]);
                else if (option == "dark")
                    read = static_cast<bool>(words >> kept.dark[0] >> kept.dark[1]) && kept.dark[1] > kept.dark[0];
                else if (option == "tex")
                    read = static_cast<bool>(words >> kept.texture) && kept.texture >= 0;
                else if (option == "tint")
                    read = static_cast<bool>(words >> kept.tint[0] >> kept.tint[1] >> kept.tint[2]);
                else if (option == "snap")
                    read = static_cast<bool>(words >> kept.snap) && kept.snap >= 0.0F && kept.snap < 0.5F;
                else if (option == "picture")
                    read = static_cast<bool>(words >> kept.picture);
                else if (option == "lay")
                    read = parse_lay(words, kept.lay);
                else if (option == "box")
                    read = kept.boxed = static_cast<bool>(words >> kept.box[0] >> kept.box[1] >> kept.box[2] >>
                                                          kept.box[3] >> kept.box[4] >> kept.box[5]);
                else
                    read = false;
            }
            if (read)
                map->keep.push_back(kept);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `keep <shape> [shift <x> <y> <z>] [box <x0> <y0> <z0> <x1> <y1> "
                    "<z1>] [dark <full> <none>] [tex <n>] [tint <r> <g> <b>] [snap <0 to 0.5>] [picture <file>] "
                    "[lay <along> <up> [<from> <to>]]` (the room's units; a lay's lengths over 0, from under to, both "
                    "0 to 1); %s not kept",
                    path.c_str(), number, value.c_str());
        } else if (word == "room_frame") {
            std::array<double, 5> f{};
            if (words >> f[0] >> f[1] >> f[2] >> f[3] >> f[4] && f[0] > 0.0) {
                map->room_frame = f;
                map->room_framed = true;
            } else {
                khdays_log("kh2 map: %s line %d: write `room_frame <scale> <turn degrees> <x> <y> <z>`; the map "
                           "drawn unmoved",
                           path.c_str(), number);
            }
        } else if (word == "hide_faces") {
            MapHide h;
            bool good = read_box(words, h.box);
            std::string next;
            if (good && words >> next && next != "tex") {
                std::istringstream first(next);
                good = first >> h.facing[0] && words >> h.facing[1] >> h.facing[2];
                next.clear();
                words >> next;
            }
            if (good && read_pictures(words, next, h.textures))
                map->hides.push_back(h);
            else
                khdays_log("kh2 map: %s line %d: write `hide_faces <x0> <y0> <z0> <x1> <y1> <z1> [<facing x y z>] [tex "
                           "<n> ...]` (the map's units); nothing hidden by it",
                           path.c_str(), number);
        } else if (word == "hide_shot") {
            MapShot shot;
            bool good = read_box(words, shot.camera) && read_box(words, shot.box);
            std::string next;
            if (good)
                words >> next;
            if (good && read_pictures(words, next, shot.textures) && map->shots.size() < kShotsMost)
                map->shots.push_back(shot);
            else
                khdays_log("kh2 map: %s line %d: write `hide_shot <camera x0> <y0> <z0> <x1> <y1> <z1> <x0> <y0> <z0> "
                           "<x1> <y1> <z1> [tex <n> ...]` (the map's units; at most %zu lines); nothing hidden by it",
                           path.c_str(), number, kShotsMost);
        } else if (word == "shot_rise") {
            ShotRise rise;
            if (words >> value && (value == "x" || value == "y" || value == "z") && read_box(words, rise.camera) &&
                words >> rise.low >> rise.high) {
                rise.axis = value[0] - 'x';
                map->climbs.push_back(rise);
            } else {
                khdays_log(
                    "kh2 map: %s line %d: write `shot_rise <x|y|z> <camera x0> <y0> <z0> <x1> <y1> <z1> <by at its "
                    "low end> <by at its high end>` (the room's units); not raised by it",
                    path.c_str(), number);
            }
        } else if (word == "scene_rise") {
            SceneRise rise;
            if (words >> rise.at >> rise.by)
                map->rises.push_back(rise);
            else
                khdays_log("kh2 map: %s line %d: write `scene_rise <placed y> <by>` (Days's units: the height a "
                           "cutscene puts the room model at, how much higher the map is drawn there); not raised by it",
                           path.c_str(), number);
        } else if (word == "map_frame") {
            std::string rest;
            std::getline(words, rest);
            if (khdays::assets::days::parse_map_frame(rest, &map->frame)) {
                map->map_framed = true;
                map->room_framed = true;
            } else {
                khdays_log("kh2 map: %s line %d: write `map_frame <scale x y z> <yaw> <pitch> <roll> <x> <y> <z>`, "
                           "the scales above 0; its room_frame kept",
                           path.c_str(), number);
            }
        } else if (word == "group" && (words >> value)) {
            char *end = nullptr;
            const long n = std::strtol(value.c_str(), &end, 10);
            std::string option;
            const bool unscrolled = (words >> option) && option == "unscrolled";
            if (end != value.c_str() && *end == '\0' && n >= 0 && n < 64 && (option.empty() || unscrolled)) {
                map->group = static_cast<int>(n);
                map->unscrolled = map->unscrolled || unscrolled;
                map->links.emplace_back(map->file, static_cast<int>(n));
            } else {
                khdays_log("kh2 map: %s line %d: write `group <n> [unscrolled]`, a group from 0 to 63", path.c_str(),
                           number);
            }
        } else if (word == "map" && (words >> value)) {
            map->file = value;
        } else if (word == "kh1_area") {
            int area = -1;
            if ((words >> area) && area >= 0)
                map->kh1_wdt_area = area;
            else
                khdays_log("kh2 map: %s line %d: write `kh1_area <n>` (the KH1 area, as in the collision settings)",
                           path.c_str(), number);
        } else if (word == "kh1_play") {
            std::string object;
            while (words >> object)
                map->kh1_playing.push_back(object);
            if (map->kh1_playing.empty())
                khdays_log("kh2 map: %s line %d: write `kh1_play <name> ...` (objects of the `objects` line)",
                           path.c_str(), number);
        } else if (word == "kh1_actor") {
            std::string object;
            const std::size_t before = map->kh1_actors.size();
            while (words >> object)
                map->kh1_actors.push_back(object);
            if (map->kh1_actors.size() == before)
                khdays_log("kh2 map: %s line %d: write `kh1_actor <name> ...` (objects of `kh1_play`)", path.c_str(),
                           number);
        } else if (word == "kh1_pose") {
            std::string object;
            std::pair<int, float> pose{-1, -1.0F};
            if (words >> object >> pose.first >> pose.second && pose.first >= 0 && pose.second >= 0.0F)
                map->kh1_poses[object] = pose;
            else
                khdays_log("kh2 map: %s line %d: write `kh1_pose <name> <n> <frame>` (the motion and the frame of it "
                           "an object of the `objects` line stands in)",
                           path.c_str(), number);
        } else if (word == "kh1_motion") {
            std::string object;
            int motion = -1;
            if ((words >> object >> motion) && motion >= 0)
                map->kh1_motions[object] = motion;
            else
                khdays_log("kh2 map: %s line %d: write `kh1_motion <name> <n>` (the motion a `kh1_play` object plays)",
                           path.c_str(), number);
        } else if (word == "kh1_model") {
            std::string object, file;
            if (words >> object >> file) {
                map->kh1_models[object] = file;
                if (std::find(map->kh1_objects.begin(), map->kh1_objects.end(), object) == map->kh1_objects.end())
                    map->kh1_objects.push_back(object);
            } else {
                khdays_log("kh2 map: %s line %d: write `kh1_model <name> <file>` (a KH1 model file in the mod, as "
                           "kh1map/xa_aw_1090 for its .mdls, .mset and folder of pictures)",
                           path.c_str(), number);
            }
        } else if (word == "kh1_face") {
            std::string object, given;
            int frame = -1;
            if (words >> object >> given && strip_frame(given, &frame))
                map->kh1_faces[object] = frame;
            else
                khdays_log(
                    "kh2 map: %s line %d: write `kh1_face <name> <frame>|none` (a `kh1_model`'s eye strip frame, "
                    "from 0 at its top; none its own picture)",
                    path.c_str(), number);
        } else if (word == "kh1_eyes") {
            std::string object, texture, given;
            int frame = -1;
            Map::Kh1Eyes eyes;
            bool good = static_cast<bool>(words >> object);
            while (good && words >> texture)
                good =
                    (words >> given) && strip_frame(given, &frame) && (eyes.frames.emplace_back(texture, frame), true);
            if (good && !eyes.frames.empty())
                map->kh1_eyes[object] = std::move(eyes);
            else
                khdays_log("kh2 map: %s line %d: write `kh1_eyes <name> <texture> <frame>|none ...` (the game model's "
                           "eye textures and a `kh1_face` strip frame, or none, for each)",
                           path.c_str(), number);
        } else if (word == "kh1_follow") {
            std::string object, clip;
            std::vector<float> frames;
            float f = 0.0F;
            if (words >> object >> clip)
                while (words >> f)
                    frames.push_back(f);
            if (!frames.empty() && words.eof())
                map->kh1_follow[object][clip] = std::move(frames);
            else
                khdays_log("kh2 map: %s line %d: write `kh1_follow <name> <game clip> <frame> ...` (a KH1 motion frame "
                           "for each frame of the game model's clip)",
                           path.c_str(), number);
        } else if (word == "prop_object") {
            std::string object;
            while (words >> object) {
                if (std::find(map->kh1_objects.begin(), map->kh1_objects.end(), object) == map->kh1_objects.end())
                    map->kh1_objects.push_back(object);
                map->prop = true;
            }
            if (!map->prop || (map->kh1_area.empty() && map->kh1_models.empty()))
                khdays_log(
                    "kh2 map: %s line %d: write `objects <area> <program>` (or `kh1_model`) and then `prop_object "
                    "<name> ...` (KH1 objects drawn in this model's place, `kh1_place` in its units)",
                    path.c_str(), number);
        } else if (word == "prop_faces") {
            map->prop = map->prop_faces = true;
        } else if (word == "prop_shape" && (words >> value)) {
            map->prop_shape = value;
        } else if (word == "prop_unraised") {
            map->prop_unraised = true;
        } else if (word == "kh1_place") {
            std::string object, option;
            Map::Kh1Place place;
            bool good = static_cast<bool>(words >> object >> place.to[0] >> place.to[1] >> place.to[2] >> place.turn);
            while (good && words >> option) {
                if (option == "tilt") {
                    good = static_cast<bool>(words >> place.tilt[0] >> place.tilt[1]);
                    for (float &t : place.tilt)
                        t = static_cast<float>(t * 3.14159265358979323846 / 180.0);
                    continue;
                }
                if (option == "on") {
                    good = static_cast<bool>(words >> place.on);
                    continue;
                }
                if (option == "knots" || option == "tile") {
                    good = option == "tile" ? (place.tile = true) : read_knots(words, place.knots);
                    continue;
                }
                good = option == "scale" && (words >> place.scale[0]) && place.scale[0] > 0.0F;
                place.scale[1] = place.scale[2] = place.scale[0];
                std::streampos at = words.tellg();
                for (std::size_t a = 1; good && a < 3; ++a) {
                    float s = 0.0F;
                    if (a == 1 && !(words >> s)) {
                        words.clear();
                        words.seekg(at);
                        break;
                    }
                    if (a == 2)
                        good = static_cast<bool>(words >> s);
                    good = good && s > 0.0F;
                    place.scale[a] = s;
                }
            }
            const bool knotted =
                std::any_of(place.knots.begin(), place.knots.end(), [](const auto &k) { return !k.empty(); });
            if (good && !(knotted && (place.turn != 0.0F || place.tilt[0] != 0.0F || place.tilt[1] != 0.0F))) {
                place.turn = static_cast<float>(place.turn * 3.14159265358979323846 / 180.0);
                map->kh1_places[object] = place;
            } else {
                khdays_log(
                    "kh2 map: %s line %d: write `kh1_place <name> <x> <y> <z> <turn degrees> [scale <s> | scale <x> <y> "
                    "<z>] [tilt <x degrees> <z degrees>] [knots <x|y|z> <a> <b> ...] [tile | on <shape>]` (the "
                    "map's units; the scales above 0, the knots rising, a knotted object not turned nor tilted); left where KH1 has it",
                    path.c_str(), number);
            }
        } else if (word == "kh1_hue") {
            std::string object;
            float degrees = 0.0F;
            if (words >> object >> degrees)
                map->kh1_hues[object] = degrees;
            else
                khdays_log("kh2 map: %s line %d: write `kh1_hue <name> <degrees>` (an `objects` name; its pictures' "
                           "hues turned); left as KH1 has them",
                           path.c_str(), number);
        } else if (word == "objects") {
            std::string area, object;
            int program = -1;
            if ((words >> area >> program) && program >= 0 && (map->kh1_area.empty() || map->kh1_area == area)) {
                map->kh1_area = area;
                map->kh1_program = program;
                while (words >> object)
                    map->kh1_objects.push_back(object);
            } else {
                khdays_log("kh2 map: %s line %d: write `objects <area> <program> <name> ...` (a KH1 area's .ard, as "
                           "aw05, one area a map)",
                           path.c_str(), number);
            }
        } else if (word == "groups" && (words >> value)) {
            char *end = nullptr;
            map->groups = std::strtoull(value.c_str(), &end, 16);
            if (end == value.c_str() || *end != '\0')
                khdays_log("kh2 map: %s line %d: write `groups <mask>` in hexadecimal (bit n group n); all shown",
                           path.c_str(), number),
                    map->groups = ~0ULL;
        } else if (word == "ride_groups") {
            std::array<std::string, 3> masks;
            bool good = static_cast<bool>(words >> masks[0] >> masks[1] >> masks[2]);
            for (std::size_t k = 0; good && k < 3; ++k) {
                char *end = nullptr;
                map->ride_groups[k] = std::strtoull(masks[k].c_str(), &end, 16);
                good = end != masks[k].c_str() && *end == '\0';
            }
            map->ride = good;
            if (!good)
                khdays_log("kh2 map: %s line %d: write `ride_groups <before> <riding> <after>`, three masks in "
                           "hexadecimal (bit n group n); `groups` shown throughout",
                           path.c_str(), number);
        } else if (word == "ride_length") {
            if (!(words >> map->ride_length) || map->ride_length <= 0.0F) {
                map->ride_length = 0.0F;
                khdays_log("kh2 map: %s line %d: write `ride_length <n>`, above 0", path.c_str(), number);
            }
        } else if (word == "ride_switch") {
            float ticks = -1.0F;
            std::string mask;
            char *end = nullptr;
            std::uint64_t groups = 0;
            const bool good = (words >> ticks >> mask) && ticks >= 0.0F &&
                              ((groups = std::strtoull(mask.c_str(), &end, 16)), end != mask.c_str() && *end == '\0');
            if (good) {
                map->ride_switches.emplace_back(ticks, groups);
                std::sort(map->ride_switches.begin(), map->ride_switches.end());
            } else {
                khdays_log("kh2 map: %s line %d: write `ride_switch <at> <mask>` (the mask in hexadecimal); not "
                           "switched",
                           path.c_str(), number);
            }
        } else if (word == "ride_restart") {
            int group = -1;
            float ticks = -1.0F;
            if ((words >> group >> ticks) && group >= 0 && group < 64 && ticks >= 0.0F)
                map->ride_restarts.emplace_back(group, ticks);
            else
                khdays_log("kh2 map: %s line %d: write `ride_restart <group 0-63> <at>` (in the ride); not restarted",
                           path.c_str(), number);
        } else if (word == "ride_object") {
            RideObject o;
            bool good = static_cast<bool>(words >> o.model >> o.motions >> o.motion);
            std::string option;
            while (good && words >> option) {
                if (option == "at")
                    good = static_cast<bool>(words >> o.at[0] >> o.at[1] >> o.at[2]);
                else if (option == "fade")
                    good = (words >> o.fade) && o.fade >= 0.0F;
                else if (option == "from")
                    good = (words >> o.from) && o.from >= 0.0F;
                else if (option == "until")
                    good = (words >> o.until) && o.until >= 0.0F;
                else if (option == "play")
                    good = (words >> o.play_from >> o.play_until) && o.play_from >= 0.0F && o.play_until > o.play_from;
                else if (option == "hide_part")
                    good = (words >> o.hide_part) && o.hide_part >= 0 && o.hide_part < 32;
                else if (option == "fade_out")
                    good = (words >> o.fade_out) && o.fade_out >= 0.0F;
                else
                    good = false;
            }
            if (good)
                map->ride_objects.push_back(std::move(o));
            else
                khdays_log(
                    "kh2 map: %s line %d: write `ride_object <model> <motion set or -> <motion id> [at <x> <y> "
                    "<z>] [from <at>] [until <at>] [play <at> <at>] [fade <length>] [hide_part <n>] [fade_out <KH2 "
                    "ticks>]` (its place in KH2's world and units, the rest in the ride's); not drawn",
                    path.c_str(), number);
        } else if (word == "move_group") {
            std::string rest;
            std::getline(words, rest);
            khdays::assets::days::GroupMove m;
            if (khdays::assets::days::parse_group_move(rest, &m))
                map->moves.push_back(m);
            else
                khdays_log("kh2 map: %s line %d: write `move_group <group 0-63> <from x y z> <to x y z> <turn "
                           "degrees>` (the room's units); not moved",
                           path.c_str(), number);
        } else if (word == "stretch") {
            std::string rest;
            std::getline(words, rest);
            khdays::assets::days::MapStretch m;
            if (khdays::assets::days::parse_map_stretch(rest, &m))
                map->stretches.push_back(m);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `stretch [x|y|z] <at> <by> [over <length> [squeeze]] [drawn]` (the "
                    "room's units; `by` not 0, under the length when squeezed); not stretched",
                    path.c_str(), number);
        } else if (word == "copy") {
            MapCopy c;
            if (words >> c.file && read_piece(words, c.piece) && !c.piece.joined)
                map->copies.push_back(c);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `copy <map> <x0> <y0> <z0> <x1> <y1> <z1> <from x y z> <to x y z> "
                    "<turn degrees> [scale <x> <y> <z>] [cut] [cutscene] [light] [laid] [apart <x> <z> ...] "
                    "[fade <x y z> <x y z>] [tex <n> ...]` (the maps' units; sizes not 0, below 0 mirrored); nothing copied",
                    path.c_str(), number);
        } else if (word == "copy_pieces") {
            MapCopy c;
            NamedPieces named;
            if (words >> c.file && read_named_pieces(words, named) && !named.piece.laid) {
                c.piece = named.piece;
                c.at = std::move(named.at);
                map->copies.push_back(std::move(c));
            } else {
                khdays_log(
                    "kh2 map: %s line %d: write `copy_pieces <map> <from x y z> <to x y z> <turn degrees> [scale "
                    "<x> <y> <z>] at <x y z> [<x y z> ...]` (the maps' units; a corner of each piece); not copied",
                    path.c_str(), number);
            }
        } else if (word == "move_part") {
            MapPiece piece;
            if (read_piece(words, piece) && !piece.cut && !piece.cutscene && !piece.light && !piece.laid)
                map->parts.push_back(piece);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `move_part <x0> <y0> <z0> <x1> <y1> <z1> <from x y z> <to x y z> "
                    "<turn degrees> [scale <x> <y> <z>] [knots <x|y|z> <a> <b> ...] [joined [apart <x> <z> "
                    "...]] [tex <n> ...]` (the map's units; sizes not 0, below 0 mirrored; knots rising); not moved",
                    path.c_str(), number);
        } else if (word == "move_pieces") {
            NamedPieces named;
            if (read_named_pieces(words, named))
                map->named.push_back(std::move(named));
            else
                khdays_log(
                    "kh2 map: %s line %d: write `move_pieces <from x y z> <to x y z> <turn degrees> [scale <x> "
                    "<y> <z>] [seat <reach>] at <x y z> [<x y z> ...]` (the map's units; a corner of each piece); "
                    "not moved",
                    path.c_str(), number);
        } else if (word == "hang_piece") {
            HungPiece hung;
            if (read_hung_piece(words, hung))
                map->hung.push_back({std::move(hung), 0, 1.0F});
            else
                khdays_log("kh2 map: %s line %d: write `hang_piece <piece> <shape> <from x y z> <to x y z> <turn "
                           "degrees> <tilt degrees> <scale> tex <n> ...` (the map's units; the size over 0); the piece "
                           "left as the map has it",
                           path.c_str(), number);
        } else if (word == "hide_pieces") {
            NamedPieces named;
            if (read_hidden_pieces(words, named))
                map->named.push_back(std::move(named));
            else
                khdays_log("kh2 map: %s line %d: write `hide_pieces [tex <n> ...] at <x y z> [<x y z> ...]` (the "
                           "map's units; a corner of each piece); drawn",
                           path.c_str(), number);
        } else if (word == "shut") {
            MapShut shut;
            std::string more;
            bool good = read_box(words, shut.box);
            while (good && (words >> more)) {
                if (more == "offset") {
                    good = static_cast<bool>(words >> shut.offset);
                } else if (more == "poly") {
                    for (std::array<float, 2> c{}; words >> c[0] >> c[1];)
                        shut.poly.push_back(c);
                    good = shut.poly.size() >= 3;
                } else if (more == "frame") {
                    good = static_cast<bool>(words >> shut.inner[0] >> shut.inner[1] >> shut.inner[2] >> shut.inner[3]);
                    shut.framed = true;
                } else {
                    good = false;
                }
            }
            if (good)
                map->shuts.push_back(shut);
            else
                khdays_log("kh2 map: %s line %d: write `shut <x0> <y0> <z0> <x1> <y1> <z1> [offset <d>] [frame <u0> "
                           "<v0> <u1> <v1>] [poly <u> <v> <u> <v> <u> <v> ...]` (a flat box round the hole, the map's "
                           "units before its stretches; a rectangle in it left open; a convex polygon on its plane, "
                           "three corners or more); nothing shut",
                           path.c_str(), number);
        } else if (word == "game_shapes") {
            GameShapes shapes;
            if (read_game_shapes(words, shapes))
                map->shapes.push_back(std::move(shapes));
            else
                khdays_log(
                    "kh2 map: %s line %d: write `game_shapes <model> <scale> <turn degrees> <x> <y> <z> [box <x0> "
                    "<y0> <z0> <x1> <y1> <z1>] [but <its box>] [solid [skin <shape or file> <size>]] [both] [ground] "
                    "[foot <share, to 0.5>] [tint <r> <g> <b>] shapes <name> ...` (the model as the graphics dump "
                    "names it, `:` for "
                    "its #; its place on the map); not drawn",
                    path.c_str(), number);
        } else if (word == "ground_colour") {
            int index = -1;
            if ((words >> index) && index >= 0 && index < 16)
                map->ground_colour = index;
            else
                khdays_log("kh2 map: %s line %d: write `ground_colour <n>` (0 to 15: which of the map's ground colours "
                           "all that stands in the room is in); each thing's is the map's under it",
                           path.c_str(), number);
        } else if (word == "seal_shapes") {
            map->seal_shapes = true;
        } else if (word == "reflect") {
            if (!(words >> map->reflect_texture >> map->reflect_share) || map->reflect_share <= 0.0F ||
                map->reflect_share > 1.0F ||
                (!(words >> std::ws).eof() &&
                 (!(words >> map->reflect_light) || map->reflect_light < 0.0F || map->reflect_light > 1.0F))) {
                khdays_log("kh2 map: %s line %d: write `reflect <the water's texture> <share, over 0 to 1> [<light, 0 "
                           "to 1>]`; nothing mirrored",
                           path.c_str(), number);
                map->reflect_texture = -1;
            }
        } else if (word == "back_laid") {
            MapBack back;
            std::string from, way;
            bool good = read_box(words, back.box) && (words >> from >> way) && from == "from" && way.size() == 2 &&
                        (way[0] == 'x' || way[0] == 'y' || way[0] == 'z') && (way[1] == '+' || way[1] == '-');
            if (good) {
                back.axis = way[0] - 'x';
                back.sign = way[1] == '+' ? 1.0F : -1.0F;
                map->backs.push_back(back);
            } else {
                khdays_log(
                    "kh2 map: %s line %d: write `back_laid <x0> <y0> <z0> <x1> <y1> <z1> from <x|y|z><+|->` (the "
                    "slab's box, the way its pictured faces face); nothing laid",
                    path.c_str(), number);
            }
        } else if (word == "hole") {
            MapHole hole;
            std::string how;
            bool good = read_hole(words, hole);
            if (good && words >> how) {
                hole.bare = how == "bare";
                good = hole.bare;
            }
            if (good)
                map->holes.push_back(hole);
            else
                khdays_log("kh2 map: %s line %d: write `hole <x|z> <x0> <y0> <z0> <x1> <y1> <z1> [bare]` (the way "
                           "through, the map's units); no opening made",
                           path.c_str(), number);
        } else if (word == "prop") {
            map->prop = true;
            if (!read_piece(words, map->prop_pieces.emplace_back()) || map->prop_pieces.back().cutscene ||
                map->prop_pieces.back().joined || map->prop_pieces.back().light || map->prop_pieces.back().laid) {
                khdays_log(
                    "kh2 map: %s line %d: write `prop <x0> <y0> <z0> <x1> <y1> <z1> <from x y z> <to x y "
                    "z> <turn degrees> [scale <x> <y> <z>] [cut] [tex <n> ...]` (the map's units, `to` the model's); "
                    "the game's model drawn",
                    path.c_str(), number);
                return nullptr;
            }
        } else if (word == "stretch_scale" || word == "stretch_warp" || word == "stretch_rise" ||
                   word == "stretch_pins" || word == "stretch_corners" || word == "stretch_ground") {
            std::string rest;
            std::getline(words, rest);
            khdays::assets::days::MapStretch m;
            khdays::assets::days::MapWarp w;
            if (word == "stretch_scale" && khdays::assets::days::parse_map_scale(rest, &m))
                map->stretches.push_back(m);
            else if ((word == "stretch_warp" && khdays::assets::days::parse_map_warp(rest, &w)) ||
                     (word == "stretch_rise" && khdays::assets::days::parse_map_rise(rest, &w)) ||
                     (word == "stretch_pins" && khdays::assets::days::parse_map_pins(rest, &w)) ||
                     (word == "stretch_corners" && khdays::assets::days::parse_map_corners(rest, &w)) ||
                     (word == "stretch_ground" && khdays::assets::days::parse_map_ground(rest, &w)))
                map->warps.push_back(w);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `stretch_scale <x|z> <factor> <about>`, `stretch_warp <axis> "
                    "<across> <lo> <hi> <falloff> <from> <to> <from> <to> ...`, `stretch_rise <axis> <across> "
                    "<lo> <hi> <falloff> <at> <up> <at> <up> ...`, `stretch_pins <x0> <z0> <x1> <z1> <ease> "
                    "[y <lo> <hi>] <x> <z> <to x> <to z> ...`, `stretch_corners [y <lo> <hi>] <x> <z> <to x> "
                    "<up> <to z> ...` or `stretch_ground [y <lo> <hi>] <x0> <z0> <step> <columns> <up> ...` (whole "
                    "rows; the room's units); left out",
                    path.c_str(), number);
        } else if (word == "lay_ground" || word == "lay_ground_face") {
            std::string rest;
            std::getline(words, rest);
            if (!(word == "lay_ground" ? khdays::assets::days::parse_ground_lay(rest, &map->lay)
                                       : khdays::assets::days::parse_ground_face(rest, &map->lay)))
                khdays_log("kh2 map: %s line %d: write `lay_ground <reach> <fade> [flat] tex "
                           "<n> ... walk <x> <z> ... [bare <x> <z> ...] [pit <x> <z> ...]`, then each "
                           "`lay_ground_face <x y z> <x y z> "
                           "<x y z>` (the room's ground on the map, the room's units); left out",
                           path.c_str(), number);
        } else if (word == "stretch_mesh" || word == "stretch_mesh_faces") {
            std::string rest;
            std::getline(words, rest);
            if (!(word == "stretch_mesh" ? khdays::assets::days::parse_mesh_points(rest, &map->plan)
                                         : khdays::assets::days::parse_mesh_faces(rest, &map->plan)))
                khdays_log(
                    "kh2 map: %s line %d: write `stretch_mesh <x> <z> <to x> <up> <to z> ...` (points, the room's "
                    "units), then `stretch_mesh_faces <i> <j> <k> ...` (three of their numbers a face, from 0, "
                    "not on one line); left out",
                    path.c_str(), number);
        } else if (word == "mesh_over") {
            double over = -1.0;
            if (words >> over && over >= 0.0 && over < 1.0)
                map->mesh_over = over;
            else
                khdays_log("kh2 map: %s line %d: write `mesh_over <height>` (how far a blended picture is put over a "
                           "solid one once laid again, the room's units, 0 to 1); %g",
                           path.c_str(), number, kBlendOver);
        } else if (word == "stretch_mesh_levels") {
            std::string rest;
            std::getline(words, rest);
            if (!khdays::assets::days::parse_mesh_levels(rest, &map->plan))
                khdays_log(
                    "kh2 map: %s line %d: write `stretch_mesh_levels <point> <n> <height> <up> ... ...` (n heights, "
                    "rising, of a `stretch_mesh` point named before it, from 0); left out",
                    path.c_str(), number);
        } else if (word == "stretch_mesh_lean") {
            std::string rest;
            std::getline(words, rest);
            if (!khdays::assets::days::parse_mesh_leans(rest, &map->plan))
                khdays_log("kh2 map: %s line %d: write `stretch_mesh_lean <point> <n> <height> <x> <z> ... ...` "
                           "(n heights, rising, of a `stretch_mesh` point named before it, from 0; how far aside "
                           "there); left out",
                           path.c_str(), number);
        } else if (word == "add_face") {
            int texture = -1;
            std::vector<std::array<float, 8>> corners;
            bool good = static_cast<bool>(words >> texture) && texture >= 0;
            for (float x = 0.0F; good && words >> x;) {
                auto &corner = corners.emplace_back();
                corner[0] = x;
                for (std::size_t i = 1; good && i < corner.size(); ++i)
                    good = static_cast<bool>(words >> corner[i]);
            }
            if (good && words.eof() && !corners.empty() && corners.size() % 3 == 0)
                map->added.push_back({texture, std::move(corners)});
            else
                khdays_log("kh2 map: %s line %d: write `add_face <texture> <x> <y> <z> <s> <t> <r> <g> <b> ...`, three "
                           "corners a triangle (the map's units, s and t in pictures, colours 1 as painted); left out",
                           path.c_str(), number);
        } else if (word == "add_points") {
            std::vector<std::array<float, 8>> points;
            bool good = true;
            for (float x = 0.0F; good && words >> x;) {
                auto &point = points.emplace_back();
                point[0] = x;
                for (std::size_t i = 1; good && i < point.size(); ++i)
                    good = static_cast<bool>(words >> point[i]);
            }
            if (good && words.eof() && !points.empty())
                map->added_points.insert(map->added_points.end(), points.begin(), points.end());
            else
                khdays_log("kh2 map: %s line %d: write `add_points <x> <y> <z> <s> <t> <r> <g> <b> ...` (the map's "
                           "units, s and t in pictures, colours 1 as painted); left out",
                           path.c_str(), number);
        } else if (word == "add_point_faces") {
            PointFaces faces;
            if (read_point_faces(words, map->added_points.size(), faces))
                map->added_faces.push_back(std::move(faces));
            else
                khdays_log("kh2 map: %s line %d: write `add_point_faces <texture> [paved] [while <game texture>] "
                           "<i> <j> <k> ...`, three `add_points` named before it a triangle, from 0; left out",
                           path.c_str(), number);
        } else if (word == "hide_sky") {
            int sky = 0;
            if (words >> sky && (sky == 1 || sky == 2) && (words >> std::ws).eof())
                map->sky_off[static_cast<std::size_t>(sky) - 1] = true;
            else
                khdays_log("kh2 map: %s line %d: write `hide_sky 1` or `hide_sky 2` (a KH1 room's first or second "
                           "sky); it is drawn",
                           path.c_str(), number);
        } else if (word == "sky_ends") {
            int sky = 0;
            if (words >> sky && (sky == 1 || sky == 2) && (words >> std::ws).eof())
                map->sky_ends[static_cast<std::size_t>(sky) - 1] = true;
            else
                khdays_log("kh2 map: %s line %d: write `sky_ends 1` or `sky_ends 2` (a KH1 room's first or second "
                           "sky); its pictures repeat up as along",
                           path.c_str(), number);
        } else if (word == "pave_disc" || word == "pave_rings" || word == "pave_path" || word == "pave_edge") {
            Paving paving;
            if (read_paving(words,
                            word == "pave_disc"    ? PavingKind::disc
                            : word == "pave_rings" ? PavingKind::rings
                            : word == "pave_edge"  ? PavingKind::edge
                                                   : PavingKind::path,
                            paving))
                map->pavings.push_back(std::move(paving));
            else
                khdays_log(
                    "kh2 map: %s line %d: write `pave_disc <x> <z> <turn degrees> <size> <inner> <beside> <below> "
                    "<far texture> in <x> <z> ...`, `pave_rings <x> <z> <size across> <size along> <texture> "
                    "... in <x> <z> ...`, `pave_path <size along> <size across> <texture> ... line <x> <z> "
                    "<x> <z> ... in <x> <z> ...` or `pave_edge <size along> <s at it> <s past it> <width> <texture> "
                    "... line <x> <z> <x> <z> ... in <x> <z> ...` (the map's units; three corners or more); paved as the map is",
                    path.c_str(), number);
        } else if (word == "stretch_mesh_tile") {
            auto &family = map->mesh_tiles.emplace_back();
            double &size = map->mesh_tile_sizes.emplace_back(1.0);
            map->mesh_tile_turns.push_back(false);
            for (std::string item; words >> item;) {
                std::pair<int, int> tile;
                if (item == "size" && words >> size && size > 0.0)
                    continue;
                if (!(size > 0.0))
                    size = 1.0;
                if (item == "turn") {
                    map->mesh_tile_turns.back() = true;
                    continue;
                }
                if (read_ways(item, false, tile))
                    family.push_back(tile);
                else
                    khdays_log(
                        "kh2 map: %s line %d: write `stretch_mesh_tile [turn] [size <times>] <texture>[:s|:t] ...`; %s left out",
                        path.c_str(), number, item.c_str());
            }
        } else if (word == "stretch_tile") {
            for (std::string item; words >> item;) {
                std::pair<int, int> tile;
                if (read_ways(item, true, tile))
                    map->stretch_tiles.push_back(tile);
                else
                    khdays_log("kh2 map: %s line %d: write `stretch_tile <texture>[:s|:t|:none] ...`; %s left out",
                               path.c_str(), number, item.c_str());
            }
        } else if (word == "stretch_still") {
            MapStill still;
            if (read_still(words, still))
                map->stills.push_back(still);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `stretch_still <x0> <y0> <z0> <x1> <y1> <z1> [like <x> <y> <z> [tile <w> <h>]] "
                    "tex <n>[:s|:t] ...` "
                    "(the map's units); stretched as the rest",
                    path.c_str(), number);
        } else if (word == "repaint") {
            MapRepaint r;
            if (read_box(words, r.box) && words >> r.from >> r.to && r.from != r.to)
                map->repaints.push_back(r);
            else
                khdays_log("kh2 map: %s line %d: write `repaint <x0> <y0> <z0> <x1> <y1> <z1> <texture> <to>` (the "
                           "map's units, two of KH1's texture numbers); drawn as it is",
                           path.c_str(), number);
        } else if (word == "stretch_repeat") {
            MapRepeat r;
            const bool read = read_box(words, r.box) && words >> r.period && r.period > 0.0F;
            std::string next;
            words >> next;
            bool fine = true;
            if (next == "x" || next == "y" || next == "z") {
                r.axis = next[0] - 'x';
                next.clear();
                words >> next;
                if (next == "at") {
                    fine = static_cast<bool>(words >> r.at);
                    next.clear();
                    words >> next;
                }
                if (next == "from") {
                    fine = fine && static_cast<bool>(words >> r.from);
                    next.clear();
                    words >> next;
                }
            }
            if (read && fine && read_pictures(words, next, r.textures))
                map->repeats.push_back(r);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `stretch_repeat <x0> <y0> <z0> <x1> <y1> <z1> <period> "
                    "[x|y|z [at <place>] [from <place>]] [tex <n> ...]` (the map's units); stretched as the rest",
                    path.c_str(), number);
        } else if (word == "stretch_hold") {
            MapHold h;
            std::string axis, next;
            const bool read = words >> axis && (axis == "x" || axis == "y" || axis == "z") && read_box(words, h.box);
            h.axis = read ? axis[0] - 'x' : 1;
            words >> next;
            if (read && read_pictures(words, next, h.textures))
                map->holds.push_back(h);
            else
                khdays_log("kh2 map: %s line %d: write `stretch_hold <x|y|z> <x0> <y0> <z0> <x1> <y1> <z1> [tex <n> "
                           "...]` (the map's units); stretched as the rest",
                           path.c_str(), number);
        } else if (word == "stretch_light") {
            MapLight l;
            std::string next, axis;
            bool read = read_box(words, l.box);
            words >> next;
            if (read && next == "mirror") {
                read = words >> axis >> l.across && (axis == "x" || axis == "y" || axis == "z");
                l.mirror = axis == "x" ? 0 : axis == "y" ? 1 : 2;
                next.clear();
                words >> next;
            }
            if (read && read_pictures(words, next, l.textures))
                map->lights.push_back(l);
            else
                khdays_log("kh2 map: %s line %d: write `stretch_light <x0> <y0> <z0> <x1> <y1> <z1> [mirror <x|y|z> "
                           "<at>] [tex <n> ...]` (the map's units); lit as its own pieces",
                           path.c_str(), number);
        } else if (word == "stretch_even") {
            MapEven e;
            std::string axis, next;
            const bool read = words >> axis && (axis == "x" || axis == "z") && read_box(words, e.box);
            e.axis = axis == "x" ? 0 : 2;
            words >> next;
            const auto a = static_cast<std::size_t>(e.axis);
            if (read && e.box[a + 3] > e.box[a] && read_pictures(words, next, e.textures))
                map->evens.push_back(e);
            else
                khdays_log(
                    "kh2 map: %s line %d: write `stretch_even <x|z> <x0> <y0> <z0> <x1> <y1> <z1> [tex <n> ...]` "
                    "(the map's units); stretched as the rest",
                    path.c_str(), number);
        } else if (word == "stretch_lay") {
            MapLay lay;
            if (read_lay(words, lay))
                map->lays.push_back(lay);
            else
                khdays_log("kh2 map: %s line %d: write `stretch_lay <x|z> <x0> <y0> <z0> <x1> <y1> <z1> <from> <to> "
                           "[<from> <to> ...] [across <from> <to> ...] [arch <at> <y> <at> <y> ...] [follow <y>] "
                           "[light] [tex <n> ...]` (the map's units, the first range's start under the last one's "
                           "end); stretched as the rest",
                           path.c_str(), number);
        } else if (word == "stretch_whole") {
            std::string rest;
            std::getline(words, rest);
            khdays::assets::days::StretchWhole w;
            if (khdays::assets::days::parse_stretch_whole(rest, &w))
                map->wholes.push_back(w);
            else
                khdays_log("kh2 map: %s line %d: write `stretch_whole <x0> <y0> <z0> <x1> <y1> <z1>` (the room's "
                           "units); stretched as the rest",
                           path.c_str(), number);
        } else {
            khdays_log(
                "kh2 map: %s line %d: `%s` not known; write `map <file>`, `groups <mask>`, `objects <area> <program> <name> ...`, "
                "`hide`, `unfogged`, `fog_limits <least> <most>`, `group <n>`, "
                "`room <map>`, `keep <shape>`, `ride_groups`, `ride_object`, `move_group <group> <from x y z> <to x y z> "
                "<turn>`, `stretch [x|y|z] <at> <by> [over <length> [squeeze]] [drawn]`, `stretch_whole <box>`, "
                "`stretch_still <box> [like <x> <y> <z> [tile <w> <h>]] tex <n> ...`, `copy <map> <part>`, `move_part <part>`, "
                "`hole <x|z> <box>`, `prop <part>` (a part: `<box> <from> <to> <turn> [scale <x> <y> <z>] [cut] [tex "
                "<n> ...]`), `room_frame <scale> "
                "<turn> <x> <y> <z>`, `map_frame <scale x y z> <yaw> <pitch> <roll> <x> <y> <z>` or "
                "`hang_piece <piece> <shape> <from> <to> <turn> <tilt> <scale> tex <n> ...`, "
                "`hide_faces <x0> <y0> <z0> <x1> <y1> <z1> [<facing x y z>] [tex <n> ...]`, `hide_shot <camera box> "
                "<box> [tex <n> ...]`, `hide_sky <1|2>`, `scene_rise <placed y> <by>`, "
                "`shot_rise <x|y|z> <camera box> <by> <by>`",
                path.c_str(), number, word.c_str());
        }
    }
    if (map->group >= 0) {
        for (const auto &[file, g] : map->links) {
            if (file.empty()) {
                khdays_log("kh2 map: %s links group %d to no map; write `map kh2map/<name>.map` before its `group` "
                           "line (the map whose group it is); the game's model drawn",
                           path.c_str(), g);
                return nullptr;
            }
            group_linked[file][static_cast<std::size_t>(g)] = true;
        }
        return map;
    }
    if (map->of_game() && (map->room_map.empty() || map->hide || !map->file.empty())) {
        khdays_log(
            "kh2 map: %s shifts its model, tints it or leaves it unfogged: write `room <map>` (the map its room is drawn "
            "as) and no `map` or `hide`; the game's model drawn as the game has it",
            path.c_str());
        return nullptr;
    }
    if (!map->hide && !map->of_game() && map->file.empty()) {
        khdays_log("kh2 map: %s names no map; write `map kh2map/<name>.map` (or `hide`); the game's model drawn",
                   path.c_str());
        return nullptr;
    }
    return map;
}

} // namespace khdays::kh2_map
