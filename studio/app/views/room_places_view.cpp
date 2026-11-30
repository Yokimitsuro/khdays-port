// Room places (docs/STUDIO.md, "Room places"): everything the game's missions put in one room -- starts, spawners,
// chests, emblems, examine points, triggers, field pieces -- and the room's own gate parts (thorns, light walls,
// shutters) and arrival points, each a named box where it spawns, over Days's room or, for a room drawn as a KH2 map,
// over the map where the port puts it (its fit and pins). Chosen by a click, Ctrl+click or a box, moved and turned
// with the gizmo, spread or drawn together, and written back into each mission's own files. The room's pins are
// shown, dragged, found and written into its collision settings.
#include "../app.h"
#include "../game_meshes.h"
#include "../preview3d.h"

#include "core/files/paths.h"
#include "core/models/bones.h"
#include "core/models/game_model.h"
#include "core/models/model_files.h"
#include "core/rooms/kh2_room_move.h"
#include "core/rooms/kh2_source.h"
#include "core/rooms/room_places.h"
#include "core/rooms/worlds.h"

#include "khdays/vfs/filesystem.h"

#include "imgui.h"

extern "C" {
#include "render/png_io.h"
}

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
#include <cmath>
#include <future>
#include <map>
#include <memory>
#include <set>

