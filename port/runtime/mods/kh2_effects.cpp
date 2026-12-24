// KH2's effects in place of Days's effect models (kh2_effects.h).
#include "kh2_effects.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "khdays/assets/kh2_effect.h"

extern "C" {
#include "../../gfx/g3d.h"
#include "../../host/app/hud_settings.h"
#include "../core/origin.h"
#include "../core/rom.h"
#include "../core/session_log.h"
#include "../core/window.h"
#include "khdays_ds_symbols.h"
#include "../scripts/game_link.h"
}
#include "../rooms/kh2_map.h" // claims: a model drawn as a room's prop (`prop`)
#include "kh2_effects_fit.h"
#include "kh2_fx_play.h"
#include "model_parts.h" // read_playing: the animations a render object plays; setting_named
#include "models.h"      // khdays_models_joint_point: a mod's weapon's bones
#include "names.h"

namespace {

namespace kh2 = khdays::assets::kh2;
namespace fx = khdays::kh2_fx;
using khdays::kh2_effects::Matrix;
constexpr const char *kLog = "kh2 effects";

bool tracing()
{
    static const bool on = [] {
        const char *v = std::getenv("KHDAYS_TRACE_KH2FX");
        return v != nullptr && *v != '\0' && *v != '0';
    }();
    return on;
}

// KHDAYS_TRACE_KH2FX=2: also each model drawn that has no settings, when it is first drawn and again after it went
// unseen (what the game draws that no .kh2fx.txt replaces)
bool tracing_unreplaced()
{
    static const bool on = [] {
        const char *v = std::getenv("KHDAYS_TRACE_KH2FX");
        return v != nullptr && std::strcmp(v, "2") == 0;
    }();
    return on;
}

// A model's settings (<model>.kh2fx.txt), read once: its own PAX and each `weapon` line's (null: none, or
// `none`: the game's effect with that weapon).
struct Model final {
    std::string name; // <file>[#<entry>]/mdl/<model>
    khdays::kh2_effects::Settings settings;
    int setting = -1; // its switch (hud_settings.h), -1 none
    fx::Effects *effects = nullptr;
    std::vector<fx::Effects *> weapon_effects;              // by `weapon` line
    std::map<std::string, fx::Effects *> animation_effects; // an animation's own PAX (null: it cannot be played)
    std::vector<fx::Effects *> other_effects;               // by `otherwise` line
    std::vector<fx::Effects *> with_effects;                // by `with` line
};

// The `otherwise` lines' patterns of every model's settings read, and when each game model matching one was last
// drawn (the game's frame), by its name: the game's own weapons with no mod's model (khdays_kh2_effects_begin sees
// every model drawn).
std::vector<std::string> other_patterns;
std::unordered_map<std::string, unsigned> others_drawn;

// The PAX files, each read once (null: it cannot be played, said once).
std::map<std::string, std::unique_ptr<fx::Effects>> files;

fx::Effects *effects_of(const std::string &relative)
{
    auto it = files.find(relative);
    if (it == files.end()) {
        std::string why;
        auto e = fx::Effects::load(relative, kLog, why);
        if (e == nullptr)
            khdays_log("kh2 effects: %s; Days's effects drawn as they are", why.c_str());
        else
            khdays_log("kh2 effects: %s read (%zu effects, %zu elements)", relative.c_str(), e->blocks().size(),
                       e->elements().size());
        it = files.emplace(relative, std::move(e)).first;
    }
    return it->second.get();
}

// The model at `resource`'s settings, null when none: by its file and place in it, as the models are known
// (models.cpp), each looked up once.
const Model *model_of(const void *resource)
{
    // file@offset -> its name, its settings (null none), how many patterns it was matched against and whether one matches
    struct Known {
        std::string name;
        std::unique_ptr<Model> model;
        std::size_t matched = 0;
        bool other = false;
        unsigned last = 0; // the game's frame it was last drawn (tracing_unreplaced), 0 never
    };
    static std::unordered_map<std::string, Known> known;
    const char *file = nullptr;
    u32 offset = 0, run = 0;
    if (!khdays_origin_of_ram(KHDAYS_REF(resource), &file, &offset, &run))
        return nullptr;
    char key[200];
    std::snprintf(key, sizeof(key), "%s@%x", file, offset);
    auto it = known.find(key);
    if (it == known.end()) {
        std::unique_ptr<Model> m;
        char name[160];
        name[0] = '\0';
        if (khdays_names_model(file, offset, name, sizeof(name))) {
            const std::string relative = std::string("graphics/") + name + ".kh2fx.txt";
            std::string why;
            char path[512];
            if (khdays_mods_find(relative.c_str(), path, static_cast<int>(sizeof(path)))) {
                const auto bytes = fx::read_mod_file(relative.c_str(), why);
                std::vector<std::string> problems;
                auto settings = khdays::kh2_effects::read_settings(std::string(bytes.begin(), bytes.end()), problems);
                for (const auto &p : problems)
                    khdays_log("kh2 effects: %s: %s", path, p.c_str());
                // (`<animation> none` or `unless ... anywhere` lines alone: no pax, nothing to play)
                if ((!settings.pax.empty() && (!settings.elements.empty() || settings.trail >= 0)) ||
                    !settings.hidden.empty() || !settings.unless_anywhere.empty()) {
                    m = std::make_unique<Model>();
                    m->name = name;
                    m->settings = std::move(settings);
                    m->setting = khdays::model_parts::setting_named(m->name, m->settings.setting);
                    m->effects = m->settings.pax.empty() ? nullptr : effects_of(m->settings.pax);
                    if (m->effects == nullptr && !m->settings.pax.empty())
                        m.reset();
                    for (const auto &[animation, pax] :
                         m != nullptr ? m->settings.paxes : std::map<std::string, std::string>{})
                        m->animation_effects[animation] = effects_of(pax);
                    for (const auto &o :
                         m != nullptr ? m->settings.others : std::vector<khdays::kh2_effects::Weapon>{}) {
                        m->other_effects.push_back(o.pax.empty() ? m->effects : effects_of(o.pax));
                        if (o.model != "*") // (whatever is drawn: none noted)
                            other_patterns.push_back(o.model);
                    }
                    // the game nodes its effects go on (`body`), watched from now so the first play finds the body
                    std::set<std::string> nodes;
                    if (m != nullptr && !m->settings.body.empty())
                        nodes.insert(m->settings.body);
                    for (const auto &[at, node] :
                         m != nullptr ? m->settings.bodies : std::map<std::pair<int, std::string>, std::string>{})
                        nodes.insert(node);
                    for (const auto &node : nodes) {
                        const void *none = nullptr;
                        float joint[16], camera[16], projection[16], metre = 0.0F;
                        khdays_models_body_node(node.c_str(), nullptr, 0.0F, 0U, &none, joint, camera, projection,
                                                &metre);
                    }
                    for (const auto &w :
                         m != nullptr ? m->settings.with : std::vector<khdays::kh2_effects::Settings::With>{})
                        m->with_effects.push_back(w.pax.empty() ? m->effects : effects_of(w.pax));
                    for (const auto &w :
                         m != nullptr ? m->settings.weapons : std::vector<khdays::kh2_effects::Weapon>{}) {
                        m->weapon_effects.push_back(w.pax == "none" ? nullptr
                                                    : w.pax.empty() ? m->effects
                                                                    : effects_of(w.pax));
                        if (w.model == khdays::kh2_effects::kGameWeapon)
                            continue; // the game's own weapon: no mod model to watch
                        float at[3], joint[16], camera[16], projection[16], metre = 0.0F;
                        unsigned frame = 0;
                        const float none[3] = {};
                        // watched from now, so its effects find the weapon's bones from their first frame
                        khdays_models_joint_point(w.model.c_str(), "kh2_0", 0.0F, none, at, joint, camera, projection,
                                                  &metre, &frame);
                    }
                }
            }
        }
        Known k;
        k.name = name;
        k.model = std::move(m);
        it = known.emplace(key, std::move(k)).first;
    }
    Known &k = it->second;
    if (k.matched != other_patterns.size()) {
        for (; k.matched < other_patterns.size(); ++k.matched)
            k.other = k.other || (!k.name.empty() && khdays::kh2_effects::matches(other_patterns[k.matched], k.name));
    }
    if (k.other)
        others_drawn[k.name] = khdays_link_frame();
    if (k.model == nullptr && tracing_unreplaced()) {
        const unsigned now = khdays_link_frame();
        if (k.last == 0 || now - k.last > 120U)
            khdays_log("kh2 effects: frame %u: drawn with no .kh2fx.txt: %s (%s)", now,
                       k.name.empty() ? "a model not named" : k.name.c_str(), key);
        k.last = now == 0U ? 1U : now;
    }
    return k.model.get();
}

// Whether something last drawn in the game's frame `frame` was since the frame `since` (a frame past the one now was
// drawn before the count began anew: not since).
bool drawn_since(unsigned frame, unsigned since)
{
    const unsigned now = khdays_link_frame();
    return now - frame <= now - since;
}

// The weapon `w` of `m`'s settings drawn last since the game's frame `since` (khdays_models_joint_point), -1 none;
// `when` its frame.
int weapon_drawn(const Model &m, unsigned since, unsigned *when = nullptr)
{
    int best = -1;
    unsigned best_frame = 0;
    for (std::size_t w = 0; w < m.settings.weapons.size(); ++w) {
        float at[3], joint[16], camera[16], projection[16], metre = 0.0F;
        unsigned frame = 0;
        const float none[3] = {};
        if (khdays_models_joint_point(m.settings.weapons[w].model.c_str(), "kh2_0", 0.0F, none, at, joint, camera,
                                      projection, &metre, &frame) &&
            drawn_since(frame, since) && (best < 0 || frame > best_frame)) {
            best = static_cast<int>(w);
            best_frame = frame;
        }
    }
    if (when != nullptr)
        *when = best_frame;
    return best;
}

// The `otherwise` line of `m`'s settings whose game weapon (none of its `weapon` models) was drawn last since the
// game's frame `since`, -1 none; `when` its frame. With `any`, a line `otherwise *` when none is: whatever is drawn
// (`when` 0, later than nothing).
int other_drawn(const Model &m, unsigned since, bool any, unsigned *when = nullptr)
{
    int best = -1;
    unsigned best_frame = 0;
    for (const auto &[name, frame] : others_drawn) {
        if (!drawn_since(frame, since) || (best >= 0 && frame <= best_frame))
            continue;
        bool listed = false;
        for (const auto &w : m.settings.weapons)
            listed = listed || w.model == name;
        for (std::size_t o = 0; !listed && o < m.settings.others.size(); ++o)
            if (m.other_effects[o] != nullptr && m.settings.others[o].model != "*" &&
                khdays::kh2_effects::matches(m.settings.others[o].model, name)) {
                best = static_cast<int>(o);
                best_frame = frame;
                break;
            }
    }
    for (std::size_t o = 0; any && best < 0 && o < m.settings.others.size(); ++o)
        if (m.other_effects[o] != nullptr && m.settings.others[o].model == "*")
            best = static_cast<int>(o);
    if (when != nullptr)
        *when = best_frame;
    return best;
}

// The element weapon `w` of `m`'s settings plays for one the settings give (`element`): the weapon's own, else that.
int weapon_element(const Model &m, int w, int element)
{
    return w >= 0 && m.settings.weapons[static_cast<std::size_t>(w)].element >= 0
               ? m.settings.weapons[static_cast<std::size_t>(w)].element
               : element;
}

// A line's `loop` and `hide`: the element's block with its emitter looping (loop_emitter) and those layers left out
// (hide_layers), made once and kept (the original held so its address is not reused); null, logged once, when
// neither changes it. `looped`: whether it loops.
std::shared_ptr<const kh2::EffectBlock> looped_block(const fx::Effects &e, const kh2::EffectElement &el,
                                                     const khdays::kh2_effects::ElementOptions &o, bool *looped)
{
    struct Made {
        std::shared_ptr<const kh2::EffectBlock> original, block;
        bool looped = false;
    };
    using Key = std::tuple<const void *, std::size_t, bool, float, float, std::vector<int>>;
    static std::map<Key, Made> made;
    if (looped != nullptr)
        *looped = false;
    if (!o.loop && o.hidden.empty())
        return nullptr;
    const auto &original = e.blocks()[el.block];
    const Key key{original.get(), el.emitter, o.loop, o.loop_from, o.loop_to, o.hidden};
    auto it = made.find(key);
    if (it == made.end()) {
        auto copy = std::make_shared<kh2::EffectBlock>(*original);
        Made m{original, nullptr, false};
        if (el.emitter < copy->emitters.size()) {
            auto &emitter = copy->emitters[el.emitter];
            m.looped = o.loop && khdays::kh2_effects::loop_emitter(emitter, o.loop_from, o.loop_to);
            if (o.loop && !m.looped)
                khdays_log("kh2 effects: %s's emitter %zu: `loop` makes no layer loop (none lives to its end): played "
                           "as it is",
                           e.relative().c_str(), el.emitter);
            const bool hid = !o.hidden.empty() && khdays::kh2_effects::hide_layers(emitter, o.hidden);
            if (!o.hidden.empty() && !hid)
                khdays_log("kh2 effects: %s's emitter %zu has %zu layers: `hide` names none of them",
                           e.relative().c_str(), el.emitter, emitter.layers.size());
            if (m.looped || hid)
                m.block = std::move(copy);
        }
        it = made.emplace(key, std::move(m)).first;
    }
    if (looped != nullptr)
        *looped = it->second.looped;
    return it->second.block;
}

// One KH2 effect running for a model's render object.
struct Running final {
    Running(fx::Effects &e, const kh2::EffectElement &element, std::uint32_t seed)
        : effects(&e), block(element.block), fx(e.blocks()[element.block], element.emitter, seed)
    {
    }
    fx::Effects *effects;
    std::size_t block;
    kh2::EffectInstance fx;
    std::string model, animation; // what it stands for (traces) and the animation it plays for
    float frame = 0.0F;           // the animation's frame at its last draw
    int alpha = -1;               // the model's alpha at its last draw (`alpha_restart`, model_alpha), -1 unread
    float scale = 1.0F;
    fx::Place place; // the model's last
    Matrix world{};  // the model's space to the world, once it is gone (the camera may move)
    bool in_world = false;
    fx::Clock clock;
    std::vector<kh2::EffectDraw> draws;
    unsigned generation = 0; // the 3D list it was last drawn in
    bool ended = false;      // told to end (end_one): what it starts later closes at once
    // an element bound to a weapon's bone (its record's flag 1, the settings' `weapon`): drawn there as each 3D list
    // closes, `on_weapon` once the weapon has been found, its last camera kept
    bool bound = false, on_weapon = false;
    bool on_blade = false;  // bound to the holder's blade (blade_camera): one of the game's `otherwise` weapons
    bool on_object = false; // bound to its object (bone 0x4000), no `weapon` lines, or `frame`: on the model's frame
    bool on_world = false;  // on KH2's world axes at the model's place (world_frame): see world_placed
    // on a character's joint carrying the game node `body_node` (`body`), `body` the character's render object; with
    // the settings' `body <node>` one per character (its key in `live`), drawn as each 3D list closes (bound_view its
    // last camera there)
    const void *body = nullptr;
    std::string body_node;
    bool one_per_character = false;
    // a `body <element>` line's element no character was near when it started: looked for again as it is drawn (its
    // body not drawn yet, or the model not yet where the game puts it), its owner, element and PAX
    const Model *body_owner = nullptr;
    int body_element = -1;
    std::string body_pax;
    // its line's `along` (KH2's +z the way its model moves in the world: `heading`, unit, zero not known yet) and
    // `kill` (removed at once when its animation ends, as KH2's ryj::EFFECT::kill); the model's place last seen
    bool along = false, kill = false;
    bool once = false;             // `once`: runs on through its animation's loops
    bool coloured = false;         // `colour`: its line's or its file's (fx::submit's colour)
    std::array<float, 3> colour{}; // the colour / 128
    float opacity = 1.0F;          // `opacity`: its line's
    // `fade <frames>` (its first line's): ended, it runs on and its alpha (and its children's, from their own
    // `fade_from`) goes to 0 by the game's frame `fade_end`, when it is removed
    int fade = 0;
    unsigned fade_end = 0;
    float fade_from = -1.0F;
    bool root = false;             // `root`: at the nearest character's node ending `root_node`
    bool own_root = false;         // `own`: that character only one standing at the model's place
    std::string root_node;
    // `own`'s character, chosen once (its `characters` key) and kept: those drawn when it first looked never chosen
    // later (the warping one is hidden then; the leader walking over its place is not it)
    const void *root_key = nullptr;
    bool root_chosen = false, root_looked = false;
    std::vector<const void *> root_present;
    // the settings' `follow`: the character at the model's place (its key), its root where `world` last moved with it
    bool follow = false;
    const void *follow_key = nullptr;
    std::array<float, 3> follow_root{};
    std::string node; // `node`: drawn along that `weapon_model` node as the port places it (draw_on_node)
    float until = -1.0F; // `until`: its loop closed once its animation reaches that frame (`closed` then)
    bool closed = false;
    float spawn_until = -1.0F; // `spawn_until`: nothing more born from that frame (`sealed` then) or once it ends
    bool sealed = false;
    std::array<float, 3> heading{}, last_place{};
    bool placed_once = false;
    // `along`'s: the way the model last moved (`heading` turns toward it, at most `turn_rate` radians a second) and
    // the game's frame it last turned
    std::array<float, 3> way_moved{};
    float turn_rate = 0.0F;
    unsigned turned_at = 0;
    bool moved_once = false;  // its way measured from a move: the first taken at once
    float game_scale = 1.0F;  // the scale the game drew its model at when it began (game_base_scale)
    float facing_size = 1.0F; // draw_at's: `facing`'s (its record's scale, or `size`), else its line's `size`
    bool facing = false;      // `facing`: on a body, at its joint's place facing the camera (`body_place`)
    fx::Place body_place{};   // that joint's place in the view and the projection, as last seen
    // `facing` with the line's `turn` (turned so in its own axes) or `place` (moved so on KH2's world axes)
    bool facing_turned = false, facing_placed = false;
    // the animation's more elements (`<animation> <element> after <steps>`), each started once its steps have passed
    // since this one started, drawn at the same place (`children`)
    std::vector<khdays::kh2_effects::Settings::Later> later;
    std::vector<std::unique_ptr<Running>> children;
    unsigned waiting_since = 0;   // the game's frame it began waiting for its weapon
    const Model *owner = nullptr; // its settings, the `weapon` line it goes with (-1 none) and the animation's element
    int weapon_index = -1, base_element = -1;
    std::string weapon;
    kh2::EffectElement element;
    kh2::EffectCamera bound_view{};
    float units = 0.0F; // the world's units a KH2 centimetre once on its weapon, held (as a trail's), 0 not yet
    // `hands`: the bone of the copy it plays for (hand_of), -1 none; `silent`: its element another hand's, not drawn
    // (its later elements are)
    int hand = -1;
    bool silent = false;
    // a trail element (its record's flag 0x10000) on its weapon: run as a trail there (animation_trails, by this
    // serial), its own `fx` never ticked
    bool as_trail = false;
    std::uint64_t trail_serial = 0;
    // `unscaled` on a weapon's bone: sized as its weapon model's root joint (kh2_0), not the bone, which a game node
    // may scale (Xaldin's thrown lances growing in and out)
    bool rest_size = false;
};

std::unordered_map<const void *, std::unique_ptr<Running>> live; // by the model's render object
std::vector<std::unique_ptr<Running>> ending;                    // their models gone: played out where they were
unsigned generation = 1;                                         // the 3D list being built
std::uint32_t seeds = 0;

Matrix element_turn(const std::array<float, 3> &rotate);

void draw_at(Running &r, const fx::Place &p)
{
    const float units = khdays::kh2_effects::effect_units(p.view, r.scale * r.facing_size);
    kh2::EffectCamera camera = khdays::kh2_effects::facing_camera(p.view, p.projection, units);
    if (r.facing_turned) // `facing` with the line's `turn`: turned so in its own axes, facing the camera
        camera.world = element_turn(r.element.rotate);
    fx::advance(r.fx, r.clock, camera, r.draws);
    if (r.fx.done())
        r.draws.clear();
    fx::submit(*r.effects, r.block, r.draws, units, tracing(), r.coloured ? &r.colour : nullptr, r.opacity);
}

void place_bound(const kh2::EffectElement &e, const float bone_f[16], const float view[16], const float projection[16],
                 float metre, float held, kh2::EffectCamera &camera, float &units, bool stretched = false);

// An element placed as KH2's ryj::PAX::MANAGER::bind does on `frame` (in the world; `metre` its units) under the
// camera `cam` (the world to the view): the element's turn, place and scale on it. Its world the game's, so what it
// leaves in the world (a tail's places, its particles) stays put as the camera moves.
void draw_framed(Running &r, const Matrix &frame, float metre, const Matrix &cam, const fx::Place &p)
{
    if (!(metre > 0.0F) || !std::isfinite(metre))
        return;
    kh2::EffectCamera camera{};
    float units = 1.0F;
    place_bound(r.element, frame.data(), cam.data(), p.projection.data(), metre, 0.0F, camera, units, r.on_object);
    r.clock.cull = r.on_world; // (KH2's world axes at a place: a room's rain, tiled, mostly out of view)
    fx::advance(r.fx, r.clock, camera, r.draws);
    if (r.fx.done())
        r.draws.clear();
    fx::submit(*r.effects, r.block, r.draws, 1.0F, tracing(), r.coloured ? &r.colour : nullptr, r.opacity);
}

// The points of an object KH2 binds an element to that a game model's place stands for (YS::OBJ::get_bone_matrix):
// 0x4000 the object at its place, 0x4001 its first body collision's centre, 0x4002 its matrix at +1712, 0x4003 and
// 0x4004 its weapon 0's and 1's tip (get_bone_matrix_weapon's frame moved along x by its length: where KH2's magic
// leaves the keyblade; the game puts its cast at a point before the caster), 0x4009 the bone with its item collision
// (collision type 9).
bool object_point(std::uint16_t bone)
{
    return bone == 0x4000U || bone == 0x4001U || bone == 0x4002U || bone == 0x4003U || bone == 0x4004U ||
           bone == 0x4009U;
}

// How an unbound element (or one bound to its object) is placed: bound to an object point, on the model's frame with
// its turn (on_object), or by its place alone (flag 4: the bind keeps the element's own angle) on KH2's world axes;
// unbound, on the world's axes with the settings' `world` (where KH2 starts it), else facing the camera. One KH2 binds
// to a bone the game's model has no place for (not an object point, no `weapon` lines: a character's bone, as the
// Limits' shared effects' records) is unbound here, at the model's place.
void choose_placement(Running &r, const kh2::EffectElement &el, bool world)
{
    const bool on_point = el.has_record && (el.flags & 1U) != 0 && object_point(el.bone);
    r.on_object = on_point && (el.flags & 4U) == 0;
    r.on_world = on_point ? (el.flags & 4U) != 0 : world;
}

kh2::EffectElement adjusted(const kh2::EffectElement &el, const Model *owner, int number, const std::string &pax);
void draw_on_body(Running &r);
void start_due(Running &r, const fx::Place &p);

// `frame`: an element drawn on the game model's own frame (object_frame), its place and full turn, whatever its
// record (`along` takes the model's +z alone, so a roll about it, a hexagon stood on a wall, is lost).
void on_model_frame(Running &r, const khdays::kh2_effects::ElementOptions &o)
{
    if (o.frame) {
        r.on_object = true;
        r.on_world = r.along = false;
    }
}

// The size an element drawn facing the camera at the model's place (draw_at) is drawn at: its element's scale's mean
// (the record's, or `size`; draw_at draws at one scale).
void take_size(Running &r)
{
    r.facing_size =
        (std::fabs(r.element.scale[0]) + std::fabs(r.element.scale[1]) + std::fabs(r.element.scale[2])) / 3.0F;
    if (!(r.facing_size > 0.0F) || !std::isfinite(r.facing_size))
        r.facing_size = 1.0F;
}

// A line's `size` drawn where the element faces the camera at the model's place too (draw_at takes no record's
// scale otherwise: an unbound element, a .dpx's, without `world`).
void take_line_size(Running &r, const khdays::kh2_effects::ElementOptions &o)
{
    if (o.size != 0.0F || o.sizes[0] != 0.0F)
        take_size(r);
}

// `facing`: the element drawn facing the camera at the model's place (draw_at), its world axes or frame let go, at its
// size (take_size). The line's own `turn` and `place` taken (facing_place), its record's not.
void face_camera(Running &r, const khdays::kh2_effects::ElementOptions &o)
{
    r.on_world = r.on_object = r.along = false;
    r.facing = true;
    r.facing_turned = o.turned;
    r.facing_placed = o.placed;
    take_size(r);
}
void bind_to_body(Running &r, const Model *owner, int number, const std::string &pax, const Matrix &view);

// Characters' nodes as their draws placed them (khdays_kh2_effects_model_node): a character's model is one with a
// `<name>_R` root and a `<name>_tg` node (every Days character's: roxas_R ... roxas_tg; weapons' `_w_` nodes aside),
// its nodes in the world (Days's units) by render object, with the game's frame of that draw.
struct CharacterDraw final {
    const void *resource = nullptr;
    unsigned frame = 0;
    std::vector<std::array<float, 3>> nodes;
    std::vector<bool> placed;
};
std::unordered_map<const void *, CharacterDraw> characters;

// A model's node names (its NNSG3dResNodeInfo dictionary at +0x40: numEntry at +1, ofsEntry at +6; the entries'
// sizeUnit at +0 and ofsName at +2, names of 16 bytes), read once a 3D list (a model may be loaded where another was).
struct NodeNames final {
    std::vector<std::string> names;
    unsigned frame = 0, list = 0; // the game's frame and the list they were read in
    bool read = false;

