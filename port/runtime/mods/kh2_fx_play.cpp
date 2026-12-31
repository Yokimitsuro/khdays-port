// What the port's KH2 effects share (kh2_fx_play.h).
#include "kh2_fx_play.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <string_view>

#include "khdays/assets/dds.h"
#include "khdays/assets/image.h"
#include "khdays/assets/kh2_bar.h"
#include "kh2_effects_fit.h"
#include "kh2_fx_draw.h"

extern "C" {
#include "../../gfx/g3d.h"
#include "../core/rom.h"
#include "../core/phases.h"
#include "../core/session_log.h"
#include "../core/window.h"
#include "../scripts/game_link.h"
#include "texture_levels.h"
#include "textures.h"
}

namespace khdays::kh2_fx {

namespace {

constexpr const char *kCommon = "kh2fx/texcommon.dpd"; // KH2's effect/texcommon.dpd: the pictures it keeps resident
// Re:Chain of Memories' (EFFECT/0001/EF0001.EFF from its 0x40-byte header: KH1's twelve pictures, at tbp 0xc00 lower)
constexpr const char *kRecomCommon = "recomfx/texcommon.dpd";
// KINGDOM HEARTS's (texcommon.dpd from its 16-byte header: the same twelve pictures at KH1's own tbp, 0x3600-0x37e0)
constexpr const char *kKh1Common = "kh1fx/texcommon.dpd";
constexpr std::uint32_t kPaxEntry = 0x12; // a BAR's PAX (obj/<weapon>.a.us)

// `relative`'s HD pages' folder: kh2fx/<its name up to the first dot>
std::string stem_of(const std::string &relative)
{
    const auto slash = relative.find_last_of('/');
    const auto dot = relative.find('.', slash == std::string::npos ? 0 : slash + 1);
    return dot == std::string::npos ? relative : relative.substr(0, dot);
}

std::vector<void (*)()> &closing_hooks()
{
    static std::vector<void (*)()> hooks;
    return hooks;
}

void list_closing()
{
    for (auto hook : closing_hooks())
        hook();
}

} // namespace

Matrix multiply(const Matrix &a, const Matrix &b)
{
    Matrix m{};
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) {
            float sum = 0.0F;
            for (int k = 0; k < 4; ++k)
                sum += a[static_cast<std::size_t>(r * 4 + k)] * b[static_cast<std::size_t>(k * 4 + c)];
            m[static_cast<std::size_t>(r * 4 + c)] = sum;
        }
    return m;
}

Matrix inverse_affine(const Matrix &m)
{
    const auto at = [&](int r, int c) { return m[static_cast<std::size_t>(r * 4 + c)]; };
    const float det = at(0, 0) * (at(1, 1) * at(2, 2) - at(1, 2) * at(2, 1)) -
                      at(0, 1) * (at(1, 0) * at(2, 2) - at(1, 2) * at(2, 0)) +
                      at(0, 2) * (at(1, 0) * at(2, 1) - at(1, 1) * at(2, 0));
    Matrix out{};
    if (std::fabs(det) < 1e-12F) {
        out[0] = out[5] = out[10] = out[15] = 1.0F;
        return out;
    }
    const float d = 1.0F / det;
    out[0] = (at(1, 1) * at(2, 2) - at(1, 2) * at(2, 1)) * d;
    out[1] = (at(0, 2) * at(2, 1) - at(0, 1) * at(2, 2)) * d;
    out[2] = (at(0, 1) * at(1, 2) - at(0, 2) * at(1, 1)) * d;
    out[4] = (at(1, 2) * at(2, 0) - at(1, 0) * at(2, 2)) * d;
    out[5] = (at(0, 0) * at(2, 2) - at(0, 2) * at(2, 0)) * d;
    out[6] = (at(0, 2) * at(1, 0) - at(0, 0) * at(1, 2)) * d;
    out[8] = (at(1, 0) * at(2, 1) - at(1, 1) * at(2, 0)) * d;
    out[9] = (at(0, 1) * at(2, 0) - at(0, 0) * at(2, 1)) * d;
    out[10] = (at(0, 0) * at(1, 1) - at(0, 1) * at(1, 0)) * d;
    for (int c = 0; c < 3; ++c)
        out[static_cast<std::size_t>(12 + c)] =
            -(at(3, 0) * out[static_cast<std::size_t>(c)] + at(3, 1) * out[static_cast<std::size_t>(4 + c)] +
              at(3, 2) * out[static_cast<std::size_t>(8 + c)]);
    out[15] = 1.0F;
    return out;
}

