// KH2's world titles in Days's (runtime/mods/hd_title_animations_fit.h): the rows of a mod's kh2fx/titles.txt, where an
// effect's units fall on the screen, and its clock.
#include "../runtime/mods/hd_title_animations_fit.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

using namespace khdays::hd_title_animations;

namespace {

void expect(bool test, const char *why)
{
    if (!test)
        throw std::runtime_error(why);
}

bool near(float a, float b)
{
    return std::fabs(a - b) < 1e-5F * std::fmax(1.0F, std::fabs(b));
}

// A point of the effect through its camera (world, view, then projection; row vectors).
std::array<float, 4> through(const kh2::EffectCamera &c, float x, float y, float z)
{
    std::array<float, 4> p{x, y, z, 1};
    for (const Matrix *m : {&c.world, &c.view, &c.projection}) {
        std::array<float, 4> q{};
        for (std::size_t k = 0; k < 4; ++k)
            q[k] = p[0] * (*m)[k] + p[1] * (*m)[4 + k] + p[2] * (*m)[8 + k] + p[3] * (*m)[12 + k];
        p = q;
    }
    return p;
}

void test_rows()
{
    std::vector<std::string> said;
    const auto rows = parse("# titles\r\n"
                            "mi/ob/72.z TTL_town tt_event_101.pax   # Twilight Town\r\n"
                            "\r\n"
                            "mi/ob/C4.z * bb_event_101.pax scale=0.6 midx=65 cy=0.08 speed=0.5 skip=40 delay=6 "
                            "tail=30 block=1\n"
                            "mi/ob/4F.z * bb_event_101.pax\n",
                            said);
    expect(said.empty(), "a good file says nothing");
    expect(rows.size() == 2, "two effects: the rows of one effect (and block) are one title");
    expect(rows[0].models.size() == 1 && rows[0].models[0].first == "mi/ob/72.z" &&
               rows[0].models[0].second == "TTL_town",
           "a row's file and model");
    expect(rows[0].effect == "tt_event_101.pax" && rows[0].block == 0, "its effect, block 0 unless told");
    expect(near(rows[0].look.scale, 1.3F) && near(rows[0].pace.speed, 0.7F), "the defaults");
    expect(rows[1].models.size() == 2 && rows[1].models[1].first == "mi/ob/4F.z" && rows[1].models[1].second == "*",
           "a title in two files, every model of each");
    expect(near(rows[1].look.scale, 0.6F) && near(rows[1].look.midx, 65.0F) && near(rows[1].look.cy, 0.08F) &&
               near(rows[1].look.midy, -116.5F),
           "the first row's keys, the rest defaults");
    expect(near(rows[1].pace.speed, 0.5F) && near(rows[1].pace.skip, 40.0F) && near(rows[1].pace.delay, 6.0F) &&
               near(rows[1].pace.tail, 30.0F) && rows[1].block == 1,
           "pace and block");
    expect(near(rows[0].pace.tail, 0.0F), "no tail limit unless told");
}

void test_rows_wrong()
{
    std::vector<std::string> said;
    const auto rows = parse("mi/ob/72.z TTL_town\n"                        // no effect
                            "mi/ob/72.z TTL_town tt_event_101.pax big=3\n" // not a key
                            "mi/ob/72.z TTL_town tt_event_101.pax scale\n" // no value
                            "mi/ob/C4.z * bb_event_101.pax scale=0.6\n"
                            "mi/ob/4F.z * bb_event_101.pax scale=3\n"
                            "mi/ob/50.z * bb_event_101.pax block=2\n", // another block of the file: another title
                            said);
    expect(rows.size() == 2 && rows[0].models.size() == 2 && rows[1].block == 2, "only the good rows, joined by block");
    expect(near(rows[0].look.scale, 0.6F), "a joining row's keys are not used");
    expect(said.size() == 4, "each wrong line said");
}

void test_screen()
{
    Look look;
    look.scale = 0.6F;
    look.midx = 65.0F;
    look.midy = 30.0F;
    look.cx = 0.04F;
    look.cy = 0.08F;
    const auto cam = camera(look);
    const auto mid = through(cam, look.midx, look.midy, 0);
    expect(near(mid[0], 0.04F) && near(mid[1], 0.08F) && near(mid[2], 0) && near(mid[3], 1),
           "the effect's text middle at (cx, cy), on the middle of the clip space, w 1");
    const auto right = through(cam, look.midx + 100, look.midy, 0);
    expect(near(right[0] - mid[0], 100 * look.sx * look.scale) && near(right[1], mid[1]), "x to the right, sx a unit");
    const auto down = through(cam, look.midx, look.midy + 100, 0);
    expect(near(down[1] - mid[1], -100 * look.sy * look.scale) && near(down[0], mid[0]),
           "the effect's y points down: lower on the screen is lower y");
    expect(near(through(cam, look.midx, look.midy, 500)[2], 0), "its depth does not move it");
    const Look plain;
    expect(std::fabs(plain.sx / plain.sy - 0.75F) < 0.02F, "KH2 draws for a 4:3 picture: sx is 3/4 of sy");
}

void test_clock()
{
    Pace pace;
    pace.speed = 1.0F;
    Clock c;
    expect(ticks_due(c, 100, 2, pace) == 1, "the first frame: one tick");
    expect(ticks_due(c, 101, 2, pace) == 2, "a frame later: its two V-blanks' ticks");
    expect(ticks_due(c, 101, 2, pace) == 0, "none in a frame already run");
    expect(ticks_due(c, 103, 2, pace) == 4, "two frames later: four");
    expect(ticks_due(c, 5, 2, pace) == 2, "the game's count restarted: one frame");

    pace.speed = 0.5F; // half speed on 2 ticks a frame: one a frame, steady
    Clock half;
    ticks_due(half, 0, 2, pace);
    for (unsigned f = 1; f <= 10; ++f)
        expect(ticks_due(half, f, 2, pace) == 1, "half speed: one tick every frame");

    pace.speed = 0.7F; // not whole: the part left over is owed, nothing lost
    Clock slow;
    unsigned total = ticks_due(slow, 0, 2, pace);
    for (unsigned f = 1; f <= 100; ++f)
        total += ticks_due(slow, f, 2, pace);
    expect(total >= 140 && total <= 142, "0.7 of 202 ticks, within one");

    pace.speed = 1.0F;
    pace.skip = 40.0F;
    Clock skipped;
    expect(ticks_due(skipped, 0, 2, pace) == 41, "begun 40 ticks in");
    expect(ticks_due(skipped, 1, 2, pace) == 2, "then as any");

    pace.delay = 6.0F;
    expect(waiting(100, 100, pace) && waiting(105, 100, pace) && !waiting(106, 100, pace), "held back 6 frames");
    expect(!waiting(100, 100, Pace{}), "not held back by default");

    Pace tail;
    tail.tail = 30.0F;
    expect(!gone_too_long(130, 100, tail) && gone_too_long(131, 100, tail), "played on 30 frames past its model");
    expect(gone_too_long(5, 100, tail), "the game's count restarted: a new scene");
    expect(!gone_too_long(100000, 100, Pace{}), "no limit unless told");
}

void test_parts()
{
    std::vector<std::string> said;
    const auto rows = parse("mi/ob/BB.z * he_event_101.pax block=1 hide=4,5 part=2:0:-0.1:1.5 part=3:0.2 part=6 "
                            "cut=7:0.46 part=7L+8L:0:0.1:0.8 part=7R:0:-0.1\n"
                            "mi/ob/BC.z * ag_event_101.pax hide=x\n"
                            "mi/ob/BD.z * ag_event_101.pax part=1:0:0:1:9\n"
                            "mi/ob/BE.z * ag_event_101.pax part=-1\n"
                            "mi/ob/BF.z * ag_event_101.pax cut=7:1.5\n"
                            "mi/ob/BG.z * ag_event_101.pax part=7LL\n"
                            "mi/ob/BH.z * ag_event_101.pax cut=7L:0.5\n",
                            said);
    expect(rows.size() == 1 && said.size() == 6, "the good row only, each wrong key said");
    expect(rows[0].hide == std::vector<int>({4, 5}), "hide takes a list of pictures");
    expect(rows[0].parts.size() == 5 && rows[0].parts[0].names == std::vector<std::string>({"2"}) &&
               near(rows[0].parts[0].dy, -0.1F) && near(rows[0].parts[0].scale, 1.5F),
           "a part's picture, dx, dy, scale");
    expect(near(rows[0].parts[1].dx, 0.2F) && near(rows[0].parts[1].dy, 0.0F) && near(rows[0].parts[1].scale, 1.0F),
           "what a part does not say stays");
    expect(rows[0].cuts.size() == 1 && rows[0].cuts[0].picture == 7 && near(rows[0].cuts[0].u, 0.46F), "a cut");
    expect(rows[0].parts[3].names == std::vector<std::string>({"7L", "8L"}) && near(rows[0].parts[3].scale, 0.8F),
           "a part of several pieces, joined with +");
    expect(rows[0].parts[4].names == std::vector<std::string>({"7R"}), "a piece of a cut picture");

    const std::vector<std::uint16_t> where = {0x3000, 0x3040, 0x3080};
    expect(picture_of(where, 0x3040, 5) == 6 && picture_of(where, 0x3000, 5) == 5, "the block's first, then on");
    expect(picture_of(where, 0x3100, 5) == -1 && picture_of(where, 0x3041, 5) == -1, "a place that is no page of it");

    Row row;
    expect(!arranges(row), "no rule, nothing arranged");
    row.hide = {1};
    row.parts.push_back({{"2"}, 0.5F, -0.25F, 2.0F});
    const auto draw = [](std::uint64_t tbp, float x0, float x1) {
        kh2::EffectDraw d;
        d.tex0 = tbp;
        d.triangles.resize(3);
        d.triangles[0].x = x0;
        d.triangles[1].x = x1;
        d.triangles[2].x = x1;
        d.triangles[0].y = 0.0F;
        d.triangles[1].y = 0.0F;
        d.triangles[2].y = 1.0F;
        return d;
    };
    const std::vector<kh2::EffectDraw> draws = {draw(0x3000, 0, 1), draw(0x3040, 0, 1), draw(0x3080, 2, 4),
                                                draw(0x3080, 4, 6)};
    expect(arranges(row), "a rule: arranged");
    const auto out = arranged(draws, row, where, 0);
    expect(out.size() == 3, "picture 1's draw left out");
    expect(near(out[0].triangles[1].x, 1.0F), "a picture with no rule untouched");
    // picture 2's reach is x 2..6, y 0..1: its middle (4, 0.5); scaled 2 about it, then moved by (0.5, -0.25)
    expect(near(out[1].triangles[0].x, 4.0F + (2.0F - 4.0F) * 2.0F + 0.5F) &&
               near(out[2].triangles[1].x, 4.0F + (6.0F - 4.0F) * 2.0F + 0.5F),
           "the draws of one picture scale about one middle");
    expect(near(out[1].triangles[2].y, 0.5F + (1.0F - 0.5F) * 2.0F - 0.25F), "and move");
    expect(near(draws[2].triangles[0].x, 2.0F), "the effect's own draws are not changed");
}

// A line of text on one picture, as the effect draws it: a quad over the whole picture, u across it.
kh2::EffectDraw quad(std::uint64_t tex0, float x0, float x1, float y0, float y1)
{
    kh2::EffectDraw d;
    d.tex0 = tex0;
    auto corner = [&](float x, float y, float u, float v) {
        kh2::EffectVertex e;
        e.x = x;
        e.y = y;
        e.u = u;
        e.v = v;
        return e;
    };
    d.triangles = {corner(x0, y0, 0, 0), corner(x1, y0, 1, 0), corner(x1, y1, 1, 1),
                   corner(x0, y0, 0, 0), corner(x1, y1, 1, 1), corner(x0, y1, 0, 1)};
    d.triangle_keys = {1, 2};
    return d;
}

void test_cut()
{
    const std::vector<std::uint16_t> where = {0x3000};
    Row row;
    row.cuts.push_back({0, 0.25F});
    row.parts.push_back({{"0L"}, 0.0F, 1.0F, 1.0F});  // the left piece up
    row.parts.push_back({{"0R"}, 0.0F, -1.0F, 2.0F}); // the right piece down and twice as big
    const std::vector<kh2::EffectDraw> draws = {quad(0x3000, 0, 8, 0, 2)};
    const auto out = arranged(draws, row, where, 0);
    expect(out.size() == 2, "one draw cut in two");
    float lx0 = 1e9F, lx1 = -1e9F, rx0 = 1e9F, rx1 = -1e9F, ly0 = 1e9F, ry0 = 1e9F;
    for (const auto &v : out[0].triangles) {
        lx0 = std::min(lx0, v.x);
        lx1 = std::max(lx1, v.x);
        ly0 = std::min(ly0, v.y);
        expect(v.u <= 0.25F + 1e-5F, "the left piece has only u up to the cut");
    }
    for (const auto &v : out[1].triangles) {
        rx0 = std::min(rx0, v.x);
        rx1 = std::max(rx1, v.x);
        ry0 = std::min(ry0, v.y);
        expect(v.u >= 0.25F - 1e-5F, "the right piece has only u from the cut");
    }
    // x 0..2 is the left piece (u 0..0.25 of 8): unscaled, up by 1; x 2..8 the right (6 wide): twice as big
    expect(near(lx0, 0.0F) && near(lx1, 2.0F) && near(ly0, 1.0F), "the left piece: moved up");
    expect(near(rx1 - rx0, 12.0F) && near(ry0, -1.0F - 1.0F), "the right piece: twice as big, down");
    expect(out[0].triangle_keys.size() * 3 == out[0].triangles.size() &&
               out[1].triangle_keys.size() * 3 == out[1].triangles.size(),
           "each piece's triangles keep an identity");

    // a cut that no triangle crosses, and a picture the row does not cut
    Row whole;
    whole.cuts.push_back({0, 0.99F});
    const auto one = arranged({quad(0x3000, 0, 1, 0, 1)}, whole, where, 0);
    expect(one.size() == 2, "cut near its end: two pieces, the right one nearly nothing");
    const auto other = arranged({quad(0x3040, 0, 1, 0, 1)}, row, {0x3000, 0x3040}, 0); // picture 1
    expect(other.size() == 1 && other[0].triangles.size() == 6, "another picture untouched");

    // parts of the whole picture name both pieces
    Row both;
    both.cuts.push_back({0, 0.5F});
    both.parts.push_back({{"0"}, 1.0F, 0.0F, 1.0F});
    const auto moved = arranged({quad(0x3000, 0, 4, 0, 1)}, both, where, 0);
    float x0 = 1e9F;
    for (const auto &piece : moved)
        for (const auto &v : piece.triangles)
            x0 = std::min(x0, v.x);
    expect(near(x0, 1.0F) && moved.size() == 2, "a name without L or R moves both pieces together");
}

void test_stack()
{
    std::vector<std::string> said;
    const auto rows = parse("mi/ob/BB.z * he_event_101.pax cut=7:0.48:stack cut=8:0.5\n"
                            "mi/ob/BC.z * he_event_101.pax cut=7:0.5:stak\n"
                            "mi/ob/BD.z * he_event_101.pax cut=7:0.5:stack:1\n",
                            said);
    expect(rows.size() == 1 && said.size() == 2 && rows[0].cuts.size() == 2, "stack, or nothing else, after a cut");
    expect(rows[0].cuts[0].stack && !rows[0].cuts[1].stack, "a cut stacks when it says so");

    // a text 8 wide cut at a quarter: its pieces 2 and 6 wide, each about its own middle (-3, +1)
    const std::vector<std::uint16_t> where = {0x3000};
    Row row;
    row.cuts.push_back({0, 0.25F, true});
    row.parts.push_back({{"0L"}, 0.0F, 1.0F, 0.5F});  // up, half size
    row.parts.push_back({{"0R"}, 0.0F, -1.0F, 1.0F}); // down
    const auto out = arranged({quad(0x3000, -4, 4, -1, 1)}, row, where, 0);
    expect(out.size() == 2, "a stacked cut: two pieces");
    const auto reach = [](const kh2::EffectDraw &d, float &x0, float &x1, float &y0, float &y1) {
        x0 = y0 = 1e9F;
        x1 = y1 = -1e9F;
        for (const auto &v : d.triangles) {
            x0 = std::min(x0, v.x);
            x1 = std::max(x1, v.x);
            y0 = std::min(y0, v.y);
            y1 = std::max(y1, v.y);
        }
    };
    float lx0, lx1, ly0, ly1, rx0, rx1, ry0, ry1;
    reach(out[0], lx0, lx1, ly0, ly1);
    reach(out[1], rx0, rx1, ry0, ry1);
    expect(near((lx0 + lx1) / 2, 0.0F) && near((rx0 + rx1) / 2, 0.0F), "both pieces on the whole's middle");
    expect(near(lx1 - lx0, 1.0F) && near(rx1 - rx0, 6.0F), "each scaled about its own middle");
    expect(near((ly0 + ly1) / 2, 1.0F) && near((ry0 + ry1) / 2, -1.0F), "one above the other");

    Row plain;
    plain.cuts.push_back({0, 0.25F, false});
    const auto flat = arranged({quad(0x3000, -4, 4, -1, 1)}, plain, where, 0);
    reach(flat[0], lx0, lx1, ly0, ly1);
    expect(near((lx0 + lx1) / 2, -3.0F), "without stack the left piece stays left");

    // each piece a draw of its own to the pictures between two game frames: its key, its triangles' keys
    kh2::EffectDraw keyed = quad(0x3000, -4, 4, -1, 1);
    keyed.key = 0x1234ABCDULL;
    Row cut;
    cut.cuts.push_back({0, 0.25F, false});
    const auto pieces = arranged({keyed}, cut, where, 0);
    expect(pieces.size() == 2 && pieces[0].key == keyed.key && pieces[1].key != 0 && pieces[1].key != pieces[0].key,
           "the right piece's key is its own, the left one's the draw's");
    keyed.triangle_keys.clear();
    const auto unkeyed = arranged({keyed}, cut, where, 0);
    expect(unkeyed[0].triangle_keys.size() * 3 == unkeyed[0].triangles.size() &&
               unkeyed[1].triangle_keys.size() * 3 == unkeyed[1].triangles.size(),
           "a draw without triangle keys: its pieces' triangles have them");
    keyed.key = 0;
    expect(arranged({keyed}, cut, where, 0)[1].key == 0, "no identity stays none");
}

void test_cut_and_hide_pages()
{
    // KH2's text has its u from 1 to 2 (the page repeats): a cut is across the picture all the same
    const std::vector<std::uint16_t> where = {0x3000};
    kh2::EffectDraw text = quad(0x3000, 0, 8, 0, 2);
    for (auto &v : text.triangles)
        v.u += 1.0F;
    Row row;
    row.cuts.push_back({0, 0.25F});
    const auto out = arranged({text}, row, where, 0);
    expect(out.size() == 2, "a cut of a picture whose u runs 1 to 2");
    float lx1 = -1e9F, rx0 = 1e9F;
    for (const auto &v : out[0].triangles) {
        lx1 = std::max(lx1, v.x);
        expect(v.u <= 1.25F + 1e-5F, "the left piece: u up to the cut");
    }
    for (const auto &v : out[1].triangles)
        rx0 = std::min(rx0, v.x);
    expect(near(lx1, 2.0F) && near(rx0, 2.0F), "cut a quarter in");

    std::vector<std::string> said;
    const auto rows = parse("mi/ob/BB.z * he_event_101.pax hide_page=2d20,2a00/44\n"
                            "mi/ob/BC.z * he_event_101.pax hide_page=zz\n"
                            "mi/ob/BD.z * he_event_101.pax hide_page=2a00/144\n"
                            "mi/ob/BE.z * he_event_101.pax hide_page=4000\n",
                            said);
    expect(rows.size() == 1 && said.size() == 3, "a page that is not one, said");
    expect(rows[0].hide_pages.size() == 2 && rows[0].hide_pages[0].tbp == 0x2d20 && rows[0].hide_pages[0].alpha < 0 &&
               rows[0].hide_pages[1].tbp == 0x2a00 && rows[0].hide_pages[1].alpha == 0x44,
           "hide_page: a place, and perhaps a blend");
    expect(arranges(rows[0]), "a page hidden is an arrangement");

    auto draw = [&](std::uint64_t tbp, std::uint8_t alpha) {
        kh2::EffectDraw d = quad((std::uint64_t{0x2e2c} << 37) | tbp, 0, 1, 0, 1); // (a palette of its own)
        d.alpha = alpha;
        return d;
    };
    const auto kept =
        arranged({draw(0x2d20, 0x48), draw(0x2a00, 0x44), draw(0x2a00, 0x48), draw(0x3000, 0x44)}, rows[0], where, 0);
    expect(kept.size() == 2 && kept[0].alpha == 0x48 && (kept[0].tex0 & 0x3FFF) == 0x2a00 &&
               (kept[1].tex0 & 0x3FFF) == 0x3000,
           "the pages hidden whatever their palette, the blend told apart, the file's own kept");
}

void test_follow_and_unit()
{
    const std::vector<std::uint16_t> where = {0x3000};
    std::vector<std::string> said;
    const auto rows = parse("mi/ob/BB.z * he_event_101.pax hide_page=2d20/48*174 follow=2d20/48*849:7 unit=7\n"
                            "mi/ob/BC.z * he_event_101.pax follow=2d20:7L\n"
                            "mi/ob/BD.z * he_event_101.pax hide_page=2d20*x\n"
                            "mi/ob/BE.z * he_event_101.pax unit=7R\n",
                            said);
    expect(rows.size() == 1 && said.size() == 3, "a follow, a page, a unit that is not one, said");
    expect(rows[0].hide_pages[0].tris == 174 && rows[0].follows.size() == 1 && rows[0].follows[0].page.tbp == 0x2d20 &&
               rows[0].follows[0].page.tris == 849 && rows[0].follows[0].picture == 7 && rows[0].unit == 7,
           "the page's triangles, the follow's picture, the unit");

    // a text 8 wide and 2 tall, cut a quarter in; a sheen over all of it (two triangles) follows its pieces
    const auto sheen = [] {
        kh2::EffectDraw d = quad((std::uint64_t{0x2e2c} << 37) | 0x2d20, -4, 4, -1, 1);
        d.alpha = 0x48;
        return d;
    };
    Row row;
    row.cuts.push_back({0, 0.25F, true});
    row.follows.push_back({{0x2d20, 0x48, 2}, 0});
    row.parts.push_back({{"0L"}, 0.0F, 1.0F, 0.5F});
    row.parts.push_back({{"0R"}, 0.0F, -1.0F, 1.0F});
    const auto out = arranged({quad(0x3000, -4, 4, -1, 1), sheen()}, row, where, 0);
    expect(out.size() == 4, "the text's two pieces, the sheen's two");
    const auto reach = [](const kh2::EffectDraw &d, float &x0, float &x1, float &y0, float &y1) {
        x0 = y0 = 1e9F;
        x1 = y1 = -1e9F;
        for (const auto &v : d.triangles) {
            x0 = std::min(x0, v.x);
            x1 = std::max(x1, v.x);
            y0 = std::min(y0, v.y);
            y1 = std::max(y1, v.y);
        }
    };
    float tx0, tx1, ty0, ty1, sx0, sx1, sy0, sy1;
    for (int k = 0; k < 2; ++k) {
        reach(out[std::size_t(k)], tx0, tx1, ty0, ty1);
        reach(out[std::size_t(2 + k)], sx0, sx1, sy0, sy1);
        expect(near(tx0, sx0) && near(tx1, sx1) && near(ty0, sy0) && near(ty1, sy1),
               "the sheen's piece lies where its text's piece went");
    }
    expect(out[2].alpha == 0x48 && out[3].key == out[2].key, "(the sheen's blend kept)");

    // a sheen without a cut picture to follow stays as the effect drew it
    Row alone;
    alone.follows.push_back({{0x2d20, -1, -1}, 0});
    const auto kept = arranged({sheen()}, alone, where, 0);
    expect(kept.size() == 1 && kept[0].triangles.size() == 6, "no cut: the sheen is as it was");

    // unit: dx and dy in the picture's width and height (8 and 2)
    Row u;
    u.unit = 0;
    u.parts.push_back({{"0"}, 0.5F, 1.5F, 1.0F});
    const auto moved = arranged({quad(0x3000, -4, 4, -1, 1)}, u, where, 0);
    reach(moved[0], tx0, tx1, ty0, ty1);
    expect(near(tx0, 0.0F) && near(tx1, 8.0F) && near(ty0, 2.0F) && near(ty1, 4.0F),
           "dx a half width, dy one and a half heights");
    Row units;
    units.parts.push_back({{"0"}, 0.5F, 1.5F, 1.0F});
    reach(arranged({quad(0x3000, -4, 4, -1, 1)}, units, where, 0)[0], tx0, tx1, ty0, ty1);
    expect(near(tx0, -3.5F) && near(ty0, 0.5F), "without unit, clip units as before");
}

// Draws of one page, as a glow is drawn: three of page 0x3900 (blend 0x48), one of another blend, one of another page.
std::vector<kh2::EffectDraw> glows()
{
    std::vector<kh2::EffectDraw> draws;
    for (std::uint64_t tbp : {0x3900, 0x3900, 0x3900, 0x3900, 0x3940}) {
        kh2::EffectDraw d = quad((std::uint64_t{0x2e2c} << 37) | tbp, 0, 1, 0, 1);
        d.alpha = draws.size() == 3 ? 0x44 : 0x48;
        d.key = 100 + draws.size();
        draws.push_back(d);
    }
    return draws;
}

bool tinted(const kh2::EffectDraw &d, float r, float g, float b, float a)
{
    for (const auto &v : d.triangles)
        if (!near(v.r, r) || !near(v.g, g) || !near(v.b, b) || !near(v.a, a))
            return false;
    return true;
}

void test_tint()
{
    std::vector<std::string> said;
    const auto rows = parse("a.z * b.dpx tint=3900/48+2/3:0,2,1:10:30\n"
                            "c.z * d.dpx tint=3900/48:0.5,1,1\n"
                            "e.z * f.dpx tint=3900/48+2/5:0,2,1\n",
                            said);
    expect(rows.size() == 3 && said.empty(), "three rows, each with a tint");

    // the second of the three blend-0x48 draws on page 3900, inside its window: in the colour, fully shown
    auto draws = glows();
    tint_draws(draws, rows[0], 20.0F);
    expect(draws.size() == 5, "no draw added or taken away");
    expect(tinted(draws[1], 0.0F, 2.0F, 1.0F, 1.0F), "the chosen draw: tinted and shown");
    expect(tinted(draws[0], 1, 1, 1, 1) && tinted(draws[2], 1, 1, 1, 1), "the page's other draws untouched");
    expect(tinted(draws[3], 1, 1, 1, 1) && tinted(draws[4], 1, 1, 1, 1), "another blend, another page: untouched");

    // outside the window it is hidden, and it fades over kTintRamp frames at either end
    draws = glows();
    tint_draws(draws, rows[0], 5.0F);
    expect(tinted(draws[1], 0.0F, 2.0F, 1.0F, 0.0F), "before the window: hidden");
    draws = glows();
    tint_draws(draws, rows[0], 10.0F + kTintRamp / 2);
    expect(near(draws[1].triangles[0].a, 0.5F), "half way into the fade in: half shown");
    draws = glows();
    tint_draws(draws, rows[0], 30.0F - kTintRamp / 2);
    expect(near(draws[1].triangles[0].a, 0.5F), "and half way out");
    draws = glows();
    tint_draws(draws, rows[0], 31.0F);
    expect(near(draws[1].triangles[0].a, 0.0F), "after the window: hidden");

    // the draw is picked by its place in the page's draws, not by its key: other keys, same draw
    draws = glows();
    for (auto &d : draws)
        d.key += 5000;
    tint_draws(draws, rows[0], 20.0F);
    expect(tinted(draws[1], 0.0F, 2.0F, 1.0F, 1.0F) && tinted(draws[0], 1, 1, 1, 1), "the same draw with other keys");

    // not exactly three on the page: a windowed tint hides all of its draws, one with no window does nothing
    draws = glows();
    draws.erase(draws.begin());
    tint_draws(draws, rows[0], 20.0F);
    expect(tinted(draws[0], 1, 1, 1, 0.0F) && tinted(draws[1], 1, 1, 1, 0.0F), "too few: the page's draws hidden");
    expect(tinted(draws[3], 1, 1, 1, 1), "and no other page's");
    draws = glows();
    tint_draws(draws, rows[2], 20.0F);
    expect(tinted(draws[1], 1, 1, 1, 1), "five wanted, three there, no window: nothing done");

    // no `+n/of`: every draw of the page and blend
    draws = glows();
    tint_draws(draws, rows[1], 0.0F);
    expect(tinted(draws[0], 0.5F, 1, 1, 1) && tinted(draws[1], 0.5F, 1, 1, 1) && tinted(draws[2], 0.5F, 1, 1, 1),
           "every draw of the page's blend");
    expect(tinted(draws[3], 1, 1, 1, 1), "not another blend's");
}

void test_pages()
{
    std::vector<kh2::EffectBlock> blocks(3);
    for (std::uint16_t tbp : std::initializer_list<std::uint16_t>{0x3000, 0x3000, 0x3040})
        blocks[0].pictures.push_back({tbp, 0});
    for (std::uint16_t tbp : std::initializer_list<std::uint16_t>{0x3000, 0x3040, 0x3080})
        blocks[1].pictures.push_back({tbp, 0});
    expect(pages_before(blocks, 0) == 0, "the first block's pages are -0 on");
    expect(pages_before(blocks, 1) == 2, "a page is a distinct tbp: the first block's two");
    expect(pages_before(blocks, 2) == 5, "then the second's three");
    expect(pages_before(blocks, 9) == 5, "no further than there are");
    expect(stem("tt_event_101.pax") == "kh2fx/tt_event_101", "the folder of its HD pages");
}

} // namespace

int main()
{
    try {
        test_rows();
        test_rows_wrong();
        test_screen();
        test_clock();
        test_pages();
        test_parts();
        test_cut();
        test_stack();
        test_cut_and_hide_pages();
        test_follow_and_unit();
        test_tint();
    } catch (const std::exception &e) {
        std::fprintf(stderr, "hd title animations: %s\n", e.what());
        return 1;
    }
    std::printf("hd title animations: all checks passed\n");
    return 0;
}