namespace studio {

namespace {

namespace assets = khdays::assets;
namespace days = khdays::assets::days;
using P3 = std::array<double, 3>;
using F3 = std::array<float, 3>;

constexpr double kPi = 3.14159265358979323846;

struct Texture {
    std::vector<std::uint8_t> rgba;
    int width = 0, height = 0;
};

struct RoomModel {
    GameModel game;
    std::vector<Mat> palette;
};

enum class Drag { none, axis_x, axis_y, axis_z, plane, ring, box, pin, length };

struct Loaded {
    RoomPlaces places;
    std::string error;
};

struct View {
    std::string world = "tt";
    int room = 0;
    std::vector<std::string> worlds;
    int room_count = 0;
    // what was read
    bool loaded = false;
    std::string error;
    std::future<Loaded> reading;
    RoomPlaces places;
    std::vector<RoomModel> models;
    std::map<std::string, Texture> textures;
    // the room as a KH2 map
    bool has_kh2 = false;
    std::string kh2_note;
    Kh2RoomSettings settings;
    Kh2MapGeometry map;
    std::vector<Pin> pins;
    bool pins_changed = false;
    RoomMove move;
    GroundTriangles room_grounds, map_grounds;
    bool has_kh2_model = false;
    assets::ImportedModel kh2_model;
    PinFound measured;
    std::future<PinFound> finding;
    std::atomic<bool> cancel{false};
    std::vector<std::string> pin_log;
    // what is shown
    bool on_kh2 = true;  // the KH2 map's frame (else Days's room)
    bool show_room = true, show_floor = false, show_walls = false, show_labels = true, show_pins = true;
    int mission = -1;  // -1 every mission
    std::map<std::string, bool> kinds;
    // chosen
    std::set<std::size_t> chosen;
    int pin = -1;
    // the drag under way: from where each chosen was shown
    Drag drag = Drag::none;
    ImVec2 drag_mouse{};
    P3 drag_floor{};
    std::vector<P3> drag_from;
    std::vector<double> drag_heading;
    Pin drag_pin{};
    float spread = 1.0f;
    bool spread_heights = false;
    bool keep_floor = true;
    std::string message;
    // the camera
    float yaw = 30.0f, pitch = 55.0f, distance = 40.0f;
    std::array<float, 3> target{0, 0, 0};
    std::unique_ptr<Preview> preview;
    // the game's models by their files in the dump (a place's figures)
    struct Model {
        bool tried = false, ok = false;
        GameModel game;
        std::vector<Mat> palette;
        std::string name;
    };
    std::map<std::string, Model> models_by_files;
    bool shapes_for_all = false;
    // what each place's drawing covers (the frame shown; lo above hi: nothing), for choosing by a click on it
    std::vector<std::pair<P3, P3>> bounds;
    ImVec2 last_click{-1e9f, -1e9f};
    bool show_bob = true;  // the KH2 map's pieces (its BOB models: kh2_room names them bob<n>)
    // the KH2 map's model made from the HD pack, and the frame its units are in
    std::future<std::string> making;
    fs::path kh2_model_file;
    float kh2_unit = 1.0f;
    F3 kh2_axes{1, 1, 1};
    // a length dragged by its handle
    int handle_place = -1;
    std::string handle_length;
    bool handle_diameter = false;
    P3 handle_centre{};
    // the Map fit (draw_map_fit): the KH2 map put in Days's room by a frame of its own, as the port puts it while
    // its KH2 scaled maps are off (port/runtime/rooms/kh2_collision.cpp frame_of)
    bool fit_open = false;
    std::vector<int> object_members;  // the room's models' world members (a drawn-only map's settings are under one)
    days::MapFrame fit, fit_saved;
    bool fit_uniform = true;
    int fit_view = 0;  // FitView
    bool fit_days = true, fit_kh2 = true, fit_kh2_collision = false, fit_days_collision = false, fit_pieces = true,
         fit_effects = true, fit_places = true;
    float fit_alpha = 0.7f;
    float fit_yaw = 30.0f, fit_pitch = 55.0f, fit_distance = 40.0f;
    std::array<float, 3> fit_target{0, 0, 0};
    std::unique_ptr<Preview> fit_preview;
    std::string fit_message;
    // the map's floor against Days's under the frame measured last (median, 90th percentile of the distance)
    days::MapFrame fit_measured;
    bool fit_has_measure = false;
    double fit_median = 0.0, fit_p90 = 0.0;
};

View v;

// The bounds of what is drawn now (draw_figure's and draw_box's points), when collecting
std::pair<P3, P3>* collecting = nullptr;
void grow(const std::array<float, 3>& p) {
    if (collecting == nullptr)
        return;
    for (std::size_t k = 0; k < 3; ++k) {
        collecting->first[k] = std::min(collecting->first[k], static_cast<double>(p[k]));
        collecting->second[k] = std::max(collecting->second[k], static_cast<double>(p[k]));
    }
}

fs::path nitrofs() {
    return khdays::vfs::data_root() / "nitrofs";
}

const Texture* texture_of(const GameModel& g, const std::string& name, const std::string& palette) {
    const std::string key = g.label + "|" + name + "@" + palette;
    const auto found = v.textures.find(key);
    if (found != v.textures.end())
        return found->second.rgba.empty() ? nullptr : &found->second;
    Texture t;
    const fs::path file = game_texture_file(g, name, palette);
    if (!file.empty()) {
        const char* error = nullptr;
        std::uint8_t* px = khdays_png_read(u8(file).c_str(), &t.width, &t.height, &error);
        if (px != nullptr) {
            t.rgba.assign(px, px + static_cast<std::size_t>(t.width) * static_cast<std::size_t>(t.height) * 4u);
            khdays_png_free(px);
        }
    }
    const auto it = v.textures.emplace(key, std::move(t)).first;
    return it->second.rgba.empty() ? nullptr : &it->second;
}

// The game's model whose files in the dump are `files` (`<file>/mdl/`), loaded once; null when the dump has none
View::Model* model_for(App& app, const std::string& files) {
    View::Model& m = v.models_by_files[files];
    if (m.tried)
        return m.ok ? &m : nullptr;
    m.tried = true;
    for (const auto& it : app.catalog.items) {
        if (it.kind != Kind::model || it.key.rfind(files, 0) != 0)
            continue;
        std::string why;
        if (load_game_model(nitrofs(), resolve(app.settings, app.settings.graphics_dump), it.key, &m.game, &why)) {
            std::vector<Mat> node_world;
            pose_game_model(m.game, nullptr, 0.0f, &node_world, &m.palette);
            m.ok = true;
            m.name = it.key.substr(files.size());
        }
        break;
    }
    return m.ok ? &m : nullptr;
}

// --- frames: what is shown is the room's own, or where the port puts it on the KH2 map ---

bool kh2_frame() {
    return v.on_kh2 && v.has_kh2;
}

P3 shown(const RoomPlace& p) {
    if (!kh2_frame())
        return p.at;
    // an arrival point stands on the floor as the port moves it
    return p.what == "arrival" ? v.move.apply_standing(p.at, khdays::assets::days::kArrivalHeight) : v.move.apply(p.at);
}

double shown_heading(const RoomPlace& p) {
    return p.heading + (kh2_frame() ? v.move.turn_at(p.at[0], p.at[2]) * 180.0 / kPi : 0.0);
}

double shown_scale(const RoomPlace& p) {
    return kh2_frame() ? v.move.length_scale(p.at) : 1.0;
}

// A point shown taken back to the room's own (on the map: what the port moves back onto it)
P3 from_shown(const P3& d) {
    return kh2_frame() ? v.move.unapply_grounded(d) : d;
}

double heading_from_shown(const P3& room_at, double shown_degrees) {
    double h = shown_degrees - (kh2_frame() ? v.move.turn_at(room_at[0], room_at[2]) * 180.0 / kPi : 0.0);
    while (h > 180)
        h -= 360;
    while (h <= -180)
        h += 360;
    return h;
}

const GroundTriangles& shown_grounds() {
    return kh2_frame() ? v.map_grounds : v.room_grounds;
}

void rebuild_move() {
    if (!v.has_kh2)
        return;
    v.move = kh2_room_move(v.settings, v.pins, v.places.collision, v.map);
    v.map_grounds.clear();
    for (const auto& t : v.map.grounds) {
        std::array<std::array<double, 3>, 3> d{};
        for (std::size_t c = 0; c < 3; ++c)
            for (std::size_t k = 0; k < 3; ++k)
                d[c][k] = t[c][k];
        v.map_grounds.push_back(d);
    }
}

// --- reading ---

void frame_the_room() {
    double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
    for (const auto& t : shown_grounds())
        for (const auto& c : t)
            for (std::size_t k = 0; k < 3; ++k) {
                lo[k] = std::min(lo[k], c[k]);
                hi[k] = std::max(hi[k], c[k]);
            }
    if (kh2_frame()) {  // the map is larger than the room: its part the room lands on
        for (std::size_t k = 0; k < 3; ++k) {
            lo[k] = 1e30;
            hi[k] = -1e30;
        }
        for (const auto& t : v.room_grounds)
            for (const auto& c : t) {
                const P3 m = v.move.apply_flat(c);
                for (std::size_t k = 0; k < 3; ++k) {
                    lo[k] = std::min(lo[k], m[k]);
                    hi[k] = std::max(hi[k], m[k]);
                }
            }
    }
    if (lo[0] <= hi[0]) {
        v.target = {static_cast<float>((lo[0] + hi[0]) * 0.5), static_cast<float>(lo[1]),
                    static_cast<float>((lo[2] + hi[2]) * 0.5)};
        v.distance = static_cast<float>(std::max({hi[0] - lo[0], hi[2] - lo[2], 6.0}) * 1.2);
    }
}

void load_room_models(App& app) {
    v.models.clear();
    v.textures.clear();
    v.object_members.clear();
    World w;
    std::string why;
    const Mod* mod = app.current_mod();
    std::error_code ec;
    const fs::path own = mod != nullptr ? mod->dir / "files" / path_u8(world_path(v.world)) : fs::path();
    bool read = false;
    if (!own.empty() && fs::is_regular_file(own, ec)) {
        std::ifstream in(own, std::ios::binary);
        read = parse_world({std::istreambuf_iterator<char>(in), {}}, v.world, &w, &why);
    } else {
        read = load_world(nitrofs(), v.world, &w, &why);
    }
    if (!read || w.rooms.empty())
        return;
    v.room_count = static_cast<int>(w.rooms.size());
    if (v.room < 0 || v.room >= v.room_count)
        return;
    const fs::path dump = resolve(app.settings, app.settings.graphics_dump);
    for (const auto& o : w.rooms[static_cast<std::size_t>(v.room)].objects) {
        v.object_members.push_back(o.member);
        const std::string prefix = world_path(v.world) + "#" + std::to_string(o.member) + "/mdl/";
        for (const auto& it : app.catalog.items) {
            if (it.kind != Kind::model || it.key.rfind(prefix, 0) != 0)
                continue;
            RoomModel rm;
            if (load_game_model(nitrofs(), dump, it.key, &rm.game, &why)) {
                std::vector<Mat> node_world;
                pose_game_model(rm.game, nullptr, 0.0f, &node_world, &rm.palette);
                v.models.push_back(std::move(rm));
            }
            break;
        }
    }
}

// The made model taken, in the frame the map's floors are in: of its units (KH2's, or at 0.01) and the signs of its
// axes, the one most of the floors' corners lie on a point of the model in
void adopt_kh2_model() {
    std::string why;
    v.has_kh2_model = import_model(v.kh2_model_file, &v.kh2_model, &why);
    if (!v.has_kh2_model)
        return;
    std::map<std::array<long, 3>, bool> cells;  // the model's points, 0.25-unit cells, per candidate
    std::vector<F3> corners;
    for (const auto& t : v.map.grounds)
        for (const auto& c : t)
            corners.push_back(c);
    if (corners.size() > 3000)
        corners.resize(3000);
    int best = -1;
    float best_unit = 1;
    F3 best_axes{1, 1, 1};
    for (const float unit : {1.0f, 0.01f})
        for (const float sx : {1.0f, -1.0f})
            for (const float sy : {1.0f, -1.0f})
                for (const float sz : {1.0f, -1.0f}) {
                    cells.clear();
                    for (const auto& mesh : v.kh2_model.model.meshes)
                        if (!mesh.sky)
                            for (const auto& x : mesh.vertices)
                                cells[{std::lround(x.position[0] * unit * sx * 4),
                                       std::lround(x.position[1] * unit * sy * 4),
                                       std::lround(x.position[2] * unit * sz * 4)}] = true;
                    // a corner within a cell of a model point: hb32's drawn paving stands ~0.15 over its collision
                    // (11% of its corners in the very cell, 56% within one; tt08 52% and 88%)
                    int hits = 0;
                    for (const F3& c : corners) {
                        const std::array<long, 3> at{std::lround(c[0] * 4), std::lround(c[1] * 4),
                                                     std::lround(c[2] * 4)};
                        bool hit = false;
                        for (long dx = -1; dx <= 1 && !hit; ++dx)
                            for (long dy = -1; dy <= 1 && !hit; ++dy)
                                for (long dz = -1; dz <= 1 && !hit; ++dz)
                                    hit = cells.count({at[0] + dx, at[1] + dy, at[2] + dz}) > 0;
                        hits += hit ? 1 : 0;
                    }
                    if (hits > best) {
                        best = hits;
                        best_unit = unit;
                        best_axes = {sx, sy, sz};
                    }
                }
    v.kh2_unit = best_unit;
    v.kh2_axes = best_axes;
    v.has_kh2_model = best > static_cast<int>(corners.size() / 4);  // (else not the same map: its floors shown)
}

// The room's KH2 settings: its collision's, else (a map only drawn over the room) one of its models'
bool find_room_kh2_settings(App& app, Kh2RoomSettings* out, std::string* why) {
    if (find_kh2_room_settings(app.mods, v.world, v.places.collision_member, out, why))
        return out->has_fit;
    return why->empty() && find_kh2_drawn_settings(app.mods, v.world, v.object_members, out, why);
}

void load_kh2(App& app) {
    v.has_kh2 = false;
    v.has_kh2_model = false;
    v.kh2_note.clear();
    v.pins.clear();
    v.pins_changed = false;
    v.pin = -1;
    std::string why;
    if (!find_room_kh2_settings(app, &v.settings, &why)) {
        v.kh2_note = why.empty() ? tr(app.language, S::rp_no_kh2) : why;
        return;
    }
    if (!load_kh2_map_geometry(app.mods, v.settings.map, v.settings.groups, &v.map, &why)) {
        v.kh2_note = why;
        return;
    }
    drop_kh2_faces(&v.map, v.settings.drops);
    v.has_kh2 = true;
    v.fit = v.fit_saved = kh2_room_frame(v.settings);
    v.fit_has_measure = false;
    v.fit_message.clear();
    v.pins = v.settings.pins;
    v.room_grounds = room_ground_triangles(v.places.collision);
    rebuild_move();
    v.measured = measure_pins(v.places.collision, v.map, v.settings.fit, v.pins);
    // the map's model with its HD pictures, made once from the HD pack's own files (kh2map/<map>.map and its pages)
    const std::string stem = fs::path(path_u8(v.settings.map)).stem().string();
    v.kh2_model_file = kh2_folder(app.settings) / "made-hd" / path_u8(stem) / path_u8(stem + ".gltf");
    std::error_code ec;
    if (fs::is_regular_file(v.kh2_model_file, ec)) {
        adopt_kh2_model();
    } else {
        const fs::path map_file = find_in_mods(app.mods, v.settings.map);
        const fs::path hd = map_file.parent_path() / path_u8(stem);
        const fs::path out = v.kh2_model_file;
        if (!map_file.empty())
            v.making = std::async(std::launch::async, [map_file, hd, stem, out] {
                Kh2Made made;
                std::string why;
                return make_kh2_room_from(map_file, hd, stem, out, &made, &why) ? std::string() : why;
            });
    }
    if (!v.has_kh2_model)
        v.kh2_note = tr(app.language, S::rp_kh2_model_missing);
}

void start_reading(App& app) {
    const Mod* mod = app.current_mod();
    const fs::path mod_dir = mod != nullptr ? mod->dir : fs::path();
    const std::string world = v.world;
    const int room = v.room;
    v.loaded = false;
    v.error.clear();
    v.chosen.clear();
    v.message.clear();
    v.reading = std::async(std::launch::async, [world, room, mod_dir] {
        Loaded l;
        if (!collect_room_places(nitrofs(), mod_dir, world, room, &l.places, &l.error) && l.error.empty())
            l.error = "the room could not be read";
        return l;
    });
}

void take_read(App& app) {
    if (!v.reading.valid() || v.reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;
    Loaded l = v.reading.get();
    v.error = l.error;
    if (!l.error.empty())
        return;
    const bool same = v.places.world == l.places.world && v.places.room == l.places.room;
    v.places = std::move(l.places);
    v.loaded = true;
    for (const RoomPlace& p : v.places.places)
        v.kinds.emplace(p.what, true);
    if (same)
        return;  // read again after saving: the view kept
    load_room_models(app);
    load_kh2(app);
    if (!v.has_kh2)
        v.room_grounds = room_ground_triangles(v.places.collision);
    frame_the_room();
}

// --- drawing ---

bool visible(const RoomPlace& p) {
    if (v.mission >= 0 && p.ref.mission >= 0 && p.ref.mission != v.mission)
        return false;
    // a gate part in the missions that build it (or in every one, by the world's own flags)
    if (v.mission >= 0 && p.ref.source == PlaceRef::Source::gate_part &&
        (p.built_always ? std::find(p.unbuilt_in.begin(), p.unbuilt_in.end(), v.mission) != p.unbuilt_in.end()
                        : std::find(p.built_in.begin(), p.built_in.end(), v.mission) == p.built_in.end()))
        return false;
    const auto k = v.kinds.find(p.what);
    return k == v.kinds.end() || k->second;
}

std::array<float, 3> kind_colour(const std::string& what) {
    if (what == "start")
        return {0.35f, 0.65f, 1.0f};
    if (what == "spawner")
        return {1.0f, 0.3f, 0.3f};
    if (what == "chest" || what == "prize box")
        return {1.0f, 0.8f, 0.25f};
    if (what == "emblem")
        return {0.45f, 1.0f, 0.8f};
    if (what == "examine")
        return {0.8f, 0.5f, 1.0f};
    if (what == "trigger" || what == "task")
        return {0.5f, 1.0f, 0.4f};
    if (what == "thorn" || what == "light wall" || what == "shutter" || what == "gate part")
        return {1.0f, 0.55f, 0.15f};
    if (what == "arrival" || what == "marker")
        return {0.85f, 0.85f, 0.85f};
    return {0.4f, 0.9f, 1.0f};
}

ImU32 colour32(const std::array<float, 3>& c, float a = 1.0f) {
    return IM_COL32(static_cast<int>(c[0] * 255), static_cast<int>(c[1] * 255), static_cast<int>(c[2] * 255),
                    static_cast<int>(a * 255));
}

// The way a heading faces along the floor (0: -z, -90: +x)
std::array<double, 2> facing_way(double degrees) {
    const double a = degrees * kPi / 180.0;
    return {-std::sin(a), -std::cos(a)};
}

// A box's eight corners: its point at its base (a trigger's, a task's, an examine point's at its middle)
std::array<F3, 8> box_corners(const RoomPlace& p) {
    const P3 c = shown(p);
    const double s = shown_scale(p);
    const auto f = facing_way(shown_heading(p));
    const std::array<double, 2> r{-f[1], f[0]};
    const bool middle = p.what == "trigger" || p.what == "task" || p.what == "examine";
    const double y0 = middle ? c[1] - p.half[1] * s : c[1],
                 y1 = middle ? c[1] + p.half[1] * s : c[1] + 2 * p.half[1] * s;
    std::array<F3, 8> out{};
    int i = 0;
    for (const double y : {y0, y1})
        for (const double a : {-1.0, 1.0})
            for (const double b : {-1.0, 1.0}) {
                const double x = a * p.half[0] * s, z = b * p.half[2] * s;
                out[static_cast<std::size_t>(i++)] = {static_cast<float>(c[0] + r[0] * x + f[0] * z),
                                                      static_cast<float>(y),
                                                      static_cast<float>(c[2] + r[1] * x + f[1] * z)};
            }
    return out;
}

// A place's radii, squares, lines and boxes in the room's own frame, each with the length a handle on it sets
struct Shape {
    std::vector<P3> points;
    bool closed = false;
    ImU32 colour = IM_COL32_WHITE;
    std::string length;  // the length its handle sets ("" none)
    bool diameter = false;
    P3 handle{}, centre{};
};

std::vector<Shape> place_shapes(const RoomPlace& p) {
    std::vector<Shape> out;
    const auto value = [&](const char* name) {
        const PlaceLength* l = p.length(name);
        return l != nullptr ? l->value : 0.0;
    };
    const auto circle = [&](const P3& c, double r, ImU32 colour, const char* length, bool diameter) {
        if (r <= 0.01 || r > 400)
            return;
        Shape sh;
        for (int k = 0; k < 48; ++k) {
            const double a = k * 2 * kPi / 48;
            sh.points.push_back({c[0] + std::sin(a) * r, c[1] + 0.05, c[2] + std::cos(a) * r});
        }
        sh.closed = true;
        sh.colour = colour;
        sh.length = length;
        sh.diameter = diameter;
        sh.handle = {c[0] + r, c[1] + 0.05, c[2]};
        sh.centre = c;
        out.push_back(sh);
    };
    const auto square = [&](const P3& c, double hx, double hz, double y0, double y1, ImU32 colour, const char* length,
                            bool diameter) {
        if (hx <= 0.01 && hz <= 0.01)
            return;
        for (const double y : {y0, y1}) {
            Shape sh;
            sh.points = {{c[0] - hx, y, c[2] - hz},
                         {c[0] + hx, y, c[2] - hz},
                         {c[0] + hx, y, c[2] + hz},
                         {c[0] - hx, y, c[2] + hz}};
            sh.closed = true;
            sh.colour = colour;
            if (y == y0) {
                sh.length = length;
                sh.diameter = diameter;
                sh.handle = {c[0] + hx, y, c[2]};
                sh.centre = c;
            }
            out.push_back(sh);
            if (y0 == y1)
                break;
        }
    };
    const auto line = [&](const P3& a, const P3& b, ImU32 colour, const char* length, bool diameter) {
        Shape sh;
        sh.points = {a, b};
        sh.colour = colour;
        sh.length = length;
        sh.diameter = diameter;
        sh.handle = b;
        sh.centre = diameter ? P3{(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2} : a;
        out.push_back(sh);
    };
    const P3& c = p.at;
    const ImU32 layout = IM_COL32(255, 120, 120, 255), keep = IM_COL32(120, 200, 255, 200),
                trigger = IM_COL32(255, 230, 90, 255), spread = IM_COL32(200, 200, 200, 160),
                area = IM_COL32(140, 255, 120, 255);
    if (p.what == "spawner") {
        const double l = value("layout size");
        switch (static_cast<int>(std::lround(value("layout")))) {
        case 1: square(c, l / 2, l / 2, c[1] + 0.05, c[1] + 0.05, layout, "layout size", true); break;
        case 2:
            line({c[0] - l / 2, c[1] + 0.05, c[2]}, {c[0] + l / 2, c[1] + 0.05, c[2]}, layout, "layout size", true);
            break;
        case 3: line(c, {c[0], c[1] + l, c[2]}, layout, "", false); break;
        case 4: line({c[0], c[1] + 0.05, c[2] - l / 2}, {c[0], c[1] + 0.05, c[2] + l / 2}, layout, "", false); break;
        case 5: circle(c, l / 2, layout, "layout size", true); break;
        default: break;
        }
        circle(c, value("keep near"), keep, "keep near", false);
        circle(c, value("spread"), spread, "spread", false);
        // its trigger sphere about its second point
        P3 t = c;
        for (const PlaceRef& r : p.also)
            if (r.offset != P3{})
                t = {c[0] + r.offset[0], c[1] + r.offset[1], c[2] + r.offset[2]};
        circle(t, value("trigger radius"), trigger, "trigger radius", false);
    } else if (p.what == "trigger") {
        square(c, value("half width"), value("half depth"), c[1] - value("half height"), c[1] + value("half height"),
               area, "half width", false);
    } else if (p.what == "task") {
        const int shape = static_cast<int>(std::lround(value("shape")));
        if (shape == 3 || shape == 4)
            square(c, value("radius"), shape == 3 ? value("depth") : value("height"),
                   c[1] - (shape == 3 ? value("height") : 0), c[1] + (shape == 3 ? value("height") : 0), area, "radius",
                   false);
        else
            circle(c, value("radius"), area, "radius", false);
        if (shape == 1 && value("height") > 0)
            line(c, {c[0], c[1] + value("height"), c[2]}, area, "", false);
    } else if (p.what == "examine") {
        circle(c, value("radius"), area, "radius", false);
        if (value("height") > 0)
            line(c, {c[0], c[1] + value("height"), c[2]}, area, "", false);
    } else if (p.what == "lift" && p.length("top") != nullptr && p.length("bottom") != nullptr) {
        line({c[0], value("bottom"), c[2]}, {c[0], value("top"), c[2]}, area, "", false);
        circle(c, value("radius"), area, "radius", false);
    } else {
        circle(c, value("radius"), area, "radius", false);
    }
    return out;
}

void draw_box(Preview& pv, const std::array<F3, 8>& k, std::array<float, 3> colour, float alpha) {
    for (const F3& corner : k)
        grow(corner);
    // faces by corner index: bit 0 b (z), bit 1 a (x), bit 2 y
    static const int faces[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
    for (const auto& f : faces) {
        auto vx = [&](int i) {
            PreviewVertex o;
            o.position = k[static_cast<std::size_t>(i)];
            o.colour = {1, 1, 1, alpha};
            return o;
        };
        pv.triangle(vx(f[0]), vx(f[1]), vx(f[2]), PreviewImage{}, false, colour, {PreviewAlpha::Mode::blend});
        pv.triangle(vx(f[0]), vx(f[2]), vx(f[3]), PreviewImage{}, false, colour, {PreviewAlpha::Mode::blend});
    }
}

// A box turned to `heading` (degrees, the game's), its middle `centre` plus `offset` (right, up, forward)
std::array<F3, 8> turned_box(const P3& centre, const P3& offset, const P3& half, double heading) {
    const auto f = facing_way(heading);
    const std::array<double, 2> r{-f[1], f[0]};
    const P3 c{centre[0] + r[0] * offset[0] + f[0] * offset[2], centre[1] + offset[1],
               centre[2] + r[1] * offset[0] + f[1] * offset[2]};
    std::array<F3, 8> out{};
    int i = 0;
    for (const double y : {-1.0, 1.0})
        for (const double a : {-1.0, 1.0})
            for (const double b : {-1.0, 1.0}) {
                const double x = a * half[0], z = b * half[2];
                out[static_cast<std::size_t>(i++)] = {static_cast<float>(c[0] + r[0] * x + f[0] * z),
                                                      static_cast<float>(c[1] + y * half[1]),
                                                      static_cast<float>(c[2] + r[1] * x + f[1] * z)};
            }
    return out;
}

// A character's place: a plain figure of the studio's own (a body, a head, a nose the way it faces), `height` tall
void draw_stand_in(Preview& pv, const P3& at, double heading, double height, std::array<float, 3> colour, float alpha) {
    const double h = height;
    draw_box(pv, turned_box(at, {0, h * 0.3, 0}, {h * 0.16, h * 0.3, h * 0.11}, heading), colour, alpha);
    draw_box(pv, turned_box(at, {0, h * 0.72, 0}, {h * 0.12, h * 0.12, h * 0.12}, heading),
             {colour[0] * 0.85f + 0.15f, colour[1] * 0.85f + 0.15f, colour[2] * 0.85f + 0.15f}, alpha);
    draw_box(pv, turned_box(at, {0, h * 0.72, h * 0.15}, {h * 0.04, h * 0.04, h * 0.05}, heading), {1, 1, 1}, alpha);
}

// One of the game's models at a place: turned to `heading` (as the game turns a model: about y), scaled, moved there
void draw_figure(Preview& pv, const View::Model& m, const P3& at, double heading, double scale) {
    const double a = heading * kPi / 180.0, c = std::cos(a), sn = std::sin(a);
    draw_game_meshes(
        pv, m.game, m.palette, game_looks(m.game, {}, 0.0f),
        [&m](const std::string& texture, const std::string& palette) {
            const Texture* t = texture_of(m.game, texture, palette);
            return t != nullptr ? PreviewImage{t->rgba.data(), t->width, t->height} : PreviewImage{};
        },
        [&](std::array<float, 3>& position, std::array<float, 3>& normal) {
            const double x = position[0] * scale, y = position[1] * scale, z = position[2] * scale;
            position = {static_cast<float>(at[0] + c * x + sn * z), static_cast<float>(at[1] + y),
                        static_cast<float>(at[2] - sn * x + c * z)};
            grow(position);
            const double nx = normal[0], nz = normal[2];
            normal = {static_cast<float>(c * nx + sn * nz), normal[1], static_cast<float>(-sn * nx + c * nz)};
        },
        true);
}

void draw_triangles(Preview& pv, const std::vector<std::array<std::array<float, 3>, 3>>& t, std::array<float, 3> tint,
                    float alpha) {
    for (const auto& tri : t) {
        const F3 e0{tri[1][0] - tri[0][0], tri[1][1] - tri[0][1], tri[1][2] - tri[0][2]};
        const F3 e1{tri[2][0] - tri[0][0], tri[2][1] - tri[0][1], tri[2][2] - tri[0][2]};
        F3 n{e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2], e0[0] * e1[1] - e0[1] * e1[0]};
        const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l <= 0)
            continue;
        for (auto& c : n)
            c /= l;
        auto vx = [&](int i) {
            PreviewVertex o;
            o.position = tri[static_cast<std::size_t>(i)];
            o.normal = n;
            o.colour = {1, 1, 1, alpha};
            return o;
        };
        pv.triangle(vx(0), vx(1), vx(2), PreviewImage{}, false, tint,
                    alpha < 1.0f ? PreviewAlpha{PreviewAlpha::Mode::blend} : PreviewAlpha{});
    }
}

void draw_scene(App& app, Preview& pv) {
    if (kh2_frame()) {
        if (v.show_room && v.has_kh2_model) {
            for (const auto& mesh : v.kh2_model.model.meshes) {
                if (mesh.sky)
                    continue;
                if (!v.show_bob && (mesh.name.rfind("bob", 0) == 0 || mesh.material_name.rfind("bob_", 0) == 0))
                    continue;
                const assets::DecodedTexture* t = nullptr;
                for (const auto& [name, decoded] : v.kh2_model.textures)
                    if (name == mesh.texture_name && !decoded.rgba.empty())
                        t = &decoded;
                PreviewImage image;
                if (t != nullptr)
                    image = {t->rgba.data(), t->width, t->height};
                const float tw = t != nullptr ? static_cast<float>(t->width) : 1.0f;
                const float th = t != nullptr ? static_cast<float>(t->height) : 1.0f;
                auto vertex = [&](const assets::NeutralVertex& x) {
                    PreviewVertex o;
                    for (std::size_t k = 0; k < 3; ++k) {
                        o.position[k] = x.position[k] * v.kh2_unit * v.kh2_axes[k];
                        o.normal[k] = x.normal[k] * v.kh2_axes[k];
                    }
                    o.uv = {x.texcoord[0] / tw, x.texcoord[1] / th};
                    o.colour = {x.color[0] / 255.0f, x.color[1] / 255.0f, x.color[2] / 255.0f, x.color[3] / 255.0f};
                    return o;
                };
                const bool mirrored = v.kh2_axes[0] * v.kh2_axes[1] * v.kh2_axes[2] < 0;  // (its fronts turned)
                for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
                    pv.triangle(vertex(mesh.vertices[mesh.indices[i]]),
                                vertex(mesh.vertices[mesh.indices[mirrored ? i + 2 : i + 1]]),
                                vertex(mesh.vertices[mesh.indices[mirrored ? i + 1 : i + 2]]), image,
                                !mesh.double_sided, {1, 1, 1});
            }
        }
        if (v.show_floor || !v.has_kh2_model || !v.show_room) {
            draw_triangles(pv, v.map.grounds, {0.72f, 0.72f, 0.7f}, 1.0f);
            draw_triangles(pv, v.map.walls, {0.5f, 0.52f, 0.58f}, 0.55f);
        }
        if (v.show_walls) {  // Days's own floor where the move puts it, see-through over the map
            std::vector<std::array<std::array<float, 3>, 3>> g;
            for (const auto& t : v.room_grounds) {
                std::array<std::array<float, 3>, 3> m{};
                for (std::size_t c = 0; c < 3; ++c) {
                    const P3 q = v.move.apply_flat(t[c]);
                    m[c] = {static_cast<float>(q[0]), static_cast<float>(q[1]) + 0.03f, static_cast<float>(q[2])};
                }
                g.push_back(m);
            }
            draw_triangles(pv, g, {0.9f, 0.35f, 0.35f}, 0.3f);
        }
    } else {
        if (v.show_room)
            for (const auto& rm : v.models)
                draw_game_meshes(
                    pv, rm.game, rm.palette, game_looks(rm.game, {}, 0.0f),
                    [&rm](const std::string& texture, const std::string& palette) {
                        const Texture* t = texture_of(rm.game, texture, palette);
                        return t != nullptr ? PreviewImage{t->rgba.data(), t->width, t->height} : PreviewImage{};
                    },
                    [](std::array<float, 3>&, std::array<float, 3>&) {}, true);
        if (v.show_floor || v.models.empty() || !v.show_room) {
            std::vector<std::array<std::array<float, 3>, 3>> g;
            for (const auto& t : v.room_grounds)
                g.push_back(
                    {{{static_cast<float>(t[0][0]), static_cast<float>(t[0][1]) + 0.01f, static_cast<float>(t[0][2])},
                      {static_cast<float>(t[1][0]), static_cast<float>(t[1][1]) + 0.01f, static_cast<float>(t[1][2])},
                      {static_cast<float>(t[2][0]), static_cast<float>(t[2][1]) + 0.01f,
                       static_cast<float>(t[2][2])}}});
            draw_triangles(pv, g, {0.4f, 0.8f, 0.4f}, v.models.empty() ? 1.0f : 0.45f);
        }
    }
    v.bounds.assign(v.places.places.size(), {{1e30, 1e30, 1e30}, {-1e30, -1e30, -1e30}});
    for (std::size_t i = 0; i < v.places.places.size(); ++i) {
        const RoomPlace& p = v.places.places[i];
        if (!visible(p))
            continue;
        const bool chosen = v.chosen.count(i) != 0;
        v.bounds[i] = {{1e30, 1e30, 1e30}, {-1e30, -1e30, -1e30}};
        collecting = &v.bounds[i];
        // what the game draws there: its models (a spawner's enemies on their layout's spots), a character's place
        // as the studio's own figure; a place with nothing drawn (a task, a trigger, an arrival point) as its box
        bool drawn = false;
        int total = 0;
        for (const PlaceFigure& f : p.figures)
            total += std::max(1, f.count);
        const std::vector<P3> spots =
            p.what == "spawner" ? spawn_spots(p, total) : std::vector<P3>(static_cast<std::size_t>(total), p.at);
        std::size_t spot = 0;
        for (const PlaceFigure& f : p.figures) {
            for (int k = 0; k < std::max(1, f.count) && spot < spots.size(); ++k, ++spot) {
                // on the map, as the game lays them out: about the moved point, the layout's lengths grown
                // (kh2_placements.cpp: the step's point moved, its lengths scaled; the layout's axes the room's)
                P3 at = spots[spot];
                if (kh2_frame()) {
                    const P3 centre = shown(p);
                    const double grown = shown_scale(p);
                    for (std::size_t c = 0; c < 3; ++c)
                        at[c] = centre[c] + (spots[spot][c] - p.at[c]) * grown;
                }
                const double heading =
                    p.heading + (kh2_frame() ? v.move.turn_at(spots[spot][0], spots[spot][2]) * 180.0 / kPi : 0.0);
                if (const View::Model* m = model_for(app, f.model)) {
                    draw_figure(pv, *m, at, heading, f.scale * shown_scale(p));
                    drawn = true;
                } else if (f.character) {
                    draw_stand_in(pv, at, heading, f.name == "player" ? 1.4 : 1.1, kind_colour(p.what),
                                  chosen ? 0.95f : 0.75f);
                    drawn = true;
                }
            }
        }
        if (!drawn || chosen)
            draw_box(pv, box_corners(p), kind_colour(p.what), drawn ? 0.25f : (chosen ? 0.85f : 0.5f));
        collecting = nullptr;
    }
}

// --- the pointer ---

struct Ray {
    F3 eye{}, dir{};
};

Ray pointer_ray(ImVec2 at, int w, int h) {
    const auto eye_dir = orbit_eye_direction(v.yaw, v.pitch);
    Ray r;
    r.eye = {v.target[0] + eye_dir[0] * v.distance, v.target[1] + eye_dir[1] * v.distance,
             v.target[2] + eye_dir[2] * v.distance};
    const F3 forward{-eye_dir[0], -eye_dir[1], -eye_dir[2]};
    F3 right{-forward[2], 0.0f, forward[0]};  // forward x up
    const float rl = std::sqrt(right[0] * right[0] + right[2] * right[2]);
    for (auto& c : right)
        c /= rl > 0.0f ? rl : 1.0f;
    const F3 up{right[1] * forward[2] - right[2] * forward[1], right[2] * forward[0] - right[0] * forward[2],
                right[0] * forward[1] - right[1] * forward[0]};
    const float k = 1.0f / std::tan(35.0f * 0.5f * 0.0174532925f);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float aspect = static_cast<float>(w) / static_cast<float>(h);
    const float nx = ((mouse.x - at.x) / static_cast<float>(w)) * 2.0f - 1.0f;
    const float ny = 1.0f - ((mouse.y - at.y) / static_cast<float>(h)) * 2.0f;
    for (std::size_t c = 0; c < 3; ++c)
        r.dir[c] = forward[c] + right[c] * (nx * aspect / k) + up[c] * (ny / k);
    return r;
}

// Where the ray meets the level y
bool on_level(const Ray& r, double y, P3* out) {
    if (std::fabs(r.dir[1]) < 1e-6f)
        return false;
    const double t = (y - r.eye[1]) / r.dir[1];
    if (t <= 0)
        return false;
    *out = {r.eye[0] + r.dir[0] * t, y, r.eye[2] + r.dir[2] * t};
    return true;
}

// A moved place kept at its height over the ground of the frame shown
P3 kept_on_floor(const P3& from, P3 to) {
    double g0 = 0, g1 = 0;
    const GroundTriangles& g = shown_grounds();
    if (days::ground_below(g, from[0], from[2], from[1], &g0) &&
        days::ground_below(g, to[0], to[2], from[1] + 1.0, &g1))
        to[1] = g1 + (from[1] - g0);
    return to;
}

void put_shown(std::size_t i, const P3& d) {
    RoomPlace& p = v.places.places[i];
    const P3 back = from_shown(d);
    for (std::size_t k = 0; k < 3; ++k)
        p.at[k] = std::round(back[k] * 4096.0) / 4096.0;  // the game's 20.12
}

std::vector<std::size_t> chosen_list() {
    return {v.chosen.begin(), v.chosen.end()};
}

P3 chosen_middle() {
    P3 m{0, 0, 0};
    for (const std::size_t i : v.chosen) {
        const P3 s = shown(v.places.places[i]);
        for (std::size_t k = 0; k < 3; ++k)
            m[k] += s[k] / static_cast<double>(v.chosen.size());
    }
    return m;
}

void begin_drag(Drag d, const Ray& r) {
    v.drag = d;
    v.drag_mouse = ImGui::GetIO().MousePos;
    v.drag_from.clear();
    v.drag_heading.clear();
    for (const std::size_t i : v.chosen) {
        v.drag_from.push_back(shown(v.places.places[i]));
        v.drag_heading.push_back(shown_heading(v.places.places[i]));
    }
    on_level(r, chosen_middle()[1], &v.drag_floor);
}

// The pin's point shown (the map's in the KH2 frame, the room's in Days's), at the ground's height under it
P3 pin_shown(const Pin& p) {
    P3 at = kh2_frame() ? P3{p.map_x, 0, p.map_z} : P3{p.x, 0, p.z};
    double g = 0;
    if (days::ground_below(shown_grounds(), at[0], at[2], 1e6, &g))
        at[1] = g;
    return at;
}

void draw_view(App& app, ImVec2 size) {
    if (!v.preview)
        v.preview = std::make_unique<Preview>(app.device);
    Preview& pv = *v.preview;
    pv.collect();
    const int w = std::max(64, static_cast<int>(size.x)), h = std::max(64, static_cast<int>(size.y));
    const Mat vp = orbit_view_projection(v.target, v.yaw, v.pitch, v.distance, static_cast<float>(w) / h);
    pv.begin(w, h, vp, orbit_eye_direction(v.yaw, v.pitch));
    draw_scene(app, pv);
    SDL_GPUTexture* tex = pv.finish();
    const ImVec2 at = ImGui::GetCursorScreenPos();
    if (tex != nullptr)
        ImGui::Image(ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(tex))),
                     ImVec2(static_cast<float>(w), static_cast<float>(h)));
    else
        ImGui::Dummy(ImVec2(static_cast<float>(w), static_cast<float>(h)));
    ImGui::SetCursorScreenPos(at);
    ImGui::InvisibleButton("##places", ImVec2(static_cast<float>(w), static_cast<float>(h)),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
                               ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered() || ImGui::IsItemActive();
    ImGuiIO& io = ImGui::GetIO();
    if (hovered && io.MouseWheel != 0.0f)
        v.distance = std::clamp(v.distance * std::pow(0.88f, io.MouseWheel), 1.0f, 600.0f);
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
        v.yaw -= io.MouseDelta.x * 0.4f;
        v.pitch = std::clamp(v.pitch + io.MouseDelta.y * 0.4f, -89.0f, 89.0f);
    }
    orbit_move(v.target, v.yaw, v.pitch, v.distance, static_cast<float>(h), hovered && !io.WantTextInput);

