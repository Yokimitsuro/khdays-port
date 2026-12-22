// KINGDOM HEARTS II's effects read and played (assets/kh2_effect.h): a made-up PAX in the layout KH2's own have
// (docs/FORMATS.md, "KH2's effects") -- one block, one emitter, a model and a picture -- and its run: a layer's
// keyed records placing and colouring a quad, its life, a repeating effect's hold and its end once stopped; the
// same directory read without the PAX header (KH1's and Re:CoM's .dpx); then blocks made from parts for the
// commands read since: the rotation orders, the random ones' ranges, pppPointAp's children, pppVtMime's blend of
// two models, a textured triangle (primitive kind 2), a model's primitives in its order or by depth, a UV scroll's
// texels.
#include "khdays/assets/kh2_effect.h"
#include "kh2_effect_made_up.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <functional>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace khdays::assets::kh2;
using khdays_test::made_up;
using namespace khdays_test;

namespace {

void expect(bool test, const char *why)
{
    if (!test)
        throw std::runtime_error(why);
}

bool near(float a, float b)
{
    return std::fabs(a - b) < 1e-4F;
}

EffectMatrix identity()
{
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}

void test_reading()
{
    const auto bytes = made_up(0, 0, false);
    const auto blocks = read_effect(bytes.data(), bytes.size());
    expect(blocks.size() == 1, "one block");
    const auto &b = blocks[0];
    expect(b.emitters.size() == 1 && b.emitters[0].layers.size() == 1, "one emitter, one layer");
    expect(b.emitters[0].length == 30 * 0x1000 && !b.emitters[0].repeat, "the emitter's length and flag");
    const auto &L = b.emitters[0].layers[0];
    expect(L.commands.size() == 6 && L.commands[2].keys.size() == 2, "the commands and their keys");
    expect(L.commands[3].slots[1] == 0x30, "a command's slots");
    expect(b.models.size() == 1 && b.models[0].primitives.size() == 1 && b.models[0].vertices.size() == 4,
           "the model");
    expect(b.models[0].alpha == 0x48 && b.models[0].primitives[0].corners == 4, "the model's blend and quad");
    expect(near(b.models[0].primitives[0].uv[3][0], 1.0F), "a quad's UV");
    expect(b.pictures.size() == 1 && b.pictures[0].w == 2, "the picture");
    const auto page = effect_page({&b.pictures[0]}, b.models[0].primitives[0].tex0);
    expect(page.width == 2 && page.height == 2, "the page's size from the TEX0");
    expect(page.rgba[4] == 0xff && page.rgba[7] == 0xff, "entry 1 red, its alpha 0x80 made 255");
    expect(page.rgba[15] == 0x80, "entry 3's alpha 0x40 made 0x80");

    auto broken = bytes;
    broken[0x10] = 0;
    bool refused = false;
    try {
        read_effect(broken.data(), broken.size());
    } catch (const std::runtime_error &) {
        refused = true;
    }
    expect(refused, "no directory refused");

    // KH1's and Re:Chain of Memories' .dpx: the same directory without the PAX header
    std::uint32_t directory = 0;
    std::memcpy(&directory, bytes.data() + 0xc, 4);
    const std::vector<std::uint8_t> dpx(bytes.begin() + directory, bytes.end());
    const auto bare = read_effect(dpx.data(), dpx.size());
    expect(bare.size() == 1 && bare[0].emitters.size() == 1 && bare[0].models.size() == 1, "a bare DPX read alike");
    // Re:COM's other directory word, 0x83, the same layout
    auto other = dpx;
    other[0] = 0x83;
    const auto recom = read_effect(other.data(), other.size());
    expect(recom.size() == 1 && recom[0].emitters.size() == 1 &&
               read_effect_elements(other.data(), other.size()).size() ==
                   read_effect_elements(dpx.data(), dpx.size()).size(),
           "a Re:COM DPX (0x83) read alike");
    auto neither = dpx;
    neither[0] = 0x84;
    refused = false;
    try {
        read_effect(neither.data(), neither.size());
    } catch (const std::runtime_error &) {
        refused = true;
    }
    expect(refused, "neither a PAX nor a DPX refused");
}

void test_run()
{
    const auto bytes = made_up(3, 0, false);
    auto block = std::make_shared<const EffectBlock>(read_effect(bytes.data(), bytes.size())[0]);
    EffectInstance fx(block, 0, 1);
    EffectCamera cam{identity(), identity(), identity()};
    std::vector<EffectDraw> draws;
    fx.tick(cam, &draws);
    expect(draws.size() == 1 && draws[0].triangles.size() == 6, "a quad as two triangles");
    const auto &t = draws[0].triangles;
    // vertex 0 (-1, -1) x scale 2 + (0, -10): (-2, -12); its colour 0x80 x 0x80 / 128 / 128
    expect(near(t[0].x, -2) && near(t[0].y, -12) && near(t[0].w, 1), "placed by its matrix");
    expect(near(t[0].r, 1) && near(t[0].a, 1), "coloured by pppColor at 1");
    expect(draws[0].alpha == 0x48 && !draws[0].depth_write, "the model's blend, no depth written (flag bit 0)");
    const std::uint64_t key = draws[0].key; // its identity from tick to tick (pictures drawn between ticks)
    expect(key != 0, "a draw's key");
    draws.clear();
    fx.tick(cam, &draws);
    draws.clear();
    fx.tick(cam, &draws); // frame 2: the colour's second key halves the alpha
    expect(!draws.empty() && near(draws[0].triangles[0].a, 0.5F), "a keyed record on its frame");
    expect(!draws.empty() && draws[0].key == key, "the object's draw keeps its key from tick to tick");
    expect(fx.objects() == 0, "the layer gone after its life");
    for (int k = 0; k < 40 && !fx.done(); ++k)
        fx.tick(cam, nullptr);
    expect(fx.done(), "a non-repeating effect done after its length");
}

// an emitter's header (its +0x80 place, +0x90 turn, +0xa0 size) under the place it is started at (PS3 pppSetMatrix):
// the quad's vertex 0 (-2, -12) turned a quarter about z, its x row sized 3, then 90 up (Re:COM's EF2060 0, -90, 0)
void test_emitter_header()
{
    auto bytes = made_up(3, 0, false);
    const std::size_t E = 0x40 + 0x80;
    const float place[3] = {0, -90, 0}, size = 3;
    const std::int32_t quarter = 0x4000;
    std::memcpy(bytes.data() + E + 0x80, place, sizeof(place));
    std::memcpy(bytes.data() + E + 0x98, &quarter, 4);
    std::memcpy(bytes.data() + E + 0xa0, &size, 4);
    const auto blocks = read_effect(bytes.data(), bytes.size());
    const auto &e = blocks[0].emitters[0];
    expect(near(e.place[1], -90) && e.turn[2] == quarter && near(e.scale[0], 3) && near(e.scale[1], 1),
           "the emitter's header read");
    EffectInstance fx(std::make_shared<const EffectBlock>(blocks[0]), 0, 1);
    EffectCamera cam{identity(), identity(), identity()};
    std::vector<EffectDraw> draws;
    fx.tick(cam, &draws);
    expect(!draws.empty() && near(draws[0].triangles[0].x, 12) && near(draws[0].triangles[0].y, -96),
           "drawn by its header's matrix under the world");
}

void test_hold_and_stop()
{
    const auto bytes = made_up(0, 4, true);
    auto block = std::make_shared<const EffectBlock>(read_effect(bytes.data(), bytes.size())[0]);
    EffectInstance fx(block, 0, 1);
    EffectCamera cam{identity(), identity(), identity()};
    for (int k = 0; k < 200; ++k)
        fx.tick(cam, nullptr);
    expect(!fx.done() && fx.objects() == 1, "a repeating effect holds, its layer looping");
    fx.stop();
    for (int k = 0; k < 10 && !fx.done(); ++k)
        fx.tick(cam, nullptr);
    expect(fx.done(), "stopped: its never-ending layer let go, the effect done");
}

// a stopped effect: drawn with the camera now, nothing moved on
void test_stopped_draw()
{
    const auto bytes = made_up(3, 0, false);
    auto block = std::make_shared<const EffectBlock>(read_effect(bytes.data(), bytes.size())[0]);
    EffectInstance fx(block, 0, 1), never(block, 0, 1);
    const EffectCamera cam{identity(), identity(), identity()};
    EffectCamera moved = cam;
    moved.view[12] = 5.0F;
    std::vector<EffectDraw> draws, others;
    fx.tick(cam, &draws);
    never.tick(cam, nullptr);
    const EffectVertex first = draws.at(0).triangles.at(0);
    const std::uint64_t key = draws[0].key;
    for (int k = 0; k < 4; ++k) {
        draws.clear();
        fx.hold(moved, &draws);
    }
    expect(draws.size() == 1 && near(draws[0].triangles.at(0).x, first.x + 5.0F) &&
               near(draws[0].triangles[0].y, first.y) && near(draws[0].triangles[0].a, first.a),
           "stopped, where the camera now has it, as it was");
    expect(draws[0].key == key, "its draw's key kept");
    for (int k = 0; k < 2; ++k) {
        draws.clear();
        others.clear();
        fx.tick(cam, &draws);
        never.tick(cam, &others);
        expect(draws.size() == 1 && others.size() == 1 && near(draws[0].triangles.at(0).a, others[0].triangles.at(0).a),
               "let go on from where it stood");
    }
    expect(near(draws.at(0).triangles.at(0).a, 0.5F), "(its second key's frame reached only now)");
}

void test_unknown_command_refused()
{
    auto bytes = made_up(0, 0, false);
    // the first command's code -> one not read
    const std::size_t L = 0x40 + 0x80 + 0x110 + 0x20;
    bytes[L + 0x28] = 0x01; // in KH2's table, in none of its files
    auto block = std::make_shared<const EffectBlock>(read_effect(bytes.data(), bytes.size())[0]);
    bool refused = false;
    try {
        EffectInstance fx(block, 0, 1);
    } catch (const std::runtime_error &) {
        refused = true;
    }
    expect(refused, "a command not read refused");
}

// a command with one key at frame 0 whose bytes after the frame are given
MadeCommand command(std::uint32_t code, std::uint16_t size, std::initializer_list<std::int32_t> slots,
                    const std::function<void(std::vector<std::uint8_t> &)> &fill = {})
{
    MadeCommand c;
    c.code = code;
    c.size = size;
    c.keys.push_back(made_key(0, size));
    if (fill)
        fill(c.keys[0]);
    int i = 0;
    for (const auto s : slots)
        c.slots[i++] = s;
    return c;
}

// placed at the position slot 0x20 (pppPoint), angles 0x30, scale 1 at 0x40, colour 0x50; a matrix of `order`,
// pppDrawMatrix, pppDrawMdl3 of model `model`
std::vector<MadeCommand> placed(std::uint32_t order, float x, float y, float z, std::int32_t ax, std::int32_t ay,
                                int model = 0)
{
    std::vector<MadeCommand> out;
    out.push_back(command(0x28, 0x10, {0x20}, [&](auto &k) {
        put(k, 4, x);
        put(k, 8, y);
        put(k, 12, z);
    }));
    out.push_back(command(0x29, 0x10, {0x30}, [&](auto &k) {
        put(k, 4, ax);
        put(k, 8, ay);
    }));
    out.push_back(command(0x2a, 0x10, {0x40}, [](auto &k) {
        put(k, 4, 1.0F);
        put(k, 8, 1.0F);
        put(k, 12, 1.0F);
    }));
    out.push_back(command(0x2b, 0xc, {0x50}, [](auto &k) {
        for (int c = 0; c < 4; ++c)
            put(k, 4 + 2 * std::size_t(c), std::uint16_t(0x4000));
    }));
    out.push_back(command(order, 4, {0x20, 0x30, 0x40}));
    out.push_back(command(0x70, 4, {}));
    out.push_back(command(0x89, 0x10, {0x50}, [&](auto &k) { put(k, 4, std::int32_t(model)); }));
    return out;
}

MadeModel triangle(std::int16_t x, std::int16_t y, std::int16_t z, std::uint8_t kind = 0)
{
    MadeModel m;
    m.vertices = {{x, y, z}, {0, 0, 0}, {0, 1, 0}};
    MadePrimitive p;
    p.kind = kind;
    p.vertex[0] = 0;
    p.vertex[1] = 1;
    p.vertex[2] = 2;
    p.uv[0][0] = 4096;
    p.uv[2][1] = 2048;
    m.primitives.push_back(p);
    return m;
}

std::shared_ptr<const EffectBlock> block_of(const std::vector<std::uint8_t> &bytes)
{
    return std::make_shared<const EffectBlock>(read_effect(bytes.data(), bytes.size()).at(0));
}

EffectVertex first_corner(EffectInstance &fx, std::vector<EffectDraw> &draws)
{
    draws.clear();
    fx.tick(EffectCamera{identity(), identity(), identity()}, &draws);
    expect(!draws.empty() && !draws[0].triangles.empty(), "something drawn");
    return draws[0].triangles[0];
}

void test_rotation_orders()
{
    // (100, 0, 0) turned 90 degrees about x and about y: x first (pppMatrixXYZ) it ends at (0, 0, -100); z, y,
    // then x (pppMatrixZYX), at (0, 100, 0)
    const struct {
        std::uint32_t code;
        float x, y, z;
    } cases[] = {{0x57, 0, 0, -100}, {0x5c, 0, 100, 0}, {0xe6, 0, 0, -100}, {0xeb, 0, 100, 0}};
    for (const auto &c : cases) {
        MadeLayer L;
        L.commands = placed(c.code, 0, 0, 0, 0x4000, 0x4000);
        EffectInstance fx(block_of(made_block({L}, {triangle(100, 0, 0)}, {}, 10, false)), 0, 1);
        std::vector<EffectDraw> draws;
        const auto v = first_corner(fx, draws);
        expect(near(v.x, c.x) && near(v.y, c.y) && near(v.z, c.z), "a rotation order");
    }
}

void test_random_ranges()
{
    // pppRandUpFV / pppRandDownFV on the position: base (10, 20, 30) x one draw in [0, 1) or (-1, 0]
    for (const std::uint32_t code : {0x40u, 0x41u}) {
        for (std::uint32_t seed = 1; seed < 20; ++seed) {
            MadeLayer L;
            L.commands = placed(0x57, 0, 0, 0, 0, 0);
            L.commands.insert(L.commands.begin() + 1, command(code, 0x18, {0x60}, [](auto &k) {
                put(k, 4, std::int32_t(0x20));
                put(k, 8, 10.0F);
                put(k, 12, 20.0F);
                put(k, 16, 30.0F);
            }));
            EffectInstance fx(block_of(made_block({L}, {triangle(0, 0, 0)}, {}, 10, false)), 0, seed);
            std::vector<EffectDraw> draws;
            const auto v = first_corner(fx, draws);
            const float s = code == 0x40 ? 1.0F : -1.0F;
            expect(s * v.x >= 0 && s * v.x <= 10 && s * v.y >= 0 && s * v.y <= 20, "a range");
            expect(near(v.y, 2 * v.x) && near(v.z, 3 * v.x), "one draw for the three");
        }
    }
}

void test_point_ap()
{
    // layer 0 at (5, 6, 7) bears two of layer 1 every 3 ticks; they start where it is
    MadeLayer parent;
    parent.commands.push_back(command(0x28, 0x10, {0x20}, [](auto &k) {
        put(k, 4, 5.0F);
        put(k, 8, 6.0F);
        put(k, 12, 7.0F);
    }));
    parent.commands.push_back(command(0xac, 0x10, {0x20, 0x70}, [](auto &k) {
        put(k, 4, std::int32_t(1));    // the layer
        put(k, 8, std::int32_t(0x20)); // the child's slot
        put(k, 0xc, std::uint8_t(3));  // the wait
        put(k, 0xd, std::uint8_t(2));  // how many
    }));
    MadeLayer child;
    child.start = 0x7fffffff;
    child.life = 100 * 0x1000;
    child.commands = placed(0x57, 0, 0, 0, 0, 0);
    child.commands.erase(child.commands.begin()); // its position from the parent, not a pppPoint
    EffectInstance fx(block_of(made_block({parent, child}, {triangle(1, 0, 0)}, {}, 30, false)), 0, 1);
    const EffectCamera cam{identity(), identity(), identity()};
    fx.tick(cam, nullptr);
    expect(fx.objects() == 3, "two children born");
    std::vector<EffectDraw> draws;
    fx.tick(cam, &draws);
    expect(draws.size() == 2 && near(draws[0].triangles[0].x, 6) && near(draws[0].triangles[0].z, 7),
           "each where its parent's point is");
    fx.tick(cam, nullptr);
    fx.tick(cam, nullptr);
    expect(fx.objects() == 5, "two more after the wait");
}

// stop_spawning: the never-ending parent bearing children gone, no more children, no later layer; the children
// born live out their 5 frames, then the effect is done long before its length
void test_stop_spawning()
{
    const auto made = [](bool seal) {
        MadeLayer parent;
        parent.commands.push_back(command(0xac, 0x10, {0x20, 0x70}, [](auto &k) {
            put(k, 4, std::int32_t(1));
            put(k, 8, std::int32_t(0x20));
            put(k, 0xc, std::uint8_t(3));
            put(k, 0xd, std::uint8_t(2));
        }));
        MadeLayer child;
        child.start = 0x7fffffff;
        child.life = 5 * 0x1000;
        child.commands = placed(0x57, 0, 0, 0, 0, 0);
        child.commands.erase(child.commands.begin());
        MadeLayer later;
        later.start = 4 * 0x1000;
        later.life = 20 * 0x1000;
        later.commands = placed(0x57, 0, 0, 0, 0, 0);
        EffectInstance fx(block_of(made_block({parent, child, later}, {triangle(1, 0, 0)}, {}, 60, false)), 0, 1);
        const EffectCamera cam{identity(), identity(), identity()};
        fx.tick(cam, nullptr);
        expect(fx.objects() == 3, "two children born");
        if (seal)
            fx.stop_spawning();
        int ticks = 1;
        for (; ticks < 100 && !fx.done(); ++ticks) {
            fx.tick(cam, nullptr);
            if (seal)
                expect(fx.objects() <= 2, "nothing born once sealed");
        }
        return ticks;
    };
    expect(made(false) == 60, "unsealed: played to its length");
    const int sealed = made(true);
    expect(sealed >= 5 && sealed <= 7, "sealed: done when its children's lives are over");
}

void test_vt_mime()
{
    // vertex 0 half way from (0, 0, 0) to (100, 50, -20)
    MadeLayer L;
    L.commands = placed(0x57, 0, 0, 0, 0, 0);
    L.commands.insert(L.commands.end() - 1, command(0x31, 0x18, {0x60}, [](auto &k) {
        put(k, 4, std::int32_t(0));
        put(k, 8, std::int32_t(1));
        put(k, 0xc, 0.5F);
    }));
    EffectInstance fx(block_of(made_block({L}, {triangle(0, 0, 0), triangle(100, 50, -20)}, {}, 10, false)), 0, 1);
    std::vector<EffectDraw> draws;
    const auto v = first_corner(fx, draws);
    expect(near(v.x, 50) && near(v.y, 25) && near(v.z, -10), "the blend of two models");
}

void test_textured_triangle()
{
    MadeLayer L;
    L.commands = placed(0x57, 0, 0, 0, 0, 0);
    EffectInstance fx(block_of(made_block({L}, {triangle(3, 0, 0, 2)}, {}, 10, false)), 0, 1);
    std::vector<EffectDraw> draws;
    const auto v = first_corner(fx, draws);
    expect(draws[0].tex0 != 0 && near(v.u, 1.0F) && near(draws[0].triangles[2].v, 0.5F), "kind 2's page and UV");
}

// pppDrawMdlTs3's UV scroll is in texels: one texel of the made-up page, two texels wide, is half the page
void test_uv_scroll()
{
    MadeLayer L;
    L.commands = placed(0x57, 0, 0, 0, 0, 0);
    L.commands.back() = command(0x8b, 0x28, {0x50, 0, 0x60}, [](auto &k) {
        put(k, 4, std::int32_t(0)); // the model
        put(k, 8, 1.0F);            // u: one texel
    });
    EffectInstance fx(block_of(made_block({L}, {triangle(3, 0, 0, 2)}, {}, 10, false)), 0, 1);
    std::vector<EffectDraw> draws;
    const auto v = first_corner(fx, draws);
    expect(near(v.u, 1.5F), "a texel's scroll on a page two texels wide");
}

// a vertex list naming the model one past the block's (KINGDOM HEARTS's xw_di_5000.wpn): read as counted from 1 when
// the one before holds its vertices, else refused
void test_vertex_list_counted_from_one()
{
    MadeLayer L;
    L.commands = placed(0x57, 0, 0, 0, 0, 0);
    MadeVertexList fits{1, {0, 1, 2}}, past{1, {0, 1, 3}};
    const auto block = block_of(made_block({L}, {triangle(1, 0, 0)}, {fits}, 10, false));
    expect(block->vertex_lists.size() == 1 && block->vertex_lists[0].model == 0, "model 1 of one read as model 0");
    bool refused = false;
    try {
        static_cast<void>(block_of(made_block({L}, {triangle(1, 0, 0)}, {past}, 10, false)));
    } catch (const std::runtime_error &) {
        refused = true;
    }
    expect(refused, "a vertex past model 0's: refused");
}

// a model whose header flag 2 is clear shows its front alone (KH2's CULL_BACK): of two triangles, the one
// counter-clockwise on the screen (x and y up) drawn, the clockwise one not; with flag 2 set, both
void test_back_faces_culled()
{
    MadeModel m;
    m.vertices = {{0, 0, 0}, {10, 0, 0}, {0, 10, 0}};
    MadePrimitive front, back;
    for (int q = 0; q < 3; ++q) {
        front.vertex[q] = std::uint16_t(q);
        back.vertex[q] = std::uint16_t((3 - q) % 3); // 0, 2, 1
    }
    m.primitives = {front, back};
    for (const std::uint8_t flags : {std::uint8_t(5), std::uint8_t(7)}) {
        m.flags = flags;
        MadeLayer L;
        L.commands = placed(0x57, 0, 0, 0, 0, 0);
        EffectInstance fx(block_of(made_block({L}, {m}, {}, 10, false)), 0, 1);
        std::vector<EffectDraw> draws;
        const auto v = first_corner(fx, draws);
        if (flags == 5)
            expect(draws.size() == 1 && draws[0].triangles.size() == 3 && near(draws[0].triangles[1].x, 10),
                   "one-sided: the front triangle alone");
        else
            expect(draws.size() == 1 && draws[0].triangles.size() == 6 && near(v.x, 0), "two-sided: both triangles");
    }
}

// a model's primitives in its own order, or (0x80: the key's byte 8, bit 0) in depth buckets, far first: the near
// triangle (z 0) first in the model, the far one (z 1, w 1: bucket 0) second
void test_primitive_order()
{
    MadeModel m;
    m.vertices = {{0, 0, 0}, {10, 0, 0}, {0, 10, 0}, {0, 0, 1}, {10, 0, 1}, {0, 10, 1}};
    for (const int first : {0, 3}) {
        MadePrimitive p;
        for (int q = 0; q < 3; ++q)
            p.vertex[q] = std::uint16_t(first + q);
        m.primitives.push_back(p);
    }
    for (const bool by_depth : {false, true}) {
        MadeLayer L;
        L.commands = placed(0x57, 0, 0, 0, 0, 0);
        put(L.commands.back().keys[0], 8, std::uint8_t(by_depth ? 1 : 0));
        EffectInstance fx(block_of(made_block({L}, {m}, {}, 10, false)), 0, 1);
        std::vector<EffectDraw> draws;
        const auto v = first_corner(fx, draws);
        std::vector<std::uint32_t> keys;
        for (const auto &d : draws)
            keys.insert(keys.end(), d.triangle_keys.begin(), d.triangle_keys.end());
        // by depth: each triangle in its own bucket of the instance's ordering table (setOT), a draw each
        expect(by_depth ? draws.size() == 2 && draws[0].ot < draws[1].ot && draws[0].triangle_ot.empty()
                        : draws.size() == 1 && draws[0].triangles.size() == 6,
               by_depth ? "a draw a bucket, far first" : "both triangles in one draw");
        expect(near(v.z, by_depth ? 1.0F : 0.0F), by_depth ? "the far one first by depth" : "the model's own order");
        expect(keys == (by_depth ? std::vector<std::uint32_t>{2, 0} : std::vector<std::uint32_t>{0, 2}),
               "each triangle keyed by its primitive, whatever the order");
    }
}

// a model's depth from its pppKeZCrct, 100 before the eye (z 2 w - 10): pulled 60 nearer (Pos), z / w is that of 40;
// pulled 120 the file's own is as it falls (past the eye), the settings' (set_depth_pull) held at a quarter, 25
void test_depth_pull()
{
    const struct {
        float pos, times, distance;
    } cases[] = {{-60, 1, 40}, {-120, 1, -20}, {-30, 2, 40}, {-60, 2, 25}, {-60, 1.6F, 25}};
    EffectCamera camera{identity(), identity(), identity()};
    camera.projection = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 2, 1, 0, 0, -10, 0};
    for (const auto &c : cases) {
        MadeLayer L;
        L.commands = placed(0x57, 0, 0, 100, 0, 0);
        L.commands.insert(L.commands.end() - 1, command(0x7c, 0x20, {0x60}, [&](auto &k) {
                              put(k, 12, c.pos);
                              for (std::size_t j = 0; j < 3; ++j)
                                  put(k, 0x10 + 4 * j, 1.0F);
                              put(k, 0x1c, std::uint8_t(1));
                          }));
        put(L.commands.back().keys[0], 0xc, std::uint8_t(1));
        L.commands.back().slots[2] = 0x60;
        EffectInstance fx(block_of(made_block({L}, {triangle(0, 0, 0)}, {}, 10, false)), 0, 1);
        fx.set_depth_pull(c.times);
        std::vector<EffectDraw> draws;
        fx.tick(camera, &draws);
        expect(!draws.empty() && !draws[0].triangles.empty(), "the pulled model drawn");
        const auto &v = draws[0].triangles[0];
        expect(near(v.w, 100), "drawn where it is");
        expect(std::fabs(v.z / v.w - (2 * c.distance - 10) / c.distance) < 1e-4F, "its depth at the pulled distance");
    }
}

