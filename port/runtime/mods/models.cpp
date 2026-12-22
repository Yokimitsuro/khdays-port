// A mod's models drawn instead of the game's (models.h): matrices column-major for column vectors;
// each joint drawn with K_j = T(head now) * linear(D_G) * C_j * T(-head_j), D_G = M_G * inverse(W_G)
// for the node G it follows and C_j its rest pose correction; faces culled as the file says unless
// <model>.bones.txt says otherwise (docs/RENDERING.md, "Mods' graphics"). A replaced room plays its own
// animation (room_animation.cpp) by the game's frames, stopped while the game is paused.

#include "model_parts.h"
#include "../core/phases.h"

#include "kh2_corridors.h"
#include "kh2_effects.h"
#include "kh2_fx_play.h" // count_sent (KHDAYS_PROFILE)
#include "../rooms/kh2_collision_cast.h"
#include "../rooms/kh2_map.h"

#include "../kh2_enemies/shell.h"
extern "C" {
#include "../../host/app/host.h" // [video] culling (KHDAYS_HOST_NO_CULLING)
}

namespace khdays::model_parts {

// The draw is one of Days's ovals drawn as KH2's corridor (kh2_corridors.h), or an effect model drawn as KH2's
// effect (kh2_effects.h): its shapes left out.
bool corridor_drawn = false;
bool effect_drawn = false;
// The draw is a Days enemy standing in for a KH2 enemy, whose model was drawn in its place (runtime/kh2_enemies): its
// shapes left out.
bool kh2_enemy_drawn = false;
// The draw is the room's (a mission world's model, the game's or a mod's in its place) while a KH2 enemy's script hides
// the map (Final Xemnas's laser dome, 8:6 to 8:7): its shapes left out, the room black.
bool room_hidden = false;
// How fast the rooms' textures scroll (1 as their files have it): a KH2 enemy's script's (1:326).
float room_scroll = 1.0F;
// The draw is a room model a KH2 map is drawn in place of (rooms/kh2_map.h): its shapes left out, the map drawn as it
// ends with their material.
bool kh2_map_drawn = false;
// Its shapes the map's `keep` lines name (kh2_map::kept_shapes), by their lists' places in the model: each's line's
// shift; read once a model
struct KeptPlace {
    std::array<float, 3> shift{};
    std::vector<bool> triangles; // a `box`'s: each triangle in the list's order, whether drawn (empty: all)
};
using KeptShapes = std::map<std::uint32_t, KeptPlace>;
std::map<std::string, KeptShapes> kh2_kept_by_model;
const KeptShapes *kh2_kept = nullptr;
// The draw is an object's model its settings `shift` while the room is drawn as a map (kh2_map::object_shift): the
// game's shapes each moved by it in the frame the draw began with
bool object_shifted = false;
bool object_tinted = false; // it is one its settings `tint` (kh2_map::object_tint)
std::array<float, 3> object_shift{};
float object_base[16];

const KeptShapes &kept_of_map(const char *file, u32 offset)
{
    const std::string key = std::string(file) + "@" + std::to_string(offset);
    const auto found = kh2_kept_by_model.find(key);
    if (found != kh2_kept_by_model.end())
        return found->second;
    KeptShapes &kept = kh2_kept_by_model[key];
    const std::vector<khdays::kh2_map::KeptShape> wanted = khdays::kh2_map::kept_shapes(file, offset);
    if (wanted.empty())
        return kept;
    std::vector<unsigned char> bmd0;
    std::size_t index = 0;
    khdays::assets::NeutralModel game;
    try {
        if (!khdays_names_model_bmd0(file, offset, bmd0, index))
            throw std::runtime_error("not in its file");
        game = khdays::assets::decode_model_geometry(bmd0.data(), bmd0.size(), index);
    } catch (const std::exception &e) {
        khdays_log("kh2 map: %s: its kept shapes not read (%s): none drawn", key.c_str(), e.what());
        return kept;
    }
    for (const auto &line : wanted) {
        const std::string &want = line.name;
        const bool prefix = !want.empty() && want.back() == '*';
        std::size_t found_n = 0;
        for (const auto &mesh : game.meshes) {
            if (!(prefix ? mesh.name.compare(0, want.size() - 1, want, 0, want.size() - 1) == 0 : mesh.name == want))
                continue;
            // each vertex at rest (the room model's units), the box's triangles, whether any is kept
            std::vector<std::array<float, 3>> rest(mesh.vertices.size());
            std::vector<bool> placed(mesh.vertices.size(), false);
            for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
                const auto &v = mesh.vertices[i];
                const auto entry = static_cast<std::size_t>(v.joints[0]);
                if (entry >= game.palette.size())
                    continue;
                const auto &p = game.palette[entry];
                for (std::size_t r = 0; r < 3; ++r)
                    rest[i][r] = p[r] * v.position[0] + p[4 + r] * v.position[1] + p[8 + r] * v.position[2] + p[12 + r];
                placed[i] = true;
            }
            KeptPlace place{line.shift, {}};
            bool any = false;
            for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
                bool in = true;
                for (std::size_t c = 0; c < 3; ++c) {
                    const std::uint32_t i = mesh.indices[t + c];
                    in = in && i < rest.size() && placed[i];
                    for (std::size_t r = 0; in && line.boxed && r < 3; ++r)
                        in = rest[i][r] >= std::min(line.box[r], line.box[3 + r]) &&
                             rest[i][r] <= std::max(line.box[r], line.box[3 + r]);
                }
                if (line.boxed)
                    place.triangles.push_back(in);
                any = any || in;
            }
            if (!any)
                continue;
            kept[mesh.list_offset] = place;
            ++found_n;
        }
        khdays_log("kh2 map: %s: keep %s: %zu of the game's shapes%s", key.c_str(), want.c_str(), found_n,
                   found_n == 0 ? "; check the name against the game's (--dump-graphics)" : "");
    }
    return kept;
}

// A GX command's parameter words (GBATEK; as assets' mesh.cpp reads lists), -1 for one not known
int gx_parameter_words(unsigned op)
{
    switch (op) {
    case 0x00:
    case 0x11:
    case 0x15:
    case 0x41: return 0;
    case 0x23:
    case 0x71: return 2;
    case 0x1B:
    case 0x1C:
    case 0x70: return 3;
    case 0x1A: return 9;
    case 0x17:
    case 0x19: return 12;
    case 0x16:
    case 0x18: return 16;
    case 0x34: return 32;
    default:
        return (op >= 0x10 && op <= 0x14) || (op >= 0x20 && op <= 0x2B) || (op >= 0x30 && op <= 0x33) || op == 0x40 ||
                       op == 0x50 || op == 0x60 || op == 0x72
                   ? 1
                   : -1;
    }
}

// A `box` shape's list sent with only its kept triangles: its other commands as they come, each primitive assembled as
// mesh.cpp's decoder does (so its triangles are counted in the same order) and its kept triangles sent as separate
// triangles, each corner with its texture coordinate, normal and colour as the list last set them. False on a list it
// cannot read (nothing sent). Assumed: no matrix command within a primitive (a room model's lists have none).
bool send_kept_triangles(const std::vector<bool> &kept, const std::uint32_t *list, std::size_t words)
{
    struct Corner {
        std::int32_t p[3];
        std::uint32_t texcoord, normal, colour;
        bool has_texcoord, has_normal, has_colour, normal_last;
    };
    Corner now{{0, 0, 0}, 0, 0, 0, false, false, false, false};
    std::vector<Corner> corners;
    std::vector<std::array<std::uint32_t, 3>> out;
    int mode = -1;
    std::size_t triangle = 0;
    const auto take = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        if (triangle < kept.size() && kept[triangle])
            out.push_back({a, b, c});
        ++triangle;
    };
    const auto flush = [&]() {
        const auto n = static_cast<std::uint32_t>(corners.size());
        if (mode == 0)
            for (std::uint32_t i = 0; i + 2 < n; i += 3)
                take(i, i + 1, i + 2);
        else if (mode == 1)
            for (std::uint32_t i = 0; i + 3 < n; i += 4) {
                take(i, i + 1, i + 2);
                take(i, i + 2, i + 3);
            }
        else if (mode == 2)
            for (std::uint32_t i = 2; i < n; ++i)
                (i & 1U) == 0 ? take(i - 2, i - 1, i) : take(i - 1, i - 2, i);
        else if (mode == 3)
            for (std::uint32_t i = 0; i + 3 < n; i += 2) {
                take(i, i + 1, i + 3);
                take(i, i + 3, i + 2);
            }
        if (!out.empty()) {
            const std::uint32_t triangles = 0;
            khdays_g3d_command(0x40, &triangles); // BEGIN_VTXS: separate triangles
            for (const auto &t : out)
                for (const std::uint32_t i : t) {
                    const Corner &c = corners[i];
                    if (c.has_texcoord)
                        khdays_g3d_command(0x22, &c.texcoord);
                    if (c.has_normal && !c.normal_last)
                        khdays_g3d_command(0x21, &c.normal);
                    if (c.has_colour)
                        khdays_g3d_command(0x20, &c.colour);
                    if (c.has_normal && c.normal_last)
                        khdays_g3d_command(0x21, &c.normal);
                    const std::uint32_t v[2] = {(static_cast<std::uint32_t>(c.p[0]) & 0xFFFFU) |
                                                    (static_cast<std::uint32_t>(c.p[1]) << 16),
                                                static_cast<std::uint32_t>(c.p[2]) & 0xFFFFU};
                    khdays_g3d_command(0x23, v); // VTX_16
                }
            khdays_g3d_command(0x41, nullptr); // END_VTXS
        }
        corners.clear();
        out.clear();
    };
    const auto s = [](std::uint32_t v, unsigned bits) {
        return static_cast<std::int32_t>(v << (32U - bits)) >> (32U - bits);
    };
    for (std::size_t at = 0; at < words;) {
        const std::uint32_t ops = list[at++];
        for (unsigned k = 0; k < 4; ++k) {
            const unsigned op = (ops >> (8U * k)) & 0xFFU;
            const int n = gx_parameter_words(op);
            if (n < 0 || at + static_cast<std::size_t>(n) > words)
                return false;
            const std::uint32_t *p = list + at;
            at += static_cast<std::size_t>(n);
            bool vertex = true;
            switch (op) {
            case 0x23:
                now.p[0] = s(p[0], 16);
                now.p[1] = s(p[0] >> 16, 16);
                now.p[2] = s(p[1], 16);
                break;
            case 0x24:
                for (unsigned c = 0; c < 3; ++c)
                    now.p[c] = s(p[0] >> (10U * c), 10) * 64;
                break;
            case 0x25:
                now.p[0] = s(p[0], 16);
                now.p[1] = s(p[0] >> 16, 16);
                break;
            case 0x26:
                now.p[0] = s(p[0], 16);
                now.p[2] = s(p[0] >> 16, 16);
                break;
            case 0x27:
                now.p[1] = s(p[0], 16);
                now.p[2] = s(p[0] >> 16, 16);
                break;
            case 0x28:
                for (unsigned c = 0; c < 3; ++c)
                    now.p[c] += s(p[0] >> (10U * c), 10);
                break;
            default: vertex = false;
            }
            if (vertex) {
                corners.push_back(now);
                continue;
            }
            if (op == 0x20) {
                now.colour = p[0];
                now.has_colour = true;
                now.normal_last = false;
            } else if (op == 0x21) {
                now.normal = p[0];
                now.has_normal = now.normal_last = true;
            } else if (op == 0x22) {
                now.texcoord = p[0];
                now.has_texcoord = true;
            } else if (op == 0x40) {
                flush();
                mode = static_cast<int>(p[0] & 3U);
            } else if (op == 0x41) {
                flush();
                mode = -1;
            } else if (op != 0x00) {
                khdays_g3d_command(op, p); // matrices, material: as the game sends them
            }
        }
    }
    flush();
    return true;
}

// A kept shape's list sent: whole, or a `box`'s triangles (none when its list cannot be read, said once)
void send_list(const KeptPlace &kept, const void *list, unsigned int size)
{
    const auto *words = static_cast<const std::uint32_t *>(list);
    if (kept.triangles.empty()) {
        khdays_g3d_words(words, size / 4U);
        return;
    }
    static bool said = false;
    if (!send_kept_triangles(kept.triangles, words, size / 4U) && !said) {
        said = true;
        khdays_log("kh2 map: a kept shape's list has a command not known: its `box` part not drawn");
    }
}

// A kept shape of a KH2 map's room model: drawn as the game's, moved onto the map in gameplay and by its line's shift
// (its matrix pushed, multiplied by the move, popped); 0 when the game sends it where it has it (unless boxed)
int draw_kept(const KeptPlace &kept, const void *list, unsigned int size)
{
    float move[16];
    if (!khdays::kh2_map::kept_shape_move(kept.shift, move)) {
        if (kept.triangles.empty())
            return 0;
        send_list(kept, list, size); // drawn where the game has it, its other triangles left out
        return 1;
    }
    std::uint32_t words[16];
    for (std::size_t k = 0; k < 16; ++k)
        words[k] = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lrint(move[k] * 4096.0F)));
    const std::uint32_t one = 1;
    khdays_g3d_command(0x11, nullptr); // MTX_PUSH
    khdays_g3d_command(0x18, words);   // MTX_MULT_4x4
    send_list(kept, list, size);
    khdays_g3d_command(0x12, &one); // MTX_POP 1
    return 1;
}

// A shape of a shifted object (object_shifted): the game's, its matrix pushed, multiplied by the move, popped
int draw_shifted(const void *list, unsigned int size)
{
    float move[16];
    khdays::kh2_map::object_shift_move(object_base, object_shift, move);
    std::uint32_t words[16];
    for (std::size_t k = 0; k < 16; ++k)
        words[k] = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lrint(move[k] * 4096.0F)));
    const std::uint32_t one = 1;
    khdays_g3d_command(0x11, nullptr); // MTX_PUSH
    khdays_g3d_command(0x18, words);   // MTX_MULT_4x4
    khdays_g3d_words(static_cast<const std::uint32_t *>(list), size / 4U);
    khdays_g3d_command(0x12, &one); // MTX_POP 1
    return 1;
}

// A KH2 model drawn in a pose of the port's (khdays_models_draw_posed): its bones' model-space matrices, KH2's
// centimetres; null for every other draw.
const std::vector<khdays::assets::kh2::Mat4> *posed_now = nullptr;
const float *posed_projection = nullptr; // its projection, when given (else the draw's now)
std::uint32_t posed_hidden = 0;          // its parts hidden (bit n part n; KH2's hidePart)

// Each joint of a KH2 model (the importer names them kh2_<bone>) on its bone's matrix in `posed_now`, in metres, on
// the draw's base
void pose_given(Model &m, const Mat &base)
{
    if (m.kh2_bone.size() != m.joints.size()) {
        m.kh2_bone.assign(m.joints.size(), -1);
        for (std::size_t j = 0; j < m.joints.size(); ++j)
            if (m.joints[j].name.rfind("kh2_", 0) == 0)
                m.kh2_bone[j] = std::atoi(m.joints[j].name.c_str() + 4);
    }
    for (std::size_t j = 0; j < m.joints.size(); ++j) {
        const int b = m.kh2_bone[j];
        if (b < 0 || static_cast<std::size_t>(b) >= posed_now->size())
            continue;
        Mat g;
        std::copy((*posed_now)[static_cast<std::size_t>(b)].begin(), (*posed_now)[static_cast<std::size_t>(b)].end(),
                  g.begin());
        skin[j] = mul(mul(base, in_metres(g)), m.joints[j].inverse_bind);
    }
}

// The models whose joints something follows (khdays_models_joint_point: KH2's effects on a weapon's bones): each
// one's last draw's skin, its space to the world, the camera (world to view) and the view's projection then, and
// the game's frame it was drawn in. A `held_by` model keeps a draw per joints placed (Axel's chakram drawn once per
// hand, each draw placing one chakram's joints), so a joint is answered from the last draw that placed it.
struct WatchedDraw {
    std::vector<Mat> skin;
    std::vector<char> placed; // the joints it placed (empty: all of them)
    Mat to_world = kIdentity, camera = kIdentity, projection = kIdentity;
    unsigned frame = 0;
};
struct WatchedJoints {
    const Model *model = nullptr;
    std::vector<WatchedDraw> draws;
};
std::unordered_map<std::string, WatchedJoints> watched_joints;

// The game's nodes something follows on every body (khdays_models_body_node: a KH2 effect on a character), by the
// node's name: per body (its render object), the joint carrying it as last drawn, in the world, and that draw's camera,
// projection and game frame.
struct BodyNode {
    Mat place = kIdentity, camera = kIdentity, projection = kIdentity;
    unsigned frame = 0;
};
std::unordered_map<std::string, std::unordered_map<const void *, BodyNode>> body_nodes;

// The flashes KH2's effects start on a mod's model (khdays_models_flash), by the game's model's name: the colour (red
// low), the game's frame it began and how many of KH2's frames it fades over.
struct Flash {
    std::uint32_t rgb = 0;
    unsigned frame = 0;
    float frames = 1.0F;
};
std::unordered_map<std::string, Flash> flashes;

// KHDAYS_TRACE_KH2_LIGHT: each model's KH2 map colour as it changes (its first 400), and each mod's model drawn dark
// (its lit colour under 8 of 63 after the tint) or bright again, with the light and material it took
bool tracing_light()
{
    static const bool on = std::getenv("KHDAYS_TRACE_KH2_LIGHT") != nullptr;
    return on;
}
std::unordered_map<const void *, int> light_index_of; // each resource's colour last given
std::unordered_map<std::string, bool> drawn_dark;     // each mod's model: drawn dark last
int light_said = 0;
int light_index_now = -1; // the draw begun's KH2 colour (-1: no map)
float tint_now[3] = {1.0F, 1.0F, 1.0F};