    ImDrawList* list = ImGui::GetWindowDrawList();
    list->PushClipRect(at, ImVec2(at.x + static_cast<float>(w), at.y + static_cast<float>(h)), true);
    const auto project = [&](const P3& p, ImVec2* out) {
        float x, y;
        if (!pv.project({static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])}, &x, &y))
            return false;
        *out = ImVec2(at.x + x, at.y + y);
        return true;
    };
    const ImVec2 mouse = io.MousePos;
    const float dpi = ImGui::GetStyle().FontScaleDpi;
    const Ray ray = pointer_ray(at, w, h);

    // the places' names and facings; the nearest to the pointer
    int near = -1;
    float best = 12.0f * dpi;
    for (std::size_t i = 0; i < v.places.places.size(); ++i) {
        const RoomPlace& p = v.places.places[i];
        if (!visible(p))
            continue;
        ImVec2 c;
        if (!project(shown(p), &c))
            continue;
        const bool chosen = v.chosen.count(i) != 0;
        const float d = std::hypot(c.x - mouse.x, c.y - mouse.y);
        if (d < best) {
            best = d;
            near = static_cast<int>(i);
        }
        const ImU32 col = colour32(kind_colour(p.what));
        list->AddCircleFilled(c, (chosen ? 4.5f : 3.0f) * dpi, col);
        if (chosen)
            list->AddCircle(c, 7.0f * dpi, IM_COL32_WHITE, 0, 2.0f);
        if (p.turns) {
            const auto f = facing_way(shown_heading(p));
            const P3 s = shown(p);
            ImVec2 tip;
            if (project({s[0] + f[0] * 0.8, s[1] + 0.05, s[2] + f[1] * 0.8}, &tip))
                list->AddLine(c, tip, col, 2.0f);
        }
        if (v.show_labels && (chosen || v.chosen.size() < 2 || static_cast<int>(i) == near)) {
            // what it is: its model's name (a chest's tt_box_b, the dark corridor's) or the enemies', then whose
            std::string named;
            for (const PlaceFigure& f : p.figures) {
                const auto m = v.models_by_files.find(f.model);
                const std::string name = f.character                                    ? f.name
                                         : m != v.models_by_files.end() && m->second.ok ? m->second.name
                                                                                        : "";
                if (!name.empty() && named.find(name) == std::string::npos)
                    named += (named.empty() ? "" : ", ") + name + (f.count > 1 ? " x" + std::to_string(f.count) : "");
            }
            const std::string text = named.empty() ? p.label : named + " -- " + p.label;
            list->AddText(ImVec2(c.x + 6 * dpi, c.y - 14 * dpi), chosen ? IM_COL32_WHITE : IM_COL32(235, 235, 235, 200),
                          text.c_str());
        }
        if (p.room_guessed)
            list->AddText(ImVec2(c.x - 4 * dpi, c.y + 4 * dpi), IM_COL32(255, 200, 60, 255), "?");
    }
    // the radii, squares, lines and boxes: the chosen's (every place's when asked), through the move on the map; the
    // chosen one's handles
    int near_handle = -1;
    Shape handle_shape;
    for (std::size_t i = 0; i < v.places.places.size(); ++i) {
        const RoomPlace& p = v.places.places[i];
        const bool chosen = v.chosen.count(i) != 0;
        if (!visible(p) || (!chosen && !v.shapes_for_all))
            continue;
        const P3 place_shown = shown(p);
        const auto on_screen = [&](const P3& q, ImVec2* out) {
            P3 d = q;
            if (kh2_frame()) {
                const P3 f = v.move.apply_flat(q);
                d = {f[0], place_shown[1] + (q[1] - p.at[1]), f[2]};
            }
            return project(d, out);
        };
        for (const Shape& sh : place_shapes(p)) {
            const std::size_t n = sh.points.size();
            for (std::size_t k = 0; k + (sh.closed ? 0 : 1) < n; ++k) {
                ImVec2 a, b;
                if (on_screen(sh.points[k], &a) && on_screen(sh.points[(k + 1) % n], &b))
                    list->AddLine(a, b, sh.colour, chosen ? 2.0f : 1.2f);
            }
            ImVec2 hp;
            if (chosen && v.chosen.size() == 1 && !sh.length.empty() && on_screen(sh.handle, &hp)) {
                const bool over = std::hypot(hp.x - mouse.x, hp.y - mouse.y) < 7 * dpi;
                list->AddRectFilled(ImVec2(hp.x - 4 * dpi, hp.y - 4 * dpi), ImVec2(hp.x + 4 * dpi, hp.y + 4 * dpi),
                                    over ? IM_COL32_WHITE : sh.colour);
                if (over) {
                    near_handle = static_cast<int>(i);
                    handle_shape = sh;
                    ImGui::SetTooltip("%s: %.3f", sh.length.c_str(),
                                      p.length(sh.length) != nullptr ? p.length(sh.length)->value : 0.0);
                }
            }
        }
    }
    // the pins
    int near_pin = -1;
    if (v.has_kh2 && v.show_pins) {
        for (std::size_t i = 0; i < v.pins.size(); ++i) {
            ImVec2 c;
            if (!project(pin_shown(v.pins[i]), &c))
                continue;
            const bool on = static_cast<int>(i) == v.pin;
            list->AddTriangleFilled(ImVec2(c.x, c.y), ImVec2(c.x - 6 * dpi, c.y - 14 * dpi),
                                    ImVec2(c.x + 6 * dpi, c.y - 14 * dpi),
                                    on ? IM_COL32(255, 255, 255, 255) : IM_COL32(60, 220, 90, 255));
            if (std::hypot(c.x - mouse.x, c.y + 8 * dpi - mouse.y) < 9 * dpi)
                near_pin = static_cast<int>(i);
        }
        // Days's walls through the move, over the map: where the room's walls land
        if (kh2_frame() && v.show_walls)
            for (const RoomFace& f : v.places.collision.faces[kWall]) {
                if (f.corners < 2)
                    continue;
                const P3 a = v.move.apply_flat({f.v[0][0] / 4096.0, f.v[0][1] / 4096.0, f.v[0][2] / 4096.0});
                const P3 b = v.move.apply_flat({f.v[1][0] / 4096.0, f.v[1][1] / 4096.0, f.v[1][2] / 4096.0});
                ImVec2 pa, pb;
                if (project(a, &pa) && project(b, &pb))
                    list->AddLine(pa, pb, IM_COL32(220, 40, 40, 255), 2.0f);
            }
    }

    // the gizmo: arrows along x, y, z, a square across the floor, a ring to turn
    Drag hot = Drag::none;
    const P3 middle = chosen_middle();
    const double length = v.distance * 0.1;
    ImVec2 c0;
    const bool gizmo = !v.chosen.empty() && project(middle, &c0);
    std::array<ImVec2, 3> tips{};
    bool turns = false;
    for (const std::size_t i : v.chosen)
        turns = turns || v.places.places[i].turns;
    if (gizmo) {
        const ImU32 axes[3] = {IM_COL32(235, 70, 70, 255), IM_COL32(80, 220, 80, 255), IM_COL32(80, 130, 255, 255)};
        for (int k = 0; k < 3; ++k) {
            P3 e = middle;
            e[static_cast<std::size_t>(k)] += length;
            if (!project(e, &tips[static_cast<std::size_t>(k)]))
                continue;
            const ImVec2 t = tips[static_cast<std::size_t>(k)];
            const float dx = t.x - c0.x, dy = t.y - c0.y, l2 = dx * dx + dy * dy;
            const float along = l2 > 0 ? ((mouse.x - c0.x) * dx + (mouse.y - c0.y) * dy) / l2 : -1;
            const float off = l2 > 0 ? std::fabs((mouse.x - c0.x) * dy - (mouse.y - c0.y) * dx) / std::sqrt(l2) : 1e9f;
            const bool over = along > 0.15f && along < 1.1f && off < 6 * dpi;
            if (over && hot == Drag::none)
                hot = static_cast<Drag>(static_cast<int>(Drag::axis_x) + k);
            list->AddLine(c0, t,
                          over || v.drag == static_cast<Drag>(static_cast<int>(Drag::axis_x) + k) ? IM_COL32_WHITE
                                                                                                  : axes[k],
                          3.0f);
            list->AddCircleFilled(t, 5 * dpi, axes[k]);
        }
        const float sq = 7 * dpi;
        const bool over_square = std::fabs(mouse.x - c0.x) < sq && std::fabs(mouse.y - c0.y) < sq;
        if (over_square)
            hot = Drag::plane;
        list->AddRect(ImVec2(c0.x - sq, c0.y - sq), ImVec2(c0.x + sq, c0.y + sq),
                      over_square || v.drag == Drag::plane ? IM_COL32_WHITE : IM_COL32(240, 220, 90, 255), 0, 0, 2.0f);
        if (turns) {
            ImVec2 last{};
            bool has_last = false, over_ring = false;
            for (int k = 0; k <= 48; ++k) {
                const double a = k * 2 * kPi / 48;
                ImVec2 here;
                const bool seen = project(
                    {middle[0] + std::sin(a) * length * 0.8, middle[1], middle[2] + std::cos(a) * length * 0.8}, &here);
                if (seen && has_last) {
                    list->AddLine(last, here, v.drag == Drag::ring ? IM_COL32_WHITE : IM_COL32(230, 160, 255, 255),
                                  2.0f);
                    const float dx = here.x - last.x, dy = here.y - last.y, l2 = dx * dx + dy * dy;
                    const float t =
                        l2 > 0 ? std::clamp(((mouse.x - last.x) * dx + (mouse.y - last.y) * dy) / l2, 0.0f, 1.0f) : 0;
                    over_ring = over_ring || std::hypot(last.x + dx * t - mouse.x, last.y + dy * t - mouse.y) < 5 * dpi;
                }
                last = here;
                has_last = seen;
            }
            if (over_ring && hot == Drag::none)
                hot = Drag::ring;
        }
    }

    // the mouse
    const bool clicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    // the places whose drawing the pointer's ray meets (their models' and boxes' bounds), nearest first; a click on
    // the same spot again takes the next of them, as Blender does; none: the place whose point is nearest
    int picked = near;
    if (clicked) {
        std::vector<std::pair<double, std::size_t>> hits;
        for (std::size_t i = 0; i < v.places.places.size() && i < v.bounds.size(); ++i) {
            const auto& b = v.bounds[i];
            if (!visible(v.places.places[i]) || b.first[0] > b.second[0])
                continue;
            double t0 = 0, t1 = 1e30;
            bool meets = true;
            for (std::size_t k = 0; k < 3 && meets; ++k) {
                const double o = ray.eye[k], d = ray.dir[k], lo = b.first[k] - 0.05, hi = b.second[k] + 0.05;
                if (std::fabs(d) < 1e-9) {
                    meets = o >= lo && o <= hi;
                    continue;
                }
                double ta = (lo - o) / d, tb = (hi - o) / d;
                if (ta > tb)
                    std::swap(ta, tb);
                t0 = std::max(t0, ta);
                t1 = std::min(t1, tb);
            }
            if (meets && t0 <= t1)
                hits.emplace_back(t0, i);
        }
        std::sort(hits.begin(), hits.end());
        if (!hits.empty()) {
            picked = static_cast<int>(hits.front().second);
            const bool again = std::hypot(mouse.x - v.last_click.x, mouse.y - v.last_click.y) < 4 * dpi;
            if (again && v.chosen.size() == 1 && !io.KeyCtrl)
                for (std::size_t k = 0; k < hits.size(); ++k)
                    if (hits[k].second == *v.chosen.begin()) {
                        picked = static_cast<int>(hits[(k + 1) % hits.size()].second);
                        break;
                    }
        }
        v.last_click = mouse;
    }
    if (clicked) {
        if (near_handle >= 0) {
            // a length's handle: dragged across the floor, the length its distance from the shape's middle
            v.drag = Drag::length;
            v.handle_place = near_handle;
            v.handle_length = handle_shape.length;
            v.handle_diameter = handle_shape.diameter;
            v.handle_centre = handle_shape.centre;
        } else if (hot != Drag::none) {
            begin_drag(hot, ray);
        } else if (near_pin >= 0 && (picked < 0 || io.KeyAlt)) {
            v.pin = near_pin;
            v.drag = Drag::pin;
            v.drag_pin = v.pins[static_cast<std::size_t>(near_pin)];
            on_level(ray, pin_shown(v.drag_pin)[1], &v.drag_floor);
        } else if (io.KeyShift) {
            v.drag = Drag::box;
            v.drag_mouse = mouse;
        } else if (picked >= 0) {
            const std::size_t i = static_cast<std::size_t>(picked);
            if (io.KeyCtrl) {
                if (!v.chosen.erase(i))
                    v.chosen.insert(i);
            } else {
                if (v.chosen.count(i) == 0) {
                    v.chosen.clear();
                    v.chosen.insert(i);
                }
                begin_drag(Drag::plane, ray);  // a place dragged by itself moves across the floor
            }
        } else if (!io.KeyCtrl) {
            v.chosen.clear();
            v.pin = -1;
        }
    }
    if (v.drag != Drag::none && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        const ImVec2 moved(mouse.x - v.drag_mouse.x, mouse.y - v.drag_mouse.y);
        const std::vector<std::size_t> list_chosen = chosen_list();
        if (v.drag == Drag::axis_x || v.drag == Drag::axis_y || v.drag == Drag::axis_z) {
            const int k = static_cast<int>(v.drag) - static_cast<int>(Drag::axis_x);
            const ImVec2 t = tips[static_cast<std::size_t>(k)];
            const float dx = t.x - c0.x, dy = t.y - c0.y, l2 = dx * dx + dy * dy;
            if (l2 > 1 && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 1.0f)) {
                const double by = (moved.x * dx + moved.y * dy) / l2 * length;
                for (std::size_t n = 0; n < list_chosen.size(); ++n) {
                    P3 to = v.drag_from[n];
                    to[static_cast<std::size_t>(k)] += by;
                    if (k != 1 && v.keep_floor)
                        to = kept_on_floor(v.drag_from[n], to);
                    put_shown(list_chosen[n], to);
                }
            }
        } else if (v.drag == Drag::plane) {
            P3 now;
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 2.0f) && on_level(ray, v.drag_floor[1], &now))
                for (std::size_t n = 0; n < list_chosen.size(); ++n) {
                    P3 to = v.drag_from[n];
                    to[0] += now[0] - v.drag_floor[0];
                    to[2] += now[2] - v.drag_floor[2];
                    if (v.keep_floor)
                        to = kept_on_floor(v.drag_from[n], to);
                    put_shown(list_chosen[n], to);
                }
        } else if (v.drag == Drag::ring) {
            P3 now;
            if (on_level(ray, middle[1], &now)) {
                const double a0 = std::atan2(-(v.drag_floor[0] - middle[0]), -(v.drag_floor[2] - middle[2]));
                const double a1 = std::atan2(-(now[0] - middle[0]), -(now[2] - middle[2]));
                double by = (a1 - a0) * 180.0 / kPi;
                if (io.KeyShift)
                    by = std::round(by / 15.0) * 15.0;
                for (std::size_t n = 0; n < list_chosen.size(); ++n) {
                    RoomPlace& p = v.places.places[list_chosen[n]];
                    if (!p.turns)
                        continue;
                    p.heading = std::round(heading_from_shown(p.at, v.drag_heading[n] + by));
                }
                ImGui::SetTooltip("%+.0f", by);
            }
        } else if (v.drag == Drag::pin && v.pin >= 0 && v.pin < static_cast<int>(v.pins.size())) {
            P3 now;
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 2.0f) && on_level(ray, v.drag_floor[1], &now)) {
                Pin& p = v.pins[static_cast<std::size_t>(v.pin)];
                const double dx = now[0] - v.drag_floor[0], dz = now[2] - v.drag_floor[2];
                if (kh2_frame()) {
                    p.map_x = v.drag_pin.map_x + dx;
                    p.map_z = v.drag_pin.map_z + dz;
                } else {
                    p.x = v.drag_pin.x + dx;
                    p.z = v.drag_pin.z + dz;
                }
                v.pins_changed = true;
                rebuild_move();
            }
        } else if (v.drag == Drag::length && v.handle_place >= 0 &&
                   v.handle_place < static_cast<int>(v.places.places.size())) {
            RoomPlace& p = v.places.places[static_cast<std::size_t>(v.handle_place)];
            const P3 centre_shown = kh2_frame() ? v.move.apply_flat(v.handle_centre) : v.handle_centre;
            P3 now;
            if (on_level(ray, shown(p)[1], &now)) {
                const P3 room = kh2_frame() ? v.move.unapply({now[0], centre_shown[1], now[2]}) : now;
                double d = std::hypot(room[0] - v.handle_centre[0], room[2] - v.handle_centre[2]);
                if (v.handle_diameter)
                    d *= 2;
                for (PlaceLength& l : p.lengths)
                    if (l.name == v.handle_length && !l.whole)
                        l.value = std::round(d * 4096.0) / 4096.0;
                ImGui::SetTooltip("%s: %.3f", v.handle_length.c_str(), d);
            }
        } else if (v.drag == Drag::box) {
            list->AddRect(v.drag_mouse, mouse, IM_COL32(255, 255, 255, 200), 0, 0, 1.5f);
            list->AddRectFilled(v.drag_mouse, mouse, IM_COL32(255, 255, 255, 30));
        }
    }
    if (v.drag != Drag::none && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        if (v.drag == Drag::box) {
            const float x0 = std::min(v.drag_mouse.x, mouse.x), x1 = std::max(v.drag_mouse.x, mouse.x);
            const float y0 = std::min(v.drag_mouse.y, mouse.y), y1 = std::max(v.drag_mouse.y, mouse.y);
            if (!io.KeyCtrl)
                v.chosen.clear();
            for (std::size_t i = 0; i < v.places.places.size(); ++i) {
                ImVec2 c;
                if (visible(v.places.places[i]) && project(shown(v.places.places[i]), &c) && c.x >= x0 && c.x <= x1 &&
                    c.y >= y0 && c.y <= y1)
                    v.chosen.insert(i);
            }
        }
        if (v.drag == Drag::pin)
            v.measured = measure_pins(v.places.collision, v.map, v.settings.fit, v.pins);
        v.drag = Drag::none;
    }
    if (hovered && v.drag == Drag::none && hot != Drag::none)
        ImGui::SetTooltip("%s", tr(app.language, S::rp_gizmo_help));
    list->PopClipRect();
}