    // whether they are this list's, taken as such from now
    bool now()
    {
        const unsigned at = khdays_link_frame();
        const bool same = read && frame == at && list == generation;
        read = true;
        frame = at;
        list = generation;
        return same;
    }
};

const std::vector<std::string> &model_nodes(const void *resource)
{
    static std::unordered_map<const void *, NodeNames> known;
    NodeNames &kept = known[resource];
    if (kept.now())
        return kept.names;
    std::vector<std::string> names;
    const u32 dict = KHDAYS_REF(resource) + 0x40U;
    const auto u16_at = [](u32 a) { return static_cast<u32>(*static_cast<const std::uint16_t *>(KHDAYS_W(a))); };
    if (khdays_game_ram(dict + 8U)) {
        const u32 count = *static_cast<const std::uint8_t *>(KHDAYS_W(dict + 1U)), header = dict + u16_at(dict + 6U);
        if (khdays_game_ram(header + 4U)) {
            const u32 at = header + u16_at(header + 2U);
            for (u32 i = 0; i < count && khdays_game_ram(at + 16U * i + 15U); ++i) {
                const char *text = static_cast<const char *>(KHDAYS_W(at + 16U * i));
                names.emplace_back(text, strnlen(text, 16));
            }
        }
    }
    kept.names = std::move(names);
    return kept.names;
}

// A model's node names when it is a character's (model_nodes), else none.
const std::vector<std::string> &character_nodes(const void *resource)
{
    static std::unordered_map<const void *, NodeNames> known;
    NodeNames &kept = known[resource];
    if (kept.now())
        return kept.names;
    std::vector<std::string> names = model_nodes(resource);
    const auto ends = [](const std::string &s, const char *end) {
        const std::size_t n = std::strlen(end);
        return s.size() >= n && s.compare(s.size() - n, n, end) == 0;
    };
    bool character = !names.empty() && ends(names[0], "_R");
    bool target = false;
    for (const auto &n : names)
        target = target || (ends(n, "_tg") && n.find("_w_") == std::string::npos);
    if (!(character && target))
        names.clear();
    kept.names = std::move(names);
    return kept.names;
}

// The place of `c`'s node ending `suffix` (weapons' `_w_` nodes aside), in the world. False: none placed.
bool node_of(const CharacterDraw &c, const std::string &suffix, std::array<float, 3> &out)
{
    const auto &names = character_nodes(c.resource);
    for (std::size_t i = 0; i < names.size(); ++i) {
        const std::string &n = names[i];
        if (n.size() < suffix.size() || n.compare(n.size() - suffix.size(), suffix.size(), suffix) != 0 ||
            n.find("_w_") != std::string::npos)
            continue;
        if (i >= c.placed.size() || !c.placed[i])
            return false;
        out = c.nodes[i];
        return true;
    }
    return false;
}

// The character drawn in the last two frames whose `suffix` node is nearest `near` across (x and z, Days's y up),
// within half a unit, its key (null none) and that node's place; `skip` those never taken.
const void *character_across(const std::array<float, 3> &near, const std::string &suffix, std::array<float, 3> &out,
                             const std::vector<const void *> &skip = {})
{
    const unsigned now = khdays_link_frame();
    float best = 0.25F;
    const void *key = nullptr;
    for (const auto &[object, c] : characters) {
        std::array<float, 3> at{};
        if (now - c.frame > 2U || std::find(skip.begin(), skip.end(), object) != skip.end() || !node_of(c, suffix, at))
            continue;
        const float d = (at[0] - near[0]) * (at[0] - near[0]) + (at[2] - near[2]) * (at[2] - near[2]);
        if (d < best) {
            best = d;
            key = object;
            out = at;
        }
    }
    return key;
}

// `root own`: the place of the `suffix` node of the character standing at `near` (character_across), chosen at the
// first look, else the first later one not drawn at that look, then kept; false (the model's place) until one is,
// or while it is not drawn.
bool own_root(Running &r, const std::array<float, 3> &near, std::array<float, 3> &out)
{
    const unsigned now = khdays_link_frame();
    if (r.root_chosen) {
        const auto c = characters.find(r.root_key);
        return c != characters.end() && now - c->second.frame <= 2U && node_of(c->second, r.root_node, out);
    }
    if (!r.root_looked) {
        r.root_looked = true;
        r.root_key = character_across(near, r.root_node, out);
        for (const auto &[object, c] : characters)
            if (now - c.frame <= 2U && object != r.root_key)
                r.root_present.push_back(object);
    } else {
        r.root_key = character_across(near, r.root_node, out, r.root_present);
    }
    r.root_chosen = r.root_key != nullptr;
    if (r.root_chosen)
        r.root_present.clear();
    return r.root_chosen;
}

// The place of the node ending `suffix` (weapons' `_w_` nodes aside) of the character drawn in the last frames
// nearest `near` (within 4 of the game's units), in the world. False: none.
bool character_root(const std::array<float, 3> &near, const std::string &suffix, std::array<float, 3> &out)
{
    const unsigned now = khdays_link_frame();
    float best = 16.0F;
    bool found = false;
    for (auto it = characters.begin(); it != characters.end();) {
        if (now - it->second.frame > 120U) {
            it = characters.erase(it);
            continue;
        }
        const CharacterDraw &c = it->second;
        ++it;
        std::array<float, 3> at{};
        if (now - c.frame > 2U || !node_of(c, suffix, at))
            continue;
        float d = 0.0F;
        for (std::size_t j = 0; j < 3; ++j)
            d += (at[j] - near[j]) * (at[j] - near[j]);
        if (d < best) {
            best = d;
            out = at;
            found = true;
        }
    }
    return found;
}

// Where a `facing` element with `root` or the line's `place` faces the camera from, the model drawn at `p` under the
// camera `camera` (the world to the view): the model's place or its character's root (`root`), moved by the line's
// place on KH2's world axes at the model's size (as world_frame's), the model's turn and size kept.
fx::Place facing_place(Running &r, const fx::Place &p, const float camera[16])
{
    static constexpr Matrix identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Matrix cam;
    std::copy(camera, camera + 16, cam.begin());
    Matrix model = fx::multiply(p.view, fx::inverse_affine(cam));
    std::array<float, 3> root{};
    if (r.root && (r.own_root ? own_root(r, {model[12], model[13], model[14]}, root)
                              : character_root({model[12], model[13], model[14]}, r.root_node, root)))
        std::copy(root.begin(), root.end(), model.begin() + 12);
    if (r.facing_placed) {
        float metre = 0.0F;
        const Matrix axes = khdays::kh2_effects::world_frame(model, identity, r.scale, metre);
        for (std::size_t c = 0; c < 3; ++c)
            for (std::size_t k = 0; k < 3; ++k)
                model[12 + c] += r.element.translate[k] * khdays::kh2_effects::kDaysPerKh2 * axes[k * 4 + c];
    }
    fx::Place q = p;
    q.view = fx::multiply(model, cam);
    return q;
}

kh2::EffectCamera weapon_camera(const float camera[16], const float projection[16], float units);

// `node`: the element drawn along a `weapon_model` node as the port last placed it (models.h
// khdays_models_weapon_model_node): its line's turn and place on the node's axes, in KH2's centimetres at the model's
// size (100 a unit); the game's own scale of the node left out (the boss Riku's sword doubles in his stance and
// attacks: the maintainer's, KH2's sword kept at its size). False: no such node placed in the last two frames, nothing
// drawn (its clock held).
bool draw_on_node(Running &r)
{
    float world[16], view[16], projection[16];
    unsigned frame = 0;
    if (!r.in_world || !khdays_models_weapon_model_node(r.node.c_str(), world, view, projection, &frame) ||
        frame + 2U < khdays_link_frame())
        return false;
    const Matrix &m = r.world; // the model's size: a node's unit at the game's scale 1
    const float size = std::cbrt(std::fabs(m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) +
                                           m[2] * (m[4] * m[9] - m[5] * m[8])));
    if (!(size > 0.0F) || !std::isfinite(size))
        return false;
    const float units = size * khdays::kh2_effects::kDaysPerKh2;
    Matrix local = element_turn(r.element.rotate);
    for (std::size_t row = 0; row < 3; ++row)
        for (std::size_t c = 0; c < 3; ++c)
            local[row * 4 + c] *= r.element.scale[row];
    for (std::size_t c = 0; c < 3; ++c)
        local[12 + c] = r.element.translate[c];
    // the node's axes made unit (its own scale, Days's sword growing, left out)
    Matrix axes{};
    axes[15] = 1.0F;
    for (std::size_t a = 0; a < 3; ++a) {
        const float n = std::sqrt(world[a * 4] * world[a * 4] + world[a * 4 + 1] * world[a * 4 + 1] +
                                  world[a * 4 + 2] * world[a * 4 + 2]);
        for (std::size_t c = 0; c < 3; ++c)
            axes[a * 4 + c] = n > 0.0F ? world[a * 4 + c] / n : 0.0F;
    }
    Matrix placed = fx::multiply(local, axes);
    for (std::size_t c = 0; c < 3; ++c)
        placed[12 + c] += world[12 + c] / units;
    kh2::EffectCamera camera = weapon_camera(view, projection, units);
    camera.world = placed;
    fx::advance(r.fx, r.clock, camera, r.draws);
    if (r.fx.done())
        r.draws.clear();
    fx::submit(*r.effects, r.block, r.draws, 1.0F, tracing(), r.coloured ? &r.colour : nullptr, r.opacity);
    return true;
}

