// The parts of the title code that need neither the game nor an effect: reading kh2fx/titles.txt, placing an effect on
// the screen, and the effect's clock. See hd_title_animations.h.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "khdays/assets/kh2_effect.h"

namespace khdays::hd_title_animations {

namespace kh2 = khdays::assets::kh2;
using Matrix = decltype(kh2::EffectCamera::view);

// Where a title goes on screen. One effect unit covers `sx` by `sy` clip units (times `scale`), and the point
// (midx, midy) of the effect lands on (cx, cy) in clip units. KH2 draws for 4:3, so sx is 3/4 of sy.
struct Look final {
    float scale = 1.3F;
    float sx = 0.00135F, sy = 0.00178F;
    float midx = -12.0F, midy = -116.5F;
    float cx = -0.02F, cy = -0.14F;
};

// How an effect runs. `speed` scales KH2's tick rate, `delay` is the game frames to wait before starting, `skip` is
// how many ticks to run at once when it starts, and `tail` is how many game frames it keeps playing after its model
// stops being drawn (0: until it ends).
struct Pace final {
    float speed = 0.7F;
    float delay = 0.0F;
    float skip = 0.0F;
    float tail = 0.0F;
    float smooth = 1.0F; // 0: no in-between frames (they match triangles by key, which can go wrong)
    float edge = 0.0F;   // > 0: drop triangles whose centre is further than this many half-screens from the middle
    float fade = 0.0F;   // frames to fade out over before `until`
    float until = 0.0F;  // stop drawing after this many game frames, even if the effect isn't over (0: never)
};

// A picture (-<n>.dds) split in two at texture coordinate u. The halves are called `<n>L` and `<n>R`. With `stack`, the
// halves are moved to the same x, so that they sit one above the other once `part` has moved them up and down.
struct Cut final {
    int picture = 0;
    float u = 0.5F;
    bool stack = false;
};

// Picks draws by the page (tbp) they use, not by picture number. KH2's shared pictures (smoke, sparkles and glows from
// texcommon.dpd) aren't pictures of the effect file, so `hide` can't name them. `alpha` is the GS blend byte (0x44 or
// 0x48), -1 for any.
struct HidePage final {
    int tbp = 0;
    int alpha = -1;
    int tris = -1; // triangle count, to tell draws apart when a page is used twice (the purple glow and the sheen)
};

// Draws of a page that move with the pieces of a cut picture, like the sheen over a line of text. They're cut where
// the pieces meet, and each half moves with its piece.
struct Follow final {
    HidePage page;
    int picture = 0;
};

// Pictures moved together by (dx, dy) clip units and scaled around the middle of the area they cover. A name is a
// picture number (`4`) or one piece of a cut picture (`7L`).
struct Part final {
    std::vector<std::string> names;
    float dx = 0.0F, dy = 0.0F, scale = 1.0F;
};

// shrink=<picture>:<x>[:<y>]: makes the HD picture x times narrower and y times lower before drawing it (whole numbers,
// 1 to 8). A picture that is drawn much smaller than it is, like KH2's text, looks blurry or jagged otherwise.
struct Shrink final {
    int picture = 0;
    int x = 1, y = 1;
};

// tint=<page>[+<n>/<of>]:<r>,<g>,<b>[:<from>:<to>]
// Draws a page's draws in another colour: each vertex colour is multiplied by (r, g, b), each 0 to 2 (the GS's limit).
// `+n/of` picks only the n-th draw of the page (counting from 1, in the order the effect draws them), and only while
// exactly `of` of them are on screen. A draw's `key` can't be used for this, because keys change every time the effect
// plays. `from` and `to` are game frames since the title started: the draws only show between them, fading in and out
// over kTintRamp frames. While the page doesn't have `of` draws yet, a windowed tint hides all of them, so a row with
// one tint per draw never shows any of them outside its own window.
constexpr float kTintRamp = 8.0F;
struct Tint final {
    HidePage page;
    int nth = 0, of = 0; // see above. nth 0 means every draw of the page
    float r = 1.0F, g = 1.0F, b = 1.0F;
    float from = 0.0F, to = 1e9F; // the frames it shows in, if windowed
    bool windowed = false;
};

// face=<tex0 hex>: draws a still picture from KH2 (the glowing jack-o'-lantern page) over the middle of KH2's ragged
// black blob (page 0x31c0) as it grows. It fades in at `facefrom` and out by `faceto` (game frames since the title
// started), is `facesize` times the blob's size, and `faceaspect` times as tall.
struct Face final {
    std::uint64_t tex0 = 0;
    float from = 0.0F, in = 12.0F, to = 1e9F, out = 20.0F, size = 0.65F, aspect = 1.0F;
};

// A row of titles.txt: the Days models it replaces (a file and a model in it, or * for the whole file) and the effect
// that replaces them.
struct Row final {
    std::vector<std::pair<std::string, std::string>> models;
    std::string effect; // a file in kh2fx/, like tt_event_101.pax
    std::size_t block = 0;
    bool block_set = false; // the row has a `block` key
    Look look;
    Pace pace;
    Face face;
    std::vector<int> hide; // pictures not drawn (for example an underworld that KH2's title has and Days' doesn't)
    std::vector<HidePage> hide_pages; // pages not drawn, picked by tbp (KH2's shared smoke, sparkles and glows)
    std::vector<Follow> follows;      // pages that move with the pieces of a cut picture
    int unit = -1;                    // picture whose size is the unit for `part`'s dx and dy (-1: clip units)
    std::vector<Cut> cuts;            // pictures split in two (KH2 has one line of text where Days has two)
    std::vector<Part> parts;          // pictures moved
    std::vector<Shrink> shrinks;      // pictures scaled down before drawing
    std::vector<Tint> tints;          // draws drawn in another colour
    bool keep = false; // Days' own model is still drawn (with the mod's replacement textures) next to the effect
};

// Splits a line into words at spaces and tabs.
inline std::vector<std::string> words(const std::string &line)
{
    std::vector<std::string> out;
    std::size_t i = 0;
    while (i < line.size()) {
        i = line.find_first_not_of(" \t\r", i);
        if (i == std::string::npos)
            break;
        const std::size_t j = line.find_first_of(" \t\r", i);
        out.push_back(line.substr(i, j == std::string::npos ? std::string::npos : j - i));
        if (j == std::string::npos)
            break;
        i = j;
    }
    return out;
}

inline std::vector<std::string> split(const std::string &text, char at)
{
    std::vector<std::string> out;
    std::size_t from = 0;
    for (;;) {
        const std::size_t to = text.find(at, from);
        out.push_back(text.substr(from, to == std::string::npos ? std::string::npos : to - from));
        if (to == std::string::npos)
            return out;
        from = to + 1;
    }
}

inline bool number(const std::string &s, float &out)
{
    char *end = nullptr;
    out = static_cast<float>(std::strtod(s.c_str(), &end));
    return !s.empty() && end == s.c_str() + s.size();
}

// hide=3,5: HD pictures not drawn.
inline bool set_hide(Row &r, const std::string &value)
{
    std::vector<int> picture;
    for (const std::string &s : split(value, ',')) {
        float n = 0;
        if (!number(s, n) || n < 0.0F || n != static_cast<float>(static_cast<int>(n)))
            return false;
        picture.push_back(static_cast<int>(n));
    }
    r.hide.insert(r.hide.end(), picture.begin(), picture.end());
    return true;
}

// Parses a picture name: a number, plus L or R for one piece of a cut picture (`7`, `7L`).
inline bool name_of(const std::string &s, int &picture, char &side)
{
    std::size_t digits = 0;
    while (digits < s.size() && s[digits] >= '0' && s[digits] <= '9')
        ++digits;
    side = 0;
    const bool piece = digits + 1 == s.size() && (s[digits] == 'L' || s[digits] == 'R');
    if (digits == 0 || digits > 4 || (digits < s.size() && !piece))
        return false;
    if (piece)
        side = s[digits];
    picture = std::atoi(s.substr(0, digits).c_str());
    return true;
}

// part=<names>[:<dx>[:<dy>[:<scale>]]]: moves and scales pictures together (names joined with +).
inline bool set_part(Row &r, const std::string &value)
{
    const std::vector<std::string> f = split(value, ':');
    Part p;
    if (f.size() > 4)
        return false;
    for (const std::string &name : split(f[0], '+')) {
        int picture = 0;
        char side = 0;
        if (!name_of(name, picture, side))
            return false;
        p.names.push_back(name);
    }
    if ((f.size() > 1 && !number(f[1], p.dx)) || (f.size() > 2 && !number(f[2], p.dy)) ||
        (f.size() > 3 && !number(f[3], p.scale)))
        return false;
    r.parts.push_back(p);
    return true;
}

// cut=<picture>:<u>[:stack]: splits a picture in two at u (0 to 1 across it) into `<picture>L` and `<picture>R`.
inline bool set_cut(Row &r, const std::string &value)
{
    const std::vector<std::string> f = split(value, ':');
    int picture = 0;
    char side = 0;
    Cut c;
    if (f.size() < 2 || f.size() > 3 || !name_of(f[0], picture, side) || side != 0 || !number(f[1], c.u) ||
        c.u <= 0.0F || c.u >= 1.0F || (f.size() == 3 && f[2] != "stack"))
        return false;
    c.picture = picture;
    c.stack = f.size() == 3;
    r.cuts.push_back(c);
    return true;
}

// shrink=<picture>:<x>[:<y>]
inline bool set_shrink(Row &r, const std::string &value)
{
    const std::vector<std::string> f = split(value, ':');
    int picture = 0;
    char side = 0;
    Shrink s;
    float x = 1.0F, y = 1.0F;
    if (f.size() < 2 || f.size() > 3 || !name_of(f[0], picture, side) || side != 0 || !number(f[1], x) ||
        (f.size() == 3 && !number(f[2], y)) || x < 1.0F || x > 8.0F || y < 1.0F || y > 8.0F ||
        x != static_cast<float>(static_cast<int>(x)) || y != static_cast<float>(static_cast<int>(y)))
        return false;
    s.picture = picture;
    s.x = static_cast<int>(x);
    s.y = static_cast<int>(y);
    r.shrinks.push_back(s);
    return true;
}

// A page is <tbp>[/<alpha>][*<triangles>]: where it is in VRAM, the GS blend byte (hex, as KHDAYS_TRACE_TITLES prints
// it), and the triangle count (decimal) for telling apart two draws of the same page.
inline bool page_of(const std::string &text, HidePage &p)
{
    const auto hex = [](const std::string &s, int most, int &to) {
        if (s.empty() || s.size() > 4U)
            return false;
        to = 0;
        for (const char c : s) {
            const int d = c >= '0' && c <= '9'   ? c - '0'
                          : c >= 'a' && c <= 'f' ? c - 'a' + 10
                          : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                 : -1;
            if (d < 0)
                return false;
            to = to * 16 + d;
        }
        return to <= most;
    };
    const std::vector<std::string> n = split(text, '*');
    const std::vector<std::string> f = split(n[0], '/');
    if (n.size() > 2 || f.size() > 2 || !hex(f[0], 0x3FFF, p.tbp) || (f.size() == 2 && !hex(f[1], 0xFF, p.alpha)))
        return false;
    if (n.size() == 2) {
        if (n[1].empty() || n[1].size() > 5U || n[1].find_first_not_of("0123456789") != std::string::npos)
            return false;
        p.tris = std::atoi(n[1].c_str());
    }
    return true;
}

// hide_page=<page>[,...]: pages not drawn.
inline bool set_hide_page(Row &r, const std::string &value)
{
    std::vector<HidePage> pages;
    for (const std::string &item : split(value, ',')) {
        HidePage p;
        if (!page_of(item, p))
            return false;
        pages.push_back(p);
    }
    r.hide_pages.insert(r.hide_pages.end(), pages.begin(), pages.end());
    return true;
}

// face=<tex0 hex>
inline bool set_face(Row &r, const std::string &value)
{
    if (value.empty() || value.size() > 16U || value.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
        return false;
    r.face.tex0 = std::strtoull(value.c_str(), nullptr, 16);
    return r.face.tex0 != 0;
}

// follow=<page>:<picture>: draws of a page that move with a cut picture's pieces (the sheen over text that `cut` and
// `part` have turned into two lines).
inline bool set_follow(Row &r, const std::string &value)
{
    const std::vector<std::string> f = split(value, ':');
    Follow o;
    int picture = 0;
    char side = 0;
    if (f.size() != 2 || !page_of(f[0], o.page) || !name_of(f[1], picture, side) || side != 0)
        return false;
    o.picture = picture;
    r.follows.push_back(o);
    return true;
}

// tint=<page>[+<n>/<of>]:<r>,<g>,<b>[:<from>:<to>]
inline bool set_tint(Row &r, const std::string &value)
{
    const std::vector<std::string> f = split(value, ':');
    if (f.size() != 2 && f.size() != 4)
        return false;
    Tint t;
    const std::vector<std::string> at = split(f[0], '+');
    if (at.size() > 2 || !page_of(at[0], t.page))
        return false;
    if (at.size() == 2) {
        const std::vector<std::string> of = split(at[1], '/');
        float n = 0.0F, m = 0.0F;
        if (of.size() != 2 || !number(of[0], n) || !number(of[1], m) || n < 1.0F || m < n || m > 64.0F ||
            n != std::floor(n) || m != std::floor(m))
            return false;
        t.nth = static_cast<int>(n);
        t.of = static_cast<int>(m);
    }
    const std::vector<std::string> c = split(f[1], ',');
    if (c.size() != 3 || !number(c[0], t.r) || !number(c[1], t.g) || !number(c[2], t.b))
        return false;
    if (t.r < 0.0F || t.g < 0.0F || t.b < 0.0F || t.r > 2.0F || t.g > 2.0F || t.b > 2.0F)
        return false;
    if (f.size() == 4) {
        if (!number(f[2], t.from) || !number(f[3], t.to) || t.from < 0.0F || t.to <= t.from)
            return false;
        t.windowed = true;
    }
    r.tints.push_back(t);
    return true;
}

// unit=<picture>: `part`'s dx and dy are counted in the width and height of this picture, as the effect draws it whole.
inline bool set_unit(Row &r, const std::string &value)
{
    int picture = 0;
    char side = 0;
    if (!name_of(value, picture, side) || side != 0)
        return false;
    r.unit = picture;
    return true;
}

inline bool set_key(Row &r, const std::string &key, float v)
{
    float *to = key == "scale"        ? &r.look.scale
                : key == "sx"         ? &r.look.sx
                : key == "sy"         ? &r.look.sy
                : key == "midx"       ? &r.look.midx
                : key == "midy"       ? &r.look.midy
                : key == "cx"         ? &r.look.cx
                : key == "cy"         ? &r.look.cy
                : key == "speed"      ? &r.pace.speed
                : key == "delay"      ? &r.pace.delay
                : key == "skip"       ? &r.pace.skip
                : key == "tail"       ? &r.pace.tail
                : key == "until"      ? &r.pace.until
                : key == "fade"       ? &r.pace.fade
                : key == "smooth"     ? &r.pace.smooth
                : key == "edge"       ? &r.pace.edge
                : key == "facefrom"   ? &r.face.from
                : key == "facein"     ? &r.face.in
                : key == "faceto"     ? &r.face.to
                : key == "faceout"    ? &r.face.out
                : key == "facesize"   ? &r.face.size
                : key == "faceaspect" ? &r.face.aspect
                                      : nullptr;
    if (key == "block") {
        r.block = v > 0.0F ? static_cast<std::size_t>(v) : 0;
        r.block_set = true;
        return true;
    }
    if (to == nullptr)
        return false;
    *to = v;
    return true;
}

// Reads kh2fx/titles.txt. A row is `<Days file> <model or *> <effect file> [key=value ...]`, and # starts a comment.
// Rows with the same effect are one title spread over several files (the first row's keys apply), unless a row picks a
// different block of the file. Problems are added to `said` and the row is skipped.
inline std::vector<Row> parse(const std::string &text, std::vector<std::string> &said)
{
    std::vector<Row> rows;
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        line.resize(std::min(line.size(), line.find('#')));
        const std::vector<std::string> word = words(line);
        if (word.empty())
            continue;
        if (word.size() < 3) {
            said.push_back("\"" + line + "\" wants Days's file, its title model and KH2's effect");
            continue;
        }
        Row r;
        r.models.emplace_back(word[0], word[1]);
        r.effect = word[2];
        bool ok = true;
        for (std::size_t i = 3; i < word.size() && ok; ++i) {
            const std::size_t eq = word[i].find('=');
            const std::string key = word[i].substr(0, eq);
            const std::string value = eq == std::string::npos ? "" : word[i].substr(eq + 1);
            const float v = static_cast<float>(std::atof(value.c_str()));
            ok = eq != std::string::npos && (key == "hide"        ? set_hide(r, value)
                                             : key == "hide_page" ? set_hide_page(r, value)
                                             : key == "face"      ? set_face(r, value)
                                             : key == "follow"    ? set_follow(r, value)
                                             : key == "tint"      ? set_tint(r, value)
                                             : key == "keep"      ? (r.keep = v != 0.0F, true)
                                             : key == "unit"      ? set_unit(r, value)
                                             : key == "part"      ? set_part(r, value)
                                             : key == "cut"       ? set_cut(r, value)
                                             : key == "shrink"    ? set_shrink(r, value)
                                                                  : set_key(r, key, v));
            if (!ok)
                said.push_back("\"" + word[i] + "\" is not a key=value of a title");
        }
        if (!ok)
            continue;
        bool joined = false;
        for (Row &o : rows)
            if (o.effect == r.effect && (!r.block_set || o.block == r.block)) {
                o.models.push_back(r.models.front());
                joined = true;
                if (word.size() > 3)
                    said.push_back("the keys of \"" + line + "\" are not used: " + r.effect + " is the first row's");
                break;
            }
        if (!joined)
            rows.push_back(std::move(r));
    }
    return rows;
}

// The folder holding an effect's HD pictures: kh2fx/tt_event_101.pax -> kh2fx/tt_event_101 (and the same for KH1's .dpx
// files, like kh2fx/aw_001.dpx -> kh2fx/aw_001).
inline std::string stem(const std::string &effect)
{
    const bool known = effect.size() > 4 && (effect.compare(effect.size() - 4, 4, ".pax") == 0 ||
                                             effect.compare(effect.size() - 4, 4, ".dpx") == 0);
    return "kh2fx/" + (known ? effect.substr(0, effect.size() - 4) : effect);
}

// How many pages the blocks before `which` have. The remaster's -<n>.dds files are numbered through the whole file,
// one block after another.
inline int pages_before(const std::vector<kh2::EffectBlock> &blocks, std::size_t which)
{
    int n = 0;
    for (std::size_t b = 0; b < which && b < blocks.size(); ++b) {
        std::set<std::uint16_t> places;
        for (const auto &p : blocks[b].pictures)
            places.insert(p.tbp);
        n += static_cast<int>(places.size());
    }
    return n;
}

// The distinct page places (tbp) of a block's pictures, lowest first: the order of the remaster's -<n>.dds files.
inline std::vector<std::uint16_t> places(const kh2::EffectBlock &b)
{
    std::set<std::uint16_t> s;
    for (const auto &p : b.pictures)
        s.insert(p.tbp);
    return {s.begin(), s.end()};
}

// The number n of the HD picture (-<n>.dds) for the page at `tbp`, or -1 if there isn't one. `first` is the number of
// the block's first picture.
inline int picture_of(const std::vector<std::uint16_t> &places, std::uint16_t tbp, int first)
{
    const auto it = std::lower_bound(places.begin(), places.end(), tbp);
    return it != places.end() && *it == tbp ? first + static_cast<int>(it - places.begin()) : -1;
}

inline bool arranges(const Row &r)
{
    return !r.hide.empty() || !r.hide_pages.empty() || !r.follows.empty() || !r.cuts.empty() || !r.parts.empty();
}

inline kh2::EffectVertex between(const kh2::EffectVertex &a, const kh2::EffectVertex &b, float t)
{
    kh2::EffectVertex v = a;
    v.x = a.x + (b.x - a.x) * t;
    v.y = a.y + (b.y - a.y) * t;
    v.z = a.z + (b.z - a.z) * t;
    v.w = a.w + (b.w - a.w) * t;
    v.r = a.r + (b.r - a.r) * t;
    v.g = a.g + (b.g - a.g) * t;
    v.b = a.b + (b.b - a.b) * t;
    v.a = a.a + (b.a - a.a) * t;
    v.u = a.u + (b.u - a.u) * t;
    v.v = a.v + (b.v - a.v) * t;
    return v;
}

// The part of a polygon on one side of the line u = at (or x = at if by_x). `left` keeps the side that isn't past it.
inline std::vector<kh2::EffectVertex> clip(const std::vector<kh2::EffectVertex> &poly, float at, bool left, bool by_x)
{
    std::vector<kh2::EffectVertex> out;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        const kh2::EffectVertex &a = poly[i], &b = poly[(i + 1) % poly.size()];
        const float pa = by_x ? a.x : a.u, pb = by_x ? b.x : b.u;
        const float da = left ? at - pa : pa - at, db = left ? at - pb : pb - at; // inside if not below 0
        if (da >= 0.0F)
            out.push_back(a);
        if ((da >= 0.0F) != (db >= 0.0F))
            out.push_back(between(a, b, da / (da - db)));
    }
    return out;
}