// an instance's draws (pppPartDraw): the immediate ones (the model draw's key byte 8 bit 1: flag 4) in their order,
// then the ordering table's (a model whole at its place's bucket) -- the first layer's table draw after the second's
void test_ordering_table()
{
    MadeModel m;
    m.vertices = {{0, 0, 0}, {10, 0, 0}, {0, 10, 0}};
    m.primitives.resize(1);
    for (int q = 0; q < 3; ++q)
        m.primitives[0].vertex[q] = std::uint16_t(q);
    m.flags = 7;
    MadeLayer table, now;
    table.commands = placed(0x57, 0, 0, 0, 0, 0);
    now.commands = placed(0x57, 5, 0, 0, 0, 0);
    put(now.commands.back().keys[0], 8, std::uint8_t(2));
    EffectInstance fx(block_of(made_block({table, now}, {m}, {}, 10, false)), 0, 1);
    std::vector<EffectDraw> draws;
    const auto v = first_corner(fx, draws);
    expect(draws.size() == 2 && near(v.x, 5) && draws[0].ot < 0 && draws[1].ot >= 0,
           "the immediate draw first, the table's after");
}

} // namespace

// a bolt (pppKeTh) up from the origin, 10 a segment, toward a pppKeThTp's point on another layer at (0, aim, 0);
// its ribbon's vertices: a fan at each end, ten-vertex strips between (12 + (points - 3) x 24 + 12)
std::size_t bolt_vertices(float aim, EffectVertex &head)
{
    MadeLayer target;
    target.commands.push_back(command(0x28, 0x10, {0x20}, [&](auto &k) { put(k, 8, aim); }));
    target.commands.push_back(command(0x5d, 4, {0x20}));
    target.commands.push_back(command(0x7e, 0x18, {0x40}, [](auto &k) {
        put(k, 4, 5.0F);              // its reach
        put(k, 8, 50.0F);             // near
        put(k, 0xc, 0.0F);            // strength
        put(k, 0x10, std::int32_t(-1)); // no next point
    }));
    MadeLayer bolt;
    bolt.commands.push_back(command(0x03, 4, {0x10}));                                // ThRes8: 8 points
    bolt.commands.push_back(command(0x30, 0x10, {0x20}, [](auto &k) { put(k, 8, 1.0F); })); // up
    bolt.commands.push_back(command(0x81, 0x5c, {0x40, 0x10, 0x20}, [](auto &k) {
        put(k, 4, std::int32_t(0));    // the point: layer 0's
        put(k, 8, std::int32_t(0x40)); // its slot
        for (int j = 0; j < 4; ++j) {
            put(k, std::size_t(0xc + 2 * j), std::int16_t(128 * 128)); // the core 128 a byte
            put(k, std::size_t(0x14 + 2 * j), std::int16_t(64 * 128)); // the edges 64
        }
        put(k, 0x2c, 70.0F);   // 7 segments of 10
        put(k, 0x30, 1000.0F); // its size
        put(k, 0x34, 1.0F);    // as wide at the tail
        put(k, 0x38, 0.25F);   // the core's part
        put(k, 0x48, 100.0F);  // 10 segments a tick: grown at once
        put(k, 0x53, std::uint8_t(0xff)); // no branches
    }));
    EffectInstance fx(block_of(made_block({target, bolt}, {}, {}, 30, false)), 0, 1);
    const EffectCamera cam{identity(), identity(), identity()};
    std::vector<EffectDraw> draws;
    fx.tick(cam, &draws);
    for (const auto &d : draws)
        if (d.alpha == 0x48) {
            for (const auto &v : d.triangles)
                expect(std::isfinite(v.x) && std::isfinite(v.y), "the ribbon finite");
            head = d.triangles.at(0);
            return d.triangles.size();
        }
    return 0;
}