// An unbound effect at its model's place `p`: on a character (`body <element>`), on the model's frame, on KH2's world
// axes there, or facing the camera; then its animation's later elements, those due started.
void draw_placed(Running &r, const fx::Place &p)
{
    float camera[16];
    if (r.body == nullptr && r.body_element >= 0) // its `body` character looked for again
        bind_to_body(r, r.body_owner, r.body_element, r.body_pax, p.view);
    if (!r.node.empty()) {
        draw_on_node(r);
    } else if (r.body != nullptr) {
        draw_on_body(r);
    } else if ((r.on_object || r.on_world) && khdays_g3d_camera(camera)) {
        // the model in the world: its frame, KH2's world axes at its place, or (`along`) those turned its way
        static constexpr Matrix identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        Matrix cam;
        std::copy(camera, camera + 16, cam.begin());
        Matrix model = fx::multiply(p.view, fx::inverse_affine(cam));
        // `root`: at the nearest character's root instead (its world axes and size the model's)
        std::array<float, 3> root{};
        if (r.root && (r.own_root ? own_root(r, {model[12], model[13], model[14]}, root)
                                  : character_root({model[12], model[13], model[14]}, r.root_node, root))) {
            model[12] = root[0];
            model[13] = root[1];
            model[14] = root[2];
        }
        float metre = 0.0F;
        const Matrix frame = r.on_object ? khdays::kh2_effects::object_frame(model, r.scale, metre)
                             : r.along   ? khdays::kh2_effects::heading_frame(model, r.heading, r.scale, metre)
                                         : khdays::kh2_effects::world_frame(model, identity, r.scale, metre);
        draw_framed(r, frame, metre, cam, p);
    } else if (r.facing && (r.root || r.facing_placed) && khdays_g3d_camera(camera)) {
        draw_at(r, facing_place(r, p, camera));
    } else {
        draw_at(r, p);
    }
    start_due(r, p);
    for (auto &c : r.children) {
        c->heading = r.heading;
        draw_placed(*c, p);
    }
}

// Its animation's later elements now due started (`children`), drawn at its place; a bound one's bound to its weapon
// as it is (its record binding it: flag 1), with `hand` on its copy's bone.
void start_due(Running &r, const fx::Place &p)
{
    const double steps = static_cast<double>(khdays_link_frame() - r.waiting_since) * fx::steps_per_frame();
    for (auto it = r.later.begin(); it != r.later.end();) {
        // due: that many of KH2's steps since this one started, or (`at`) the game's animation at that frame
        if (it->at >= 0.0F ? !(r.frame + 1e-3F >= it->at) : steps + 1e-6 < static_cast<double>(it->after)) {
            ++it;
            continue;
        }
        fx::Effects *from = it->pax.empty() ? r.effects : effects_of(it->pax); // (null: said when read)
        if (from == nullptr) {
            it = r.later.erase(it);
            continue;
        }
        const auto &elements = from->elements();
        if (it->element >= 0 && static_cast<std::size_t>(it->element) < elements.size()) {
            const kh2::EffectElement &el = elements[static_cast<std::size_t>(it->element)];
            try {
                auto c = std::make_unique<Running>(*from, el, ++seeds);
                c->model = r.model;
                c->animation = r.animation;
                c->scale = r.scale;
                c->game_scale = r.game_scale;
                if (it->options.unscaled && r.owner != nullptr)
                    c->scale = r.owner->settings.scale / r.game_scale;
                c->rest_size = it->options.unscaled;
                kh2::EffectElement own = el;
                khdays::kh2_effects::apply_options(own, it->options);
                if (it->options.hand && r.hand >= 0)
                    own.bone = static_cast<std::uint16_t>(r.hand);
                c->element = adjusted(own, r.owner, it->element, from->relative());
                c->along = it->options.along;
                c->turn_rate = it->options.turn_rate * 0.017453292F;
                c->kill = it->options.kill;
                c->once = it->options.once;
                c->coloured = it->options.coloured || r.coloured;
                c->colour = it->options.coloured ? it->options.colour : r.colour;
                c->opacity = it->options.opacity;
                c->root = it->options.root;
                c->own_root = it->options.own;
                c->root_node = it->options.root_node;
                if (c->own_root && c->root_node == r.root_node) { // its parent's character, if chosen
                    c->root_key = r.root_key;
                    c->root_chosen = r.root_chosen;
                    c->root_looked = r.root_looked;
                    c->root_present = r.root_present;
                }
                c->follow = r.follow;
                c->follow_key = r.follow_key;
                c->follow_root = r.follow_root;
                c->node = it->options.node;
                c->until = it->options.until;
                c->spawn_until = it->options.spawn_until;
                bool looped = false;
                if (auto altered = looped_block(*from, el, it->options, &looped)) {
                    c->fx = kh2::EffectInstance(std::move(altered), el.emitter, ++seeds);
                    c->once = c->once || looped;
                }
                c->fx.set_upright(it->options.upright);
                c->fx.set_kh1(from->relative().rfind("kh1fx/", 0) == 0); // (KH1's models: kh2_effect.h)
                c->clock.skip = static_cast<unsigned>(it->options.skip);
                c->clock.rate = it->options.rate;
                c->fx.set_depth_pull(it->options.depth_pull);
                c->owner = r.owner;
                c->waiting_since = khdays_link_frame();
                choose_placement(*c, el, r.owner != nullptr && r.owner->settings.world);
                on_model_frame(*c, it->options);
                take_line_size(*c, it->options);
                if (it->options.facing)
                    face_camera(*c, it->options);
                if (r.bound && el.has_record && (el.flags & 1U) != 0 && !object_point(el.bone)) {
                    c->bound = true;
                    c->weapon = r.weapon;
                    c->weapon_index = r.weapon_index;
                    c->base_element = it->element;
                    c->hand = r.hand;
                } else {
                    bind_to_body(*c, r.owner, it->element, from->relative(), p.view);
                }
                if (tracing())
                    khdays_log("kh2 effects: %s plays %s's later element %d of %s at frame %u", r.model.c_str(),
                               r.animation.c_str(), it->element, from->relative().c_str(), khdays_link_frame());
                if (r.ended) {
                    c->fx.stop();
                    if (c->spawn_until >= 0.0F)
                        c->fx.stop_spawning();
                }
                r.children.push_back(std::move(c));
            } catch (const std::exception &e) {
                khdays_log("kh2 effects: %s's element %d cannot be played (%s): left out", from->relative().c_str(),
                           it->element, e.what());
            }
        } else {
            khdays_log("kh2 effects: %s: %s has no element %d (%zu): name one of them in its .kh2fx.txt",
                       r.model.c_str(), from->relative().c_str(), it->element, elements.size());
        }
        it = r.later.erase(it);
    }
}

// The element as drawn: element `number` of the PAX `pax` raised by its owner's `lift`, in KH2's centimetres (KH2's y
// points down), and sized by its `scale <element>` (the record's scale; its place kept).
kh2::EffectElement adjusted(const kh2::EffectElement &el, const Model *owner, int number, const std::string &pax)
{
    kh2::EffectElement out = el;
    if (owner == nullptr)
        return out;
    if (const float *cm = khdays::kh2_effects::element_setting(owner->settings.lift, number, pax))
        out.translate[1] -= *cm;
    if (const float *k = khdays::kh2_effects::element_setting(owner->settings.sizes, number, pax))
        for (auto &axis : out.scale)
            axis *= *k;
    return out;
}

// Whether a KH2 effect of one of `m`'s `unless` models plays (on, or played out where its model was) within 2 of the
// game's units of the model being drawn now: the same character's (an item's use and the recovery glow it brings);
// of an `unless ... anywhere` one, wherever it plays.
bool near_unless(const Model &m)
{
    const auto anywhere = [&](const Running &r) {
        return std::find(m.settings.unless_anywhere.begin(), m.settings.unless_anywhere.end(), r.model) !=
               m.settings.unless_anywhere.end();
    };
    for (const auto &[object, r] : live)
        if (anywhere(*r))
            return true;
    for (const auto &r : ending)
        if (anywhere(*r))
            return true;
    float camera[16];
    if (!khdays_g3d_camera(camera))
        return false;
    Matrix cam;
    std::copy(camera, camera + 16, cam.begin());
    const Matrix here = fx::multiply(fx::place_now().view, fx::inverse_affine(cam));
    const auto near = [&](const Running &r) {
        if (!r.in_world ||
            std::find(m.settings.unless.begin(), m.settings.unless.end(), r.model) == m.settings.unless.end())
            return false;
        float d2 = 0.0F;
        for (std::size_t c = 0; c < 3; ++c)
            d2 += (r.world[12 + c] - here[12 + c]) * (r.world[12 + c] - here[12 + c]);
        return d2 < 4.0F;
    };
    for (const auto &[object, r] : live)
        if (near(*r))
            return true;
    for (const auto &r : ending)
        if (near(*r))
            return true;
    return false;
}

// `follow`: the character standing at the model's place taken (once, while the model is drawn; character_across);
// after, `world` moved as that character's root has since (its model gone, the effect playing out on it).
void follow_character(Running &r)
{
    if (!r.follow)
        return;
    std::array<float, 3> root{};
    if (r.follow_key == nullptr) {
        r.follow_key = character_across({r.world[12], r.world[13], r.world[14]}, "_R", r.follow_root);
        return;
    }
    const auto c = characters.find(r.follow_key);
    if (c == characters.end() || khdays_link_frame() - c->second.frame > 2U || !node_of(c->second, "_R", root))
        return;                     // not drawn: left where it was
    if (r.generation != generation) // its model gone: moved with the character
        for (std::size_t k = 0; k < 3; ++k)
            r.world[12 + k] += root[k] - r.follow_root[k];
    r.follow_root = root;
}

// Whether an effect has played out: itself, its later elements all started and played out.
bool finished(const Running &r)
{
    if ((!r.silent && !r.as_trail && !r.fx.done()) || !r.later.empty())
        return false;
    for (const auto &c : r.children)
        if (!finished(*c))
            return false;
    return true;
}

void end_one(std::unique_ptr<Running> r, const char *why)
{
    // `kill`: removed at once (KH2's ryj::EFFECT::kill), the others played out
    r->children.erase(std::remove_if(r->children.begin(), r->children.end(), [](const auto &c) { return c->kill; }),
                      r->children.end());
    // (its later elements waiting for a frame its animation will not reach now, or removed with it: never started)
    std::erase_if(r->later, [](const auto &l) { return l.at >= 0.0F || l.options.kill; });
    if (r->kill && r->children.empty()) {
        if (tracing())
            khdays_log("kh2 effects: %s's %s %s at frame %u: KH2's removed", r->model.c_str(), r->animation.c_str(),
                       why, khdays_link_frame());
        return;
    }
    // `fade`: not closed (KH2's loop end left out), faded out as it runs (list_closing), then removed
    if (r->fade > 0) {
        r->fade_end = khdays_link_frame() + static_cast<unsigned>(r->fade);
        if (tracing())
            khdays_log("kh2 effects: %s's %s %s at frame %u: KH2's fades over %d frames", r->model.c_str(),
                       r->animation.c_str(), why, khdays_link_frame(), r->fade);
        ending.push_back(std::move(r));
        return;
    }
    r->ended = true;
    for (auto &c : r->children) {
        c->fx.stop();
        if (c->spawn_until >= 0.0F) // `spawn_until`: what lives played out, nothing more born
            c->fx.stop_spawning();
    }
    r->fx.stop(); // (a repeating one closes; the others play out)
    if (r->spawn_until >= 0.0F)
        r->fx.stop_spawning();
    if (tracing())
        khdays_log("kh2 effects: %s's %s %s at frame %u: KH2's plays out", r->model.c_str(), r->animation.c_str(), why,
                   khdays_link_frame());
    ending.push_back(std::move(r));
}

void list_closing();

// ---------------------------------------------------------------------------------- weapons' swing trails
// KH2's trail (YS::WEAPON::locus) is an element bound to the weapon, started while the weapon shows and its motion's
// attribute 0x800 is on, closed (ryj::EFFECT::loop_end) when it goes off and played out still bound; each frame the
// game gives it two points on the weapon's bones (ryj::PAX::MANAGER::get_obj_data, the element's BonePos). Here it
// runs while the game's trail model shows (a shape of it sent: its node shown, its material not clear), on the bones
// of the mod's KH2 weapon drawn for one of the settings' `weapon` models (docs/KH2_MODELS.md, "KH2 effects").
struct Trail final {
    Trail(fx::Effects &e, const kh2::EffectElement &el, std::uint32_t seed)
        : effects(&e), element(el), fx(e.blocks()[el.block], el.emitter, seed)
    {
    }
    fx::Effects *effects;
    kh2::EffectElement element;
    kh2::EffectInstance fx;
    std::string model, weapon;
    bool coloured = false; // its file's `colour` (fx::submit's colour)
    std::array<float, 3> colour{};
    float opacity = 1.0F; // its file's `trail <element> opacity <k>`
    unsigned frame = 0;   // the game's frame of its last ticks
    bool started = false;
    double owed = 0.0;                          // a part step carried (fx::steps_for)
    std::array<std::array<float, 3>, 2> last{}; // its points at its last ticks (the world, the game's units)
    bool has_last = false;
    kh2::EffectCamera camera{};
    float units = 1.0F; // the world's units a KH2 centimetre: the weapon's at the first ticks, then held (its history
                        // keeps KH2's centimetres; another unit would move it about the world's origin)
    std::vector<kh2::EffectDraw> draws;
    // `weapon game`: its points the game's weapon's blade (weapon_blade), set each frame its trail model is drawn
    bool game = false, game_new = false;
    std::array<std::array<float, 3>, 2> game_points{};
    std::array<float, 16> game_camera{}, game_projection{};
};

// The game's own weapon's blade (`weapon game`, weapon_blade): from the weapon model's place (where it is held) to
// the far end of its box along its longest axis, in the world (Days's units), with the camera and projection of
// the trail model's draw.
struct Blade final {
    bool valid = false;
    std::array<float, 3> base{}, tip{};
    std::array<float, 16> camera{}, projection{};
    const void *actor = nullptr; // its holder (a `characters` key)
};

// A `with` element on a trail's weapon: bound by its record to the weapon's points while its trail shows, then
// played out on the weapon while it is drawn (its loop ended; an Ending), else where it was last.
struct Glow final {
    Glow(fx::Effects &e, const kh2::EffectElement &el, std::uint32_t seed)
        : effects(&e), element(el), fx(e.blocks()[el.block], el.emitter, seed)
    {
    }
    fx::Effects *effects;
    kh2::EffectElement element;
    kh2::EffectInstance fx;
    fx::Clock clock;
    std::vector<kh2::EffectDraw> draws;
    kh2::EffectCamera camera{};
    float units = 0.0F; // the world's units a KH2 centimetre, kept from its first placing; 0 not placed yet
    bool coloured = false;
    std::array<float, 3> colour{};
};

// One weapon's trail of a trail model's render object: the weapon (a `weapon` line), its PAX and trail element, the
// address (the DS's) of the trail model's shape that shows it (0: any of its shapes), whether its weapon's mod model
// is drawn lately (its shapes then taken), how many of them the list's draw sent, and KH2's trail running for it.
// `game`: the game's own weapon (`weapon game`), its points from the trail model's draw (Blade).
struct TrailLane final {
    std::string weapon;
    std::size_t line = 0; // its `weapon` line (its `colour` and `points`)
    fx::Effects *effects = nullptr;
    int element = -1;
    std::uint32_t list = 0;
    bool drawn = false;
    bool game = false;
    unsigned shapes = 0;
    std::unique_ptr<Trail> running;
    std::vector<std::unique_ptr<Glow>> glows; // its `with` elements, running with its trail
    const void *actor = nullptr;              // `weapon game`: the blade's holder last found (held_blade)
};
// A trail model's render object: its settings, the 3D list it was last drawn in and its weapons' trails (by the
// `weapon` line naming a shape; -1 the one for whichever weapon is drawn, when none names a shape; -2 the game's own
// weapon's, `weapon game`); with that, the camera and projection of its draw and its place (whose weapon is its,
// weapon_blade).
struct TrailModel final {
    const Model *model = nullptr;
    unsigned generation = 0;
    std::map<int, TrailLane> lanes;
    std::array<float, 16> camera{}, projection{};
    std::array<float, 3> place{}; // where it is drawn: its actor's place (Ov030_DrawNodeAtOwner, actor +0x904)
    bool placed = false;
};
std::unordered_map<const void *, TrailModel> trail_models;
// A trail closed (its model no longer drawn) with its `with` elements, played out on its weapon while that is drawn:
// a mod's by its name, the game's (`weapon game`) by its holder, found again each frame (held_blade)
struct Ending final {
    std::unique_ptr<Trail> trail;
    std::vector<std::unique_ptr<Glow>> glows;
    std::string weapon;
    bool game = false;
    const void *actor = nullptr;
    const khdays::kh2_effects::Settings *settings = nullptr;
    std::array<float, 16> projection{};
};
std::vector<Ending> endings;
// A trail element named on an animation's line, bound to a weapon (a Running's `as_trail`): a trail on that weapon's
// bones while its Running is drawn (`seen`: the 3D list it last was), then closed and played out (endings)
struct AnimationTrail final {
    std::unique_ptr<Trail> trail;
    unsigned seen = 0;
};
std::map<std::uint64_t, AnimationTrail> animation_trails;
std::uint64_t trail_serials = 0;
void run_trail(Trail &t);
// the shapes of the model whose draw is taken still drawn as the game's (`keep_shapes`: their lists)
std::vector<std::uint32_t> shapes_kept;
const void *trail_drawing = nullptr;               // the trail model whose draw is being taken, null none

