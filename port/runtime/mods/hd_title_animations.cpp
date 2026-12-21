// Plays KH1/KH2 effects in place of Days' world titles. See hd_title_animations.h.
#include "hd_title_animations.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <string>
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
#include "../scripts/game_link.h"
#include "textures.h"
}
#include "kh2_fx_draw.h"
#include "hd_title_animations_fit.h"
#include "model_parts.h"
#include "names.h"

namespace {

namespace kh2 = khdays::assets::kh2;
namespace titles = khdays::hd_title_animations;

constexpr const char *kRows = "kh2fx/titles.txt";
constexpr const char *kCommon = "kh2fx/texcommon.dpd"; // KH2's shared pictures (smoke, sparkles, glows)

unsigned ticks_per_frame() // KH2 ticks 60 times a second, and a Days frame lasts 1 to 3 of those (see game_link.h)
{
    return static_cast<unsigned>(std::max(1L, std::lround(khdays_link_frame_seconds() * 60.0)));
}

// KHDAYS_TRACE_TITLES turns on logging for working out a title's settings:
//   1: each model the game draws, once (title models have names starting with TTL_), each page made, and when a title
//      starts and ends
//   2: also how far the title's pieces reach, to find its middle
//   3: also every frame's draws as page/blend:triangles:width, in the order the effect draws them (what `tint` counts)
int trace_level()
{
    static const int level = [] {
        const char *v = std::getenv("KHDAYS_TRACE_TITLES");
        return v != nullptr && *v != '\0' && *v != '0' ? std::max(1, std::atoi(v)) : 0;
    }();
    return level;
}

std::vector<std::uint8_t> read_mod_file(const char *relative, std::string &why)
{
    char path[512];
    if (!khdays_mods_find(relative, path, static_cast<int>(sizeof(path)))) {
        why = std::string("no mod has ") + relative;
        return {};
    }
    std::ifstream in(path, std::ios::binary);
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.empty())
        why = std::string(path) + " cannot be read";
    return bytes;
}

// ----------------------------------------------------------------------------------------------- loading titles
struct World final {
    explicit World(titles::Row r) : row(std::move(r)), pages(titles::stem(row.effect)) {}
    titles::Row row;
    std::shared_ptr<const kh2::EffectBlock> block;
    kh2::EffectBlock common;
    khdays::kh2_fx::Pages pages;      // picture pages for the effect and for texcommon, with their HD versions
    std::vector<std::uint16_t> where; // tbp of each of the effect's pages, lowest first (position = HD file number)
    int first = 0;
};

std::vector<std::unique_ptr<World>> worlds; // rows whose effect loaded
bool rows_read = false;
std::set<std::string> keep_files; // Days files that have a `keep` row, even if its effect failed to load

bool load(World &w)
{
    std::string why;
    const std::string file = std::string("kh2fx/") + w.row.effect;
    const auto bytes = read_mod_file(file.c_str(), why);
    const auto common = bytes.empty() ? std::vector<std::uint8_t>{} : read_mod_file(kCommon, why);
    if (bytes.empty() || common.empty()) {
        khdays_log("hd title animations: %s; Days's own drawn", why.c_str());
        return false;
    }
    try {
        auto blocks = kh2::read_effect(bytes.data(), bytes.size());
        const std::size_t which = w.row.block;
        if (which >= blocks.size()) {
            khdays_log("hd title animations: %s has %zu effects, no effect %zu; Days's own drawn", file.c_str(),
                       blocks.size(), which);
            return false;
        }
        const int first = titles::pages_before(blocks, which);
        w.first = first;
        w.block = std::make_shared<const kh2::EffectBlock>(std::move(blocks[which]));
        w.where = titles::places(*w.block);
        w.common = kh2::read_effect_block(common.data(), common.size(), 0);
        kh2::EffectInstance probe(w.block, 0, 0); // throws if the effect uses a command we don't know
        const int own = w.pages.add({w.block.get()}, titles::stem(w.row.effect), first);
        w.pages.add({&w.common}, "kh2fx/texcommon");
        for (const titles::Shrink &s : w.row.shrinks) { // downscale HD pictures drawn much smaller than they are
            const int n = s.picture - first;
            if (n >= 0 && static_cast<std::size_t>(n) < w.where.size())
                w.pages.shrink(w.where[static_cast<std::size_t>(n)], s.x, s.y);
        }
        w.pages.tracing = trace_level() > 0;
        khdays_log(
            "hd title animations: %s read (effect %zu of %zu: %zu layers, %zu models; %zu pictures, %d pages of its own)",
            file.c_str(), which, blocks.size(), w.block->emitters.front().layers.size(), w.block->models.size(),
            w.pages.pictures(), own);
        return true;
    } catch (const std::exception &e) {
        khdays_log("hd title animations: %s cannot be played (%s); Days's own drawn", file.c_str(), e.what());
        return false;
    }
}