bool near_identity(const Matrix &m)
{
    for (int i = 0; i < 16; ++i)
        if (std::fabs(m[static_cast<std::size_t>(i)] - (i % 5 == 0 ? 1.0F : 0.0F)) > 1e-4F)
            return false;
    return true;
}

Place place_now()
{
    float position[16], vector[16], projection[16], base[16], camera[16];
    khdays_g3d_matrices(position, vector, projection);
    Place p;
    std::copy(position, position + 16, p.view.begin());
    std::copy(projection, projection + 16, p.projection.begin());
    if (khdays_g3d_camera_in_projection() != 0 && khdays_g3d_camera(camera)) {
        // Gfx_ApplyBaseTransform (the battle's shots, Obj_RenderModel's draws): the position the model's place in the
        // world, the camera in the projection
        Matrix c;
        std::copy(camera, camera + 16, c.begin());
        p.view = multiply(p.view, c);
        p.projection = multiply(inverse_affine(c), p.projection);
        return p;
    }
    if (khdays_g3d_base(base) == 2 && khdays_g3d_camera(camera) && near_identity(p.view)) {
        Matrix b, c;
        std::copy(base, base + 16, b.begin());
        std::copy(camera, camera + 16, c.begin());
        p.view = multiply(b, c);
        p.projection = multiply(inverse_affine(p.view), p.projection);
    }
    return p;
}

double steps_per_frame()
{
    return khdays_link_frame_seconds() * 30.0;
}