// Cuts a draw at `at` (a u, or an x if by_x) into a left and a right piece, cutting any triangle that crosses the line.
// The right piece gets a key of its own. In-between frames match triangles by draw key, so with the same key the right
// triangles would be matched with the left ones and drawn somewhere between the two.
inline void split_draw(const kh2::EffectDraw &d, float at, bool by_x, kh2::EffectDraw &left, kh2::EffectDraw &right)
{
    left = d;
    right = d;
    left.triangles.clear();
    right.triangles.clear();
    left.triangle_keys.clear();
    right.triangle_keys.clear();
    if (right.key != 0)
        right.key ^= 0x9E3779B97F4A7C15ULL;
    const bool keyed = d.triangle_keys.size() * 3 == d.triangles.size();
    for (std::size_t t = 0; t + 2 < d.triangles.size(); t += 3) {
        const std::vector<kh2::EffectVertex> tri = {d.triangles[t], d.triangles[t + 1], d.triangles[t + 2]};
        for (int side = 0; side < 2; ++side) {
            const std::vector<kh2::EffectVertex> poly = clip(tri, at, side == 0, by_x);
            kh2::EffectDraw &to = side == 0 ? left : right;
            for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
                to.triangles.push_back(poly[0]);
                to.triangles.push_back(poly[i]);
                to.triangles.push_back(poly[i + 1]);
                // if the draw has no triangle keys, use the triangle's position instead
                to.triangle_keys.push_back((keyed ? d.triangle_keys[t / 3] : static_cast<std::uint32_t>(t / 3)) * 8U +
                                           static_cast<std::uint32_t>(i));
            }
        }
    }
}