// Reads kh2fx/titles.txt and loads every effect in it. This happens once, the first time anything asks.
void read_rows()
{
    rows_read = true;
    std::string why;
    const auto bytes = read_mod_file(kRows, why);
    if (bytes.empty())
        return; // no mod has a titles.txt
    std::vector<std::string> said;
    for (titles::Row &row : titles::parse(std::string(bytes.begin(), bytes.end()), said)) {
        if (row.keep)
            for (const auto &m : row.models)
                keep_files.insert(m.first);
        auto w = std::make_unique<World>(std::move(row));
        if (load(*w))
            worlds.push_back(std::move(w));
    }
    for (const std::string &s : said)
        khdays_log("hd title animations: %s: %s", kRows, s.c_str());
}

// Finds which of `worlds` the model at `resource` is a title model of, or -1 if none. The game asks this for every
// model it draws, every frame, so it checks the file name first and remembers its answer for each model.
int title_of(const void *resource)
{
    if (resource == nullptr)
        return -1;
    const char *file = nullptr;
    u32 offset = 0, run = 0;
    if (!khdays_origin_of_ram(KHDAYS_REF(resource), &file, &offset, &run))
        return -1;
    if (trace_level() > 0) {
        static std::unordered_map<std::string, bool> seen;
        char key[200], model[160] = {};
        std::snprintf(key, sizeof(key), "%s@%x", file, offset);
        if (seen.emplace(key, true).second) {
            khdays_names_model(file, offset, model, sizeof(model));
            khdays_log("hd title animations: %s is %s, first drawn at frame %u", key,
                       model[0] != '\0' ? model : "(unnamed)", khdays_link_frame());
        }
    }
    if (!rows_read)
        read_rows();
    bool in_file = false;
    for (std::size_t i = 0; i < worlds.size(); ++i)
        for (const auto &m : worlds[i]->row.models)
            if (m.first == file) {
                if (m.second == "*")
                    return static_cast<int>(i);
                in_file = true;
            }
    if (!in_file)
        return -1;
    static std::unordered_map<std::string, int> known; // "file@offset" -> index in `worlds`, or -1 for other models
    char key[200];
    std::snprintf(key, sizeof(key), "%s@%x", file, offset);
    auto it = known.find(key);
    if (it == known.end()) {
        int found = -1;
        char model[160];
        if (khdays_names_model(file, offset, model, sizeof(model))) {
            const char *leaf = std::strrchr(model, '/');
            leaf = leaf != nullptr ? leaf + 1 : model;
            for (std::size_t i = 0; i < worlds.size() && found < 0; ++i)
                for (const auto &m : worlds[i]->row.models)
                    if (m.first == file && m.second == leaf) {
                        found = static_cast<int>(i);
                        break;
                    }
        }
        it = known.emplace(key, found).first;
    }
    return it->second;
}