// The game's weapons as they are drawn (khdays_kh2_effects_trace_draw): a weapon's model is a model of a weapons'
// pack (`<file>/w_.p2#<entry>/mdl/<model>`, khdays_names_model) but its trails (`_trace`) and hits (`_hit`): their
// nodes are named every way (ro_w_00, ro_w00, ro_w13600_a), their file not. Its place in the
// world (row vectors, Days's units: its axes and where it is held) and its box (NNSG3dResMdlInfo at +0x14: boxX/Y/Z,
// boxW/H/D fx16 at +0x18, boxPosScale fx32 at +0x24), drawn in the game's frame `frame`. The draw is the game's
// whatever a mod draws for it, so a mod's weapon (KH2's or not) is where the game's would be.
struct WeaponDraw final {
    std::array<float, 16> world{};
    std::array<float, 3> low{}, high{};
    unsigned frame = 0;
};
std::vector<WeaponDraw> weapons_drawn;

// Whether `resource` is a weapon's model (WeaponDraw), and its box.
bool weapon_model(const void *resource, std::array<float, 3> &low, std::array<float, 3> &high)
{
    // (looked up each draw: another weapon is loaded where the last was when the player changes it)
    {
        bool weapon = false;
        const char *file = nullptr;
        u32 offset = 0, run = 0;
        char name[160];
        if (khdays_origin_of_ram(KHDAYS_REF(resource), &file, &offset, &run) &&
            khdays_names_model(file, offset, name, sizeof(name))) {
            const std::string n(name);
            const auto ends = [&](const char *end) {
                const std::size_t k = std::strlen(end);
                return n.size() >= k && n.compare(n.size() - k, k, end) == 0;
            };
            weapon = n.find("/w_.p2#") != std::string::npos && !ends("_trace") && !ends("_hit");
        }
        if (!weapon)
            return false;
    }
    const u32 info = KHDAYS_REF(resource) + 0x14U;
    if (!khdays_game_ram(info + 0x28U))
        return false;
    std::int16_t box[6];
    std::int32_t scale = 0;
    std::memcpy(box, KHDAYS_W(info + 0x18U), sizeof box);
    std::memcpy(&scale, KHDAYS_W(info + 0x24U), sizeof scale);
    const float k = static_cast<float>(scale) / 4096.0F / 4096.0F;
    for (std::size_t j = 0; j < 3; ++j) {
        low[j] = static_cast<float>(box[j]) * k;
        high[j] = static_cast<float>(box[j] + box[3 + j]) * k;
    }
    return true;
}

// Whose weapon a trail model's is, and so its blade: the game draws a Limit's trail model at its actor's own place
// (Ov030_DrawNodeAtOwner: actor +0x904, its facing), so its actor is the character whose root (`<name>_R`, node 0)
// is drawn there (within 0.5 units); its weapon the one drawn nearest that character's weapon node (`ro_w_tg_R`,
// `so_w_tg00` ..., or `<code>_h_R` held in the right hand), within 1 unit and nearer it than any other character's:
// the game's weapon is drawn on its holder's node, moved to a KH2 body's own weapon bone when a mod draws one, so not
// exactly where the game's node was. The blade then runs from where that weapon is held (its model's place) to the
// far end of its box along the box's longest axis.
Blade held_blade(const void *key, const std::array<float, 16> &camera, const std::array<float, 16> &projection,
                 const char *name);
Blade weapon_blade(const TrailModel &tm)
{
    Blade b;
    if (!tm.placed)
        return b;
    const unsigned now = khdays_link_frame();
    const auto distance2 = [](const std::array<float, 3> &x, const std::array<float, 3> &y) {
        float d = 0.0F;
        for (std::size_t j = 0; j < 3; ++j)
            d += (x[j] - y[j]) * (x[j] - y[j]);
        return d;
    };
    // its actor: the character whose root is at the trail model's place
    const void *actor = nullptr;
    float actor_d = 0.5F * 0.5F;
    for (const auto &[object, c] : characters) {
        if (now - c.frame > 2U || c.placed.empty() || !c.placed[0])
            continue;
        const float d = distance2(c.nodes[0], tm.place);
        if (d < actor_d) {
            actor = object;
            actor_d = d;
        }
    }
    if (actor == nullptr) {
        if (tracing() && now % 10U == 0U)
            khdays_log(
                "kh2 effects: %s at frame %u: no character's root at its place %.3f %.3f %.3f (%zu characters kept)",
                tm.model != nullptr ? tm.model->name.c_str() : "?", now, static_cast<double>(tm.place[0]),
                static_cast<double>(tm.place[1]), static_cast<double>(tm.place[2]), characters.size());
        return b;
    }
    return held_blade(actor, tm.camera, tm.projection, tm.model != nullptr ? tm.model->name.c_str() : "?");
}

// The blade of the weapon the character `key` (a `characters` key, drawn lately) holds, under that camera and
// projection (weapon_blade; an ending trail's actor again, its trail model no longer drawn).
Blade held_blade(const void *key, const std::array<float, 16> &camera, const std::array<float, 16> &projection,
                 const char *name)
{
    Blade b;
    const unsigned now = khdays_link_frame();
    const auto found = characters.find(key);
    if (key == nullptr || found == characters.end() || now - found->second.frame > 2U)
        return b;
    const CharacterDraw *actor = &found->second;
    const auto distance2 = [](const std::array<float, 3> &x, const std::array<float, 3> &y) {
        float d = 0.0F;
        for (std::size_t j = 0; j < 3; ++j)
            d += (x[j] - y[j]) * (x[j] - y[j]);
        return d;
    };
    // a character's weapon node, where its draw placed it
    const auto hand_of = [](const CharacterDraw &c, std::array<float, 3> &at) {
        const auto &names = character_nodes(c.resource);
        for (std::size_t i = 0; i < names.size(); ++i) {
            const std::string &n = names[i];
            if (n.find("_w_tg") == std::string::npos && !(n.size() >= 4 && n.compare(n.size() - 4, 4, "_h_R") == 0))
                continue;
            if (i >= c.placed.size() || !c.placed[i])
                return false;
            at = c.nodes[i];
            return true;
        }
        return false;
    };
    std::array<float, 3> hand{};
    if (!hand_of(*actor, hand)) {
        if (tracing() && now % 10U == 0U)
            khdays_log("kh2 effects: %s at frame %u: its character has no weapon node placed", name, now);
        return b;
    }
    // the weapon nearest its hand, and nearer it than any other character's hand
    const WeaponDraw *best = nullptr;
    float best_d = 1.0F, nearest = -1.0F;
    for (const auto &w : weapons_drawn) {
        if (now - w.frame > 2U)
            continue;
        const std::array<float, 3> held{w.world[12], w.world[13], w.world[14]};
        const float d = distance2(held, hand);
        if (nearest < 0.0F || d < nearest)
            nearest = d;
        if (d >= best_d)
            continue;
        bool theirs = false;
        for (const auto &[object, c] : characters) {
            std::array<float, 3> other{};
            if (&c != actor && now - c.frame <= 2U && hand_of(c, other) && distance2(held, other) < d)
                theirs = true;
        }
        if (!theirs) {
            best = &w;
            best_d = d;
        }
    }
    if (best == nullptr && tracing() && now % 10U == 0U)
        khdays_log("kh2 effects: %s's actor at frame %u: no weapon of its own (%zu drawn, the nearest %.3f units from "
                   "its hand)",
                   name, now, weapons_drawn.size(), static_cast<double>(nearest >= 0.0F ? std::sqrt(nearest) : -1.0F));
    if (best == nullptr)
        return b;
    std::size_t axis = 0;
    for (std::size_t j = 1; j < 3; ++j)
        if (best->high[j] - best->low[j] > best->high[axis] - best->low[axis])
            axis = j;
    const float far = std::fabs(best->high[axis]) >= std::fabs(best->low[axis]) ? best->high[axis] : best->low[axis];
    for (std::size_t j = 0; j < 3; ++j) {
        b.base[j] = best->world[12 + j];
        b.tip[j] = best->world[12 + j] + far * best->world[axis * 4 + j];
    }
    b.camera = camera;
    b.projection = projection;
    b.actor = key;
    b.valid = true;
    return b;
}

// khdays::kh2_effects::weapon_camera from the matrices khdays_models_joint_point gives.
kh2::EffectCamera weapon_camera(const float camera[16], const float projection[16], float units)
{
    Matrix view{}, proj{};
    std::copy(camera, camera + 16, view.begin());
    std::copy(projection, projection + 16, proj.begin());
    return khdays::kh2_effects::weapon_camera(view, proj, units);
}

// A trail's element as its `weapon` line has it: its `points` and `bones` in place of its record's BonePos
kh2::EffectElement line_element(const kh2::EffectElement &e, const khdays::kh2_effects::Weapon &line)
{
    kh2::EffectElement out = e;
    if (line.pointed)
        out.point_ratio = line.points;
    if (line.boned)
        out.point_bone = line.bones;
    return out;
}

// The element's two points on `weapon`'s bones (KH2's bone n is the mod model's joint kh2_<n>) in the world, with
// the camera and units the trail is drawn by: `held` (over 0) or else the weapon's own now. False: that weapon's mod
// model was not drawn in the game's frame `frame_wanted` or later.
bool weapon_points(const kh2::EffectElement &e, const std::string &weapon, unsigned frame_wanted,
                   std::array<std::array<float, 3>, 2> &points, kh2::EffectCamera &camera, float &units,
                   float held = 0.0F)
{
    for (std::size_t i = 0; i < 2; ++i) {
        const std::string joint = "kh2_" + std::to_string(e.point_bone[i]);
        // Adjust: moved by Translate (the first) and Rotate (the second), KH2's centimetres, turned as the bone
        const auto &by = i == 0 ? e.translate : e.rotate;
        const float k = e.point_adjust ? khdays::kh2_effects::kDaysPerKh2 : 0.0F;
        const float offset[3] = {by[0] * k, by[1] * k, by[2] * k};
        float at[3], frame_of_joint[16], view[16], projection[16], metre = 0.0F;
        unsigned frame = 0;
        if (!khdays_models_joint_point(weapon.c_str(), joint.c_str(), e.point_ratio[i], offset, at, frame_of_joint,
                                       view, projection, &metre, &frame) ||
            !drawn_since(frame, frame_wanted) || !(metre > 0.0F))
            return false;
        points[i] = {at[0], at[1], at[2]};
        if (i == 0) {
            const float own = metre * khdays::kh2_effects::kDaysPerKh2;
            if (held > 0.0F && tracing() && std::fabs(own / held - 1.0F) > 0.02F)
                khdays_log("kh2 effects: %s's bone %d sized %.3f of its size at the trail's start: the start's kept",
                           weapon.c_str(), e.point_bone[0], static_cast<double>(own / held));
            units = held > 0.0F ? held : own;
            camera = weapon_camera(view, projection, units);
        }
    }
    return true;
}

