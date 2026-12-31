// A KH2 effect's draws at a frame, as text (to check the player against KH2's own pictures, and to measure): the
// player's file (a PAX the player has), the block and emitter, the frame, an optional stop frame; a camera looking
// at the effect. Prints each draw: its picture page, blend, depth state, triangle count and first vertex. With
// --extent the camera is none (the effect's own space: world, view and projection identities) and each draw's
// bounds are printed instead: what the port's fitting of an effect to a model is measured on (--moved places it
// 1000 along x, moving 4 along x a frame: a draw near 0 does not follow its place; a trail streams along -x);
// with --vertices every
// corner of each draw follows its line. --survey plays every emitter of every block of the files given for that many
// frames (a repeating one stopped half way; the game's points a weapon swung round) and prints a line for each:
// played (its most objects, the triangles drawn, any not-a-number corner) or refused and why. --pages lists each
// block's pictures and writes each of its pages as a TGA named with the HD picture the port draws in its place (the
// block's own pages in order, numbered on from the last block's; a .dpd -- texcommon.dpd -- read as one bare block):
// an HD picture told apart from the wrong one.
// --hd prints each block's pictures with the number of the remaster's HD picture (-<n>.dds) the port
// takes for it (kh2_effects_fit.h hd_numbers) and how many HD pictures that makes. --hd-pages plays every
// emitter and looks each view it draws up as the port does: its pictures, its HD picture (in <hd dir>, the
// resident ones' in <texcommon hd dir>), that picture's shape; "bad" where the original would be drawn.
//
//   khdays-kh2-effect-dump [--extent [--moved] [--vertices]] <file.pax> <block> <emitter> <frame> [stop frame]
//   khdays-kh2-effect-dump --survey <frames> <file.pax>...
//   khdays-kh2-effect-dump --pages <file.pax | file.dpd> <folder>
//   khdays-kh2-effect-dump --hd <file.pax>
//   khdays-kh2-effect-dump --hd-pages <file.pax> <texcommon.dpd> <hd dir> <texcommon hd dir>
#include "khdays/assets/kh2_effect.h"

#include "../runtime/mods/kh2_effects_fit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace khdays::assets::kh2;