// ----------------------------------------------------------------------------------------------- playing a title
// One effect of a title. A title can have several effects playing together (rows that name the same model, for example
// a KH1 backdrop with KH2 letters), each with its own look and speed. They are drawn in row order, first at the bottom.
struct Member final {
    Member(const World &w, std::size_t i) : fx(w.block, 0, 1), world(i) {}
    kh2::EffectInstance fx;
    std::size_t world;                  // which of `worlds`
    std::vector<kh2::EffectDraw> draws; // from its last tick
    titles::Clock clock;
    std::set<int> told; // HD pictures already mentioned in the trace log
    bool over = false;  // the row's `until` has passed, so it isn't drawn any more
};

struct Playing final {
    std::vector<Member> members;    // the first one is the title's own row
    unsigned begin = 0;             // game frame the model was first drawn
    unsigned drawn = 0;             // game frame it was last drawn
    unsigned generation = ~0u;      // the 3D list it was last drawn in
    const void *resource = nullptr; // the model the title started with, and the file and offset it was loaded from
    std::string file;
    u32 offset = 0;
    std::size_t world() const
    {
        return members.front().world;
    }
    bool done() const
    {
        for (const Member &m : members)
            if (!m.fx.done() && !m.over)
                return false;
        return true;
    }
};

std::unique_ptr<Playing> playing;
unsigned generation = 1; // counts 3D lists, to tell whether the title was drawn in the current one

// Row `first` plus every other row that names one of the same models.
std::vector<std::size_t> title_rows(std::size_t first)
{
    std::vector<std::size_t> out{first};
    for (std::size_t i = 0; i < worlds.size(); ++i) {
        if (i == first)
            continue;
        bool shares = false;
        for (const auto &a : worlds[first]->row.models)
            for (const auto &b : worlds[i]->row.models)
                shares = shares || a == b;
        if (shares)
            out.push_back(i);
    }
    std::sort(out.begin() + 1, out.end());
    return out;
}