// An element's turn as KH2's ryj::PAX::MANAGER::bind takes it (kn::FMatrix::rotateXYZ: x, then y, then z); the axes'
// signs as pppGetRotMatrixX's and the sceVu0 ones (FMATRIX44::getRotMatrix* are VMX code, not read).
Matrix element_turn(const std::array<float, 3> &rotate)
{
    const float sx = std::sin(rotate[0]), cx = std::cos(rotate[0]), sy = std::sin(rotate[1]), cy = std::cos(rotate[1]),
                sz = std::sin(rotate[2]), cz = std::cos(rotate[2]);
    const Matrix rx{1, 0, 0, 0, 0, cx, sx, 0, 0, -sx, cx, 0, 0, 0, 0, 1};
    const Matrix ry{cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1};
    const Matrix rz{cz, sz, 0, 0, -sz, cz, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    return fx::multiply(fx::multiply(rx, ry), rz);
}

// An element bound to a weapon's bone (its record's flag 1), placed as KH2's ryj::PAX::MANAGER::bind does each frame:
// the bone's matrix after the element's own turn (kn::FMatrix::rotateXYZ: x, then y, then z) and place, its axes made
// unit and sized by the element's scale; the effect's world in KH2's centimetres on the weapon's camera (`held`
// over 0 the centimetre's units, else the bone's own now). `stretched`: the frame's own stretch on each axis kept
// (a game model scaled on one axis, as Days's gate parts, Ov002_BuildModelSlot), its size `metre` divided out.
void place_bound(const kh2::EffectElement &e, const float bone_f[16], const float view[16], const float projection[16],
                 float metre, float held, kh2::EffectCamera &camera, float &units, bool stretched)
{
    units = held > 0.0F ? held : metre * khdays::kh2_effects::kDaysPerKh2;
    camera = weapon_camera(view, projection, units);
    // the element's turn and place on the bone (its frame's units: metres, KH2's centimetres x 0.01)
    Matrix local = element_turn(e.rotate);
    for (std::size_t c = 0; c < 3; ++c)
        local[12 + c] = e.translate[c] * khdays::kh2_effects::kDaysPerKh2;
    Matrix bone{};
    std::copy(bone_f, bone_f + 16, bone.begin());
    Matrix placed = fx::multiply(local, bone);
    for (std::size_t r = 0; r < 3; ++r) {
        const float n = stretched ? metre
                                  : std::sqrt(placed[r * 4] * placed[r * 4] + placed[r * 4 + 1] * placed[r * 4 + 1] +
                                              placed[r * 4 + 2] * placed[r * 4 + 2]);
        for (std::size_t c = 0; c < 3; ++c)
            placed[r * 4 + c] = n > 0.0F ? placed[r * 4 + c] / n * e.scale[r] : 0.0F;
        placed[12 + r] /= units;
    }
    camera.world = placed;
}

// As place_bound, on a weapon's bone. False: the weapon's mod model not drawn in the game's frame `frame_wanted` or
// later.
bool bound_camera(const kh2::EffectElement &e, const std::string &weapon, unsigned frame_wanted,
                  kh2::EffectCamera &camera, float &units, float held = 0.0F, bool rest_size = false)
{
    const std::string joint = "kh2_" + std::to_string(e.bone);
    const float none[3] = {};
    float at[3], bone_f[16], view[16], projection[16], metre = 0.0F;
    unsigned frame = 0;
    if (!khdays_models_joint_point(weapon.c_str(), joint.c_str(), 0.0F, none, at, bone_f, view, projection, &metre,
                                   &frame) ||
        !drawn_since(frame, frame_wanted) || !(metre > 0.0F))
        return false;
    if (rest_size && !(held > 0.0F)) { // the model's own size: its root joint's
        float root_at[3], root[16], root_view[16], root_projection[16], root_metre = 0.0F;
        unsigned root_frame = 0;
        if (khdays_models_joint_point(weapon.c_str(), "kh2_0", 0.0F, none, root_at, root, root_view, root_projection,
                                      &root_metre, &root_frame) &&
            root_metre > 0.0F)
            held = root_metre * khdays::kh2_effects::kDaysPerKh2;
    }
    place_bound(e, bone_f, view, projection, metre, held, camera, units);
    return true;
}

// As bound_camera, on the blade the body holding a game's keyblade with no KH2 model would hold a KH2 keyblade's by
// (khdays_models_held_blade, the body `model`'s, the effect's own name): the bone KH2's appearing is bound to (the
// keyblade's bone 2, its blade) where the port puts it in the hand, the keyblade drawn on the same hold.
bool blade_camera(const kh2::EffectElement &e, const std::string &model, unsigned frame_wanted,
                  kh2::EffectCamera &camera, float &units, float held = 0.0F)
{
    float blade[16], view[16], projection[16], metre = 0.0F;
    unsigned frame = 0;
    if (!khdays_models_held_blade(model.c_str(), blade, view, projection, &metre, &frame) || frame < frame_wanted ||
        !(metre > 0.0F))
        return false;
    place_bound(e, blade, view, projection, metre, held, camera, units);
    return true;
}

// The models whose bound effect found no mod's weapon drawn: the game's own drawn for that animation (by render
// object), until it plays another or starts it again.
std::unordered_map<const void *, std::string> refused;
std::unordered_map<const void *, float> refused_frame; // its animation's frame at its last draw

// With the 3D on both screens (Sora's memories) the game builds each screen's world on every other frame
// (Ov106_FrameTask: data_0204be04 the screen whose 3D runs), each with its own models and camera: the other screen's
// effects wait here, so neither ends the other's as gone nor plays them out under its camera.
struct World final {
    std::unordered_map<const void *, std::unique_ptr<Running>> live;
    std::vector<std::unique_ptr<Running>> ending;
    unsigned generation = 1;
    std::unordered_map<const void *, CharacterDraw> characters;
    std::unordered_map<const void *, TrailModel> trail_models;
    std::vector<Ending> endings;
    std::map<std::uint64_t, AnimationTrail> animation_trails;
    std::vector<WeaponDraw> weapons_drawn;
    std::unordered_map<const void *, std::string> refused;
    std::unordered_map<const void *, float> refused_frame;
};
World other_world;
int world_screen = 0, drawn_screen = -1; // the world held here; the one the list being built draws, -1 not known

int screen_now()
{
    return *static_cast<const volatile std::uint8_t *>(KHDAYS_W(KHDAYS_DS_data_0204be04)) != 0 ? 1 : 0;
}

// The world of `screen` held here (a draw's: the screen now; the list's close: its draws' screen)
void follow_screen(int screen)
{
    if (screen == world_screen)
        return;
    world_screen = screen;
    World &w = other_world;
    std::swap(live, w.live);
    std::swap(ending, w.ending);
    std::swap(generation, w.generation);
    std::swap(characters, w.characters);
    std::swap(trail_models, w.trail_models);
    std::swap(endings, w.endings);
    std::swap(animation_trails, w.animation_trails);
    std::swap(weapons_drawn, w.weapons_drawn);
    std::swap(refused, w.refused);
    std::swap(refused_frame, w.refused_frame);
    trail_drawing = nullptr;
}

// How long a bound effect waits for its weapon to be drawn: the game starts the keyblade's appearing (ef_kba00) a few
// frames before it draws the keyblade (seen: 3), while KH2's effect is bound to the weapon from its start.
constexpr unsigned kWeaponWait = 15; // the game's frames

// A bound effect not yet on its weapon made the effect of `m`'s `weapon` line `w` instead (that weapon drawn first):
// its PAX and element, not ticked yet. False: that weapon has none (`none`, or its element missing).
bool rebind(Running &r, int w)
{
    fx::Effects *e = r.owner->weapon_effects[static_cast<std::size_t>(w)];
    const int element = weapon_element(*r.owner, w, r.base_element);
    if (e == nullptr || element < 0 || static_cast<std::size_t>(element) >= e->elements().size())
        return false;
    const kh2::EffectElement &el = e->elements()[static_cast<std::size_t>(element)];
    if (!el.has_record || (el.flags & 1U) == 0)
        return false;
    try {
        r.fx = kh2::EffectInstance(e->blocks()[el.block], el.emitter, ++seeds);
    } catch (const std::exception &) {
        return false;
    }
    r.effects = e;
    r.block = el.block;
    r.element = el;
    r.weapon_index = w;
    r.weapon = r.owner->settings.weapons[static_cast<std::size_t>(w)].model;
    r.clock = {};
    return true;
}

// A bound effect not yet on its weapon made the effect of `m`'s `otherwise` line `o` (that game weapon drawn while it
// waited), not ticked yet: an element KH2 binds (flag 1) on the holder's blade (blade_camera), another at the model's
// place facing the camera. False: the line's element missing.
bool fall_back(Running &r, int o)
{
    fx::Effects *e = r.owner->other_effects[static_cast<std::size_t>(o)];
    const int line = r.owner->settings.others[static_cast<std::size_t>(o)].element;
    const int element = line >= 0 ? line : r.base_element;
    if (e == nullptr || element < 0 || static_cast<std::size_t>(element) >= e->elements().size())
        return false;
    const kh2::EffectElement &el = e->elements()[static_cast<std::size_t>(element)];
    try {
        r.fx = kh2::EffectInstance(e->blocks()[el.block], el.emitter, ++seeds);
    } catch (const std::exception &) {
        return false;
    }
    r.effects = e;
    r.block = el.block;
    r.element = el;
    r.bound = el.has_record && (el.flags & 1U) != 0;
    r.on_blade = r.bound;
    r.on_weapon = false;
    r.weapon_index = -1;
    r.weapon.clear();
    r.clock = {};
    if (tracing())
        khdays_log("kh2 effects: %s's %s on a game's weapon at frame %u: KH2's element %d of %s %s", r.model.c_str(),
                   r.animation.c_str(), khdays_link_frame(), element, e->relative().c_str(),
                   r.on_blade ? "on the hand's blade" : "facing the camera");
    return true;
}

// A bound effect's ticks to the game's frame on its weapon's bone, drawn; started once its weapon is drawn (waiting
// up to kWeaponWait, neither ticked nor drawn). False: it is gone -- its weapon never drawn (another keyblade: the
// game's own effect then), or, with its record's flag 0x400, its weapon gone, which deletes it in KH2
// (ryj::PAX::MANAGER::bind_effect_off) -- or its weapon unseen since.
bool draw_bound(Running &r)
{
    const unsigned now = khdays_link_frame();
    kh2::EffectCamera camera{};
    float units = 1.0F;
    // its later elements: a bound one on the weapon (gone with it), another at the model's place
    const auto later = [&r] {
        start_due(r, r.place);
        for (auto c = r.children.begin(); c != r.children.end();) {
            if ((*c)->bound) {
                if (!draw_bound(**c)) {
                    c = r.children.erase(c);
                    continue;
                }
            } else {
                draw_placed(**c, r.place);
            }
            ++c;
        }
        return true;
    };
    // a trail element (flag 0x10000): KH2's trail on the weapon's bones (its points), not drawn as an effect; its
    // block (a `loop`ed one) taken from `fx`, which is left unticked
    if (r.as_trail || (!r.on_blade && !r.silent && r.element.has_record && (r.element.flags & 0x10000U) != 0)) {
        if (!r.as_trail) {
            r.as_trail = true;
            r.trail_serial = ++trail_serials;
        }
        AnimationTrail &t = animation_trails[r.trail_serial];
        if (!t.trail) {
            try {
                t.trail = std::make_unique<Trail>(*r.effects, r.element, ++seeds);
            } catch (const std::exception &) {
                return false;
            }
            std::swap(t.trail->fx, r.fx);
            t.trail->model = r.model;
            t.trail->weapon = r.weapon;
            t.trail->coloured = r.coloured;
            t.trail->colour = r.colour;
            t.trail->opacity = r.opacity;
        }
        t.seen = generation;
        run_trail(*t.trail);
        return later();
    }
    // waiting: another of its weapons drawn first makes it that weapon's (not a `hands` copy's: its weapon is the one
    // carrying its bone); one of the game's `otherwise` weapons, that line's effect at the model's place
    if (!r.on_weapon && !r.on_blade && r.owner != nullptr && r.hand < 0) {
        const int w = weapon_drawn(*r.owner, now >= 2U ? now - 2U : 0U);
        if (w >= 0 && w != r.weapon_index && !rebind(r, w))
            return false;
        if (w < 0) {
            const int o = other_drawn(*r.owner, r.waiting_since, false);
            if (o >= 0) {
                if (!fall_back(r, o))
                    return false;
                if (!r.bound) {
                    draw_at(r, r.place);
                    return true;
                }
            }
        }
    }
    const unsigned wanted = now >= 2U ? now - 2U : 0U;
    if (r.silent && !r.on_blade) {
        // another copy's element (`hands`), drawn by that copy: nothing of its own to place on this copy's weapon,
        // which need not carry its bone; its later elements still bound
        r.on_weapon = true;
    } else if (r.on_blade ? blade_camera(r.element, r.model, wanted, camera, units, r.units)
                          : bound_camera(r.element, r.weapon, wanted, camera, units, r.units, r.rest_size)) {
        r.bound_view = camera;
        r.units = units;
        // the weapon appearing (YS::WEAPON::appear starts its element of id 0 and, but for object 114, a white object
        // fog from wholly white back to its own colour over 16 frames: set_fog(255, 255, 255, 0, 0) then (.., 1, 16))
        if (!r.on_weapon && !r.on_blade && r.element.has_record && r.element.id == 0)
            khdays_models_flash(r.weapon.c_str(), 0xffffffU, 16.0F);
        r.on_weapon = true;
    } else if (!r.on_weapon) {
        return now - r.waiting_since <= kWeaponWait;
    } else if ((r.element.flags & 0x400U) != 0) {
        return false;
    }
    if (!r.silent) {
        fx::advance(r.fx, r.clock, r.bound_view, r.draws);
        if (r.fx.done())
            r.draws.clear();
        fx::submit(*r.effects, r.block, r.draws, 1.0F, tracing(), r.coloured ? &r.colour : nullptr, r.opacity);
    }
    return later();
}

// An effect on a character (`body`): bound to the joint carrying its node as the body was drawn in the last frames,
// ticked to the game's frame and drawn; the body unseen since, where it was last (its camera kept). With `facing`, at
// the joint's place facing the camera (draw_at), the joint's turn and the record's place not taken.
void draw_on_body(Running &r)
{
    const unsigned now = khdays_link_frame();
    const void *body = r.body;
    float joint[16], view[16], projection[16], metre = 0.0F;
    if (khdays_models_body_node(r.body_node.c_str(), nullptr, 0.0F, now >= 2U ? now - 2U : 0U, &body, joint, view,
                                projection, &metre) &&
        metre > 0.0F) {
        Matrix bone;
        std::copy(joint, joint + 16, bone.begin());
        // ryj::PAX::MANAGER::bind: the record's flag 4 keeps the bone's place alone, else its whole frame
        float size = metre;
        const Matrix frame = (r.element.flags & 4U) != 0 || r.facing
                                 ? khdays::kh2_effects::bone_place_frame(bone, size)
                                 : bone;
        if (r.facing) {
            Matrix cam;
            std::copy(view, view + 16, cam.begin());
            r.body_place.view = fx::multiply(frame, cam);
            std::copy(projection, projection + 16, r.body_place.projection.begin());
            r.units = 1.0F;
        } else {
            kh2::EffectCamera camera{};
            float units = 1.0F;
            place_bound(r.element, frame.data(), view, projection, size * r.scale, 0.0F, camera, units);
            r.bound_view = camera;
            r.units = units;
        }
    }
    if (!(r.units > 0.0F)) // its body never seen
        return;
    if (r.facing) {
        draw_at(r, r.body_place);
        return;
    }
    fx::advance(r.fx, r.clock, r.bound_view, r.draws);
    if (r.fx.done())
        r.draws.clear();
    fx::submit(*r.effects, r.block, r.draws, 1.0F, tracing(), r.coloured ? &r.colour : nullptr, r.opacity);
}

// The character a model drawn at `view` (its space to the view) goes with: the body whose joint carrying the game node
// `node` is nearest the model's place (within 4 of the game's units; the game scatters autoglide's copies about a
// point on the character, and puts cure at its feet), drawn in the last frames. Null: none (no mod's model for it).
const void *body_near(const std::string &node, const Matrix &view)
{
    float camera[16];
    if (!khdays_g3d_camera(camera))
        return nullptr;
    Matrix cam;
    std::copy(camera, camera + 16, cam.begin());
    const Matrix here = fx::multiply(view, fx::inverse_affine(cam));
    const float near[3] = {here[12], here[13], here[14]};
    const unsigned now = khdays_link_frame();
    const void *body = nullptr;
    float joint[16], camera_then[16], projection[16], metre = 0.0F;
    return khdays_models_body_node(node.c_str(), near, 4.0F, now >= 2U ? now - 2U : 0U, &body, joint, camera_then,
                                   projection, &metre)
               ? body
               : nullptr;
}

// An element its owner's settings put on a character (`body <element> <node> [<pax>]`): bound to the character near
// the model (drawn at `view`) at KH2's size (the model's scale not taken); none near, it stays as it was placed.
void bind_to_body(Running &r, const Model *owner, int number, const std::string &pax, const Matrix &view)
{
    if (owner == nullptr)
        return;
    const std::string *node = khdays::kh2_effects::element_setting(owner->settings.bodies, number, pax);
    if (node == nullptr)
        return;
    const void *body = body_near(*node, view);
    if (body == nullptr) {
        if (tracing() && r.body_element < 0)
            khdays_log("kh2 effects: %s's element %d of %s: no character's %s near, placed as the model until one is",
                       r.model.c_str(), number, pax.c_str(), node->c_str());
        r.body_owner = owner;
        r.body_element = number;
        r.body_pax = pax;
        return;
    }
    r.body_element = -1;
    r.body = body;
    r.body_node = *node;
    r.scale = owner->settings.scale;
}

// Whether a mod has a model for the game's model `name` (models.cpp's files: glTF, binary glTF, FBX or KH2's).
bool has_mod_model(const std::string &name)
{
    static std::map<std::string, bool> known;
    const auto it = known.find(name);
    if (it != known.end())
        return it->second;
    char path[512];
    bool found = false;
    for (const char *extension : {".gltf", ".glb", ".fbx", ".mdlx"})
        found =
            found || khdays_mods_find(("graphics/" + name + extension).c_str(), path, static_cast<int>(sizeof(path)));
    known.emplace(name, found);
    return found;
}

// A trail's ticks to the game's frame: the weapon's points given each KH2 tick (between the last frame's and this
// one's: the game poses the weapon once a frame, KH2 every tick), then drawn. A weapon not drawn this frame leaves
// the points where they were.
void follow_camera(kh2::EffectCamera &c, float units);

void run_trail(Trail &t)
{
    const unsigned now = khdays_link_frame();
    std::array<std::array<float, 3>, 2> points{};
    kh2::EffectCamera camera{};
    float units = 1.0F;
    // the weapon drawn this frame or the last two (the game's frame may move on before the list closes); the game's
    // own weapon (`weapon game`): its blade as its trail model's draw placed it, the world's units Days's (a metre one)
    if (t.game ? t.game_new
               : weapon_points(t.element, t.weapon, now >= 2U ? now - 2U : 0U, points, camera, units,
                               t.has_last ? t.units : 0.0F)) {
        if (t.game) {
            points = t.game_points;
            units = khdays::kh2_effects::kDaysPerKh2;
            camera = weapon_camera(t.game_camera.data(), t.game_projection.data(), units);
            t.game_new = false;
        }
        t.camera = camera;
        t.units = units;
    } else if (t.has_last) {
        points = t.last;
        follow_camera(t.camera, t.units); // its world kept, under the camera now
    } else {
        return;
    }
    unsigned ticks = 1;
    if (t.started)
        ticks = fx::steps_for(now >= t.frame ? now - t.frame : 1U, t.owed);
    t.started = true;
    t.frame = now;
    const auto from = t.has_last ? t.last : points;
    for (unsigned i = 0; i < ticks; ++i) {
        const float f = static_cast<float>(i + 1) / static_cast<float>(ticks);
        std::vector<kh2::EffectPoint> given(2);
        for (std::size_t j = 0; j < 2; ++j)
            for (std::size_t c = 0; c < 3; ++c)
                given[j].place[c] = (from[j][c] + (points[j][c] - from[j][c]) * f) / t.units;
        t.fx.set_points(std::move(given));
        const bool last = i + 1 == ticks;
        if (last)
            t.draws.clear();
        fx::tick(t.fx, t.camera, last ? &t.draws : nullptr);
    }
    t.last = points;
    t.has_last = true;
    if (t.fx.done())
        t.draws.clear();
    if (tracing() && now % 10U == 0U) {
        std::size_t triangles = 0;
        for (const auto &d : t.draws)
            triangles += d.triangles.size() / 3;
        khdays_log("kh2 effects: %s's KH2 trail at frame %u: points %.3f %.3f %.3f / %.3f %.3f %.3f, %.5f a cm, "
                   "%zu draws, %zu triangles%s",
                   t.model.c_str(), now, static_cast<double>(points[0][0]), static_cast<double>(points[0][1]),
                   static_cast<double>(points[0][2]), static_cast<double>(points[1][0]),
                   static_cast<double>(points[1][1]), static_cast<double>(points[1][2]), static_cast<double>(t.units),
                   t.draws.size(), triangles, t.fx.done() ? ", done" : "");
    }
    fx::submit(*t.effects, t.element.block, t.draws, 1.0F, tracing(), t.coloured ? &t.colour : nullptr, t.opacity);
}

// How far along a weapon's length KH2's weapon point `bone` lies from its frame (YS::OBJ::get_bone_matrix, PS3
// 0x45e240: 0x4003/4 the tip, the length along the top's x; 0x4005/6 the frame itself; 0x4007/8 half); -1 not one.
float weapon_point_along(std::uint16_t bone)
{
    switch (bone) {
    case 0x4003:
    case 0x4004: return 1.0F;
    case 0x4005:
    case 0x4006: return 0.0F;
    case 0x4007:
    case 0x4008: return 0.5F;
    default: return -1.0F;
    }
}

// A `with` element placed on its trail's weapon now: on a mod's KH2 keyblade by its record's bone (its weapon points
// on the settings' `top`), on the game's own weapon (`weapon game`) by the blade: its frame at the base, KH2's -x
// toward the tip (as a KH2 keyblade's top: W_EX010's tip at -78 cm), y the view's up across it. False: not placed.
bool place_glow(Glow &g, bool game, const std::string &weapon, const khdays::kh2_effects::Settings &s,
                const Blade &blade)
{
    const unsigned now = khdays_link_frame(), wanted = now >= 2U ? now - 2U : 0U;
    const float along = weapon_point_along(g.element.bone);
    kh2::EffectCamera camera{};
    float units = 1.0F;
    if (game) {
        if (!blade.valid)
            return false;
        std::array<float, 3> dir{};
        float length = 0.0F;
        for (std::size_t c = 0; c < 3; ++c) {
            dir[c] = blade.tip[c] - blade.base[c];
            length += dir[c] * dir[c];
        }
        length = std::sqrt(length);
        if (!(length > 0.0F))
            return false;
        std::array<float, 3> x{}, up{blade.camera[1], blade.camera[5], blade.camera[9]}, y{}, z{};
        float dot = 0.0F;
        for (std::size_t c = 0; c < 3; ++c) {
            x[c] = -dir[c] / length;
            dot += up[c] * x[c];
        }
        float n = 0.0F;
        for (std::size_t c = 0; c < 3; ++c) {
            y[c] = up[c] - x[c] * dot;
            n += y[c] * y[c];
        }
        n = std::sqrt(n);
        if (!(n > 1e-4F))
            y = std::fabs(x[1]) < 0.9F ? std::array<float, 3>{0.0F, 1.0F, 0.0F}
                                       : std::array<float, 3>{1.0F, 0.0F, 0.0F};
        else
            for (auto &c : y)
                c /= n;
        z = {x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0]};
        const float at = along > 0.0F ? along : 0.0F;
        float frame[16] = {x[0],
                           x[1],
                           x[2],
                           0,
                           y[0],
                           y[1],
                           y[2],
                           0,
                           z[0],
                           z[1],
                           z[2],
                           0,
                           blade.base[0] + dir[0] * at,
                           blade.base[1] + dir[1] * at,
                           blade.base[2] + dir[2] * at,
                           1};
        place_bound(g.element, frame, blade.camera.data(), blade.projection.data(), 1.0F, g.units, camera, units);
    } else if (along >= 0.0F) {
        if (s.top_joint.empty())
            return false; // a weapon point with no `top` for this keyblade
        const float offset[3] = {s.top_length * along * khdays::kh2_effects::kDaysPerKh2, 0.0F, 0.0F};
        float at[3], frame[16], view[16], projection[16], metre = 0.0F;
        unsigned frame_number = 0;
        if (!khdays_models_joint_point(weapon.c_str(), s.top_joint.c_str(), 0.0F, offset, at, frame, view, projection,
                                       &metre, &frame_number) ||
            frame_number < wanted || !(metre > 0.0F))
            return false;
        frame[12] = at[0];
        frame[13] = at[1];
        frame[14] = at[2];
        place_bound(g.element, frame, view, projection, metre, g.units, camera, units);
    } else if (!bound_camera(g.element, weapon, wanted, camera, units, g.units)) {
        return false;
    }
    g.camera = camera;
    g.units = units;
    return true;
}

