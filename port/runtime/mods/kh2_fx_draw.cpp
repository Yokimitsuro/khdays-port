// KH2's effects drawn in Days's 3D lists (kh2_fx_draw.h).
#include "kh2_fx_draw.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>

#include "khdays/assets/dds.h"
#include "khdays/assets/image.h"

extern "C" {
#include "../../gfx/g3d.h"
#include "../core/rom.h"
#include "../core/session_log.h"
#include "textures.h"
}

namespace khdays::kh2_fx {

std::vector<std::uint16_t> hd_shared_palettes(const std::vector<const kh2::EffectPicture *> &page)
{
    std::vector<std::uint16_t> also;
    std::vector<const kh2::EffectPicture *> covered;
    for (const kh2::EffectPicture *p : page) {
        bool overlaps = false;
        for (const kh2::EffectPicture *q : covered)
            overlaps =
                overlaps || (p->x < q->x + q->w && q->x < p->x + p->w && p->y < q->y + q->h && q->y < p->y + p->h);
        if (!covered.empty() && !overlaps && p->cbp != page.front()->cbp &&
            std::find(also.begin(), also.end(), p->cbp) == also.end())
            also.push_back(p->cbp);
        if (!overlaps)
            covered.push_back(p);
    }
    return also;
}

int Pages::add(const std::vector<const kh2::EffectBlock *> &blocks, const std::string &hd_stem, int first)
{
    std::map<std::uint16_t, std::uint16_t> palette_of; // tbp -> the cbp of its first picture
    std::map<std::uint16_t, std::vector<const kh2::EffectPicture *>> on_page; // tbp -> its pictures, in order
    for (const kh2::EffectBlock *block : blocks)
        for (const auto &p : block->pictures) {
            pictures_.push_back(&p);
            palette_of.emplace(p.tbp, p.cbp);
            on_page[p.tbp].push_back(&p);
        }
    if (!hd_stem.empty()) {
        int n = first;
        for (const auto &[tbp, cbp] : palette_of)
            hd_.push_back({tbp, cbp, hd_stem + "/-" + std::to_string(n++), hd_shared_palettes(on_page[tbp])});
    }
    return static_cast<int>(palette_of.size());
}

// Shrinks `rgba` by averaging blocks of fx x fy texels, weighted by alpha so edges get no dark fringe. A factor
// that does not divide the picture is lowered until it does.
static void box_shrink(std::vector<std::uint8_t> &rgba, int &width, int &height, int fx, int fy)
{
    while (fx > 1 && width % fx != 0)
        --fx;
    while (fy > 1 && height % fy != 0)
        --fy;
    if (fx <= 1 && fy <= 1)
        return;
    const int w = width / fx, h = height / fy;
    std::vector<std::uint8_t> out(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4U);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double sum[3] = {0, 0, 0}, alpha = 0;
            for (int j = 0; j < fy; ++j)
                for (int i = 0; i < fx; ++i) {
                    const std::uint8_t *p =
                        &rgba[(static_cast<std::size_t>(y * fy + j) * static_cast<std::size_t>(width) +
                               static_cast<std::size_t>(x * fx + i)) *
                              4U];
                    for (int c = 0; c < 3; ++c)
                        sum[c] += static_cast<double>(p[c]) * p[3];
                    alpha += p[3];
                }
            std::uint8_t *o =
                &out[(static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)) * 4U];
            for (int c = 0; c < 3; ++c)
                o[c] = alpha > 0 ? static_cast<std::uint8_t>(sum[c] / alpha + 0.5) : 0;
            o[3] = static_cast<std::uint8_t>(alpha / (fx * fy) + 0.5);
        }
    rgba = std::move(out);
    width = w;
    height = h;
}

