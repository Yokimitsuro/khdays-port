// A Days effect model's KH2 effects (kh2_effects.h): its settings file read, and KH2's camera for an effect drawn
// where the model is, facing the camera as the model's billboards do. No game state, so the tests run it
// (port/tests/kh2_effects_test.cpp). docs/KH2_MODELS.md, "KH2 effects".
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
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
// hud_settings.h key: drawn while it is on) and `scale <k>`, and lines `<animation> <element> [<pax>]`: while the
// model plays that animation (its joints', or by name a material animation's: a texture pattern, a colour or a texture
// move, names.cpp read_material_animations), KH2's element of that number (of that
// PAX, else the settings') is drawn in its place. Lines `weapon <model> [<pax> [<element>]]` name the game's weapon
// models (<file>/mdl/<model>) the effect goes with, each with its own PAX and element (else the settings' own and the
// animation's), or `none`: the game's effect with that weapon. An element KH2 binds to a bone (its record's flag 1) is
// drawn on that bone of the mod's model drawn for the weapon; another goes with the weapon drawn last. A weapon's
// swing trail instead says `trail <element>` and one or more `weapon` lines: while a mod's model is drawn for one of
// them, KH2's trail element runs on its bones while the game's trail shows. A trail model holding several weapons'
// trails names each weapon's shape last (`weapon <model> <pax> <element> <shape>`): each runs while its shape shows.
// Lines `otherwise <pattern> [<pax> [<element>]]` name the game's other weapons (`*` any characters, `?` one): with
// none of the `weapon` ones drawn lately but one of these, the element is drawn: one KH2 binds to a bone on the blade
// the hand holding that weapon would hold a KH2 keyblade's by, another at the model's place facing the camera.
// `otherwise *` alone: an unbound element with none of the `weapon` ones drawn, whatever is. `<animation> <element>
// after <steps>` adds an element started that many of KH2's steps after the animation's first, at the same place.
// `world`: unbound elements drawn on KH2's world axes at the model's place (as KH2 starts them), not facing the
// camera. `lift <element> <cm>` raises an element drawn on the world's or the model's axes by KH2's centimetres.
// `unless <model>`: nothing drawn while a KH2 effect of that model (<file>/mdl/<model>) plays within 2 of the game's
// units (the same character). `#` at a line's start or after a space starts a comment. Problems go into `problems`, each saying how to
// write it.
struct Weapon final {
    std::string model;
    std::string pax;   // empty: the settings' own; "none": no KH2 effect with this weapon
    int element = -1;  // -1: the animation's (or the `trail`'s)
    std::string shape; // a trail's: the trail model's shape that shows this weapon's trail, empty any
};
struct Settings final {
    std::string pax, setting;
    float scale = 1.0F;
    std::map<std::string, int> elements;      // animation -> element
    std::map<std::string, std::string> paxes; // animation -> its own PAX (`<animation> <element> <pax>`)
    int trail = -1;                           // `trail`: the element of the swing trail, -1 none
    std::vector<Weapon> weapons;              // `weapon`: the weapon models it goes with, in order
    std::vector<Weapon> others;               // `otherwise`: its model a pattern, no shape
    struct Later final {
        int element = -1;
        int after = 0; // KH2's steps (30 a second) after the animation's first element starts
    };
    std::map<std::string, std::vector<Later>> later; // `<animation> <element> after <steps>`: more elements
    bool world = false; // `world`: unbound elements on KH2's world axes at the model's place, not facing the camera
    std::map<int, float> lift;       // `lift <element> <cm>`: that element raised by KH2's centimetres (KH2's up)
    std::vector<std::string> unless; // `unless <model>`: nothing drawn while a KH2 effect of that model plays near it
};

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
        } else if (word.size() == 3 && a == "lift") {
            char *end = nullptr, *end2 = nullptr;
            const long element = std::strtol(b.c_str(), &end, 10);
            const float cm = std::strtof(word[2].c_str(), &end2);
            if (end != b.c_str() && *end == '\0' && element >= 0 && end2 != word[2].c_str() && *end2 == '\0' &&
                std::isfinite(cm))
                s.lift[static_cast<int>(element)] = cm;
            else
                problems.push_back(at + "write `lift <element> <cm>`, the element a number from 0 and the height in "
                                        "KH2's centimetres (up; below 0 down)");
        } else if (word.size() == 2 && a == "unless") {
            s.unless.push_back(b);
        } else if (word.size() == 4 && word[2] == "after") {
            char *end = nullptr, *end2 = nullptr;
            const long element = std::strtol(b.c_str(), &end, 10), after = std::strtol(word[3].c_str(), &end2, 10);
            if (end != b.c_str() && *end == '\0' && element >= 0 && end2 != word[3].c_str() && *end2 == '\0' &&
                after >= 0)
                s.later[a].push_back({static_cast<int>(element), static_cast<int>(after)});
            else
                problems.push_back(at + "write `<animation> <element> after <steps>`, both numbers from 0 (KH2's "
                                        "steps, 30 a second)");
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
        } else if (a == "weapon" && word.size() >= 2 && word.size() <= 5) {
            Weapon w;
            w.model = b;
            w.pax = word.size() > 2 ? word[2] : std::string();
            if (word.size() > 3) {
                char *end = nullptr;
                const long element = std::strtol(word[3].c_str(), &end, 10);
                if (end != word[3].c_str() && *end == '\0' && element >= 0 && w.pax != "none")
                    w.element = static_cast<int>(element);
                else
                    problems.push_back(at + "write `weapon <model> [<pax> [<element> [<shape>]]]`, the element a "
                                            "number from 0");
            }
            if (word.size() > 4)
                w.shape = word[4];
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
                                    "or `<animation> <element> after <steps>`");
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
    if (s.pax.empty())
        problems.push_back("no `pax <file>` line: name the KH2 file the effects are in (kh2fx/<file>)");
    if (s.trail >= 0 && s.weapons.empty())
        problems.push_back("a `trail` with no `weapon <model>` line: name the game's weapon model whose mod model "
                           "the trail follows (<file>/mdl/<model>)");
    return s;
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
