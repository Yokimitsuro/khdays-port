// A claimed draw from its begin to its end: the map drawn where the room's model would be (kh2_map.h).
#include "drawing.h"
#include "geometry.h"
#include "loading.h"
#include "map.h"
#include "sender.h"
#include "../kh2_collision.h"
#include "../kh2_map_fog.h"
#include "../kh2_map_room.h"
#include "../kh2_maps_switch.h"
#include "../kh2_placements.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../../mods/kh2_effects_fit.h"
#include "../../mods/kh2_fx_play.h"
#include "../../mods/names.h"

extern "C" {
#include "../../../gfx/character_shadow.h"
#include "../../../host/app/host.h"
#include "../../core/rom.h"
#include "../../core/session_log.h"
#include "../../scripts/game_link.h"
}

namespace khdays::kh2_map {

namespace {

// said in the session log: the map's room model draws begun since the map was last drawn (one with no shape of the
// game's draws no map), and how many gaps were said
unsigned begun_undrawn = 0;
unsigned gaps_said = 0;
// by map file, each group a `group` model names: the frame that model was last drawn in (0: never), its bit then shown
// while it was drawn in this frame or the last (drawn before or after the map); another map's groups of the same number
// are its own
std::unordered_map<std::string, std::array<unsigned, 64>> group_frame;
Mat begun_world{}; // the room's units into the world as the map's draw began
// a cutscene's room as the game draws it: its turn and shift from where the room stands (khdays_kh2_map_cutscene_room)
Mat cutscene_room = kIdentity;
unsigned cutscene_room_frame = 0;
// How much higher the cutscene's map was drawn last (`risen`), that map and when: its objects' parts go with it
float rise_by = 0.0F;
std::string rise_file;
unsigned rise_frame = 0;
// the camera a map was last drawn with: its eye in Days's world (the game's camera matrix inverted), the game frame
std::array<float, 3> drawn_eye{};
unsigned drawn_eye_frame = 0;
// the fog of the map drawn last (frame_package.h kh2_fog) and the game frame it was drawn in
std::array<float, 8> fog{};
unsigned fog_frame = 0;
// KH2's spot (frame_package.h kh2_spot) of the map drawn last and the game frame it was drawn in
std::array<float, 4> spot{};
unsigned spot_frame = 0;
// KH2's near and far planes (frame_package.h kh2_depth) of the map drawn last and the game frame it was drawn in
std::array<float, 4> depth_planes{}; // khdays_kh2_depth_line's
unsigned depth_frame = 0;
bool depth_kh1 = false; // the map a KH1 room (khdays_kh2_map_depth's 2)

constexpr float kLongLens = 11.430052F; // the projection's y scale of a 10 degree view: 1 / tan(5 degrees)

// The near plane, in KH2's units, KH2 draws area `name` (a map's file name: its world's two letters, then its area)
// with: kn::Projection::set (0xd9370) raises its near (1) to g_NearHosei, which dk::Area::start (0x43200) sets by
// 1000 x the world (WORLD::table 0x7e95d8: zz, es, tt ... eh) + the area. 3001 (di01) keeps the camera it had there
// (g_EventPatch, no kn::Camera::init): 4, the most areas' (assumed). A name of no world: 4.
float kh2_near_of(const std::string &file)
{
    static constexpr const char *kWorlds[] = {"zz", "es", "tt", "di", "hb", "bb", "he", "al", "mu", "po",
                                              "lk", "lm", "dc", "wi", "nm", "wm", "ca", "tr", "eh"};
    const std::string stem = std::filesystem::path(file).stem().string();
    int world = -1;
    for (int i = 0; i < 19 && stem.size() >= 4; ++i)
        if (std::tolower(static_cast<unsigned char>(stem[0])) == kWorlds[i][0] &&
            std::tolower(static_cast<unsigned char>(stem[1])) == kWorlds[i][1])
            world = i;
    if (world < 0 || std::isdigit(static_cast<unsigned char>(stem[2])) == 0 ||
        std::isdigit(static_cast<unsigned char>(stem[3])) == 0)
        return 4.0F;
    const int v = 1000 * world + (stem[2] - '0') * 10 + (stem[3] - '0');
    switch (v) {
    case 18029: return 12.0F;
    case 18017:
    case 18006:
    case 18004:
    case 8007:
    case 7010: return 16.0F;
    case 7014:
    case 6003: return 32.0F;
    case 18028:
    case 18027:
    case 18023:
    case 18018:
    case 18016:
    case 18012:
    case 18011:
    case 18010:
    case 14001:
    case 4027:
    case 4001:
    case 2014:
    case 2005:
    case 2004: return 8.0F;
    default: return 4.0F;
    }
}

// A KH1 room's near and far planes, KH1's units (as KH2's): sub_14018D410 makes the room's projection
// (xmmword_14233FC80, sub_140198B60's) by sub_1400E8770 as KH2's, depth F / (F - N) - F N / ((F - N) w), N 4 and F
// 4e8. Its N is 0.2 in world 6 (po) room 7 alone (dword_14233FE84, dword_14233FE8C): none of the port's rooms.
std::array<float, 2> kh1_depth_planes()
{
    return {4.0F, 400000000.0F};
}

// A motion's time at `ticks` of game time: once through, then again from its loop point (kn::MotionPrototype0's
// `ret`) on and on
float motion_time(const kh2::Motion &m, double ticks)
{
    const double length = m.length_ticks(), loop = m.loop_ticks();
    if (length <= 0.0 || ticks < length)
        return static_cast<float>(std::max(0.0, ticks));
    if (loop >= 0.0 && loop < length)
        return static_cast<float>(loop + std::fmod(ticks - loop, length - loop));
    return static_cast<float>(std::fmod(ticks, length));
}

} // namespace

// A piece's packet posed into the room: each corner through its bone's matrix (`bones`: the row's place times the
// joint's); a mirrored row's (a scale of -1: tt08's second gate) triangles turned over to keep their front
void pose_packet(const Packet &p, const std::vector<Mat> &bones, bool mirrored, Packet &out)
{
    out.replacement = p.replacement;
    out.alpha = p.alpha;
    out.gs_alpha = p.gs_alpha;
    out.first = p.first;
    out.repeat_s = p.repeat_s;
    out.repeat_t = p.repeat_t;
    out.scroll_s = p.scroll_s;
    out.scroll_t = p.scroll_t;
    out.triangles.resize(p.triangles.size());
    for (std::size_t i = 0; i < p.triangles.size(); ++i) {
        const Triangle &t = p.triangles[i];
        Triangle &o = out.triangles[i];
        o.two_sided = t.two_sided;
        o.bright = t.bright;
        for (std::size_t c = 0; c < 3; ++c) {
            const Corner &k = t.corners[c];
            const Mat &m =
                bones[static_cast<std::size_t>(k.bone) < bones.size() ? static_cast<std::size_t>(k.bone) : 0];
            Corner &d = o.corners[mirrored && c != 0 ? 3 - c : c];
            d = k;
            d.x = m[0] * k.x + m[4] * k.y + m[8] * k.z + m[12];
            d.y = m[1] * k.x + m[5] * k.y + m[9] * k.z + m[13];
            d.z = m[2] * k.x + m[6] * k.y + m[10] * k.z + m[14];
        }
    }
}

// The space the draw now going on places its position matrix in, into the world (models.cpp draw_space's): after
// Flush the position started at camera x base, after FlushP at identity with camera and base in the projection, after
// Gfx_ApplyBaseTransform at the model's place in the world
Mat draw_to_world()
{
    float base[16], camera[16];
    const int flushed = khdays_g3d_base(base);
    if (khdays_g3d_camera_in_projection() != 0)
        return kIdentity;
    if (flushed == 2) {
        Mat m{};
        std::copy(base, base + 16, m.begin());
        return m;
    }
    if (khdays_g3d_camera(camera) == 0)
        return kIdentity;
    Mat c{};
    std::copy(camera, camera + 16, c.begin());
    return affine_inverse(c);
}

bool claims(const char *file, u32 offset)
{
    // the world's archive served without the maps (off in the settings, a multiplayer session): the game's rooms
    if (file == nullptr || !khdays_kh2_maps_live())
        return false;
    const std::string key = key_of(file, offset);
    auto it = maps.find(key);
    if (it == maps.end()) {
        char name[160];
        std::unique_ptr<Map> map;
        if (khdays_names_model(file, offset, name, static_cast<int>(sizeof(name))))
            map = read_settings(name);
        if (map != nullptr)
            map->object = name;
        it = maps.emplace(key, std::move(map)).first;
    }
    Map *map = it->second.get();
    if (map == nullptr || map->of_game()) // (the game's own: object_in_room)
        return false;
    const bool room_drawn = map_frame != 0 && khdays_link_frame() - map_frame <= 1U;
    if (map->group >= 0) // a map's group in this model's place, while a map is drawn
        return room_drawn;
    // (an object's, while the room is drawn as that map)
    const std::string &in = map->room_map.empty() && map->prop ? map->file : map->room_map;
    if (!in.empty() && in != "*" && (!room_drawn || lit_map == nullptr || lit_map->file != in))
        return false;
    if (map->prop) { // its parts of a map
        if (!map->loaded)
            load_prop(*map, file, offset);
        return !map->failed;
    }
    if (!map->hide && !map->loaded) {
        load(*map);
        if (!map->failed)
            load_marks(*map, file, offset);
        find_hung(*map, file, offset);
    }
    return map->hide || !map->failed;
}

std::string drawn_map()
{
    return map_frame != 0 && lit_map != nullptr && khdays_link_frame() - map_frame <= 1U ? lit_map->file : "";
}

// How much higher a cutscene's map is drawn (`scene_rise`, `shot_rise`), the room model `placed` (a hundredth of a unit
// tells its height: the scene's own number) and the camera at `eye` when it is `known`
static float risen(const Map &map, const Mat &placed, const std::array<float, 3> &eye, bool known)
{
    float by = 0.0F;
    for (const SceneRise &rise : map.rises)
        if (std::fabs(placed[13] - rise.at) < 0.01F)
            by += rise.by;
    if (!known || map.climbs.empty())
        return by;
    const Mat back = affine_inverse(placed);
    std::array<float, 3> at{};
    for (std::size_t r = 0; r < 3; ++r)
        at[r] = back[r] * eye[0] + back[4 + r] * eye[1] + back[8 + r] * eye[2] + back[12 + r];
    Corner c;
    c.x = at[0], c.y = at[1], c.z = at[2];
    for (const ShotRise &rise : map.climbs) {
        if (!in_box(rise.camera, c))
            continue;
        const auto axis = static_cast<std::size_t>(rise.axis);
        const float low = rise.camera[axis], high = rise.camera[axis + 3];
        by += rise.low + (rise.high - rise.low) * (at[axis] - low) / std::max(high - low, 1e-3F);
    }
    return by;
}

void eyes(const std::string &texture)
{
    if (drawing != nullptr)
        drawing->eyes_now = texture;
}

void clip(const std::string &name, float frame)
{
    if (drawing != nullptr) {
        drawing->clip_now = name;
        drawing->clip_frame = frame;
    }
}

// The map to draw for a room's `hide` model. A shot may hide the room's model that carries the map (1.6) and show this
// other half alone (EV_S 24, the station behind Xion): then this one draws it. The two are known by a frame both were
// drawn in; else the hidden half itself, nothing drawn.
static Map *shown_half(Map *half)
{
    if (!half->room_map.empty() || khdays_kh2_cutscene() == 0)
        return half;
    // (the world's archive: a room's models' names up to their member's number)
    const auto world_of = [](const std::string &object) { return object.substr(0, object.find('#')); };
    const unsigned now = khdays_link_frame();
    if (half->half_of == nullptr && lit_map != nullptr && map_frame != 0 && now - map_frame <= 1U &&
        world_of(lit_map->object) == world_of(half->object)) {
        half->half_of = lit_map;
        half->half_after = map_frame == now;
    }
    const Map *whole = half->half_of;
    if (whole == nullptr || now - whole->drawn_frame <= (half->half_after ? 0U : 1U))
        return half;
    for (const auto &[key, map] : maps) {
        if (map.get() != whole || map->failed)
            continue;
        if (!half->half_said) {
            half->half_said = true;
            khdays_log("kh2 map: %s hidden by the scene and %s shown alone: %s drawn in its place",
                       whole->object.c_str(), half->object.c_str(), whole->file.c_str());
        }
        return map.get();
    }
    return half;
}

void begin(const char *file, u32 offset, float ride)
{
    const auto it = maps.find(key_of(file, offset));
    drawing = it != maps.end() ? it->second.get() : nullptr;
    if (Map *const own = drawing; own != nullptr) {
        if (own->hide)
            drawing = shown_half(own);
        drawing->by_half = drawing != own;
        drawing->closed_now = false;
        for (Map::Hung &h : drawing->hung) // (its shape not drawn: gone, as the game has it)
            h.opacity = h.list == 0 ? 1.0F : 0.0F;
        // (a draw without the room model's animation keeps the ride where it was, said once)
        if (ride >= 0.0F)
            drawing->ride_now = ride;
        else if (drawing->ride && !drawing->ride_unknown_said) {
            drawing->ride_unknown_said = true;
            khdays_log("kh2 map: %s drawn without its room model's animation: its ride kept as it was",
                       drawing->file.c_str());
        }
    }
    if (drawing != nullptr && drawing->group < 0 && !drawing->hide && !drawing->prop)
        ++begun_undrawn;
    float vector[16];
    khdays_g3d_matrices(position.data(), vector, projection.data());
    if (drawing != nullptr && drawing->prop) {
        drawing->prop_placed = false; // (where the game has the object: its first shape's matrix, shape())
        for (Map::PropShape &s : drawing->prop_shapes)
            s.seen = false;
        return;
    }
    // (its kept shapes: shifted from the room model's place as the game gave it)
    begun_game = position;
    // a cutscene's room (its stage) drawn where the scene puts it, its scale taken out: the room's turn and shift. The
    // room stands with no turn at the world's origin (assumed: the cutscene renders' stage places, op 1.2 on actor 13)
    if (drawing != nullptr && drawing->group < 0 && !drawing->hide && khdays_kh2_cutscene() != 0 &&
        khdays_g3d_camera_in_projection() == 0) {
        Mat placed = mul(draw_to_world(), begun_game);
        for (int c = 0; c < 3; ++c) {
            const float l = std::hypot(placed[c * 4], placed[c * 4 + 1], placed[c * 4 + 2]);
            for (int r = 0; r < 3 && l > 0.0F; ++r)
                placed[c * 4 + r] /= l;
        }
        cutscene_room = placed;
        cutscene_room_frame = khdays_link_frame();
    }
    // `room_frame`: the map's draws, lights and feet in the room's frame by the fit undone (or by its `map_frame`)
    if (drawing != nullptr && drawing->room_framed) {
        position = mul(position, drawing->map_framed ? frame_matrix(drawing->frame)
                                                     : affine_inverse(fit_matrix(drawing->room_frame)));
    } else if (drawing != nullptr) {
        // the places are the room's own, so the map is drawn in the room's frame, put there by its room's collision
        // settings' `map_frame`
        khdays_rom_kh2_maps_wait(); // (any world's room may give the frame)
        if (const auto frame = khdays::kh2_collision::map_frame(drawing->file, drawing->object)) {
            const auto &f = *frame;
            if (!drawing->frame_told) {
                drawing->frame_told = true;
                khdays_log("kh2 map: %s drawn in its room's frame: scale %.6f %.6f %.6f, turned %.4f %.4f %.4f "
                           "degrees, at %.4f %.4f %.4f",
                           drawing->file.c_str(), f.scale[0], f.scale[1], f.scale[2], f.turn[0], f.turn[1], f.turn[2],
                           f.shift[0], f.shift[1], f.shift[2]);
            }
            position = mul(position, frame_matrix(f));
        }
    }
    begun_world = mul(draw_to_world(), position);
    {
        float camera[16];
        if (khdays_g3d_camera(camera) != 0) {
            Mat c{};
            std::copy(camera, camera + 16, c.begin());
            const Mat world = affine_inverse(c);
            const std::array<float, 3> eye{world[12], world[13], world[14]};
            // a cutscene's camera said as it moves (half a unit, at most twice a second): where its shots stand
            static std::array<float, 3> said{1e9F, 1e9F, 1e9F};
            static unsigned said_frame;
            const unsigned now = khdays_link_frame();
            if (khdays_kh2_cutscene() != 0 && now - said_frame >= 30U &&
                std::hypot(eye[0] - said[0], eye[1] - said[1], eye[2] - said[2]) > 0.5F) {
                said = eye;
                said_frame = now;
                khdays_log("kh2 map: a cutscene's camera at %.3f %.3f %.3f (Days's world), %s drawn", eye[0], eye[1],
                           eye[2], drawing != nullptr ? drawing->file.c_str() : "a map");
            }
            drawn_eye = eye;
            drawn_eye_frame = now;
        }
    }
    // `scene_rise`, `shot_rise`: the map's height in this cutscene, or in its shot
    if (drawing != nullptr && drawing->group < 0 && !drawing->hide && khdays_kh2_cutscene() != 0) {
        const Mat placed = mul(draw_to_world(), begun_game);
        const float by = risen(*drawing, placed, drawn_eye, drawn_eye_frame == khdays_link_frame());
        rise_by = by;
        rise_file = drawing->file;
        rise_frame = khdays_link_frame();
        if (by != 0.0F) {
            begun_world[13] += by;
            position = mul(affine_inverse(draw_to_world()), begun_world);
        }
    }
    // KHDAYS_TRACE_KH2_PLACES: where each map is drawn (its origin in Days's world), every 60th draw of it
    static const bool trace = std::getenv("KHDAYS_TRACE_KH2_PLACES") != nullptr;
    if (trace && drawing != nullptr && drawing->traced_draws++ % 60 == 0)
        khdays_log("kh2 map: %s drawn with its origin at %.3f %.3f %.3f (Days's world), its x axis %.3f %.3f %.3f",
                   drawing->file.c_str(), static_cast<double>(begun_world[12]), static_cast<double>(begun_world[13]),
                   static_cast<double>(begun_world[14]), static_cast<double>(begun_world[0]),
                   static_cast<double>(begun_world[1]), static_cast<double>(begun_world[2]));
}

void shape(const KhdaysG3dMaterial &material, std::uint32_t list)
{
    if (drawing != nullptr && drawing->prop)
        for (Map::PropShape &s : drawing->prop_shapes)
            if (list == s.list && !s.seen) {
                float vector[16];
                Mat at{}, now{};
                khdays_g3d_matrices(at.data(), vector, now.data());
                s.now = mul(at, s.rest);
                s.seen = true;
            }
    if (drawing != nullptr && drawing->prop && !drawing->prop_shape.empty() && list != drawing->prop_list)
        return; // (`prop_shape`: another of the game's)
    if (drawing != nullptr && drawing->prop && !drawing->prop_placed) {
        drawing->prop_material = material;
        // its joint as the game's animation has it now (a door sliding): the shape's matrix, its rest undone
        drawing->prop_placed = true;
        float vector[16];
        khdays_g3d_matrices(position.data(), vector, projection.data());
        position = mul(position, drawing->prop_rest);
        if (rise_by != 0.0F && khdays_kh2_cutscene() != 0 && khdays_link_frame() - rise_frame <= 2U &&
            rise_file == drawing->file && !drawing->prop_unraised) {
            Mat raised = mul(draw_to_world(), position);
            raised[13] += rise_by;
            position = mul(affine_inverse(draw_to_world()), raised);
        }
        // KHDAYS_TRACE_KH2_PLACES: where an object's part is drawn (its model's origin, its axes), every 60th draw
        static const bool trace = std::getenv("KHDAYS_TRACE_KH2_PLACES") != nullptr;
        if (trace && drawing->traced_draws++ % 60 == 0) {
            const Mat w = mul(draw_to_world(), position);
            khdays_log(
                "kh2 map: an object's part of %s drawn with its model's origin at %.4f %.4f %.4f (Days's world), "
                "its axes %.4f %.4f %.4f, %.4f %.4f %.4f, %.4f %.4f %.4f",
                drawing->file.c_str(), w[12], w[13], w[14], w[0], w[1], w[2], w[4], w[5], w[6], w[8], w[9], w[10]);
        }
        return;
    }
    if (drawing != nullptr)
        for (Map::Hung &h : drawing->hung)
            if (h.list != 0 && h.list == list)
                h.opacity = static_cast<float>((material.attr >> 16) & 31u) / 31.0F;
    // A `group` model's shape: closed when not wholly see-through and, `unscrolled`, its picture where it lies, as the
    // game's material set it just now: Days's shutter is drawn open too, its texture scrolled half a picture to its
    // clear half (wd_tt#7's BTA0: shutter_open2 0.5, shutter_close 0; Ov002_BuildModelSlot binds animation 0 or 2 by
    // the gate's link row; NNS loads the scroll as the texture matrix, NNSi_G3dSendTexMtxMode0)
    Map *map = drawing;
    if (map == nullptr || map->group < 0)
        return;
    float tm[16];
    khdays_g3d_texture_matrix(tm);
    const unsigned texgen = material.tex >> 30;
    // TEXCOORD's mode adds rows 2 and 3 to s and t (g3d_geometry.c command 0x22), in 16ths of a texel
    const float ds = (tm[8] + tm[12]) / 16.0F, dt = (tm[9] + tm[13]) / 16.0F;
    const bool scrolled = texgen == 1u && (std::fabs(ds) >= 1.0F || std::fabs(dt) >= 1.0F);
    const bool closed = ((material.attr >> 16) & 31u) != 0u && (!map->unscrolled || !scrolled);
    map->closed_now = map->closed_now || closed;
    char state[96];
    std::snprintf(state, sizeof(state), "texgen %u, its texture moved %.1f, %.1f texels, alpha %u: %s", texgen, ds, dt,
                  (material.attr >> 16) & 31u, closed ? "closed" : "open");
    if (map->last_state != state) {
        map->last_state = state;
        khdays_log("kh2 map: %s group %d's game model drawn: %s", map->links.front().first.c_str(), map->group, state);
    }
}

bool camera_eye(std::array<float, 3> &eye)
{
    if (drawn_eye_frame == 0 || khdays_link_frame() - drawn_eye_frame > 2U)
        return false;
    eye = drawn_eye;
    return true;
}

// A kept shape's move in the room model's own units: its line's shift; false: none
bool kept_move(const std::array<float, 3> &shift, Mat &m)
{
    m = kIdentity;
    if (shift[0] == 0.0F && shift[1] == 0.0F && shift[2] == 0.0F)
        return false;
    for (std::size_t k = 0; k < 3; ++k)
        m[12 + k] = shift[k];
    return true;
}

// pppKeLnsLpTOtFunc's test (kh2_effect.cpp flare_seen): the part of an 8 x 4 grid over the rectangle at `at` (the
// effects' view, `view` with its scale taken out into `scale`) that the eye sees past the map's opaque triangles drawn
// this frame. Its characters, pieces and see-through pass not in it (KH2 reads its depth buffer, all of them in it)
static float flare_seen(const Map &map, const fx::Matrix &view, const std::array<float, 3> &scale,
                        const std::array<float, 3> &at, float half_x, float half_y)
{
    using V = std::array<float, 3>;
    // the view's point in the background's corners' space: the effects' world (the room's axes, KH2's units)
    // in Days's units (make_packets: a background's corners times kDaysPerKh2, a piece's not)
    const auto room = [&](float x, float y, float z) {
        const V q{x - view[12], y - view[13], z - view[14]};
        V p{};
        for (std::size_t i = 0; i < 3; ++i)
            p[i] = (q[0] * view[i * 4] + q[1] * view[i * 4 + 1] + q[2] * view[i * 4 + 2]) / scale[i] * kDaysPerKh2;
        return p;
    };
    const auto minus = [](const V &a, const V &b) { return V{a[0] - b[0], a[1] - b[1], a[2] - b[2]}; };
    const auto dot = [](const V &a, const V &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const auto cross = [](const V &a, const V &b) {
        return V{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    };
    constexpr int kAcross = 8, kDown = 4;
    const V eye = room(0, 0, 0), middle = room(at[0], at[1], at[2]);
    std::array<V, kAcross * kDown> rays{};
    for (int j = 0; j < kDown; ++j)
        for (int i = 0; i < kAcross; ++i) {
            const float u = (2.0F * static_cast<float>(i) + 1.0F) / kAcross - 1.0F;
            const float v = (2.0F * static_cast<float>(j) + 1.0F) / kDown - 1.0F;
            rays[static_cast<std::size_t>(j * kAcross + i)] =
                minus(room(at[0] + u * half_x, at[1] + v * half_y, at[2]), eye);
        }
    const V way = minus(middle, eye);
    const float length = std::sqrt(dot(way, way));
    if (length <= 0.0F)
        return 1.0F;
    const V unit{way[0] / length, way[1] / length, way[2] / length};
    const float smallest = std::min({scale[0], scale[1], scale[2]});
    const float spread = // the grid's radius a unit away (half_x, half_y in the view's KH2 units)
        std::hypot(half_x, half_y) * kDaysPerKh2 / std::max(smallest, 1e-6F) / length;
    std::array<bool, kAcross * kDown> hidden{};
    int seen = kAcross * kDown;
    const auto &entries = map.octree.entries;
    for (std::size_t e = 0; e < entries.size() && seen > 0; ++e) {
        if (e >= map.shown_entries.size() || map.shown_entries[e] == 0)
            continue;
        for (int pi : entries[e].packets) {
            const Packet &packet = map.background[static_cast<std::size_t>(pi)];
            if (packet.alpha)
                continue;
            for (const Triangle &t : packet.triangles) {
                const V a{t.corners[0].x, t.corners[0].y, t.corners[0].z};
                const V b{t.corners[1].x, t.corners[1].y, t.corners[1].z};
                const V c{t.corners[2].x, t.corners[2].y, t.corners[2].z};
                // left out unless its bounding ball comes near the grid's cone
                const V mid{(a[0] + b[0] + c[0]) / 3.0F, (a[1] + b[1] + c[1]) / 3.0F, (a[2] + b[2] + c[2]) / 3.0F};
                const float r =
                    std::sqrt(std::max({dot(minus(a, mid), minus(a, mid)), dot(minus(b, mid), minus(b, mid)),
                                        dot(minus(c, mid), minus(c, mid))}));
                const V to = minus(mid, eye);
                const float along = dot(to, unit);
                if (along < -r || along > length + r)
                    continue;
                const float off2 = dot(to, to) - along * along;
                const float reach = r + std::max(along, 0.0F) * spread;
                if (off2 > reach * reach)
                    continue;
                const V e1 = minus(b, a), e2 = minus(c, a), s = minus(eye, a);
                for (std::size_t k = 0; k < rays.size(); ++k) { // (Moller-Trumbore, either side, before the grid)
                    if (hidden[k])
                        continue;
                    const V h = cross(rays[k], e2);
                    const float det = dot(e1, h);
                    if (std::abs(det) < 1e-12F)
                        continue;
                    const float f = 1.0F / det, u = f * dot(s, h);
                    if (u < 0.0F || u > 1.0F)
                        continue;
                    const V qv = cross(s, e1);
                    const float v = f * dot(rays[k], qv);
                    if (v < 0.0F || u + v > 1.0F)
                        continue;
                    const float d = f * dot(e2, qv);
                    if (d > 1e-4F && d < 1.0F) {
                        hidden[k] = true;
                        --seen;
                    }
                }
            }
        }
    }
    return static_cast<float>(seen) / static_cast<float>(kAcross * kDown);
}

void end(const KhdaysG3dMaterial &material)
{
    Map *map = drawing;
    drawing = nullptr;
    // a `group` model seen when a shape of it was drawn closed (shape())
    if (map != nullptr && map->group >= 0 && map->closed_now)
        for (const auto &[file, g] : map->links)
            group_frame[file][static_cast<std::size_t>(g)] = khdays_link_frame();
    if (map == nullptr || map->hide || map->failed || map->group >= 0)
        return;
    if (map->prop) {
        // (`prop_shape`: with that shape's material, so faded as the game fades it; not drawn where it is not)
        if (map->prop_shape.empty())
            draw_prop(*map, material);
        else if (map->prop_placed && ((map->prop_material.attr >> 16) & 31u) != 0u)
            draw_prop(*map, map->prop_material);
        return;
    }
    const unsigned now = khdays_link_frame();
    // a map not drawn for more than a frame, said (the first 200)
    if (map_frame != 0 && now - map_frame > 1U && lit_map == map && gaps_said < 200U) {
        ++gaps_said;
        khdays_log("kh2 map: %s drawn again after %u game frames without it (%u of its room model's draws had no "
                   "shape of the game's)",
                   map->file.c_str(), now - map_frame - 1U, begun_undrawn > 0U ? begun_undrawn - 1U : 0U);
    }
    begun_undrawn = 0;
    map_frame = now;
    if (!map->by_half)
        map->drawn_frame = now;
    lit_map = map;
    room_world = begun_world;
    // a `group` model's group shown while the game draws that model (its settings read when it first does: a group
    // linked so must be left out of the map's `groups`), each change said in the session log
    std::uint64_t groups = map->groups;
    // the lift's (`ride_groups`): before its ride (the room model's animation at its start, or not given yet), riding,
    // after (at its end); its ticks the progress times the longest `ride_object` motion's length (360 with none)
    const bool riding = map->ride && map->ride_now > 0.0F && map->ride_now < 1.0F;
    float ride_length = 0.0F;
    for (const RideObject &o : map->ride_objects)
        if (!o.piece.motions.empty() && o.piece.motions[0] != nullptr)
            ride_length = std::fmax(ride_length, o.piece.motions[0]->length_ticks());
    if (map->ride_length > 0.0F)
        ride_length = map->ride_length;
    const float ride_ticks = std::fmax(0.0F, map->ride_now) * (ride_length > 0.0F ? ride_length : 360.0F);
    std::uint64_t restarted = 0; // `ride_restart`'s groups whose tick the ride passed since the last draw
    if (map->ride) {
        const int state = map->ride_now <= 0.0F ? 0 : map->ride_now >= 1.0F ? 2 : 1;
        for (const auto &[group, at] : map->ride_restarts)
            if (state != 0 && map->ride_ticks_last < at && ride_ticks >= at)
                restarted |= 1ULL << group;
        map->ride_ticks_last = state == 0 ? 0.0F : ride_ticks;
        groups = map->ride_groups[static_cast<std::size_t>(state)];
        // riding: the last `ride_switch` the ride's ticks have reached
        int switched = -1;
        for (std::size_t k = 0; state == 1 && k < map->ride_switches.size(); ++k)
            if (ride_ticks >= map->ride_switches[k].first)
                switched = static_cast<int>(k);
        if (switched >= 0)
            groups = map->ride_switches[static_cast<std::size_t>(switched)].second;
        if (state == 1 && switched != map->ride_switch_said) {
            map->ride_switch_said = switched;
            if (switched >= 0)
                khdays_log("kh2 map: %s riding from %.0f: groups %llx", map->file.c_str(),
                           static_cast<double>(map->ride_switches[static_cast<std::size_t>(switched)].first),
                           static_cast<unsigned long long>(groups));
        } else if (state != 1) {
            map->ride_switch_said = -2;
        }
        if (state != map->ride_said) {
            map->ride_said = state;
            static const char *const said[3] = {"before its ride", "riding", "after its ride"};
            khdays_log("kh2 map: %s %s: groups %llx", map->file.c_str(), said[state],
                       static_cast<unsigned long long>(groups));
        }
    }
    const auto linked = group_linked.find(map->file);
    const std::array<unsigned, 64> &frames = group_frame[map->file];
    for (std::size_t g = 0; linked != group_linked.end() && g < 64; ++g) {
        if (!linked->second[g])
            continue;
        const bool drawn = frames[g] != 0 && now - frames[g] <= 1U;
        groups = drawn ? groups | (1ULL << g) : groups & ~(1ULL << g);
        if (drawn != map->linked_shown[g]) {
            map->linked_shown[g] = drawn;
            khdays_log("kh2 map: %s group %zu %s (its game model %s)", map->file.c_str(), g, drawn ? "shown" : "hidden",
                       drawn ? "drawn closed" : "not drawn, see-through or scrolled open");
        }
    }
    map->groups_now = groups;

    // (come back to: its area loaded again, its effects started anew, not run through all the time away)
    constexpr unsigned kAway = 60; // game frames without it, more than any shot of a scene's own stage leaves it out
    if (map->ticks_frame != 0 && now >= map->ticks_frame && now - map->ticks_frame > kAway) {
        map->effect_runs.clear();
        map->effect_groups = 0;
        map->kh1_effects_started = false;
    }

    // the map's effects: a group's elements started as it is shown (dk::Map::create, dk::Map::setVisibleGroup:
    // ryj::PAX::start_group), placed as their records say (KH2's world axes the room's as a piece's, in its
    // centimetres); a group hidden stops its own
    if (map->effects != nullptr || map->script_effects != nullptr) {
        if (map->effects != nullptr) {
            const std::uint64_t started = (groups & ~map->effect_groups) | (restarted & groups),
                                stopped = map->effect_groups & ~groups;
            const auto &elements = map->effects->elements();
            for (MapEffect &e : map->effect_runs)
                if (e.file == map->effects.get() && elements[e.element].has_record && elements[e.element].group < 64 &&
                    ((stopped >> elements[e.element].group) & 1U) != 0)
                    e.run.stop();
            for (std::size_t i = 0; i < elements.size(); ++i) {
                const kh2::EffectElement &el = elements[i];
                if (!el.has_record || el.group >= 64 || ((started >> el.group) & 1U) == 0 ||
                    std::find(map->effects_off.begin(), map->effects_off.end(), i) != map->effects_off.end())
                    continue;
                try {
                    MapEffect e(*map->effects, i, static_cast<std::uint32_t>(i));
                    // KH2's world turned into the room's (y and z the other way), the element's own space left KH2's:
                    // the effects' camera takes effects in KH2's axes (kh2_effects_fit.h weapon_camera)
                    Mat turn = turn_xyz(el.rotate[0], el.rotate[1], el.rotate[2]);
                    for (std::size_t c = 0; c < 3; ++c) {
                        turn[c * 4 + 1] = -turn[c * 4 + 1];
                        turn[c * 4 + 2] = -turn[c * 4 + 2];
                    }
                    // (`stretch`: its place moved as the map's corners there are; the room's z is KH2's turned)
                    std::array<float, 3> at =
                        stretched_place(*map, {el.translate[0], -el.translate[1], -el.translate[2]});
                    for (const khdays::assets::days::GroupMove &m : map->moves) { // (`move_group`: with its group)
                        if (m.group != static_cast<int>(el.group))
                            continue;
                        const auto to = m.apply({at[0] * kDaysPerKh2, at[1] * kDaysPerKh2, at[2] * kDaysPerKh2});
                        for (std::size_t a = 0; a < 3; ++a)
                            at[a] = static_cast<float>(to[a] / kDaysPerKh2);
                        for (std::size_t c = 0; c < 3; ++c) {
                            const auto v = m.turned({turn[c * 4], turn[c * 4 + 1], turn[c * 4 + 2]});
                            for (std::size_t a = 0; a < 3; ++a)
                                turn[c * 4 + a] = static_cast<float>(v[a]);
                        }
                    }
                    e.world = place_of({at[0], at[1], at[2]}, turn, el.scale);
                    map->effect_runs.push_back(std::move(e));
                } catch (const std::exception &x) {
                    khdays_log("kh2 map: %s's effect %zu not played (%s)", map->file.c_str(), i, x.what());
                }
            }
            map->effect_groups = groups;
        }
        // a KH1 room's, as its area loads (load_kh1_effects): at its place, its turn (x, then y, then z, as an
        // emitter's: every one started turns about one axis alone, so the order is not seen), its size and colour
        for (std::size_t i = 0; !map->kh1_effects_started && i < map->kh1_effects.size(); ++i) {
            const Kh1EffectStart &s = map->kh1_effects[i];
            if (s.script
                    ? map->script_effects == nullptr
                    : std::find(map->effects_off.begin(), map->effects_off.end(), s.element) != map->effects_off.end())
                continue;
            try {
                MapEffect e(s.script ? *map->script_effects : *map->effects, s.element, static_cast<std::uint32_t>(i));
                Mat turn = turn_xyz(s.turn[0], s.turn[1], s.turn[2]);
                for (std::size_t c = 0; c < 3; ++c) { // (KH1's axes the room's as KH2's: y and z the other way)
                    turn[c * 4 + 1] = -turn[c * 4 + 1];
                    turn[c * 4 + 2] = -turn[c * 4 + 2];
                }
                const auto [at, times] = effect_place(*map, s);
                // on a moved piece (`move_pieces`), turned with it as its place is (its shell, nm00_01's pumpkins)
                const MapPiece *piece = s.mover >= 0 && static_cast<std::size_t>(s.mover) < map->named.size()
                                            ? &map->named[static_cast<std::size_t>(s.mover)].piece
                                            : nullptr;
                if (piece != nullptr)
                    for (std::size_t c = 0; c < 3; ++c) {
                        const auto v = piece->move.turned({turn[c * 4], turn[c * 4 + 1], turn[c * 4 + 2]});
                        for (std::size_t a = 0; a < 3; ++a)
                            turn[c * 4 + a] = static_cast<float>(v[a]);
                    }
                khdays_log("kh2 map: %s: KH1 effect %zu (key %u, element %u) at %.3f %.3f %.3f, its z toward %.2f "
                           "%.2f %.2f, on moved piece %d%s",
                           map->file.c_str(), i, s.key, s.number, at[0] * kDaysPerKh2, at[1] * kDaysPerKh2,
                           at[2] * kDaysPerKh2, turn[8], turn[9], turn[10], s.mover,
                           s.placed ? " (kh1_effect_place)" : "");
                e.world = place_of(at, turn, {s.scale[0] * times, s.scale[1] * times, s.scale[2] * times});
                e.run.set_colour(s.colour);
                e.run.set_kh1(true); // KH1's one-sided models wound clockwise (kh2_effect.h)
                e.behind = s.behind;
                e.over = s.over;
                map->effect_runs.push_back(std::move(e));
            } catch (const std::exception &x) {
                khdays_log("kh2 map: %s's KH1 effect %zu not played (%s)", map->file.c_str(), i, x.what());
            }
        }
        map->kh1_effects_started = true;
    }

    // KH2's fog (dk::MapColor::setFog: kn::VU1Draw::setFogRange, setFogLimiter) on the map's draws, in place of the
    // room's DS fog; its distances in the renderer's w (the DS's 0x1000 one): a KH2 unit 0.01 of the room's, the
    // room's to the view's by its matrix's scale, the view's depth to w by the projection's
    const bool fogged = map->color.fog_on();
    if (fogged) {
        const float view_scale =
            std::sqrt(position[0] * position[0] + position[1] * position[1] + position[2] * position[2]);
        const float w_scale = std::fabs(projection[11]);
        // a lens narrower than KH2's cameras ever are fogs by how near it shows things, not how far its eye stands
        // (he04's Sora memory: the upper screen's shot from 1024 units with a long lens, past the fog's end); a view
        // without depth (orthographic) is not fogged. The narrowest lens fogged as it is (10 degrees) is assumed.
        const float lens = std::fabs(projection[5]) > kLongLens ? std::fabs(projection[5]) / kLongLens : 1.0F;
        const float w_per_kh2 = kDaysPerKh2 * view_scale * w_scale * 4096.0F * lens;
        const bool deep = w_scale > 1e-4F;
        if (!map->fog_said || (lens > 1.0F && !map->lens_said) || (!deep && !map->flat_said)) {
            map->fog_said = true;
            map->lens_said = map->lens_said || lens > 1.0F;
            map->flat_said = map->flat_said || !deep;
            khdays_log("kh2 map: %s fog in w: room to view %.4f, view depth to w %.4f, lens %.1f: %.1f a KH2 unit%s",
                       map->file.c_str(), static_cast<double>(view_scale), static_cast<double>(w_scale),
                       static_cast<double>(lens), static_cast<double>(w_per_kh2),
                       deep ? "" : " (a view without depth: not fogged)");
        }
        // (a KH1 room's near negated: the shader's KH1 curve, g3d_polygon.hlsli kh2_fogged)
        fog = {2.0F, // the whole world's: KH2 fogs its characters and effects too
               map->color.fog_near * w_per_kh2 * (map->kh1 && deep ? -1.0F : 1.0F),
               map->color.fog_far * w_per_kh2,
               deep ? map->color.fog_min : 0.0F,
               deep ? map->color.fog_max : 0.0F,
               static_cast<float>(map->color.fog_color[0]) / 255.0F,
               static_cast<float>(map->color.fog_color[1]) / 255.0F,
               static_cast<float>(map->color.fog_color[2]) / 255.0F};
        fog_frame = now;
    }
    // KH2's depth planes in the list's w: its near the area's, its far 4,000,000 (kn::Camera::init 0xda0e0;
    // g_FarHosei only in an event's or a gumi battle's camera), a KH2 unit's w the map's clip space's own (its w row's
    // length: the camera and the map's frame in it). The world's depth while a map is drawn is KH2's
    // (native3d.hlsl kh2_depth_at); a view without depth has none. A KH1 room's are KH1's (kh1_depth_planes)
    {
        const Mat clip = mul(projection, position);
        const float w_per_kh2 =
            kDaysPerKh2 * std::sqrt(clip[3] * clip[3] + clip[7] * clip[7] + clip[11] * clip[11]) * 4096.0F;
        const std::array<float, 2> planes =
            map->kh1 ? kh1_depth_planes() : std::array<float, 2>{kh2_near_of(map->file), 4000000.0F};
        if (w_per_kh2 > 0.0F && khdays_kh2_depth_line(clip.data(), planes[0] * w_per_kh2, planes[1] * w_per_kh2,
                                                      depth_planes.data()) != 0) {
            depth_frame = now;
            depth_kh1 = map->kh1;
        } else if (!map->depth_said) {
            map->depth_said = true;
            khdays_log("kh2 map: %s's view is not a perspective KH2's depth can follow: the world keeps Days's depth",
                       map->file.c_str());
        }
    }
    khdays_g3d_mod_kh2_fog(fogged ? 1 : 0);
    khdays_g3d_mod_kh2_map(1);
    Sender sender;
    sender.m = mul(projection, position);
    sender.view = position;
    // the room's attributes, its faces the triangle's; opaque (alpha 31): the map is the whole room, and the material
    // it is drawn in place of may fade on its own (tt08's in place of Days's sky, tt_08_1, which fades in over 60
    // game frames as the room is entered: the whole map with it)
    sender.attr = fogged ? material.attr & ~0x8000u : material.attr;
    sender.attr = (sender.attr & ~(31u << 16)) | (31u << 16);
    // modulated (the GS's TFX MODULATE: the picture times the vertex colour over 0x80), whatever the room's mode: a
    // toon or highlight room's would take its colours from Days's toon table
    sender.attr &= ~0x30u;
    // KH2 draws its background in its vertex colours alone (VU1CODE_BG: no lights), not the room material's lighting
    sender.light = {63.0F, 63.0F, 63.0F};
    sender.glow = map->glow;
    sender.cull = (khdays_host_graphics_flags() & KHDAYS_HOST_NO_CULLING) == 0 &&
                  khdays_g3d_mod_cull_sides(&sender.kx, &sender.ky) != 0;
    // KH2's ticks (60 a second) of the game's time: a game frame is two V-blanks or more (khdays_link_frame_seconds)
    if (map->ticks_frame == 0 || now < map->ticks_frame)
        map->ticks_frame = now;
    map->ticks += static_cast<double>(now - map->ticks_frame) * khdays_link_frame_seconds() * 60.0;
    map->ticks_frame = now;
    sender.ticks = map->ticks;

    if (khdays_kh2_cutscene() == 0)
        sender.shots |= kCutsceneOnly;
    // the `hide_shot` lines a cutscene's camera is in, its place taken into the map's by its draw's world undone
    if (!map->shots.empty() && khdays_kh2_cutscene() != 0 && drawn_eye_frame == now) {
        const Mat back = affine_inverse(begun_world);
        Corner eye;
        eye.x = back[0] * drawn_eye[0] + back[4] * drawn_eye[1] + back[8] * drawn_eye[2] + back[12];
        eye.y = back[1] * drawn_eye[0] + back[5] * drawn_eye[1] + back[9] * drawn_eye[2] + back[13];
        eye.z = back[2] * drawn_eye[0] + back[6] * drawn_eye[1] + back[10] * drawn_eye[2] + back[14];
        for (std::size_t k = 0; k < map->shots.size(); ++k)
            if (in_box(map->shots[k].camera, eye))
                sender.shots |= 1U << k;
    }

    // the effect keys of this map's alpha pass: the background's, then each sky's
    const std::uint64_t key =
        (static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(map)) * 0x9e3779b97f4a7c15ULL) | 1ULL;

    // the skies first, placed as the background is: dk::Map::create makes each at the origin, unturned, scale 1, and
    // dk::OctDrawFile::drawSkyObject draws it by that and the scene's camera (tt13's holds ground and cards a few
    // dozen units past its exits, not only a dome). KH2 draws a sky's opaque pass, then its alpha pass, its depth
    // written, before the map, which is tested against it (the HD build's Z clear clears nothing:
    // kn::send_VU1DRAW_CLEARZBUFFER): each pixel's depth its distance (KHDAYS_G3D_SKY_DISTANCE), as the map's far
    // pixels'. Sky 0 is never fogged: dk::Sky::Sky gives a sky of type 0 DrawParam flag 2, a fixed fog of 0xff
    // (none, kn::DrawParam::setPacket); sky 1 takes the map's
    Sender skies = sender;
    skies.cull = false;
    skies.sky = KHDAYS_G3D_SKY_DISTANCE;
    // a KH1 room's at the eye's x and z, y 0 (sub_140182190: the eye xmmword_14299BAE0), the second turned about y by
    // sky_turn a frame (KH1's y down: -that upright), turned then moved (sub_14019F4E0)
    const Mat eye_of = affine_inverse(position);
    for (std::size_t s = 0; s < map->skies.size(); ++s) {
        skies.key = key + 2 * (s + 1);
        if (map->kh1) {
            const double turn = s == 1 ? std::remainder(map->sky_turn * map->ticks, 2.0 * 3.14159265358979) : 0.0;
            Mat about = turn_xyz(0.0F, static_cast<float>(-turn), 0.0F);
            about[12] = eye_of[12];
            about[14] = eye_of[14];
            skies.m = mul(sender.m, about);
        }
        khdays_g3d_mod_kh2_fog(fogged && !map->kh1 && map->sky_names[s] != "SK0" ? 1 : 0);
        for (const Packet &p : map->skies[s])
            if (!p.alpha)
                skies.send(p);
        for (const Packet &p : map->skies[s])
            if (p.alpha)
                skies.send_alpha(p);
    }

    khdays_g3d_mod_kh2_fog(fogged ? 1 : 0);

    // the background by its draw entries: an entry of a group shown and not wholly past a side of the view drawn,
    // as KH2's dk::OctDrawFile::drawTree finds them (its box in KH2's world axes: the model's (x, -y, -z)); their
    // opaque packets then in the model's order, as kn::ModelBG draws its packets the found groups flag
    // (setDisplayFlag 0xf1f20, from drawTree's table): a decal after the wall it lies on (its Z test less or equal),
    // whichever entry the octree reaches first; the alpha pass's after all of them in KH2's order
    if (!map->mesh_tried && khdays_g3d_batches_on()) {
        map->mesh_tried = true;
        std::vector<KhdaysG3dMeshTriangle> mesh;
        for (const Packet &p : map->background) {
            map->mesh_first.push_back(static_cast<std::uint32_t>(mesh.size()));
            for (const Triangle &t : p.triangles) {
                KhdaysG3dMeshTriangle mt{};
                for (std::size_t c = 0; c < 3; ++c) {
                    const Corner &k = t.corners[c];
                    mt.corners[c] = {k.x, k.y, k.z, k.s, k.t, k.r, k.g, k.b, k.a, k.nx, k.ny, k.nz};
                }
                mt.bits = (t.two_sided ? KHDAYS_G3D_MESH_TWO_SIDED : 0U) | (t.bright ? KHDAYS_G3D_MESH_BRIGHT : 0U);
                mt.shots = t.shots;
                mesh.push_back(mt);
            }
        }
        map->mesh = khdays_g3d_mesh_add(mesh.data(), static_cast<std::int32_t>(mesh.size()));
        if (map->mesh == 0)
            map->mesh_first.clear();
    }
    const auto &entries = map->octree.entries;
    std::vector<char> &shown_entries = map->shown_entries;
    shown_entries.assign(entries.size(), 0);
    map->shadow_entries.assign(entries.size(), -1);
    constexpr int kUnlisted = -3, kLeftOut = -2;          // a packet's: in no entry, or its entry not drawn
    std::vector<int> &packet_shadow = map->packet_shadow; // else its entry's shadow entry (-1 none)
    packet_shadow.assign(map->background.size(), kUnlisted);
    for (std::size_t e = 0; e < entries.size(); ++e) {
        const kh2::DrawOctreeEntry &entry = entries[e];
        bool shown =
            entry.group < 0 || (entry.group < 64 && ((groups >> entry.group) & 1u) != 0); // (< 0: a KH1 object)
        if (shown && sender.cull) {
            unsigned past = 0xfu;
            for (int c = 0; c < 8 && past != 0; ++c) {
                const float x = entry.box[(c & 1) != 0 ? 3 : 0] * kDaysPerKh2;
                const float y = -entry.box[(c & 2) != 0 ? 4 : 1] * kDaysPerKh2;
                const float z = -entry.box[(c & 4) != 0 ? 5 : 2] * kDaysPerKh2;
                const Mat &m = sender.m;
                past &= past_sides(m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13],
                                   m[3] * x + m[7] * y + m[11] * z + m[15], sender.kx, sender.ky);
            }
            shown = past == 0;
        }
        if (!shown) {
            for (int p : entry.packets)
                packet_shadow[static_cast<std::size_t>(p)] = kLeftOut;
            continue;
        }
        shown_entries[e] = 1;
        float corners[8][4];
        for (int c = 0; c < 8; ++c) {
            const float x = entry.box[(c & 1) != 0 ? 3 : 0] * kDaysPerKh2;
            const float y = -entry.box[(c & 2) != 0 ? 4 : 1] * kDaysPerKh2;
            const float z = -entry.box[(c & 4) != 0 ? 5 : 2] * kDaysPerKh2;
            for (int r = 0; r < 4; ++r)
                corners[c][r] = sender.m[r] * x + sender.m[4 + r] * y + sender.m[8 + r] * z + sender.m[12 + r];
        }
        const int shadow_entry = khdays_shadow_entry(entry.floor, corners);
        map->shadow_entries[e] = shadow_entry;
        for (int p : entry.packets)
            packet_shadow[static_cast<std::size_t>(p)] = shadow_entry;
    }
    for (std::size_t p = 0; p < map->background.size(); ++p) {
        const Packet &packet = map->background[p];
        if (packet.alpha || packet_shadow[p] == kUnlisted)
            continue;
        if (packet_shadow[p] == kLeftOut) {
            sender.skip(static_cast<std::uint32_t>(packet.triangles.size()));
            continue;
        }
        khdays_shadow_entry_again(packet.no_shadow ? -1 : packet_shadow[p]);
        if (!sender.send_batch(map->mesh, map->mesh_first.empty() ? 0U : map->mesh_first[p], packet))
            sender.send(packet);
    }
    khdays_shadow_entry_end();
    khdays_shadow_set_level_at(shadow_level_at);
    khdays_shadow_set_light_alpha_of(shadow_light_alpha_of);
    // (KH1's shadow box, sub_1402BDA80: down to its body's height, Sora's CLS 80, under the floor beneath it)
    khdays_shadow_set_depth(map->kh1 ? 0.8F : 0.0F);

    // KH2's spot (dk::Octree::calcSpotSize, dk::OctDrawFile::drawOneObject, dk::SpotBlend): outside an event, a piece
    // flagged a spot whose origin is nearer the view than the player's feet is drawn translucent about the player, in
    // a square 1.6 times the player's 2 metres on screen, its top a quarter of it over the head, KH2's mask over it
    // (shaders/g3d_polygon.hlsli kh2_spot_alpha); the player's place taken into the map's by its draw's world undone
    float player_w = 0.0F;
    std::array<float, 4> spot_now{};
    if (float at[3]; khdays_kh2_cutscene() == 0 && khdays_link_position(at) != 0) {
        // the feet in the map's space, and 2 metres over them there (KH2's 200 units, calcSpotSize's)
        const Mat back = affine_inverse(begun_world);
        std::array<float, 3> feet{};
        for (std::size_t r = 0; r < 3; ++r)
            feet[r] = back[r] * at[0] + back[4 + r] * at[1] + back[8 + r] * at[2] + back[12 + r];
        const auto clip = [&](float x, float y, float z) {
            std::array<float, 4> c{};
            for (std::size_t r = 0; r < 4; ++r)
                c[r] = sender.m[r] * x + sender.m[4 + r] * y + sender.m[8 + r] * z + sender.m[12 + r];
            return c;
        };
        const std::array<float, 4> f = clip(feet[0], feet[1], feet[2]);
        const std::array<float, 4> h = clip(feet[0], feet[1] + 200.0F * kDaysPerKh2, feet[2]);
        if (f[3] > 0.0F && h[3] > 0.0F) {
            // the DS's pixels (the viewport the whole screen, y down)
            const float fx = (f[0] / f[3] + 1.0F) * 128.0F, fy = (1.0F - f[1] / f[3]) * 96.0F;
            const float hy = (1.0F - h[1] / h[3]) * 96.0F;
            const float tall = fy - hy;
            if (tall > 0.0F) {
                player_w = f[3];
                spot_now = {fx, hy + 0.4F * tall, 0.8F * tall, 0.8F * tall};
            }
        }
    }
    bool any_spotted = false;
    // the spot's place among KH2's effects: its nearest piece's depth (dk::OctDrawFile::drawSpot 0xac4a8 writes each
    // spotted piece's calcObjZ into its SpotBlend's key as drawObjectAll goes far to near, so the nearest's stays)
    float spot_order = player_w;
    for (const PiecePlace &place : map->places)
        if (place.spot && player_w > 0.0F && place.group >= 0 && place.group < 64 &&
            ((groups >> place.group) & 1U) != 0)
            spot_order = std::min(spot_order, mul(sender.m, place.place)[15]);

    // the pieces (BOB) in their places, posed by their motions (kn::ModelObj: dk::ObjEntry), after the background
    std::vector<std::vector<Mat>> &posed_bones = map->posed_bones;
    posed_bones.resize(map->places.size());
    for (std::size_t r = 0; r < map->places.size(); ++r) {
        PiecePlace &place = map->places[r];
        place.spotted = false;
        // (its group's hidden: its polygons counted, not made)
        if (place.kh1 == nullptr && (place.group < 0 || place.group >= 64 || ((groups >> place.group) & 1U) == 0)) {
            sender.skip(map->pieces[static_cast<std::size_t>(place.piece)].opaque_triangles);
            continue;
        }
        const std::vector<kh2::Mat4> *joints = &place.rest;
        if (place.kh1 != nullptr) {
            try {
                kh1_joints(*place.kh1, place.kh1->held >= 0.0F ? place.kh1->held : map->ticks, place.rest);
            } catch (const std::exception &e) {
                khdays_log("kh2 map: %s: KH1 object %s not posed (%s)", map->file.c_str(),
                           place.kh1->actor.name.c_str(), e.what());
                place.kh1 = nullptr;
            }
        } else if (place.motion != nullptr) {
            const kh2::Mat4 identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            place.player->evaluate(*place.motion, motion_time(*place.motion, map->ticks + place.start_ticks), identity,
                                   nullptr);
            joints = &place.player->joints();
        }
        std::vector<Mat> &bones = posed_bones[r];
        bones.resize(joints->size());
        for (std::size_t j = 0; j < joints->size(); ++j)
            bones[j] = mul(place.place, (*joints)[j]);
        if (bones.empty())
            bones.push_back(place.place);
        const Piece &piece = map->pieces[static_cast<std::size_t>(place.piece)];
        // seen through about the player (row flag 1): its origin's depth, calcObjZ's, nearer than the feet's
        place.spotted = place.spot && player_w > 0.0F && mul(sender.m, place.place)[15] < player_w;
        if (place.spotted && !map->spot_said) {
            map->spot_said = true;
            khdays_log("kh2 map: %s: placement %zu seen through about the player (KH2's spot), at %.1f %.1f, half "
                       "%.1f DS pixels",
                       map->file.c_str(), r, static_cast<double>(spot_now[0]), static_cast<double>(spot_now[1]),
                       static_cast<double>(spot_now[2]));
        }
        any_spotted = any_spotted || place.spotted;
        khdays_g3d_mod_kh2_spot(place.spotted ? 1 : 0, spot_order);
        // (lit by its place's colour: row flag 2)
        const std::array<float, 3> light = sender.light;
        for (std::size_t k = 0; k < 3; ++k)
            sender.light[k] = light[k] * place.light[k];
        // (a `hang_piece` as solid as its shape, by the DS's own alpha: its glare then fades with it, and it keeps its
        // depth (bit 11), so that what lies behind it stays hidden, the heart's glow)
        const std::uint32_t solid = sender.attr;
        const float opacity = place.hung < 0 ? 1.0F : map->hung[static_cast<std::size_t>(place.hung)].opacity;
        if (opacity < 1.0F)
            sender.attr =
                (solid & ~(31u << 16)) | (static_cast<std::uint32_t>(std::lround(opacity * 31.0F)) << 16) | 0x800u;
        if (opacity <= 0.0F)
            sender.skip(piece.opaque_triangles);
        for (const Packet &p : piece.packets)
            if (!p.alpha && opacity > 0.0F) {
                pose_packet(p, bones, place.mirrored, map->posed);
                sender.send(map->posed);
            }
        sender.flush_skips();
        sender.attr = solid;
        sender.light = light;
        khdays_g3d_mod_kh2_spot(0, 0.0F);
    }
    if (any_spotted) {
        spot = spot_now;
        spot_frame = now;
    }

    // the lift's objects (`ride_object`), while its ride runs between their `from` and `until`: each its motion's
    // start to end over its `play` span (held before and after), faded in from its `from` and out once gone
    for (RideObject &o : map->ride_objects) {
        const bool on =
            riding && !o.piece.packets.empty() && ride_ticks >= o.from && (o.until < 0.0F || ride_ticks < o.until);
        if (on)
            o.gone_at = -1.0;
        else if (o.on && o.fade_out > 0.0F) {
            o.gone_at = map->ticks;
            o.gone_from = o.opacity;
        }
        if (map->ride_now <= 0.0F)
            o.gone_at = -1.0; // (the ride back at its start)
        o.on = on;
        const double gone = map->ticks - o.gone_at;
        o.opacity = on ? (o.fade > 0.0F ? std::fmin(1.0F, (ride_ticks - o.from) / o.fade) : 1.0F)
                    : o.gone_at >= 0.0 && gone < o.fade_out
                        ? o.gone_from * static_cast<float>(1.0 - gone / static_cast<double>(o.fade_out))
                        : 0.0F;
    }
    for (RideObject &o : map->ride_objects) {
        if (o.opacity <= 0.0F)
            continue;
        const float p0 = o.play_from >= 0.0F ? o.play_from : o.from;
        const float p1 = o.play_until >= 0.0F ? o.play_until
                         : o.until >= 0.0F    ? o.until
                                              : (map->ride_length > 0.0F ? map->ride_length : ride_length);
        const float length =
            !o.piece.motions.empty() && o.piece.motions[0] != nullptr ? o.piece.motions[0]->length_ticks() : 0.0F;
        pose_ride_object(o,
                         p1 > p0 ? length * std::fmin(1.0F, std::fmax(0.0F, (ride_ticks - p0) / (p1 - p0))) : length);
        const std::uint32_t attr = sender.attr;
        if (o.opacity < 1.0F) {
            const auto alpha = static_cast<std::uint32_t>(std::fmax(1.0F, std::round(31.0F * o.opacity)));
            sender.attr = (attr & ~(31u << 16)) | (alpha << 16);
        }
        for (const Packet &p : o.piece.packets)
            if (!p.alpha && (o.hide_part < 0 || p.part != o.hide_part)) {
                pose_packet(p, o.bones, false, map->posed);
                sender.send(map->posed);
            }
        sender.attr = attr;
    }
    sender.flush_skips();

    sender.key = key;
    // (in its entry's shadows, as KH2 draws a shadow over the alpha parts too: kn::ModelObj::drawShadow_ 0x124178)
    for (int p : map->alpha_packets) {
        const std::size_t e = map->packet_entry[static_cast<std::size_t>(p)];
        const Packet &packet = map->background[static_cast<std::size_t>(p)];
        if (shown_entries[e] != 0) {
            khdays_shadow_entry_again(packet.no_shadow ? -1 : map->shadow_entries[e]);
            if (!map->reflected.empty() && packet.texture == map->reflect_texture) {
                // (`reflect`: the water laid twice, the mirrored shapes between: solid, its surface over them)
                Sender water = sender;
                water.key = key + 0x2000U;
                water.opacity = sender.opacity * map->reflect_over[0];
                if (water.opacity > 0.0F)
                    water.send_alpha(packet);
                water.opacity = 1.0F;
                water.key = key + 0x3000U;
                for (const Packet &under : map->reflected)
                    water.send_alpha(under, KHDAYS_G3D_EFFECT_DEPTH_WRITE); // (solid: the near before the far)
                water.key = sender.key;
                water.opacity = sender.opacity * map->reflect_over[1];
                water.send_alpha(packet);
                continue;
            }
            sender.send_alpha(packet);
        }
    }
    khdays_shadow_entry_end();
    for (std::size_t r = 0; r < map->places.size(); ++r) {
        const PiecePlace &place = map->places[r];
        if (place.kh1 == nullptr && (place.group < 0 || place.group >= 64 || ((groups >> place.group) & 1U) == 0))
            continue;
        const std::array<float, 3> light = sender.light;
        for (std::size_t k = 0; k < 3; ++k)
            sender.light[k] = light[k] * place.light[k];
        sender.key = key + 2 * (map->skies.size() + 1 + r);
        khdays_g3d_mod_kh2_spot(place.spotted ? 1 : 0, spot_order);
        const float opacity = place.hung < 0 ? 1.0F : map->hung[static_cast<std::size_t>(place.hung)].opacity;
        sender.opacity = opacity;
        for (const Packet &p : map->pieces[static_cast<std::size_t>(place.piece)].packets)
            if (p.alpha && opacity > 0.0F) {
                pose_packet(p, posed_bones[r], place.mirrored, map->posed);
                sender.send_alpha(map->posed);
            }
        sender.opacity = 1.0F;
        khdays_g3d_mod_kh2_spot(0, 0.0F);
        sender.light = light;
    }
    for (std::size_t k = 0; k < map->ride_objects.size(); ++k) {
        const RideObject &o = map->ride_objects[k];
        if (o.opacity <= 0.0F)
            continue;
        sender.key = key + 2 * (map->skies.size() + 1 + map->places.size() + k);
        sender.opacity = o.opacity;
        for (const Packet &p : o.piece.packets)
            if (p.alpha && (o.hide_part < 0 || p.part != o.hide_part)) {
                pose_packet(p, o.bones, false, map->posed);
                sender.send_alpha(map->posed);
            }
        sender.opacity = 1.0F;
    }

    // the game's shapes the map draws itself (`keep ... dark`, `tex`, `tint`), where the game has them
    for (std::size_t i = 0; i < map->marks.size(); ++i) {
        const MapMark &mark = map->marks[i];
        Mat move{};
        kept_move(mark.shift, move);
        Sender marked = sender;
        marked.view = mul(begun_game, move);
        marked.m = mul(projection, marked.view);
        marked.key = key + 0x1000U + i;
        if (mark.packet.alpha) {
            marked.send_alpha(mark.packet);
        } else {
            marked.send(mark.packet);
            marked.flush_skips();
        }
    }

    khdays_g3d_mod_kh2_map(0); // (its effects are KH2 effects, tested as theirs)

    // the map's effects, run for the game's frames on the room's camera (the KH2 effects' own: kh2_fx_play.h)
    if (!map->effect_runs.empty()) {
        fx::Matrix view{}, proj{};
        std::copy(position.begin(), position.end(), view.begin()); // (column vectors' memory: row vectors')
        std::copy(projection.begin(), projection.end(), proj.begin());
        kh2::EffectCamera camera = khdays::kh2_effects::weapon_camera(view, proj, kDaysPerKh2);
        // the view's scale (the room model's, a `map_frame`'s) moved into each effect's world: KH2's view has none,
        // and the pieces it draws facing the screen (the sun, a lens flare) take the view's place of their source
        // but not its scale, so they were drawn that much smaller or larger than the map about them
        std::array<float, 3> scale{};
        for (std::size_t r = 0; r < 3; ++r) {
            const float *row = &camera.view[r * 4];
            scale[r] = std::sqrt(row[0] * row[0] + row[1] * row[1] + row[2] * row[2]);
            if (scale[r] <= 0.0F)
                scale[r] = 1.0F;
            for (std::size_t c = 0; c < 3; ++c)
                camera.view[r * 4 + c] /= scale[r];
        }
        if (!map->effect_scale_said) {
            map->effect_scale_said = true;
            khdays_log("kh2 map: %s's effects drawn at %.4f %.4f %.4f times KH2's size (the view's scale)",
                       map->file.c_str(), static_cast<double>(scale[0]), static_cast<double>(scale[1]),
                       static_cast<double>(scale[2]));
        }
        // KH2 tests a flare against its depth buffer: the card tests it against the frame's (gpu_raster3d.c
        // test_flares), its answer a frame or more later, kept by the run and line; until it comes (or without the
        // card), against the map's own opaque triangles here
        std::uint32_t run = 0;
        camera.seen = [&](std::uint32_t line, const std::array<float, 3> &at, float half_x, float half_y) {
            const std::uint32_t key = 0x464c0000U | (run & 0xffU) << 8 | (line & 0xffU);
            const fx::Matrix &p = camera.projection; // (row vectors: Days's clip space, effects' `units` 1 here)
            float centre[4];
            for (std::size_t j = 0; j < 4; ++j)
                centre[j] = at[0] * p[j] + at[1] * p[4 + j] + at[2] * p[8 + j] + p[12 + j];
            khdays_g3d_flare_test(key, centre, half_x * p[0], half_y * p[5]);
            float seen = 0.0F;
            return khdays_host_flare_seen(key, &seen) ? seen : flare_seen(*map, camera.view, scale, at, half_x, half_y);
        };
        for (MapEffect &e : map->effect_runs) {
            if (e.wait > 0.0F) { // (a KH1 step's later splash: not its turn yet)
                const unsigned frame = khdays_link_frame();
                e.wait -= static_cast<float>(2.0 * fx::steps_per_frame() * (frame - e.waited));
                e.waited = frame;
                if (e.wait > 0.0F)
                    continue;
            }
            run = static_cast<std::uint32_t>(&e - map->effect_runs.data());
            // a record with flag 8 takes the map's light colour under it each frame, with 0x10 alone that colour's
            // grey (ryj::PAX::MANAGER::exec 0x2b7948, set_bg_color 0x2b6c20: dk::Octree::getColorInfo down from its
            // place, its point lights not read here); one bound to an object (flag 1) its object's: none on a map
            if (const kh2::EffectElement &el = e.file->elements()[e.element];
                el.has_record && (el.flags & 1U) == 0 && (el.flags & 0x18U) != 0) {
                // (from 1 cm over its place: a step's place is its floor's, which a colour face may lie on)
                const int index = color_index_at(*map, {e.world[12], e.world[13] + 1.0F, e.world[14]});
                const kh2::Rgba &c = map->color.on_colors[static_cast<std::size_t>(index)];
                std::array<float, 4> colour{c[0] / 128.0F, c[1] / 128.0F, c[2] / 128.0F, 1.0F};
                if ((el.flags & 8U) == 0) // (KH2's grey: 0.30 r + 0.59 g + 0.11 b)
                    colour[0] = colour[1] = colour[2] = 0.30F * colour[0] + 0.59F * colour[1] + 0.11F * colour[2];
                e.run.set_colour(colour);
            }
            camera.world = e.world;
            for (std::size_t r = 0; r < 3; ++r)
                for (std::size_t c = 0; c < 3; ++c)
                    camera.world[r * 4 + c] *= scale[c];
            for (std::size_t c = 0; c < 3; ++c)
                camera.world[12 + c] *= scale[c];
            fx::advance(e.run, e.clock, camera, e.draws);
            if (e.run.done())
                e.draws.clear();
            if (e.behind)
                for (kh2::EffectDraw &d : e.draws)
                    d.priority = khdays::kh2_fx::kBehindPriority;
            if (e.over)
                for (kh2::EffectDraw &d : e.draws)
                    d.depth_test = d.depth_only;
            // (weapon_camera's clip space is Days's already: scaled again, their w put them in front of the far walls)
            fx::submit(*e.file, e.file->elements()[e.element].block, e.draws, 1.0F, false);
            // (a KH1 room's effects once each, where their first corner lies on the screen: aw00_02's lamp flames are
            // drawn offline and placed at the lamps, yet the user sees none)
            if (map->kh1 && run < 64 && ((map->kh1_effects_said >> run) & 1U) == 0 && !e.draws.empty()) {
                map->kh1_effects_said |= std::uint64_t{1} << run;
                std::size_t corners = 0;
                const kh2::EffectVertex *first = nullptr;
                for (const kh2::EffectDraw &d : e.draws) {
                    corners += d.triangles.size();
                    if (first == nullptr && !d.triangles.empty())
                        first = &d.triangles.front();
                }
                const float w = first != nullptr && first->w != 0.0F ? first->w : 1.0F;
                khdays_log(
                    "kh2 map: %s's effect run %u (element %zu) drawn: %zu draws, %zu triangles, its first corner "
                    "at %.3f %.3f on the screen, z/w %.5f, w %.4f, alpha %.2f, at %.1f %.1f %.1f",
                    map->file.c_str(), run, e.element, e.draws.size(), corners / 3,
                    first ? static_cast<double>(first->x / w) : 0.0, first ? static_cast<double>(first->y / w) : 0.0,
                    first ? static_cast<double>(first->z / w) : 0.0, static_cast<double>(w),
                    first ? static_cast<double>(first->a) : 0.0, static_cast<double>(e.world[12]),
                    static_cast<double>(e.world[13]), static_cast<double>(e.world[14]));
            }
        }
        map->effect_runs.erase(std::remove_if(map->effect_runs.begin(), map->effect_runs.end(),
                                              [](const MapEffect &e) { return e.run.done(); }),
                               map->effect_runs.end());
    }
    khdays_g3d_mod_kh2_fog(0);
    khdays_g3d_mod_kh2_map(0);
}

} // namespace khdays::kh2_map

