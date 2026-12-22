// A Days effect model's KH2 effects (kh2_effects.h): its settings file read, and KH2's camera for an effect drawn
// where the model is, facing the camera as the model's billboards do. No game state, so the tests run it
// (port/tests/kh2_effects_test.cpp). docs/KH2_MODELS.md, "KH2 effects".
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "khdays/assets/kh2_effect.h"

namespace khdays::kh2_effects {

namespace kh2 = khdays::assets::kh2;
using Matrix = kh2::EffectMatrix; // row vectors (g3d.h khdays_g3d_matrices)

// KH2's units are centimetres; Days's model units are metres (docs/KH2_MODELS.md: the KH2 models' x 0.01).
inline constexpr float kDaysPerKh2 = 0.01F;

// <model>.kh2fx.txt: `pax <file>` (from the mods' root: a PAX, or a BAR holding one), optional `switch <key>` (a
// hud_settings.h key: drawn while it is on) and `scale <k>`, and lines `<animation> <element> [<pax>]`: while the model
// plays that animation (its joints', or by name a material animation's: a texture pattern, a colour or a texture move,
// names.cpp read_material_animations), KH2's element of that number (of that PAX, else the settings') is drawn in its
// place; an animation named by its file too, `<file>/anm/<animation>`, is that pack's alone (packs sharing a name), and
// wins over its bare name. Lines `weapon <model> [<pax> [<element>]]` name the game's weapon models
// (<file>/mdl/<model>) the effect goes with, each with its own PAX and element (else the settings' own and the
// animation's), or `none`: the game's effect with that weapon. An element KH2 binds to a bone (its record's flag 1) is
// drawn on that bone of the mod's model drawn for the weapon; another goes with the weapon drawn last. A weapon's swing
// trail instead says `trail <element>` and one or more `weapon` lines: while a mod's model is drawn for one of them,
// KH2's trail element runs on its bones while the game's trail shows (`loop [<from> <to>]` after its element: one
// that ends on its own repeated till then, as loop_emitter). A trail model holding several weapons' trails
// names each weapon's shape last (`weapon <model> <pax> <element> <shape>`): each runs while its shape shows, after it
// `colour <rrggbb>` (that trail's colour), `points <a> <b>` (its two points along their bones: its record's BonePos
// ratios, W_EX010's -0.65 -3.7 of bone 2, in place of the record's) and `bones <a> <b>` (the KH2 bones they lie on, in
// place of the record's BonePos bones: Axel's right chakram's trail on 235, his record's on the left's 148). Lines
// `otherwise <pattern> [<pax> [<element>]]` name the game's other weapons (`*` any characters, `?` one): with none of
// the `weapon` ones drawn lately but one of these, the element is drawn: one KH2 binds to a bone on the blade the hand
// holding that weapon would hold a KH2 keyblade's by, another at the model's place facing the camera. `otherwise *`
// alone: an unbound element with none of the `weapon` ones drawn, whatever is. `<animation> <element> [<pax>] after
// <steps>` adds an element (of that PAX, else the first's) started that many of KH2's steps after the animation's
// first, at the same place (0: with it); `at <frame>` instead when the game's animation reaches that frame (an
// animation of `at` lines alone starts its earliest as its first, nothing drawn before its frame). An
// animation's line may also say `size <k>` (the element's scale k in place of its record's; under 0 mirrored), `turn
// <x> <y> <z>` (KH2's radians) and `place <x> <y> <z>` (KH2's centimetres, y down) in place of its record's, and `times
// <n>` (n of it at one place, each its own seed: denser), `along` (on the world's axes turned the way the model moves,
// KH2's +z ahead), `kill` (removed at once when its animation ends, not played out), `once` (started once, running on
// through its animation's loops as a repeating one does), `loop [<from> <to>]` (loop_emitter: its emitter made to
// repeat, its layers looping; implies `once`), `unscaled` (that element at KH2's size: the scale the game draws the
// model at taken out, as the animation's `unscaled` line does for all; on a weapon's bone, the weapon model's root
// joint's size, not the bone's) and `facing` (facing the camera at the model's place, `world` or not, sized by its
// record or `size`; the line's `turn`, `place` and `root` taken, its record's not),
// `skip <steps>` (started that many of KH2's steps in: its first frame shows step n), `own` (`root` only on a character
// standing at the model's place), `keep` (the game's own model drawn as well, not left out), `bone <n>` (bound to KH2's
// bone n in place of its record's: one element on each lance; a trail element, flag 0x10000, runs as a trail there
// while its animation's effect plays, then plays out), `fade <frames>` (at its end its alpha taken to 0 over that many
// of the game's frames, running on as it was, then removed: not played out).
// `* <element> [<options>]`: while the model plays none of the animations named (or none at all: a held weapon, a
// shot), one effect running as long as it is drawn, its frame unknown (no `at`, `until` or `spawn_until`).
// `<animation> continues <first>...`: when the model goes from any of them to it, the effect started runs on (its
// repeating emitters too), closing when that animation ends.
// `<animation> ends <first>`: when the model goes from <first> to it, <first>'s effect closes (its repeating emitters'
// ends played out) and nothing more is drawn, neither KH2's nor the game's model.
// `<animation> none`: while the model plays it nothing is drawn, neither KH2's nor the game's model (a Days effect
// another's KH2 effect already shows); a file of such lines alone needs no `pax`.
// `alpha_restart`: the effect starts again when the game raises the model's alpha while it is still drawn
// (NNS_G3dMdlSetMdlAlphaAll: the wind, started again at full strength by the next air slide while it fades).
// `hidden_below <k>`: the model drawn with its smallest axis under k of the world's units counts as not drawn (its
// effect ends, a new one starts when it grows back): Xemnas's blades, drawn at 0.01 while hidden (xe_h_L, xe_h_R), thinned first.
// `follow`: once the game's model is gone, its effects play out moving with the character that stood at the model's
// place (within half a unit across), not left where the model was.
// `world`: unbound elements drawn on KH2's world axes at the model's place (as KH2 starts them), not facing the
// camera. `lift <element> <cm> [<pax>]` raises an element drawn on the world's or the model's axes by KH2's
// centimetres; `scale <element> <k> [<pax>]` sizes one drawn so (its record's scale times k, its place kept). Without
// a PAX, that element of any of them; a line naming its PAX wins. `unscaled <animation>`: that animation's effect
// drawn at KH2's size at the model's place, the scale the game draws the model at (G3D's base scale) taken out.
// `unless <model>`: nothing drawn while a KH2 effect of that model (<file>/mdl/<model>) plays within 2 of the game's
// units (the same character); `unless <model> anywhere`: wherever it plays (Days's screen rain while KH2's falls; no
// `pax` needed). `body <node>`: the model's copies near one character (its mod's model drawn) one
// effect, bound as KH2 binds its record (flag 4: by its place alone, on KH2's world axes) to the joint of that model
// carrying the game's node <node>, running while any copy is drawn; no such character near, the game's own; no
// `after` lines. `body <element> <node> [<pax>]`: that element alone bound so to the character near the model (within
// 4 units), at KH2's size; none near, placed as it would be until one is (looked for again as it is drawn).
// `hands <bone> <bone>`: the model drawn once a weapon, each copy that of the nearest KH2 bone on a `weapon` model; an
// element its record binds to one of those bones plays on that copy alone, a line's `hand` on the copy's own bone.
// `#` at a line's start or after a space starts a comment. Problems go into `problems`, each saying how to write it.
// `weapon game`: the trail on the game's own weapon (one with no mod model drawn for the other `weapon` lines, or
// none): its points the game's weapon model's blade, from where it is held to the far end of its box
// (kh2_effects.cpp weapon_blade).
inline constexpr const char *kGameWeapon = "game";
struct Weapon final {
    std::string model;
    std::string pax;   // empty: the settings' own; "none": no KH2 effect with this weapon
    int element = -1;  // -1: the animation's (or the `trail`'s)
    std::string shape; // a trail's: the trail model's shape that shows this weapon's trail, empty any
    // a trail's, after its other words: `colour <rrggbb>` its own colour (the file's otherwise) and `points <a> <b>`
    // its two points along their bones in place of its record's ratios (BonePos, as KH2 writes them)
    bool coloured = false;
    std::array<float, 3> colour{};
    bool pointed = false;
    std::array<float, 2> points{};
    bool boned = false; // `bones <a> <b>`: its two points' KH2 bones in place of its record's (BonePos)
    std::array<std::uint16_t, 2> bones{};
};
// What an animation's line puts in place of its element's record: `size <k>` (or `size <x> <y> <z>`, each axis its
// own: z an element's length) its scale, `turn <x> <y> <z>` its turn (KH2's radians), `place <x> <y> <z>` its place
// (KH2's centimetres, y down); and `along` (on the world's axes, turned the way its model moves) and `kill`
// (removed at once when its animation ends, not played out).
inline constexpr float kAlongTurnRate = 360.0F; // `along`'s degrees a second unless its line says (the maintainer's)
struct ElementOptions final {
    float size = 0.0F;            // not 0: the scale on each axis (under 0: mirrored)
    std::array<float, 3> sizes{}; // `size <x> <y> <z>` (none 0, under 0 mirrored on it; size 0): the scale per axis
    bool turned = false, placed = false;
    std::array<float, 3> turn{}, place{};
    bool along = false, kill = false;
    bool once = false; // `once`: not started again when its animation loops
    bool loop = false; // `loop [<from> <to>]` (loop_emitter): KH2's steps, -1 unsaid
    float loop_from = -1.0F, loop_to = -1.0F;
    float turn_rate = kAlongTurnRate; // `along <degrees a second>`: how fast it turns to the way its model moves
    bool unscaled = false;            // `unscaled`: at KH2's size, the scale the game draws its model at taken out
    bool facing = false;              // `facing`: facing the camera (as the hits), at its record's or `size`'s size
    bool coloured = false;            // `colour <rrggbb>`: grey, then times the colour / 128 (effect_colour)
    std::array<float, 3> colour{};
    float opacity = 1.0F; // `opacity <k>`: its alpha times k (an additive effect's light, a blended one's cover)
    // `root [<suffix>]`: at the nearest character's node whose name ends so (unsaid `_R`, its root; `_tg`), not at
    // the model's place; on KH2's world axes there (kh2_effects.cpp character_root)
    bool root = false;
    std::string root_node = "_R";
    // `own`: `root`'s character only one standing at the model's place (within half a unit across, the game's), else
    // the model's place (a character hidden then: not the nearest other)
    bool own = false;
    bool upright = false; // `upright`: its camera-facing models drawn upright (EffectInstance::set_upright)
    int skip = 0;         // `skip <steps>`: started that many of KH2's steps in, the first drawn the next
    // `frame`: on the game model's own frame as the game draws it (object_frame: its heading and its roll about z,
    // Scene_DrawNode's angleY and angleX), as an element bound to its object
    bool frame = false;
    // `keep before`: the game's own model (or its prop) drawn until the effect starts (its `at`), gone from then on
    bool keep_before = false;
    float rate = 1.0F;       // `rate <k>`: its steps k times as fast (KH2's 30 a second x k)
    float depth_pull = 1.0F; // `depth <k>`: its layers' pull toward the camera times k (set_depth_pull)
    bool keep = false; // `keep`: the game's own model drawn as well, not left out (ef_miss's text under KH2's miss)
    // `node <name>`: along that node of a `weapon_model` line (motions.txt) as the port places it on the KH2 weapon, the
    // game's own scale of the node left out (models.h khdays_models_weapon_model_node); its record's binding not
    std::string node;
    // `until <frame>`: its loop closed (its ends played out) once the game's animation reaches that frame
    float until = -1.0F;
    // `spawn_until <frame>`: nothing more born from that frame of the game's animation (or once its model is gone),
    // what lives played out (EffectInstance::stop_spawning)
    float spawn_until = -1.0F;
    // `hide <layer>` (repeatable): that layer of its emitter (in its order, from 0) never born (hide_layers)
    std::vector<int> hidden;
    // the first element's frame when an animation's lines are all `at` (its earliest): nothing drawn until then
    float from = -1.0F;
    // `hand`: bound to the bone of the settings' `hands` its model's copy is drawn at, in place of its record's
    bool hand = false;
    // `bone <n>`: bound to KH2's bone n in place of its record's (a trail's points too where they lay on it): one
    // element on each of a weapon model's lances
    int bone = -1;
    // `fade <frames>`: at its end not played out: running on as it was, its alpha taken to 0 over that many of the
    // game's frames, then removed with its children (Xemnas's reflect: KH2's loop end left out, the maintainer's)
    int fade = 0;
};
inline void apply_options(kh2::EffectElement &e, const ElementOptions &o)
{
    if (o.size != 0.0F)
        e.scale = {o.size, o.size, o.size};
    else if (o.sizes[0] != 0.0F)
        e.scale = o.sizes;
    if (o.turned)
        e.rotate = o.turn;
    if (o.placed)
        e.translate = o.place;
    if (o.bone >= 0) {
        for (auto &b : e.point_bone)
            if (b == e.bone)
                b = static_cast<std::uint16_t>(o.bone);
        e.bone = static_cast<std::uint16_t>(o.bone);
    }
}

struct Settings final {
    std::string pax, setting;
    float scale = 1.0F;
    std::map<std::string, int> elements;           // animation -> element
    std::map<std::string, std::string> paxes;      // animation -> its own PAX (`<animation> <element> <pax>`)
    std::map<std::string, ElementOptions> options; // animation -> its element's (`size`, `turn`, `place`)
    // `<animation> continues <animation>...`: the effect of any of those runs on
    std::map<std::string, std::vector<std::string>> continues;
    std::map<std::string, std::string> ends;       // `<animation> ends <animation>`: the first's effect closes
    std::set<std::string> hidden; // `<animation> none`: that animation's model left out, no effect drawn (needs no pax)
    int trail = -1;               // `trail`: the element of the swing trail, -1 none
    float trail_opacity = 1.0F;   // `trail <element> opacity <k>`: its alpha times k
    // `trail <element> loop [<from> <to>]`: its emitter made to repeat (loop_emitter) while its shape shows, then
    // played out (Axel's record 2, KH2's one 8-step swing; the maintainer's)
    bool trail_loop = false;
    float trail_loop_from = -1.0F, trail_loop_to = -1.0F;
    // `with <element> [<pax>]`: elements played on the trail's weapon while its trail shows, closed with it (KH2's
    // loop end); bound by their records to the weapon's points (0x4003-0x4008: its top, `top`, or the game's blade)
    struct With final {
        int element = -1;
        std::string pax; // empty: the settings' own
        bool coloured = false; // `colour <rrggbb>`: its own, in place of the file's
        std::array<float, 3> colour{};
    };
    std::vector<With> with;
    // `top <joint> <cm>`: a KH2 keyblade's top (KH2's collision type 15, YS::OBJ::get_top_matrix): the joint whose
    // frame is its points 0x4005/6 and how far along that joint's x its tip lies (0x4003/4; half 0x4007/8)
    std::string top_joint;
    float top_length = 0.0F;
    std::vector<Weapon> weapons;                   // `weapon`: the weapon models it goes with, in order
    std::vector<Weapon> others;                    // `otherwise`: its model a pattern, no shape
    struct Later final {
        int element = -1;
        int after = 0;    // KH2's steps (30 a second) after the animation's first element starts
        std::string pax;  // its own PAX, empty the first element's
        float at = -1.0F; // 0 or over: started at that frame of the game's animation instead (`at`)
        ElementOptions options;
    };
    // `<animation> <element> [<pax>] after <steps>` or `at <frame>`, and a line's `times` past the first: more elements
    std::map<std::string, std::vector<Later>> later;
    bool world = false; // `world`: unbound elements on KH2's world axes at the model's place, not facing the camera
    bool alpha_restart = false; // `alpha_restart`: started again when the game raises the model's alpha
    bool follow = false;        // `follow`: played out on the character at the model's place once the model is gone
    // `keep_shapes <name>...`: those shapes of the game's model still drawn while its effect is
    std::vector<std::string> keep_shapes;
    bool prop = false;              // `prop`: only while the model is drawn as a room's prop (its .kh2map.txt)
    std::vector<std::string> rooms; // `room <map>...`: only while the room is drawn as one of those (in_rooms)
    // `hidden_below <k>`: the model drawn with its smallest axis under k of the world's units counts as not drawn
    float hidden_below = 0.0F;
    bool coloured = false; // `colour <rrggbb>`: every effect of the file (its trail too) grey, times the colour / 128
    std::array<float, 3> colour{};
    // `lift <element> <cm> [<pax>]`: that element raised by KH2's centimetres (KH2's up); `scale <element> <k> [<pax>]`
    // its record's scale times k. By element and PAX, "" any (element_setting)
    std::map<std::pair<int, std::string>, float> lift, sizes;
    std::vector<std::string> unless; // `unless <model>`: nothing drawn while a KH2 effect of that model plays near it
    std::vector<std::string> unless_anywhere; // `unless <model> anywhere`: ... while one plays anywhere
    std::string body;               // `body <node>`: one effect per character, on its KH2 joint carrying that game node
    std::set<std::string> unscaled; // `unscaled <animation>`: its effect at KH2's size, the game's scale taken out
    // `body <element> <node> [<pax>]`: that element on the character's joint carrying the node (element_setting)
    std::map<std::pair<int, std::string>, std::string> bodies;
    // `hands <bone> <bone>`: the model drawn once at each of the `weapon` models' KH2 bones (a copy per chakram), each
    // copy the nearest's; an element its record binds to one of them plays on that copy alone (kh2_effects.cpp hand_of)
    std::vector<std::uint16_t> hands;
};

// A `lift`, `scale` or `body <element>` line's value for an element of the PAX `pax`: the line naming that PAX, else
// the one naming none; null neither.
template <typename T>
const T *element_setting(const std::map<std::pair<int, std::string>, T> &lines, int element, const std::string &pax)
{
    auto it = lines.find({element, pax});
    if (it == lines.end())
        it = lines.find({element, std::string()});
    return it != lines.end() ? &it->second : nullptr;
}

// `colour <rrggbb>`: KH2's ryj::EFFECT::set_color (PS3 0x2b2588) takes each byte / 128, so 0x80 is 1 and 0xff
// nearly 2. False: not six hexadecimal digits.
inline bool effect_colour(const std::string &hex, std::array<float, 3> &out)
{
    if (hex.size() != 6 || hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
        return false;
    const unsigned long v = std::strtoul(hex.c_str(), nullptr, 16);
    for (int c = 0; c < 3; ++c)
        out[static_cast<std::size_t>(c)] = static_cast<float>((v >> (16 - 8 * c)) & 0xffu) / 128.0F;
    return true;
}

// KH2's grey (dpd_set_monochrome_rsd_data, PS3 0x2ac1d0; PAX::MANAGER::set_obj_color): 0.30 r + 0.59 g + 0.11 b.
inline float effect_grey(float r, float g, float b)
{
    return 0.30F * r + 0.59F * g + 0.11F * b;
}

// A coloured effect's vertex colour: grey, then times the colour (its pictures greyed apart, grey_texels); the
// renderer multiplies it with the picture and clips, as the GS does.
inline void colour_vertex(float &r, float &g, float &b, const std::array<float, 3> &colour)
{
    const float grey = effect_grey(r, g, b);
    r = grey * colour[0];
    g = grey * colour[1];
    b = grey * colour[2];
}

// RGBA texels made grey in place (KH2's weights), their alpha kept.
inline void grey_texels(std::vector<std::uint8_t> &rgba)
{
    for (std::size_t i = 0; i + 3 < rgba.size(); i += 4) {
        const float grey = effect_grey(rgba[i], rgba[i + 1], rgba[i + 2]);
        const auto v = static_cast<std::uint8_t>(std::min(255.0F, grey + 0.5F));
        rgba[i] = rgba[i + 1] = rgba[i + 2] = v;
    }
}

// A settings line's first word that is not an animation's.
inline bool keyword(const std::string &w)
{
    static const std::set<std::string> words{
        "pax",           "switch", "trail", "scale",        "weapon", "otherwise",   "lift",
        "body",          "unless", "world", "unscaled",     "colour", "with",        "top",
        "alpha_restart", "follow", "hands", "hidden_below", "prop",   "keep_shapes", "room"};
    return words.count(w) != 0;
}

// `room` lines: whether the map `drawn` ("" none) is one of `rooms`, a name ending in * by what comes before it.
// Every room, drawn as a map or not, with no such line.
inline bool in_rooms(const std::vector<std::string> &rooms, const std::string &drawn)
{
    return rooms.empty() || (!drawn.empty() && std::any_of(rooms.begin(), rooms.end(), [&](const std::string &room) {
               return room.back() == '*' ? drawn.compare(0, room.size() - 1, room, 0, room.size() - 1) == 0
                                         : drawn == room;
           }));
}

// `w` as a whole number from 0, else -1.
inline long whole_number(const std::string &w)
{
    char *end = nullptr;
    const long n = std::strtol(w.c_str(), &end, 10);
    return end != w.c_str() && *end == '\0' && n >= 0 ? n : -1;
}

// `<animation> <element> [<pax>]` and its options (`after <steps>`, `at <frame>`, `size <k>`, `turn <x> <y> <z>`,
// `place <x> <y> <z>`, `times <n>`): the animation's element, or with `after` or `at` a later one, `times` over 1 more
// of it at the same place.
inline void animation_line(Settings &s, const std::vector<std::string> &word, const std::string &at,
                           std::vector<std::string> &problems);

inline Settings read_settings(const std::string &text, std::vector<std::string> &problems)
{
    Settings s;
    std::istringstream in(text);
    std::string line;
    int number = 0;
    while (std::getline(in, line)) {
        ++number;
        // a comment: `#` at the line's start or after a space (a model's name has its file's `#<entry>`)
        for (std::size_t hash = line.find('#'); hash != std::string::npos; hash = line.find('#', hash + 1))
            if (hash == 0 || line[hash - 1] == ' ' || line[hash - 1] == '\t') {
                line.erase(hash);
                break;
            }
        std::istringstream words(line);
        std::vector<std::string> word;
        for (std::string w; words >> w;)
            word.push_back(w);
        if (word.empty())
            continue;
        const std::string &a = word[0], b = word.size() > 1 ? word[1] : std::string();
        const std::string at = "line " + std::to_string(number) + ": ";
        if (word.size() == 1 && a == "world") {
            s.world = true;
        } else if (word.size() == 1 && a == "alpha_restart") {
            s.alpha_restart = true;
        } else if (word.size() == 1 && a == "follow") {
            s.follow = true;
        } else if (word.size() == 1 && a == "prop") {
            s.prop = true;
        } else if (a == "room") {
            if (word.size() < 2)
                problems.push_back(at + "write `room <map>...`: the maps (kh1map/nm00_01.bin, or kh1map/nm*) the room "
                                        "is drawn as while the effect plays");
            s.rooms.insert(s.rooms.end(), word.begin() + 1, word.end());
        } else if (a == "keep_shapes") {
            if (word.size() < 2)
                problems.push_back(at + "write `keep_shapes <name>...`: the game's model's shapes to draw still");
            s.keep_shapes.insert(s.keep_shapes.end(), word.begin() + 1, word.end());
        } else if (a == "hidden_below") {
            char *end = nullptr;
            const float k = word.size() == 2 ? std::strtof(b.c_str(), &end) : 0.0F;
            if (word.size() != 2 || end == b.c_str() || *end != '\0' || !(k > 0.0F) || !std::isfinite(k))
                problems.push_back(at + "write `hidden_below <k>`, k over 0 (the world's units: the model drawn with "
                                        "its smallest axis under it counts as not drawn)");
            else
                s.hidden_below = k;
        } else if (a == "colour") {
            if (word.size() != 2 || !effect_colour(b, s.colour))
                problems.push_back(at + "write `colour <rrggbb>`, six hexadecimal digits (KH2's: 80 a channel unchanged)");
            else
                s.coloured = true;
        } else if (a == "trail" && word.size() > 2) {
            // trail <element> [opacity <k>] [loop [<from> <to>]]
            const auto real = [&](std::size_t i, float &out) {
                char *end = nullptr;
                out = i < word.size() ? std::strtof(word[i].c_str(), &end) : 0.0F;
                return end != nullptr && end != word[i].c_str() && *end == '\0' && std::isfinite(out);
            };
            bool ok = whole_number(b) >= 0;
            float opacity = 1.0F, from = -1.0F, to = -1.0F;
            bool loop = false;
            for (std::size_t i = 2; ok && i < word.size();) {
                float k = 0.0F;
                if (word[i] == "opacity" && real(i + 1, k) && k >= 0.0F && k <= 1.0F) {
                    opacity = k;
                    i += 2;
                } else if (word[i] == "loop" && !loop) {
                    loop = true;
                    ++i;
                    if (real(i, k)) { // its range: two numbers, KH2's steps
                        from = k;
                        ok = real(i + 1, to) && from >= 0.0F && to > from;
                        i += 2;
                    }
                } else {
                    ok = false;
                }
            }
            if (ok) {
                s.trail = static_cast<int>(whole_number(b));
                s.trail_opacity = opacity;
                s.trail_loop = loop;
                s.trail_loop_from = from;
                s.trail_loop_to = to;
            } else
                problems.push_back(at + "write `trail <element> [opacity <k>] [loop [<from> <to>]]`, the element a "
                                        "number from 0, k from 0 to 1 (times its alpha), the loop's range KH2's steps");
        } else if (a == "with") {
            // with <element> [<pax>] [colour <rrggbb>]
            Settings::With w;
            std::size_t n = word.size();
            bool ok = n >= 2 && whole_number(b) >= 0;
            if (ok && n >= 4 && word[n - 2] == "colour") {
                ok = effect_colour(word[n - 1], w.colour);
                w.coloured = true;
                n -= 2;
            }
            ok = ok && (n == 2 || n == 3);
            if (ok) {
                w.element = static_cast<int>(whole_number(b));
                w.pax = n == 3 ? word[2] : std::string();
                s.with.push_back(w);
            } else
                problems.push_back(at + "write `with <element> [<pax>] [colour <rrggbb>]`, the element a number from 0 "
                                        "(the PAX's), the colour six hexadecimal digits");
        } else if (a == "hands") {
            // hands <bone> <bone> ...
            bool ok = word.size() >= 3;
            std::vector<std::uint16_t> bones;
            for (std::size_t i = 1; ok && i < word.size(); ++i) {
                const long bone = whole_number(word[i]);
                ok = bone >= 0 && bone < 65536;
                bones.push_back(static_cast<std::uint16_t>(bone));
            }
            if (ok)
                s.hands = bones;
            else
                problems.push_back(at + "write `hands <bone> <bone>`, two or more KH2 bones of the `weapon` model "
                                        "(numbers from 0), one each copy of the model is drawn at");
        } else if (a == "top") {
            char *end = nullptr;
            const float cm = word.size() == 3 ? std::strtof(word[2].c_str(), &end) : 0.0F;
            if (word.size() == 3 && end != word[2].c_str() && *end == '\0' && std::isfinite(cm)) {
                s.top_joint = b;
                s.top_length = cm;
            } else
                problems.push_back(at + "write `top <joint> <cm>`, the keyblade's top joint and its tip along its x "
                                        "(KH2's centimetres)");
        } else if ((word.size() == 3 || word.size() == 4) && a == "lift") {
            char *end = nullptr, *end2 = nullptr;
            const long element = std::strtol(b.c_str(), &end, 10);
            const float cm = std::strtof(word[2].c_str(), &end2);
            if (end != b.c_str() && *end == '\0' && element >= 0 && end2 != word[2].c_str() && *end2 == '\0' &&
                std::isfinite(cm))
                s.lift[{static_cast<int>(element), word.size() == 4 ? word[3] : std::string()}] = cm;
            else
                problems.push_back(at + "write `lift <element> <cm> [<pax>]`, the element a number from 0 and the "
                                        "height in KH2's centimetres (up; below 0 down)");
        } else if ((word.size() == 3 || word.size() == 4) && a == "scale") {
            char *end = nullptr, *end2 = nullptr;
            const long element = std::strtol(b.c_str(), &end, 10);
            const float k = std::strtof(word[2].c_str(), &end2);
            if (end != b.c_str() && *end == '\0' && element >= 0 && end2 != word[2].c_str() && *end2 == '\0' &&
                std::isfinite(k) && k > 0.0F)
                s.sizes[{static_cast<int>(element), word.size() == 4 ? word[3] : std::string()}] = k;
            else
                problems.push_back(at + "write `scale <element> <k> [<pax>]`, the element a number from 0 and k a "
                                        "number over 0 (1 its own size)");
        } else if (word.size() == 2 && a == "unless") {
            s.unless.push_back(b);
        } else if (word.size() == 3 && a == "unless" && word[2] == "anywhere") {
            s.unless_anywhere.push_back(b);
        } else if (word.size() == 2 && a == "body") {
            s.body = b;
        } else if ((word.size() == 3 || word.size() == 4) && a == "body") {
            char *end = nullptr;
            const long element = std::strtol(b.c_str(), &end, 10);
            if (end != b.c_str() && *end == '\0' && element >= 0)
                s.bodies[{static_cast<int>(element), word.size() == 4 ? word[3] : std::string()}] = word[2];
            else
                problems.push_back(at + "write `body <element> <node> [<pax>]`, the element a number from 0 and the "
                                        "game's node (Bip01_Pelvis)");
        } else if (word.size() == 2 && a == "unscaled") {
            s.unscaled.insert(b);
        } else if (word.size() >= 3 && b == "continues" && !keyword(a)) {
            s.continues[a].assign(word.begin() + 2, word.end());
        } else if (word.size() == 3 && b == "ends" && !keyword(a)) {
            s.ends[a] = word[2];
        } else if (word.size() == 2 && b == "none" && !keyword(a)) {
            s.hidden.insert(a);
        } else if (word.size() >= 3 && !keyword(a) && whole_number(b) >= 0) {
            animation_line(s, word, at, problems);
        } else if (a == "otherwise" && word.size() >= 2 && word.size() <= 4) {
            Weapon w;
            w.model = b;
            w.pax = word.size() > 2 ? word[2] : std::string();
            if (word.size() > 3) {
                char *end = nullptr;
                const long element = std::strtol(word[3].c_str(), &end, 10);
                if (end != word[3].c_str() && *end == '\0' && element >= 0)
                    w.element = static_cast<int>(element);
                else
                    problems.push_back(at + "write `otherwise <pattern> [<pax> [<element>]]`, the element a number "
                                            "from 0");
            }
            if (w.pax == "none")
                problems.push_back(at + "an `otherwise` line with `none` does nothing: leave the line out");
            else
                s.others.push_back(w);
        } else if (a == "weapon" && word.size() >= 2) {
            Weapon w;
            w.model = b;
            std::size_t n = 2; // its own words, up to its shape; then its trail's options
            while (n < word.size() && n < 5 && word[n] != "colour" && word[n] != "points" && word[n] != "bones")
                ++n;
            w.pax = n > 2 ? word[2] : std::string();
            if (n > 3) {
                char *end = nullptr;
                const long element = std::strtol(word[3].c_str(), &end, 10);
                if (end != word[3].c_str() && *end == '\0' && element >= 0 && w.pax != "none")
                    w.element = static_cast<int>(element);
                else
                    problems.push_back(at + "write `weapon <model> [<pax> [<element> [<shape>]]]`, the element a "
                                            "number from 0");
            }
            if (n > 4)
                w.shape = word[4];
            const auto ratio = [](const std::string &v, float &out) {
                char *end = nullptr;
                out = std::strtof(v.c_str(), &end);
                return end != v.c_str() && *end == '\0' && std::isfinite(out);
            };
            const auto bone = [](const std::string &v, std::uint16_t &out) {
                char *end = nullptr;
                const long number = std::strtol(v.c_str(), &end, 10);
                out = static_cast<std::uint16_t>(number);
                return end != v.c_str() && *end == '\0' && number >= 0 && number < 65536;
            };
            for (std::size_t i = n; i < word.size();) {
                if (word[i] == "colour" && i + 1 < word.size() && effect_colour(word[i + 1], w.colour)) {
                    w.coloured = true;
                    i += 2;
                } else if (word[i] == "points" && i + 2 < word.size() && ratio(word[i + 1], w.points[0]) &&
                           ratio(word[i + 2], w.points[1])) {
                    w.pointed = true;
                    i += 3;
                } else if (word[i] == "bones" && i + 2 < word.size() && bone(word[i + 1], w.bones[0]) &&
                           bone(word[i + 2], w.bones[1])) {
                    w.boned = true;
                    i += 3;
                } else {
                    problems.push_back(at + "after a `weapon` line's shape write `colour <rrggbb>` (six hexadecimal "
                                            "digits), `points <a> <b>` (its trail's two points along their bones, "
                                            "as its record's ratios) or `bones <a> <b>` (the KH2 bones they lie on)");
                    break;
                }
            }
            s.weapons.push_back(w);
        } else if (word.size() == 3 && a != "pax" && a != "switch" && a != "trail" && a != "scale" && a != "weapon" &&
                   a != "otherwise") {
            char *end = nullptr;
            const long element = std::strtol(b.c_str(), &end, 10);
            if (end != b.c_str() && *end == '\0' && element >= 0) {
                s.elements[a] = static_cast<int>(element);
                s.paxes[a] = word[2];
            } else {
                problems.push_back(at + "write `<animation> <element> <pax>`, the element a number from 0 (the PAX's)");
            }
        } else if (word.size() != 2) {
            problems.push_back(at + "write `pax <file>`, `switch <setting>`, `scale <k>`, `trail <element>`, `world`, "
                                    "`weapon <model> [<pax> [<element> [<shape>]]]`, `<animation> <element> [<pax>]` "
                                    "or `<animation> <element> [<pax>] after <steps>`");
        } else if (a == "pax") {
            s.pax = b;
        } else if (a == "switch") {
            s.setting = b;
        } else if (a == "trail") {
            char *end = nullptr;
            const long element = std::strtol(b.c_str(), &end, 10);
            if (end != b.c_str() && *end == '\0' && element >= 0)
                s.trail = static_cast<int>(element);
            else
                problems.push_back(at + "write `trail <element>`, the element a number from 0 (the PAX's)");
        } else if (a == "scale") {
            char *end = nullptr;
            const float k = std::strtof(b.c_str(), &end);
            if (end != b.c_str() && *end == '\0' && k > 0.0F && std::isfinite(k))
                s.scale = k;
            else
                problems.push_back(at + "write `scale <k>`, k over 0 (times KH2's size in Days's units)");
        } else {
            char *end = nullptr;
            const long element = std::strtol(b.c_str(), &end, 10);
            if (end != b.c_str() && *end == '\0' && element >= 0)
                s.elements[a] = static_cast<int>(element);
            else
                problems.push_back(at + "write `<animation> <element>`, the element a number from 0 (the PAX's)");
        }
    }
    if (s.pax.empty() && ((s.hidden.empty() && s.unless_anywhere.empty()) || !s.elements.empty() || s.trail >= 0))
        problems.push_back("no `pax <file>` line: name the KH2 file the effects are in (kh2fx/<file>)");
    if (s.trail >= 0 && s.weapons.empty())
        problems.push_back("a `trail` with no `weapon <model>` line: name the game's weapon model whose mod model "
                           "the trail follows (<file>/mdl/<model>)");
    if (s.hands.empty()) {
        bool hand = false;
        for (const auto &[animation, o] : s.options)
            hand = hand || o.hand;
        for (const auto &[animation, more] : s.later)
            for (const auto &l : more)
                hand = hand || l.options.hand;
        if (hand)
            problems.push_back(
                "a line's `hand` with no `hands <bone> <bone>` line: name the `weapon` model's KH2 bones "
                "the model's copies are drawn at");
    }
    if (!s.hands.empty() && s.weapons.empty())
        problems.push_back("a `hands` line with no `weapon <model>` line: name the game's weapon model whose mod model "
                           "has those bones (<file>/mdl/<model>)");
    // an animation of `at` lines alone: its earliest is its first element, nothing drawn before that frame (begin)
    for (auto &[animation, more] : s.later) {
        if (s.elements.count(animation) != 0 || s.hidden.count(animation) != 0)
            continue;
        auto first = more.end();
        for (auto l = more.begin(); l != more.end(); ++l)
            if (l->at >= 0.0F && (first == more.end() || l->at < first->at))
                first = l;
        if (first == more.end())
            continue; // (`after` lines alone: as before, none of them a first)
        s.elements[animation] = first->element;
        if (!first->pax.empty())
            s.paxes[animation] = first->pax;
        ElementOptions o = first->options;
        o.from = first->at;
        s.options[animation] = o;
        more.erase(first);
    }
    // `<animation> continues <first>...`: played as the first's line says, its effect not started again
    for (const auto &[animation, firsts] : s.continues) {
        const std::string &first = firsts.front();
        const auto element = s.elements.find(first);
        if (element == s.elements.end() || s.elements.count(animation) != 0) {
            problems.push_back("`" + animation + " continues " + first + "`: give " + first +
                               " a line of its own and " + animation + " none");
            continue;
        }
        s.elements[animation] = element->second;
        if (const auto pax = s.paxes.find(first); pax != s.paxes.end())
            s.paxes[animation] = pax->second;
        if (const auto o = s.options.find(first); o != s.options.end())
            s.options[animation] = o->second;
    }
    // `<animation> ends <first>`: named as the first's line (its element, so the model's animation is found)
    for (const auto &[animation, first] : s.ends) {
        const auto element = s.elements.find(first);
        if (element == s.elements.end() || s.elements.count(animation) != 0) {
            problems.push_back("`" + animation + " ends " + first + "`: give " + first + " a line of its own and " +
                               animation + " none");
            continue;
        }
        s.elements[animation] = element->second;
        if (const auto pax = s.paxes.find(first); pax != s.paxes.end())
            s.paxes[animation] = pax->second;
    }
    return s;
}

inline void animation_line(Settings &s, const std::vector<std::string> &word, const std::string &at,
                           std::vector<std::string> &problems)
{
    const std::string &animation = word[0];
    const long element = whole_number(word[1]);
    static const std::set<std::string> option_words{
        "after",  "at",      "size", "turn",        "place",    "times",  "along", "kill", "once",  "loop",
        "colour", "opacity", "root", "upright",     "unscaled", "facing", "skip",  "own",  "frame", "keep",
        "node",   "until",   "hand", "spawn_until", "hide",     "bone",   "fade",  "rate", "depth"};
    std::size_t i = 2;
    std::string pax;
    if (i < word.size() && option_words.count(word[i]) == 0)
        pax = word[i++];
    long after = -1, times = 1;
    float frame = -1.0F;
    ElementOptions o;
    const auto number = [&](float &out) {
        if (i >= word.size())
            return false;
        char *end = nullptr;
        out = std::strtof(word[i].c_str(), &end);
        const bool ok = end != word[i].c_str() && *end == '\0' && std::isfinite(out);
        ++i;
        return ok;
    };
    std::string bad;
    while (i < word.size() && bad.empty()) {
        const std::string &k = word[i++];
        if (k == "after") {
            after = i < word.size() ? whole_number(word[i++]) : -1;
            if (after < 0)
                bad = "`<animation> <element> [<pax>] after <steps>`, both numbers from 0 (KH2's steps, 30 a second)";
        } else if (k == "at") {
            if (!number(frame) || frame < 0.0F)
                bad = "`<animation> <element> [<pax>] at <frame>`, the frame the game's animation's, from 0";
        } else if (k == "size") {
            if (!number(o.size) || o.size == 0.0F)
                bad = "`size <k>` or `size <x> <y> <z>`, each not 0 (its scale in place of its record's; under 0 "
                      "mirrored)";
            // two more numbers: one a axis
            char *end = nullptr;
            if (bad.empty() && i < word.size())
                static_cast<void>(std::strtof(word[i].c_str(), &end));
            if (end != nullptr && end != word[i].c_str() && *end == '\0') {
                o.sizes[0] = o.size;
                o.size = 0.0F;
                if (!number(o.sizes[1]) || !number(o.sizes[2]) || o.sizes[1] == 0.0F || o.sizes[2] == 0.0F)
                    bad = "`size <x> <y> <z>`, three numbers not 0 (its scale on each axis, under 0 mirrored on it; z "
                          "an element's length)";
            }
        } else if (k == "turn" || k == "place") {
            auto &to = k == "turn" ? o.turn : o.place;
            for (auto &c : to)
                if (bad.empty() && !number(c))
                    bad = "`" + k + " <x> <y> <z>`, three numbers (KH2's " +
                          (k == "turn" ? std::string("radians") : std::string("centimetres, y down")) + ")";
            (k == "turn" ? o.turned : o.placed) = true;
        } else if (k == "along") {
            o.along = true;
            // an optional rate: its degrees a second
            char *end = nullptr;
            const float rate = i < word.size() ? std::strtof(word[i].c_str(), &end) : 0.0F;
            if (i < word.size() && end != word[i].c_str() && *end == '\0') {
                ++i;
                if (!(rate > 0.0F) || !std::isfinite(rate))
                    bad = "`along [<degrees a second>]`, the rate over 0 (unsaid: " +
                          std::to_string(static_cast<int>(kAlongTurnRate)) + ")";
                o.turn_rate = rate;
            }
        } else if (k == "kill") {
            o.kill = true;
        } else if (k == "once") {
            o.once = true;
        } else if (k == "loop") {
            o.loop = true;
            // an optional range: two numbers, KH2's steps
            char *end = nullptr;
            if (i < word.size())
                static_cast<void>(std::strtof(word[i].c_str(), &end));
            const bool range = end != nullptr && end != word[i].c_str() && *end == '\0';
            if (range && (!number(o.loop_from) || !number(o.loop_to) || !(o.loop_from >= 0.0F) ||
                          !(o.loop_to > o.loop_from)))
                bad = "`loop [<from> <to>]`, KH2's steps, from 0 or over and to past it";
        } else if (k == "colour") {
            o.coloured = i < word.size() && effect_colour(word[i++], o.colour);
            if (!o.coloured)
                bad = "`colour <rrggbb>`, six hexadecimal digits (KH2's: 80 a channel unchanged)";
        } else if (k == "root") {
            o.root = true;
            if (i < word.size() && !word[i].empty() && word[i][0] == '_')
                o.root_node = word[i++];
        } else if (k == "own") {
            o.own = true;
        } else if (k == "upright") {
            o.upright = true;
        } else if (k == "frame") {
            o.frame = true;
        } else if (k == "keep") {
            o.keep_before = i < word.size() && word[i] == "before";
            o.keep = !o.keep_before;
            i += o.keep_before ? 1 : 0;
        } else if (k == "rate" || k == "depth") {
            float &to = k == "rate" ? o.rate : o.depth_pull;
            if (!number(to) || !(to > 0.0F && to <= 10.0F))
                bad = "`" + k + " <k>`, over 0 to 10 (times " +
                      (k == "rate" ? "its speed)" : "its layers' own pull toward the camera)");
        } else if (k == "hand") {
            o.hand = true;
        } else if (k == "bone") {
            float b = -1.0F;
            if (!number(b) || b < 0.0F || b > 65535.0F || b != std::floor(b))
                bad = "`<animation> <element> [<pax>] bone <n>`, n KH2's bone (a whole number from 0)";
            else
                o.bone = static_cast<int>(b);
        } else if (k == "fade") {
            const long frames = i < word.size() ? whole_number(word[i++]) : -1;
            if (frames < 1)
                bad = "`fade <frames>`, from 1 (the game's frames its alpha is taken to 0 over at its end)";
            else
                o.fade = static_cast<int>(frames);
        } else if (k == "until") {
            if (!number(o.until) || o.until < 0.0F)
                bad = "`until <frame>`, the game's animation's frame from 0 its loop closes at";
        } else if (k == "spawn_until") {
            if (!number(o.spawn_until) || o.spawn_until < 0.0F)
                bad = "`spawn_until <frame>`, the game's animation's frame from 0 nothing more is born from";
        } else if (k == "hide") {
            const long layer = i < word.size() ? whole_number(word[i++]) : -1;
            if (layer < 0)
                bad = "`hide <layer>`, a layer of its emitter from 0 (in its order) never drawn";
            else
                o.hidden.push_back(static_cast<int>(layer));
        } else if (k == "node") {
            o.node = i < word.size() ? word[i++] : std::string();
            if (o.node.empty())
                bad = "`node <name>`, the node of a `weapon_model` line (its motions.txt) the element is drawn along";
        } else if (k == "opacity") {
            if (!number(o.opacity) || !(o.opacity >= 0.0F && o.opacity <= 1.0F))
                bad = "`opacity <k>`, k from 0 to 1 (times its alpha)";
        } else if (k == "facing") {
            o.facing = true;
        } else if (k == "unscaled") {
            o.unscaled = true;
        } else if (k == "skip") {
            const long steps = i < word.size() ? whole_number(word[i++]) : -1;
            if (steps < 0)
                bad = "`skip <steps>`, from 0 (KH2's steps, 30 a second, the effect starts that far in)";
            else
                o.skip = static_cast<int>(steps);
        } else if (k == "times") {
            times = i < word.size() ? whole_number(word[i++]) : -1;
            if (times < 1)
                bad = "`times <n>`, n from 1 (that many of the element at one place)";
        } else {
            bad =
                "`<animation> <element> [<pax>]` with any of `after <steps>`, `at <frame>`, `size <k>`, "
                "`turn <x> <y> <z>`, `place <x> <y> <z>`, `times <n>`, `along`, `kill`, `once`, `loop [<from> <to>]`, "
                "`colour <rrggbb>`, `opacity <k>`, `root [<suffix>]`, `upright`, `unscaled`, `facing`, "
                "`skip <steps>`, `own`, `frame`, `keep`, `node <name>`, `until <frame>`, `hand`, "
                "`spawn_until <frame>`, `hide <layer>`, `bone <n>`, `fade <frames>`, `keep before`, `rate <k>`, "
                "`depth <k>`";
        }
    }
    if (bad.empty() && after >= 0 && frame >= 0.0F)
        bad = "`after <steps>` or `at <frame>`, not both";
    if (bad.empty() && o.own && !o.root)
        bad = "`own` with `root` (its character only one standing at the model's place)";
    if (!bad.empty()) {
        problems.push_back(at + "write " + bad);
        return;
    }
    const int e = static_cast<int>(element);
    if (after >= 0 || frame >= 0.0F) {
        for (long n = 0; n < times; ++n)
            s.later[animation].push_back({e, after >= 0 ? static_cast<int>(after) : 0, pax, frame, o});
        return;
    }
    s.elements[animation] = e;
    if (!pax.empty())
        s.paxes[animation] = pax;
    s.options[animation] = o;
    for (long n = 1; n < times; ++n)
        s.later[animation].push_back({e, 0, std::string(), -1.0F, o});
}

// Whether `name` matches `pattern` whole: `*` any run of characters (none too), `?` one, another itself.
inline bool matches(const std::string &pattern, const std::string &name)
{
    std::size_t p = 0, n = 0, star = std::string::npos, after = 0;
    while (n < name.size()) {
        if (p < pattern.size() && (pattern[p] == '?' || pattern[p] == name[n])) {
            ++p;
            ++n;
        } else if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            after = n;
        } else if (star != std::string::npos) {
            p = star + 1;
            n = ++after;
        } else {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*')
        ++p;
    return p == pattern.size();
}

// Days's units a KH2 unit for a model drawn at `view` (its space to the view): the model's own scale and the
// camera's (the view's rows' mean length) times kDaysPerKh2 and `scale`.
inline float effect_units(const Matrix &view, float scale)
{
    float length = 0.0F;
    for (std::size_t r = 0; r < 3; ++r)
        length += std::sqrt(view[r * 4] * view[r * 4] + view[r * 4 + 1] * view[r * 4 + 1] +
                            view[r * 4 + 2] * view[r * 4 + 2]) /
                  3.0F;
    if (!(length > 1e-6F) || !std::isfinite(length))
        length = 1.0F;
    return kDaysPerKh2 * scale * length;
}

// KH2's camera for an effect at the place of a model drawn at `view` and `projection`, its axes the camera's as a
// Days billboard's are (NNSi_G3dFuncSbc_BB): the effect's front (+z) toward the viewer, its up (-y: KH2's y points
// down) the screen's up -- KH2's axes turned half a turn about z into Days's, as the KH2 models' motions are
// (docs/KH2_MODELS.md) -- and KH2's view space Days's turned half a turn about x (y down, z forward). The effect
// runs in its own units: what it draws comes out of the clip space divided by `units` (effect_units; multiply back).
inline kh2::EffectCamera facing_camera(const Matrix &view, const Matrix &projection, float units)
{
    static constexpr float model[3] = {-1.0F, -1.0F, 1.0F}; // the effect's axes to Days's
    static constexpr float turn[3] = {1.0F, -1.0F, -1.0F};  // Days's view's to KH2's
    kh2::EffectCamera c;
    c.world = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    c.view = {};
    for (std::size_t r = 0; r < 3; ++r)
        c.view[r * 5] = model[r] * turn[r];
    for (std::size_t k = 0; k < 3; ++k)
        c.view[12 + k] = view[12 + k] / units * turn[k];
    c.view[15] = 1.0F;
    for (std::size_t k = 0; k < 4; ++k) {
        for (std::size_t r = 0; r < 3; ++r)
            c.projection[r * 4 + k] = turn[r] * projection[r * 4 + k];
        c.projection[12 + k] = projection[12 + k] / units;
    }
    return c;
}

// KH2's frame of the object itself (bone 0x4000: YS::OBJ::get_bone_matrix's object matrix at its position) for a game
// model drawn at `view`: the model's own frame with KH2's axes turned half a turn about z into Days's (KH2's y points
// down; as the KH2 models' are), sized by `scale`, a model unit KH2's metre (as effect_units). `metre`: its units.
inline Matrix object_frame(const Matrix &view, float scale, float &metre)
{
    static constexpr float turn[3] = {-1.0F, -1.0F, 1.0F};
    Matrix f = view;
    for (std::size_t r = 0; r < 3; ++r)
        for (std::size_t c = 0; c < 4; ++c)
            f[r * 4 + c] *= turn[r] * scale;
    const float det =
        f[0] * (f[5] * f[10] - f[6] * f[9]) - f[1] * (f[4] * f[10] - f[6] * f[8]) + f[2] * (f[4] * f[9] - f[5] * f[8]);
    metre = std::cbrt(std::fabs(det));
    return f;
}

// KH2's world axes at the place of a game model drawn at `view` under the camera `camera` (the world to the view): the
// world's axes in the view, KH2's turned half a turn about z into Days's (as object_frame's), at the model's place and
// size times `scale` (a model unit KH2's metre, as effect_units). Where KH2 starts an unbound element, or binds one by
// its place alone (flag 4). `metre`: its units.
inline Matrix world_frame(const Matrix &view, const Matrix &camera, float scale, float &metre)
{
    static constexpr float turn[3] = {-1.0F, -1.0F, 1.0F};
    float length = 0.0F;
    for (std::size_t r = 0; r < 3; ++r)
        length += std::sqrt(view[r * 4] * view[r * 4] + view[r * 4 + 1] * view[r * 4 + 1] +
                            view[r * 4 + 2] * view[r * 4 + 2]) /
                  3.0F;
    metre = length * scale;
    Matrix f{};
    for (std::size_t r = 0; r < 3; ++r) {
        const float n = std::sqrt(camera[r * 4] * camera[r * 4] + camera[r * 4 + 1] * camera[r * 4 + 1] +
                                  camera[r * 4 + 2] * camera[r * 4 + 2]);
        for (std::size_t c = 0; c < 3; ++c)
            f[r * 4 + c] = n > 0.0F ? camera[r * 4 + c] / n * turn[r] * metre : 0.0F;
    }
    for (std::size_t c = 0; c < 3; ++c)
        f[12 + c] = view[12 + c];
    f[15] = 1.0F;
    return f;
}

// KH2's world axes at the place of a model whose frame is `model` (its space to the world), turned so KH2's +z points
// `way` (a unit vector in the world; zero: not turned), as YS::trap_effect_set_dir turns an effect (YS::MATH::
// VectorToAngle: KH2's +z the way, no roll), sized as world_frame sizes it. `metre`: its units.
// The unit way `from` turned toward the unit way `to` by at most `most` radians (on the great circle between them; half
// way round, about the up axis), `from` zero: `to` at once; `to` zero: `from`.
inline std::array<float, 3> turned_toward(const std::array<float, 3> &from, const std::array<float, 3> &to, float most)
{
    const float cosine = from[0] * to[0] + from[1] * to[1] + from[2] * to[2];
    const bool none = from[0] == 0.0F && from[1] == 0.0F && from[2] == 0.0F;
    if (to[0] == 0.0F && to[1] == 0.0F && to[2] == 0.0F)
        return from; // no way to turn to
    if (none || !(most > 0.0F))
        return none ? to : from;
    const float angle = std::acos(std::clamp(cosine, -1.0F, 1.0F));
    if (angle <= most)
        return to;
    // the part of `to` across `from` (about the up axis when they are opposite)
    std::array<float, 3> across{to[0] - cosine * from[0], to[1] - cosine * from[1], to[2] - cosine * from[2]};
    float n = std::sqrt(across[0] * across[0] + across[1] * across[1] + across[2] * across[2]);
    if (!(n > 1e-6F)) {
        across = {-from[2], 0.0F, from[0]};
        n = std::sqrt(across[0] * across[0] + across[2] * across[2]);
        if (!(n > 1e-6F))
            return to;
    }
    const float c = std::cos(most), s = std::sin(most);
    return {from[0] * c + across[0] / n * s, from[1] * c + across[1] / n * s, from[2] * c + across[2] / n * s};
}

inline Matrix heading_frame(const Matrix &model, const std::array<float, 3> &way, float scale, float &metre)
{
    static constexpr Matrix identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Matrix f = world_frame(model, identity, scale, metre);
    const float n = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    // KH2's x is the way crossed with Days's up (Days's -x when the way is +z), its y the way crossed with x (down)
    std::array<float, 3> x{-way[2], 0.0F, way[0]};
    const float side = std::sqrt(x[0] * x[0] + x[2] * x[2]);
    if (!(n > 1e-6F) || !(side > 1e-6F * n)) // no way, or straight up or down: the world's axes
        return f;
    const std::array<float, 3> z{way[0] / n, way[1] / n, way[2] / n};
    x = {x[0] / side, 0.0F, x[2] / side};
    const std::array<float, 3> y{z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]};
    for (std::size_t c = 0; c < 3; ++c) {
        f[c] = x[c] * metre;
        f[4 + c] = y[c] * metre;
        f[8 + c] = z[c] * metre;
    }
    return f;
}

// A bone's frame `bone` (its space to the world) as ryj::PAX::MANAGER::bind uses it with the record's flag 4 (its place
// alone): KH2's world axes, turned half a turn about z into Days's (as world_frame's), at the bone's place, sized as the
// bone is (its volume's cube root, `metre`).
inline Matrix bone_place_frame(const Matrix &bone, float &metre)
{
    const float det = bone[0] * (bone[5] * bone[10] - bone[6] * bone[9]) -
                      bone[1] * (bone[4] * bone[10] - bone[6] * bone[8]) +
                      bone[2] * (bone[4] * bone[9] - bone[5] * bone[8]);
    metre = std::cbrt(std::fabs(det));
    Matrix f{-metre, 0, 0, 0, 0, -metre, 0, 0, 0, 0, metre, 0, bone[12], bone[13], bone[14], 1};
    return f;
}

// The remaster's HD pictures (<file>/-<n>.dds) of block `block` of a file whose blocks' pictures are `blocks`: a
// file's numbered block by block, on through its blocks; a block's pictures by their tbp ascending, the pictures on
// one page one HD picture, but one over a place another of that page already covers another, later (W_EX010_P0 sends
// two pictures to its tbp 0x3020: both have theirs). Seen so in KH2's W_EX010, W_EX010_10, W_EX010_P0, W_EX010_W0,
// tt_event_904 and texcommon (their pictures' sizes against the HD ones). Each: the page's tbp, its first picture's
// cbp, every picture's on it (`cbps`: the HD picture has each in its own palette, texcommon's 0x2c60 the 0x2e04 one
// at its left and the 0x2e18 one at its right) and n; a page of several, the last the one KH2 shows.
struct HdNumber final {
    std::uint16_t tbp = 0, cbp = 0;
    std::vector<std::uint16_t> cbps;
    int number = 0;
};
// Whether a view of tbp `tbp` through the palette at `cbp` is the HD picture `h`'s.
inline bool hd_shows(const HdNumber &h, unsigned tbp, unsigned cbp)
{
    return h.tbp == tbp && std::find(h.cbps.begin(), h.cbps.end(), cbp) != h.cbps.end();
}
inline std::vector<HdNumber> hd_numbers(const std::vector<const std::vector<kh2::EffectPicture> *> &blocks,
                                        std::size_t block)
{
    std::vector<HdNumber> out;
    int n = 0;
    for (std::size_t k = 0; k <= block && k < blocks.size(); ++k) {
        std::vector<const kh2::EffectPicture *> sorted;
        for (const auto &p : *blocks[k])
            sorted.push_back(&p);
        std::stable_sort(sorted.begin(), sorted.end(), [](const auto *a, const auto *b) { return a->tbp < b->tbp; });
        std::vector<const kh2::EffectPicture *> on_page; // the HD picture being numbered: its pictures so far
        for (const auto *p : sorted) {
            bool over = false;
            for (const auto *q : on_page)
                over = over || (p->x < q->x + q->w && q->x < p->x + p->w && p->y < q->y + q->h && q->y < p->y + p->h);
            if (on_page.empty() || on_page.front()->tbp != p->tbp || over) {
                if (!on_page.empty())
                    ++n;
                on_page.clear();
                if (k == block)
                    out.push_back({p->tbp, p->cbp, {}, n});
            }
            on_page.push_back(p);
            if (k == block)
                out.back().cbps.push_back(p->cbp);
        }
        if (!on_page.empty())
            ++n;
    }
    return out;
}

// Re:Chain of Memories' effects draw its resident pictures (recomfx/texcommon.dpd, tbp 0x2a00-0x2bff) mostly where
// KH1 keeps the same pictures, 0xc00 higher (0x3600-0x37ff; seen in EF0100, EF0102 and EF2060, whose own pictures
// start at 0x3800), and now and then at Re:COM's own (EF2060's 0x2b00). A view there that none of the file's
// pictures is at: looked up 0xc00 lower (the view `tex0` with its tbp moved).
// `loop [<from> <to>]`: an emitter made to repeat as one whose data loops does (Re:COM's EF2000 element 1: its repeat
// flag, its 60-step layers looping 0-60, a 7-step flash not). Each layer with a life (not never) of at least `to`
// steps and no loop of its own loops from `from` to `to`; unsaid, 0 to the longest such life. Shorter layers (a
// start's flash) play once; never-ending ones play on without their keys from `to` (the ending the data plays as
// the effect would end: EF2000 element 3's trail thrown 50 aside at step 60). False, unchanged: no layer would loop.
inline bool loop_emitter(kh2::EffectEmitter &e, float from, float to)
{
    constexpr std::int32_t never = 0x70000000, step = 0x1000; // the player's (kh2_effect.cpp kNever, kFrame)
    std::int32_t longest = 0;
    for (const auto &L : e.layers)
        if (L.life < never)
            longest = std::max(longest, L.life);
    const std::int32_t start = from >= 0.0F ? static_cast<std::int32_t>(std::lround(from * step)) : 0;
    const std::int32_t end = to > 0.0F ? static_cast<std::int32_t>(std::lround(to * step)) : longest;
    if (end <= start)
        return false;
    bool any = false;
    for (auto &L : e.layers)
        if (L.life < never && L.life >= end && L.loop_start >= never) {
            L.loop_start = start;
            L.loop_end = end;
            L.keep_scroll = true; // its texture's scroll not started over each loop
            any = true;
        }
    if (!any)
        return false;
    e.repeat = true;
    for (auto &L : e.layers)
        if (L.life >= never)
            for (auto &c : L.commands) {
                const auto first_late = std::find_if(c.keys.begin(), c.keys.end(), [&](const auto &k) {
                    std::int32_t time = 0;
                    if (k.size() < sizeof time)
                        return false;
                    std::memcpy(&time, k.data(), sizeof time);
                    return time >= end;
                });
                if (first_late != c.keys.begin()) // a command's first key kept
                    c.keys.erase(first_late, c.keys.end());
            }
    return true;
}

// `hide <layer>`: those layers of the emitter never born, by the player's start nor as a child (a life of 0: gone
// the tick it is born, before it is drawn). False: none of them is the emitter's.
inline bool hide_layers(kh2::EffectEmitter &e, const std::vector<int> &layers)
{
    bool any = false;
    for (const int n : layers)
        if (n >= 0 && static_cast<std::size_t>(n) < e.layers.size()) {
            e.layers[static_cast<std::size_t>(n)].start = 0x7fffffff;
            e.layers[static_cast<std::size_t>(n)].life = 0;
            any = true;
        }
    return any;
}

inline std::uint64_t recom_resident_view(std::uint64_t tex0,
                                         const std::vector<const std::vector<kh2::EffectPicture> *> &file)
{
    const unsigned tbp = static_cast<unsigned>(tex0 & 0x3fffu);
    if (tbp < 0x3600u || tbp >= 0x3800u)
        return tex0;
    for (const auto *pictures : file)
        for (const auto &p : *pictures)
            if (p.tbp == tbp)
                return tex0;
    return (tex0 & ~std::uint64_t{0x3fffu}) | (tbp - 0xc00u);
}

// The camera of an effect on a weapon's bones (kh2_effects.cpp): its world the game's world in KH2's centimetres
// (`units` the world's units a centimetre), its view KH2's in centimetres too (y down, z forward: the game's view turned
// half a turn about x, as facing_camera's), so what an effect lays out in its view (a sprite facing it, its particles'
// sizes, a depth's shift) keeps KH2's size; `camera` the world to the game's view and `projection` that view's.
inline kh2::EffectCamera weapon_camera(const Matrix &camera, const Matrix &projection, float units)
{
    const auto mul = [](const Matrix &a, const Matrix &b) { // a, then b (row vectors)
        Matrix r{};
        for (std::size_t i = 0; i < 4; ++i)
            for (std::size_t j = 0; j < 4; ++j)
                for (std::size_t k = 0; k < 4; ++k)
                    r[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j];
        return r;
    };
    const float down = 1.0F / units;
    const Matrix to_world{units, 0, 0, 0, 0, units, 0, 0, 0, 0, units, 0, 0, 0, 0, 1};
    const Matrix to_kh2{down, 0, 0, 0, 0, down, 0, 0, 0, 0, down, 0, 0, 0, 0, 1};
    const Matrix turn{1, 0, 0, 0, 0, -1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1};
    kh2::EffectCamera c;
    c.world = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    c.view = mul(mul(mul(to_world, camera), turn), to_kh2);
    c.projection = mul(mul(to_world, turn), projection);
    return c;
}

} // namespace khdays::kh2_effects