// A mod's model's draw under the trace: said when it turns dark or bright again (its vertices' mean lit colour, 6 bits,
// times the tint), with the tint, its KH2 colour, the game's material and the four lights
void say_dark(const std::string &name, const double sum[3], std::size_t count, const KhdaysG3dMaterial &mat)
{
    float mean[3];
    for (int c = 0; c < 3; ++c)
        mean[c] = static_cast<float>(sum[c] / static_cast<double>(count)) * tint_now[c];
    const bool dark = std::max({mean[0], mean[1], mean[2]}) < 8.0F;
    const auto [it, fresh] = drawn_dark.try_emplace(name, dark);
    if (fresh ? !dark : it->second == dark)
        return;
    it->second = dark;
    int colors[4][3], vectors[4][3];
    khdays_g3d_lights(colors, vectors);
    khdays_log("kh2 map: %s drawn %s at frame %u: lit %.1f %.1f %.1f of 63 (tint %.2f %.2f %.2f, KH2 colour %d); "
               "material attr %08x colour %d %d %d diffuse %d %d %d ambient %d %d %d emission %d %d %d; lights "
               "%d %d %d (%d %d %d), %d %d %d (%d %d %d), %d %d %d (%d %d %d), %d %d %d (%d %d %d)",
               name.c_str(), dark ? "dark" : "bright again", khdays_link_frame(), static_cast<double>(mean[0]),
               static_cast<double>(mean[1]), static_cast<double>(mean[2]), static_cast<double>(tint_now[0]),
               static_cast<double>(tint_now[1]), static_cast<double>(tint_now[2]), light_index_now, mat.attr,
               mat.color[0], mat.color[1], mat.color[2], mat.diffuse[0], mat.diffuse[1], mat.diffuse[2], mat.ambient[0],
               mat.ambient[1], mat.ambient[2], mat.emission[0], mat.emission[1], mat.emission[2], colors[0][0],
               colors[0][1], colors[0][2], vectors[0][0], vectors[0][1], vectors[0][2], colors[1][0], colors[1][1],
               colors[1][2], vectors[1][0], vectors[1][1], vectors[1][2], colors[2][0], colors[2][1], colors[2][2],
               vectors[2][0], vectors[2][1], vectors[2][2], colors[3][0], colors[3][1], colors[3][2], vectors[3][0],
               vectors[3][1], vectors[3][2]);
}

bool tracing_flashes() // KHDAYS_TRACE_KH2FX: KH2's effects (kh2_effects.cpp) and the flashes they start
{
    static const bool on = [] {
        const char *v = std::getenv("KHDAYS_TRACE_KH2FX");
        return v != nullptr && *v != '\0' && *v != '0';
    }();
    return on;
}

void trace_floor(const Model &m, const std::string &state)
{
    if (!tracing())
        return;
    FloorTrace &t = floor_traces[m.name];
    if (t.said != state)
        khdays_log("models: %s: IKAdjust %s", m.name.c_str(), state.c_str());
    t.said = state;
}

Floor floor_of(const Model &m, const Mat &base)
{
    Floor f;
    float camera[16];
    const bool feet = (m.kh2_skeleton != nullptr && !m.kh2_skeleton->feet.empty()) ||
                      (m.kh2_own_skeleton != nullptr && !m.kh2_own_skeleton->feet.empty() && !m.kh2_own_slots.empty());
    if (!m.kh2_ik_adjust || !feet || drawn_object == nullptr || !khdays_g3d_camera(camera)) {
        trace_floor(m, "off: ik_adjust off, no feet in the model or no camera yet");
        return f;
    }
    const KhdaysRef object = KHDAYS_REF(drawn_object);
    const auto found = grounds.find(object - 0x24U);
    if (found == grounds.end() || khdays_events_vblank_count() - found->second.vblank > 4U) {
        if (tracing()) { // the actors settled lately near its render object, to find the link to its mover
            std::string near;
            for (const auto &[record, g] : grounds) {
                const long long off = static_cast<long long>(object) - static_cast<long long>(record);
                if (khdays_events_vblank_count() - g.vblank > 4U || off < -0x4000 || off > 0x4000)
                    continue;
                char one[64];
                std::snprintf(one, sizeof(one), " %08x (render object - record = %lld)", record, off);
                near += one;
            }
            trace_floor(m, found == grounds.end() ? "off: no mover's owner at render object - 0x24; near:" +
                                                        (near.empty() ? std::string(" none") : near)
                                                  : "off: its mover was not put on a floor lately");
        }
        return f;
    }
    const auto *mover = static_cast<const unsigned char *>(KHDAYS_W(found->second.mover));
    KhdaysRef record = 0;
    s32 speed = 0;
    u16 index = 0;
    std::memcpy(&record, mover, 4);
    std::memcpy(&speed, mover + 0x38, 4);
    std::memcpy(&index, mover + 0x46, 2);
    const bool on_floor = speed == static_cast<s32>(0x80000000U); // Mover_ResolveFloor: landed
    if (record != found->first || static_cast<std::int16_t>(index) < 0 || !on_floor) {
        trace_floor(m, !on_floor ? "off: its actor is not on the floor" : "off: its mover changed");
        return f;
    }
    // the locals the game's functions read are passed by reference: the game thread's stack must be
    // in the game's memory (it is, as the game's own casts pass theirs)
    int here = 0;
    if (static_cast<std::uintptr_t>(reinterpret_cast<const unsigned char *>(&here) - khdays_window) >= 0x100000000ULL) {
        trace_floor(m, "off: the game thread's stack is outside the game's memory");
        return f;
    }
    trace_floor(m, "on");
    Mat view_of_world;
    std::copy(camera, camera + 16, view_of_world.begin());
    Mat cm = kIdentity; // KH2's centimetres to the model's metres
    cm[0] = cm[5] = cm[10] = 0.01F;
    f.world = mul(inverse(view_of_world), mul(base, cm)); // Days' world is y up, as the solver's
    FloorTrace *t = tracing() ? &floor_traces[m.name] : nullptr;
    if (t != nullptr && ++t->draws % 60U == 0U) {
        s32 at[3] = {};
        std::memcpy(at, static_cast<const unsigned char *>(KHDAYS_W(record)) + 0xa8, sizeof(at));
        khdays_log("models: %s: IKAdjust %u rays, %u hits; actor at %.2f %.2f %.2f, model at %.2f %.2f %.2f; "
                   "last ray %.2f %.2f %.2f to %.2f %.2f %.2f, hit %.2f %.2f %.2f (Days' world)",
                   m.name.c_str(), t->rays, t->hits, static_cast<double>(at[0]) / 4096.0,
                   static_cast<double>(at[1]) / 4096.0, static_cast<double>(at[2]) / 4096.0,
                   static_cast<double>(f.world[12]), static_cast<double>(f.world[13]), static_cast<double>(f.world[14]),
                   static_cast<double>(t->from[0]), static_cast<double>(t->from[1]), static_cast<double>(t->from[2]),
                   static_cast<double>(t->to[0]), static_cast<double>(t->to[1]), static_cast<double>(t->to[2]),
                   static_cast<double>(t->hit[0]), static_cast<double>(t->hit[1]), static_cast<double>(t->hit[2]));
        t->rays = t->hits = 0;
    }
    f.ray = [record, index, t](const std::array<float, 3> &from, const std::array<float, 3> &to,
                               std::array<float, 3> &hit) {
        if (t != nullptr) {
            ++t->rays;
            t->from = from;
            t->to = to;
        }
        // on a KH2 map, KH2's own faces for feet (rooms/kh2_map.h ik_ray), not the game's collision
        if (khdays::kh2_map::ik_ray(from, to, hit)) {
            if (t != nullptr) {
                ++t->hits;
                t->hit = hit;
            }
            return true;
        }
        struct Vec {
            s32 x, y, z;
        };
        struct Params { // CollCastParams
            KhdaysRef origin, direction;
            s32 radius;
            u16 unit, flags;
            KhdaysRef exclude;
        };
        const auto fx = [](float v) { return static_cast<s32>(std::lround(v * 4096.0F)); };
        Vec origin{fx(from[0]), fx(from[1]), fx(from[2])};
        Vec direction{fx(to[0] - from[0]), fx(to[1] - from[1]), fx(to[2] - from[2])};
        Vec at{};
        Params params{KHDAYS_REF(&origin), KHDAYS_REF(&direction), 0, 0, 0, record};
        const KhdaysRef world = GetTrackEntryBase(index);
        if (world == 0)
            return false;
        const int was = khdays_kh2_collision_scope(KHDAYS_KH2_CAST_PLAYER); // what a body stands on
        const KhdaysRef h = Collision_RunRayCast(world, KHDAYS_REF(&params));
        khdays_kh2_collision_scope_end(was);
        if (h == 0)
            return false;
        s32 distance = 0;
        std::memcpy(&distance, static_cast<const unsigned char *>(KHDAYS_W(h)) + 12, 4);
        Vec3ScaleAddQ27(distance, KHDAYS_REF(&direction), KHDAYS_REF(&origin), KHDAYS_REF(&at));
        hit = {static_cast<float>(at.x) / 4096.0F, static_cast<float>(at.y) / 4096.0F,
               static_cast<float>(at.z) / 4096.0F};
        if (t != nullptr) {
            ++t->hits;
            t->hit = hit;
        }
        return true;
    };
    f.on = true;
    return f;
}

// The picture a mesh shows after `frames` game frames: its own, or the one its changing texture is on.
Mesh::Picture picture_now(const Mesh &mesh, std::uint64_t frames)
{
    Mesh::Picture now{mesh.replacement, mesh.tex_w, mesh.tex_h, mesh.translucent};
    if (!mesh.frames.empty()) {
        const Mesh::Picture &p =
            mesh.frame_pictures[khdays::room::frame_at(mesh.frames, mesh.frames_loop, mesh.frames_loop_from, frames)];
        if (p.replacement >= 0)
            now = {p.replacement, p.w, p.h, mesh.translucent || p.translucent};
    }
    return now;
}

// Triangle `t`'s polygon attributes, from the mesh's `attr` and its corners' vertex alpha; false when
// the triangle is not drawn (under a mask's cutoff, or blended down to nothing).
bool triangle_attr(const Mesh &mesh, std::size_t t, uint32_t attr, uint32_t &out)
{
    out = attr;
    if (mesh.vertex_alpha == VertexAlpha::ignored)
        return true;
    const float alpha = (static_cast<float>(mesh.vertices[mesh.indices[t]].color[3]) +
                         static_cast<float>(mesh.vertices[mesh.indices[t + 1]].color[3]) +
                         static_cast<float>(mesh.vertices[mesh.indices[t + 2]].color[3])) /
                        (3.0F * 255.0F);
    if (mesh.vertex_alpha == VertexAlpha::cut)
        return alpha >= mesh.cutoff;
    // blended: the vertex alphas are blended across the polygon; a fully clear one is skipped
    return alpha > 0.0F;
}

// The triangles `mesh` draws (triangle_attr), posed (clip, clip_view), sent as one batch finished by the card:
// what khdays_g3d_mod_polygon would make of them one by one, the batch leaving out those past the view's sides.
// false when it cannot (sent as polygons). posed_sent and posed_past count them.
static std::uint32_t posed_sent, posed_past;
static bool send_posed(const Mesh &mesh, uint32_t attr, uint32_t tex, int32_t replacement, const Mat &proj, bool cull,
                       float side_x, float side_y)
{
    posed_triangles.clear();
    posed_sent = posed_past = 0;
    for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
        uint32_t tri_attr;
        if (!triangle_attr(mesh, t, attr, tri_attr))
            continue;
        KhdaysG3dMeshTriangle one{};
        unsigned past = 0xfu;
        for (std::size_t c = 0; c < 3; ++c) {
            const std::uint32_t at = mesh.indices[t + c];
            const KhdaysG3dClipVertex &o = clip[at];
            const auto &p = clip_view[at];
            KhdaysG3dMeshCorner &k = one.corners[c];
            k.x = p[0];
            k.y = p[1];
            k.z = p[2];
            k.s = o.s;
            k.t = o.t;
            k.r = o.r;
            k.g = o.g;
            k.b = o.b;
            k.a = 1.0F;
            past &= clip_past[at];
        }
        (past != 0 ? posed_past : posed_sent) += 1;
        posed_triangles.push_back(one);
    }
    if (posed_triangles.empty())
        return true;
    KhdaysG3dBatchFrame frame{};
    std::copy(proj.begin(), proj.end(), frame.m);
    frame.light[0] = frame.light[1] = frame.light[2] = 1.0F;
    frame.limit = std::numeric_limits<float>::max();
    frame.kx = side_x;
    frame.ky = side_y;
    frame.cull = cull ? 1U : 0U;
    return khdays_g3d_posed_batch(posed_triangles.data(), static_cast<uint32_t>(posed_triangles.size()), attr, tex,
                                  replacement, &frame) != 0;
}

// The view's sides a point in clip space lies past, a bit each: x past kx * w or -kx * w, y past ky * w or -ky * w
// (khdays_g3d_mod_cull_sides). A piece or triangle whose corners all lie past one side is not seen.
unsigned past_sides(float x, float y, float w, float kx, float ky)
{
    return (x > kx * w ? 1u : 0u) | (x < -kx * w ? 2u : 0u) | (y > ky * w ? 4u : 0u) | (y < -ky * w ? 8u : 0u);
}

// The face's frame (face.h), once a game frame: each block's slot held by what comes first -- its character's text typing
// (`face talk`), the game's pattern animation (`face ds`) unless what it would cover is `face closed`, its speaker's last
// portrait (`face portrait`), the KH2 motion's ranges (id 23) --, the motion's triggers passed (4 a default, 5 the file's
// back), then the frames since the last played. A block whose sprite changes is patched into each copy of its texture (KH2
// sends the texture, then the sprites over it: kn::ModelSKL::setTexture)
void play_face(Model &m)
{
    if (m.face_blocks.empty())
        return;
    const u32 now = khdays_events_vblank_count();
    const u32 frames = m.face_clock ? now - m.face_vblank : 1U;
    if (m.face_clock && frames == 0)
        return; // drawn again this frame: another actor, or a part
    if (m.face_clock && frames > 300U)
        m.face_portrait = -1; // not drawn for 5 seconds: another scene
    m.face_clock = true;
    m.face_vblank = now;
    if (std::find(m.face.speakers.begin(), m.face.speakers.end(), dialogue_speaker) != m.face.speakers.end())
        m.face_portrait = dialogue_speaker;
    if (khdays_link_paused())
        return;
    const FacePortrait *portrait = nullptr;
    for (const FacePortrait &shown : m.face.portraits)
        if (shown.portrait == m.face_portrait)
            portrait = &shown;
    const int talk = portrait != nullptr && portrait->talk >= 0 ? portrait->talk : m.face.talk;
    const bool talking =
        talk >= 0 && dialogue_typing && now - dialogue_typed <= 6U &&
        std::find(m.face.speakers.begin(), m.face.speakers.end(), dialogue_speaker) != m.face.speakers.end();
    int ds_slot = -1;
    for (const auto &[pattern, slot] : m.face.ds)
        if (std::find(materials_playing.begin(), materials_playing.end(), pattern) != materials_playing.end())
            ds_slot = slot;
    const auto *attributes = m.face.ranges ? face_motion.attributes : nullptr;
    const float ticks = face_motion.ticks, before = face_motion.before;
    for (auto &block : m.face_blocks) {
        khdays::face::Player &player = *block->player;
        int held = -1;
        if (attributes != nullptr) {
            for (const auto &t : attributes->triggers) {
                const auto f = static_cast<float>(t.frame);
                const bool passed = before < 0.0F     ? f <= ticks
                                    : ticks >= before ? f > before && f <= ticks
                                                      : f > before || f <= ticks; // looped
                if (passed && t.id == 4 && !t.params.empty())
                    player.set_default(t.params[0]);
                else if (passed && t.id == 5)
                    player.reset_default();
            }
            for (const auto &r : attributes->ranges)
                if (r.id == 23 && !r.params.empty() && static_cast<float>(r.start) <= ticks &&
                    ticks <= static_cast<float>(r.end) && player.knows(r.params[0]))
                    held = r.params[0];
        }
        if (portrait != nullptr)
            for (const int slot : portrait->slots) {
                const int s = slot == -2 ? block->last_slot : slot;
                if (s >= 0 && player.knows(s))
                    held = s;
            }
        if (ds_slot >= 0 && player.knows(ds_slot) &&
            std::find(m.face.closed.begin(), m.face.closed.end(), held) == m.face.closed.end())
            held = ds_slot;
        if (talking && player.knows(talk))
            held = talk;
        if (held >= 0)
            player.set(held);
        player.play(static_cast<float>(std::min(frames, 30U))); // (a long gap: not drawn, or loading)
    }
    for (FaceTexture &t : m.face_textures) {
        bool changed = false;
        for (const auto &block : m.face_blocks)
            changed = changed || (block->animation.texture == t.key && block->player->sprite() != block->shown);
        if (!changed)
            continue;
        auto *texels = reinterpret_cast<std::uint8_t *>(khdays_textures_change_begin(t.replacement));
        for (const auto &block : m.face_blocks) {
            const auto &a = block->animation;
            if (a.texture != t.key)
                continue;
            const int sprite = block->player->sprite();
            for (int y = std::max(0, -a.y); y < a.height && a.y + y < t.height; ++y)
                for (int x = std::max(0, -a.x); x < a.width && a.x + x < t.width; ++x) {
                    const std::size_t at = 4 * (static_cast<std::size_t>(a.y + y) * static_cast<std::size_t>(t.width) +
                                                static_cast<std::size_t>(a.x + x));
                    if (sprite < 0) {
                        std::memcpy(texels + at, t.picture.data() + at, 4);
                        continue;
                    }
                    const std::uint8_t *px = a.sprites[static_cast<std::size_t>(sprite)].data() +
                                             4 * (static_cast<std::size_t>(y) * static_cast<std::size_t>(a.width) +
                                                  static_cast<std::size_t>(x));
                    std::memcpy(texels + at, px, 3);
                    texels[at + 3] = t.alpha == 1 ? 255 : t.alpha == 2 ? (px[3] >= t.least ? 255 : 0) : px[3];
                }
        }
        khdays_textures_change_end(t.replacement);
    }
    for (auto &block : m.face_blocks)
        block->shown = block->player->sprite();
}

// Whether joint `j` is `from` or under it
bool joint_under(const Model &m, int j, int from)
{
    for (int up = j; up >= 0; up = m.joints[static_cast<std::size_t>(up)].parent)
        if (up == from)
            return true;
    return false;
}

// Joint c's skin where joint `held` is drawn at `frame` (the model's scale on it): rigid with it at rest, or as
// bones.txt's `pose` lays them out
Mat carried_skin(const Model &m, const Mat &frame, int held, std::size_t c)
{
    const auto h = static_cast<std::size_t>(held);
    if (m.posed.size() != m.joints.size())
        return mul(frame, m.joints[h].inverse_bind);
    return mul(frame, mul(inverse(m.posed[h]), mul(m.posed[c], m.joints[c].inverse_bind)));
}