// Cuts a draw at u0 (0 to 1 across its picture). The effect's u can go past 1 (the page repeats, and KH2's text uses
// 1 to 2), so u0 is counted from the whole number that its u starts at.
inline void cut_draw(const kh2::EffectDraw &d, float u0, kh2::EffectDraw &left, kh2::EffectDraw &right)
{
    float lowest = 1e9F;
    for (const kh2::EffectVertex &v : d.triangles)
        lowest = std::min(lowest, v.u);
    split_draw(d, static_cast<float>(static_cast<int>(lowest + 0.001F + 1024.0F)) - 1024.0F + u0, false, left, right);
}

// Whether a draw uses the page (and has its blend and triangle count, if the page gives them).
inline bool on_page(const HidePage &p, const kh2::EffectDraw &d)
{
    return d.tex0 != 0 && p.tbp == static_cast<int>(d.tex0 & 0x3FFFU) && (p.alpha < 0 || p.alpha == d.alpha) &&
           (p.tris < 0 || static_cast<std::size_t>(p.tris) * 3 == d.triangles.size());
}

// Applies the row's tints to `draws` in place. `frame` is the game frames since the title started. This has to run
// before anything removes, cuts or reorders draws, because `+n/of` counts them in the order the effect drew them.
inline void tint_draws(std::vector<kh2::EffectDraw> &draws, const Row &r, float frame)
{
    for (const Tint &t : r.tints) {
        float shown = 1.0F;
        if (t.windowed)
            shown = std::clamp(std::min(frame - t.from, t.to - frame) / kTintRamp, 0.0F, 1.0F);
        const auto on = [&](const kh2::EffectDraw &d) { return on_page(t.page, d); };
        if (t.nth > 0 && std::count_if(draws.begin(), draws.end(), on) != t.of) {
            if (t.windowed)
                for (kh2::EffectDraw &d : draws)
                    if (on(d))
                        for (kh2::EffectVertex &v : d.triangles)
                            v.a = 0.0F;
            continue;
        }
        int seen = 0;
        for (kh2::EffectDraw &d : draws) {
            if (!on(d) || (t.nth > 0 && ++seen != t.nth))
                continue;
            for (kh2::EffectVertex &v : d.triangles) {
                v.r *= t.r;
                v.g *= t.g;
                v.b *= t.b;
                v.a *= shown;
            }
        }
    }
}