unsigned steps_for(unsigned frames, double &owed, double rate)
{
    owed += static_cast<double>(frames) * steps_per_frame() * rate;
    const double whole = std::floor(owed);
    owed -= whole;
    return static_cast<unsigned>(whole);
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

std::string common_file(const std::string &relative)
{
    if (relative.rfind("recomfx/", 0) == 0)
        return kRecomCommon;
    return relative.rfind("kh1fx/", 0) == 0 ? kKh1Common : kCommon;
}

std::unique_ptr<Effects> Effects::load(const std::string &relative, const char *log, std::string &why, int page_offset)
{
    const auto bytes = read_mod_file(relative.c_str(), why);
    const std::string common_name = common_file(relative);
    const auto common = bytes.empty() ? std::vector<std::uint8_t>{} : read_mod_file(common_name.c_str(), why);
    if (bytes.empty() || common.empty())
        return nullptr;
    try {
        auto e = std::unique_ptr<Effects>(new Effects());
        e->relative_ = relative;
        e->stem_ = stem_of(relative);
        e->page_offset_ = page_offset;
        e->common_file_ = common_name;
        e->log_ = log;
        const std::uint8_t *pax = bytes.data();
        std::size_t size = bytes.size();
        if (kh2::is_bar(pax, size)) {
            const auto entries = kh2::bar_entries(pax, size);
            const auto it = std::find_if(entries.begin(), entries.end(),
                                         [](const kh2::BarEntry &b) { return b.type == kPaxEntry; });
            if (it == entries.end()) {
                why = relative + " has no PAX (a BAR entry of type 0x12): give the KH2 file that holds the effect";
                return nullptr;
            }
            pax = bytes.data() + it->offset;
            size = it->size;
        }
        for (auto &b : kh2::read_effect(pax, size))
            e->blocks_.push_back(std::make_shared<const kh2::EffectBlock>(std::move(b)));
        try {
            e->elements_ = kh2::read_effect_elements(pax, size);
        } catch (const std::exception &x) {
            // its blocks still play by number (the corridor's first); an element named is said missing
            khdays_log("%s: %s's elements cannot be read (%s)", log, relative.c_str(), x.what());
        }
        e->common_ = kh2::read_effect_block(common.data(), common.size(), 0);
        return e;
    } catch (const std::exception &x) {
        why = relative + " cannot be played (" + x.what() + ")";
        return nullptr;
    }
}

int Effects::page(std::size_t block, std::uint64_t tex0, bool hd, bool trace, bool grey)
{
    const auto key = std::make_pair(block, std::make_pair(tex0, (hd ? 1 : 0) | (grey ? 2 : 0)));
    if (const auto it = pages_.find(key); it != pages_.end())
        return it->second;
    std::vector<const std::vector<kh2::EffectPicture> *> file;
    for (const auto &each : blocks_)
        file.push_back(&each->pictures);
    if (common_file_ == kRecomCommon)
        tex0 = khdays::kh2_effects::recom_resident_view(tex0, file);
    const int tbp = static_cast<int>(tex0 & 0x3fffu), cbp = static_cast<int>((tex0 >> 37) & 0x3fffu);
    const int width = 1 << ((tex0 >> 26) & 15u), height = 1 << ((tex0 >> 30) & 15u);
    const kh2::EffectBlock &b = *blocks_.at(block);
    // the HD pages (khdays::kh2_effects::hd_numbers): the file's block's, then the resident ones, numbered apart
    std::vector<std::pair<khdays::kh2_effects::HdNumber, std::string>> hd_pages;
    for (const auto &h : khdays::kh2_effects::hd_numbers(file, block))
        hd_pages.emplace_back(h, stem_ + "/-" + std::to_string(h.number + page_offset_) + ".dds");
    for (const auto &h : khdays::kh2_effects::hd_numbers({&common_.pictures}, 0))
        hd_pages.emplace_back(h, stem_of(common_file_) + "/-" + std::to_string(h.number) + ".dds");
    char name[160];
    std::snprintf(name, sizeof(name), "%s%s@%llx%s%s", stem_.c_str(),
                  block == 0 ? "" : ("#" + std::to_string(block)).c_str(), static_cast<unsigned long long>(tex0),
                  hd ? "/hd" : "", grey ? "/grey" : "");
    int id = -1;
    // a page of more than one HD picture: the last, which KH2 sends over the others (its pictures in their order);
    // an HD picture of several pictures each in its own palette: any of theirs
    const std::string *chosen = nullptr;
    for (const auto &[h, relative] : hd_pages)
        if (hd && khdays::kh2_effects::hd_shows(h, static_cast<unsigned>(tbp), static_cast<unsigned>(cbp)))
            chosen = &relative;
    char path[512];
    bool png = false; // some files' HD pictures are PNGs (N_HB040_BTL's), installed as they are
    if (chosen != nullptr && !khdays_mods_find(chosen->c_str(), path, static_cast<int>(sizeof(path)))) {
        const std::string other = chosen->substr(0, chosen->size() - 4) + ".png";
        png = khdays_mods_find(other.c_str(), path, static_cast<int>(sizeof(path))) != 0;
        if (!png)
            chosen = nullptr;
    }
    // kept as its file holds it, on the card (texture_levels.h; a grey copy made here stays an RGBA one)
    const KhdaysTextureBlocks *levels =
        chosen != nullptr && !png && !grey ? khdays_texture_levels_dds(path, nullptr, 0) : nullptr;
    if (levels != nullptr) {
        if (static_cast<long long>(levels->width) * height == static_cast<long long>(levels->height) * width)
            id = khdays_textures_add_blocks(name, levels, 0, 0);
        else
            khdays_log("%s: %s is %d x %d, not the shape of its page's %d x %d view: the original drawn", log_.c_str(),
                       path, levels->width, levels->height, width, height);
    } else if (chosen != nullptr) {
        try {
            auto t = png ? khdays::assets::read_image(
                               std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(path))))
                         : khdays::assets::read_dds(path);
            // the same view, larger: its fractions name the same places
            if (static_cast<long long>(t.width) * height == static_cast<long long>(t.height) * width) {
                if (grey)
                    khdays::kh2_effects::grey_texels(t.rgba);
                const KhdaysTextureBlocks *one =
                    grey ? nullptr : khdays_texture_levels_rgba(t.rgba.data(), t.width, t.height);
                if (one != nullptr) {
                    id = khdays_textures_add_blocks(name, one, 0, 0);
                } else {
                    texels_.push_back(std::make_unique<std::vector<std::uint8_t>>(std::move(t.rgba)));
                    id = khdays_textures_add(name, t.width, t.height, texels_.back()->data());
                }
            } else
                khdays_log("%s: %s is %d x %d, not the shape of its page's %d x %d view: the original drawn",
                           log_.c_str(), path, t.width, t.height, width, height);
        } catch (const std::exception &e) {
            khdays_log("%s: %s cannot be read (%s): the original drawn", log_.c_str(), path, e.what());
        }
    }
    const bool hd_made = id >= 0;
    if (id < 0) {
        std::vector<const kh2::EffectPicture *> pictures;
        for (const auto &p : b.pictures)
            pictures.push_back(&p);
        for (const auto &p : common_.pictures)
            pictures.push_back(&p);
        kh2::EffectPage p = kh2::effect_page(pictures, tex0);
        if (grey)
            khdays::kh2_effects::grey_texels(p.rgba);
        texels_.push_back(std::make_unique<std::vector<std::uint8_t>>(std::move(p.rgba)));
        id = khdays_textures_add(name, p.width, p.height, texels_.back()->data());
    }
    if (trace)
        khdays_log("%s: page %04x (palette %04x, %d x %d) %s", log_.c_str(), tbp, cbp, width, height,
                   hd_made ? "from its HD picture"
                   : hd    ? "original (no HD picture of this view)"
                           : "original");
    pages_.emplace(key, id);
    return id;
}