// A weapon effect not placed again this frame (its trail closed, playing out; the game's trail model not drawn):
// its world kept, its view the camera's now, so what it left in the world stays there as the camera moves.
void follow_camera(kh2::EffectCamera &c, float units)
{
    float now[16];
    if (!(units > 0.0F) || khdays_g3d_camera(now) == 0)
        return;
    Matrix camera{};
    std::copy(now, now + 16, camera.begin());
    c.view = khdays::kh2_effects::weapon_camera(camera, camera, units).view;
}

// A `with` element's ticks to the game's frame, drawn where it was last placed (`placed`: placed this frame, else
// under the camera now).
void run_glow(Glow &g, bool placed)
{
    if (!(g.units > 0.0F))
        return;
    if (!placed)
        follow_camera(g.camera, g.units);
    fx::advance(g.fx, g.clock, g.camera, g.draws);
    if (g.fx.done())
        g.draws.clear();
    fx::submit(*g.effects, g.element.block, g.draws, 1.0F, tracing(), g.coloured ? &g.colour : nullptr);
}

// The 3D list closes: each weapon's trail whose shapes the list's draw sent runs KH2's trail, one not shown closes.
void trails_closing()
{
    // animation lines' trails whose effect was not drawn in the last list: closed, played out on their weapon
    for (auto it = animation_trails.begin(); it != animation_trails.end();) {
        if (generation - it->second.seen <= 1U) {
            ++it;
            continue;
        }
        if (it->second.trail) {
            it->second.trail->fx.stop();
            Ending e;
            e.weapon = it->second.trail->weapon;
            e.trail = std::move(it->second.trail);
            endings.push_back(std::move(e));
        }
        it = animation_trails.erase(it);
    }
    for (auto it = trail_models.begin(); it != trail_models.end();) {
        TrailModel &tm = it->second;
        bool any = false;
        // the game's own weapon's blade as it is drawn now (`weapon game`)
        const Blade blade = tm.generation == generation ? weapon_blade(tm) : Blade{};
        if (tracing() && tm.generation == generation && khdays_link_frame() % 10U == 0U)
            khdays_log("kh2 effects: %s's game weapon at frame %u: %s base %.3f %.3f %.3f, tip %.3f %.3f %.3f (%zu "
                       "weapons drawn)",
                       tm.model->name.c_str(), khdays_link_frame(), blade.valid ? "found," : "none,",
                       static_cast<double>(blade.base[0]), static_cast<double>(blade.base[1]),
                       static_cast<double>(blade.base[2]), static_cast<double>(blade.tip[0]),
                       static_cast<double>(blade.tip[1]), static_cast<double>(blade.tip[2]), weapons_drawn.size());
        for (auto &[w, lane] : tm.lanes) {
            const bool shown = tm.generation == generation && lane.drawn && lane.shapes > 0;
            if (tracing() && tm.generation == generation && khdays_link_frame() % 10U == 0U)
                khdays_log("kh2 effects: %s taken at frame %u for %s: %u of its shapes shown", tm.model->name.c_str(),
                           khdays_link_frame(), lane.weapon.c_str(), lane.shapes);
            if (shown && lane.running == nullptr) {
                const kh2::EffectElement &element = lane.effects->elements()[static_cast<std::size_t>(lane.element)];
                try {
                    lane.running = std::make_unique<Trail>(*lane.effects, element, ++seeds);
                    lane.running->model = tm.model->name;
                    lane.running->weapon = lane.weapon;
                    // its `weapon` line's colour, else the file's; its `points` and `bones` in place of its record's
                    const auto &line = tm.model->settings.weapons[lane.line];
                    lane.running->coloured = line.coloured || tm.model->settings.coloured;
                    lane.running->colour = line.coloured ? line.colour : tm.model->settings.colour;
                    lane.running->element = line_element(lane.running->element, line);
                    // `trail <element> loop`: its emitter repeating while its shape shows, then played out
                    if (const auto &st = tm.model->settings; st.trail_loop) {
                        khdays::kh2_effects::ElementOptions o;
                        o.loop = true;
                        o.loop_from = st.trail_loop_from;
                        o.loop_to = st.trail_loop_to;
                        if (auto looped = looped_block(*lane.effects, element, o, nullptr))
                            lane.running->fx = kh2::EffectInstance(std::move(looped), element.emitter, ++seeds);
                    }
                    lane.running->opacity = tm.model->settings.trail_opacity;
                    lane.running->game = lane.game;
                    if (tracing())
                        khdays_log("kh2 effects: %s shows at frame %u: KH2's trail (element %d of %s) on %s",
                                   tm.model->name.c_str(), khdays_link_frame(), lane.element,
                                   lane.effects->relative().c_str(), lane.weapon.c_str());
                } catch (const std::exception &e) {
                    khdays_log("kh2 effects: %s's element %d cannot be played (%s)", lane.effects->relative().c_str(),
                               lane.element, e.what());
                }
                // its `with` elements start with it
                const auto &with = tm.model->settings.with;
                for (std::size_t i = 0; i < with.size() && lane.running != nullptr; ++i) {
                    fx::Effects *e = i < tm.model->with_effects.size() ? tm.model->with_effects[i] : nullptr;
                    if (e == nullptr || with[i].element < 0 ||
                        static_cast<std::size_t>(with[i].element) >= e->elements().size())
                        continue;
                    try {
                        auto g = std::make_unique<Glow>(*e, e->elements()[static_cast<std::size_t>(with[i].element)],
                                                        ++seeds);
                        g->coloured = with[i].coloured || tm.model->settings.coloured;
                        g->colour = with[i].coloured ? with[i].colour : tm.model->settings.colour;
                        lane.glows.push_back(std::move(g));
                    } catch (const std::exception &x) {
                        khdays_log("kh2 effects: %s's element %d cannot be played (%s)", e->relative().c_str(),
                                   with[i].element, x.what());
                    }
                }
            } else if (!shown && lane.running != nullptr) {
                lane.running->fx.stop();
                if (tracing())
                    khdays_log("kh2 effects: %s's trail on %s gone at frame %u: KH2's trail plays out",
                               tm.model->name.c_str(), lane.weapon.c_str(), khdays_link_frame());
                Ending e; // played out on its weapon while that is drawn (KH2's are bound to it till done)
                e.trail = std::move(lane.running);
                for (auto &g : lane.glows) { // closed with it (KH2's loop end)
                    g->fx.stop();
                    e.glows.push_back(std::move(g));
                }
                lane.glows.clear();
                e.weapon = lane.weapon;
                e.game = lane.game;
                e.actor = lane.actor;
                e.settings = &tm.model->settings;
                e.projection = e.trail->game_projection;
                endings.push_back(std::move(e));
            }
            if (lane.running != nullptr) {
                if (lane.game && blade.valid) {
                    lane.actor = blade.actor;
                    lane.running->game_points = {blade.base, blade.tip};
                    lane.running->game_camera = blade.camera;
                    lane.running->game_projection = blade.projection;
                    lane.running->game_new = true;
                }
                run_trail(*lane.running);
                for (auto &g : lane.glows) {
                    const bool placed = place_glow(*g, lane.game, lane.weapon, tm.model->settings, blade);
                    run_glow(*g, placed);
                }
                any = true;
            }
        }
        if (!any && generation - tm.generation > 600U)
            it = trail_models.erase(it);
        else
            ++it;
    }
    // the closed: on their weapon while it is drawn (a mod's by its joints; the game's found again by its holder,
    // under the camera now), else where they were
    for (auto it = endings.begin(); it != endings.end();) {
        Ending &e = *it;
        Blade blade;
        if (e.game) {
            float now[16];
            std::array<float, 16> camera{};
            if (khdays_g3d_camera(now) != 0) {
                std::copy(now, now + 16, camera.begin());
                blade = held_blade(e.actor, camera, e.projection, e.trail ? e.trail->model.c_str() : "?");
            }
            if (blade.valid && e.trail) {
                e.trail->game_points = {blade.base, blade.tip};
                e.trail->game_camera = blade.camera;
                e.trail->game_new = true;
            }
        }
        if (e.trail) {
            run_trail(*e.trail);
            if (e.trail->fx.done() || !e.trail->has_last) // (or its weapon never seen: nothing to play out)
                e.trail.reset();
        }
        for (auto g = e.glows.begin(); g != e.glows.end();) {
            run_glow(**g, e.settings != nullptr && place_glow(**g, e.game, e.weapon, *e.settings, blade));
            if ((*g)->fx.done() || !((*g)->units > 0.0F))
                g = e.glows.erase(g);
            else
                ++g;
        }
        if (!e.trail && e.glows.empty())
            it = endings.erase(it);
        else
            ++it;
    }
}

// The display list (its DS address) of the shape named `name` of the game's model at `resource`, 0 none:
// NNSG3dResMdl's ofsShp at +0xc, an NNSG3dResShp whose dictionary (numEntry at +1, ofsEntry at +6; the entries'
// sizeUnit at +0, ofsName at +2, names 16 bytes) gives each NNSG3dResShpData's offset, its ofsDL at +8: the list
// NNSi_G3dFuncSbcSHP sends (the SDK's layout; checked on r2's bf_w00_trace).
std::uint32_t shape_list(const void *resource, const std::string &name)
{
    const u32 mdl = KHDAYS_REF(resource);
    const auto u16_at = [](u32 a) { return static_cast<u32>(*static_cast<const std::uint16_t *>(KHDAYS_W(a))); };
    const auto u32_at = [](u32 a) {
        std::uint32_t v = 0;
        std::memcpy(&v, KHDAYS_W(a), 4);
        return v;
    };
    if (!khdays_game_ram(mdl + 0x10U))
        return 0;
    const u32 shp = mdl + u32_at(mdl + 0xcU);
    if (!khdays_game_ram(shp + 8U))
        return 0;
    const u32 count = *static_cast<const std::uint8_t *>(KHDAYS_W(shp + 1U)), header = shp + u16_at(shp + 6U);
    if (!khdays_game_ram(header + 4U))
        return 0;
    const u32 unit = u16_at(header), names = header + u16_at(header + 2U);
    for (u32 i = 0; i < count && khdays_game_ram(names + 16U * i + 15U) && khdays_game_ram(header + 8U + unit * i);
         ++i) {
        const char *text = static_cast<const char *>(KHDAYS_W(names + 16U * i));
        if (name != std::string(text, strnlen(text, 16)))
            continue;
        const u32 data = shp + u32_at(header + 4U + unit * i);
        return khdays_game_ram(data + 12U) ? data + u32_at(data + 8U) : 0U;
    }
    return 0;
}

// A trail model's draw begins: taken (its weapons' shapes left out, KH2's trails in their place) while a mod's model
// is drawn for one of its `weapon` models; else the game's trail is drawn. With `weapon` lines naming the trail
// model's shapes, each such weapon's trail is its own, shown with its shape; a shape whose weapon has no mod's model
// drawn stays the game's (khdays_kh2_effects_shape).
int trail_begin(const Model &m, const void *object, const void *resource)
{
    const unsigned now = khdays_link_frame();
    // drawn at no size: hidden, its trails ending (the boss Saix's K, Ov259_OnMessage's 16 and 17 scaling it to 0 and
    // back to 1 around his hit windows, Ov259_HitWindowStep; its shape is still sent)
    {
        const Matrix v = fx::place_now().view;
        const float det = v[0] * (v[5] * v[10] - v[6] * v[9]) - v[1] * (v[4] * v[10] - v[6] * v[8]) +
                          v[2] * (v[4] * v[9] - v[5] * v[8]);
        if (!(std::fabs(det) > 1e-12F))
            return 0;
    }
    bool shaped = false;
    for (const auto &w : m.settings.weapons)
        shaped = shaped || !w.shape.empty();
    struct Found {
        int key;
        std::size_t w;
        fx::Effects *effects;
        int element;
        std::uint32_t list;
    };
    std::vector<Found> found;
    int game = -1; // a `weapon game` line: the game's own weapon, when no mod's model is drawn for the others
    for (std::size_t w = 0; w < m.settings.weapons.size() && (shaped || found.empty()); ++w) {
        const auto &line = m.settings.weapons[w];
        fx::Effects *e = m.weapon_effects[w];
        const int t = weapon_element(m, static_cast<int>(w), m.settings.trail);
        if (line.model == khdays::kh2_effects::kGameWeapon) {
            if (e != nullptr && game < 0)
                game = static_cast<int>(w);
            continue;
        }
        if (e == nullptr || (shaped && line.shape.empty()))
            continue; // `none`, or a PAX that cannot be played: the game's trail with it
        static std::map<std::string, bool> said;
        if (static_cast<std::size_t>(t) >= e->elements().size() ||
            (e->elements()[static_cast<std::size_t>(t)].flags & 0x10000U) == 0) {
            if (!said[m.name + e->relative()])
                khdays_log("kh2 effects: %s: %s's element %d is no trail on two bones (KH2's flag 0x10000): Days's "
                           "drawn; name the weapon's trail element in its .kh2fx.txt",
                           m.name.c_str(), e->relative().c_str(), t);
            said[m.name + e->relative()] = true;
            continue;
        }
        std::uint32_t list = 0;
        if (shaped) {
            list = shape_list(resource, line.shape);
            if (list == 0) {
                if (!said[m.name + "/" + line.shape])
                    khdays_log("kh2 effects: %s has no shape %s: %s's trail stays the game's; name one of the trail "
                               "model's shapes (--dump-graphics) last on its `weapon` line",
                               m.name.c_str(), line.shape.c_str(), line.model.c_str());
                said[m.name + "/" + line.shape] = true;
                continue;
            }
        }
        std::array<std::array<float, 3>, 2> points{};
        kh2::EffectCamera camera{};
        float units = 1.0F;
        // drawn this frame or the last two: the weapon and its trail are drawn in either order
        if (weapon_points(line_element(e->elements()[static_cast<std::size_t>(t)], line), line.model,
                          now >= 2U ? now - 2U : 0U, points, camera, units))
            found.push_back({shaped ? static_cast<int>(w) : -1, w, e, t, list});
    }
    // no mod's model drawn for its weapons: a `weapon game` line's trail on the game's own weapon (its blade the
    // weapon model's, weapon_blade), the lane -2
    if (found.empty() && game >= 0) {
        const int t = weapon_element(m, game, m.settings.trail);
        if (t >= 0 && static_cast<std::size_t>(t) < m.weapon_effects[static_cast<std::size_t>(game)]->elements().size())
            found.push_back(
                {-2, static_cast<std::size_t>(game), m.weapon_effects[static_cast<std::size_t>(game)], t, 0U});
    }
    if (found.empty()) {
        if (tracing() && now % 30U == 0U)
            khdays_log("kh2 effects: %s drawn at frame %u, no mod's model drawn for its weapons lately: Days's trail",
                       m.name.c_str(), now);
        return 0; // no mod's weapon drawn for it: the game's trail
    }
    fx::on_list_closing(list_closing);
    TrailModel &tm = trail_models[object];
    if (tm.generation != generation) {
        tm.generation = generation;
        for (auto &[w, lane] : tm.lanes) {
            lane.shapes = 0;
            lane.drawn = false;
        }
        tm.placed = false;
    }
    tm.model = &m;
    { // the camera and projection of this draw (the game's weapon's trail is drawn by them, weapon_blade)
        const fx::Place drawn = fx::place_now();
        float camera[16];
        if (khdays_g3d_camera(camera) != 0) {
            std::copy(camera, camera + 16, tm.camera.begin());
            tm.projection = drawn.projection;
            const Matrix at = fx::multiply(drawn.view, fx::inverse_affine(tm.camera));
            tm.place = {at[12], at[13], at[14]};
            tm.placed = true;
        }
    }
    for (const Found &f : found) {
        TrailLane &lane = tm.lanes[f.key];
        lane.weapon = m.settings.weapons[f.w].model;
        lane.line = f.w;
        lane.effects = f.effects;
        lane.element = f.element;
        lane.list = f.list;
        lane.game = f.key == -2;
        lane.drawn = true;
        if (lane.running != nullptr)
            lane.running->weapon = lane.weapon;
    }
    trail_drawing = object;
    return 1;
}