void test_lightning()
{
    EffectVertex head;
    expect(bolt_vertices(500, head) == 12 + 5 * 24 + 12, "8 points grown, far from the point");
    expect(near(head.x, 0) && near(head.y, 0) && near(head.r, 1) && near(head.a, 1),
           "its head fan at its start, the core's colour");
    expect(bolt_vertices(30, head) == 12 + 24 + 12, "4 points: it ends where it reaches the point");
}

// pppRyjMegaBirthUserCtrl2: its model at each of the game's matrices (none given: nothing drawn)
void test_game_matrices()
{
    MadeLayer L;
    L.commands.push_back(command(0xf0, 0x1c, {}, [](auto &k) {
        put(k, 4, std::int32_t(0xffff)); // no shape
        put(k, 0x10, std::int32_t(0));    // model 0
        for (int j = 0; j < 4; ++j)
            put(k, std::size_t(0x14 + j), std::uint8_t(0x80));
    }));
    EffectInstance fx(block_of(made_block({L}, {triangle(1, 2, 3)}, {}, 10, false)), 0, 1);
    const EffectCamera cam{identity(), identity(), identity()};
    std::vector<EffectDraw> draws;
    fx.tick(cam, &draws);
    expect(draws.empty(), "no matrices, nothing drawn");
    EffectGameMatrix g;
    g.matrix = identity();
    g.matrix[12] = 5, g.matrix[13] = 6, g.matrix[14] = 7;
    fx.set_matrices({g});
    draws.clear();
    fx.tick(cam, &draws);
    expect(draws.size() == 1 && near(draws[0].triangles[0].x, 6) && near(draws[0].triangles[0].z, 10),
           "the model at the matrix's place");
}