// --- the panel ---

std::string number(double x, int digits = 2) {
    char b[32];
    std::snprintf(b, sizeof(b), "%.*f", digits, x);
    return b;
}

void draw_chosen(App& app) {
    const Language lang = app.language;
    if (v.chosen.empty()) {
        ImGui::TextWrapped("%s", tr(lang, S::rp_none_chosen));
        return;
    }
    if (v.chosen.size() == 1) {
        RoomPlace& p = v.places.places[*v.chosen.begin()];
        ImGui::TextWrapped("%s", p.label.c_str());
        if (p.room_guessed)
            ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "%s", tr(lang, S::rp_room_guessed));
        P3 s = shown(p);
        float f[3] = {static_cast<float>(s[0]), static_cast<float>(s[1]), static_cast<float>(s[2])};
        if (ImGui::InputFloat3(tr(lang, S::rp_position), f, "%.3f"))
            put_shown(*v.chosen.begin(), {f[0], f[1], f[2]});
        if (p.turns) {
            float hd = static_cast<float>(shown_heading(p));
            if (ImGui::InputFloat(tr(lang, S::rp_heading), &hd, 15.0f, 45.0f, "%.0f"))
                p.heading = std::round(heading_from_shown(p.at, hd));
        }
        // its radii, sizes and layout (the room's units; the handles on the view set them too)
        if (!p.lengths.empty())
            ImGui::SeparatorText(tr(lang, S::rp_sizes));
        static const S layouts[] = {S::rp_layout_point,   S::rp_layout_square, S::rp_layout_line_x,
                                    S::rp_layout_line_up, S::rp_layout_line_z, S::rp_layout_circle};
        for (std::size_t k = 0; k < p.lengths.size(); ++k) {
            PlaceLength& l = p.lengths[k];
            ImGui::PushID(static_cast<int>(k));
            if (l.name == "layout") {
                int mode = static_cast<int>(std::lround(l.value));
                const char* shown_name = mode >= 0 && mode < 6 ? tr(lang, layouts[mode]) : "?";
                if (ImGui::BeginCombo(l.name.c_str(), shown_name)) {
                    for (int m = 0; m < 6; ++m)
                        if (ImGui::Selectable(tr(lang, layouts[m]), m == mode))
                            l.value = m;
                    ImGui::EndCombo();
                }
            } else if (l.whole) {
                ImGui::TextDisabled("%s: %.0f", l.name.c_str(), l.value);
            } else if (ImGui::InputDouble(l.name.c_str(), &l.value, 0.25, 1.0, "%.3f")) {
                l.value = std::round(l.value * 4096.0) / 4096.0;
            }
            ImGui::PopID();
        }
        if (kh2_frame())
            ImGui::TextDisabled(
                "%s",
                fmt(lang, S::rp_room_frame, {number(p.at[0], 3), number(p.at[1], 3), number(p.at[2], 3)}).c_str());
        return;
    }
    ImGui::TextUnformatted(
        fmt(lang, S::rp_places_count, {std::to_string(v.places.places.size()), std::to_string(v.chosen.size())})
            .c_str());
    // the chosen spread out or drawn together in the frame shown, their sizes left
    ImGui::SetNextItemWidth(140 * ImGui::GetStyle().FontScaleDpi);
    ImGui::SliderFloat(tr(lang, S::rp_spread), &v.spread, 0.25f, 2.0f, "x %.2f");
    ImGui::SameLine();
    ImGui::Checkbox(tr(lang, S::rp_spread_heights), &v.spread_heights);
    ImGui::SameLine();
    if (ImGui::Button(tr(lang, S::rp_apply))) {
        const std::vector<std::size_t> list = chosen_list();
        std::vector<RoomPlace> tmp(list.size());
        for (std::size_t n = 0; n < list.size(); ++n)
            tmp[n].at = shown(v.places.places[list[n]]);
        std::vector<std::size_t> all(list.size());
        for (std::size_t n = 0; n < all.size(); ++n)
            all[n] = n;
        const std::vector<RoomPlace> before = tmp;
        spread_places(tmp, all, v.spread, v.spread_heights);
        for (std::size_t n = 0; n < list.size(); ++n)
            put_shown(list[n], v.keep_floor && !v.spread_heights ? kept_on_floor(before[n].at, tmp[n].at) : tmp[n].at);
        v.spread = 1.0f;
    }
}