// The 3D list closes: the effects whose model it did not draw play out where it was, under the camera now.
void list_closing()
{
    follow_screen(drawn_screen >= 0 ? drawn_screen : screen_now());
    drawn_screen = -1;
    trails_closing();
    for (auto it = live.begin(); it != live.end();) {
        Running &r = *it->second;
        if (r.generation == generation) {
            if (r.one_per_character) {
                draw_on_body(r);
                ++it;
                continue;
            }
            // one along a `node`: now that the list's draws have placed it (this frame's node and camera, not the last's:
            // drawn with the last's, what it leaves in the world swam as the camera moved)
            if (!r.node.empty()) {
                draw_on_node(r);
                ++it;
                continue;
            }
            // a bound one drawn on its weapon now that the list's draws are in (the weapon drawn before or after it)
            if (r.bound && !draw_bound(r)) {
                if (!r.on_weapon)
                    refused[it->first] = r.animation; // another weapon: the game's own effect from the next frame
                if (tracing())
                    khdays_log("kh2 effects: %s's %s at frame %u: %s", r.model.c_str(), r.animation.c_str(),
                               khdays_link_frame(),
                               r.on_weapon ? "its weapon gone, KH2's deleted" : "no mod's weapon drawn, Days's drawn");
                it = live.erase(it);
                continue;
            }
            ++it;
            continue;
        }
        end_one(std::move(it->second), "gone");
        it = live.erase(it);
    }
    float camera[16];
    const bool has_camera = khdays_g3d_camera(camera) != 0;
    Matrix now{};
    std::copy(camera, camera + 16, now.begin());
    for (auto it = ending.begin(); it != ending.end();) {
        Running &r = **it;
        // `fade`: its alpha down to 0 by its last frame, then removed with its children (nothing of it kept)
        if (r.fade > 0) {
            const unsigned frame_now = khdays_link_frame();
            if (frame_now >= r.fade_end) {
                if (tracing())
                    khdays_log("kh2 effects: %s's %s faded out at frame %u: KH2's removed", r.model.c_str(),
                               r.animation.c_str(), frame_now);
                it = ending.erase(it);
                continue;
            }
            const float share = static_cast<float>(r.fade_end - frame_now) / static_cast<float>(r.fade);
            const auto faded = [share](Running &one) {
                if (one.fade_from < 0.0F)
                    one.fade_from = one.opacity;
                one.opacity = one.fade_from * share;
            };
            faded(r);
            for (auto &c : r.children)
                faded(*c);
        }
        if (r.one_per_character) { // played out on its character
            draw_on_body(r);
            if (r.fx.done() || !(r.units > 0.0F))
                it = ending.erase(it);
            else
                ++it;
            continue;
        }
        if (!r.node.empty()) { // played out along its node
            if (!draw_on_node(r) || r.fx.done())
                it = ending.erase(it);
            else
                ++it;
            continue;
        }
        if (r.bound) { // played out on its weapon (its unbound children where the model was)
            if (r.in_world && has_camera)
                r.place.view = fx::multiply(r.world, now);
            if (!draw_bound(r) || finished(r))
                it = ending.erase(it);
            else
                ++it;
            continue;
        }
        fx::Place p = r.place;
        if (r.in_world && r.follow) // moved with its character (`follow`)
            follow_character(r);
        if (r.in_world && has_camera)
            p.view = fx::multiply(r.world, now);
        draw_placed(r, p);
        if (finished(r))
            it = ending.erase(it);
        else
            ++it;
    }
    ++generation;
}

// The scale the game draws the model being drawn at (`unscaled`): the latest flush's base transform's (the game's
// G3D base scale, NNS_G3dGlbSetBaseScale; Scene_DrawNode flushes right before its draw), its volume's cube root; 1
// when there is none.
float game_base_scale()
{
    float base[16];
    if (khdays_g3d_base(base) == 0)
        return 1.0F;
    const float det = base[0] * (base[5] * base[10] - base[6] * base[9]) -
                      base[1] * (base[4] * base[10] - base[6] * base[8]) +
                      base[2] * (base[4] * base[9] - base[5] * base[8]);
    const float s = std::cbrt(std::fabs(det));
    return s > 1e-4F && std::isfinite(s) ? s : 1.0F;
}

// The alpha the game last set on the model `resource` (an NNSG3dResMdl), 0..31: NNS_G3dMdlSetMdlAlphaAll writes it to
// every material's polygon attributes (NNSG3dResMatData +0xc, bits 16-20). The materials: ofsMat (+8), an
// NNSG3dResMat, its dictionary at +4 (numEntry +1, ofsEntry +6: a u16 entry size, then each material's offset from
// the NNSG3dResMat); the first one's read. -1 when it has none.
int model_alpha(const void *resource)
{
    const auto *mdl = static_cast<const unsigned char *>(resource);
    std::uint32_t mat_at = 0, material = 0, poly = 0;
    std::uint16_t entries_at = 0;
    std::memcpy(&mat_at, mdl + 8, 4);
    const unsigned char *mat = mdl + mat_at;
    if (mat[4 + 1] == 0)
        return -1;
    std::memcpy(&entries_at, mat + 4 + 6, 2);
    std::memcpy(&material, mat + 4 + entries_at + 4, 4);
    std::memcpy(&poly, mat + material + 0xc, 4);
    return static_cast<int>((poly >> 16) & 31U);
}

// `hands`: the bone of `m`'s copy being drawn now, the one of the settings' `hands` nearest the copy's place on any
// `weapon` line's model drawn in the last frames (Axel's Limit1, drawn once at each joint his chakrams are carried on,
// ax_h_L and ax_h_R: Ov031_ActorCtor, Ov031_configureSubObjectSlot; Xigbar's reload, each gun a model of its own),
// -1 none placed yet; `w` the weapon line whose model placed it.
int hand_of(const Model &m, int &w)
{
    float camera[16];
    if (w < 0 || m.settings.hands.empty() || !khdays_g3d_camera(camera))
        return -1;
    const unsigned now = khdays_link_frame();
    Matrix cam;
    std::copy(camera, camera + 16, cam.begin());
    const Matrix here = fx::multiply(fx::place_now().view, fx::inverse_affine(cam));
    int best = -1, best_w = w;
    float best_d2 = 0.0F;
    for (std::size_t v = 0; v < m.settings.weapons.size(); ++v)
        for (const std::uint16_t bone : m.settings.hands) {
            const std::string joint = "kh2_" + std::to_string(bone);
            const float none[3] = {};
            float at[3], frame_of_joint[16], view[16], projection[16], metre = 0.0F;
            unsigned frame = 0;
            // the line's own model as before; another's only if it placed the bone lately
            if (!khdays_models_joint_point(m.settings.weapons[v].model.c_str(), joint.c_str(), 0.0F, none, at,
                                           frame_of_joint, view, projection, &metre, &frame) ||
                (static_cast<int>(v) != w && frame + 2U < now))
                continue;
            float d2 = 0.0F;
            for (std::size_t c = 0; c < 3; ++c)
                d2 += (at[c] - here[12 + c]) * (at[c] - here[12 + c]);
            if (best < 0 || d2 < best_d2) {
                best = bone;
                best_w = static_cast<int>(v);
                best_d2 = d2;
            }
        }
    w = best_w;
    return best;
}

// Whether element `el` is another copy's (`hands`): bound by its record (flag 1) to one of the hands' bones not the
// copy's own `hand`, and its line not `hand`.
bool other_hand(const Model &m, int hand, const kh2::EffectElement &el, bool own_hand)
{
    return hand >= 0 && !own_hand && el.has_record && (el.flags & 1U) != 0 && el.bone != hand &&
           std::find(m.settings.hands.begin(), m.settings.hands.end(), el.bone) != m.settings.hands.end();
}

// The smallest axis of the model being drawn in the world (its view less the camera's), -1 with no camera: under
// `hidden_below`, drawn too small to see (Xemnas's blades: their nodes at 0.01 while hidden, thinned first)
float drawn_size()
{
    float camera[16];
    if (!khdays_g3d_camera(camera))
        return -1.0F;
    Matrix cam;
    std::copy(camera, camera + 16, cam.begin());
    const Matrix world = fx::multiply(fx::place_now().view, fx::inverse_affine(cam));
    float smallest = -1.0F;
    for (std::size_t a = 0; a < 3; ++a) {
        const float n = std::sqrt(world[a * 4] * world[a * 4] + world[a * 4 + 1] * world[a * 4 + 1] +
                                  world[a * 4 + 2] * world[a * 4 + 2]);
        smallest = smallest < 0.0F ? n : std::min(smallest, n);
    }
    return smallest;
}

// The animation the model plays that its settings name, and its frame (a joint animation's or a material one's: the
// miss's text, one widget the game starts again while it shows, Ov002_StepPanelPointer).
bool chosen(const Model &m, const void *render_obj, std::string &animation, float &frame, int &element)
{
    if (render_obj == nullptr)
        return false;
    khdays::model_parts::read_playing(render_obj);
    // by its file and name ("<file>/anm/<animation>": packs sharing a name told apart), else by its name
    const auto line = [&](const std::string &path, const std::string &name) {
        auto it = path.empty() ? m.settings.elements.end() : m.settings.elements.find(path);
        if (it == m.settings.elements.end())
            it = m.settings.elements.find(name);
        if (it == m.settings.elements.end()) {
            // `<animation> none`: named, no element
            const auto &hidden = m.settings.hidden;
            if (hidden.count(path) == 0 && hidden.count(name) == 0)
                return false;
            animation = hidden.count(path) != 0 ? path : name;
            element = -1;
            return true;
        }
        animation = it->first;
        element = it->second;
        return true;
    };
    for (const auto &p : khdays::model_parts::playing)
        if (line(p.path, p.name)) {
            frame = p.frame;
            return true;
        }
    const auto &names = khdays::model_parts::materials_playing;
    const auto &paths = khdays::model_parts::materials_paths;
    const auto &frames = khdays::model_parts::materials_frames;
    for (std::size_t i = 0; i < names.size(); ++i)
        if (line(i < paths.size() ? paths[i] : std::string(), names[i])) {
            frame = i < frames.size() ? frames[i] : -1.0F;
            return true;
        }
    // `*`: none of those named playing (or none at all: a held weapon, a shot), one effect while it is drawn
    if (const auto any = m.settings.elements.find("*"); any != m.settings.elements.end()) {
        animation = any->first;
        element = any->second;
        frame = -1.0F;
        return true;
    }
    return false;
}

} // namespace