namespace {

constexpr unsigned kMostTicks = 1800; // caught up at once: a minute's; one unseen longer goes on from there
constexpr unsigned kRedrawn = 15; // a culled effect's steps between draws that keep its box current (half a second)

// `m`'s inverse (Gauss-Jordan, partial pivots), false if it has none
bool inverse(const Matrix &m, Matrix &out)
{
    double a[4][8];
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 8; ++c)
            a[r][c] = c < 4 ? double(m[std::size_t(r * 4 + c)]) : (c - 4 == r ? 1.0 : 0.0);
    for (int c = 0; c < 4; ++c) {
        int pivot = c;
        for (int r = c + 1; r < 4; ++r)
            if (std::fabs(a[r][c]) > std::fabs(a[pivot][c]))
                pivot = r;
        if (std::fabs(a[pivot][c]) < 1e-30)
            return false;
        std::swap(a[c], a[pivot]);
        const double d = a[c][c];
        for (double &v : a[c])
            v /= d;
        for (int r = 0; r < 4; ++r)
            if (r != c && a[r][c] != 0.0) {
                const double f = a[r][c];
                for (int k = 0; k < 8; ++k)
                    a[r][k] -= f * a[c][k];
            }
    }
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            out[std::size_t(r * 4 + c)] = float(a[r][c + 4]);
    return true;
}

// The box of `draws`' corners in the space `camera.world` places (their clip places through world, view and
// projection taken back), grown a tenth of its size each way; false when there are none.
bool draws_box(const kh2::EffectCamera &camera, const std::vector<kh2::EffectDraw> &draws, Clock &clock)
{
    Matrix back{};
    if (!inverse(multiply(multiply(camera.world, camera.view), camera.projection), back))
        return false;
    // written out (each sum in the order of a row times the matrix): a rain's 50,000 corners a step
    const float *const m = back.data();
    float lx = INFINITY, ly = INFINITY, lz = INFINITY, hx = -INFINITY, hy = -INFINITY, hz = -INFINITY;
    bool any = false;
    for (const kh2::EffectDraw &d : draws)
        for (const kh2::EffectVertex &v : d.triangles) {
            const float w = v.x * m[3] + v.y * m[7] + v.z * m[11] + v.w * m[15];
            if (!(std::fabs(w) > 1e-12F))
                continue;
            const float x = (v.x * m[0] + v.y * m[4] + v.z * m[8] + v.w * m[12]) / w;
            const float y = (v.x * m[1] + v.y * m[5] + v.z * m[9] + v.w * m[13]) / w;
            const float z = (v.x * m[2] + v.y * m[6] + v.z * m[10] + v.w * m[14]) / w;
            lx = x < lx ? x : lx;
            ly = y < ly ? y : ly;
            lz = z < lz ? z : lz;
            hx = x > hx ? x : hx;
            hy = y > hy ? y : hy;
            hz = z > hz ? z : hz;
            any = true;
        }
    if (!any)
        return false;
    const std::array<float, 3> low{lx, ly, lz}, high{hx, hy, hz};
    for (std::size_t c = 0; c < 3; ++c) {
        const float grow = (high[c] - low[c]) * 0.1F;
        clock.low[c] = low[c] - grow;
        clock.high[c] = high[c] + grow;
    }
    return true;
}