void draw_pins(App& app) {
    const Language lang = app.language;
    if (!v.has_kh2) {
        ImGui::TextWrapped("%s", v.kh2_note.c_str());
        return;
    }
    if (v.settings.drawn_only) {  // the room's own collision and places kept: nothing to bend
        ImGui::TextWrapped("%s", tr(lang, S::rp_pins_drawn_only));
        return;
    }
    ImGui::TextWrapped("%s", fmt(lang, S::rp_pins_measure,
                                 {number(v.measured.after_median, 3), number(v.measured.before_median, 3),
                                  number(v.measured.within_quarter * 100, 0), number(v.measured.worst_stretch, 2)})
                                 .c_str());
    ImGui::TextWrapped("%s", tr(lang, S::rp_pin_edit));
    if (ImGui::Button(tr(lang, S::rp_pin_add))) {
        // at the view's centre, the room's point taken from the map's or the other way
        Pin p;
        const P3 c{v.target[0], v.target[1], v.target[2]};
        if (kh2_frame()) {
            const P3 room = v.move.unapply(c);
            p = {room[0], room[2], c[0], c[2]};
        } else {
            const auto q = v.move.plan(c[0], c[2]);
            p = {c[0], c[2], q[0], q[1]};
        }
        v.pins.push_back(p);
        v.pin = static_cast<int>(v.pins.size()) - 1;
        v.pins_changed = true;
        rebuild_move();
    }
    if (v.pin >= 0 && v.pin < static_cast<int>(v.pins.size())) {
        ImGui::SameLine();
        if (ImGui::Button(tr(lang, S::rp_pin_remove))) {
            v.pins.erase(v.pins.begin() + v.pin);
            v.pin = -1;
            v.pins_changed = true;
            rebuild_move();
            v.measured = measure_pins(v.places.collision, v.map, v.settings.fit, v.pins);
        }
    }
    const bool busy = v.finding.valid();
    if (busy) {
        ImGui::TextUnformatted(tr(lang, S::rp_pins_finding));
        ImGui::SameLine();
        if (ImGui::SmallButton(tr(lang, S::rp_stop)))
            v.cancel = true;
        if (v.finding.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            const PinFound found = v.finding.get();
            v.pins = found.pins;
            v.measured = found;
            v.pin_log = found.log;
            v.pins_changed = true;
            rebuild_move();
        }
    } else {
        ImGui::SameLine();
        if (ImGui::Button(tr(lang, S::rp_pins_find))) {
            v.cancel = false;
            const RoomCollision room = v.places.collision;
            const Kh2MapGeometry map = v.map;
            const Similarity fit = v.settings.fit;
            const std::vector<Pin> start = v.pins;
            v.finding = std::async(std::launch::async,
                                   [room, map, fit, start] { return find_pins(room, map, fit, start, {}, &v.cancel); });
        }
    }
    ImGui::BeginDisabled(!v.pins_changed || busy);
    if (ImGui::Button(tr(lang, S::rp_pins_save))) {
        std::string why;
        if (write_kh2_room_pins(v.settings, v.pins, &why)) {
            v.message = fmt(lang, S::rp_pins_saved, {u8(v.settings.file)});
            v.pins_changed = false;
            Kh2RoomSettings again;
            if (find_room_kh2_settings(app, &again, &why))
                v.settings = again;
        } else {
            v.message = why;
        }
    }
    ImGui::EndDisabled();
    for (const std::string& line : v.pin_log)
        ImGui::TextDisabled("%s", line.c_str());
}