int Pages::page(std::uint64_t tex0, bool hd)
{
    const auto key = std::make_pair(tex0, hd);
    if (const auto it = pages_.find(key); it != pages_.end())
        return it->second;
    const int tbp = static_cast<int>(tex0 & 0x3fffu), cbp = static_cast<int>((tex0 >> 37) & 0x3fffu);
    const int width = 1 << ((tex0 >> 26) & 15u), height = 1 << ((tex0 >> 30) & 15u);
    char name[160];
    std::snprintf(name, sizeof(name), "%s@%llx%s", name_.c_str(), static_cast<unsigned long long>(tex0),
                  hd ? "/hd" : "");
    int id = -1;
    for (const HdPage &h : hd_) {
        if (!hd || h.tbp != tbp || (h.cbp != cbp && std::find(h.also.begin(), h.also.end(), cbp) == h.also.end()))
            continue;
        char path[2048];
        const bool dds = khdays_mods_find((h.relative + ".dds").c_str(), path, static_cast<int>(sizeof(path))) != 0;
        if (!dds && !khdays_mods_find((h.relative + ".png").c_str(), path, static_cast<int>(sizeof(path))))
            break;
        try {
            const std::filesystem::path file(std::u8string(reinterpret_cast<const char8_t *>(path)));
            auto t = dds ? khdays::assets::read_dds(file) : khdays::assets::read_image(file);
            // the same view, larger: its fractions name the same places
            if (static_cast<long long>(t.width) * height == static_cast<long long>(t.height) * width) {
                if (const auto s = shrink_.find(static_cast<std::uint16_t>(tbp)); s != shrink_.end())
                    box_shrink(t.rgba, t.width, t.height, s->second.first, s->second.second);
                texels_.push_back(std::make_unique<std::vector<std::uint8_t>>(std::move(t.rgba)));
                id = khdays_textures_add(name, t.width, t.height, texels_.back()->data());
            } else
                khdays_log("kh2 effects: %s is %d x %d, not the shape of its page's %d x %d view: the original drawn",
                           path, t.width, t.height, width, height);
        } catch (const std::exception &e) {
            khdays_log("kh2 effects: %s cannot be read (%s): the original drawn", path, e.what());
        }
        break;
    }
    const bool hd_made = id >= 0;
    if (id < 0) {
        kh2::EffectPage p = kh2::effect_page(pictures_, tex0);
        texels_.push_back(std::make_unique<std::vector<std::uint8_t>>(std::move(p.rgba)));
        id = khdays_textures_add(name, p.width, p.height, texels_.back()->data());
    }
    if (tracing) { // saves each page as drawn (HD or original) to saves/dump/kh2fx/<page>.png
        std::string file = "saves/dump/kh2fx/" + std::string(name) + ".png";
        for (std::size_t i = 17; i < file.size() - 4; ++i) // after "saves/dump/kh2fx/", before ".png"
            if (file[i] == '/' || file[i] == '@' || file[i] == ':' || file[i] == '\\')
                file[i] = '_';
        if (const KhdaysTextureReplacement *r = khdays_textures_replacement(id); r != nullptr)
            khdays_textures_write_png(file.c_str(), reinterpret_cast<const std::uint8_t *>(r->rgba), r->width,
                                      r->height);
    }
    if (tracing)
        khdays_log("kh2 effects: %s page %04x (palette %04x, %d x %d) %s", name_.c_str(), tbp, cbp, width, height,
                   hd_made ? "from its HD picture"
                   : hd    ? "original (no HD picture of this view)"
                           : "original");
    pages_.emplace(key, id);
    return id;
}

void submit(const std::vector<kh2::EffectDraw> &draws, float units, Pages &pages, bool on_top)
{
    const bool hd = khdays_textures_hd() != 0;
    for (const kh2::EffectDraw &d : draws) {
        // not drawn yet: a draw that reads the screen behind it; on top, also the depth-only draws
        if (d.screen || (on_top && d.depth_only))
            continue;
        const int id = d.tex0 != 0 ? pages.page(d.tex0, hd) : -1;
        if (d.tex0 != 0 && id < 0)
            continue; // its picture not made: not drawn as bare colour
        const uint32_t flags = (d.depth_write ? KHDAYS_G3D_EFFECT_DEPTH_WRITE : 0u) |
                               (d.depth_only ? KHDAYS_G3D_EFFECT_DEPTH_ONLY : 0u) |
                               (d.depth_test ? 0u : KHDAYS_G3D_EFFECT_NO_DEPTH_TEST);
        for (std::size_t t = 0; t + 2 < d.triangles.size(); t += 3) {
            KhdaysG3dClipVertex tri[3];
            for (std::size_t k = 0; k < 3; ++k) {
                const kh2::EffectVertex &e = d.triangles[t + k];
                KhdaysG3dClipVertex &o = tri[k];
                o.x = e.x * units; // the effect's camera's clip space back to Days's
                o.y = e.y * units;
                o.z = e.z * units;
                o.w = e.w * units;
                o.r = e.r * 63.0F;
                o.g = e.g * 63.0F;
                o.b = e.b * 63.0F;
                o.a = e.a;
                o.s = e.u * 16384.0F; // the page as a mod model's 1024 x 1024 texture
                o.t = e.v * 16384.0F;
            }
            // its identity from tick to tick: the pictures between two game frames place it between
            const std::size_t n = t / 3;
            khdays_g3d_set_effect_key(d.key, std::uint32_t(n < d.triangle_keys.size() ? d.triangle_keys[n] : n));
            khdays_g3d_effect_polygon(tri, 3, id, d.alpha, on_top ? uint32_t{KHDAYS_G3D_EFFECT_NO_DEPTH_TEST} : flags);
        }
    }
}

} // namespace khdays::kh2_fx