// `held_by <bone> <joint> ... follow <b>`: KH2 bone b on the bone as each KH2 motion playing holds it (Xigbar's left gun
// moves in his hand in his idle), mixed by their shares with the line's own turn at the game's animations' share
Mat followed_turn(const Holder &holder, const Model::HeldBy &h, const Mat &turn)
{
    std::vector<Mat> frames{turn};
    std::vector<float> shares{1.0F};
    const auto on = static_cast<std::size_t>(h.bone), b = static_cast<std::size_t>(h.follow);
    for (std::size_t p = 0; p < holder.kh2_poses.size() && p < holder.kh2_shares.size(); ++p) {
        const std::vector<Mat> &bones = holder.kh2_poses[p];
        if (std::max(on, b) >= bones.size())
            continue;
        frames.push_back(mul(inverse(bones[on]), bones[b]));
        shares.push_back(holder.kh2_shares[p]);
        shares[0] -= holder.kh2_shares[p];
    }
    shares[0] = std::max(shares[0], 0.0F);
    return khdays::models::blend_frames(frames.data(), shares.data(), frames.size());
}

// `held <joint> rest`: a weapon made at rest where the bone holding it is at rest (B_EX390's baked keyblade bones and
// W_EX010's bone 2), so it moves as that bone has moved from rest. `root` is the game's weapon frame, the `weapon`
// line's turn on the bone; the joint, those above it and those under it not on a node of the game's are carried.
// The body's hold drawing it is the one whose frame is nearest `root` (one a hand); a `held_by` line of its bone
// names the joint and its turn on the bone, the meshes of the other lines' joints not drawn.
void hold_on_bone(Model &m, const Mat &root, const Holder *holder, const void *object)
{
    static const HoldingBone none;
    const HoldingBone *holding_bone = &none;
    const auto fresh = [](const HoldingBone &b) { return khdays_events_vblank_count() - b.vblank < 60U; };
    if (holder != nullptr)
        for (const HoldingBone &b : holder->bones)
            if (fresh(b) && (holding_bone == &none || distance(b.frame, root) < distance(holding_bone->frame, root)))
                holding_bone = &b;
    // `held_by`: on a node (the game draws it at the frame the body saved) that hand is this draw's; drawn off it,
    // the hand it was last on, not the nearer one
    if (!m.held_by.empty() && object != nullptr && holding_bone != &none) {
        if (distance(holding_bone->frame, root) < 0.02F) {
            m.held_node[object] = holding_bone->node;
        } else if (const auto was = m.held_node.find(object); was != m.held_node.end()) {
            for (const HoldingBone &b : holder->bones)
                if (fresh(b) && b.node == was->second)
                    holding_bone = &b;
        }
    }
    int held = -1;
    Mat turn = kIdentity;
    for (const Model::HeldBy &h : m.held_by)
        if (h.bone == holding_bone->bone) {
            held = h.joint;
            turn = h.turn;
            if (h.follow >= 0 && holder != nullptr)
                turn = followed_turn(*holder, h, turn);
        }
    const bool by_line = held >= 0;
    for (std::size_t j = 0; held < 0 && j < m.joints.size(); ++j)
        if (m.joints[j].name == m.held_name)
            held = static_cast<int>(j);
    if (held < 0)
        return;
    const Joint &joint = m.joints[static_cast<std::size_t>(held)];
    if (!by_line && !m.held_own_turn && !m.held_rest_checked) {
        m.held_rest_checked = true;
        const auto own = translation(inverse(joint.inverse_bind)), bone = translation(holding_bone->rest);
        const float off = length({own[0] - bone[0], own[1] - bone[1], own[2] - bone[2]});
        if (off > 0.01F)
            khdays_log(
                "models: %s: `held %s rest`: its rest is %.1f cm from the holding bone's, so it sits that far off "
                "the hand; give it `held %s` with the body's `weapon_motions`, or a model made at that bone's rest",
                m.name.c_str(), m.held_name.c_str(), static_cast<double>(off * 100.0F), m.held_name.c_str());
    }
    if (!m.held_by.empty()) {
        m.mesh_off.assign(m.meshes.size(), 0);
        for (const Model::HeldBy &h : m.held_by)
            for (std::size_t i = 0; h.joint != held && i < m.meshes.size() && i < m.mesh_joint.size(); ++i)
                if (m.mesh_joint[i] >= 0 && joint_under(m, m.mesh_joint[i], h.joint))
                    m.mesh_off[i] = 1;
    }
    Mat by = kIdentity;
    by[0] = by[5] = by[10] = m.scale;
    const Mat &from_game = m.held_own_turn ? m.held_from_game : holding_bone->from_game;
    const Mat frame = mul(root, mul(from_game, mul(turn, by)));
    std::vector<char> carried(m.joints.size(), 0);
    for (int up = held; up >= 0; up = m.joints[static_cast<std::size_t>(up)].parent)
        carried[static_cast<std::size_t>(up)] = 1;
    for (std::size_t j = 0; j < m.joints.size(); ++j) {
        const int parent = m.joints[j].parent;
        if (carried[j] || (m.joints[j].node < 0 && parent >= 0 && carried[static_cast<std::size_t>(parent)])) {
            carried[j] = 1;
            skin[j] = carried_skin(m, frame, held, j);
        }
    }
    // what this draw places as the hand holds it: the held joint and those under it (every joint is carried, the rest
    // at their rest from it: the other hand's chakram a body's width off)
    if (by_line) {
        m.held_carried.assign(m.joints.size(), 0);
        for (std::size_t j = 0; j < m.joints.size(); ++j)
            m.held_carried[j] = joint_under(m, static_cast<int>(j), held) ? 1 : 0;
    }
}

// bones.txt's `lay`: each line's joint, and what hangs from it, on its game node as the game places the node now (a
// later line's joint under an earlier's on its own)
void lay_on_nodes(Model &m, const Holder *holder)
{
    Mat by = kIdentity;
    by[0] = by[5] = by[10] = m.scale;
    const auto frame_of = [&](const Model::Lay &l, Mat &frame) {
        const auto g = static_cast<std::size_t>(l.node);
        if (g >= node_move.size() || g >= m.node_rest_inverse.size())
            return false;
        frame = mul(node_move[g], mul(inverse(m.node_rest_inverse[g]), mul(l.turn, by)));
        return true;
    };
    Mat frame;
    for (const Model::Lay &l : m.lays)
        if (frame_of(l, frame))
            for (std::size_t j = 0; j < m.joints.size(); ++j)
                if (joint_under(m, static_cast<int>(j), l.joint))
                    skin[j] = carried_skin(m, frame, l.joint, j);
    // `game_visibility nodes`: a mesh whose lay (the last line its joint hangs under) is on a node the game hid
    if (!m.lay_lists.empty()) {
        if (m.mesh_off.empty())
            m.mesh_off.assign(m.meshes.size(), 0);
        for (std::size_t i = 0; i < m.mesh_off.size() && i < m.mesh_joint.size(); ++i) {
            const std::vector<std::uint32_t> *lists = nullptr;
            for (std::size_t l = 0; l < m.lays.size() && l < m.lay_lists.size(); ++l)
                if (m.mesh_joint[i] >= 0 && joint_under(m, m.mesh_joint[i], m.lays[l].joint))
                    lists = &m.lay_lists[l];
            if (lists != nullptr && !lists->empty() && std::none_of(lists->begin(), lists->end(), [](std::uint32_t at) {
                    return std::find(drawn_lists.begin(), drawn_lists.end(), at) != drawn_lists.end();
                }))
                m.mesh_off[i] = 1;
        }
    }
    // `pose ... body`: the first line's joint and those under it as the body's KH2 motions pose them on it, each
    // motion's by its share, the game's animations' pose (the lines above) by the rest
    if (!m.posed_by_body || holder == nullptr || holder->kh2_poses.empty() || m.lays.empty() ||
        !frame_of(m.lays.front(), frame))
        return;
    const auto bone_of = [&](std::size_t j) {
        const std::string &name = m.joints[j].name;
        return name.rfind("kh2_", 0) == 0 ? std::atoi(name.c_str() + 4) : -1;
    };
    const int laid = m.lays.front().joint, top = bone_of(static_cast<std::size_t>(laid));
    float kh2 = 0.0F;
    for (std::size_t p = 0; p < holder->kh2_poses.size() && p < holder->kh2_shares.size(); ++p)
        kh2 += holder->kh2_shares[p];
    if (top < 0 || !(kh2 > 0.0F))
        return;
    std::vector<Mat> rels;
    std::vector<float> shares;
    for (std::size_t j = 0; j < m.joints.size(); ++j) {
        const int b = bone_of(j);
        if (b < 0 || !joint_under(m, static_cast<int>(j), laid))
            continue;
        rels.clear();
        shares.clear();
        for (std::size_t p = 0; p < holder->kh2_poses.size() && p < holder->kh2_shares.size(); ++p) {
            const std::vector<Mat> &bones = holder->kh2_poses[p];
            if (static_cast<std::size_t>(std::max(top, b)) >= bones.size())
                continue;
            rels.push_back(mul(inverse(bones[static_cast<std::size_t>(top)]), bones[static_cast<std::size_t>(b)]));
            shares.push_back(holder->kh2_shares[p]);
        }
        if (rels.empty())
            continue;
        const Mat both[2] = {mul(skin[j], inverse(m.joints[j].inverse_bind)),
                             mul(frame, khdays::models::blend_frames(rels.data(), shares.data(), rels.size()))};
        const float weights[2] = {std::max(1.0F - kh2, 0.0F), kh2};
        skin[j] = mul(khdays::models::blend_frames(both, weights, 2), m.joints[j].inverse_bind);
    }
}

// The space the draw now going on places its matrices in, into the world (`to_world`), with the camera (the world to
// the view) and the view's own projection (`proj` the draw's): after Flush the position started at camera x base (the
// view), after FlushP at identity with camera and base in the projection (the base's space; g3d.h khdays_g3d_base),
// after Gfx_ApplyBaseTransform at the model's place in the world with the camera in the projection (the boss Riku's
// sword object: taken as the view, what a KH2 effect along it left in the world turned with the camera)
void draw_space(const Mat &proj, Mat &to_world, Mat &camera, Mat &projection)
{
    float base_f[16], camera_f[16];
    Mat base;
    camera = kIdentity;
    const int flushed = khdays_g3d_base(base_f);
    std::copy(base_f, base_f + 16, base.begin());
    if (khdays_g3d_camera(camera_f) != 0)
        std::copy(camera_f, camera_f + 16, camera.begin());
    if (khdays_g3d_camera_in_projection() != 0) {
        to_world = kIdentity;
        projection = mul(proj, inverse(camera));
    } else if (flushed == 2) {
        to_world = base;
        projection = mul(proj, inverse(mul(camera, base)));
    } else {
        to_world = inverse(camera);
        projection = proj;
    }
}