// Advances each effect to the current game frame and draws it.
void play()
{
    const unsigned now = khdays_link_frame();
    for (Member &m : playing->members) {
        World &w = *worlds[m.world];
        if (w.row.pace.until > 0.0F && now - playing->begin >= static_cast<unsigned>(w.row.pace.until))
            m.over = true;
        if (m.over || m.fx.done()) { // ended early, or finished while the model is still on screen
            m.draws.clear();
            continue;
        }
        if (titles::waiting(now, playing->begin, w.row.pace))
            continue;
        const kh2::EffectCamera camera = titles::camera(w.row.look);
        const unsigned ticks = titles::ticks_due(m.clock, now, ticks_per_frame(), w.row.pace);
        for (unsigned i = 0; i < ticks; ++i) {
            const bool last = i + 1 == ticks;
            if (last)
                m.draws.clear();
            m.fx.tick(camera, last ? &m.draws : nullptr);
        }
        if (trace_level() >= 2 && now % 10u == 0u) {
            float x0 = 1e9F, x1 = -1e9F, y0 = 1e9F, y1 = -1e9F; // in the effect's own units
            const titles::Look &l = w.row.look;
            for (const kh2::EffectDraw &d : m.draws)
                for (const kh2::EffectVertex &v : d.triangles) {
                    const float x = ((v.x / v.w) - l.cx) / (l.sx * l.scale) + l.midx;
                    const float y = l.midy - ((v.y / v.w) - l.cy) / (l.sy * l.scale);
                    x0 = std::min(x0, x);
                    x1 = std::max(x1, x);
                    y0 = std::min(y0, y);
                    y1 = std::max(y1, y);
                }
            khdays_log(
                "hd title animations: %s at frame %u reaches x %.1f..%.1f (middle %.1f), y %.1f..%.1f (middle %.1f)",
                w.row.effect.c_str(), now, static_cast<double>(x0), static_cast<double>(x1),
                static_cast<double>((x0 + x1) / 2), static_cast<double>(y0), static_cast<double>(y1),
                static_cast<double>((y0 + y1) / 2));
        }
        if (trace_level() >= 3) { // one entry per draw: page/blend:triangles:width (plus "s" if d.screen is set)
            std::string line;
            for (const kh2::EffectDraw &d : m.draws) {
                float x0 = 1e9F, x1 = -1e9F;
                for (const kh2::EffectVertex &v : d.triangles) {
                    x0 = std::min(x0, v.x / v.w);
                    x1 = std::max(x1, v.x / v.w);
                }
                char one[96];
                std::snprintf(one, sizeof(one), " %x/%x:%zu:%.2f%s", static_cast<unsigned>(d.tex0 & 0x3FFFU),
                              static_cast<unsigned>(d.alpha), d.triangles.size(), static_cast<double>(x1 - x0),
                              d.screen ? "s" : "");
                line += one;
            }
            khdays_log("hd title animations: %s frame %u ticks %u draws:%s", w.row.effect.c_str(), now, ticks,
                       line.c_str());
        }
        if (trace_level() > 0)
            for (const kh2::EffectDraw &d : m.draws) {
                const auto tbp = static_cast<std::uint16_t>(d.tex0 & 0x3FFFU);
                const int n = d.tex0 != 0 ? titles::picture_of(w.where, tbp, w.first) : -1;
                if (n >= 0 && m.told.insert(n).second)
                    khdays_log("hd title animations: %s draws its picture -%d.dds (tbp %x)", w.row.effect.c_str(), n,
                               static_cast<unsigned>(tbp));
            }
        // Fade out before `until`. This edits a copy, because m.draws is reused for the frames between ticks.
        std::vector<kh2::EffectDraw> faded;
        const std::vector<kh2::EffectDraw> *shown = &m.draws;
        const float pace_until = w.row.pace.until, pace_fade = w.row.pace.fade;
        if (pace_until > 0.0F && pace_fade > 0.0F) {
            const float left = pace_until - static_cast<float>(now - playing->begin);
            if (left < pace_fade) {
                const float k = std::max(0.0F, left / pace_fade);
                faded = m.draws;
                for (kh2::EffectDraw &d : faded)
                    for (kh2::EffectVertex &v : d.triangles)
                        v.a *= k;
                shown = &faded;
            }
        }
        if (!w.row.tints.empty()) { // must come before anything that reorders draws, since `tint` counts them
            if (shown != &faded) {
                faded = m.draws;
                shown = &faded;
            }
            titles::tint_draws(faded, w.row, static_cast<float>(now - playing->begin));
        }
        if (w.row.pace.smooth <= 0.0F) { // no in-between frames, so clear the keys that match triangles between ticks
            if (shown != &faded) {
                faded = m.draws;
                shown = &faded;
            }
            for (kh2::EffectDraw &d : faded) {
                d.key = 0;
                d.triangle_keys.clear();
            }
        }
        if (w.row.pace.edge > 0.0F) { // drop triangles that are far off screen (on a copy, as above)
            const float edge = w.row.pace.edge;
            if (shown != &faded) {
                faded = m.draws;
                shown = &faded;
            }
            for (kh2::EffectDraw &d : faded) {
                std::vector<kh2::EffectVertex> kept;
                std::vector<std::uint32_t> keys;
                const bool keyed = d.triangle_keys.size() * 3 >= d.triangles.size();
                kept.reserve(d.triangles.size());
                for (std::size_t t = 0; t + 2 < d.triangles.size(); t += 3) {
                    float x = 0.0F, y = 0.0F;
                    for (std::size_t k = 0; k < 3; ++k) {
                        const kh2::EffectVertex &v = d.triangles[t + k];
                        x += v.x / v.w / 3.0F;
                        y += v.y / v.w / 3.0F;
                    }
                    if (std::fabs(x) > edge || std::fabs(y) > edge)
                        continue;
                    kept.insert(kept.end(), d.triangles.begin() + static_cast<std::ptrdiff_t>(t),
                                d.triangles.begin() + static_cast<std::ptrdiff_t>(t + 3));
                    if (keyed)
                        keys.push_back(d.triangle_keys[t / 3]);
                }
                d.triangles = std::move(kept);
                if (keyed)
                    d.triangle_keys = std::move(keys);
            }
        }
        if (w.row.face.tex0 != 0) { // Halloween Town: a still glowing face over the black blob as it grows
            const titles::Face &fc = w.row.face;
            const float f = static_cast<float>(now - playing->begin);
            float k = 1.0F;
            if (f < fc.from)
                k = 0.0F;
            else if (fc.in > 0.0F && f < fc.from + fc.in)
                k = (f - fc.from) / fc.in;
            if (f > fc.to)
                k = 0.0F;
            else if (fc.out > 0.0F && f > fc.to - fc.out)
                k = std::min(k, (fc.to - f) / fc.out);
            float x0 = 1e9F, x1 = -1e9F, y0 = 1e9F, y1 = -1e9F, z = 0.0F, ww = 0.0F;
            int n = 0;
            for (const kh2::EffectDraw &d : m.draws)
                if (d.tex0 != 0 && (d.tex0 & 0x3FFFU) == 0x31C0U)
                    for (const kh2::EffectVertex &v : d.triangles) {
                        x0 = std::min(x0, v.x / v.w);
                        x1 = std::max(x1, v.x / v.w);
                        y0 = std::min(y0, v.y / v.w);
                        y1 = std::max(y1, v.y / v.w);
                        z += v.z / v.w;
                        ww += v.w;
                        ++n;
                    }
            if (k > 0.0F && n > 0) {
                if (shown != &faded) {
                    faded = m.draws;
                    shown = &faded;
                }
                const float cw = ww / static_cast<float>(n);
                const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
                const float hw = (x1 - x0) / 2 * fc.size, hh = (y1 - y0) / 2 * fc.size * fc.aspect;
                const float u0 = 0.55F, u1 = 0.98F, v0 = 0.14F, v1 = 0.84F; // the part of the page that holds the face
                kh2::EffectDraw face;
                face.tex0 = fc.tex0;
                face.alpha = 0x48; // additive blending, so it glows
                face.depth_test = false;
                const auto corner = [&](float sx, float sy, float u, float v) {
                    kh2::EffectVertex e;
                    e.x = (cx + sx * hw) * cw;
                    e.y = (cy + sy * hh) * cw;
                    e.z = z / static_cast<float>(n) * cw;
                    e.w = cw;
                    e.u = u;
                    e.v = v;
                    e.r = 1.5F;
                    e.g = 1.15F;
                    e.b = 0.7F;
                    e.a = k;
                    return e;
                };
                const kh2::EffectVertex tl = corner(-1, 1, u0, v0), tr = corner(1, 1, u1, v0),
                                        bl = corner(-1, -1, u0, v1), br = corner(1, -1, u1, v1);
                face.triangles = {tl, tr, bl, tr, br, bl};
                faded.push_back(std::move(face));
            }
        }
        if (titles::arranges(w.row)) {
            const std::vector<kh2::EffectDraw> arranged = titles::arranged(*shown, w.row, w.where, w.first);
            khdays::kh2_fx::submit(arranged, 1.0F, w.pages, true);
        } else {
            khdays::kh2_fx::submit(*shown, 1.0F, w.pages, true);
        }
    }
}