// Rearranges what the effect drew in one tick as the row asks: cuts the cut pictures in two (and stacks them), drops
// hidden pictures, moves the pictures `part` moves, and moves what `follow` ties to a cut picture with its pieces.
// The draws are already in clip units, because the camera has put them on the screen.
inline std::vector<kh2::EffectDraw> arranged(const std::vector<kh2::EffectDraw> &draws, const Row &r,
                                             const std::vector<std::uint16_t> &where, int first)
{
    struct Item final {
        kh2::EffectDraw draw;
        int picture;
        char side;  // 'L' or 'R' for a piece of a cut picture, otherwise 0
        int follow; // index of the row's `follow` it belongs to, or -1
    };
    struct Box final {
        float x0 = 1e9F, x1 = -1e9F, y0 = 1e9F, y1 = -1e9F;
        void add(const kh2::EffectDraw &d)
        {
            for (const kh2::EffectVertex &v : d.triangles) {
                x0 = std::min(x0, v.x);
                x1 = std::max(x1, v.x);
                y0 = std::min(y0, v.y);
                y1 = std::max(y1, v.y);
            }
        }
        bool any() const
        {
            return x0 <= x1;
        }
    };
    struct Seen final {
        Box before[2], after[2]; // area each piece covers (left, right): after the cut, and after `part`
    };
    const auto picture = [&](const kh2::EffectDraw &d) {
        return d.tex0 != 0 ? picture_of(where, static_cast<std::uint16_t>(d.tex0 & 0x3FFFU), first) : -1;
    };
    std::vector<Box> whole(r.cuts.size()); // the area of each cut picture before it was cut
    Box unit;                              // the `unit` picture, uncut: its size is what `part` counts in
    const auto named = [](const std::string &name, const Item &it) {
        int n = 0;
        char side = 0;
        return name_of(name, n, side) && n == it.picture && (side == 0 || side == it.side);
    };
    std::vector<Item> items;
    items.reserve(draws.size());
    for (const kh2::EffectDraw &d : draws) {
        const int n = picture(d);
        if (std::find(r.hide.begin(), r.hide.end(), n) != r.hide.end())
            continue;
        if (std::any_of(r.hide_pages.begin(), r.hide_pages.end(), [&d](const HidePage &p) { return on_page(p, d); }))
            continue;
        if (n == r.unit)
            unit.add(d);
        const auto follow =
            std::find_if(r.follows.begin(), r.follows.end(), [&d](const Follow &f) { return on_page(f.page, d); });
        if (follow != r.follows.end()) {
            items.push_back({d, -1, 0, static_cast<int>(follow - r.follows.begin())});
            continue;
        }
        const auto cut = std::find_if(r.cuts.begin(), r.cuts.end(), [n](const Cut &c) { return c.picture == n; });
        if (cut == r.cuts.end()) {
            items.push_back({d, n, 0, -1});
            continue;
        }
        if (cut->stack)
            whole[static_cast<std::size_t>(cut - r.cuts.begin())].add(d);
        kh2::EffectDraw left, right;
        cut_draw(d, cut->u, left, right);
        if (!left.triangles.empty())
            items.push_back({std::move(left), n, 'L', -1});
        if (!right.triangles.empty())
            items.push_back({std::move(right), n, 'R', -1});
    }
    std::vector<Seen> seen(r.cuts.size());
    const auto record = [&](bool after) {
        for (std::size_t c = 0; c < r.cuts.size(); ++c)
            for (const Item &it : items)
                if (it.picture == r.cuts[c].picture && (it.side == 'L' || it.side == 'R'))
                    (after ? seen[c].after : seen[c].before)[it.side == 'R' ? 1 : 0].add(it.draw);
    };
    record(false);
    for (std::size_t c = 0; c < r.cuts.size(); ++c) {
        if (!r.cuts[c].stack || !whole[c].any())
            continue;
        for (int k = 0; k < 2; ++k) { // line each piece's middle up with the whole picture's
            const Box &piece = seen[c].before[k];
            if (!piece.any())
                continue;
            const float to = (whole[c].x0 + whole[c].x1 - piece.x0 - piece.x1) / 2;
            for (Item &it : items)
                if (it.picture == r.cuts[c].picture && it.side == (k == 0 ? 'L' : 'R'))
                    for (kh2::EffectVertex &v : it.draw.triangles)
                        v.x += to;
        }
    }
    // `part`'s dx and dy are in clip units, or in widths and heights of the `unit` picture if there is one
    const float kx = unit.any() ? unit.x1 - unit.x0 : 1.0F, ky = unit.any() ? unit.y1 - unit.y0 : 1.0F;
    for (const Part &p : r.parts) {
        Box reach; // area of everything the part names, this tick
        const auto in_part = [&](const Item &it) {
            return std::any_of(p.names.begin(), p.names.end(), [&](const std::string &n) { return named(n, it); });
        };
        for (const Item &it : items)
            if (in_part(it))
                reach.add(it.draw);
        const float px = (reach.x0 + reach.x1) / 2, py = (reach.y0 + reach.y1) / 2;
        for (Item &it : items)
            if (in_part(it))
                for (kh2::EffectVertex &v : it.draw.triangles) {
                    v.x = px + (v.x - px) * p.scale + p.dx * kx;
                    v.y = py + (v.y - py) * p.scale + p.dy * ky;
                }
    }
    record(true);
    // Draws that follow a cut picture (like a sheen over its text): cut where the pieces meet, and each half
    // moves with its piece.
    std::vector<Item> done;
    done.reserve(items.size() + 2);
    for (Item &it : items) {
        const auto cut = it.follow < 0
                             ? r.cuts.end()
                             : std::find_if(
                                   r.cuts.begin(), r.cuts.end(),
                                   [&](const Cut &c) {
                                       return c.picture == r.follows[static_cast<std::size_t>(it.follow)].picture;
                                   });
        const Seen *s = cut == r.cuts.end() ? nullptr : &seen[static_cast<std::size_t>(cut - r.cuts.begin())];
        if (s == nullptr || !s->before[0].any() || !s->before[1].any()) {
            done.push_back(std::move(it));
            continue;
        }
        kh2::EffectDraw piece[2];
        split_draw(it.draw, (s->before[0].x1 + s->before[1].x0) / 2, true, piece[0], piece[1]);
        for (int k = 0; k < 2; ++k) {
            const Box &b = s->before[k], &a = s->after[k];
            const float sx = b.x1 > b.x0 ? (a.x1 - a.x0) / (b.x1 - b.x0) : 1.0F;
            const float sy = b.y1 > b.y0 ? (a.y1 - a.y0) / (b.y1 - b.y0) : 1.0F;
            for (kh2::EffectVertex &v : piece[k].triangles) {
                v.x = a.x0 + (v.x - b.x0) * sx;
                v.y = a.y0 + (v.y - b.y0) * sy;
            }
            if (!piece[k].triangles.empty())
                done.push_back({std::move(piece[k]), -1, k == 0 ? 'L' : 'R', -1});
        }
    }
    items = std::move(done);
    std::vector<kh2::EffectDraw> out;
    out.reserve(items.size());
    for (Item &it : items)
        out.push_back(std::move(it.draw));
    return out;
}