void draw(Model &m)
{
    const unsigned long long pose_at = khdays_phase_start(); // KHDAYS_PROFILE (phases.h)
    float pos[16], vecm[16], proj_f[16];
    khdays_g3d_matrices(pos, vecm, proj_f);
    if (posed_projection != nullptr)
        std::copy(posed_projection, posed_projection + 16, proj_f);
    Mat proj;
    std::copy(proj_f, proj_f + 16, proj.begin());
    const std::size_t nodes = m.node_rest_inverse.size();

    // D per node; one the draw did not send takes its parent's (the first sent for a root)
    node_move.assign(nodes, kIdentity);
    int first = -1;
    for (std::size_t g = 0; g < nodes; ++g) {
        if (node_sent[g] && first < 0)
            first = static_cast<int>(g);
    }
    // a draw that poses nothing leaves no joints of its own for what the game attaches (result_matrix): the game's own
    // result matrices answer, so a weapon reading the hand goes where the game puts it, not where it was last drawn
    const auto skipped = [&] {
        if (drawn_object != nullptr)
            node_results.erase(drawn_object);
    };
    if (first < 0) {
        skipped();
        return;
    }
    // a model the game hides by scaling it to nothing (the boss Saix's claymore not shown, Ov259_SwapShells): nothing
    {
        const Mat &at = node_matrix[static_cast<std::size_t>(first)];
        if (length({at[0], at[1], at[2]}) + length({at[4], at[5], at[6]}) + length({at[8], at[9], at[10]}) < 1e-6F) {
            skipped();
            return;
        }
    }
    std::vector<char> done(nodes, 0);
    for (std::size_t pass = 0; pass <= nodes; ++pass) {
        for (std::size_t g = 0; g < nodes; ++g) {
            if (done[g])
                continue;
            const int p = m.node_parent[g];
            if (node_sent[g]) {
                node_move[g] = mul(node_matrix[g], m.node_rest_inverse[g]);
            } else if (p >= 0 && static_cast<std::size_t>(p) < nodes && p != static_cast<int>(g)) {
                if (!done[static_cast<std::size_t>(p)])
                    continue;
                node_move[g] = node_move[static_cast<std::size_t>(p)];
            } else {
                node_move[g] = mul(node_matrix[static_cast<std::size_t>(first)],
                                   m.node_rest_inverse[static_cast<std::size_t>(first)]);
            }
            done[g] = 1;
        }
    }
    // `game_scale` k: the game's skeleton k times larger about the actor's origin O (its first node's): each node's
    // D(p) = O + k (D(p / k) - O), its turn kept, its translation k t + (1 - k) O (node_rest_place scaled at load)
    if (m.game_scale != 1.0F) {
        const float s = m.game_scale;
        const Mat o = node_move[static_cast<std::size_t>(first)];
        for (Mat &dg : node_move)
            for (std::size_t c = 12; c < 15; ++c)
                dg[c] = s * dg[c] + (1.0F - s) * o[c];
    }
    if (m.upright)
        stand_upright(m, static_cast<std::size_t>(first));
    if (!m.plant_feet.empty())
        plant_feet(m, static_cast<std::size_t>(first));
    if (!m.hip_gain.empty())
        hip_motion(m, static_cast<std::size_t>(first));
    if (m.upright)
        feet_on_floor(m, static_cast<std::size_t>(first));
    const Mat &root = node_move[static_cast<std::size_t>(first)];
    // the session log's diagnosis: how many of its nodes a draw sends (the first draws, by
    // frame: several in one frame are draws of parts), and at two moments each node's
    // matrix the game sent, as the drawn picture's (the camera's) and its turn and scale
    // from rest (D)
    ++m.draws;
    if (trace != 0 && khdays_log_on() && (m.draws <= 6 || m.draws == 120 || m.draws == 600)) {
        int sent = 0;
        for (std::size_t g = 0; g < nodes; ++g)
            sent += node_sent[g] ? 1 : 0;
        khdays_log("models: %s draw %d: %d of %zu nodes sent, the first %d; the game's material: POLYGON_ATTR %08x",
                   m.name.c_str(), m.draws, sent, nodes, first, material.attr);
        for (std::size_t g = 0; (m.draws == 120 || m.draws == 600) && g < nodes; ++g) {
            const Mat &M = node_matrix[g];
            const Mat &D = node_move[g];
            khdays_log(
                "models:   node %zu %s%s: sent at %.2f %.2f %.2f scale %.3f %.3f %.3f; D scale %.3f %.3f %.3f at %.2f %.2f %.2f",
                g, m.node_names[g].c_str(), node_sent[g] ? "" : " (not sent)", static_cast<double>(M[12]),
                static_cast<double>(M[13]), static_cast<double>(M[14]), static_cast<double>(length({M[0], M[1], M[2]})),
                static_cast<double>(length({M[4], M[5], M[6]})), static_cast<double>(length({M[8], M[9], M[10]})),
                static_cast<double>(length({D[0], D[1], D[2]})), static_cast<double>(length({D[4], D[5], D[6]})),
                static_cast<double>(length({D[8], D[9], D[10]})), static_cast<double>(D[12]),
                static_cast<double>(D[13]), static_cast<double>(D[14]));
        }
    }
    if (trace == 2 && draws++ % 300 == 0) {
        // each node's turn from its rest, after the model's first node's (the camera's and placing's)
        Mat r = root;
        r[12] = r[13] = r[14] = 0.0F;
        const Mat ri = inverse(r);
        std::fprintf(stderr, "models: %s, draw %d:", m.name.c_str(), draws - 1);
        for (std::size_t g = 0; g < nodes; ++g) {
            Mat l = node_move[g];
            l[12] = l[13] = l[14] = 0.0F;
            const Mat q = mul(ri, l);
            const float tr = q[0] / length({q[0], q[1], q[2]}) + q[5] / length({q[4], q[5], q[6]}) +
                             q[10] / length({q[8], q[9], q[10]});
            std::fprintf(stderr, " %zu:%.0f", g,
                         std::acos(std::fmax(-1.0F, std::fmin(1.0F, (tr - 1.0F) / 2.0F))) * 57.2957795F);
        }
        std::fprintf(stderr, "\n");
    }

    // its own animation's clock: the game's frames since its first draw, standing while the game is paused
    std::vector<Mat> moved;
    if (m.own) {
        moved = m.own->world_now;
    } else if (m.own_motion) {
        const u32 now = khdays_events_vblank_count();
        if (m.clock_started && !khdays_link_paused()) {
            m.frames += now - m.last_vblank;
            m.scrolled += double(now - m.last_vblank) * (m.room ? double(room_scroll) : 1.0);
        }
        m.clock_started = true;
        m.last_vblank = now;
        if (!m.animations.empty())
            moved = khdays::room::node_worlds(m.nodes, m.animations, static_cast<double>(m.frames) / 60.0);
    }
    Mat scale = kIdentity;
    scale[0] = scale[5] = scale[10] = m.scale;
    const Mat scaled_root = mul(root, scale);

    // each joint, parents first; `ds_pose` turns by the game's animation with the most weight that plays no
    // KH2 motion (its own lines, else the default's); in the limit look, its own set (`ds_pose ... limit`)
    std::vector<const Mat *> ds_turn(m.joints.size(), nullptr);
    const auto &ds_turns = !m.ds_turns_limit.empty() && limit_plays(m) ? m.ds_turns_limit : m.ds_turns;
    if (!ds_turns.empty()) {
        const Playing *game_anim = nullptr;
        for (const Playing &p : playing) {
            const auto s = m.kh2_sections.find(p.name);
            const bool kh2 =
                m.kh2_motions && s != m.kh2_sections.end() && !s->second.empty() && s->second.front().from <= p.frame;
            if (!kh2 && (game_anim == nullptr || p.ratio > game_anim->ratio))
                game_anim = &p;
        }
        auto turns = game_anim != nullptr ? ds_turns.find(game_anim->name) : ds_turns.end();
        if (turns == ds_turns.end())
            turns = ds_turns.find("");
        if (turns != ds_turns.end())
            for (const auto &[j, turn] : turns->second)
                ds_turn[j] = &turn;
    }
    joint_place.resize(m.joints.size());
    skin.resize(m.joints.size());
    const auto pose = [&](std::size_t j) {
        const Joint &joint = m.joints[j];
        const Mat *parent = joint.parent >= 0 ? &joint_place[static_cast<std::size_t>(joint.parent)] : nullptr;
        if (joint.node >= 0 && joint.exact)
            return node_move[static_cast<std::size_t>(joint.node)];
        if (joint.node >= 0) {
            const Mat &dg = node_move[static_cast<std::size_t>(joint.node)];
            if (joint.placed) { // on the game's node itself (its offset turned as the node is)
                const auto &at = m.node_rest_place[static_cast<std::size_t>(joint.node)];
                auto where = point(
                    dg, {at[0] + joint.place_offset[0], at[1] + joint.place_offset[1], at[2] + joint.place_offset[2]});
                if (joint.rides >= 0) {
                    const auto r = static_cast<std::size_t>(joint.rides);
                    const auto by = static_cast<std::size_t>(m.joints[r].node);
                    const auto bone = point(joint_place[r], m.joints[r].head),
                               node = point(node_move[by], m.node_rest_place[by]);
                    for (std::size_t c = 0; c < 3; ++c)
                        where[c] += bone[c] - node[c];
                }
                return place(where, dg, joint.correction, joint.head);
            }
            if (joint.travels) { // a mod's character's: carried, then moved as its node travels, at its size
                const auto &at_rest = m.node_rest_place[static_cast<std::size_t>(joint.node)];
                const Mat &from =
                    joint.travel_from >= 0 ? node_move[static_cast<std::size_t>(joint.travel_from)] : root;
                const auto now = point(dg, at_rest), carried = point(from, at_rest);
                auto at = point(parent != nullptr ? *parent : root, joint.head);
                for (std::size_t c = 0; c < 3; ++c)
                    at[c] += joint.size * (now[c] - carried[c]);
                return place(at, dg, joint.correction, joint.head);
            }
            const Mat on_node =
                place(point(parent != nullptr ? *parent : dg, joint.head), dg, joint.correction, joint.head);
            return ds_turn[j] != nullptr ? mul(on_node, *ds_turn[j]) : on_node; // `ds_pose rotate` on top
        }
        const Mat &carried = parent != nullptr ? *parent : root;
        return ds_turn[j] != nullptr ? mul(carried, *ds_turn[j]) : carried;
    };
    for (std::size_t j = 0; j < m.joints.size(); ++j)
        joint_place[j] = pose(j);
    if (m.spine.end >= 0)
        bend_spine(m, pose);
    if (m.lower_hips > 0.0F)
        lower_hips(m, root);
    for (const auto &limb : m.limbs) {
        bool placed = false;
        for (const int j : limb.joints)
            placed = placed || m.joints[static_cast<std::size_t>(j)].placed;
        if (!placed) // a placed limb is where the game's is: nothing to reach
            reach(m, limb, pose);
    }
    // the bones above placed joints swung and stretched along themselves to reach them
    for (const Stretch &st : m.stretches) {
        const auto p = static_cast<std::size_t>(st.joint), c = static_cast<std::size_t>(st.child);
        const auto hp = point(joint_place[p], m.joints[p].head), rigid = point(joint_place[p], m.joints[c].head),
                   actual = point(joint_place[c], m.joints[c].head);
        const Mat x = turned_onto(hp, {rigid[0] - hp[0], rigid[1] - hp[1], rigid[2] - hp[2]},
                                  {actual[0] - hp[0], actual[1] - hp[1], actual[2] - hp[2]});
        for (const int r : st.riders)
            joint_place[static_cast<std::size_t>(r)] = mul(x, joint_place[static_cast<std::size_t>(r)]);
    }
    if (!m.hands.empty())
        pose_hands(m);
    for (std::size_t j = 0; j < m.joints.size(); ++j)
        if (m.joints[j].after_rides)
            joint_place[j] = pose(j);
    for (std::size_t j = 0; j < m.joints.size(); ++j) {
        const Joint &joint = m.joints[j];
        const Mat *w = moved_world(joint, moved);
        skin[j] = w != nullptr ? mul(scaled_root, mul(*w, joint.inverse_bind)) : mul(joint_place[j], joint.bind);
    }
    // bones.txt's `held`: a weapon's bones from its root to the weapon itself where the body holding it puts them
    // (its `weapon_motions` pose, from the frame the game draws the weapon at), the bones under them carried
    // (a chain, for the cloth); a body unseen for a second leaves the model as the game's nodes place it
    const Holder *held_by = m.held_name.empty() && m.held_by.empty() ? nullptr : holder_for(m); // its body's hold
    const bool on_bone =
        ((!m.held_name.empty() && m.held_rest) || !m.held_by.empty()) && (m.held_own_turn || held_by != nullptr);
    m.mesh_off.clear();
    m.held_carried.clear();
    if (on_bone) {
        hold_on_bone(m, root, held_by, drawn_object);
    } else if (held_by != nullptr && !m.held_rest && !held_by->weapon.pose.empty()) {
        const HeldWeapon &held_weapon = held_by->weapon;
        if (m.held_bone.size() != m.joints.size()) { // the held joint and those above it, by their KH2 bones
            m.held_bone.assign(m.joints.size(), -1);
            for (std::size_t j = 0; j < m.joints.size(); ++j)
                if (m.joints[j].name == m.held_name)
                    for (int up = static_cast<int>(j); up >= 0; up = m.joints[static_cast<std::size_t>(up)].parent) {
                        const std::string &name = m.joints[static_cast<std::size_t>(up)].name;
                        if (name.rfind("kh2_", 0) == 0)
                            m.held_bone[static_cast<std::size_t>(up)] = std::atoi(name.c_str() + 4);
                    }
        }
        Mat by = kIdentity;
        by[0] = by[5] = by[10] = m.scale;
        const Mat &on = m.held_body ? held_weapon.frame : root;
        std::vector<char> moved_joint(m.joints.size(), 0);
        for (std::size_t j = 0; j < m.joints.size(); ++j) {
            const int b = m.held_bone[j], parent = m.joints[j].parent;
            if (b >= 0 && static_cast<std::size_t>(b) < held_weapon.pose.size()) {
                skin[j] = mul(mul(on, mul(held_weapon.from_game, held_weapon.pose[static_cast<std::size_t>(b)])),
                              mul(m.held_onto, mul(by, m.joints[j].inverse_bind)));
                moved_joint[j] = 1;
            } else if (m.joints[j].node < 0 && parent >= 0 && moved_joint[static_cast<std::size_t>(parent)]) {
                skin[j] = skin[static_cast<std::size_t>(parent)];
                moved_joint[j] = 1;
            }
        }
    }
    if (!m.lays.empty())
        lay_on_nodes(m, m.posed_by_body ? holder_for(m) : nullptr);
    // KH2 motions on the game's root node (its first: roxas_R, never animated), whatever bone 0 follows
    face_motion = {};
    kh2_game_share = 1.0F;
    kh2_own_share = kh2_retargeted_share = 0.0F;
    kh2_pose_cut = false;
    kh2_played.clear();
    kh2_weapon_pose.clear();
    kh2_weapon_share = 1.0F;
    kh2_placed.clear();
    kh2_placed_share.clear();
    if (m.kh2_motions && !m.kh2_sections.empty())
        play_kh2(m, scaled_root);
    if (posed_now != nullptr)
        pose_given(m, scaled_root);
    play_face(m);
    // bones.txt's `twist`: those joints (and the ones under them) turned with the other joint's twist, before the
    // cloth reads the pose
    for (const Twist &t : m.twists) {
        namespace kh2 = khdays::assets::kh2;
        // the KH2 motions' share that already turns the joint (KH2 authors its cuff's twist), left out
        const std::size_t kb = t.joint < m.kh2_bone.size() && m.kh2_bone[t.joint] >= 0
                                   ? static_cast<std::size_t>(m.kh2_bone[t.joint])
                                   : m.kh2_retarget_keyed.size();
        const float keyed =
            kh2_own_share +
            (kb < m.kh2_retarget_keyed.size() && m.kh2_retarget_keyed[kb] != 0 ? kh2_retargeted_share : 0.0F);
        const float share = t.share * std::clamp(1.0F - keyed, 0.0F, 1.0F);
        if (!(share > 0.0F))
            continue;
        const auto rest = [&](std::size_t j) { return inverse(m.joints[j].inverse_bind); };
        const auto now = [&](std::size_t j) { return mul(skin[j], rest(j)); };
        if (t.swing) {
            const Mat frame_now = mul(axes_of(now(t.to)), inverse(axes_of(rest(t.to))));
            const auto kept = vec(frame_now, vec(axes_of(rest(t.by)), {1.0F, 0.0F, 0.0F}));
            auto gone = vec(axes_of(now(t.by)), {1.0F, 0.0F, 0.0F});
            if (t.except) {
                // from the joint's own frame: a `twist` has already turned it against `frame`
                const auto way = vec(mul(axes_of(now(t.joint)), inverse(axes_of(rest(t.joint)))), t.except_way);
                gone = khdays::models::cuff_swing_way(kept, gone,
                                                      khdays::models::hand_unit(khdays::models::hand_add(
                                                          way, kept, -khdays::models::hand_dot(way, kept))));
            }
            const auto toward = khdays::models::hand_unit(khdays::models::hand_add(
                khdays::models::hand_add({0.0F, 0.0F, 0.0F}, kept, 1.0F - share), gone, share));
            const Mat at = now(t.joint);
            const Mat turn = turned_onto({at[12], at[13], at[14]}, kept, toward);
            for (const std::size_t j : t.turned)
                skin[j] = mul(turn, skin[j]);
            continue;
        }
        const Mat parent_rest = rest(t.parent), parent_now = now(t.parent), to = now(t.to);
        const float angle = share * kh2::twist_about(parent_rest, rest(t.by), parent_now, now(t.by), t.axis);
        const Mat turn = kh2::twist_turn(parent_rest, parent_now, t.axis, angle, {to[12], to[13], to[14]});
        for (const std::size_t j : t.turned)
            skin[j] = mul(turn, skin[j]);
    }
    pose_cuffs(m);
    if (offline_joints != nullptr) { // khdays_models_offline_pose: the pose up to the cloth, and no more
        Mat unscale = kIdentity;
        unscale[0] = unscale[5] = unscale[10] = m.scale > 0.0F ? 1.0F / m.scale : 1.0F;
        offline_joints->clear();
        offline_bones->clear();
        for (std::size_t j = 0; j < m.joints.size(); ++j) {
            offline_joints->push_back(mul(mul(skin[j], inverse(m.joints[j].inverse_bind)), unscale));
            offline_bones->push_back(j < m.kh2_bone.size() ? m.kh2_bone[j] : -1);
        }
        return;
    }
    khdays_phase_end(KHDAYS_PHASE_MODEL_POSE, pose_at);
    const unsigned long long cloth_at = m.secondary ? khdays_phase_start() : 0;
    // secondary motion over the finished pose (the game's or the KH2 motions', blended), before skinning
    if (m.secondary) {
        khdays::secondary::DrawInput in;
        in.actor = drawn_object;
        in.root = scaled_root;
        in.start = drawn_start;
        in.base = drawn_base;
        in.base_kind = drawn_base_kind;
        in.camera = drawn_camera;
        in.has_camera = drawn_has_camera;
        in.projection = proj_f;
        in.game_nodes = &node_move;
        in.pose_cut = kh2_pose_cut;
        for (const Playing &p : playing) {
            khdays::secondary::DrawAnimation a{p.name, -1, -1.0F, p.frame, p.frames, p.ratio};
            if (const auto played = kh2_played.find(p.name); played != kh2_played.end()) {
                a.slot = static_cast<int>(played->second.first);
                a.section = played->second.second;
            }
            in.animations.push_back(std::move(a));
        }
        khdays::secondary::apply_model_secondary(*m.secondary, in, skin);
    }
    khdays_phase_end(KHDAYS_PHASE_MODEL_CLOTH, cloth_at);
    const unsigned long long pose_more = khdays_phase_start();
    // the draw's space to the world, its camera and projection (draw_space)
    const auto draw_world = [&](Mat &to_world, Mat &camera, Mat &projection) {
        draw_space(proj, to_world, camera, projection);
    };
    // a joint's frame as drawn, without bones.txt's `scale`: what the game attaches to it keeps the game's size
    Mat unscale = kIdentity;
    unscale[0] = unscale[5] = unscale[10] = m.scale > 0.0F ? 1.0F / m.scale : 1.0F;
    const auto joint_frame = [&](std::size_t j) {
        return mul(mul(skin[j], inverse(m.joints[j].inverse_bind)), unscale);
    };
    // the frame a weapon is drawn at on joint j for node g: the line's turn; with `weapon_motions` the weapon itself
    // turned in the hand as its motion turns it from its held pose (slot 0's first frame: the line's turn alone,
    // KH2's idle), and the turn from it to the weapon's root kept for a `held` weapon model
    const std::vector<Mat> &weapon_pose = kh2_weapon_pose.empty() ? m.weapon_rest : kh2_weapon_pose;
    const float weapon_share = m.weapon_motions && !kh2_weapon_pose.empty() ? kh2_weapon_share : kh2_game_share;
    const auto hold = [&](std::size_t j, std::size_t g) {
        const Mat turn = g < m.kh2_weapon_turn.size() ? m.kh2_weapon_turn[g] : kIdentity;
        HeldWeapon &held_weapon = holder_of(m).weapon;
        if (!m.weapon_motions || static_cast<std::size_t>(m.weapon_blade) >= weapon_pose.size())
            return mul(joint_frame(j), turn);
        const auto b = static_cast<std::size_t>(m.weapon_blade);
        const Mat weapon = m.weapon_days ? mul(weapon_pose[b], m.weapon_days_turn)
                                         : mul(weapon_pose[b], mul(inverse(m.weapon_rest[b]), turn));
        held_weapon.pose = weapon_pose;
        held_weapon.from_game = inverse(weapon);
        held_weapon.frame = mul(joint_frame(j), weapon);
        held_weapon.blade = mul(joint_frame(j), weapon_pose[b]); // frame x from_game x pose, the turns cancelled
        held_weapon.vblank = khdays_events_vblank_count();
        draw_world(held_weapon.to_world, held_weapon.camera, held_weapon.projection);
        held_weapon.link_frame = khdays_link_frame();
        held_weapon.serial = ++hold_count;
        return held_weapon.frame;
    };
    // a joint placed on its weapon's own node is already the weapon's frame in every mix, as KH2 hangs a weapon on the
    // holder's mixed bone: turning it toward the game's again by its share would mix the game's pose in twice
    const auto own_place = [&](std::size_t j, std::size_t g) {
        return !m.weapon_motions && m.joints[j].placed && m.joints[j].node == static_cast<int>(g);
    };
    // `weapon_model`: where the bone is now for the game's weapon object, which may be drawn before or after the body
    // this body's holds, one a line in its order, updated in place (their names copied into the same strings); any of
    // a body unseen for a second dropped, another's kept
    const auto mine = [&](const WeaponModelHold &h) { return h.owner == &m; };
    if (!m.weapon_models.empty()) {
        const u32 now = khdays_events_vblank_count();
        std::erase_if(weapon_model_holds,
                      [&](const WeaponModelHold &h) { return h.owner != &m && now - h.vblank >= 60U; });
        if (static_cast<std::size_t>(std::count_if(weapon_model_holds.begin(), weapon_model_holds.end(), mine)) !=
            m.weapon_models.size()) {
            std::erase_if(weapon_model_holds, mine);
            weapon_model_holds.resize(weapon_model_holds.size() + m.weapon_models.size());
            for (auto h = weapon_model_holds.end() - static_cast<std::ptrdiff_t>(m.weapon_models.size());
                 h != weapon_model_holds.end(); ++h)
                h->owner = &m;
        }
    }
    auto next_hold = weapon_model_holds.begin();
    for (const WeaponModelLine &w : m.weapon_models) {
        next_hold = std::find_if(next_hold, weapon_model_holds.end(), mine);
        WeaponModelHold &held = *next_hold++;
        held.file = w.file;
        held.node = w.node;
        held.vblank = khdays_events_vblank_count();
        held.on_weapon = w.on_weapon;
        held.carry = false;
        held.grip_valid = false;
        if (w.on_weapon) {
            held.grip = w.turn;
            continue;
        }
        held.hand = joint_frame(static_cast<std::size_t>(w.hand));
        held.grip = mul(w.rel, w.turn);
        held.grip_valid = w.joint >= 0 && w.rel_valid;
        held.kh2_share = std::clamp(1.0F - kh2_game_share, 0.0F, 1.0F);
        const auto j = static_cast<std::size_t>(w.hand);
        const int node = m.joints[j].node;
        held.carry = w.hand_up >= 0 && node >= 0 && static_cast<std::size_t>(node) < node_matrix.size() &&
                     static_cast<std::size_t>(node) < node_sent.size() &&
                     node_sent[static_cast<std::size_t>(node)] != 0;
        if (held.carry) {
            held.game_hand = node_matrix[static_cast<std::size_t>(node)];
            held.hand_node = mul(joint_frame(j), m.joints[j].to_node);
            held.reach = distance(held.hand, joint_frame(static_cast<std::size_t>(w.hand_up)));
        }
    }
    // `weapon <node> hand <bone>`: the game's frame for what it attaches there, carried by the KH2 hand as the game's
    // hand node carries it, so it stays in the fist in KH2 motions; one the game sends away from its hand (a throw)
    // is only moved by how far the KH2 hand stands from the game's, from 0.6 to 1.5 forearms away, so a knife metres
    // off does not swing round as the hand turns
    const auto carried = [&](std::size_t g, const Mat &game) {
        const auto j = static_cast<std::size_t>(m.kh2_weapon_hand[g]);
        const auto up = static_cast<std::size_t>(m.kh2_weapon_hand_up[g]);
        const Mat &game_hand = node_matrix[static_cast<std::size_t>(m.joints[j].node)];
        const Mat hand = mul(joint_frame(j), m.joints[j].to_node); // the game's hand node where the KH2 hand is
        const Mat forearm = joint_frame(up), kh2_hand = joint_frame(j);
        return khdays::models::let_go(mul(hand, mul(inverse(game_hand), game)), game, game_hand, apart(hand, game_hand),
                                      distance(kh2_hand, forearm));
    };
    // `weapon ... thrown`: held at the line's frame while the game keeps the weapon in its grip; the further the game
    // sends it from there (from 0.6 to 1.5 forearms, as `hand`), the more it goes where the game puts it, moved by how
    // far the KH2 hand stands from the game's (`place ... ride`'s), turned as the game turns it
    const auto thrown = [&](std::size_t g, const Mat &at, const Mat &game) {
        if (g >= m.kh2_weapon_thrown_hand.size() || m.kh2_weapon_thrown_hand[g] < 0)
            return at;
        const auto j = static_cast<std::size_t>(m.kh2_weapon_thrown_hand[g]);
        const auto up = static_cast<std::size_t>(m.kh2_weapon_thrown_up[g]);
        const auto hand_node = static_cast<std::size_t>(m.joints[j].node);
        if (hand_node >= node_matrix.size())
            return at;
        const Mat &game_hand = node_matrix[hand_node];
        const Mat hand = mul(joint_frame(j), m.joints[j].to_node), forearm = joint_frame(up);
        return khdays::models::let_go(at, game, mul(game_hand, m.kh2_weapon_thrown_grip[g]), apart(hand, game_hand),
                                      distance(hand, forearm));
    };
    // each weapon node's hold this draw (Holder::bones): the bone, the turn from it to where the game draws the weapon,
    // and that frame, for the `held ... rest` models drawn there
    const auto record_hold = [&](std::size_t g, std::size_t j, const Mat &from_game, const Mat &at) {
        Holder &holder = holder_of(m);
        auto e = std::find_if(holder.bones.begin(), holder.bones.end(),
                              [&](const HoldingBone &b) { return b.node == static_cast<int>(g); });
        if (e == holder.bones.end())
            e = holder.bones.insert(holder.bones.end(), HoldingBone{});
        const std::string &bone = m.joints[j].name;
        *e = {from_game,
              inverse(m.joints[j].inverse_bind),
              khdays_events_vblank_count(),
              bone.rfind("kh2_", 0) == 0 ? std::atoi(bone.c_str() + 4) : -1,
              at,
              static_cast<int>(g)};
    };
    const auto is_carried = [&](std::size_t g) {
        return g < m.kh2_weapon_hand.size() && m.kh2_weapon_hand[g] >= 0 &&
               static_cast<std::size_t>(m.joints[static_cast<std::size_t>(m.kh2_weapon_hand[g])].node) <
                   node_matrix.size();
    };
    // node g's frame where the model's joint carries it: its frame under that joint's node at rest; a mod's character's
    // as the game moves it under that node now (a weapon node turning in the hand), its place at the joint's size
    const auto on_joint = [&](std::size_t g) {
        const auto j = static_cast<std::size_t>(m.node_joint[g]);
        Mat local = m.node_local[g];
        if (m.attached_on_joints) {
            const auto a = static_cast<std::size_t>(m.joints[j].node);
            local = mul(inverse(mul(node_move[a], inverse(m.node_rest_inverse[a]))),
                        mul(node_move[g], inverse(m.node_rest_inverse[g])));
            for (std::size_t c = 12; c < 15; ++c)
                local[c] *= m.joints[j].size;
        }
        return mul(mul(joint_frame(j), m.joints[j].to_node), local);
    };
    // a mod's character's hands' weapons at its weapon_scale
    const auto weapon_sized = [&](std::size_t g, Mat at) {
        if (g < m.weapon_node.size() && m.weapon_node[g] && m.weapon_scale != 1.0F)
            for (std::size_t c = 0; c < 11; ++c)
                at[c] *= m.weapon_scale;
        return at;
    };
    // what `held_by ... follow` reads of the body holding it: its KH2 motions' own poses (not the limbs reaching the
    // game's nodes) and their shares
    const bool holds = std::any_of(m.kh2_weapon.begin(), m.kh2_weapon.end(), [](int b) { return b >= 0; }) ||
                       std::any_of(m.kh2_weapon_hand.begin(), m.kh2_weapon_hand.end(), [](int b) { return b >= 0; }) ||
                       !m.weapon_models.empty();
    if (holds) {
        Holder &holder = holder_of(m);
        holder.kh2_poses.swap(kh2_placed);
        holder.kh2_shares.swap(kh2_placed_share);
    }
    // what the game attaches to a node (its weapons) on the joint a `weapon` line names, as it is drawn, or (a mod's
    // character's paired skeleton) where the model's joint carries the node: its saved matrix (MtxFx43, the same space
    // as the nodes') written over
    for (const auto &[saved, node] : saved_joints) {
        const bool hand_held = is_carried(node);
        const bool line = !hand_held && node < m.kh2_weapon.size() && m.kh2_weapon[node] >= 0;
        if (!hand_held && !line && !(m.attached_on_joints && node < m.node_joint.size() && m.node_joint[node] >= 0))
            continue;
        s32 fx[12];
        std::memcpy(fx, saved, sizeof(fx)); // the game's own frame for it, as it saved it
        Mat game = kIdentity;
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 3; ++r)
                game[static_cast<std::size_t>(c * 4 + r)] = static_cast<float>(fx[c * 3 + r]) / 4096.0F;
        const auto j = line ? static_cast<std::size_t>(m.kh2_weapon[node]) : 0U;
        const Mat at = weapon_sized(
            node, hand_held ? carried(node, game)
                  : !line   ? on_joint(node)
                  : own_place(j, node)
                      ? hold(j, node)
                      : thrown(node, khdays::models::attached_frame(hold(j, node), game, weapon_share), game));
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 3; ++r)
                fx[c * 3 + r] = static_cast<s32>(std::lround(at[static_cast<std::size_t>(c * 4 + r)] * 4096.0F));
        std::memcpy(saved, fx, sizeof(fx));
        if (line) {
            record_hold(node, j, inverse(node < m.kh2_weapon_turn.size() ? m.kh2_weapon_turn[node] : kIdentity), at);
        } else if (hand_held) { // the KH2 hand, turned as the game's weapon node sits on the game's hand at rest
            const auto hand = static_cast<std::size_t>(m.kh2_weapon_hand[node]);
            const auto hand_node = static_cast<std::size_t>(m.joints[hand].node);
            const Mat grip = mul(m.node_rest_inverse[hand_node], inverse(m.node_rest_inverse[node]));
            record_hold(node, hand, inverse(mul(m.joints[hand].to_node, grip)), at);
        }
    }
    // the session log's diagnosis, whole: each node's matrix sent and each joint's K, to
    // pose the mod's model again offline (columns 0-3 of the 3x4)
    if (trace != 0 && khdays_log_on() && (m.draws == 120 || m.draws == 600)) {
        auto line = [](const Mat &a) {
            char text[400];
            std::snprintf(text, sizeof(text), "%.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f",
                          static_cast<double>(a[0]), static_cast<double>(a[1]), static_cast<double>(a[2]),
                          static_cast<double>(a[4]), static_cast<double>(a[5]), static_cast<double>(a[6]),
                          static_cast<double>(a[8]), static_cast<double>(a[9]), static_cast<double>(a[10]),
                          static_cast<double>(a[12]), static_cast<double>(a[13]), static_cast<double>(a[14]));
            return std::string(text);
        };
        for (std::size_t g = 0; g < nodes; ++g) {
            khdays_log("models:   M %zu %s", g, line(node_matrix[g]).c_str());
        }
        for (std::size_t j = 0; j < m.joints.size(); ++j) {
            khdays_log("models:   K %zu %s %s", j, m.joints[j].name.c_str(), line(joint_place[j]).c_str());
        }
        // a room's own moving parts: where each moved joint is in the file's space at this frame
        for (const Joint &joint : m.joints) {
            if (const Mat *w = moved_world(joint, moved)) {
                khdays_log("models:   moved %s at %.1f %.1f %.1f, frame %llu", joint.name.c_str(),
                           static_cast<double>((*w)[12]), static_cast<double>((*w)[13]), static_cast<double>((*w)[14]),
                           static_cast<unsigned long long>(m.frames));
            }
        }
    }
    // what the game attaches to its nodes (NNS_G3dGetResultMtx after the draw): each node's frame where the model's
    // joint is (a `weapon` line's turn for its node), for result_matrix
    if (drawn_object != nullptr) {                  // (a model at a place of the port's has no render object)
        auto &results = node_results[drawn_object]; // (forgotten with its object: forget_gone)
        results.assign(nodes, {false, kIdentity});
        for (std::size_t g = 0; g < nodes && g < m.node_joint.size(); ++g) {
            if (is_carried(g) && g < node_matrix.size()) {
                results[g] = {true, carried(g, node_matrix[g])};
            } else if (g < m.kh2_weapon.size() && m.kh2_weapon[g] >= 0) {
                const auto j = static_cast<std::size_t>(m.kh2_weapon[g]);
                results[g] = {true,
                              own_place(j, g)
                                  ? hold(j, g)
                                  : thrown(g, khdays::models::attached_frame(hold(j, g), node_matrix[g], weapon_share),
                                           node_matrix[g])};
            } else if (m.node_joint[g] >= 0) {
                results[g] = {true, on_joint(g)};
            }
        }
    }
    // bones.txt's mesh scales, last: the cloth and the weapons were placed on the unscaled bones
    for (const auto &[j, by] : m.mesh_scales)
        if (j < skin.size())
            skin[j] = mul(skin[j], by);
    if (const auto w = watched_joints.find(m.name); w != watched_joints.end()) {
        w->second.model = &m;
        auto &own = w->second.draws;
        auto d = std::find_if(own.begin(), own.end(), [&](const WatchedDraw &e) { return e.placed == m.held_carried; });
        if (d == own.end())
            d = own.insert(own.end(), WatchedDraw{{}, m.held_carried});
        d->skin = skin;
        draw_world(d->to_world, d->camera, d->projection);
        d->frame = khdays_link_frame();
    }
    for (auto &[name, bodies] : body_nodes) {
        if (drawn_object == nullptr)
            break;
        for (std::size_t g = 0; g < m.node_names.size() && g < m.node_joint.size(); ++g) {
            const int j = m.node_joint[g];
            if (m.node_names[g] != name || j < 0 || static_cast<std::size_t>(j) >= skin.size())
                continue;
            BodyNode &b = bodies[drawn_object];
            draw_world(b.place, b.camera, b.projection);
            const auto ju = static_cast<std::size_t>(j);
            b.place = mul(b.place, mul(skin[ju], inverse(m.joints[ju].inverse_bind)));
            b.frame = khdays_link_frame();
            break;
        }
    }
    if (!m.steps.slots.empty() || !m.steps.animations.empty() || face_motion.attributes != nullptr) {
        Mat to_world{}, camera{}, projection{};
        draw_world(to_world, camera, projection);
        play_steps(m, skin, to_world, root); // (a seat's steps on a KH2 map)
    }
    const Mat unskinned = scaled_root; // a mesh with no skin: placed with the model's first node

    // `clip_world`: the coat's closed volume, not drawn; the room inside it is left out, this model's own
    // polygons drawn there (docs/RENDERING.md)
    clip_triangles.clear();
    if (m.secondary)
        khdays::secondary::clip_volumes(*m.secondary, skin, clip_triangles);
    for (const auto &t : clip_triangles) {
        KhdaysG3dClipVertex tri[3] = {};
        for (int c = 0; c < 3; ++c) {
            const auto &p = t[static_cast<std::size_t>(c)];
            KhdaysG3dClipVertex &o = tri[c];
            o.x = proj[0] * p.x + proj[4] * p.y + proj[8] * p.z + proj[12];
            o.y = proj[1] * p.x + proj[5] * p.y + proj[9] * p.z + proj[13];
            o.z = proj[2] * p.x + proj[6] * p.y + proj[10] * p.z + proj[14];
            o.w = proj[3] * p.x + proj[7] * p.y + proj[11] * p.z + proj[15];
            o.a = 1.0F;
        }
        khdays_g3d_clip_polygon(tri);
    }
    khdays_g3d_set_clip_owner(!clip_triangles.empty());

    // the polygons' attributes: the game's material's, the faces the mesh's. A mesh drawn whole (OPAQUE or
    // MASK) is drawn opaque when the game's material is all but opaque: the rooms are drawn at alpha 30 of
    // 31, and a translucent pixel takes no other translucent polygon of the same ID (the DS's rule), so a
    // mod's room, one ID, would show only what it drew first. A material fading
    // further keeps its alpha.
    khdays_phase_more(KHDAYS_PHASE_MODEL_POSE, pose_more);
    const unsigned long long skin_at = khdays_phase_start();
    const uint32_t tex = (7u << 26) | (7u << 23) | (7u << 20) | (1u << 17) | (1u << 16); // 1024x1024, repeated
    const uint32_t game_alpha = (material.attr >> 16) & 31u;
    // what lies wholly past a side of the view is left out (unless [video] culling is off): whole meshes by their
    // boxes, then triangles
    float side_x = 0.0F, side_y = 0.0F;
    const bool cull = (khdays_host_graphics_flags() & KHDAYS_HOST_NO_CULLING) == 0 &&
                      khdays_g3d_mod_cull_sides(&side_x, &side_y) != 0;
    std::size_t left_out = 0;
    const bool limit = m.limit_meshes && limit_plays(m);
    // a flash: KH2's YS::FADE takes the fog's share from 0 up to 1 over its frames (60 a second), its F that x 255
    std::uint32_t flash = 0;
    if (const auto f = flashes.find(m.name); f != flashes.end()) {
        const float ticks = static_cast<float>(khdays_link_frame() - f->second.frame) *
                            static_cast<float>(khdays_link_frame_seconds() * 60.0);
        const float share = std::clamp(ticks / f->second.frames, 0.0F, 1.0F);
        if (share >= 1.0F)
            flashes.erase(f);
        else
            flash = static_cast<std::uint32_t>(share * 255.0F) | (f->second.rgb << 8);
        if (tracing_flashes())
            khdays_log("models: %s drawn at frame %u in its flash: share %.3f, %08x on %zu meshes", m.name.c_str(),
                       khdays_link_frame(), static_cast<double>(share), flash, m.meshes.size());
    }
    khdays_g3d_mod_flash(flash);
    const bool watch_light = tracing_light();
    double lit_sum[3] = {0.0, 0.0, 0.0}; // (watch_light) the vertices' lit colours, before their own
    std::size_t lit_count = 0;
    for (const Mesh &mesh : m.meshes) {
        if (mesh.shadow_sprite && khdays_shadow_has_sprite())
            continue;
        if (const auto i = static_cast<std::size_t>(&mesh - m.meshes.data()); i < m.mesh_off.size() && m.mesh_off[i])
            continue; // a `held_by` line's joint the hand drawing it does not hold
        if (posed_now != nullptr && mesh.kh2_part >= 0 && (posed_hidden >> mesh.kh2_part & 1u) != 0)
            continue; // a part its script hides (1:109)
        if ((mesh.limit > 0 && !limit) || (mesh.limit < 0 && limit))
            continue;
        // its picture now, and how far its texture has scrolled
        const Mesh::Picture picture = picture_now(mesh, m.frames);
        const float tex_w = picture.w, tex_h = picture.h;
        const auto offset = khdays::room::scroll_offset(mesh.scroll, std::uint64_t(m.scrolled), tex_w, tex_h);
        uint32_t attr = (material.attr & ~0xc0u) | (mesh.double_sided ? 0xc0u : 0x80u);
        if (!picture.translucent && game_alpha >= 30u)
            attr = (attr & ~(31u << 16)) | (31u << 16);
        // a piece wholly past a side of the view: left out before any of its vertices is placed (a big room's
        // pieces behind and beside the camera)
        if (cull && mesh.boxed) {
            const Mat &s = mesh.box_joint < skin.size() ? skin[mesh.box_joint] : unskinned;
            unsigned past = 0xfu;
            for (std::size_t c = 0; c < 8 && past != 0; ++c) {
                const auto p = point(s, {(c & 1) != 0 ? mesh.box_high[0] : mesh.box_low[0],
                                         (c & 2) != 0 ? mesh.box_high[1] : mesh.box_low[1],
                                         (c & 4) != 0 ? mesh.box_high[2] : mesh.box_low[2]});
                past &= past_sides(proj[0] * p[0] + proj[4] * p[1] + proj[8] * p[2] + proj[12],
                                   proj[1] * p[0] + proj[5] * p[1] + proj[9] * p[2] + proj[13],
                                   proj[3] * p[0] + proj[7] * p[1] + proj[11] * p[2] + proj[15], side_x, side_y);
            }
            if (past != 0) {
                khdays_g3d_mod_skip(attr, mesh.drawn_triangles);
                ++left_out;
                continue;
            }
        }
        clip.resize(mesh.vertices.size());
        clip_past.resize(mesh.vertices.size());
        clip_view.resize(mesh.vertices.size());
        // no light on (the material's light bits clear: Days' own): every vertex the material's colour, so
        // its normal is not skinned (khdays_g3d_light reads it only for a light). On a KH2 map none either, as KH2
        // draws its models: kn::ModelSKL::drawNormal (0x121568) takes a LightParam only for header attribute bit 0,
        // which no model used has, so a model is its vertex colours times the map's colour under it (YS::OBJ::draw)
        const bool kh2_field = light_index_now >= 0;
        const bool lit = !kh2_field && (material.attr & 0xfu) != 0;
        float unlit_rgb[3] = {63.0F, 63.0F, 63.0F};
        if (!lit && !kh2_field) {
            const float up[3] = {0.0F, 0.0F, 0.0F};
            khdays_g3d_light(&material, up, unlit_rgb);
        }
        for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
            const auto &v = mesh.vertices[i];
            std::array<float, 3> p{0, 0, 0}, nrm{0, 0, 0};
            float total = 0.0F;
            for (int w = 0; w < 4; ++w) {
                const float weight = v.weights[static_cast<std::size_t>(w)];
                if (weight <= 0.0F)
                    continue;
                const std::uint32_t jt = v.joints[static_cast<std::size_t>(w)];
                const Mat &s = jt < skin.size() ? skin[jt] : unskinned;
                // a sky stays around the camera: turned with the room, not moved
                const auto q = mesh.sky != 0 ? vec(s, v.position) : point(s, v.position);
                for (int c = 0; c < 3; ++c)
                    p[static_cast<std::size_t>(c)] += weight * q[static_cast<std::size_t>(c)];
                if (lit) {
                    const auto n = vec(s, v.normal);
                    for (int c = 0; c < 3; ++c)
                        nrm[static_cast<std::size_t>(c)] += weight * n[static_cast<std::size_t>(c)];
                }
                total += weight;
            }
            if (total <= 0.0F) {
                p = mesh.sky != 0 ? vec(unskinned, v.position) : point(unskinned, v.position);
                if (lit)
                    nrm = vec(unskinned, v.normal);
            } else if (std::fabs(total - 1.0F) > 1e-4F) {
                for (int c = 0; c < 3; ++c)
                    p[static_cast<std::size_t>(c)] /= total;
            }
            KhdaysG3dClipVertex &o = clip[i];
            clip_view[i] = p;
            o.x = proj[0] * p[0] + proj[4] * p[1] + proj[8] * p[2] + proj[12];
            o.y = proj[1] * p[0] + proj[5] * p[1] + proj[9] * p[2] + proj[13];
            o.z = proj[2] * p[0] + proj[6] * p[1] + proj[10] * p[2] + proj[14];
            o.w = proj[3] * p[0] + proj[7] * p[1] + proj[11] * p[2] + proj[15];
            clip_past[i] = cull ? static_cast<unsigned char>(past_sides(o.x, o.y, o.w, side_x, side_y)) : 0;
            float rgb[3] = {unlit_rgb[0], unlit_rgb[1], unlit_rgb[2]};
            if (lit) {
                const float ln = length(nrm);
                if (ln > 1e-6F) {
                    const float unit[3] = {nrm[0] / ln, nrm[1] / ln, nrm[2] / ln};
                    khdays_g3d_light(&material, unit, rgb);
                } else {
                    const float up[3] = {0.0F, 0.0F, 0.0F};
                    khdays_g3d_light(&material, up, rgb);
                }
            }
            if (watch_light) {
                for (int c = 0; c < 3; ++c)
                    lit_sum[c] += static_cast<double>(rgb[c]);
                ++lit_count;
            }
            o.r = rgb[0] * static_cast<float>(v.color[0]) / 255.0F;
            o.g = rgb[1] * static_cast<float>(v.color[1]) / 255.0F;
            o.b = rgb[2] * static_cast<float>(v.color[2]) / 255.0F;
            o.s = (v.texcoord[0] + offset[0]) / tex_w * 1024.0F * 16.0F;
            o.t = (v.texcoord[1] + offset[1]) / tex_h * 1024.0F * 16.0F;
            o.a = mesh.vertex_alpha == VertexAlpha::blended ? static_cast<float>(v.color[3]) / 255.0F : 1.0F;
        }
        // the session log's diagnosis: where the mesh falls on the screen (x/w and y/w: -1..1
        // the view), and how near (w)
        if (trace != 0 && khdays_log_on() && (m.draws == 120 || m.draws == 600) && !clip.empty()) {
            float x0 = 1e30F, x1 = -1e30F, y0 = 1e30F, y1 = -1e30F, w0 = 1e30F, w1 = -1e30F;
            int behind = 0;
            for (const auto &o : clip) {
                if (o.w <= 0.0F) {
                    ++behind;
                    continue;
                }
                x0 = std::fmin(x0, o.x / o.w), x1 = std::fmax(x1, o.x / o.w);
                y0 = std::fmin(y0, o.y / o.w), y1 = std::fmax(y1, o.y / o.w);
                w0 = std::fmin(w0, o.w), w1 = std::fmax(w1, o.w);
            }
            khdays_log(
                "models:   mesh of %zu vertices: x/w %.2f..%.2f, y/w %.2f..%.2f, w %.3f..%.3f, %d behind; proj %s",
                clip.size(), static_cast<double>(x0), static_cast<double>(x1), static_cast<double>(y0),
                static_cast<double>(y1), static_cast<double>(w0), static_cast<double>(w1), behind,
                [&] {
                    std::string t;
                    char one[24];
                    for (int i = 0; i < 16; ++i) {
                        std::snprintf(one, sizeof(one), "%s%.4f", i ? " " : "",
                                      static_cast<double>(proj[static_cast<std::size_t>(i)]));
                        t += one;
                    }
                    return t;
                }()
                    .c_str());
        }
        // each triangle, but one wholly past a side of the view (its corners all past the same one): counted, not made
        std::uint32_t past_view = 0, sent = 0, past_count = 0;
        const bool blended = picture.translucent || mesh.vertex_alpha == VertexAlpha::blended;
        if (mesh.sky == 0 && !blended && send_posed(mesh, attr, tex, picture.replacement, proj, cull, side_x, side_y)) {
            khdays::kh2_fx::count_sent("replacement models", posed_sent, posed_past);
            continue;
        }
        for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
            uint32_t tri_attr;
            if (!triangle_attr(mesh, t, attr, tri_attr))
                continue;
            if ((clip_past[mesh.indices[t]] & clip_past[mesh.indices[t + 1]] & clip_past[mesh.indices[t + 2]]) != 0) {
                ++past_view;
                ++past_count;
                continue;
            }
            ++sent;
            if (past_view != 0) {
                khdays_g3d_mod_skip(tri_attr, past_view);
                past_view = 0;
            }
            const KhdaysG3dClipVertex tri[3] = {clip[mesh.indices[t]], clip[mesh.indices[t + 1]],
                                                clip[mesh.indices[t + 2]]};
            khdays_g3d_mod_polygon(tri, 3, tri_attr, tex, picture.replacement, blended, mesh.sky);
        }
        if (past_view != 0)
            khdays_g3d_mod_skip(attr, past_view);
        khdays::kh2_fx::count_sent("replacement models", sent, past_count);
    }
    khdays_g3d_mod_flash(0);
    if (watch_light && lit_count > 0)
        say_dark(m.name, lit_sum, lit_count, material);
    if (trace != 0 && khdays_log_on() && (m.draws == 120 || m.draws == 600))
        khdays_log("models: %s draw %d: %zu of its %zu meshes past the view, left out", m.name.c_str(), m.draws,
                   left_out, m.meshes.size());
    khdays_g3d_set_clip_owner(0);
    khdays_phase_end(KHDAYS_PHASE_MODEL_SKIN, skin_at);
}