// --- the Map fit: the KH2 map put in Days's room by a frame of its own (MapFrame), both drawn over each other ---

enum FitView { fit_3d, fit_top, fit_bottom, fit_front, fit_back, fit_left, fit_right, fit_plan };

F3 fit_put(const F3& p) {
    const P3 q = v.fit.apply({p[0], p[1], p[2]});
    return {static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2])};
}

// A direction (a normal) turned and scaled by the frame's axes, made unit again
F3 fit_turned(const F3& n) {
    const auto m = v.fit.matrix();
    F3 o{};
    for (std::size_t i = 0; i < 3; ++i)
        o[i] = static_cast<float>(m[4 * i] * n[0] + m[4 * i + 1] * n[1] + m[4 * i + 2] * n[2]);
    const float l = std::sqrt(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]);
    if (l > 0.0f)
        for (auto& c : o)
            c /= l;
    return o;
}

bool same_frame(const days::MapFrame& a, const days::MapFrame& b) {
    return a.scale == b.scale && a.turn == b.turn && a.shift == b.shift;
}

std::vector<std::array<std::array<float, 3>, 3>> fit_faces(const std::vector<std::array<std::array<float, 3>, 3>>& t) {
    std::vector<std::array<std::array<float, 3>, 3>> out;
    out.reserve(t.size());
    for (const auto& tri : t)
        out.push_back({fit_put(tri[0]), fit_put(tri[1]), fit_put(tri[2])});
    return out;
}

// Days's own walls (its collision's second list) as triangles, and whether each names a gate
std::vector<std::pair<std::array<std::array<float, 3>, 3>, bool>> days_walls() {
    std::vector<std::pair<std::array<std::array<float, 3>, 3>, bool>> out;
    const days::RoomCollision& c = v.places.collision;
    for (int l = 0; l < 3; ++l)
        for (const days::RoomFace& f : c.faces[static_cast<std::size_t>(l)]) {
            bool gate = false;
            for (std::size_t q = 0; q < 4; ++q)
                gate = gate || (days::slot_names(l, q) && f.slots[q] < c.named.size() &&
                                c.named[f.slots[q]].text().rfind("gate", 0) == 0);
            if (l != 1 && !gate)
                continue;
            const auto at = [&](std::size_t j) {
                return F3{f.v[j][0] / 4096.0f, f.v[j][1] / 4096.0f, f.v[j][2] / 4096.0f};
            };
            for (std::size_t k = 2; k < f.corners && k < f.v.size(); ++k)
                out.push_back({{at(0), at(k - 1), at(k)}, gate});
        }
    return out;
}

// The map's floor against Days's under the frame: over the middle of each of Days's grounds, the map's ground nearest
// its height (moved by the frame), how far above (+) or below it lies
void measure_fit() {
    GroundTriangles mg;
    for (const auto& t : v.map.grounds) {
        std::array<std::array<double, 3>, 3> d{};
        for (std::size_t c = 0; c < 3; ++c)
            d[c] = v.fit.apply({t[c][0], t[c][1], t[c][2]});
        mg.push_back(d);
    }
    std::vector<double> off, far;
    for (const auto& t : v.room_grounds) {
        const P3 m{(t[0][0] + t[1][0] + t[2][0]) / 3, (t[0][1] + t[1][1] + t[2][1]) / 3,
                   (t[0][2] + t[1][2] + t[2][2]) / 3};
        double g = 0;
        if (days::ground_nearest(mg, m[0], m[2], m[1], &g) && std::fabs(g - m[1]) < 4.0) {
            off.push_back(g - m[1]);
            far.push_back(std::fabs(g - m[1]));
        }
    }
    v.fit_measured = v.fit;
    v.fit_has_measure = !off.empty();
    if (off.empty())
        return;
    std::sort(off.begin(), off.end());
    std::sort(far.begin(), far.end());
    v.fit_median = off[off.size() / 2];
    v.fit_p90 = far[far.size() * 9 / 10];
}

// The view's camera: the orbit's in 3D, else looking straight along an axis (`dir`: from what is looked at toward the
// eye) with `up` up the picture
void fit_axes(F3* dir, F3* up) {
    switch (v.fit_view) {
    case fit_bottom: *dir = {0, -1, 0}, *up = {0, 0, -1}; break;
    case fit_front: *dir = {0, 0, 1}, *up = {0, 1, 0}; break;
    case fit_back: *dir = {0, 0, -1}, *up = {0, 1, 0}; break;
    case fit_left: *dir = {-1, 0, 0}, *up = {0, 1, 0}; break;
    case fit_right: *dir = {1, 0, 0}, *up = {0, 1, 0}; break;
    default: *dir = {0, 1, 0}, *up = {0, 0, -1}; break;  // the top, and the plan: north (-z) up
    }
}