// pppRyjMegaBirthUserCtrl3 (0xf2, the PS3 build's RyjMegaBirthUserCtrDrawShapeLine): a line of its shape along each
// game matrix's z row, the record's length long, its count of them the length over the count apart from half the
// length behind (Final Xemnas's lasers: 8 a metre long)
void test_shape_line()
{
    EffectBlock b;
    EffectShapeLayer sl;
    sl.corners = {{{-1, -1}, {1, -1}, {-1, 1}, {1, 1}}};
    sl.rect = {0, 0, 1, 1};
    sl.colour = {0x80, 0x80, 0x80, 0x80};
    EffectShapeFrame f;
    f.loop = true;
    f.layers = {sl};
    b.shapes.push_back(EffectShape{{f}});
    std::vector<std::uint8_t> key = made_key(0, 0x20);
    put(key, 4, std::int32_t(0));            // shape 0
    put(key, 8, std::uint32_t(0x80808080u)); // its colour
    put(key, 0xc, 6.0F);                     // its size
    put(key, 0x10, 100.0F);                  // the line's length
    put(key, 0x14, std::int32_t(8));         // how many along it
    EffectLayer layer;
    layer.life = 10 * 0x1000;
    layer.commands.push_back(EffectCommand{0xf2, {key}, {}});
    EffectEmitter e;
    e.length = 10 * 0x1000;
    e.layers = {layer};
    b.emitters.push_back(e);
    EffectInstance fx(std::make_shared<const EffectBlock>(b), 0, 1);
    EffectGameMatrix g;
    g.matrix = identity();
    g.plain = false;
    g.bytes = {0x80, 0, 0, 10};
    fx.set_matrices({g});
    const EffectCamera cam{identity(), identity(), identity()};
    std::vector<EffectDraw> draws;
    fx.tick(cam, &draws);
    expect(draws.size() == 8, "eight sprites along the line");
    for (std::size_t i = 0; i < draws.size() && i < 8; ++i)
        expect(!draws[i].triangles.empty() && near(draws[i].triangles[0].z, -50.0F + 12.5F * float(i)),
               "each the length over the count further, from half the length behind");
}

