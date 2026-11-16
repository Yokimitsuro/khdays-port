// KH2's effects in place of Days's effect models (runtime/mods/kh2_effects_fit.h): a model's settings file read and
// its problems said; the effect's units (KH2's centimetres as Days's metres, times the model's and the camera's
// scale) and its camera -- at the model's place, facing the viewer, KH2's up the screen's up, its clip space back in
// Days's units; and a PAX's elements, each its block and emitter (assets kh2_effect.h), on a made-up effect.
#include "../runtime/mods/kh2_effects_fit.h"
#include "kh2_effect_made_up.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

using namespace khdays::kh2_effects;
using khdays_test::made_up;

namespace {

void expect(bool test, const char *why)
{
    if (!test)
        throw std::runtime_error(why);
}

bool near(float a, float b)
{
    return std::fabs(a - b) < 1e-4F * std::fmax(1.0F, std::fabs(b));
}

// A point of the effect through its camera, back in Days's clip space (x `units`, as submit() gives it).
std::array<float, 4> through(const kh2::EffectCamera &c, float units, float x, float y, float z)
{
    std::array<float, 4> p{x, y, z, 1};
    for (const Matrix *m : {&c.world, &c.view, &c.projection}) {
        std::array<float, 4> q{};
        for (std::size_t k = 0; k < 4; ++k)
            for (std::size_t r = 0; r < 4; ++r)
                q[k] += p[r] * (*m)[r * 4 + k];
        p = q;
    }
    for (float &v : p)
        v *= units;
    return p;
}

void settings()
{
    std::vector<std::string> problems;
    const Settings s = read_settings("# the keyblade's hits\nswitch kh2_models\npax kh2fx/W_EX010.a.us\n"
                                     "ro_w00600_hit00 1   # a hit\nro_w00600_hit01 2\nscale 1.5\n",
                                     problems);
    expect(problems.empty(), "a good file has no problems");
    expect(s.pax == "kh2fx/W_EX010.a.us" && s.setting == "kh2_models" && near(s.scale, 1.5F), "pax, switch, scale");
    expect(s.elements.size() == 2 && s.elements.at("ro_w00600_hit00") == 1 && s.elements.at("ro_w00600_hit01") == 2,
           "each animation its element");
    problems.clear();
    const Settings bad = read_settings("ro_w00600_hit00 one\nscale -1\nlonely\n", problems);
    expect(problems.size() == 4, "a bad element, scale, a line of one word, and no pax line");
    expect(bad.elements.empty() && near(bad.scale, 1.0F), "the bad lines are left out");
    expect(problems.back().find("pax") != std::string::npos, "the missing pax said");
    // a weapon's swing trail: its element and the weapon models it follows
    problems.clear();
    const Settings trail = read_settings("pax kh2fx/W_EX010.a.us\ntrail 4\nweapon ba/ch/ro/w_.p2#0/mdl/ro_w00600\n"
                                         "weapon ba/ch/ro/w_.p2#21/mdl/ro_w13600\n",
                                         problems);
    expect(problems.empty() && trail.trail == 4 && trail.elements.empty(), "a trail's element");
    expect(trail.weapons.size() == 2 && trail.weapons[0].model == "ba/ch/ro/w_.p2#0/mdl/ro_w00600" &&
               trail.weapons[1].model == "ba/ch/ro/w_.p2#21/mdl/ro_w13600" && trail.weapons[0].pax.empty() &&
               trail.weapons[0].element == -1,
           "its weapons, in order");
    // each weapon its own PAX and element, or none
    problems.clear();
    const Settings each = read_settings("pax kh2fx/W_EX010.a.us\nef_bghit00 3\n"
                                        "weapon ba/ch/ro/w_.p2#21/mdl/ro_w13600 kh2fx/W_EX010_10.a.us\n"
                                        "weapon ba/ch/ro/w_.p2#22/mdl/ro_w15600 kh2fx/W_EX010_W0.a.us 2\n"
                                        "weapon ba/ch/ro/w_.p2#27/mdl/ro_w9999b none\n",
                                        problems);
    expect(problems.empty() && each.weapons.size() == 3, "weapons with their own PAX");
    expect(each.weapons[0].pax == "kh2fx/W_EX010_10.a.us" && each.weapons[0].element == -1 &&
               each.weapons[1].pax == "kh2fx/W_EX010_W0.a.us" && each.weapons[1].element == 2 &&
               each.weapons[2].pax == "none",
           "a weapon's PAX, element, or none");
    problems.clear();
    read_settings("pax kh2fx/W_EX010.a.us\nef_bghit00 3\nweapon a b two\nweapon a b 1 tra_a extra\n", problems);
    expect(problems.size() == 2, "a weapon's bad element and a line too long said");
    problems.clear();
    // the two-keyblade Roxas: a trail model holding both keyblades' trails, each its own shape; a hit model holding
    // both keyblades' hits, each animation its own PAX
    const Settings dual = read_settings("pax kh2fx/W_EX010_10.a.us\ntrail 4\n"
                                        "weapon ba/ch/r2/w_.p2#0/mdl/ro_w13600 kh2fx/W_EX010_10.a.us 4 tra_b\n"
                                        "weapon ba/ch/r2/w_.p2#80/mdl/ro_w14600 kh2fx/W_EX010_20.a.us 4 tra_a\n"
                                        "ro_w14600_hit00 1 kh2fx/W_EX010_20.a.us\nro_w13600_hit00 1\n",
                                        problems);
    expect(problems.empty() && dual.weapons.size() == 2 && dual.weapons[0].shape == "tra_b" &&
               dual.weapons[1].shape == "tra_a" && dual.weapons[1].element == 4,
           "each weapon's trail shape");
    expect(dual.elements.at("ro_w14600_hit00") == 1 && dual.paxes.at("ro_w14600_hit00") == "kh2fx/W_EX010_20.a.us" &&
               dual.paxes.count("ro_w13600_hit00") == 0,
           "an animation's own PAX");
    problems.clear();
    // the game's other keyblades (no KH2 model): the summon and wall hit of W_EX010; their names matched by pattern
    const Settings other = read_settings("pax kh2fx/W_EX010.a.us\nef_kba00 0\nweapon ba/ch/ro/w_.p2#0/mdl/ro_w00600\n"
                                         "otherwise ba/ch/ro/w_.p2#*/mdl/ro_w?????\n",
                                         problems);
    expect(problems.empty() && other.others.size() == 1 && other.others[0].pax.empty() && other.others[0].element == -1,
           "an otherwise line");
    const std::string keyblade = other.others[0].model;
    expect(matches(keyblade, "ba/ch/ro/w_.p2#5/mdl/ro_w03100") && matches(keyblade, "ba/ch/ro/w_.p2#27/mdl/ro_w9999b"),
           "the game's keyblades matched");
    expect(!matches(keyblade, "ba/ch/ro/w_.p2#45/mdl/ro_w03100_trace") &&
               !matches(keyblade, "ba/ch/ro/w_.p2#160/mdl/ro_w00600_hit") &&
               !matches(keyblade, "ba/ch/r2/w_.p2#0/mdl/ro_w13600"),
           "their trails, hits and another character's not");
    expect(matches("a*", "a") && matches("*b*", "abc") && !matches("a?", "a") && matches("*", ""), "patterns");
    problems.clear();
    const Settings any = read_settings("pax kh2fx/W_EX010.a.us\nef_bghit00 3\notherwise *\n", problems);
    expect(problems.empty() && any.others.size() == 1 && any.others[0].model == "*" &&
               matches(any.others[0].model, "ba/ch/ax/w_.p2#0/mdl/ax_w00"),
           "otherwise *: any weapon");
    read_settings("pax kh2fx/W_EX010.a.us\nef_kba00 0\notherwise x none\notherwise x y z\n", problems);
    expect(problems.size() == 2, "an otherwise line with none, and its bad element, said");
    problems.clear();
    read_settings("pax kh2fx/W_EX010.a.us\nro_w14600_hit00 one kh2fx/W_EX010_20.a.us\n", problems);
    expect(problems.size() == 1 && problems[0].find("<pax>") != std::string::npos, "an animation's bad element said");
    problems.clear();
    read_settings("pax kh2fx/W_EX010.a.us\ntrail 4\n", problems);
    expect(problems.size() == 1 && problems[0].find("weapon") != std::string::npos, "a trail with no weapon said");
    problems.clear();
    const Settings no_trail = read_settings("pax kh2fx/W_EX010.a.us\ntrail four\n", problems);
    expect(problems.size() == 1 && no_trail.trail == -1, "a bad trail line said and left out");
    problems.clear();
    // an item's use: element 0 at once and one more 15 steps later, on the world's axes
    const Settings item =
        read_settings("pax kh2fx/00effect.bar\nworld\nef_item_01 0\nef_item_01 1 after 15\nef_item_02 0\n", problems);
    expect(problems.empty() && item.world && item.elements.at("ef_item_01") == 0 && item.later.size() == 1 &&
               item.later.at("ef_item_01").size() == 1 && item.later.at("ef_item_01")[0].element == 1 &&
               item.later.at("ef_item_01")[0].after == 15 && item.elements.at("ef_item_02") == 0,
           "world, and an animation's later element");
    read_settings("pax kh2fx/00effect.bar\nef_item_01 1 after soon\n", problems);
    expect(problems.size() == 1 && problems[0].find("after <steps>") != std::string::npos, "a bad later line said");
    problems.clear();
    const Settings lifted = read_settings(
        "pax kh2fx/00effect.bar\nlift 0 87.5\nef_item_01 0\nunless ba/ef/i.p.z/mdl/ef_item\nlift 1 high\n", problems);
    expect(problems.size() == 1 && problems[0].find("lift <element> <cm>") != std::string::npos &&
               lifted.lift.size() == 1 && near(lifted.lift.at(0), 87.5F) && lifted.unless.size() == 1 &&
               lifted.unless[0] == "ba/ef/i.p.z/mdl/ef_item" && lifted.elements.at("ef_item_01") == 0,
           "an element's lift, a model to give way to, and a bad lift said");
}

// The camera of an effect on a weapon: its world in KH2's centimetres lands where the game's camera puts the same
// place, and its view keeps centimetres (a sprite laid out in the view keeps KH2's size), y down as KH2's.
void weapon_view()
{
    const auto row = [](const std::array<float, 4> &v, const Matrix &m) {
        std::array<float, 4> r{};
        for (std::size_t k = 0; k < 4; ++k)
            for (std::size_t i = 0; i < 4; ++i)
                r[k] += v[i] * m[i * 4 + k];
        return r;
    };
    const float c = std::cos(0.5F), s = std::sin(0.5F), units = 0.004F;
    const Matrix cam{c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0.3F, -1.2F, -5.0F, 1}; // turned about y, moved
    const Matrix projection{1.5F, 0, 0, 0, 0, 2, 0, 0, 0, 0, -1, -1, 0, 0, -0.2F, 0};
    const kh2::EffectCamera wc = weapon_camera(cam, projection, units);
    const std::array<float, 4> e{40, -25, 70, 1}; // a place in the effect's world, centimetres
    const auto through_effect = row(row(row(e, wc.world), wc.view), wc.projection);
    const auto through_game = row(row({e[0] * units, e[1] * units, e[2] * units, 1}, cam), projection);
    for (std::size_t k = 0; k < 4; ++k)
        expect(near(through_effect[k], through_game[k]), "the effect's world where the game's camera puts it");
    for (std::size_t r = 0; r < 3; ++r) {
        const float n = std::sqrt(wc.view[r * 4] * wc.view[r * 4] + wc.view[r * 4 + 1] * wc.view[r * 4 + 1] +
                                  wc.view[r * 4 + 2] * wc.view[r * 4 + 2]);
        expect(near(n, 1.0F), "the view keeps centimetres");
    }
    const auto origin = row({0, 0, 0, 1}, wc.view);
    const auto above = row({0, 100, 0, 1}, wc.view); // a metre up the game's world, the camera upright
    expect(above[1] < origin[1] && near(origin[1] - above[1], 100.0F), "KH2's view y points down, in centimetres");
}

// The remaster's HD pictures' numbers (hd_numbers) for KH2's own layouts: W_EX010_P0's first block (two pictures
// sent to tbp 0x3020, over the same place) and second; W_EX010_W0's; texcommon's page of four pictures side by side.
void hd_pictures()
{
    const auto picture = [](std::uint16_t tbp, std::uint16_t cbp, std::uint16_t x, std::uint16_t y, std::uint16_t w,
                            std::uint16_t h) {
        kh2::EffectPicture p{};
        p.tbp = tbp;
        p.cbp = cbp;
        p.x = x;
        p.y = y;
        p.w = w;
        p.h = h;
        return p;
    };
    const std::vector<kh2::EffectPicture> p0_first{
        picture(0x3020, 0x3e04, 0, 0, 64, 64),   picture(0x3080, 0x3e0c, 0, 0, 128, 64),
        picture(0x30a0, 0x3e10, 0, 0, 128, 64),  picture(0x3000, 0x3e00, 0, 0, 128, 64),
        picture(0x3040, 0x3e08, 0, 0, 128, 128), picture(0x3020, 0x3e04, 0, 0, 64, 64)};
    const std::vector<kh2::EffectPicture> p0_second{picture(0x3000, 0x3e00, 0, 0, 128, 64)};
    const auto first = hd_numbers({&p0_first, &p0_second}, 0), second = hd_numbers({&p0_first, &p0_second}, 1);
    expect(first.size() == 6 && second.size() == 1, "W_EX010_P0: seven HD pictures, six in its first block");
    const struct {
        int tbp, number;
    } want[6]{{0x3000, 0}, {0x3020, 1}, {0x3020, 2}, {0x3040, 3}, {0x3080, 4}, {0x30a0, 5}};
    for (std::size_t i = 0; i < 6 && i < first.size(); ++i)
        expect(first[i].tbp == want[i].tbp && first[i].number == want[i].number, "W_EX010_P0's first block");
    expect(!second.empty() && second[0].tbp == 0x3000 && second[0].number == 6, "its second block numbered on");
    const std::vector<kh2::EffectPicture> w0_first{picture(0x3000, 0x3e04, 0, 0, 128, 128),
                                                   picture(0x3040, 0x3e00, 0, 0, 64, 32)};
    const auto w0 = hd_numbers({&w0_first, &p0_second}, 1);
    expect(w0.size() == 1 && w0[0].number == 2, "W_EX010_W0's second block: its third HD picture");
    const std::vector<kh2::EffectPicture> common{
        picture(0x2a00, 0x2e34, 0, 0, 256, 448), picture(0x2c40, 0x2e00, 0, 0, 32, 32),
        picture(0x2c40, 0x2e08, 32, 0, 32, 64),  picture(0x2c40, 0x2e10, 0, 32, 32, 32),
        picture(0x2c40, 0x2e14, 64, 0, 64, 64),  picture(0x2c60, 0x2e04, 0, 0, 64, 64)};
    const auto c = hd_numbers({&common}, 0);
    expect(c.size() == 3 && c[1].tbp == 0x2c40 && c[2].number == 2, "texcommon: a page of four pictures one");
    // its HD picture has each of the four in its own palette: a view through any of them is that HD picture's
    expect(c.size() == 3 && c[1].cbps.size() == 4 && hd_shows(c[1], 0x2c40, 0x2e10) && hd_shows(c[1], 0x2c40, 0x2e00) &&
               !hd_shows(c[1], 0x2c40, 0x2e04) && !hd_shows(c[1], 0x2c60, 0x2e10) && hd_shows(c[2], 0x2c60, 0x2e04),
           "texcommon: a page's pictures' palettes");
}

void camera()
{
    // a model 2 units from the viewer, 0.5 to its right, at half size, turned a quarter about y: its turn is not
    // taken (the effect faces the viewer as the model's billboards do), its size is
    Matrix view{0, 0, -0.5F, 0, 0, 0.5F, 0, 0, 0.5F, 0, 0, 0, 0.5F, 0, -2, 1};
    const Matrix projection{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, -0.2F, 0}; // looking down -z, w = -z
    const float units = effect_units(view, 2.0F);
    expect(near(units, kDaysPerKh2 * 2.0F * 0.5F), "KH2's cm as Days's units, times the scale and the model's size");
    const kh2::EffectCamera c = facing_camera(view, projection, units);
    const auto at = through(c, units, 0, 0, 0);
    expect(near(at[0] / at[3], 0.25F) && near(at[1] / at[3], 0.0F), "the effect's origin is the model's place");
    // 100 KH2 units up (its y points down) is 100 x units up the screen, as far from the viewer
    const auto up = through(c, units, 0, -100, 0);
    expect(near(up[3], at[3]) && near(up[1] / up[3] - at[1] / at[3], 100.0F * units / 2.0F), "KH2's up the screen's");
    // its front (+z) toward the viewer: nearer, so w (the distance) smaller
    const auto front = through(c, units, 0, 0, 100);
    expect(front[3] < at[3] && near(at[3] - front[3], 100.0F * units), "its front toward the viewer");
    const auto side = through(c, units, 100, 0, 0);
    expect(near(side[3], at[3]) && near(std::fabs(side[0] / side[3] - at[0] / at[3]), 100.0F * units / 2.0F),
           "across the screen at its size");
}

void object()
{
    // KH2's object frame on the same model at scale 2: a model unit a KH2 metre, its turn taken; KH2's 119 cm up (its y
    // down) 1.19 of the model's units (half size: 0.595 x 2) up the view, KH2's x the model's -x
    const Matrix view{0, 0, -0.5F, 0, 0, 0.5F, 0, 0, 0.5F, 0, 0, 0, 0.5F, 0, -2, 1};
    float metre = 0.0F;
    const Matrix f = object_frame(view, 2.0F, metre);
    expect(near(metre, 1.0F), "the frame's units: the model's size times the scale");
    const auto through_frame = [&](float x, float y, float z, std::size_t k) {
        return x * f[k] + y * f[4 + k] + z * f[8 + k] + f[12 + k];
    };
    expect(near(through_frame(0, -1.19F, 0, 0), 0.5F) && near(through_frame(0, -1.19F, 0, 1), 1.19F) &&
               near(through_frame(0, -1.19F, 0, 2), -2.0F),
           "KH2's up the model's up, at its place");
    expect(near(through_frame(1, 0, 0, 2) - f[14], 1.0F) && near(through_frame(0, 0, 1, 0) - f[12], 1.0F),
           "KH2's x the model's -x, its z the model's z");
}

void world()
{
    // the same model under a camera turned a quarter about y: the frame's axes the world's in the view (KH2's x and y
    // turned to Days's), not the model's turn, at the model's place and size
    const Matrix view{0, 0, -0.5F, 0, 0, 0.5F, 0, 0, 0.5F, 0, 0, 0, 0.5F, 0, -2, 1};
    const Matrix camera{0, 0, -1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 3, 4, 5, 1};
    float metre = 0.0F;
    const Matrix f = world_frame(view, camera, 2.0F, metre);
    expect(near(metre, 1.0F), "the frame's units: the model's size times the scale");
    expect(near(f[0], 0.0F) && near(f[2], 1.0F) && near(f[5], -1.0F) && near(f[8], 1.0F) && near(f[10], 0.0F),
           "KH2's x the world's -x, its y the world's down, its z the world's z, in the view");
    expect(near(f[12], 0.5F) && near(f[13], 0.0F) && near(f[14], -2.0F) && near(f[15], 1.0F), "at the model's place");
}

void elements()
{
    // the made-up PAX's block moved behind a directory of two elements: block 0's emitter 0, twice
    const std::vector<std::uint8_t> one = made_up(0, 0, false);
    std::vector<std::uint8_t> pax(one.begin(), one.begin() + 0x10);
    const auto put32 = [&](std::uint32_t v) {
        for (int k = 0; k < 4; ++k)
            pax.push_back(static_cast<std::uint8_t>(v >> (8 * k)));
    };
    const std::uint32_t block_at = 0x100;
    put32(0x82);
    put32(0);
    put32(0);
    put32(2);
    for (int e = 0; e < 2; ++e) {
        put32(block_at - 0x10);
        put32(0);
        for (int k = 0; k < 6; ++k)
            put32(0);
    }
    put32(1);
    put32(block_at - 0x10);
    pax.resize(block_at, 0);
    pax.insert(pax.end(), one.begin() + 0x40, one.end());
    std::uint32_t dir = 0x10;
    std::memcpy(pax.data() + 0xc, &dir, 4);
    const auto found = kh2::read_effect_elements(pax.data(), pax.size());
    expect(found.size() == 2 && found[0].block == 0 && found[0].emitter == 0 && found[1].block == 0,
           "each element its block and emitter");
    expect(kh2::read_effect(pax.data(), pax.size()).size() == 1, "the block read as before");
    // an element naming no block is refused, naming it
    std::uint32_t wrong = 0x40;
    std::memcpy(pax.data() + 0x20, &wrong, 4);
    bool refused = false;
    try {
        kh2::read_effect_elements(pax.data(), pax.size());
    } catch (const std::exception &e) {
        refused = std::string(e.what()).find("element 0") != std::string::npos;
    }
    expect(refused, "an element of no block refused");
}

// A PAX with its header's table: one record (ryj::PAX::ELEM, 80 bytes from +0x10) for its one element, a trail on
// two bones' points.
void element_records()
{
    const std::vector<std::uint8_t> one = made_up(0, 0, false);
    const std::uint32_t dir = 0x60, block_at = 0x200;
    std::vector<std::uint8_t> pax(dir, 0);
    std::memcpy(pax.data(), "PAX_", 4);
    const auto set = [&](std::size_t at, const auto v) { std::memcpy(pax.data() + at, &v, sizeof v); };
    set(4, dir);
    set(8, std::uint32_t{1});
    set(0xc, dir);
    const std::size_t r = 0x10;
    set(r, std::uint16_t{0});        // No: the directory's element 0
    set(r + 2, std::uint16_t{10});   // Id
    set(r + 6, std::uint16_t{2});    // BoneId
    set(r + 0x10, 0x10801U);         // Flag: points from bones
    set(r + 0x1c, 1.5F);             // Translate.x
    set(r + 0x28, -2.5F);            // Rotate.x
    set(r + 0x34, 2.0F);             // Scale.x
    set(r + 0x40, std::uint16_t{2}); // BonePos A
    set(r + 0x42, std::uint16_t{3}); // BonePos B
    set(r + 0x44, -0.65F);           // RatioA
    set(r + 0x48, -3.7F);            // RatioB
    pax[r + 0x4c] = 1;               // Adjust
    const auto put32 = [&](std::uint32_t v) {
        for (int k = 0; k < 4; ++k)
            pax.push_back(static_cast<std::uint8_t>(v >> (8 * k)));
    };
    put32(0x82);
    put32(0);
    put32(0);
    put32(1);
    put32(block_at - dir);
    put32(0);
    for (int k = 0; k < 6; ++k)
        put32(0);
    put32(1);
    put32(block_at - dir);
    pax.resize(block_at, 0);
    pax.insert(pax.end(), one.begin() + 0x40, one.end());
    const auto found = kh2::read_effect_elements(pax.data(), pax.size());
    expect(found.size() == 1 && found[0].has_record, "the element's record read");
    const kh2::EffectElement &e = found[0];
    expect(e.id == 10 && e.bone == 2 && e.flags == 0x10801U, "its id, bone and flags");
    expect(e.point_bone[0] == 2 && e.point_bone[1] == 3 && near(e.point_ratio[0], -0.65F) &&
               near(e.point_ratio[1], -3.7F) && e.point_adjust,
           "its two points: bones, ratios, adjust");
    expect(near(e.translate[0], 1.5F) && near(e.rotate[0], -2.5F) && near(e.scale[0], 2.0F) && near(e.scale[1], 0.0F),
           "its translate, rotate and scale");
    // a directory alone (KH1's .dpx) has no records
    const auto bare = kh2::read_effect_elements(pax.data() + dir, pax.size() - dir);
    expect(bare.size() == 1 && !bare[0].has_record, "a bare directory has no records");
}

// Records name their directory entry by its number (+8), not its place (00effect.bar: ids 5 and 6 on one entry, id 11
// on entry 6): the elements are the records in their order, then the entries none names.
void record_order()
{
    const std::vector<std::uint8_t> one = made_up(0, 0, false);
    const std::uint32_t dir = 0xb0, block_at = 0x200;
    std::vector<std::uint8_t> pax(dir, 0);
    std::memcpy(pax.data(), "PAX_", 4);
    const auto set = [&](std::size_t at, const auto v) { std::memcpy(pax.data() + at, &v, sizeof v); };
    set(4, dir);
    set(8, std::uint32_t{2});
    set(0xc, dir);
    set(0x10, std::uint16_t{3}); // record 0: entry number 3, id 20
    set(0x12, std::uint16_t{20});
    set(0x60, std::uint16_t{3}); // record 1: the same entry, id 21
    set(0x62, std::uint16_t{21});
    const auto put32 = [&](std::uint32_t v) {
        for (int k = 0; k < 4; ++k)
            pax.push_back(static_cast<std::uint8_t>(v >> (8 * k)));
    };
    put32(0x82);
    put32(0);
    put32(0);
    put32(2);
    for (const auto &[emitter, number] : {std::pair<std::uint32_t, std::uint32_t>{0, 7}, {5, 3}}) {
        put32(block_at - dir);
        put32(emitter);
        put32(number);
        for (int k = 0; k < 5; ++k)
            put32(0);
    }
    put32(1);
    put32(block_at - dir);
    pax.resize(block_at, 0);
    pax.insert(pax.end(), one.begin() + 0x40, one.end());
    const auto found = kh2::read_effect_elements(pax.data(), pax.size());
    expect(found.size() == 3, "two records and the entry neither names");
    expect(found[0].has_record && found[0].id == 20 && found[0].emitter == 5 && found[1].has_record &&
               found[1].id == 21 && found[1].emitter == 5,
           "each record on the entry its number names, in the records' order");
    expect(!found[2].has_record && found[2].emitter == 0, "the entry no record names after them");
}

} // namespace

int main()
{
    try {
        settings();
        camera();
        object();
        world();
        weapon_view();
        hd_pictures();
        elements();
        element_records();
        record_order();
    } catch (const std::exception &e) {
        std::fprintf(stderr, "kh2 effects test failed: %s\n", e.what());
        return 1;
    }
    std::printf("kh2 effects test passed\n");
    return 0;
}