F3 cross3(const F3& a, const F3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
F3 unit3(F3 a) {
    const float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    if (l > 0.0f)
        for (auto& c : a)
            c /= l;
    return a;
}
float dot3(const F3& a, const F3& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Mat fit_view_projection(int w, int h) {
    const float aspect = static_cast<float>(w) / static_cast<float>(h);
    if (v.fit_view == fit_3d)
        return orbit_view_projection(v.fit_target, v.fit_yaw, v.fit_pitch, v.fit_distance, aspect);
    F3 dir, up;
    fit_axes(&dir, &up);
    // orthographic: as wide as the distance, deep enough for any room
    const float depth = v.fit_distance * 20.0f + 400.0f;
    const F3 eye{v.fit_target[0] + dir[0] * depth * 0.5f, v.fit_target[1] + dir[1] * depth * 0.5f,
                 v.fit_target[2] + dir[2] * depth * 0.5f};
    const F3 f = unit3({-dir[0], -dir[1], -dir[2]});
    const F3 s = unit3(cross3(f, up));
    const F3 u = cross3(s, f);
    const Mat view{s[0], u[0], -f[0], 0, s[1],          u[1],          -f[1],        0,
                   s[2], u[2], -f[2], 0, -dot3(s, eye), -dot3(u, eye), dot3(f, eye), 1};
    const float hh = v.fit_distance * 0.5f, hw = hh * aspect, n = 0.01f, fz = depth;
    const Mat proj{1 / hw, 0, 0, 0, 0, 1 / hh, 0, 0, 0, 0, -2 / (fz - n), 0, 0, 0, -(fz + n) / (fz - n), 1};
    return mat_mul(proj, view);
}

void draw_fit_scene(Preview& pv) {
    if (v.fit_days)
        for (const auto& rm : v.models)
            draw_game_meshes(
                pv, rm.game, rm.palette, game_looks(rm.game, {}, 0.0f),
                [&rm](const std::string& texture, const std::string& palette) {
                    const Texture* t = texture_of(rm.game, texture, palette);
                    return t != nullptr ? PreviewImage{t->rgba.data(), t->width, t->height} : PreviewImage{};
                },
                [](std::array<float, 3>&, std::array<float, 3>&) {}, true);
    // the map's model (its pieces among its meshes, placed as the map places them) by the frame, see-through
    const bool blended = v.fit_alpha < 0.999f;
    if (v.has_kh2_model && (v.fit_kh2 || v.fit_pieces)) {
        for (const auto& mesh : v.kh2_model.model.meshes) {
            if (mesh.sky)
                continue;
            const bool piece = mesh.name.rfind("bob", 0) == 0 || mesh.material_name.rfind("bob_", 0) == 0;
            if (piece ? !v.fit_pieces : !v.fit_kh2)
                continue;
            const assets::DecodedTexture* t = nullptr;
            for (const auto& [name, decoded] : v.kh2_model.textures)
                if (name == mesh.texture_name && !decoded.rgba.empty())
                    t = &decoded;
            PreviewImage image;
            if (t != nullptr)
                image = {t->rgba.data(), t->width, t->height};
            const float tw = t != nullptr ? static_cast<float>(t->width) : 1.0f;
            const float th = t != nullptr ? static_cast<float>(t->height) : 1.0f;
            auto vertex = [&](const assets::NeutralVertex& x) {
                PreviewVertex o;
                F3 p{}, n{};
                for (std::size_t k = 0; k < 3; ++k) {
                    p[k] = x.position[k] * v.kh2_unit * v.kh2_axes[k];
                    n[k] = x.normal[k] * v.kh2_axes[k];
                }
                o.position = fit_put(p);
                o.normal = fit_turned(n);
                o.uv = {x.texcoord[0] / tw, x.texcoord[1] / th};
                o.colour = {x.color[0] / 255.0f, x.color[1] / 255.0f, x.color[2] / 255.0f,
                            x.color[3] / 255.0f * v.fit_alpha};
                return o;
            };
            const bool mirrored = v.kh2_axes[0] * v.kh2_axes[1] * v.kh2_axes[2] < 0;
            for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
                pv.triangle(vertex(mesh.vertices[mesh.indices[i]]),
                            vertex(mesh.vertices[mesh.indices[mirrored ? i + 2 : i + 1]]),
                            vertex(mesh.vertices[mesh.indices[mirrored ? i + 1 : i + 2]]), image, !mesh.double_sided,
                            {1, 1, 1}, blended ? PreviewAlpha{PreviewAlpha::Mode::blend} : PreviewAlpha{});
        }
    } else if (v.fit_kh2) {  // (no model made yet: its floors and walls)
        draw_triangles(pv, fit_faces(v.map.grounds), {0.72f, 0.72f, 0.7f}, v.fit_alpha);
        draw_triangles(pv, fit_faces(v.map.walls), {0.5f, 0.52f, 0.58f}, v.fit_alpha * 0.6f);
    }
    if (v.fit_kh2_collision) {
        draw_triangles(pv, fit_faces(v.map.grounds), {0.3f, 0.55f, 1.0f}, 0.35f);
        draw_triangles(pv, fit_faces(v.map.walls), {0.2f, 0.35f, 0.9f}, 0.35f);
    }
    if (v.fit_days_collision) {
        std::vector<std::array<std::array<float, 3>, 3>> g, w;
        for (const auto& t : v.room_grounds)
            g.push_back(
                {{{static_cast<float>(t[0][0]), static_cast<float>(t[0][1]) + 0.01f, static_cast<float>(t[0][2])},
                  {static_cast<float>(t[1][0]), static_cast<float>(t[1][1]) + 0.01f, static_cast<float>(t[1][2])},
                  {static_cast<float>(t[2][0]), static_cast<float>(t[2][1]) + 0.01f, static_cast<float>(t[2][2])}}});
        for (const auto& [t, gate] : days_walls())
            w.push_back(t);
        draw_triangles(pv, g, {0.4f, 0.85f, 0.4f}, 0.35f);
        draw_triangles(pv, w, {1.0f, 0.35f, 0.35f}, 0.35f);
    }
    if (v.fit_effects)
        for (const auto& e : v.map.effects) {
            const F3 c = fit_put(e);
            draw_box(pv, turned_box({c[0], c[1], c[2]}, {0, 0, 0}, {0.2, 0.2, 0.2}, 0.0), {1.0f, 0.3f, 1.0f}, 0.9f);
        }
    if (v.fit_places)
        for (const RoomPlace& p : v.places.places)
            if (visible(p))
                draw_box(pv, turned_box(p.at, {0, 0.15, 0}, {0.15, 0.15, 0.15}, p.heading), kind_colour(p.what), 0.9f);
}

// The plan: a top view drawn flat, as the fits have been checked -- the map's floors by the frame shaded by height,
// its walls dark, Days's walls red and its gates orange, the map's effects magenta, the places in their colours
void draw_fit_plan(ImDrawList* list, ImVec2 at, ImVec2 size) {
    const float k = size.y / std::max(1.0f, v.fit_distance);
    const ImVec2 middle(at.x + size.x * 0.5f, at.y + size.y * 0.5f);
    const auto to = [&](float x, float z) {
        return ImVec2(middle.x + (x - v.fit_target[0]) * k, middle.y + (z - v.fit_target[2]) * k);
    };
    list->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), IM_COL32(250, 250, 250, 255));
    if (v.fit_kh2 || v.fit_kh2_collision) {
        const auto grounds = fit_faces(v.map.grounds);
        float lo = 1e9f, hi = -1e9f;
        for (const auto& t : grounds)
            for (const auto& c : t)
                lo = std::min(lo, c[1]), hi = std::max(hi, c[1]);
        for (const auto& t : grounds) {
            const float y = (t[0][1] + t[1][1] + t[2][1]) / 3.0f;
            const int shade = 215 - static_cast<int>(90.0f * (hi > lo ? (y - lo) / (hi - lo) : 0.0f));
            list->AddTriangleFilled(to(t[0][0], t[0][2]), to(t[1][0], t[1][2]), to(t[2][0], t[2][2]),
                                    IM_COL32(shade, shade, shade, 255));
        }
        for (const auto& t : fit_faces(v.map.walls))
            for (int e = 0; e < 3; ++e)
                list->AddLine(
                    to(t[static_cast<std::size_t>(e)][0], t[static_cast<std::size_t>(e)][2]),
                    to(t[static_cast<std::size_t>((e + 1) % 3)][0], t[static_cast<std::size_t>((e + 1) % 3)][2]),
                    IM_COL32(40, 40, 40, 200), 1.0f);
    }
    if (v.fit_days || v.fit_days_collision)
        for (const auto& [t, gate] : days_walls())
            for (int e = 0; e < 3; ++e)
                list->AddLine(
                    to(t[static_cast<std::size_t>(e)][0], t[static_cast<std::size_t>(e)][2]),
                    to(t[static_cast<std::size_t>((e + 1) % 3)][0], t[static_cast<std::size_t>((e + 1) % 3)][2]),
                    gate ? IM_COL32(255, 140, 0, 255) : IM_COL32(220, 40, 40, 200), gate ? 3.0f : 1.5f);
    if (v.fit_effects)
        for (const auto& e : v.map.effects) {
            const F3 c = fit_put(e);
            const ImVec2 p = to(c[0], c[2]);
            list->AddLine(ImVec2(p.x - 5, p.y - 5), ImVec2(p.x + 5, p.y + 5), IM_COL32(220, 60, 220, 255), 2.0f);
            list->AddLine(ImVec2(p.x - 5, p.y + 5), ImVec2(p.x + 5, p.y - 5), IM_COL32(220, 60, 220, 255), 2.0f);
        }
    if (v.fit_places)
        for (const RoomPlace& p : v.places.places)
            if (visible(p))
                list->AddCircleFilled(to(static_cast<float>(p.at[0]), static_cast<float>(p.at[2])), 4.0f,
                                      colour32(kind_colour(p.what)));
}

void draw_fit_view(App& app, ImVec2 size) {
    const int w = std::max(64, static_cast<int>(size.x)), h = std::max(64, static_cast<int>(size.y));
    const ImVec2 at = ImGui::GetCursorScreenPos();
    if (v.fit_view == fit_plan) {
        ImDrawList* list = ImGui::GetWindowDrawList();
        list->PushClipRect(at, ImVec2(at.x + static_cast<float>(w), at.y + static_cast<float>(h)), true);
        draw_fit_plan(list, at, ImVec2(static_cast<float>(w), static_cast<float>(h)));
        list->PopClipRect();
        ImGui::Dummy(ImVec2(static_cast<float>(w), static_cast<float>(h)));
    } else {
        if (!v.fit_preview)
            v.fit_preview = std::make_unique<Preview>(app.device);
        Preview& pv = *v.fit_preview;
        pv.collect();
        F3 dir, up;
        fit_axes(&dir, &up);
        pv.begin(w, h, fit_view_projection(w, h),
                 v.fit_view == fit_3d ? orbit_eye_direction(v.fit_yaw, v.fit_pitch)
                                      : unit3({dir[0] + 0.3f, dir[1] + 0.6f, dir[2] + 0.2f}));
        draw_fit_scene(pv);
        SDL_GPUTexture* tex = pv.finish();
        if (tex != nullptr)
            ImGui::Image(ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(tex))),
                         ImVec2(static_cast<float>(w), static_cast<float>(h)));
        else
            ImGui::Dummy(ImVec2(static_cast<float>(w), static_cast<float>(h)));
    }
    ImGui::SetCursorScreenPos(at);
    ImGui::InvisibleButton("##fit_view", ImVec2(static_cast<float>(w), static_cast<float>(h)),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
                               ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered() || ImGui::IsItemActive();
    ImGuiIO& io = ImGui::GetIO();
    if (hovered && io.MouseWheel != 0.0f)
        v.fit_distance = std::clamp(v.fit_distance * std::pow(0.88f, io.MouseWheel), 1.0f, 600.0f);
    if (v.fit_view == fit_3d) {
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
            v.fit_yaw -= io.MouseDelta.x * 0.4f;
            v.fit_pitch = std::clamp(v.fit_pitch + io.MouseDelta.y * 0.4f, -89.0f, 89.0f);
        }
        orbit_move(v.fit_target, v.fit_yaw, v.fit_pitch, v.fit_distance, static_cast<float>(h),
                   hovered && !io.WantTextInput);
    } else if (ImGui::IsItemActive() &&
               (ImGui::IsMouseDragging(ImGuiMouseButton_Right) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle))) {
        // moved across the picture as far as it moves under the mouse
        F3 dir, up;
        fit_axes(&dir, &up);
        const F3 f = unit3({-dir[0], -dir[1], -dir[2]});
        const F3 s = unit3(cross3(f, up)), u = cross3(s, f);
        const float per_pixel = v.fit_distance / static_cast<float>(h);
        for (std::size_t c = 0; c < 3; ++c)
            v.fit_target[c] += (-s[c] * io.MouseDelta.x + u[c] * io.MouseDelta.y) * per_pixel;
    }
}