// Whether the box may be seen: not wholly past one of the view's sides (as far out as the renderer keeps mod
// polygons, khdays_g3d_mod_cull_sides; outside a model's draw as wide as a 32:9 screen's) nor behind the eye.
bool box_seen(const kh2::EffectCamera &camera, const Clock &clock)
{
    float kx = 5.0F, ky = KHDAYS_G3D_CULL_MARGIN;
    khdays_g3d_mod_cull_sides(&kx, &ky);
    const Matrix m = multiply(multiply(camera.world, camera.view), camera.projection);
    int right = 0, left = 0, up = 0, down = 0, behind = 0;
    for (int i = 0; i < 8; ++i) {
        const float p[3]{(i & 1) ? clock.high[0] : clock.low[0], (i & 2) ? clock.high[1] : clock.low[1],
                         (i & 4) ? clock.high[2] : clock.low[2]};
        float c[4]{};
        for (std::size_t j = 0; j < 4; ++j)
            c[j] = p[0] * m[j] + p[1] * m[4 + j] + p[2] * m[8 + j] + m[12 + j];
        right += c[0] > kx * c[3];
        left += c[0] < -kx * c[3];
        up += c[1] > ky * c[3];
        down += c[1] < -ky * c[3];
        behind += c[3] <= 0.0F;
    }
    return right < 8 && left < 8 && up < 8 && down < 8 && behind < 8;
}

} // namespace

void tick(kh2::EffectInstance &fx, const kh2::EffectCamera &camera, std::vector<kh2::EffectDraw> *draws)
{
    try {
        fx.tick(camera, draws);
    } catch (const std::exception &e) {
        static std::set<std::string> said;
        if (said.insert(e.what()).second)
            khdays_log("kh2 effects: an effect stopped as it played (%s): its file is damaged or uses something the "
                       "port does not read; run the HD tool again",
                       e.what());
        fx.end();
        if (draws != nullptr)
            kh2::recycle_draws(*draws);
    }
}

void advance(kh2::EffectInstance &fx, Clock &clock, const kh2::EffectCamera &camera,
             std::vector<kh2::EffectDraw> &draws)
{
    const KhdaysPhaseScope phase(KHDAYS_PHASE_EFFECT_STEP);
    const unsigned now = khdays_link_frame();
    unsigned ticks = 1; // none this frame: the last step's draws again
    if (clock.started)
        ticks =
            steps_for(now >= clock.frame ? now - clock.frame : 1U, clock.owed, clock.rate); // (or the count anew: one)
    else
        ticks += clock.skip;
    ticks = std::min(ticks, kMostTicks);
    const bool begun = clock.started;
    clock.started = true;
    clock.frame = now;
    if (ticks == 0 && clock.rate != 1.0F && begun) { // slowed (`rate`): between its steps as it is, the camera's now
        kh2::recycle_draws(draws);
        try {
            fx.hold(camera, &draws);
        } catch (const std::exception &) { // (its next step says why)
            kh2::recycle_draws(draws);
        }
        return;
    }
    if (ticks > 0 && clock.cull && clock.bounded && clock.undrawn + ticks < kRedrawn && !box_seen(camera, clock)) {
        kh2::recycle_draws(draws);
        for (unsigned i = 0; i < ticks; ++i)
            tick(fx, camera, nullptr); // out of view: its steps without making its triangles
        clock.undrawn += ticks;
        return;
    }
    for (unsigned i = 0; i < ticks; ++i) {
        const bool last = i + 1 == ticks;
        if (last)
            kh2::recycle_draws(draws);
        tick(fx, camera, last ? &draws : nullptr);
    }
    if (clock.cull && ticks > 0) {
        clock.bounded = draws_box(camera, draws, clock);
        clock.undrawn = 0;
    }
}