// Builds the camera that puts effect units on screen (row vectors, view then projection). x around midx goes to cx, and
// y around midy goes to cy (y points down in the effect and up on screen). z lands in the middle of clip space, w is 1.
inline kh2::EffectCamera camera(const Look &l)
{
    const float sx = l.sx * l.scale, sy = l.sy * l.scale;
    kh2::EffectCamera c;
    c.world = c.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    c.projection = {sx, 0, 0, 0, 0, -sy, 0, 0, 0, 0, 0, 0, l.cx - l.midx * sx, l.cy + l.midy * sy, 0, 1};
    return c;
}

// The effect's clock. KH2 runs 60 ticks a second, and a game frame lasts `per_frame` of them.
struct Clock final {
    float owed = 0.0F; // fraction of a tick not yet run
    bool started = false;
    unsigned frame = 0; // game frame of the last update
};

// How many KH2 ticks to run at game frame `now`: the frames since the last update times `per_frame` times `speed`. The
// remainder carries over to the next frame. A frame that has already run gets none (its last draws are shown again),
// and the first frame runs `skip` extra ticks.
inline unsigned ticks_due(Clock &c, unsigned now, unsigned per_frame, const Pace &p)
{
    float raw = 1.0F;
    if (c.started) // (if the frame counter went backwards, it restarted: count one frame)
        raw = static_cast<float>(now >= c.frame ? (now - c.frame) * per_frame : per_frame);
    else
        c.owed = p.skip > 0.0F ? p.skip : 0.0F;
    c.started = true;
    c.frame = now;
    c.owed += raw * (p.speed > 0.05F ? p.speed : 0.05F);
    const unsigned ticks = static_cast<unsigned>(c.owed);
    c.owed -= static_cast<float>(ticks);
    return ticks;
}

// Whether the title has gone without its model for too long (the model was last drawn at game frame `drawn`). A frame
// counter that restarted counts as a new scene.
inline bool gone_too_long(unsigned now, unsigned drawn, const Pace &p)
{
    return p.tail > 0.0F && now - drawn > static_cast<unsigned>(p.tail);
}

// Whether the title is still waiting out its `delay` (game frames counted from the first draw of the model).
inline bool waiting(unsigned now, unsigned begin, const Pace &p)
{
    return p.delay > 0.0F && now - begin < static_cast<unsigned>(p.delay);
}

} // namespace khdays::hd_title_animations