// Whether `path` (a mod's model replacing `name`, `mi/wd/wd_<code>#<member>/mdl/<model>`)
// is in the mod that also replaces the world's archive (`files/mi/wd/wd_<code>`).
bool room_of_replaced_world(const std::string &name, const char *path)
{
    const auto hash = name.find('#');
    if (name.rfind("mi/wd/wd_", 0) != 0 || hash == std::string::npos)
        return false;
    char archive[260];
    if (!khdays_mods_find(("files/" + name.substr(0, hash)).c_str(), archive, sizeof(archive)))
        return false;
    // mods/<Mod>/files/mi/wd/wd_<code>: the mod is four folders up
    const std::filesystem::path mod = u8(archive).parent_path().parent_path().parent_path().parent_path();
    std::error_code ec;
    return std::filesystem::equivalent(mod / "graphics" / (u8(name).string() + u8(path).extension().string()), u8(path),
                                       ec);
}

// The texture `render_obj`'s texture pattern animation (anmMat, a BTP0's NNSG3dResTexPatAnm: docs/FORMATS.md) shows
// on its first material now: that material's last key at or before its frame (NNSi_G3dGetTexPatAnmFV finds the same
// whole frame's); "" with none playing. A key: u16 frame, u8 texture, u8 palette; the names 16 bytes each.
std::string pattern_texture(const void *render_obj)
{
    std::string shown;
    if (render_obj == nullptr)
        return shown;
    u32 mat = 0;
    std::memcpy(&mat, static_cast<const unsigned char *>(render_obj) + 0x08, 4);
    each_linked(mat, 0x10U, 0x14U, [&](KhdaysRef at) {
        u32 anm = 0;
        s32 frame = 0;
        std::memcpy(&anm, KHDAYS_W(at + 8U), 4);
        std::memcpy(&frame, KHDAYS_W(at), 4);
        if (anm == 0 || !khdays_game_ram(anm) || !khdays_game_ram(anm + 0x20U))
            return true;
        const auto *a = static_cast<const unsigned char *>(KHDAYS_W(anm));
        if (std::memcmp(a, "M\0PT", 4) != 0)
            return true;
        u16 names = 0, entries = 0;
        std::memcpy(&names, a + 8, 2);
        std::memcpy(&entries, a + 12 + 6, 2);               // the materials' dictionary at +12: its entries' offset
        const unsigned char *record = a + 12 + entries + 4; // (the first material's record past their header)
        u16 keys = 0, offset = 0;
        std::memcpy(&keys, record, 2);
        std::memcpy(&offset, record + 6, 2);
        if (a[12 + 1] == 0 || keys == 0 || !khdays_game_ram(anm + offset + 4U * keys))
            return true;
        const s32 now = frame >> 12;
        int texture = a[offset + 2];
        for (u16 k = 1; k < keys; ++k) {
            u16 f = 0;
            std::memcpy(&f, a + offset + 4U * k, 2);
            if (f > now)
                break;
            texture = a[offset + 4U * k + 2];
        }
        if (texture >= a[6] || !khdays_game_ram(anm + names + 16U * (texture + 1U)))
            return true;
        const char *name = reinterpret_cast<const char *>(a + names + 16U * texture);
        shown.assign(name, strnlen(name, 16));
        return false;
    });
    return shown;
}