void submit(Effects &effects, std::size_t block, const std::vector<kh2::EffectDraw> &draws, float units, bool trace,
            const std::array<float, 3> *colour, float opacity)
{
    const KhdaysPhaseScope phase(KHDAYS_PHASE_EFFECT_SEND);
    const bool hd = khdays_textures_hd() != 0;
    // a triangle wholly past one side of the view (as far out as the renderer keeps mod polygons, as a replacement
    // model's are left out) or behind the eye is not sent: a rain's drops out of view cost the 3D list nothing
    float kx = 5.0F, ky = KHDAYS_G3D_CULL_MARGIN;
    khdays_g3d_mod_cull_sides(&kx, &ky);
    unsigned sent = 0, left_out = 0;
    std::uint64_t last_tex0 = 0; // a rain's thousands of draws of one page: looked up once
    int last_id = -1;
    for (const kh2::EffectDraw &d : draws) {
        // the screen behind as its picture (the 3D drawn the frame before: KHDAYS_G3D_EFFECT_SCREEN), else its page
        if (d.tex0 != 0 && !d.screen && d.tex0 != last_tex0) {
            last_id = effects.page(block, d.tex0, hd, trace, colour != nullptr);
            last_tex0 = d.tex0;
        }
        const int id = d.tex0 != 0 && !d.screen ? last_id : -1;
        if (d.tex0 != 0 && id < 0)
            continue; // its picture not made: not drawn as bare colour
        const float order = draw_order(d, units);
        const uint32_t flags =
            (d.depth_write ? KHDAYS_G3D_EFFECT_DEPTH_WRITE : 0u) | (d.depth_only ? KHDAYS_G3D_EFFECT_DEPTH_ONLY : 0u) |
            (d.depth_test ? 0u : KHDAYS_G3D_EFFECT_NO_DEPTH_TEST) | (d.screen ? KHDAYS_G3D_EFFECT_SCREEN : 0u);
        for (std::size_t t = 0; t + 2 < d.triangles.size(); t += 3) {
            KhdaysG3dClipVertex tri[3];
            for (std::size_t k = 0; k < 3; ++k) {
                const kh2::EffectVertex &e = d.triangles[t + k];
                KhdaysG3dClipVertex &o = tri[k];
                o.x = e.x * units; // the effect camera's clip space back to Days's
                o.y = e.y * units;
                o.z = e.z * units;
                o.w = e.w * units;
                float r = e.r, g = e.g, b = e.b;
                if (colour != nullptr)
                    khdays::kh2_effects::colour_vertex(r, g, b, *colour);
                o.r = r * 63.0F;
                o.g = g * 63.0F;
                o.b = b * 63.0F;
                o.a = e.a * opacity;
                o.s = e.u * 16384.0F;  // the page as a mod model's 1024 x 1024 texture (or the screen, 0..1)
                o.t = e.v * 16384.0F;
            }
            const auto past = [&](auto side) { return side(tri[0]) && side(tri[1]) && side(tri[2]); };
            if (past([&](const KhdaysG3dClipVertex &v) { return v.x > kx * v.w; }) ||
                past([&](const KhdaysG3dClipVertex &v) { return v.x < -kx * v.w; }) ||
                past([&](const KhdaysG3dClipVertex &v) { return v.y > ky * v.w; }) ||
                past([&](const KhdaysG3dClipVertex &v) { return v.y < -ky * v.w; }) ||
                past([&](const KhdaysG3dClipVertex &v) { return v.w <= 0.0F; })) {
                ++left_out;
                continue;
            }
            ++sent;
            // its identity from tick to tick: the pictures between two game frames place it between
            const std::size_t n = t / 3;
            send_triangle(tri, d.key, std::uint32_t(n < d.triangle_keys.size() ? d.triangle_keys[n] : n), id, d.alpha,
                          flags, order);
        }
    }
    send_flush();
    count_sent(effects.relative().c_str(), sent, left_out);
}

void count_sent(const char *who, unsigned sent, unsigned left_out)
{
    if (!khdays_phases_on() || (sent == 0 && left_out == 0))
        return;
    static std::map<std::string, std::pair<unsigned long long, unsigned long long>, std::less<>> counts;
    static unsigned since = 0;
    const unsigned now = khdays_link_frame();
    if (counts.empty())
        since = now;
    auto it = counts.find(std::string_view(who));
    if (it == counts.end())
        it = counts.emplace(who, std::pair<unsigned long long, unsigned long long>{}).first;
    it->second.first += sent;
    it->second.second += left_out;
    if (now - since < 60U)
        return;
    std::vector<std::pair<std::string, std::pair<unsigned long long, unsigned long long>>> all(counts.begin(),
                                                                                               counts.end());
    std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.second.first > b.second.first; });
    std::string line;
    const double frames = double(now - since);
    for (std::size_t i = 0; i < all.size() && i < 8; ++i) {
        char part[200];
        std::snprintf(part, sizeof(part), "%s%s %.0f (%.0f off the view)", i ? ", " : "", all[i].first.c_str(),
                      double(all[i].second.first) / frames, double(all[i].second.second) / frames);
        line += part;
    }
    khdays_log("profile: triangles sent to the 3D list a game frame over the last %u: %s", now - since, line.c_str());
    counts.clear();
}

void on_list_closing(void (*hook)())
{
    auto &hooks = closing_hooks();
    if (std::find(hooks.begin(), hooks.end(), hook) != hooks.end())
        return;
    if (hooks.empty())
        khdays_g3d_add_swap_hook(list_closing);
    hooks.push_back(hook);
}

} // namespace khdays::kh2_fx