namespace {

EffectMatrix look_at(const float eye[3], const float target[3])
{
    // KH2's y points down: the camera's up is -y (as the research player's)
    float z[3] = {target[0] - eye[0], target[1] - eye[1], target[2] - eye[2]};
    float n = std::sqrt(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    for (float &v : z)
        v /= n;
    const float up[3] = {0, -1, 0};
    float x[3] = {up[1] * z[2] - up[2] * z[1], up[2] * z[0] - up[0] * z[2], up[0] * z[1] - up[1] * z[0]};
    n = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
    for (float &v : x)
        v /= n;
    const float y[3] = {z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]};
    EffectMatrix m{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (int i = 0; i < 3; ++i) {
        m[std::size_t(i * 4 + 0)] = x[i];
        m[std::size_t(i * 4 + 1)] = y[i];
        m[std::size_t(i * 4 + 2)] = z[i];
    }
    for (int j = 0; j < 3; ++j)
        m[std::size_t(12 + j)] = -(eye[0] * m[std::size_t(j)] + eye[1] * m[std::size_t(4 + j)] + eye[2] * m[std::size_t(8 + j)]);
    return m;
}

EffectMatrix perspective(float fovy, float aspect, float near, float far)
{
    const float f = 1.0F / std::tan(fovy / 2);
    EffectMatrix m{};
    m[0] = f / aspect;
    m[5] = f;
    m[10] = far / (far - near);
    m[11] = 1;
    m[14] = -near * far / (far - near);
    return m;
}

EffectCamera looking()
{
    const float eye[3] = {0, -150, -1000}, target[3] = {0, -150, 0};
    EffectCamera cam;
    cam.world = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    cam.view = look_at(eye, target);
    cam.projection = perspective(40.0F * 3.14159265F / 180.0F, 1.0F, 10.0F, 10000.0F);
    return cam;
}

int survey(int frames, int count, char **files)
{
    const EffectCamera cam = looking();
    for (int i = 0; i < count; ++i) {
        std::ifstream in(files[i], std::ios::binary);
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::vector<EffectBlock> blocks;
        try {
            blocks = read_effect(bytes.data(), bytes.size());
        } catch (const std::exception &e) {
            std::printf("%s - - unread %s\n", files[i], e.what());
            continue;
        }
        for (std::size_t b = 0; b < blocks.size(); ++b) {
            auto block = std::make_shared<const EffectBlock>(blocks[b]);
            for (std::size_t e = 0; e < block->emitters.size(); ++e) {
                try {
                    EffectInstance fx(block, e, 3);
                    std::size_t most = 0, triangles = 0, nan = 0;
                    std::vector<EffectDraw> draws;
                    for (int f = 0; f < frames && !fx.done(); ++f) {
                        if (f == frames / 2 && block->emitters[e].repeat)
                            fx.stop();
                        // the game's points: a weapon swung round (its base, its tip), for those that read them
                        const float a = 0.1F * float(f);
                        fx.set_points({{{0, -100, 0}, {}},
                                       {{100 * std::cos(a), -100 + 100 * std::sin(a), 0}, {}}});
                        draws.clear();
                        fx.tick(cam, &draws);
                        most = std::max(most, fx.objects());
                        for (const auto &d : draws) {
                            triangles += d.triangles.size() / 3;
                            for (const auto &v : d.triangles)
                                nan += std::isnan(v.x) || std::isnan(v.y) || std::isnan(v.z) || std::isnan(v.w);
                        }
                    }
                    std::printf("%s %zu %zu played %zu %zu%s%s\n", files[i], b, e, most, triangles,
                                nan ? " nan" : "", fx.done() ? "" : " running");
                } catch (const std::exception &x) {
                    std::printf("%s %zu %zu refused %s\n", files[i], b, e, x.what());
                }
            }
        }
    }
    return 0;
}

// --pages: each block's pictures and its pages as the port numbers their HD pictures (its distinct picture pages in
// order, numbered on from the last block's: runtime/kh2_enemies/shell/files.cpp), each page written to `folder` as
// <block>_<tbp>_<hd number>.tga
int pages(const char *file, const std::string &folder)
{
    std::ifstream in(file, std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string named = file;
    const auto blocks = named.size() > 4 && named.substr(named.size() - 4) == ".dpd"
                            ? std::vector<EffectBlock>{read_effect_block(bytes.data(), bytes.size(), 0)}
                            : read_effect(bytes.data(), bytes.size());
    int first = 0;
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        std::vector<const EffectPicture *> all;
        std::map<std::uint16_t, const EffectPicture *> by_page;
        for (const auto &pic : blocks[b].pictures) {
            all.push_back(&pic);
            by_page.emplace(pic.tbp, &pic);
            std::printf("block %zu picture tbp %04x cbp %04x psm %02x tbw %u at %u,%u size %u x %u\n", b,
                        unsigned(pic.tbp), unsigned(pic.cbp), unsigned(pic.psm), unsigned(pic.tbw), unsigned(pic.x),
                        unsigned(pic.y), unsigned(pic.w), unsigned(pic.h));
        }
        for (const auto &[tbp, pic] : by_page) {
            const bool direct = pic->psm == 0;
            // the page's view: a page (128 x 64, a direct one's 64 x 32), or its picture's when larger
            const auto log2_up = [](unsigned v) {
                std::uint64_t l = 0;
                while ((1u << l) < v)
                    ++l;
                return l;
            };
            const std::uint64_t tw = std::max<std::uint64_t>(direct ? 6 : 7, log2_up(unsigned(pic->x + pic->w))),
                                th = std::max<std::uint64_t>(direct ? 5 : 6, log2_up(unsigned(pic->y + pic->h)));
            const std::uint64_t tex0 = std::uint64_t(tbp) | std::uint64_t(pic->tbw) << 14 | std::uint64_t(pic->psm) << 20 |
                                       tw << 26 | th << 30 | std::uint64_t(pic->cbp) << 37;
            const EffectPage page = effect_page(all, tex0);
            const std::string name = folder + "/" + std::to_string(b) + "_" + std::to_string(tbp) + "_hd" +
                                     std::to_string(first) + ".tga";
            std::printf("block %zu page %04x cbp %04x %d x %d: HD -%d.dds -> %s\n", b, unsigned(tbp), unsigned(pic->cbp),
                        page.width, page.height, first, name.c_str());
            ++first;
            std::ofstream out(name, std::ios::binary);
            std::uint8_t header[18] = {};
            header[2] = 2; // uncompressed true colour
            header[12] = std::uint8_t(page.width), header[13] = std::uint8_t(page.width >> 8);
            header[14] = std::uint8_t(page.height), header[15] = std::uint8_t(page.height >> 8);
            header[16] = 32;
            header[17] = 0x28; // top-left origin, 8 alpha bits
            out.write(reinterpret_cast<const char *>(header), sizeof(header));
            for (std::size_t i = 0; i + 3 < page.rgba.size(); i += 4) {
                const char bgra[4] = {char(page.rgba[i + 2]), char(page.rgba[i + 1]), char(page.rgba[i]),
                                      char(page.rgba[i + 3])};
                out.write(bgra, 4);
            }
        }
    }
    return 0;
}

std::vector<std::uint8_t> read_file(const char *path)
{
    std::ifstream in(path, std::ios::binary);
    return {(std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()};
}

// a DDS's width and height (its header: height at +12, width at +16), 0 when it cannot be read
std::pair<unsigned, unsigned> dds_size(const std::string &path)
{
    const auto d = read_file(path.c_str());
    if (d.size() < 20 || d[0] != 'D' || d[1] != 'D' || d[2] != 'S')
        return {0, 0};
    const auto u32 = [&](std::size_t o) { return unsigned(d[o] | d[o + 1] << 8 | d[o + 2] << 16 | d[o + 3] << 24); };
    return {u32(16), u32(12)};
}

// --hd-pages: every view each emitter draws (as --survey plays it), looked up as the port's Effects::page does: its
// pictures (the block's or the resident ones), its HD picture (kh2_effects_fit.h hd_numbers; the last of the page's
// matching its tbp and cbp) and whether that is there and of the view's shape. A line a view; "bad" what the port
// would draw with its original picture or with none. With a texcommon under recomfx/, Re:COM's resident views at
// KH1's tbps are looked up 0xc00 lower (recom_resident_view).
int hd_pages(const char *file, const char *common_file, const std::string &hd_dir, const std::string &common_hd_dir)
{
    try {
        const auto bytes = read_file(file), common_bytes = read_file(common_file);
        const auto blocks = read_effect(bytes.data(), bytes.size());
        const EffectBlock common = read_effect_block(common_bytes.data(), common_bytes.size(), 0);
        std::vector<const std::vector<EffectPicture> *> all;
        for (const auto &b : blocks)
            all.push_back(&b.pictures);
        const EffectCamera cam = looking();
        int bad = 0;
        for (std::size_t b = 0; b < blocks.size(); ++b) {
            auto block = std::make_shared<const EffectBlock>(blocks[b]);
            std::vector<std::pair<std::uint64_t, std::size_t>> seen; // a view, the emitter first drawing it
            for (std::size_t e = 0; e < block->emitters.size(); ++e) {
                EffectInstance fx(block, e, 3);
                std::vector<EffectDraw> draws;
                for (int f = 0; f < 240 && !fx.done(); ++f) {
                    if (f == 120 && block->emitters[e].repeat)
                        fx.stop();
                    const float a = 0.1F * float(f);
                    fx.set_points({{{0, -100, 0}, {}}, {{100 * std::cos(a), -100 + 100 * std::sin(a), 0}, {}}});
                    draws.clear();
                    fx.tick(cam, &draws);
                    for (const auto &d : draws)
                        if (d.tex0 != 0 && !d.screen &&
                            std::find_if(seen.begin(), seen.end(), [&](const auto &s) { return s.first == d.tex0; }) ==
                                seen.end())
                            seen.emplace_back(d.tex0, e);
                }
            }
            const auto numbers = khdays::kh2_effects::hd_numbers(all, b);
            const auto common_numbers = khdays::kh2_effects::hd_numbers({&common.pictures}, 0);
            // a recomfx/ texcommon: Re:COM's draws at KH1's places looked up at its own, as Effects::page does
            const bool recom = std::string(common_file).find("recomfx/") != std::string::npos;
            for (auto [tex0, e] : seen) {
                if (recom)
                    tex0 = khdays::kh2_effects::recom_resident_view(tex0, all);
                const unsigned tbp = unsigned(tex0 & 0x3fffu), cbp = unsigned((tex0 >> 37) & 0x3fffu);
                const unsigned w = 1u << ((tex0 >> 26) & 15u), h = 1u << ((tex0 >> 30) & 15u);
                const auto has = [&](const std::vector<EffectPicture> &ps) {
                    return std::any_of(ps.begin(), ps.end(), [&](const auto &p) { return p.tbp == tbp; });
                };
                const char *where = has(blocks[b].pictures) ? "file" : has(common.pictures) ? "texcommon" : "none";
                std::string hd;
                for (const auto &n : numbers)
                    if (khdays::kh2_effects::hd_shows(n, tbp, cbp))
                        hd = hd_dir + "/-" + std::to_string(n.number) + ".dds";
                for (const auto &n : common_numbers)
                    if (khdays::kh2_effects::hd_shows(n, tbp, cbp))
                        hd = common_hd_dir + "/-" + std::to_string(n.number) + ".dds";
                const auto [hw, hh] = hd.empty() ? std::pair<unsigned, unsigned>{0, 0} : dds_size(hd);
                const bool shaped = hw != 0 && std::uint64_t(hw) * h == std::uint64_t(hh) * w;
                const bool ok = std::string(where) != "none" && shaped;
                bad += !ok;
                std::printf("%s block %zu emitter %zu: view tbp %04x cbp %04x %ux%u, pictures %s, HD %s %ux%u%s\n",
                            ok ? "ok " : "bad", b, e, tbp, cbp, w, h, where, hd.empty() ? "(none)" : hd.c_str(), hw,
                            hh, hd.empty() ? "" : shaped ? "" : " (not the view's shape)");
            }
        }
        std::printf("%d bad\n", bad);
        return bad != 0;
    } catch (const std::exception &x) {
        std::fprintf(stderr, "%s: %s\n", file, x.what());
        return 2;
    }
}

// --hd: each block's pictures (tbp, cbp, place and size) and the HD picture each page is numbered
int hd(const char *file)
{
    try {
        std::ifstream in(file, std::ios::binary);
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::vector<EffectBlock> blocks;
        try {
            blocks = read_effect(bytes.data(), bytes.size());
        } catch (const std::exception &) { // the resident pictures (texcommon.dpd): one block, as the port reads it
            blocks.push_back(read_effect_block(bytes.data(), bytes.size(), 0));
        }
        std::vector<const std::vector<EffectPicture> *> pictures;
        for (const auto &b : blocks)
            pictures.push_back(&b.pictures);
        int count = 0;
        for (std::size_t b = 0; b < blocks.size(); ++b) {
            for (const auto &p : blocks[b].pictures)
                std::printf("block %zu: picture tbp %04x cbp %04x at %u,%u %ux%u\n", b, p.tbp, p.cbp, p.x, p.y, p.w,
                            p.h);
            for (const auto &n : khdays::kh2_effects::hd_numbers(pictures, b)) {
                std::printf("block %zu: page tbp %04x cbp %04x -> -%d.dds\n", b, n.tbp, n.cbp, n.number);
                count = std::max(count, n.number + 1);
            }
        }
        std::printf("%d HD pictures\n", count);
    } catch (const std::exception &x) {
        std::fprintf(stderr, "%s: %s\n", file, x.what());
        return 1;
    }
    return 0;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc > 3 && std::string(argv[1]) == "--survey")
        return survey(std::atoi(argv[2]), argc - 3, argv + 3);
    if (argc > 3 && std::string(argv[1]) == "--pages")
        return pages(argv[2], argv[3]);
    if (argc == 3 && std::string(argv[1]) == "--hd")
        return hd(argv[2]);
    if (argc == 6 && std::string(argv[1]) == "--hd-pages")
        return hd_pages(argv[2], argv[3], argv[4], argv[5]);
    const bool extent = argc > 1 && std::string(argv[1]) == "--extent";
    if (extent) {
        --argc;
        ++argv;
    }
    const bool moved = extent && argc > 1 && std::string(argv[1]) == "--moved";
    if (moved) {
        --argc;
        ++argv;
    }
    const bool vertices = argc > 1 && std::string(argv[1]) == "--vertices";
    if (vertices) {
        --argc;
        ++argv;
    }
    if (argc < 5) {
        std::fprintf(
            stderr,
            "usage: khdays-kh2-effect-dump [--extent [--moved]] [--vertices] <file.pax> <block> <emitter> <frame> "
            "[stop frame]\n       khdays-kh2-effect-dump --survey <frames> <file.pax>...\n"
            "       khdays-kh2-effect-dump --pages <file.pax | file.dpd> <folder>\n"
            "       khdays-kh2-effect-dump --hd <file.pax>\n"
            "       khdays-kh2-effect-dump --hd-pages <file.pax> <texcommon.dpd> <hd dir> <texcommon hd dir>\n");
        return 2;
    }
    try {
        std::ifstream in(argv[1], std::ios::binary);
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        auto blocks = read_effect(bytes.data(), bytes.size());
        auto block = std::make_shared<const EffectBlock>(blocks.at(std::size_t(std::atoi(argv[2]))));
        EffectInstance fx(block, std::size_t(std::atoi(argv[3])), 3);
        const int frame = std::atoi(argv[4]), stop = argc > 5 ? std::atoi(argv[5]) : -1;
        EffectCamera cam = looking();
        if (extent)
            cam.view = cam.projection = cam.world;
        std::vector<EffectDraw> draws;
        for (int f = 0; f <= frame; ++f) {
            if (f == stop)
                fx.stop();
            draws.clear();
            if (moved)
                cam.world[12] = 1000.0F + 4.0F * float(f); // near x 0: not following its place
            fx.tick(cam, f == frame ? &draws : nullptr);
        }
        std::printf("frame %d: %zu objects, %zu draws%s\n", frame, fx.objects(), draws.size(), fx.done() ? ", done" : "");
        for (const auto &d : draws) {
            if (extent) {
                float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
                for (const auto &t : d.triangles) {
                    const float p[3] = {t.x / t.w, t.y / t.w, t.z / t.w};
                    for (int i = 0; i < 3; ++i) {
                        lo[i] = std::fmin(lo[i], p[i]);
                        hi[i] = std::fmax(hi[i], p[i]);
                    }
                }
                std::printf("tex %04x alpha %02x%s tris %zu x %.3f..%.3f y %.3f..%.3f z %.3f..%.3f\n",
                            unsigned(d.tex0 & 0x3fff), unsigned(d.alpha), d.depth_only ? " depth-only" : "",
                            d.triangles.size() / 3, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
                if (vertices) // its corners in the effect's own frame
                    for (const auto &t : d.triangles)
                        std::printf("  %.3f %.3f %.3f\n", t.x / t.w, t.y / t.w, t.z / t.w);
                continue;
            }
            const auto &v = d.triangles.front();
            std::printf("tex %04x alpha %02x%s%s%s tris %zu first %.4f %.4f %.4f %.4f colour %.3f %.3f %.3f %.3f uv %.4f "
                        "%.4f\n",
                        unsigned(d.tex0 & 0x3fff), unsigned(d.alpha), d.depth_only ? " depth-only" : "",
                        d.depth_write ? " depth-write" : "", d.depth_test ? "" : " no-test", d.triangles.size() / 3, v.x,
                        v.y, v.z, v.w, v.r, v.g, v.b, v.a, v.u, v.v);
            if (vertices)
                for (const auto &c : d.triangles)
                    std::printf("  %.4f %.4f %.4f %.4f colour %.3f %.3f %.3f %.3f uv %.4f %.4f\n", c.x, c.y, c.z, c.w,
                                c.r, c.g, c.b, c.a, c.u, c.v);
        }
    } catch (const std::exception &e) {
        std::fprintf(stderr, "kh2 effect dump: %s\n", e.what());
        return 1;
    }
    return 0;
}