// the screen's distortions: a camera 100 in front (w the depth: x / w the screen's -1..1), a model's corner at x 10
EffectCamera looking_from_100() {
    EffectCamera c{identity(), identity(), identity()};
    c.view[14] = 100.0F;
    c.projection = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, -1, 0};
    return c;
}

// pppSnoMdlDttNorm (0xee) of model 0: its strength `t`, ztest and blend bytes
MadeCommand dtt_norm(float t, std::uint8_t ztest = 0, std::uint8_t blend = 0) {
    return command(0xee, 0x20, {0x60, 0x50}, [&](auto& k) {
        put(k, 4, std::int32_t(0));  // the model
        put(k, 8, t);                // DttX
        k[0x14] = 1;                 // Page: the last frame
        k[0x17] = ztest;
        k[0x1c] = blend;
    });
}

// a lit triangle (kind 1) whose corners' normals all point along z (away from the camera)
MadeModel lit_triangle() {
    MadeModel m;
    m.vertices = {{10, 0, 0}, {0, 0, 0}, {0, 1, 0}};
    m.normals = {{0, 0, 4096}};
    MadePrimitive p;
    p.kind = 1;
    p.vertex[0] = 0;
    p.vertex[1] = 1;
    p.vertex[2] = 2;
    m.primitives.push_back(p);
    return m;
}