// True if the model the title started with is still loaded where it was. If not, the scene is gone (skipped).
bool model_present()
{
    const char *file = nullptr;
    u32 offset = 0, run = 0;
    return playing->file.empty() || (khdays_origin_of_ram(KHDAYS_REF(playing->resource), &file, &offset, &run) &&
                                     playing->file == file && playing->offset == offset);
}

// Called when a 3D list is finished. If the title's model wasn't drawn in it, the title keeps playing until it ends,
// unless the scene is gone or it has gone past its `tail`. Then it is dropped.
void list_closing()
{
    if (playing != nullptr && playing->generation != generation) {
        const titles::Pace &pace = worlds[playing->world()]->row.pace;
        const unsigned now = khdays_link_frame();
        const char *why = playing->done()                                    ? "played out"
                          : !model_present()                                 ? "its model is gone from memory"
                          : titles::gone_too_long(now, playing->drawn, pace) ? "its model has been gone too long"
                                                                             : nullptr;
        if (why != nullptr) {
            if (trace_level() > 0)
                khdays_log("hd title animations: %s ended at frame %u (%s; its model last drawn at frame %u)",
                           worlds[playing->world()]->row.effect.c_str(), now, why, playing->drawn);
            playing.reset();
        } else {
            play();
        }
    }
    ++generation;
}