// The joint animations `render_obj` plays: NNSG3dRenderObj anmJnt (+0x10), each NNSG3dAnmObj's
// frame (+0, fx32), ratio (+4, fx32), resAnm (+8: its J0AC) and next (+0x10).
void read_playing(const void *render_obj)
{
    playing.clear();
    materials_playing.clear();
    materials_paths.clear();
    materials_frames.clear();
    if (render_obj == nullptr)
        return;
    u32 mat = 0; // anmMat (+0x08): the material animations, the eyes' pattern among them (NNSG3dAnmObj, as anmJnt's)
    std::memcpy(&mat, static_cast<const unsigned char *>(render_obj) + 0x08, 4);
    each_linked(mat, 0x10U, 0x14U, [&](KhdaysRef at) {
        u32 anm = 0;
        s32 frame = 0;
        std::memcpy(&anm, KHDAYS_W(at + 8U), 4);
        std::memcpy(&frame, KHDAYS_W(at), 4);
        materials_playing.push_back(animation_name(anm));
        materials_paths.push_back(animation_path(anm));
        materials_frames.push_back(static_cast<float>(frame) / 4096.0F);
        return true;
    });
    u32 obj = 0;
    std::memcpy(&obj, static_cast<const unsigned char *>(render_obj) + 0x10, 4);
    each_linked(obj, 0x10U, 0x14U, [&](KhdaysRef at) {
        const auto *a = static_cast<const unsigned char *>(KHDAYS_W(at));
        s32 frame = 0, ratio = 0;
        u32 anm = 0;
        std::memcpy(&frame, a, 4);
        std::memcpy(&ratio, a + 4, 4);
        std::memcpy(&anm, a + 8, 4);
        const std::string &name = animation_name(anm);
        u16 frames = 0;
        if (anm != 0)
            std::memcpy(&frames, static_cast<const unsigned char *>(KHDAYS_W(anm)) + 4, 2);
        playing.push_back({name, static_cast<float>(frame) / 4096.0F, static_cast<float>(ratio) / 4096.0F,
                           static_cast<float>(frames), animation_path(anm)});
        return true;
    });
}

// What is kept by the game's objects (each render object's last draw, its node's mover and state, its nodes' frames
// and its KH2 actor) is forgotten once the object is gone: undrawn for a minute (its memory freed or another's now),
// or for a KH2 actor undrawn for kActorGap (it starts afresh then anyway). Looked over every ten seconds.
void forget_gone(u32 now)
{
    constexpr u32 kGone = 3600, kEvery = 600; // vblanks
    static u32 looked = 0;
    if (now - looked < kEvery)
        return;
    looked = now;
    std::erase_if(drawn_lately, [&](const auto &e) { return now - e.second > kGone; });
    std::erase_if(grounds, [&](const auto &e) { return now - e.second.vblank > kGone; });
    // a node's render object is 0x24 after it (the mover's link, khdays_models_actor_state)
    std::erase_if(actor_states, [&](const auto &e) { return drawn_lately.count(e.first + 0x24U) == 0; });
    std::erase_if(node_results, [&](const auto &e) { return drawn_lately.count(KHDAYS_REF(e.first)) == 0; });
    const unsigned frame = khdays_link_frame();
    std::erase_if(kh2_actors, [&](const auto &e) { return frame - e.second.drawn_frame > kActorGap; });
}

} // namespace khdays::model_parts

using namespace khdays::model_parts;

extern "C" void khdays_walk_model_draw(unsigned model_resource); /* runtime/input/walk.h */
extern "C" void khdays_walk_model_draw_end(void);

// KH2's lights a boss's script has on (runtime/kh2_enemies/shell.h khdays_kh2_enemies_light), for the draw begun: a
// mission world's room takes the room's colour, the other models the objects', KH2's corridors none (their colours an
// effect's)
namespace {
bool lit = false;
float light_room[3], light_objects[3], light_effects[3]; // (the last: the objects' without the map's colour)

void light_tint(const float rgb[3])
{
    khdays_g3d_set_tint(rgb[0], rgb[1], rgb[2]);
}

// Each object's map colour as it moves to the one under it (KH2's YS::OBJ::move_at_bg: at most 16 of 0x80 a channel each
// tick, 60 a second of the game's time; KH1's 4: light_step); a new object, or one unseen for half a second, takes it
// at once
struct FadedLight {
    float rgb[3] = {1.0F, 1.0F, 1.0F};
    unsigned frame = 0;
};
std::unordered_map<const void *, FadedLight> faded_lights;

// Whether a model of the game's is an effect: ba/ef's, one named ef_ (mi/ob's and the cutscenes': Tinker Bell's glow is
// 69.z's ef_tink), a weapon's trail or hit
bool effect_model(const char *file, u32 offset)
{
    if (std::strncmp(file, "ba/ef/", 6) == 0)
        return true;
    char name[160];
    if (khdays_names_model(file, offset, name, sizeof(name)) == 0)
        return false;
    const std::string_view n(name), model = n.substr(n.rfind('/') + 1);
    return model.starts_with("ef_") || model.ends_with("_trace") || model.ends_with("_hit");
}

void fade_light(const void *object, float rgb[3], bool keep)
{
    const unsigned now = khdays_link_frame();
    if (faded_lights.size() > 1024)
        for (auto it = faded_lights.begin(); it != faded_lights.end();)
            it = now - it->second.frame > 600U ? faded_lights.erase(it) : std::next(it);
    const auto [it, fresh] = faded_lights.try_emplace(object);
    FadedLight &f = it->second;
    const double ticks = static_cast<double>(now - f.frame) * khdays_link_frame_seconds() * 60.0;
    const bool snap = fresh || now < f.frame || ticks > 30.0;
    const float step = static_cast<float>(ticks) * khdays::kh2_map::light_step();
    for (int c = 0; c < 3 && (fresh || !keep); ++c)
        f.rgb[c] = snap ? rgb[c] : f.rgb[c] + std::clamp(rgb[c] - f.rgb[c], -step, step);
    f.frame = now;
    std::copy(f.rgb, f.rgb + 3, rgb);
}
} // namespace

