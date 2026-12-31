// The game's objects while a map is drawn: props drawn as a map's parts, those shifted, tinted or worn, shapes kept.
#include "drawing.h"
#include "geometry.h"
#include "loading.h"
#include "map.h"
#include "sender.h"
#include "../kh2_collision.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "../../mods/names.h"

extern "C" {
#include "../../../gfx/character_shadow.h"
#include "../../../host/app/host.h"
#include "../../../host/app/hud_settings.h"
#include "../../core/session_log.h"
#include "../../mods/textures.h"
#include "../../scripts/game_link.h"
}

namespace khdays::kh2_map {

// A prop's `kh1_play` objects posed by their motions at the game's time (as draw() poses the room's pieces): each
// place's bones in map.posed_bones, none for a place that could not be posed
static void pose_prop_objects(Map &map)
{
    const unsigned now = khdays_link_frame();
    if (map.ticks_frame == 0 || now < map.ticks_frame)
        map.ticks_frame = now;
    map.ticks += static_cast<double>(now - map.ticks_frame) * khdays_link_frame_seconds() * 60.0;
    map.ticks_frame = now;
    map.posed_bones.resize(map.places.size());
    for (std::size_t r = 0; r < map.places.size(); ++r) {
        PiecePlace &place = map.places[r];
        std::vector<Mat> &bones = map.posed_bones[r];
        bones.clear();
        if (place.kh1 == nullptr)
            continue;
        double ticks = place.kh1->held >= 0.0F ? place.kh1->held : map.ticks;
        if (const auto follow = map.kh1_follow.find(place.kh1->actor.name);
            follow != map.kh1_follow.end() && map.clip_frame >= 0.0F)
            if (const auto clip = follow->second.find(map.clip_now); clip != follow->second.end()) {
                const std::vector<float> &frames = clip->second;
                const float at = std::fmin(map.clip_frame, static_cast<float>(frames.size() - 1));
                const auto i = static_cast<std::size_t>(at);
                const float t = at - static_cast<float>(i), next = frames[std::min(i + 1, frames.size() - 1)];
                ticks = frames[i] + (next - frames[i]) * t;
            }
        try {
            kh1_joints(*place.kh1, ticks, place.rest);
        } catch (const std::exception &e) {
            khdays_log("kh2 map: %s: KH1 object %s not posed (%s)", map.file.c_str(), place.kh1->actor.name.c_str(),
                       e.what());
            place.kh1 = nullptr;
            continue;
        }
        for (const kh2::Mat4 &joint : place.rest)
            bones.push_back(mul(place.place, joint));
    }
}

// The map the room is drawn as now (this frame or the last); null in a room of Days's own
static const Map *room_now()
{
    return map_frame != 0 && khdays_link_frame() - map_frame <= 1U ? lit_map : nullptr;
}

// The colour a character is drawn in where a `kh1_actor` stands (its place's origin, in the world as the model's draw
// puts it): in a KH1 room KH1's (`light`), else Days's; white with none; each change said in the session log
static std::array<float, 3> ground_light(Map &map, std::size_t r, const Mat &world, const std::vector<Packet> &posed)
{
    // (where it is drawn: its posed corners' middle, the position's space into the world; its place in the settings
    // turned by a swung leaf's matrix fell 6 units off, over another room's ground)
    double mid[3]{}, n = 0.0;
    for (const Packet &pk : posed)
        for (const Triangle &t : pk.triangles)
            for (const Corner &c : t.corners)
                mid[0] += c.x, mid[1] += c.y, mid[2] += c.z, n += 1.0;
    if (n <= 0.0) {
        const Mat &p = map.places[r].place;
        mid[0] = p[12], mid[1] = p[13], mid[2] = p[14], n = 1.0;
    }
    double at[3];
    for (std::size_t k = 0; k < 3; ++k)
        at[k] = (world[k] * mid[0] + world[4 + k] * mid[1] + world[8 + k] * mid[2]) / n + world[12 + k];
    float rgb[3] = {1.0F, 1.0F, 1.0F};
    bool found = false;
    if (const Map *in = room_now(); in != nullptr && in->kh1) { // (its characters' own colour, as light() gives it)
        const Mat back = affine_inverse(room_world);
        std::array<float, 3> q{};
        for (std::size_t k = 0; k < 3; ++k)
            q[k] = static_cast<float>(back[k] * at[0] + back[4 + k] * at[1] + back[8 + k] * at[2] + back[12 + k]) /
                   kDaysPerKh2;
        const int under = standing_colour(*in, {q[0], q[1] + 100.0F, q[2]});
        found = under >= 0;
        for (std::size_t k = 0; found && k < 3; ++k)
            rgb[k] = static_cast<float>(in->color.on_colors[static_cast<std::size_t>(under)][k]) / 128.0F;
    } else {
        found = khdays::kh2_collision::ground_colour_under(at, rgb);
    }
    std::array<float, 3> &said = map.places[r].ground_said;
    if (std::fabs(said[0] - rgb[0]) + std::fabs(said[1] - rgb[1]) + std::fabs(said[2] - rgb[2]) > 1e-3F) {
        said = {rgb[0], rgb[1], rgb[2]};
        khdays_log("kh2 map: %s's KH1 actor at %.2f %.2f %.2f drawn in %.2f %.2f %.2f (%s)", map.file.c_str(), at[0],
                   at[1], at[2], static_cast<double>(rgb[0]), static_cast<double>(rgb[1]), static_cast<double>(rgb[2]),
                   found ? "its ground's colour" : "no ground under it: white");
    }
    return {rgb[0], rgb[1], rgb[2]};
}

// A `kh1_actor`'s posed packets lit as a character standing where it is: its colours times `ground`, all KH1 does (its
// default light lights none: flags 7, sub_14029E5C0). Outside a KH1 room as Days does: when the model drawing it
// lights its material, the game's lights on its normals as the port lights a replacement character (models.cpp:
// khdays_g3d_light, smooth over the corners at one place, turned into the vector matrix's space by `view`).
static void light_actor(std::vector<Packet> &posed, const Mat &view, const KhdaysG3dMaterial &material,
                        const std::array<float, 3> &ground)
{
    const Map *in = room_now();
    if ((material.attr & 0xfu) == 0 || (in != nullptr && in->kh1)) { // (KH1's: that colour alone)
        for (Packet &p : posed)
            for (Triangle &t : p.triangles)
                for (Corner &k : t.corners) {
                    k.r *= ground[0];
                    k.g *= ground[1];
                    k.b *= ground[2];
                }
        return;
    }
    const KhdaysG3dMaterial *m = &material;
    const auto key = [](const Corner &c) {
        return (static_cast<std::uint64_t>(std::lround(c.x * 4096.0F)) & 0x1fffffU) |
               ((static_cast<std::uint64_t>(std::lround(c.y * 4096.0F)) & 0x1fffffU) << 21) |
               ((static_cast<std::uint64_t>(std::lround(c.z * 4096.0F)) & 0x1fffffU) << 42);
    };
    std::unordered_map<std::uint64_t, std::array<float, 3>> normals;
    std::array<double, 3> middle{};
    std::size_t corners = 0;
    for (const Packet &p : posed)
        for (const Triangle &t : p.triangles)
            for (const Corner &c : t.corners) {
                middle[0] += c.x;
                middle[1] += c.y;
                middle[2] += c.z;
                ++corners;
            }
    if (corners == 0)
        return;
    for (double &v : middle)
        v /= static_cast<double>(corners);
    // (its corners' order: the normals made to face out of the model, its triangles' faces from its middle on the
    // whole)
    double outward = 0.0;
    for (const Packet &p : posed)
        for (const Triangle &t : p.triangles) {
            const Corner &a = t.corners[0], &b = t.corners[1], &c = t.corners[2];
            const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
            const std::array<float, 3> n{uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx}; // (area times 2)
            outward += n[0] * ((a.x + b.x + c.x) / 3.0 - middle[0]) + n[1] * ((a.y + b.y + c.y) / 3.0 - middle[1]) +
                       n[2] * ((a.z + b.z + c.z) / 3.0 - middle[2]);
            for (const Corner &k : t.corners) {
                std::array<float, 3> &sum = normals[key(k)];
                for (std::size_t i = 0; i < 3; ++i)
                    sum[i] += n[i];
            }
        }
    const float sign = outward < 0.0 ? -1.0F : 1.0F;
    for (Packet &p : posed)
        for (Triangle &t : p.triangles)
            for (Corner &k : t.corners) {
                const std::array<float, 3> &n = normals[key(k)];
                float v[3];
                for (int r = 0; r < 3; ++r)
                    v[r] = sign *
                           (view[static_cast<std::size_t>(r)] * n[0] + view[static_cast<std::size_t>(4 + r)] * n[1] +
                            view[static_cast<std::size_t>(8 + r)] * n[2]);
                const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                float rgb[3] = {63.0F, 63.0F, 63.0F};
                if (len > 1e-12F) {
                    for (float &x : v)
                        x /= len;
                    khdays_g3d_light(m, v, rgb);
                }
                k.r *= ground[0] * rgb[0] / 63.0F;
                k.g *= ground[1] * rgb[1] / 63.0F;
                k.b *= ground[2] * rgb[2] / 63.0F;
            }
}

// A `prop` drawn: its part of the map by the game object's own matrix, as the map's own triangles are drawn (KH2's
// vertex colours alone, the room's fog), its polygons see-through as the game's material has them
void draw_prop(Map &map, const KhdaysG3dMaterial &material)
{
    pose_prop_objects(map);
    for (const auto &[name, eyes] : map.kh1_eyes) // (`kh1_eyes`: the face the game model's eyes show; kept on none)
        for (const auto &[texture, picture] : eyes.pictures)
            if (texture == map.eyes_now && picture >= 0 && eyes.piece >= 0)
                for (const std::size_t p : eyes.packets)
                    map.pieces[static_cast<std::size_t>(eyes.piece)].packets[p].replacement = picture;
    // (`room *` in a room of Days's own: its fog and its depth test, not those of the map drawn before it)
    const Map *in = room_now();
    const bool fogged = in != nullptr && in->color.fog_on();
    khdays_g3d_mod_kh2_fog(fogged ? 1 : 0);
    khdays_g3d_mod_kh2_map(in != nullptr ? 1 : 0);
    Sender sender;
    sender.m = mul(projection, position);
    sender.view = position;
    sender.attr = (fogged ? material.attr & ~0x8000u : material.attr) & ~0x30u;
    sender.glow = in != nullptr && in->glow;
    sender.ticks = map.ticks;
    sender.cull = (khdays_host_graphics_flags() & KHDAYS_HOST_NO_CULLING) == 0 &&
                  khdays_g3d_mod_cull_sides(&sender.kx, &sender.ky) != 0;
    // (`while`: the faces of the texture the game model shows now, one of theirs, else the first's)
    const std::string &shown =
        std::any_of(map.background.begin(), map.background.end(),
                    [&](const Packet &p) { return !p.during.empty() && p.during == map.eyes_now; })
            ? map.eyes_now
            : map.prop_first;
    // (`on <shape>`: where the game has that shape now, a coffin's lid pushed back)
    const auto send_on = [&](const Packet &p, const auto &send) {
        if (p.on >= 0 && !map.prop_shapes[static_cast<std::size_t>(p.on)].seen)
            return;
        const Mat &at = p.on < 0 ? position : map.prop_shapes[static_cast<std::size_t>(p.on)].now;
        sender.m = mul(projection, at);
        sender.view = at;
        send(p);
    };
    for (const Packet &p : map.background)
        if (!p.alpha && (p.during.empty() || p.during == shown))
            send_on(p, [&](const Packet &q) { sender.send(q); });
    sender.m = mul(projection, position);
    sender.view = position;
    // a `kh1_actor` object casts KH2's shadow of its own, its owner the map's and its place's (out of the DS's RAM)
    const auto own_shadow = [&](std::size_t r, bool begin) {
        if (!map.places[r].actor)
            return;
        const std::uintptr_t owner =
            0xfe000000U | ((reinterpret_cast<std::uintptr_t>(&map) >> 4) & 0xfff0U) | (r & 15U);
        if (begin) {
            // its last list's shadow told as it changes (drawn or not, its receivers, strength): the first 200
            static int told;
            static std::map<std::uintptr_t, std::array<int, 3>> said;
            if (const KhdaysShadowOutcome *o = khdays_shadow_outcome(owner); o != nullptr && told < 200) {
                const std::array<int, 3> now{o->outcome, o->receivers, static_cast<int>(o->alpha * 8.0F)};
                if (said[owner] != now) {
                    said[owner] = now;
                    ++told;
                    khdays_log("kh2 map: %s's KH1 actor %zu shadow: outcome %d, %d sources, %d receivers, alpha %.3f, "
                               "%.3f over its ground, band %.3f..%.3f (list %u of %u)",
                               map.file.c_str(), r, o->outcome, o->sources, o->receivers, o->alpha, o->height,
                               o->band_lo, o->band_hi, o->list, khdays_shadow_lists_finished());
                }
            }
            khdays_shadow_own_begin(owner, khdays_character_shadows_enabled());
        } else
            khdays_shadow_own_end();
    };
    const Mat world = mul(draw_to_world(), position);
    const std::array<float, 3> material_light = sender.light;
    map.actor_posed.resize(map.places.size());
    for (std::size_t r = 0; r < map.places.size(); ++r) {
        const auto &packets = map.pieces[static_cast<std::size_t>(map.places[r].piece)].packets;
        if (map.posed_bones[r].empty())
            continue;
        own_shadow(r, true);
        if (map.places[r].actor) { // (lit whole, both passes: its normals over all its packets)
            std::vector<Packet> &posed = map.actor_posed[r];
            posed.resize(packets.size());
            for (std::size_t k = 0; k < packets.size(); ++k)
                pose_packet(packets[k], map.posed_bones[r], map.places[r].mirrored, posed[k]);
            light_actor(posed, position, material, ground_light(map, r, world, posed));
            sender.light = {63.0F, 63.0F, 63.0F};
            for (const Packet &p : posed)
                if (!p.alpha)
                    sender.send(p);
            sender.light = material_light;
        } else {
            for (const Packet &p : packets)
                if (!p.alpha) {
                    pose_packet(p, map.posed_bones[r], map.places[r].mirrored, map.posed);
                    sender.send(map.posed);
                }
        }
        sender.flush_skips();
        own_shadow(r, false);
    }
    sender.flush_skips();
    // (two statues of one model are two draws: their triangles' keys by where each stands)
    sender.key =
        (static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(&map)) * 0x9e3779b97f4a7c15ULL) ^
        cell_key(static_cast<int>(std::lround(world[12] * 8.0F)), static_cast<int>(std::lround(world[14] * 8.0F)));
    sender.opacity = static_cast<float>((material.attr >> 16) & 31u) / 31.0F;
    for (const Packet &p : map.background)
        if (p.alpha)
            send_on(p, [&](const Packet &q) { sender.send_alpha(q); });
    sender.m = mul(projection, position);
    sender.view = position;
    for (std::size_t r = 0; r < map.places.size(); ++r) {
        if (map.posed_bones[r].empty())
            continue;
        if (map.places[r].actor) {
            sender.light = {63.0F, 63.0F, 63.0F};
            for (const Packet &p : map.actor_posed[r])
                if (p.alpha)
                    sender.send_alpha(p);
            sender.light = material_light;
            continue;
        }
        for (const Packet &p : map.pieces[static_cast<std::size_t>(map.places[r].piece)].packets)
            if (p.alpha) {
                pose_packet(p, map.posed_bones[r], map.places[r].mirrored, map.posed);
                sender.send_alpha(map.posed);
            }
    }
    khdays_g3d_mod_kh2_map(0);
    khdays_g3d_mod_kh2_fog(0);
}