void draw_map_fit(App& app) {
    const Language lang = app.language;
    ImGui::SetNextWindowSize(ImVec2(1200, 780), ImGuiCond_FirstUseEver);
    const std::string title =
        std::string(tr(lang, S::fit_title)) + " - " + v.world + " " + std::to_string(v.room) + "###map_fit";
    if (!ImGui::Begin(title.c_str(), &v.fit_open)) {
        ImGui::End();
        return;
    }
    const float side = 400 * ImGui::GetStyle().FontScaleDpi;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    ImGui::BeginChild("##fit_side", ImVec2(side, avail.y), ImGuiChildFlags_Borders);
    ImGui::TextWrapped("%s", tr(lang, S::fit_note));
    ImGui::Separator();
    // the frame
    ImGui::Checkbox(tr(lang, S::fit_uniform), &v.fit_uniform);
    if (v.fit_uniform) {
        double s = v.fit.scale[0];
        if (ImGui::DragScalar(tr(lang, S::fit_scale), ImGuiDataType_Double, &s, 0.0005f, nullptr, nullptr, "%.5f") &&
            s > 0.0)
            v.fit.scale = {s, s, s};
    } else {
        std::array<double, 3> s = v.fit.scale;
        if (ImGui::DragScalarN(tr(lang, S::fit_scale), ImGuiDataType_Double, s.data(), 3, 0.0005f, nullptr, nullptr,
                               "%.5f") &&
            s[0] > 0.0 && s[1] > 0.0 && s[2] > 0.0)
            v.fit.scale = s;
    }
    ImGui::DragScalarN(tr(lang, S::fit_turn), ImGuiDataType_Double, v.fit.turn.data(), 3, 0.02f, nullptr, nullptr,
                       "%.3f");
    ImGui::DragScalarN(tr(lang, S::fit_place), ImGuiDataType_Double, v.fit.shift.data(), 3, 0.005f, nullptr, nullptr,
                       "%.4f");
    if (ImGui::Button(tr(lang, S::fit_from_cutscene)))
        v.fit = days::MapFrame::undoing(v.settings.has_cutscene ? v.settings.cutscene : v.settings.fit);
    ImGui::SameLine();
    ImGui::BeginDisabled(same_frame(v.fit, v.fit_saved));
    if (ImGui::Button(tr(lang, S::fit_revert)))
        v.fit = v.fit_saved;
    ImGui::SameLine();
    if (ImGui::Button(tr(lang, S::fit_save))) {
        std::string why;
        if (write_kh2_room_frame(v.settings, v.fit, &why)) {
            v.fit_message = fmt(lang, S::fit_saved, {u8(v.settings.file)});
            Kh2RoomSettings again;
            if (find_room_kh2_settings(app, &again, &why))
                v.settings = again;
            v.fit_saved = v.fit;
        } else {
            v.fit_message = why;
        }
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("%s", days::map_frame_line(v.fit).c_str());
    if (!v.fit_has_measure || !same_frame(v.fit, v.fit_measured))
        measure_fit();
    if (v.fit_has_measure)
        ImGui::TextWrapped("%s", fmt(lang, S::fit_floor, {number(v.fit_median, 3), number(v.fit_p90, 3)}).c_str());
    if (!v.fit_message.empty())
        ImGui::TextWrapped("%s", v.fit_message.c_str());
    ImGui::Separator();
    // the view
    const S views[] = {S::fit_view_3d,   S::fit_view_top,  S::fit_view_bottom, S::fit_view_front,
                       S::fit_view_back, S::fit_view_left, S::fit_view_right,  S::fit_view_plan};
    if (ImGui::BeginCombo(tr(lang, S::fit_view), tr(lang, views[v.fit_view]))) {
        for (int i = 0; i < 8; ++i)
            if (ImGui::Selectable(tr(lang, views[i]), i == v.fit_view))
                v.fit_view = i;
        ImGui::EndCombo();
    }
    ImGui::Checkbox(tr(lang, S::fit_show_days), &v.fit_days);
    ImGui::Checkbox(tr(lang, S::fit_show_kh2), &v.fit_kh2);
    ImGui::Checkbox(tr(lang, S::fit_show_pieces), &v.fit_pieces);
    ImGui::Checkbox(tr(lang, S::fit_show_effects), &v.fit_effects);
    ImGui::Checkbox(tr(lang, S::fit_show_kh2_collision), &v.fit_kh2_collision);
    ImGui::Checkbox(tr(lang, S::fit_show_days_collision), &v.fit_days_collision);
    ImGui::Checkbox(tr(lang, S::fit_show_places), &v.fit_places);
    ImGui::SliderFloat(tr(lang, S::fit_opacity), &v.fit_alpha, 0.1f, 1.0f, "%.2f");
    ImGui::TextWrapped("%s", tr(lang, S::fit_controls));
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("##fit_view_area", ImVec2(0, avail.y));
    draw_fit_view(app, ImGui::GetContentRegionAvail());
    ImGui::EndChild();
    ImGui::End();
}

}  // namespace

void draw_room_places(App& app, bool* open) {
    const Language lang = app.language;
    ImGui::SetNextWindowSize(ImVec2(1200, 760), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(tr(lang, S::rp_title), open)) {
        ImGui::End();
        return;
    }
    take_read(app);
    if (v.making.valid() && v.making.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const std::string why = v.making.get();
        if (why.empty())
            adopt_kh2_model();
        if (!v.has_kh2_model)
            v.kh2_note = why.empty() ? tr(lang, S::rp_kh2_model_missing) : why;
        else
            v.kh2_note.clear();
    }
    if (v.worlds.empty())
        v.worlds = world_codes(nitrofs());
    // the room
    ImGui::SetNextItemWidth(90 * ImGui::GetStyle().FontScaleDpi);
    if (ImGui::BeginCombo(tr(lang, S::rp_world), v.world.c_str())) {
        for (const std::string& code : v.worlds)
            if (ImGui::Selectable(code.c_str(), code == v.world))
                v.world = code;
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110 * ImGui::GetStyle().FontScaleDpi);
    ImGui::InputInt(tr(lang, S::rp_room), &v.room);
    v.room = std::max(0, v.room);
    ImGui::SameLine();
    const bool reading = v.reading.valid();
    ImGui::BeginDisabled(reading);
    if (ImGui::Button(tr(lang, S::rp_load)))
        start_reading(app);
    ImGui::EndDisabled();
    if (reading) {
        ImGui::SameLine();
        ImGui::TextUnformatted(tr(lang, S::rp_reading));
    }
    if (!v.error.empty())
        ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", v.error.c_str());
    if (!v.loaded) {
        ImGui::End();
        return;
    }
    const float side = 380 * ImGui::GetStyle().FontScaleDpi;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    ImGui::BeginChild("##rp_side", ImVec2(side, avail.y), ImGuiChildFlags_Borders);
    // the frame
    ImGui::BeginDisabled(!v.has_kh2);
    if (ImGui::RadioButton(tr(lang, S::rp_frame_kh2), v.on_kh2)) {
        v.on_kh2 = true;
        frame_the_room();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::RadioButton(tr(lang, S::rp_frame_days), !v.on_kh2)) {
        v.on_kh2 = false;
        frame_the_room();
    }
    if (v.has_kh2) {
        ImGui::SameLine();
        if (ImGui::Button(tr(lang, S::fit_open))) {
            v.fit_open = true;
            v.fit_target = v.target;
            v.fit_distance = v.distance;
        }
    }
    ImGui::Checkbox(tr(lang, S::rp_show_room), &v.show_room);
    ImGui::SameLine();
    ImGui::Checkbox(tr(lang, S::rp_show_floor), &v.show_floor);
    ImGui::SameLine();
    ImGui::Checkbox(tr(lang, S::rp_show_labels), &v.show_labels);
    if (v.has_kh2) {
        ImGui::Checkbox(tr(lang, S::rp_show_bob), &v.show_bob);
        ImGui::SameLine();
        ImGui::Checkbox(tr(lang, S::rp_show_walls), &v.show_walls);
        ImGui::SameLine();
        ImGui::Checkbox(tr(lang, S::rp_pins), &v.show_pins);
    }
    ImGui::Checkbox(tr(lang, S::rp_shapes_all), &v.shapes_for_all);
    ImGui::Checkbox(tr(lang, S::rp_keep_floor), &v.keep_floor);
    if (v.making.valid())
        ImGui::TextDisabled("%s", tr(lang, S::rp_making));
    else if (v.has_kh2 && !v.kh2_note.empty())
        ImGui::TextDisabled("%s", v.kh2_note.c_str());
    // the mission
    const std::string all = tr(lang, S::rp_all_missions);
    if (ImGui::BeginCombo(tr(lang, S::rp_mission), v.mission < 0 ? all.c_str() : std::to_string(v.mission).c_str())) {
        if (ImGui::Selectable(all.c_str(), v.mission < 0))
            v.mission = -1;
        for (const int m : v.places.missions)
            if (ImGui::Selectable(std::to_string(m).c_str(), m == v.mission))
                v.mission = m;
        ImGui::EndCombo();
    }
    // the kinds
    if (ImGui::CollapsingHeader(tr(lang, S::rp_kinds), ImGuiTreeNodeFlags_DefaultOpen)) {
        int n = 0;
        for (auto& [what, on] : v.kinds) {
            if (n++ % 3 != 0)
                ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_CheckMark,
                                  ImVec4(kind_colour(what)[0], kind_colour(what)[1], kind_colour(what)[2], 1.0f));
            ImGui::Checkbox(what.c_str(), &on);
            ImGui::PopStyleColor();
        }
    }
    if (ImGui::CollapsingHeader(tr(lang, S::rp_chosen), ImGuiTreeNodeFlags_DefaultOpen))
        draw_chosen(app);
    if (ImGui::CollapsingHeader(tr(lang, S::rp_pins)))
        draw_pins(app);
    ImGui::Separator();
    // saving, each mission's files by themselves
    const std::vector<int> missions = changed_missions(v.places);
    int moved = 0;
    for (const RoomPlace& p : v.places.places)
        moved += p.changed() ? 1 : 0;
    if (moved > 0)
        ImGui::TextWrapped("%s",
                           fmt(lang, S::rp_unsaved, {std::to_string(moved), std::to_string(missions.size())}).c_str());
    const Mod* mod = app.current_mod();
    ImGui::BeginDisabled(moved == 0 || mod == nullptr);
    if (ImGui::Button(tr(lang, S::rp_save))) {
        std::vector<std::string> written;
        std::string why;
        if (save_room_places(nitrofs(), mod->dir, v.places, &written, &why)) {
            std::string files;
            std::set<std::string> said;
            for (const std::string& f : written)
                if (said.insert(f).second)
                    files += (files.empty() ? "" : ", ") + f;
            v.message = fmt(lang, S::rp_saved, {files});
            start_reading(app);  // what was written read back
        } else {
            v.message = why;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button(tr(lang, S::rp_revert)))
        for (RoomPlace& p : v.places.places) {
            p.at = p.was;
            p.heading = p.was_heading;
        }
    ImGui::EndDisabled();
    if (mod == nullptr)
        ImGui::TextDisabled("%s", tr(lang, S::rp_choose_mod));
    if (!v.message.empty())
        ImGui::TextWrapped("%s", v.message.c_str());
    for (const std::string& note : v.places.notes)
        ImGui::TextDisabled("%s", note.c_str());
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("##rp_view", ImVec2(0, avail.y));
    draw_view(app, ImGui::GetContentRegionAvail());
    ImGui::EndChild();
    ImGui::End();
    if (v.fit_open && v.has_kh2)
        draw_map_fit(app);
}

}  // namespace studio