extern "C" void khdays_models_draw_begin(const void *resource, const void *render_obj)
{
    khdays_kh2_effects_trace_draw(resource, depth);
    last_draw_frame = khdays_link_frame();
    if (render_obj != nullptr)
        drawn_lately[KHDAYS_REF(render_obj)] = khdays_events_vblank_count();
    if (depth == 0) {
        forget_gone(khdays_events_vblank_count());
        begun_object = render_obj;
        begun_resource = resource;
        khdays_g3d_draw_begin(resource); /* the polygons' key */
        lit = khdays_kh2_enemies_light(light_room, light_objects) != 0;
        // standing in a KH2 map: its light colour there (rooms/kh2_map.h), with a boss's lights
        float on[3], at[3];
        light_index_now = -1;
        if (khdays::kh2_map::light(on, &light_index_now, at)) {
            fade_light(render_obj != nullptr ? render_obj : resource, on,
                       light_index_now == khdays::kh2_map::kNoGroundUnder);
            for (int c = 0; c < 3; ++c) {
                light_room[c] = lit ? light_room[c] : 1.0F;
                light_effects[c] = lit ? light_objects[c] : 1.0F;
                light_objects[c] = (lit ? light_objects[c] : 1.0F) * on[c];
            }
            lit = true;
            if (tracing_light() && light_said < 400) {
                const auto [it, fresh] = light_index_of.try_emplace(resource, light_index_now);
                if (fresh || it->second != light_index_now) {
                    it->second = light_index_now;
                    ++light_said;
                    khdays_log("kh2 map: light colour %d (%.2f %.2f %.2f) for model %p at %.2f %.2f %.2f (the room's "
                               "units)",
                               light_index_now, static_cast<double>(on[0]), static_cast<double>(on[1]),
                               static_cast<double>(on[2]), resource, static_cast<double>(at[0]),
                               static_cast<double>(at[1]), static_cast<double>(at[2]));
                }
            }
        }
        for (int c = 0; c < 3; ++c)
            tint_now[c] = lit ? light_objects[c] : 1.0F;
        if (lit)
            light_tint(light_objects);
        if (resource != nullptr) {
            khdays_walk_model_draw(KHDAYS_REF(resource)); /* the Walk mod: the player's weapon to the hand */
        }
    }
    if (depth > 0) {
        if (outer.size() <= static_cast<std::size_t>(depth))
            outer.resize(static_cast<std::size_t>(depth) + 1);
        outer[static_cast<std::size_t>(depth)] = active;
        ++depth;
        active = nullptr;
        return;
    }
    ++depth;
    drawn_animation = next_animation;
    next_animation = 0;
    const bool hd = khdays_textures_hd() != 0;
    if (resource == nullptr) {
        return;
    }
    kh2_enemy_drawn = khdays_kh2_enemies_draw_begin(resource, render_obj) != 0;
    if (kh2_enemy_drawn) {
        return; /* a KH2 enemy drawn in its place */
    }
    const char *file = nullptr;
    u32 offset = 0, run = 0;
    const bool known = khdays_origin_of_ram(KHDAYS_REF(resource), &file, &offset, &run) != 0; // its DS address
    // a `weapon_model` line's weapon, its body drawn lately: its node of the line's name, placed in
    // khdays_models_node_placed (a KH2 effect drawn in its place too: one drawn along the node, `node`)
    weapon_model_nodes.clear();
    for (std::size_t h = 0; known && h < weapon_model_holds.size(); ++h) {
        const WeaponModelHold &hold = weapon_model_holds[h];
        if (khdays_events_vblank_count() - hold.vblank >= 60U || std::strstr(file, hold.file.c_str()) == nullptr)
            continue;
        // its node of the line's name, from the model's node dictionary: NNSG3dResMdl's nodeInfo at +0x40, an
        // NNSG3dResDict (numEntry at +1, ofsEntry at +6), its entries' header's ofsName at +2, names 16 bytes each
        // (the SDK's layout, include/nnsys/g3d.h; checked on Zexion's books). The file's other models (pages,
        // effects, swing traces) have no such node and are left alone
        int index = -1;
        const u32 mdl = KHDAYS_REF(resource), dict = mdl + 0x40U;
        if (khdays_game_ram(mdl) && khdays_game_ram(dict + 8U)) {
            const u32 count = *static_cast<const std::uint8_t *>(KHDAYS_W(dict + 1U));
            const u32 header = dict + *static_cast<const std::uint16_t *>(KHDAYS_W(dict + 6U));
            const u32 names =
                khdays_game_ram(header + 4U) ? header + *static_cast<const std::uint16_t *>(KHDAYS_W(header + 2U)) : 0U;
            // the line's node, or any of its names separated by commas (Demyx's sitars name theirs two ways)
            const std::string wanted = "," + hold.node + ",";
            for (u32 i = 0; names != 0U && i < count && khdays_game_ram(names + 16U * i + 15U); ++i) {
                const char *text = static_cast<const char *>(KHDAYS_W(names + 16U * i));
                if (wanted.find("," + std::string(text, strnlen(text, 16)) + ",") != std::string::npos) {
                    index = static_cast<int>(i);
                    break;
                }
            }
        }
        if (index >= 0)
            weapon_model_nodes.emplace_back(index, h);
        static std::set<std::string> told; // once a model and line: whether the model carries the line's node
        if (told.size() < 512 && told.insert(std::string(file) + "@" + std::to_string(offset) + " " + hold.node).second)
            khdays_log("models: weapon_model %s@%x: %s", file, offset,
                       index >= 0
                           ? ("node " + hold.node + " is " + std::to_string(index) + ": placed by the body").c_str()
                           : ("no node " + hold.node + ": left as the game draws it").c_str());
    }
    corridor_drawn = khdays_kh2_corridors_begin(resource, render_obj) != 0;
    if (corridor_drawn) {
        weapon_model_nodes.clear();
        if (lit)
            khdays_g3d_set_tint(1.0F, 1.0F, 1.0F);
        return; /* KH2's corridor drawn in its place, with or without HD graphics */
    }
    effect_drawn = khdays_kh2_effects_begin(resource, render_obj) != 0;
    if (effect_drawn || !known) {
        return; /* a KH2 effect drawn in its place */
    }
    if (std::strstr(file, "mi/wd/wd_") != nullptr && khdays_kh2_enemies_map_hidden() != 0) {
        room_hidden = true;
        return; /* the map hidden by a KH2 enemy's script: its matrices sent, nothing drawn */
    }
    const bool of_map = khdays::kh2_map::claims(file, offset);
    if (lit && (of_map || std::strstr(file, "mi/wd/wd_") != nullptr))
        light_tint(light_room); /* (the room's colour, not an object's: a part of the map drawn in an object's place
                                   too, its own vertex colours KH2's light on it already) */
    if (lit && light_index_now >= 0 && !khdays::kh2_map::lights_effects() && effect_model(file, offset)) {
        light_tint(light_effects);
        std::copy(light_effects, light_effects + 3, tint_now);
    }
    if (of_map) {
        kh2_map_drawn = true;
        shapes = 0; /* its own: the room's material taken at its first shape, not the last mod model's left over */
        model_start = static_cast<const unsigned char *>(resource); /* (its kept shapes' lists are found by it) */
        kh2_kept = &kept_of_map(file, offset);
        /* (its joint animation's progress: Days's lift, Ov020_StepWallView, is its room model's one animation, held
           at its last frame when it has played, length - 1: Ov002_UpdatePeerAnimationsAndExit) */
        const GameAnimation played = game_animation(drawn_animation);
        const float last = played.frames - 1.0F;
        khdays::kh2_map::begin(file, offset,
                               last > 0.0F ? std::fmin(1.0F, std::fmax(0.0F, played.frame / last)) : -1.0F);
        khdays::kh2_map::eyes(pattern_texture(render_obj)); /* (a `kh1_eyes` face follows the game model's eyes) */
        khdays::kh2_map::clip(played.name, played.frames > 0.0F ? played.frame : -1.0F); /* (and `kh1_follow`) */
        return; /* a KH2 map drawn in the room model's place, with or without HD graphics */
    }
    khdays_g3d_unfogged(khdays::kh2_map::object_unfogged(file, offset) ? 1 : 0); /* (the game's model as it is) */
    if (std::array<float, 3> own{}; khdays::kh2_map::object_tint(file, offset, own)) {
        std::copy(own.begin(), own.end(), tint_now);
        light_tint(own.data());
        lit = object_tinted = true;
    }
    if (khdays::kh2_map::object_shift(file, offset, object_shift)) {
        object_shifted = true;
        float vector[16], projection[16];
        khdays_g3d_matrices(object_base, vector, projection);
        return; /* the game's model, moved onto the map (khdays_models_shape) */
    }
    // HD off: only a mission world's rooms and the mods' characters (their own folders, ba/ch/c<number>/)
    if (!hd && std::strstr(file, "mi/wd/wd_") == nullptr && std::strncmp(file, "ba/ch/c", 7) != 0) {
        return;
    }
    char key[160];
    std::snprintf(key, sizeof(key), "%s@%x", file, offset);
    auto it = models.find(key);
    if (it == models.end()) {
        char name[160], relative[200], path[260];
        std::unique_ptr<Model> loaded;
        const bool named = khdays_names_model(file, offset, name, sizeof(name)) != 0;
        if (named && khdays_characters_model(name, path, sizeof(path))) {
            loaded = load(name, path, file, offset);
            if (loaded) {
                loaded->character = true;
                khdays_log("models: %s drawn from %s, a mod's character", name, path);
            }
        } else if (named && khdays_rooms_model(name, path, sizeof(path))) {
            loaded = load(name, path, file, offset); /* a room a mod adds: its own model */
            if (loaded) {
                loaded->room = true;
                khdays_log("models: %s drawn from %s, a room a mod adds", name, path);
            }
        } else if (named) {
            /* glTF first, then binary glTF, FBX and KH2's */
            for (const char *extension : {".gltf", ".glb", ".fbx", ".mdlx"}) {
                std::snprintf(relative, sizeof(relative), "graphics/%s%s", name, extension);
                if (khdays_mods_find(relative, path, sizeof(path))) {
                    loaded = load(name, path, file, offset);
                    if (loaded && room_of_replaced_world(name, path)) {
                        loaded->room = true;
                        khdays_log(
                            "models: %s drawn from %s, its world replaced by the same mod (with HD graphics on or off)",
                            name, path);
                    }
                    break;
                }
            }
            if (tracing()) {
                std::fprintf(stderr, "models: %s drawn%s\n", name, loaded ? ", replaced" : "");
            }
        }
        it = models.emplace(key, std::move(loaded)).first;
    }
    active = it->second.get();
    if (lit && active != nullptr && active->room)
        light_tint(light_room);
    if (active != nullptr && !hd && !active->room && !active->character) {
        active = nullptr;
    }
    if (active != nullptr && active->setting >= 0 && !khdays_hud_setting(active->setting)) {
        active = nullptr; /* its switch off: the game's own */
    }
    model_start = static_cast<const unsigned char *>(resource);
    if (active != nullptr && active->own) {
        active->own->world_now = own_pose(*active); /* its pose before its nodes: its weapon's */
    }
    if (active != nullptr) {
        shapes = 0;
        limit_shape_drawn = false;
        drawn_lists.clear();
        node_matrix.assign(active->node_rest_inverse.size(), kIdentity);
        node_sent.assign(active->node_rest_inverse.size(), 0);
        saved_joints.clear();
        read_playing(render_obj);
        drawn_object = render_obj;
        {
            float start[16], vecm[16], proj[16];
            khdays_g3d_matrices(start, vecm, proj);
            std::copy(start, start + 16, drawn_start.begin());
            float base[16], camera[16];
            drawn_base_kind = khdays_g3d_base(base);
            std::copy(base, base + 16, drawn_base.begin());
            drawn_has_camera = khdays_g3d_camera(camera) != 0;
            if (drawn_has_camera)
                std::copy(camera, camera + 16, drawn_camera.begin());
        }
        if (tracing()) { // what to name in <model>.motions.txt, when it changes
            static std::string said;
            std::string now = active->name + ":";
            for (const Playing &p : playing)
                now += " " + (p.name.empty() ? std::string("(unnamed)") : p.name);
            if (now != said)
                khdays_log("models: %s", now.c_str());
            said = now;
        }
    }
}

extern "C" void khdays_models_draw_animation(unsigned animation)
{
    next_animation = animation;
}

extern "C" void khdays_models_node(unsigned node, int sent)
{
    if (corridor_drawn && depth == 1 && sent)
        khdays_kh2_corridors_node(node);
    if (depth == 1 && sent) // a character's root for KH2 effects placed on it (`root`)
        khdays_kh2_effects_model_node(begun_resource, begun_object, node);
    if (active == nullptr || !sent || node >= node_matrix.size()) {
        return;
    }
    float pos[16], vecm[16], proj[16];
    khdays_g3d_matrices(pos, vecm, proj);
    std::copy(pos, pos + 16, node_matrix[node].begin());
    node_sent[node] = 1;
}

// MTX_MODE 2 (the position and vector matrices), MTX_LOAD_4x4: the DS's rows are these columns
void load_position(const Mat &m)
{
    const uint32_t mode = 2;
    khdays_g3d_command(0x10, &mode);
    uint32_t words[16];
    for (std::size_t i = 0; i < 16; ++i)
        words[i] = static_cast<uint32_t>(static_cast<int32_t>(std::lround(m[i] * 4096.0F)));
    khdays_g3d_command(0x16, words);
}

// Each `weapon_model` line's node as last placed (place_weapon_model), in the world: khdays_models_weapon_model_node
struct PlacedNode final {
    Mat world = kIdentity, camera = kIdentity, projection = kIdentity;
    unsigned frame = 0;
};
std::unordered_map<std::string, PlacedNode> placed_nodes;

// `place` loaded as the node's position matrix in the draw now going on (projection `proj`): kept in the world
void remember_placed(const std::string &node, const Mat &place, const float proj_f[16])
{
    Mat proj, to_world;
    std::copy(proj_f, proj_f + 16, proj.begin());
    PlacedNode &n = placed_nodes[node];
    draw_space(proj, to_world, n.camera, n.projection);
    n.world = mul(to_world, place);
    n.frame = khdays_link_frame();
}

// A `weapon_model` weapon's node as the game has just placed it (NNSi_G3dFuncSbc_NODEDESC, before its matrix is stored
// for what hangs from it): the game's grip (that matrix) and KH2's (the bone on the hand in the KH2 motions), both on the
// body's hand as drawn, mixed by KH2's share so a fade turns it once from one to the other; its own scale kept. A paired
// hand first carries the game's place as the game's hand node carries it, as `weapon ... hand`.
void place_weapon_model(const WeaponModelHold &hold)
{
    if (hold.on_weapon) { // the KH2 weapon's bone as the body last drew it, the line's turn on it
        const Holder *body = holder_of_body(hold.owner);
        if (body == nullptr || !hold_current(body->weapon.serial, hold.seen))
            return; // (its body hidden: the node not placed, what is drawn along it hidden too)
        float pos[16], vecm[16], proj[16];
        khdays_g3d_matrices(pos, vecm, proj);
        Mat out = mul(body->weapon.blade, hold.grip);
        for (std::size_t c = 0; c < 3; ++c) { // the node's own scale kept, the frame's taken out
            const float own = length({pos[c * 4], pos[c * 4 + 1], pos[c * 4 + 2]});
            const float has = length({out[c * 4], out[c * 4 + 1], out[c * 4 + 2]});
            for (std::size_t e = 0; e < 3; ++e)
                out[c * 4 + e] *= has > 1e-9F ? own / has : 1.0F;
        }
        load_position(out);
        remember_placed(hold.node, out, proj);
        return;
    }
    const float share = hold.kh2_share;
    const bool kh2 = share > 0.001F && hold.grip_valid;
    if (!kh2 && !hold.carry)
        return;
    float pos[16], vecm[16], proj[16];
    khdays_g3d_matrices(pos, vecm, proj);
    Mat game;
    std::copy(pos, pos + 16, game.begin());
    if (hold.carry) { // carried by the drawn hand as `weapon ... hand` (let_go)
        const Mat &game_hand = hold.game_hand, &hand_node = hold.hand_node;
        float loose = 0.0F;
        const Mat carried = khdays::models::let_go(mul(hand_node, mul(inverse(game_hand), game)), game, game_hand,
                                                   apart(hand_node, game_hand), hold.reach, &loose);
        // KHDAYS_TRACE_MODELS: now and then, how far the game holds it from its hand, how much the carry lets it go,
        // and how many vblanks old the body's hand is (drawn after the weapon in a frame: one)
        if (tracing()) {
            static u32 told = 0;
            const u32 now = khdays_events_vblank_count();
            if (now - told >= 10U) {
                told = now;
                khdays_log("models: weapon_model %s: %.1f cm from the game's hand (reach %.1f), let go %.2f, hand %u "
                           "vblanks old, KH2 share %.2f",
                           hold.node.c_str(), static_cast<double>(distance(game, game_hand) * 100.0F),
                           static_cast<double>(hold.reach * 100.0F), static_cast<double>(loose), now - hold.vblank,
                           static_cast<double>(hold.kh2_share));
            }
        }
        game = carried;
        if (!kh2) {
            load_position(game);
            remember_placed(hold.node, game, proj);
            return;
        }
    }
    // each frame's axes made unit, their lengths kept: the hand's (the body's scale) and the weapon's own
    const auto unit = [](Mat m, std::array<float, 3> &lengths) {
        for (std::size_t c = 0; c < 3; ++c) {
            lengths[c] = length({m[c * 4], m[c * 4 + 1], m[c * 4 + 2]});
            for (std::size_t e = 0; e < 3; ++e)
                m[c * 4 + e] /= lengths[c] > 1e-9F ? lengths[c] : 1.0F;
        }
        return m;
    };
    std::array<float, 3> body{}, own{};
    const Mat hand = unit(hold.hand, body), weapon = unit(game, own);
    const Mat game_grip = mul(inverse(hand), weapon);
    Mat kh2_grip = hold.grip; // the hand's own units (the model's metres): the body's scale on its place
    for (std::size_t e = 0; e < 3; ++e)
        kh2_grip[12 + e] *= body[0];
    Mat grip = khdays::models::attached_frame(game_grip, kh2_grip, share);
    for (std::size_t e = 0; e < 3; ++e)
        grip[12 + e] = game_grip[12 + e] + (kh2_grip[12 + e] - game_grip[12 + e]) * share;
    Mat out = mul(hand, grip);
    for (std::size_t c = 0; c < 3; ++c)
        for (std::size_t e = 0; e < 3; ++e)
            out[c * 4 + e] *= own[c];
    load_position(out);
    remember_placed(hold.node, out, proj);
}

extern "C" void khdays_models_node_placed(unsigned node, int sent)
{
    for (const auto &[index, hold] : weapon_model_nodes)
        if (depth == 1 && sent && static_cast<int>(node) == index && hold < weapon_model_holds.size()) {
            place_weapon_model(weapon_model_holds[hold]);
            return;
        }
    if (active == nullptr || !active->own || !sent)
        return;
    const OwnSkeleton &o = *active->own;
    const OwnSkeleton::Held *held = nullptr;
    for (const OwnSkeleton::Held &h : o.held) {
        if (h.game_node == static_cast<int>(node))
            held = &h;
    }
    if (held == nullptr || held->bone < 0 || static_cast<std::size_t>(held->bone) >= o.world_now.size())
        return;
    // the model's place: its first node drawn so far, as the joints' (draw)
    int first = -1;
    for (std::size_t g = 0; g < node_sent.size() && first < 0; ++g) {
        if (node_sent[g])
            first = static_cast<int>(g);
    }
    if (first < 0)
        return;
    Mat s = kIdentity;
    s[0] = s[5] = s[10] = active->scale;
    const Mat root =
        mul(node_matrix[static_cast<std::size_t>(first)], active->node_rest_inverse[static_cast<std::size_t>(first)]);
    Mat hand = mul(mul(root, s), mul(o.world_now[static_cast<std::size_t>(held->bone)], held->fix));
    for (std::size_t c = 0; c < 11 && active->weapon_scale != 1.0F; ++c)
        hand[c] *= active->weapon_scale; // [model] weapon_scale: its weapons at that size
    // MTX_MODE 2 (the position and vector matrices), MTX_LOAD_4x4: the DS's rows are these columns
    const uint32_t mode = 2;
    khdays_g3d_command(0x10, &mode);
    uint32_t words[16];
    for (int i = 0; i < 16; ++i)
        words[i] =
            static_cast<uint32_t>(static_cast<int32_t>(std::lround(hand[static_cast<std::size_t>(i)] * 4096.0F)));
    khdays_g3d_command(0x16, words);
}

// Ov022_EnterActorState (through controls_hooks.c's khdays_controls_actor_entered_state): an actor's state as it entered it,
// by its scene node (actor +0x20, whose render object is at +0x24 as the ground's link has it), when it entered it,
// and when it last left state 5 (damage in the air, a launch included: Ov022_ResolveGuardBreakState)
extern "C" void khdays_models_actor_state(int actor, int state)
{
    const auto a = static_cast<KhdaysRef>(actor);
    if (a == 0 || !khdays_game_ram(a + 0x20) || !khdays_game_ram(a + 0x23))
        return;
    KhdaysRef node = 0;
    std::memcpy(&node, KHDAYS_W(a + 0x20), 4);
    if (node == 0)
        return;
    ActorState &s = actor_states[node]; // (forgotten with its object: forget_gone)
    const u32 now = khdays_events_vblank_count();
    if (s.state == kAirDamageState && state != kAirDamageState)
        s.left_air = now;
    s.state = state;
    s.entered = now;
}

extern "C" void khdays_models_actor_ground(void *mover)
{
    KhdaysRef owner = 0;
    std::memcpy(&owner, mover, 4);
    if (owner == 0)
        return;
    grounds[owner] = {KHDAYS_REF(mover), khdays_events_vblank_count()}; // (forgotten unseen: forget_gone)
}