extern "C" int khdays_kh2_map_glow(void)
{
    using namespace khdays::kh2_map;
    return lit_map != nullptr && lit_map->glow && map_frame != 0 && khdays_link_frame() - map_frame <= 1U ? 1 : 0;
}

extern "C" int khdays_kh2_map_cutscene_room(float out[16])
{
    using namespace khdays::kh2_map;
    if (cutscene_room_frame == 0 || khdays_link_frame() - cutscene_room_frame > 1U || khdays_kh2_cutscene() == 0)
        return 0;
    std::copy(cutscene_room.begin(), cutscene_room.end(), out);
    return 1;
}

extern "C" int khdays_kh2_map_spot(float out[4])
{
    using namespace khdays::kh2_map;
    if (spot_frame == 0 || khdays_link_frame() - spot_frame > 1U)
        return 0;
    std::copy(spot.begin(), spot.end(), out);
    return 1;
}

extern "C" int khdays_kh2_map_depth(float out[4])
{
    using namespace khdays::kh2_map;
    if (depth_frame == 0 || khdays_link_frame() - depth_frame > 1U)
        return 0;
    std::copy(depth_planes.begin(), depth_planes.end(), out);
    return depth_kh1 ? 2 : 1;
}

extern "C" int khdays_kh2_map_fog(float out[8])
{
    using namespace khdays::kh2_map;
    if (fog_frame == 0 || khdays_link_frame() - fog_frame > 1U)
        return 0;
    std::copy(fog.begin(), fog.end(), out);
    return 1;
}