extern "C" int khdays_kh2_effects_begin(const void *resource, const void *render_obj)
{
    follow_screen(drawn_screen = screen_now());
    trail_drawing = nullptr;
    shapes_kept.clear();
    if (resource == nullptr)
        return 0;
    const Model *m = model_of(resource);
    if (m == nullptr || (m->setting >= 0 && !khdays_hud_setting(m->setting)))
        return 0;
    // `prop`: the effect of the prop drawn in the model's place, so none where the game's own model is drawn
    if (m->settings.prop) {
        const char *file = nullptr;
        u32 offset = 0, run = 0;
        if (!khdays_origin_of_ram(KHDAYS_REF(resource), &file, &offset, &run) || !khdays::kh2_map::claims(file, offset))
            return 0;
    }
    // `room`: the game's own effect elsewhere (a model its scenes share: the cutscenes' ef_bom)
    if (!khdays::kh2_effects::in_rooms(m->settings.rooms, khdays::kh2_map::drawn_map()))
        return 0;
    if (m->settings.trail >= 0)
        return trail_begin(*m, render_obj != nullptr ? render_obj : resource, resource);
    // `hidden_below`: drawn too small to see, as if not drawn: its effect closes as KH2's (its loop end, its own fade)
    // and a new one starts, from its first step, when the model grows back
    if (m->settings.hidden_below > 0.0F) {
        const float size = drawn_size();
        if (size >= 0.0F && size < m->settings.hidden_below) {
            if (tracing() && khdays_link_frame() % 30U == 0U)
                khdays_log("kh2 effects: %s drawn at %.3f, under its hidden_below: none drawn", m->name.c_str(), size);
            return 1;
        }
    }
    // another model's KH2 effect playing here (`unless`): nothing drawn, its own effect dropped
    if ((!m->settings.unless.empty() || !m->settings.unless_anywhere.empty()) && near_unless(*m)) {
        live.erase(render_obj != nullptr ? render_obj : resource);
        return 1;
    }
    std::string animation;
    float frame = 0.0F;
    int element = -1;
    if (!chosen(*m, render_obj, animation, frame, element)) {
        if (tracing() && khdays_link_frame() % 30u == 0u)
            khdays_log("kh2 effects: %s plays none of its settings' animations: Days's drawn", m->name.c_str());
        return 0;
    }
    // `<animation> none`: neither the game's model nor an effect drawn
    if (element < 0 && m->settings.hidden.count(animation) != 0)
        return 1;
    // the animation's own PAX (`<animation> <element> <pax>`), else the settings'
    fx::Effects *base = m->effects;
    if (const auto own = m->animation_effects.find(animation); own != m->animation_effects.end())
        base = own->second;
    if (base == nullptr)
        return 0;
    if (element < 0 || static_cast<std::size_t>(element) >= base->elements().size()) {
        static std::map<std::string, bool> said;
        if (!said[m->name + animation])
            khdays_log("kh2 effects: %s: %s has no element %d (%zu): Days's drawn; name one of them in its .kh2fx.txt",
                       m->name.c_str(), base->relative().c_str(), element, base->elements().size());
        said[m->name + animation] = true;
        return 0;
    }
    fx::on_list_closing(list_closing);
    const void *object = render_obj != nullptr ? render_obj : resource;
    // `<animation> ends <first>`: the effect playing here closes (its loops' ends played out), nothing more drawn
    if (m->settings.ends.count(animation) != 0) {
        if (const auto it = live.find(object); it != live.end()) {
            end_one(std::move(it->second), "ended by its next animation");
            live.erase(it);
        }
        return 1;
    }
    // `body`: the copies near one character one effect, keyed by that body, drawn once a frame as the list closes
    const void *body = nullptr;
    if (!m->settings.body.empty()) {
        body = body_near(m->settings.body, fx::place_now().view);
        if (body == nullptr)
            return 0;
        object = body;
        if (const auto same = live.find(body);
            same != live.end() && same->second->generation == generation && same->second->animation == animation)
            return 1;
    }
    // a bound effect that found no mod's weapon: the game's own for the rest of that animation
    if (const auto no = refused.find(object); no != refused.end()) {
        if (no->second == animation && live.find(object) == live.end() && refused_frame[object] <= frame + 0.5F) {
            refused_frame[object] = frame;
            return 0;
        }
        refused.erase(no);
        refused_frame.erase(object);
    }
    auto it = live.find(object);
    // the same animation going on, or another (or the same started again: its frame went back): a new effect, the
    // last playing out where it is; a repeating one (its emitter's repeat) runs on through its animation's loops,
    // closed when the model is no longer drawn or plays another
    const auto repeats = [](const Running &r) {
        const auto &emitters = r.effects->blocks()[r.block]->emitters;
        return r.once || (r.element.emitter < emitters.size() && emitters[r.element.emitter].repeat);
    };
    // the animation that comes next continuing the one playing (`continues`): its effect runs on, not started again
    if (it != live.end() && it->second->animation != animation) {
        const auto next = m->settings.continues.find(animation);
        // (or both drawn along the same `node`: a weapon's own effect, through every animation its model plays)
        const auto o = m->settings.options.find(animation);
        const auto e = m->settings.elements.find(animation);
        const bool same_node = !it->second->node.empty() && o != m->settings.options.end() &&
                               o->second.node == it->second->node && e != m->settings.elements.end() &&
                               e->second == it->second->base_element;
        if (same_node ||
            (next != m->settings.continues.end() &&
             std::find(next->second.begin(), next->second.end(), it->second->animation) != next->second.end())) {
            if (tracing())
                khdays_log("kh2 effects: %s's %s continues %s at frame %u", m->name.c_str(), animation.c_str(),
                           it->second->animation.c_str(), khdays_link_frame());
            it->second->animation = animation;
            it->second->frame = frame;
        }
    }
    // (a body's copies each at their own frame: only another animation ends it)
    // `alpha_restart`: the model's alpha raised by the game, started again while drawn (as a frame going back)
    const int alpha = m->settings.alpha_restart ? model_alpha(resource) : -1;
    const bool raised = it != live.end() && alpha >= 0 && it->second->alpha >= 0 && alpha > it->second->alpha;
    // (the same going back to a later frame than its start: a held loop, as Days's guards; its `at` lines passed by
    // then not started again, as a Days model's material keyed to those frames shows only when its frame comes again)
    float looped_to = -1.0F;
    if (it != live.end() &&
        (it->second->animation != animation || ((raised || (frame >= 0.0F && frame + 0.5F < it->second->frame)) &&
                                                !repeats(*it->second) && body == nullptr))) {
        if (it->second->animation == animation && !raised)
            looped_to = frame;
        end_one(std::move(it->second), "ended");
        live.erase(it);
        it = live.end();
    }
    if (it == live.end()) {
        // its lines all `at` a frame: nothing drawn until the earliest's, nor the game's model unless `keep`
        if (const auto o = m->settings.options.find(animation);
            o != m->settings.options.end() && frame >= 0.0F && o->second.from > frame + 1e-3F)
            return o->second.keep || o->second.keep_before ? 0 : 1;
        // with `weapon` lines, the effect of the weapon it goes with: an element bound to a bone (its record's flag 1)
        // the one drawn in the last frames, else one a mod has until one is drawn (it may be drawn after this effect;
        // draw_bound), another the one drawn last this second; none, or `none`: the game's own effect. One of the
        // game's `otherwise` weapons drawn later than those (for an unbound one, `otherwise *` with none drawn): that
        // line's, an element KH2 binds on the hand's blade (blade_camera), another at the model's place
        const unsigned now = khdays_link_frame();
        const kh2::EffectElement &own = base->elements()[static_cast<std::size_t>(element)];
        // (one bound to its object's point never on a weapon: object_point)
        bool bound = own.has_record && (own.flags & 1U) != 0 && !object_point(own.bone) && !m->settings.weapons.empty();
        fx::Effects *effects = base;
        int weapon_index = -1, chosen_element = element;
        bool other_chosen = false;
        if (!m->settings.weapons.empty() || !m->settings.others.empty()) {
            const unsigned since = bound ? (now >= 2U ? now - 2U : 0U) : (now >= 60U ? now - 60U : 0U);
            unsigned weapon_frame = 0, other_frame = 0;
            weapon_index = weapon_drawn(*m, since, &weapon_frame);
            const int other = other_drawn(*m, since, !bound, &other_frame);
            if (other >= 0 && (weapon_index < 0 || other_frame > weapon_frame)) {
                weapon_index = -1;
                other_chosen = true;
                effects = m->other_effects[static_cast<std::size_t>(other)];
                if (m->settings.others[static_cast<std::size_t>(other)].element >= 0)
                    chosen_element = m->settings.others[static_cast<std::size_t>(other)].element;
            } else {
                for (std::size_t w = 0; bound && weapon_index < 0 && w < m->settings.weapons.size(); ++w)
                    if (m->weapon_effects[w] != nullptr && has_mod_model(m->settings.weapons[w].model))
                        weapon_index = static_cast<int>(w);
                if (weapon_index < 0 || m->weapon_effects[static_cast<std::size_t>(weapon_index)] == nullptr)
                    return 0;
                effects = m->weapon_effects[static_cast<std::size_t>(weapon_index)];
                chosen_element = weapon_element(*m, weapon_index, element);
            }
        }
        if (chosen_element < 0 || static_cast<std::size_t>(chosen_element) >= effects->elements().size()) {
            static std::map<std::string, bool> said;
            if (!said[m->name + animation + effects->relative()])
                khdays_log("kh2 effects: %s: %s has no element %d: Days's drawn; name one of its %zu in its .kh2fx.txt",
                           m->name.c_str(), effects->relative().c_str(), chosen_element, effects->elements().size());
            said[m->name + animation + effects->relative()] = true;
            return 0;
        }
        if (other_chosen) {
            const kh2::EffectElement &chosen = effects->elements()[static_cast<std::size_t>(chosen_element)];
            bound = chosen.has_record && (chosen.flags & 1U) != 0;
        }
        // `hands`: the copy's hand (and the weapon model carrying it), its weapon's joints not placed yet: nothing
        // drawn until they are
        const int was = weapon_index;
        const int hand = bound && !m->settings.hands.empty() ? hand_of(*m, weapon_index) : -1;
        if (bound && !m->settings.hands.empty() && hand < 0)
            return 1;
        if (weapon_index != was) {
            const int other_element = weapon_element(*m, weapon_index, element);
            fx::Effects *other_effects = m->weapon_effects[static_cast<std::size_t>(weapon_index)];
            if (other_effects == nullptr || other_element < 0 ||
                static_cast<std::size_t>(other_element) >= other_effects->elements().size())
                return 0;
            effects = other_effects;
            chosen_element = other_element;
        }
        const kh2::EffectElement &el = effects->elements()[static_cast<std::size_t>(chosen_element)];
        std::unique_ptr<Running> r;
        try {
            r = std::make_unique<Running>(*effects, el, ++seeds);
            r->bound = bound;
            r->on_blade = other_chosen && bound;
            // with no weapon chosen: bound to an object point on the model, or unbound with `world` on the world's
            // axes (choose_placement); the animation's later elements waiting
            if (!bound && weapon_index < 0 && !other_chosen)
                choose_placement(*r, el, m->settings.world);
            if (const auto more = m->settings.later.find(animation); more != m->settings.later.end() && body == nullptr)
                r->later = more->second;
            // `hands`: another copy's elements left to it
            r->hand = hand;
            const auto line_options = m->settings.options.find(animation);
            r->silent =
                other_hand(*m, hand, el, line_options != m->settings.options.end() && line_options->second.hand);
            r->later.erase(std::remove_if(r->later.begin(), r->later.end(),
                                          [&](const khdays::kh2_effects::Settings::Later &l) {
                                              const fx::Effects *from = l.pax.empty() ? effects : effects_of(l.pax);
                                              return from != nullptr && l.element >= 0 &&
                                                     static_cast<std::size_t>(l.element) < from->elements().size() &&
                                                     other_hand(*m, hand,
                                                                from->elements()[static_cast<std::size_t>(l.element)],
                                                                l.options.hand);
                                          }),
                           r->later.end());
            r->body = body;
            r->body_node = m->settings.body;
            r->one_per_character = body != nullptr;
            r->weapon =
                weapon_index >= 0 ? m->settings.weapons[static_cast<std::size_t>(weapon_index)].model : std::string();
            kh2::EffectElement given = el;
            r->coloured = m->settings.coloured;
            r->colour = m->settings.colour;
            if (const auto o = m->settings.options.find(animation); o != m->settings.options.end()) {
                if (o->second.coloured) {
                    r->coloured = true;
                    r->colour = o->second.colour;
                }
                r->opacity = o->second.opacity;
                r->root = o->second.root;
                r->own_root = o->second.own;
                r->root_node = o->second.root_node;
                r->node = o->second.node;
                r->until = o->second.until;
                r->spawn_until = o->second.spawn_until;
                khdays::kh2_effects::apply_options(given, o->second);
                if (o->second.hand && hand >= 0)
                    given.bone = static_cast<std::uint16_t>(hand);
                r->along = o->second.along;
                r->turn_rate = o->second.turn_rate * 0.017453292F;
                r->kill = o->second.kill;
                r->once = o->second.once;
                r->fade = o->second.fade;
                bool looped = false;
                if (auto altered = looped_block(*effects, el, o->second, &looped)) {
                    r->fx = kh2::EffectInstance(std::move(altered), el.emitter, ++seeds);
                    r->once = r->once || looped;
                }
                r->fx.set_upright(o->second.upright);
                r->fx.set_kh1(effects->relative().rfind("kh1fx/", 0) == 0); // (KH1's models: kh2_effect.h)
                r->clock.skip = static_cast<unsigned>(o->second.skip);
                r->clock.rate = o->second.rate;
                r->fx.set_depth_pull(o->second.depth_pull);
            }
            r->element = adjusted(given, m, chosen_element, effects->relative());
            if (const auto o = m->settings.options.find(animation); o != m->settings.options.end()) {
                on_model_frame(*r, o->second);
                take_line_size(*r, o->second);
            }
            if (const auto o = m->settings.options.find(animation); o != m->settings.options.end() && o->second.facing)
                face_camera(*r, o->second);
            r->waiting_since = now;
            r->owner = m;
            r->weapon_index = weapon_index;
            r->base_element = element;
        } catch (const std::exception &e) {
            static std::map<std::string, bool> said;
            if (!said[m->name + animation])
                khdays_log("kh2 effects: %s's element %d cannot be played (%s): Days's drawn", m->settings.pax.c_str(),
                           element, e.what());
            said[m->name + animation] = true;
            return 0;
        }
        r->model = m->name;
        r->animation = animation;
        r->follow = m->settings.follow;
        r->scale = m->settings.scale;
        r->game_scale = game_base_scale();
        const auto line = m->settings.options.find(animation);
        if (m->settings.unscaled.count(animation) != 0 ||
            (line != m->settings.options.end() && line->second.unscaled)) {
            r->scale /= r->game_scale;
            r->rest_size = true;
        }
        if (!r->one_per_character && !r->bound && weapon_index < 0 && !other_chosen)
            bind_to_body(*r, m, chosen_element, effects->relative(), fx::place_now().view);
        if (tracing())
            khdays_log("kh2 effects: %s plays %s at frame %u: KH2's element %d of %s%s%s", m->name.c_str(),
                       animation.c_str(), khdays_link_frame(), chosen_element, effects->relative().c_str(),
                       weapon_index >= 0 ? " with " : "", weapon_index >= 0 ? r->weapon.c_str() : "");
        if (looped_to >= 0.0F) {
            r->later.erase(std::remove_if(r->later.begin(), r->later.end(),
                                          [&](const khdays::kh2_effects::Settings::Later &l) {
                                              return l.at >= 0.0F && l.at + 0.5F < looped_to;
                                          }),
                           r->later.end());
            if (line != m->settings.options.end() && line->second.from >= 0.0F && line->second.from + 0.5F < looped_to)
                r->fx.stop_spawning();
        }
        it = live.emplace(object, std::move(r)).first;
    }
    Running &r = *it->second;
    r.generation = generation;
    r.frame = frame;
    // `until`: its loop (or a later element's) closed once the game's animation reaches that frame, its ends played out
    const auto close_due = [&](Running &x) {
        if (x.until >= 0.0F && !x.closed && frame + 1e-3F >= x.until) {
            x.fx.stop();
            x.closed = true;
        }
        if (x.spawn_until >= 0.0F && !x.sealed && frame + 1e-3F >= x.spawn_until) {
            x.fx.stop_spawning();
            x.sealed = true;
        }
    };
    close_due(r);
    for (auto &c : r.children)
        close_due(*c);
    r.alpha = alpha;
    r.place = fx::place_now();
    float camera[16];
    if (khdays_g3d_camera(camera)) {
        Matrix cam;
        std::copy(camera, camera + 16, cam.begin());
        r.world = fx::multiply(r.place.view, fx::inverse_affine(cam));
        r.in_world = true;
        follow_character(r);
        if (tracing() && khdays_link_frame() % 10U == 0U) {
            // how the game drew the model (its flush; its position matrix) and where that puts it, with the eye: a place
            // that moves with the eye alone is read wrong
            float position[16], vector[16], projection[16], flush_base[16];
            khdays_g3d_matrices(position, vector, projection);
            const int flush = khdays_g3d_camera_in_projection() != 0 ? 3 : khdays_g3d_base(flush_base);
            bool identity = true;
            for (int i = 0; i < 16; ++i)
                identity = identity && std::fabs(position[i] - ((i % 5) == 0 ? 1.0F : 0.0F)) < 1e-3F;
            const Matrix eye = fx::inverse_affine(cam);
            // (flush 3: Gfx_ApplyBaseTransform, the camera in the projection)
            khdays_log("kh2 effects: %s's %s at frame %u (its %.1f): flush %d, position %s; placed %.3f %.3f %.3f, eye "
                       "%.3f %.3f %.3f",
                       m->name.c_str(), animation.c_str(), khdays_link_frame(), static_cast<double>(frame), flush,
                       identity ? "identity" : "its own", static_cast<double>(r.world[12]),
                       static_cast<double>(r.world[13]), static_cast<double>(r.world[14]), static_cast<double>(eye[12]),
                       static_cast<double>(eye[13]), static_cast<double>(eye[14]));
        }
        // the way the model moves (`along`): from its last place, once it has moved; before that its own +z. Its first
        // move's way taken at once (the model's +z only a guess: a projectile's is not its flight's), later ones turned
        // toward at the line's rate (not snapping round)
        const unsigned now = khdays_link_frame();
        const std::array<float, 3> here{r.world[12], r.world[13], r.world[14]};
        std::array<float, 3> way{here[0] - r.last_place[0], here[1] - r.last_place[1], here[2] - r.last_place[2]};
        if (!r.placed_once)
            way = {r.world[8], r.world[9], r.world[10]};
        const float length = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        const bool moved = r.placed_once && length > 1e-3F && std::isfinite(length);
        if (moved || (!r.placed_once && length > 1e-4F && std::isfinite(length)))
            r.way_moved = {way[0] / length, way[1] / length, way[2] / length};
        if (!r.placed_once || (moved && !r.moved_once)) {
            r.heading = r.way_moved;
            r.moved_once = r.moved_once || moved;
        } else {
            const double seconds = static_cast<double>(now - r.turned_at) * fx::steps_per_frame() / 30.0;
            r.heading =
                khdays::kh2_effects::turned_toward(r.heading, r.way_moved, static_cast<float>(r.turn_rate * seconds));
        }
        r.turned_at = now;
        r.last_place = here;
        r.placed_once = true;
    }
    // a bound one (or a body's, or one along a `node`) is drawn on its weapon as the list closes: the frame's own place
    if (!r.bound && !r.one_per_character && r.node.empty())
        draw_placed(r, r.place);
    for (const auto &name : m->settings.keep_shapes)
        if (const std::uint32_t list = shape_list(resource, name); list != 0U)
            shapes_kept.push_back(list);
    // `keep`: the game's own model drawn as well
    const auto line = m->settings.options.find(animation);
    return line != m->settings.options.end() && line->second.keep ? 0 : 1;
}

extern "C" int khdays_kh2_effects_shape(const void *list)
{
    follow_screen(drawn_screen = screen_now());
    if (trail_drawing == nullptr) // (0: the game's own, a `keep_shapes` one's)
        return list == nullptr || std::find(shapes_kept.begin(), shapes_kept.end(),
                                            static_cast<std::uint32_t>(KHDAYS_REF(list))) == shapes_kept.end();
    const auto it = trail_models.find(trail_drawing);
    if (it == trail_models.end() || it->second.generation != generation)
        return 1;
    const std::uint32_t at = list != nullptr ? static_cast<std::uint32_t>(KHDAYS_REF(list)) : 0U;
    for (auto &[w, lane] : it->second.lanes)
        if (lane.drawn && (lane.list == 0U || lane.list == at)) {
            ++lane.shapes;
            return 1;
        }
    return 0; // a weapon's whose mod model is not drawn: the game's trail
}

extern "C" void khdays_kh2_effects_model_node(const void *resource, const void *render_obj, unsigned node)
{
    follow_screen(drawn_screen = screen_now());
    if (resource == nullptr || render_obj == nullptr)
        return;
    const auto &names = character_nodes(resource);
    if (node >= names.size())
        return; // not a character's
    float position[16], vector[16], projection[16], base[16], camera[16];
    khdays_g3d_matrices(position, vector, projection);
    const float v[3] = {position[12], position[13], position[14]};
    Matrix to_world{};
    if (khdays_g3d_camera_in_projection() != 0) { // Gfx_ApplyBaseTransform: the position in the world already
        to_world = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    } else if (khdays_g3d_base(base) == 2) { // FlushP: the position from the model's own place, its base into the world
        std::copy(base, base + 16, to_world.begin());
    } else if (khdays_g3d_camera(camera) != 0) { // Flush: the position in the view
        Matrix cam{};
        std::copy(camera, camera + 16, cam.begin());
        to_world = fx::inverse_affine(cam);
    } else {
        return;
    }
    std::array<float, 3> w{};
    for (std::size_t j = 0; j < 3; ++j)
        w[j] = v[0] * to_world[j] + v[1] * to_world[4 + j] + v[2] * to_world[8 + j] + to_world[12 + j];
    CharacterDraw &c = characters[render_obj];
    const unsigned now = khdays_link_frame();
    if (c.resource != resource || c.frame != now) {
        c.resource = resource;
        c.frame = now;
        c.nodes.assign(names.size(), {});
        c.placed.assign(names.size(), false);
    }
    c.nodes[node] = w;
    c.placed[node] = true;
}

extern "C" void khdays_kh2_effects_trace_draw(const void *resource, int depth)
{
    follow_screen(drawn_screen = screen_now());
    if (resource == nullptr)
        return;
    // a game's weapon drawn: where it is, for `weapon game` trails (weapon_blade)
    std::array<float, 3> low{}, high{};
    float camera[16];
    // (at any depth: a weapon may be drawn from inside its holder's draw, a node's callback)
    if (weapon_model(resource, low, high) && khdays_g3d_camera(camera) != 0) {
        if (tracing()) {
            static std::map<std::pair<const void *, int>, bool> said;
            if (!said[{resource, depth}])
                khdays_log("kh2 effects: a weapon's model (%s) drawn at depth %d, kept for `weapon game` trails",
                           model_nodes(resource)[0].c_str(), depth);
            said[{resource, depth}] = true;
        }
        const unsigned now = khdays_link_frame();
        weapons_drawn.erase(std::remove_if(weapons_drawn.begin(), weapons_drawn.end(),
                                           [&](const WeaponDraw &w) { return now - w.frame > 2U; }),
                            weapons_drawn.end());
        Matrix cam{};
        std::copy(camera, camera + 16, cam.begin());
        WeaponDraw w;
        w.world = fx::multiply(fx::place_now().view, fx::inverse_affine(cam));
        w.low = low;
        w.high = high;
        w.frame = now;
        weapons_drawn.push_back(w);
    }
    if (!tracing())
        return;
    const char *file = nullptr;
    u32 offset = 0, run = 0;
    if (!khdays_origin_of_ram(KHDAYS_REF(resource), &file, &offset, &run))
        return;
    char name[160];
    const std::string key =
        khdays_names_model(file, offset, name, sizeof(name)) ? std::string(name) : std::string(file) + "@?";
    static std::map<std::string, bool> said;
    if (said.size() < 4096 && !said[key + "#" + std::to_string(depth)]) {
        said[key + "#" + std::to_string(depth)] = true;
        khdays_log("kh2 effects: model %s drawn at depth %d (frame %u)", key.c_str(), depth, khdays_link_frame());
    }
}