// The settings of the game's own model at `file`@`offset` (read by claims(), asked first) while the room is drawn as
// their `room` map; null otherwise
static Map *object_in_room(const char *file, u32 offset)
{
    const auto it = maps.find(key_of(file, offset));
    const bool room_drawn = map_frame != 0 && khdays_link_frame() - map_frame <= 1U;
    if (it == maps.end() || it->second == nullptr || !room_drawn || lit_map == nullptr ||
        lit_map->file != it->second->room_map)
        return nullptr;
    return it->second.get();
}

bool object_shift(const char *file, u32 offset, std::array<float, 3> &shift)
{
    const Map *map = object_in_room(file, offset);
    if (map == nullptr || !map->shifted)
        return false;
    shift = map->shift;
    return true;
}

bool object_unfogged(const char *file, u32 offset)
{
    const Map *map = object_in_room(file, offset);
    return map != nullptr && map->unfogged;
}

// `wear` on an object: each picture under the name the game's texture has (textures.c draws it in its place)
static void wear_object(Map &map, const char *file)
{
    if (map.wear_ready)
        return;
    map.wear_ready = true;
    Rocks rocks;
    for (const Map::Wear &w : map.wear) {
        khdays::assets::DecodedTexture picture;
        if (!khdays_names_model_texture(file, w.texture, picture)) {
            khdays_log("kh2 map: %s has no texture %s for `wear`; name one of its own", map.object.c_str(),
                       w.texture.c_str());
            continue;
        }
        const std::string name = KHDAYS_WORN + map.object.substr(0, map.object.rfind("/mdl/")) + "/tex/" + w.texture +
                                 (picture.palette_name ? "@" + *picture.palette_name : std::string());
        if (wear_picture(map, w.texture, rocks, picture) && register_picture(name, picture, 0) >= 0)
            khdays_textures_worn();
    }
}