// The HD World Title Animations setting. A change takes effect from the next title.
bool enabled()
{
    return khdays_hud_setting(KHDAYS_OPT_TITLES) != 0;
}

} // namespace

// Used by textures.c. Says whether a 3D texture (like "mi/ob/BD.z/tex/A@A_pl") belongs to a title that keeps Days' own
// model. Mod replacements for those textures only make sense next to the effect.
//   0: it doesn't
//   1: it does, and the effect loaded
//   2: it does, but the effect failed to load, so the replacement isn't used and Days' own model shows
extern "C" int khdays_hd_title_animations_texture(const char *name)
{
    const char *tex = name != nullptr ? std::strstr(name, "/tex/") : nullptr;
    if (tex == nullptr)
        return 0;
    if (!rows_read)
        read_rows();
    const std::string file(name, tex);
    if (keep_files.count(file) == 0)
        return 0;
    const bool read = std::any_of(worlds.begin(), worlds.end(), [&](const std::unique_ptr<World> &w) {
        return w->row.keep &&
               std::any_of(w->row.models.begin(), w->row.models.end(), [&](const auto &m) { return m.first == file; });
    });
    static std::set<std::string> told;
    if (trace_level() > 0 && told.insert(name).second)
        khdays_log("hd title animations: the texture %s is %s (the switch is %s)", name,
                   read ? "of a title that keeps Days's model: used only with the switch on"
                        : "of a title whose effect was not read: not used",
                   enabled() ? "on" : "off");
    return read ? 1 : 2;
}

// Whether the HD World Title Animations setting is on.
extern "C" int khdays_hd_title_animations_active(void)
{
    return enabled() ? 1 : 0;
}

extern "C" int khdays_hd_title_animations_begin(const void *resource)
{
    const int found = title_of(resource);
    if (found < 0 || !enabled())
        return 0;
    const std::size_t w = static_cast<std::size_t>(found);
    if (playing != nullptr && playing->world() != w)
        playing.reset(); // the previous world's title was still playing
    if (playing == nullptr) {
        static bool hooked = false;
        if (!hooked) {
            khdays_g3d_add_swap_hook(list_closing);
            hooked = true;
        }
        playing = std::make_unique<Playing>();
        for (const std::size_t i : title_rows(w))
            playing->members.emplace_back(*worlds[i], i);
        playing->begin = khdays_link_frame();
        playing->resource = resource;
        const char *file = nullptr;
        u32 offset = 0, run = 0;
        if (khdays_origin_of_ram(KHDAYS_REF(resource), &file, &offset, &run)) {
            playing->file = file;
            playing->offset = offset;
        }
        khdays_log("hd title animations: %s starts at frame %u (%u KH2 ticks per game frame)",
                   worlds[w]->row.effect.c_str(), playing->begin, ticks_per_frame());
    }
    const bool listed = playing->generation == generation; // another model of this title already ran it in this list
    playing->generation = generation;
    playing->drawn = khdays_link_frame();
    // With `keep`, Days' model stays drawn (most of its textures are blank mod ones) next to the effect. Without HD
    // graphics those textures aren't there, so the model is hidden as usual.
    const int drawn = worlds[w]->row.keep && khdays_textures_hd() != 0 ? 0 : 1;
    if (listed)
        return drawn;
    play();
    return drawn;
}