void test_model_normals() {
    const auto block = block_of(made_block({}, {lit_triangle()}, {}, 10, false));
    const auto& m = block->models.at(0);
    expect(m.normals.size() == 1 && near(m.normals[0][2], 1.0F) && near(m.normals[0][0], 0.0F) &&
               m.primitives.at(0).normal[0] == 0,
           "a lit triangle's normals read (4.12 fixed)");
}

// each corner drawn at its own place, showing the screen where it lies moved along its normal by the strength
void test_screen_distortion_along_normals() {
    for (const float t : {0.0F, 50.0F}) {
        MadeLayer L;
        L.commands = placed(0x57, 0, 0, 0, 0, 0);
        L.commands.back() = dtt_norm(t);
        EffectInstance fx(block_of(made_block({L}, {lit_triangle()}, {}, 10, false)), 0, 1);
        std::vector<EffectDraw> draws;
        fx.tick(looking_from_100(), &draws);
        expect(draws.size() == 1 && draws[0].screen && draws[0].triangles.size() == 3, "a screen draw");
        const auto& v = draws.at(0).triangles.at(0);
        // drawn at x 10 / 100; showing x 10 / (100 + t): moved away, nearer the middle
        expect(near(v.x / v.w, 0.1F) && near(v.u, 0.5F + 0.5F * 10.0F / (100.0F + t)) && near(v.v, 0.5F),
               "a corner showing the screen where it lies moved along its normal");
        expect(draws[0].depth_test && draws[0].alpha == 0x44, "depth tested, blended 0x44 by default");
    }
    MadeLayer L;
    L.commands = placed(0x57, 0, 0, 0, 0, 0);
    L.commands.back() = dtt_norm(0.0F, 1, 0x48);
    EffectInstance fx(block_of(made_block({L}, {lit_triangle()}, {}, 10, false)), 0, 1);
    std::vector<EffectDraw> draws;
    fx.tick(looking_from_100(), &draws);
    expect(draws.size() == 1 && !draws[0].depth_test && draws[0].alpha == 0x48, "ztest set: not tested; its blend");
}