// NNS_G3dGetResultMtx (prepare.py HOOKS): a replaced model's node as the model's joint carries it, in the matrices the
// game reads back after the draw (MtxFx43 position, MtxFx33 direction; either may be null); 0 when not replaced
extern "C" int khdays_models_result_matrix(const void *render_obj, unsigned node, s32 *position, s32 *direction)
{
    const auto it = node_results.find(render_obj);
    if (it == node_results.end() || node >= it->second.size() || !it->second[node].first)
        return 0;
    const Mat &mtx = it->second[node].second;
    if (position != nullptr)
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 3; ++r)
                position[c * 3 + r] = static_cast<s32>(std::lround(mtx[static_cast<std::size_t>(c * 4 + r)] * 4096.0F));
    if (direction != nullptr)
        for (int c = 0; c < 3; ++c) {
            const float l = length({mtx[static_cast<std::size_t>(c * 4)], mtx[static_cast<std::size_t>(c * 4 + 1)],
                                    mtx[static_cast<std::size_t>(c * 4 + 2)]});
            for (int r = 0; r < 3; ++r)
                direction[c * 3 + r] = static_cast<s32>(
                    std::lround(l > 0.0F ? mtx[static_cast<std::size_t>(c * 4 + r)] / l * 4096.0F : 0.0F));
        }
    return 1;
}

extern "C" void khdays_models_joint_saved(void *matrix, unsigned node)
{
    // a `weapon` line's node, on a KH2 bone or carried by a hand (`weapon ... hand`), or a mod's character's node on
    // its joint
    if (active != nullptr && depth == 1 &&
        ((node < active->kh2_weapon.size() && active->kh2_weapon[node] >= 0) ||
         (node < active->kh2_weapon_hand.size() && active->kh2_weapon_hand[node] >= 0) ||
         (active->attached_on_joints && node < active->node_joint.size() && active->node_joint[node] >= 0)))
        saved_joints.emplace_back(matrix, node);
}

// The same, the matrix given by its address in the game's memory (the camp menus' model: Ov025/Ov008
// RefreshMatchingMatrices keep it in their object, reached through plain addresses)
extern "C" void khdays_models_joint_saved_at(unsigned matrix, unsigned node)
{
    if (khdays_game_ram(matrix) && khdays_game_ram(matrix + 0x2fU))
        khdays_models_joint_saved(KHDAYS_W(matrix), node);
}

namespace {
// A shape's list with its matrix commands run and its drawing left out: packed words of up to four command
// numbers, each command's parameters after them in order. 1: left out.
int matrices_only(const void *list, unsigned int size)
{
    const auto *words = static_cast<const uint32_t *>(list);
    const unsigned int count = list != nullptr ? size / 4U : 0U;
    for (unsigned int i = 0; i < count;) {
        const uint32_t packed = words[i++];
        for (int b = 0; b < 4; ++b) {
            const unsigned command = (packed >> (8 * b)) & 0xffU;
            const int n = khdays_g3d_param_count(command);
            if (n < 0)
                continue; // no command (0: a free slot of the word)
            if (i + static_cast<unsigned int>(n) > count)
                return 1;
            if (command >= 0x10U && command <= 0x1cU)
                khdays_g3d_command(command, &words[i]);
            i += static_cast<unsigned int>(n);
        }
    }
    return 1;
}
} // namespace

extern "C" int khdays_models_shape(const void *list, unsigned int size)
{
    if (active == nullptr) {
        if ((kh2_enemy_drawn || room_hidden) && depth == 1)
            return matrices_only(list, size);
        if (kh2_map_drawn && depth == 1) {
            if (shapes++ == 0)
                khdays_g3d_material(&material); /* the room's: the map is drawn with it */
            KhdaysG3dMaterial now;
            khdays_g3d_material(&now);
            const bool found = model_start != nullptr && list != nullptr;
            const auto at =
                found ? static_cast<std::uint32_t>(static_cast<const unsigned char *>(list) - model_start) : 0U;
            khdays::kh2_map::shape(now, at); /* (a map's group model: its state as this shape is drawn) */
            if (kh2_kept != nullptr && found) {
                const auto kept = kh2_kept->find(at);
                if (kept != kh2_kept->end())
                    return draw_kept(kept->second, list, size); /* a `keep` shape: the game's, on the map */
            }
            return matrices_only(list, size);
        }
        if (object_shifted && depth == 1 && list != nullptr)
            return draw_shifted(list, size);
        if (!(corridor_drawn || effect_drawn) || depth != 1)
            return 0; /* the game's own (or a draw inside the oval's) */
        if (corridor_drawn)
            khdays_kh2_corridors_shape();
        else if (!khdays_kh2_effects_shape(list))
            return 0; /* a weapon's trail with no mod's weapon drawn: the game's */
        return matrices_only(list, size);
    }
    if (shapes++ == 0) {
        khdays_g3d_material(&material);
    }
    if (!active->limit_lists.empty() && model_start != nullptr && list != nullptr &&
        active->limit_lists.count(static_cast<std::uint32_t>(static_cast<const unsigned char *>(list) - model_start)) !=
            0)
        limit_shape_drawn = true;
    if (!active->lay_lists.empty() && model_start != nullptr && list != nullptr)
        drawn_lists.push_back(static_cast<std::uint32_t>(static_cast<const unsigned char *>(list) - model_start));
    // a shape of a node the mod's model keeps: the game's own, sent
    if (!active->kept_lists.empty() && model_start != nullptr && list != nullptr &&
        active->kept_lists.count(static_cast<std::uint32_t>(static_cast<const unsigned char *>(list) - model_start)) !=
            0) {
        return 0;
    }
    if (khdays_shadow_sprite_active())
        return 0; // retain the original flat shadow until its animated replacement is ready
    return matrices_only(list, size);
}

extern "C" void khdays_models_room_scroll(float ratio)
{
    room_scroll = ratio;
}

extern "C" int khdays_models_joint_point(const char *model, const char *joint, float along, const float offset[3],
                                         float at[3], float frame_of_joint[16], float camera[16], float projection[16],
                                         float *metre, unsigned *frame)
{
    if (model == nullptr || joint == nullptr)
        return 0;
    const WatchedJoints &watched = watched_joints[model]; // the first ask starts watching it
    if (watched.model == nullptr)
        return 0;
    for (std::size_t j = 0; j < watched.model->joints.size(); ++j) {
        const Joint &jt = watched.model->joints[j];
        if (jt.name != joint)
            continue;
        const WatchedDraw *found = nullptr; // the last draw that placed it
        for (const WatchedDraw &d : watched.draws)
            if (j < d.skin.size() && (d.placed.empty() || (j < d.placed.size() && d.placed[j])) &&
                (found == nullptr || d.frame > found->frame))
                found = &d;
        if (found == nullptr)
            return 0;
        const WatchedDraw &w = *found;
        // the joint's own frame at rest is the inverse of its inverse bind (the file's units, metres); the skin
        // places that rest where the model was drawn, at the model's scale; then into the world
        const Mat place = mul(w.to_world, mul(w.skin[j], inverse(jt.inverse_bind)));
        const float own = watched.model->scale != 0.0F ? jt.length / watched.model->scale : jt.length;
        const auto p = point(place, {along * own + offset[0], offset[1], offset[2]});
        for (std::size_t c = 0; c < 3; ++c)
            at[c] = p[c];
        std::copy(place.begin(), place.end(), frame_of_joint);
        std::copy(w.camera.begin(), w.camera.end(), camera);
        std::copy(w.projection.begin(), w.projection.end(), projection);
        // the frame's size whichever way it turns (its volume's cube root; a row's length changes with the turn when
        // the world from the game's camera is not evenly scaled)
        const float det = place[0] * (place[5] * place[10] - place[6] * place[9]) -
                          place[1] * (place[4] * place[10] - place[6] * place[8]) +
                          place[2] * (place[4] * place[9] - place[5] * place[8]);
        *metre = std::cbrt(std::fabs(det));
        *frame = w.frame;
        return 1;
    }
    return 0;
}

extern "C" int khdays_models_body_node(const char *node, const float near[3], float within, unsigned since,
                                       const void **body, float frame_of_joint[16], float camera[16],
                                       float projection[16], float *metre)
{
    if (node == nullptr || body == nullptr)
        return 0;
    auto &bodies = body_nodes[node]; // the first ask starts watching it
    const unsigned now = khdays_link_frame();
    // (a frame past the one now: drawn before the count began anew)
    const auto recent = [&](const BodyNode &b) { return now - b.frame <= now - since; };
    const BodyNode *found = nullptr;
    if (*body != nullptr) {
        const auto it = bodies.find(*body);
        if (it != bodies.end() && recent(it->second))
            found = &it->second;
    } else if (near != nullptr) {
        float best = within * within;
        for (auto it = bodies.begin(); it != bodies.end();) {
            if (now - it->second.frame > 600U) { // gone ten seconds: forgotten
                it = bodies.erase(it);
                continue;
            }
            const auto at = point(it->second.place, {0.0F, 0.0F, 0.0F});
            float d2 = 0.0F;
            for (std::size_t c = 0; c < 3; ++c)
                d2 += (at[c] - near[c]) * (at[c] - near[c]);
            if (recent(it->second) && d2 <= best) {
                best = d2;
                found = &it->second;
                *body = it->first;
            }
            ++it;
        }
    }
    if (found == nullptr)
        return 0;
    const Mat &place = found->place;
    std::copy(place.begin(), place.end(), frame_of_joint);
    std::copy(found->camera.begin(), found->camera.end(), camera);
    std::copy(found->projection.begin(), found->projection.end(), projection);
    const float det = place[0] * (place[5] * place[10] - place[6] * place[9]) -
                      place[1] * (place[4] * place[10] - place[6] * place[8]) +
                      place[2] * (place[4] * place[9] - place[5] * place[8]);
    *metre = std::cbrt(std::fabs(det));
    return 1;
}

extern "C" int khdays_models_held_blade(const char *model, float blade[16], float camera[16], float projection[16],
                                        float *metre, unsigned *frame)
{
    if (model == nullptr)
        return 0;
    const Holder *h = holder_for_name(model);
    if (h == nullptr || h->weapon.link_frame == 0U)
        return 0;
    const Mat world = mul(h->weapon.to_world, h->weapon.blade);
    std::copy(world.begin(), world.end(), blade);
    std::copy(h->weapon.camera.begin(), h->weapon.camera.end(), camera);
    std::copy(h->weapon.projection.begin(), h->weapon.projection.end(), projection);
    const float det = world[0] * (world[5] * world[10] - world[6] * world[9]) -
                      world[1] * (world[4] * world[10] - world[6] * world[8]) +
                      world[2] * (world[4] * world[9] - world[5] * world[8]);
    *metre = std::cbrt(std::fabs(det));
    *frame = h->weapon.link_frame;
    return 1;
}

extern "C" int khdays_models_weapon_model_node(const char *node, float world[16], float camera[16],
                                               float projection[16], unsigned *frame)
{
    if (node == nullptr)
        return 0;
    const auto it = placed_nodes.find(node);
    if (it == placed_nodes.end() || it->second.frame != last_draw_frame) // (not placed in the frame drawn last)
        return 0;
    std::copy(it->second.world.begin(), it->second.world.end(), world);
    std::copy(it->second.camera.begin(), it->second.camera.end(), camera);
    std::copy(it->second.projection.begin(), it->second.projection.end(), projection);
    *frame = it->second.frame;
    return 1;
}

extern "C" void khdays_models_flash(const char *model, unsigned rgb, float frames)
{
    if (model == nullptr || !(frames > 0.0F))
        return;
    flashes[model] = {rgb & 0xffffffu, khdays_link_frame(), frames};
    if (tracing_flashes())
        khdays_log("models: %s flashes from frame %u, colour %06x over %.1f of KH2's frames", model,
                   khdays_link_frame(), rgb & 0xffffffu, static_cast<double>(frames));
}

extern "C" void khdays_models_dialogue_speaker(int portrait)
{
    dialogue_speaker = portrait;
    dialogue_typing = false;
}

extern "C" void khdays_models_dialogue_typed(void)
{
    dialogue_typed = khdays_events_vblank_count();
    dialogue_typing = true;
}

extern "C" void khdays_models_draw_end(void)
{
    if (depth <= 0) {
        return;
    }
    if (--depth != 0) {
        active = outer[static_cast<std::size_t>(depth)];
        return;
    }
    khdays_walk_model_draw_end();
    weapon_model_nodes.clear();
    // its polygons inside the game model's draw: keyed by the draw for the
    // pictures between lists (g3d_interp.c), not among the loose ones, whose
    // number moves with every effect's
    // (`game_visibility off`: also when the game's visibility animation hid every shape, its nodes still placed)
    if (active != nullptr && shapes == 0 && !active->game_visibility) {
        khdays_g3d_material(&material);
        shapes = 1;
    }
    // `held <joint> body`: hidden while its body is, not drawn where the body was last seen
    if (active != nullptr && shapes > 0 && active->held_body && !active->held_rest) {
        const Holder *h = holder_for(*active);
        if (h != nullptr && !h->weapon.pose.empty() && !hold_current(h->weapon.serial, active->held_seen))
            shapes = 0;
    }
    if (kh2_map_drawn && shapes > 0)
        khdays::kh2_map::end(material);
    if (active != nullptr && shapes > 0) {
        draw(*active);
    } else if (active == nullptr) {
        node_results.erase(begun_object); /* drawn as the game's: what is attached to it reads the game's nodes */
    }
    khdays_g3d_draw_end();
    if (lit) {
        khdays_g3d_set_tint(1.0F, 1.0F, 1.0F);
        lit = false;
    }
    active = nullptr;
    corridor_drawn = false;
    kh2_enemy_drawn = false;
    room_hidden = false;
    kh2_map_drawn = false;
    kh2_kept = nullptr;
    object_shifted = false;
    if (object_tinted)
        khdays::kh2_map::object_tint_end();
    object_tinted = false;
    khdays_g3d_unfogged(0);
    effect_drawn = false;
}

// khdays-secondary-replay's `--days`: one draw of the mod's model for the game model at `file`@`offset`, its nodes at
// `nodes` (the game's world matrices) and the game playing `animations` (name, frame, share, length in frames), posed by
// draw() up to the cloth: each joint's frame (model space, unscaled), its KH2 bone (-1 none), and per animation the KH2
// slot and section it plays (-1 none). False: no mod model for it, or not that many nodes.
bool khdays_models_offline_pose(const char *file, unsigned offset, const std::vector<std::array<float, 16>> &nodes,
                                const std::vector<std::tuple<std::string, float, float, float>> &animations,
                                std::vector<std::array<float, 16>> &joints, std::vector<int> &kh2_bones,
                                std::vector<std::pair<int, float>> &played)
{
    char key[160];
    std::snprintf(key, sizeof(key), "%s@%x", file, offset);
    auto it = models.find(key);
    if (it == models.end()) {
        char name[160], relative[200], path[260];
        std::unique_ptr<Model> loaded;
        if (khdays_names_model(file, offset, name, sizeof(name)) != 0)
            for (const char *extension : {".gltf", ".glb", ".fbx", ".mdlx"}) {
                std::snprintf(relative, sizeof(relative), "graphics/%s%s", name, extension);
                if (khdays_mods_find(relative, path, sizeof(path))) {
                    loaded = load(name, path, file, offset);
                    break;
                }
            }
        it = models.emplace(key, std::move(loaded)).first;
    }
    Model *m = it->second.get();
    if (m == nullptr || nodes.size() != m->node_rest_inverse.size())
        return false;
    active = m;
    shapes = 1;
    drawn_lists.clear(); // (every node sent: `game_visibility nodes` hides none)
    for (const auto &lists : m->lay_lists)
        drawn_lists.insert(drawn_lists.end(), lists.begin(), lists.end());
    node_matrix.assign(nodes.begin(), nodes.end());
    node_sent.assign(nodes.size(), 1);
    saved_joints.clear();
    playing.clear();
    for (const auto &[name, frame, ratio, frames] : animations)
        playing.push_back({name, frame, ratio, frames});
    drawn_object = nullptr;
    drawn_start = kIdentity;
    drawn_base_kind = 0;
    drawn_has_camera = false;
    offline_joints = &joints;
    offline_bones = &kh2_bones;
    draw(*m);
    offline_joints = nullptr;
    offline_bones = nullptr;
    active = nullptr;
    played.clear();
    for (const auto &a : animations) {
        const auto it_played = kh2_played.find(std::get<0>(a));
        played.emplace_back(it_played == kh2_played.end() ? -1 : static_cast<int>(it_played->second.first),
                            it_played == kh2_played.end() ? -1.0F : it_played->second.second);
    }
    return !joints.empty();
}

namespace {
// the models drawn at places of the port's, by their file; null: one that cannot be read
std::unordered_map<std::string, std::unique_ptr<Model>> placed_models;

Model *placed(const char *path)
{
    auto it = placed_models.find(path);
    if (it == placed_models.end()) {
        auto model = load(path, path, nullptr, 0);
        if (!model) {
            khdays_log("models: %s cannot be drawn at its place; the message above says why it cannot be read", path);
        } else if (tracing()) {
            std::fprintf(stderr, "models: %s drawn at its place (%zu meshes)\n", path, model->meshes.size());
        }
        it = placed_models.emplace(path, std::move(model)).first;
    }
    return it->second.get();
}
} // namespace

extern "C" int khdays_models_placed_bounds(const char *path, float low[3], float high[3])
{
    const Model *m = placed(path);
    if (m == nullptr || m->meshes.empty())
        return 0;
    for (std::size_t c = 0; c < 3; ++c) {
        low[c] = m->low[c];
        high[c] = m->high[c];
    }
    return 1;
}

extern "C" int khdays_models_draw_posed(const char *path, const float place[16], const float *projection,
                                        unsigned int attr, const float *bones, size_t count, unsigned int hidden_parts)
{
    std::vector<khdays::assets::kh2::Mat4> pose(count);
    for (std::size_t b = 0; b < count; ++b)
        std::copy(bones + 16 * b, bones + 16 * (b + 1), pose[b].begin());
    posed_now = &pose;
    posed_projection = projection;
    posed_hidden = hidden_parts;
    const int drawn = khdays_models_draw_placed(path, place, attr);
    posed_now = nullptr;
    posed_projection = nullptr;
    posed_hidden = 0;
    return drawn;
}

extern "C" int khdays_models_draw_placed(const char *path, const float place[16], unsigned int attr)
{
    Model *m = placed(path);
    if (m == nullptr || active != nullptr)
        return 0;
    // draw()'s state: its one node at the place, a material that lights nothing (its own colours), no render object and
    // nothing of the last game model's draw
    drawn_object = nullptr;
    playing.clear();
    materials_playing.clear();
    materials_paths.clear();
    materials_frames.clear();
    saved_joints.clear();
    node_matrix.assign(1, kIdentity);
    std::copy(place, place + 16, node_matrix[0].begin());
    node_sent.assign(1, 1);
    material = {};
    material.attr = attr & ~0xfu;
    material.color[0] = material.color[1] = material.color[2] = 31;
    draw(*m);
    return 1;
}