bool object_tint(const char *file, u32 offset, std::array<float, 3> &tint)
{
    Map *map = object_in_room(file, offset);
    if (map == nullptr || !map->tinted)
        return false;
    wear_object(*map, file);
    tint = map->tint;
    // (its own place among what KH2 drops shadows on, picked by a box: one about any lid, its faces the rest)
    Mat placed{}, seen{};
    float vector[16], corners[8][4];
    khdays_g3d_matrices(placed.data(), vector, seen.data());
    const Mat clip = mul(seen, placed);
    for (int c = 0; c < 8; ++c) {
        const float x = (c & 1) != 0 ? 2.5F : -2.5F, y = (c & 2) != 0 ? 0.5F : -1.5F, z = (c & 4) != 0 ? 2.5F : -2.5F;
        for (int r = 0; r < 4; ++r)
            corners[c][r] = clip[r] * x + clip[4 + r] * y + clip[8 + r] * z + clip[12 + r];
    }
    khdays_shadow_entry(0, corners); // (the `game_shapes`' floor)
    return true;
}

void object_tint_end()
{
    khdays_shadow_entry_end();
}

void object_shift_move(const float base[16], const std::array<float, 3> &shift, float out[16])
{
    Mat m{}, b{}, current{};
    kept_move(shift, m);
    float now[16], vector[16], projected[16];
    khdays_g3d_matrices(now, vector, projected);
    std::copy(base, base + 16, b.begin());
    std::copy(now, now + 16, current.begin());
    // (as kept_shape_move: the current matrix C times x is B m B^-1 C, the shape moved in the model's own frame B)
    const Mat x = mul(affine_inverse(current), mul(b, mul(m, mul(affine_inverse(b), current))));
    std::copy(x.begin(), x.end(), out);
}

std::vector<KeptShape> kept_shapes(const char *file, u32 offset)
{
    const auto it = maps.find(key_of(file, offset));
    if (it == maps.end() || it->second == nullptr || it->second->group >= 0)
        return {};
    std::vector<KeptShape> kept = it->second->keep; // (some are drawn by the map itself: load_marks())
    kept.erase(std::remove_if(kept.begin(), kept.end(), [](const KeptShape &k) { return k.by_map(); }), kept.end());
    return kept;
}

bool kept_shape_move(const std::array<float, 3> &shift, float out[16])
{
    Mat m{};
    if (drawing == nullptr || !kept_move(shift, m))
        return false;
    // the current matrix C (the room model's B times the shape's node) times x is B m B^-1 C: the shape moved in the
    // room's frame, whatever node and scale it is drawn under
    float now[16], vector[16], projected[16];
    khdays_g3d_matrices(now, vector, projected);
    Mat current{};
    std::copy(now, now + 16, current.begin());
    const Mat x = mul(affine_inverse(current), mul(begun_game, mul(m, mul(affine_inverse(begun_game), current))));
    std::copy(x.begin(), x.end(), out);
    return true;
}

} // namespace khdays::kh2_map