// pppKeMdlDtt (0x91): a plain triangle's corners moved away from the object's middle, across the screen alone
void test_screen_distortion_from_middle() {
    MadeLayer L;
    L.commands = placed(0x57, 0, 0, 0, 0, 0);
    L.commands.back() = command(0x91, 0x18, {0x60, 0x50}, [](auto& k) {
        put(k, 4, std::int32_t(0));  // the model
        put(k, 8, 10.0F);            // DttX
        k[0x14] = 1;                 // Page
    });
    // the colour slot's first byte shows it (pppKeMdlDttDraw)
    EffectInstance fx(block_of(made_block({L}, {triangle(10, 0, 0)}, {}, 10, false)), 0, 1);
    std::vector<EffectDraw> draws;
    fx.tick(looking_from_100(), &draws);
    expect(draws.size() == 1 && draws[0].screen, "a screen draw");
    const auto& v = draws.at(0).triangles.at(0);
    expect(near(v.x / v.w, 0.1F) && near(v.u, 0.5F + 0.5F * 20.0F / 100.0F) && near(v.v, 0.5F),
           "a corner moved 10 away from the middle, at its own depth");
}

// pppRyjMegaBirthModelFilter (0xe5), a smoke's sheets about the camera: KH2's tested against the depth, KH1's
// (sub_140343510) drawn over all there is, in the run's order
void test_filter_untested_in_kh1()
{
    for (const bool kh1 : {false, true}) {
        MadeLayer L;
        L.commands.push_back(command(0xe5, 0xf8, {0x60, 0x50, 0x40}, [](auto &k) {
            put(k, 4, std::int32_t(0));    // the model
            put(k, 0xa, std::uint16_t(8)); // so many sheets, all born at once
            put(k, 0xc, std::uint16_t(8));
            put(k, 0x10, std::int16_t(-1)); // they do not age
            k[0x34 + 3] = 0x40;             // their alpha: a random part of it
            for (std::size_t j = 0; j < 3; ++j)
                put(k, 0x68 + 4 * j, 1.0F); // size
            put(k, 0xb8, 1.0F);             // their way
            put(k, 0xd8, 500.0F);           // the ball
            put(k, 0xd4, 1.0F);
            put(k, 0xe0, 1.0F);
        }));
        EffectInstance fx(block_of(made_block({L}, {triangle(1, 2, 3)}, {}, 30, false)), 0, 1);
        fx.set_kh1(kh1);
        std::vector<EffectDraw> draws;
        for (int t = 0; t < 4; ++t) {
            draws.clear();
            fx.tick(looking_from_100(), &draws);
        }
        expect(!draws.empty(), "some of the sheets drawn");
        for (const EffectDraw &d : draws)
            expect(d.depth_test == !kh1 && !d.depth_write && (d.ot < 0) == kh1, "a sheet's depth test and order");
    }
}

int main()
{
    try {
        test_reading();
        test_run();
        test_emitter_header();
        test_hold_and_stop();
        test_stopped_draw();
        test_unknown_command_refused();
        test_rotation_orders();
        test_random_ranges();
        test_point_ap();
        test_stop_spawning();
        test_vt_mime();
        test_textured_triangle();
        test_primitive_order();
        test_depth_pull();
        test_ordering_table();
        test_back_faces_culled();
        test_vertex_list_counted_from_one();
        test_uv_scroll();
        test_lightning();
        test_game_matrices();
        test_shape_line();
        test_model_normals();
        test_screen_distortion_along_normals();
        test_screen_distortion_from_middle();
        test_filter_untested_in_kh1();
    } catch (const std::exception &e) {
        std::fprintf(stderr, "kh2 effect: %s\n", e.what());
        return 1;
    }
    std::printf("kh2 effect: all checks passed\n");
    return 0;
}
