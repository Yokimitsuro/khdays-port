#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "khdays/assets/kh1_map.h"

// A KINGDOM HEARTS FINAL MIX room made here byte by byte as the reader expects it (docs/FORMATS.md, "KINGDOM HEARTS
// FINAL MIX's rooms"): an .mvbl of two textures (one in the picture buffer's spare bits and a plain page, named the
// other way round) and one mesh, a strip of two triangles on the first; seventeen plain pages, the last unnumbered; a
// .bin's collision entry; a .bin's entry table and an .img's header; a .gvbl, a sky of two groups.

namespace {

using Bytes = std::vector<std::uint8_t>;
namespace kh1 = khdays::assets::kh1;

void expect(bool ok, const std::string& what) {
    if (!ok)
        throw std::runtime_error(what);
}

struct Writer final {
    Bytes b;
    void u8(unsigned v) {
        b.push_back(static_cast<std::uint8_t>(v));
    }
    void u32(std::uint32_t v) {
        for (int i = 0; i < 4; ++i)
            u8((v >> (8 * i)) & 0xFF);
    }
    void u64(std::uint64_t v) {
        u32(static_cast<std::uint32_t>(v));
        u32(static_cast<std::uint32_t>(v >> 32));
    }
    void f32(float v) {
        std::uint32_t w;
        std::memcpy(&w, &v, 4);
        u32(w);
    }
    void zeros(std::size_t n) {
        b.insert(b.end(), n, 0);
    }
};

// TEX0 of a page at `page` of kind `kind`; CLAMP region-clamped (2) or repeated (3) both ways.
void texture(Writer& w, std::uint32_t page, unsigned kind, unsigned wrap) {
    w.u64(page | (static_cast<std::uint64_t>(kind) << 20));
    w.u64(wrap | (wrap << 2));
}

struct Tex final {
    std::uint32_t page;
    unsigned kind, wrap;
};

// An .mvbl of `textures` and one mesh, a strip of two triangles, on texture `on`.
Bytes mvbl(const std::vector<Tex>& textures, std::size_t on) {
    Writer w;
    w.u32(0x9696);
    w.u32(1);  // meshes
    w.u32(static_cast<std::uint32_t>(textures.size()));
    w.u32(0);
    for (const auto& t : textures)
        texture(w, t.page, t.kind, t.wrap);
    w.zeros(0x80);  // the mesh's box
    w.u32(0x11111111);
    w.u32(0x22222222);
    w.u32(0x33333333);
    w.u32(0x44444444);
    const std::size_t table = w.b.size();
    w.u32(0x30000000);
    w.u32(static_cast<std::uint32_t>(table + 16));
    w.zeros(8);
    // the mesh
    w.u32(0x01234567);
    w.u32(1);
    w.zeros(8);
    w.u32(572);
    w.u32(4);
    w.zeros(8);
    texture(w, textures[on].page, textures[on].kind, textures[on].wrap);
    const std::array<std::array<float, 3>, 4> at{{{0, 0, 0}, {100, 0, 0}, {0, -50, 0}, {100, -50, 200}}};
    const std::array<std::uint32_t, 4> ends{0x1000, 0x1000, 1, 2};
    for (std::size_t k = 0; k < 4; ++k) {
        w.f32(at[k][0]);
        w.f32(at[k][1]);
        w.f32(at[k][2]);
        w.u32(0x80404020U);  // R 0x20 G 0x40 B 0x40 A 0x80
        w.f32(static_cast<float>(k) * 2);
        w.f32(0.5F);
        w.u32(ends[k]);
        w.u32(0);
    }
    return w.b;
}

Bytes plain_dds() {
    Writer w;
    for (const char c : std::string("DDS "))
        w.u8(static_cast<unsigned char>(c));
    w.u32(124);
    w.u32(0);
    w.u32(1);  // height
    w.u32(1);  // width
    w.zeros(76 - w.b.size());
    w.u32(32);
    w.u32(0x41);
    w.u32(0);
    w.u32(32);
    w.u32(0x00FF0000U);
    w.u32(0x0000FF00U);
    w.u32(0x000000FFU);
    w.u32(0xFF000000U);
    w.zeros(128 - w.b.size());
    w.u32(0xFFFFFFFFU);
    return w.b;
}

void test_room() {
    // in the picture buffer's spare bits (named after the plain pages), a plain page; the mesh on the first
    const Bytes data = mvbl({{0x0, 0x1b, 3}, {0x2600, 0x13, 2}}, 0);
    const auto folder = std::filesystem::temp_directory_path() / "khdays_kh1_map_test";
    std::filesystem::create_directories(folder);
    const auto picture = folder / "-1f900.dds";
    {
        const Bytes dds = plain_dds();
        std::ofstream(picture, std::ios::binary)
            .write(reinterpret_cast<const char*>(dds.data()), static_cast<std::streamsize>(dds.size()));
    }
    std::map<std::string, int> written;
    std::vector<std::string> asked;
    const auto made = kh1::room_model(
        data.data(), data.size(), "tw99_01", kh1::ImgPages{0xf900, 2},
        [&](const std::string& name) {
            asked.push_back(name);
            return name == "1f900" ? picture : std::filesystem::path();
        },
        [&](const std::string& file, const khdays::assets::DecodedTexture& t) { written[file] = t.width; });
    // the plain page first (f900), the spare bits' page after it (1f900): the mesh's texture is the second
    expect(asked == std::vector<std::string>{"1f900"},
           "its texture named by its page's place: " + (asked.empty() ? std::string("-") : asked.front()));
    expect(made.report.empty(), "nothing left out: " + (made.report.empty() ? std::string() : made.report.front()));
    expect(written.size() == 1 && written["1f900.png"] == 1, "its picture written once");
    const auto& scene = made.scene;
    expect(scene.materials.size() == 1 && scene.materials[0].texture == "1f900.png" &&
               scene.materials[0].repeat == std::array<bool, 2>{true, true} && scene.materials[0].double_sided,
           "one material, its picture, repeated, both sides");
    const auto& p = scene.meshes.at(0).primitives.at(0);
    // two triangles: the strip's third vertex ends the first, the fourth (odd) the second turned
    expect(p.indices == std::vector<std::uint32_t>{0, 1, 2, 2, 1, 3}, "the strip's triangles");
    expect(std::fabs(p.positions[2][1] - 50) < 1e-4F && std::fabs(p.positions[3][2] + 200) < 1e-4F,
           "turned upright: y and z negated");
    expect(p.colors[0] == std::array<std::uint8_t, 4>{0x40, 0x80, 0x80, 0xFF}, "colours doubled from the PS2's");
    expect(std::fabs(p.uvs[3][0] - 6) < 1e-4F, "uv as written");
    // not an .mvbl
    bool threw = false;
    try {
        const Bytes junk(64, 0);
        (void)kh1::room_model(junk.data(), junk.size(), "x", {}, {}, {});
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "a file that is no .mvbl refused");
    std::filesystem::remove_all(folder);
}

// The PC's index builder (sub_140121290) skips a vertex with bit 0x1000 among other bits and turns one with bit 1; a
// strip with bit 0 or 1 in any vertex is drawn one-sided (sub_14019A020)
void test_strip_sides() {
    std::vector<kh1::RawVertex> v(5);
    const std::array<std::uint32_t, 5> ends{0x1000, 0x1000, 0, 0xc1000, 2};
    for (std::size_t k = 0; k < v.size(); ++k)
        v[k].ends = ends[k];
    const auto tris = kh1::strip_triangles(v);
    expect(tris.size() == 2, "the 0xc1000 vertex ends no triangle");
    expect(tris[0] == std::array<std::uint32_t, 3>{0, 1, 2} && tris[1] == std::array<std::uint32_t, 3>{3, 2, 4},
           "the turned triangle's corners");
    expect(kh1::strip_one_sided(v), "a turned vertex makes the strip one-sided");
    v[4].ends = 0;
    expect(!kh1::strip_one_sided(v), "a strip without bit 0 or 1 is two-sided");
}

void test_seventeenth_plain_page() {
    // seventeen plain pages: the remaster numbers sixteen; the seventeenth's picture is the one without a number
    std::vector<Tex> textures;
    for (std::uint32_t page = 0; page < 17; ++page)
        textures.push_back({0x2600 + page * 0x100, 0x13, 2});
    const Bytes data = mvbl(textures, 16);
    std::vector<std::string> asked;
    (void)kh1::room_model(data.data(), data.size(), "dc99_01", kh1::ImgPages{0x13100, 17},
                          [&](const std::string& name) {
                              asked.push_back(name);
                              return std::filesystem::path();
                          },
                          {});
    expect(asked == std::vector<std::string>{"_NoName"},
           "the seventeenth plain page's picture: " + (asked.empty() ? std::string("-") : asked.front()));
}

// A .bin whose one entry is a collision: a triangle and a four-sided face on four vertices, y down, their corners
// against their normal (up: -y), as KH1's run.
void test_collision() {
    Writer w;
    w.u32(1);
    w.zeros(12);
    w.u32(0x20);  // the entry
    const std::size_t length_at = w.b.size();
    w.u32(0);
    w.zeros(0x20 - w.b.size());
    const std::size_t entry = w.b.size();
    // its sections: none, the vertices (4 x 12), the normals (1 x 8), the faces (2 x 20), four none
    const std::array<std::uint32_t, 8> lengths{0, 48, 8, 40, 0, 0, 0, 0};
    std::uint32_t at = 0x48;
    for (const auto length : lengths) {
        w.u32(at);
        w.u32(length);
        at += length;
    }
    w.u32(at);
    w.u32(0);
    for (const auto& v : {std::array<float, 3>{0, 0, 0}, {100, 0, 0}, {100, 0, 100}, {0, -50, 100}}) {
        w.f32(v[0]);
        w.f32(v[1]);
        w.f32(v[2]);
    }
    for (const int c : {0, -8192, 0, 0}) {  // up, y down
        w.u8(static_cast<unsigned>(c) & 0xFF);
        w.u8((static_cast<unsigned>(c) >> 8) & 0xFF);
    }
    // the second: event 3's, of area group 2, its flags type 11 (0xB0), the camera passing (8), a ledge (0x400)
    const std::array<std::array<unsigned, 3>, 2> fields{{{0, 0, 0}, {3, 2, 0x4B8}}};
    for (std::size_t f = 0; f < 2; ++f) {
        const std::array<int, 4> c = f == 0 ? std::array<int, 4>{0, 2, 1, -1} : std::array<int, 4>{0, 3, 2, 1};
        for (const int i : c) {
            w.u8(static_cast<unsigned>(i) & 0xFF);
            w.u8((static_cast<unsigned>(i) >> 8) & 0xFF);
        }
        w.u8(0);  // its normal: the first
        w.u8(0);
        w.u8(fields[f][0]);
        w.u8(fields[f][1]);
        w.zeros(4);
        w.u32(fields[f][2]);
    }
    const auto length = static_cast<std::uint32_t>(w.b.size() - entry);
    for (int i = 0; i < 4; ++i)
        w.b[length_at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(length >> (8 * i));
    const auto scene = kh1::collision_scene(w.b.data(), w.b.size(), "tw99_01");
    const auto& p = scene.meshes.at(0).primitives.at(0);
    expect(p.indices.size() == 9, "a triangle and a four-sided face as two: " + std::to_string(p.indices.size() / 3));
    bool upright = false;  // its fourth corner (0, -50, 100) at (0, 50, -100)
    for (const auto& q : p.positions)
        upright = upright || (std::fabs(q[1] - 50) < 1e-4F && std::fabs(q[2] + 100) < 1e-4F);
    expect(upright, "turned upright as the model");
    for (std::size_t i = 0; i < p.positions.size(); i += 3) {
        const auto& a = p.positions[i];
        const auto& b = p.positions[i + 1];
        const auto& c = p.positions[i + 2];
        const float up = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]);
        expect(up > 0, "triangle " + std::to_string(i / 3) + " facing up, as its normal");
    }
    const auto faces = kh1::read_collision(w.b.data(), w.b.size());
    expect(faces.size() == 3, "three faces read: " + std::to_string(faces.size()));
    expect(faces[0].flags == 0 && faces[0].trigger == 0 && faces[0].group == 0, "the first's fields");
    expect(faces[1].flags == 0x4B8 && faces[1].trigger == 3 && faces[1].group == 2 && faces[2].flags == 0x4B8,
           "the four-sided face's fields on both its triangles");
    bool threw = false;
    try {
        Writer bin;  // no entries
        bin.u32(0);
        bin.zeros(12);
        (void)kh1::collision_scene(bin.b.data(), bin.b.size(), "x");
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "a .bin with no collision refused");
}

// A .bin of ten entries whose first and tenth are a collision with its grid: two cells along x, the first's nodes the
// second then the first, each node one face; its faces' stored normal (up: -y) and planes' w as KH1's queries read them.
Bytes collision_set_bin(bool tenth) {
    Writer s;  // the collision: nine sections after its 0x48-byte header
    const std::array<std::uint32_t, 9> lengths{48, 48, 8, 40, 16, 8, 8, 8, 56};
    std::uint32_t at = 0x48;
    for (const auto length : lengths) {
        s.u32(at);
        s.u32(length);
        at += length;
    }
    s.f32(-10);  // the grid: x from -10 by 100, 2 cells; z from -10 by 200, 1
    s.zeros(4);
    s.f32(100);
    s.u32(2);
    s.zeros(16);
    s.f32(-10);
    s.zeros(4);
    s.f32(200);
    s.u32(1);
    for (const auto& v : {std::array<float, 3>{0, 0, 0}, {100, 0, 0}, {100, 0, 100}, {0, -50, 100}})
        for (const float c : v)
            s.f32(c);
    for (const int c : {0, -8192, 0, 0}) {
        s.u8(static_cast<unsigned>(c) & 0xFF);
        s.u8((static_cast<unsigned>(c) >> 8) & 0xFF);
    }
    for (std::size_t f = 0; f < 2; ++f) {
        const std::array<int, 4> c = f == 0 ? std::array<int, 4>{0, 2, 1, -1} : std::array<int, 4>{0, 3, 2, 1};
        for (const int i : c) {
            s.u8(static_cast<unsigned>(i) & 0xFF);
            s.u8((static_cast<unsigned>(i) >> 8) & 0xFF);
        }
        s.zeros(4);
        s.f32(f == 0 ? 0.0F : 5.0F);
        s.u32(f == 0 ? 0x10000U : 0x31U);
    }
    s.zeros(16);
    s.u32(0);  // the cells: the first's list, the second none
    s.u32(0xFFFFFFFFU);
    s.u32(0);  // the nodes
    s.u32(28);
    for (const unsigned v : {2U, 1U, 0U}) {  // the first cell's list: two nodes, the second first
        s.u8(v);
        s.u8(0);
    }
    s.zeros(2);
    for (std::size_t n = 0; n < 2; ++n) {
        for (const float c : {0.0F, -50.0F, 0.0F, 100.0F, 0.0F, 100.0F})
            s.f32(c);
        s.u8(1);
        s.u8(0);
        s.u8(static_cast<unsigned>(n));
        s.u8(0);
    }
    Writer w;
    w.u32(10);
    w.zeros(12);
    const std::uint32_t entry = 0x10 + 10 * 8;
    for (std::size_t e = 0; e < 10; ++e) {
        const bool holds = e == 0 || (e == 9 && tenth);
        w.u32(holds ? entry : 0);
        w.u32(holds ? static_cast<std::uint32_t>(s.b.size()) : 0);
    }
    w.b.insert(w.b.end(), s.b.begin(), s.b.end());
    return w.b;
}

// The fifth entry: the sixteen colours a room gives what stands in it, which a face names by its flags' bits 11 to 14
void test_ground_colours() {
    Writer w;
    w.u32(5);
    w.zeros(12);
    for (std::uint32_t e = 0; e < 5; ++e) {
        w.u32(e == 4 ? 0x10 + 5 * 8 : 0);
        w.u32(e == 4 ? 256 : 0);
    }
    for (std::uint32_t i = 0; i < 16; ++i)
        for (const std::uint32_t v : {i, 128U, i == 3 ? 300U : 0U, 64U})
            w.u32(v);
    const auto colours = kh1::read_ground_colours(w.b.data(), w.b.size());
    expect(colours[15] == std::array<std::uint8_t, 4>{15, 128, 0, 64} && colours[3][2] == 255, "the colours read");
    static_assert(kh1::ground_colour(0x29811U) == 3U);
    bool threw = false;
    try {
        (void)kh1::read_ground_colours(w.b.data(), w.b.size() - 64);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "a .bin cut short refused");
}

void test_collision_set() {
    const Bytes bin = collision_set_bin(true);
    expect(kh1::camera_collision_entry(bin.data(), bin.size()) == 9, "the camera's own collision: the tenth entry");
    const Bytes none = collision_set_bin(false);
    expect(kh1::camera_collision_entry(none.data(), none.size()) == 0, "an empty tenth entry: the room's");
    const auto set = kh1::read_collision_set(bin.data(), bin.size(), 9);
    expect(set.vertices.size() == 4 && set.vertices[3][1] == -50.0F, "the vertices in the file's axes");
    expect(set.faces.size() == 2 && set.faces[0].corners[3] == -1 && set.faces[1].corners[3] == 1,
           "a triangle and a four-sided face");
    expect(set.faces[1].normal[1] == -1.0F && set.faces[1].w == 5.0F && set.faces[1].flags == 0x31U,
           "the stored normal, plane and flags");
    expect(set.cells == std::array<int, 2>{2, 1} && set.step[0] == 100.0F && set.origin[1] == -10.0F, "the grid");
    expect(set.cell_nodes.size() == 2 && set.cell_nodes[0] == std::vector<std::uint16_t>{1, 0} &&
               set.cell_nodes[1].empty(),
           "the cells' nodes in their order");
    expect(set.nodes.size() == 2 && set.nodes[1].faces == std::vector<std::uint16_t>{1} &&
               set.nodes[0].box[1] == -50.0F,
           "the nodes' boxes and faces");
    bool threw = false;
    try {
        (void)kh1::read_collision_set(none.data(), none.size(), 9);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "an empty entry refused");
}

void test_bin_and_img() {
    Writer bin;
    bin.u32(2);
    bin.zeros(12);
    bin.u32(0x20);
    bin.u32(4);
    bin.u32(0x24);
    bin.u32(8);
    bin.zeros(0x2c - bin.b.size());
    const auto entries = kh1::bin_entries(bin.b.data(), bin.b.size());
    expect(entries.size() == 2 && entries[1].offset == 0x24 && entries[1].size == 8, "the .bin's entries");
    bin.b[0x1c] = 0x40;  // the second entry past the end
    bool threw = false;
    try {
        (void)kh1::bin_entries(bin.b.data(), bin.b.size());
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "an entry past the end refused");
    Writer img;
    for (const std::uint32_t v : {0x40U, 0U, 0x40U, 0xc0U, 0x100U, 0xf800U, 0xf900U, 0x130000U})
        img.u32(v);
    const auto pages = kh1::img_pages(img.b.data(), img.b.size());
    expect(pages.at == 0xf900 && pages.count == 0x13, "the .img's pages");
    // its settings block at its u32 +8 (0x40 here): the fog's bytes at +33, the sky's turn +52, near +56, far +60,
    // the scrolls from +64
    img.zeros(0x40 + 0xc0 - img.b.size());
    for (const auto& [at, v] : {std::pair<std::size_t, unsigned>{33, 96}, {34, 255}, {35, 10}, {36, 20}, {37, 30}})
        img.b[0x40 + at] = static_cast<std::uint8_t>(v);
    for (const auto& [at, v] : {std::pair<std::size_t, float>{52, 0.5F}, {56, 2000.0F}, {60, 100000.0F}, {72, 8192.0F}})
        std::memcpy(img.b.data() + 0x40 + at, &v, sizeof(v));
    const auto settings = kh1::read_settings(img.b.data(), img.b.size());
    expect(settings.fog_min == 96 && settings.fog_max == 255 && settings.fog_color[2] == 30,
           "the fog's limits, colour");
    expect(settings.fog_near == 2000.0F && settings.fog_far == 100000.0F && settings.sky_turn == 0.5F,
           "the fog's distances, the sky's turn");
    expect(settings.scroll[1][0] == 0.5F && settings.scroll[0][0] == 0.0F, "the scrolls over 16384");
}

// A .gvbl of two groups on one picture: a strip of two triangles, then one triangle fading by its vertices' alpha.
void test_sky() {
    Writer w;
    w.u32(0x4989);
    w.zeros(12);
    w.u32(0x44444444);
    w.u32(2);  // groups
    w.zeros(8);
    const std::array<std::uint32_t, 2> counts{4, 3};
    for (std::size_t g = 0; g < 2; ++g) {
        w.u32(g == 0 ? 0x25c : 0x21c);  // both kinds of group (Deep Jungle's tz00_08 has a 0x21c)
        w.u32(counts[g]);
        w.zeros(8);
        w.u32(0x1e2a50);  // its picture's offset
        w.u32(0);
        w.u32(g == 0 ? 0 : 5);
        w.u32(0);
        for (std::uint32_t k = 0; k < counts[g]; ++k) {
            w.f32(static_cast<float>(k) * 1000);
            w.f32(-6000);  // y down: above
            w.f32(static_cast<float>(k % 2) * 1000);
            w.u32(g == 0 ? 0x80808080U : 0x20808080U);
            w.f32(0);
            w.f32(1);
            w.u32(k < 2 ? 0x1000 : 1);
            w.u32(0);
        }
    }
    const auto folder = std::filesystem::temp_directory_path() / "khdays_kh1_sky_test";
    std::filesystem::create_directories(folder);
    const auto picture = folder / "-1e2a50.dds";
    {
        const Bytes dds = plain_dds();
        std::ofstream(picture, std::ios::binary)
            .write(reinterpret_cast<const char*>(dds.data()), static_cast<std::streamsize>(dds.size()));
    }
    kh1::Room room;
    room.scene.name = "tw99_02";
    room.scene.nodes.push_back({"tw99_02", -1});
    std::vector<std::string> asked;
    std::map<std::string, int> written;
    const auto find = [&](const std::string& name) {
        asked.push_back(name);
        return name == "1e2a50" ? picture : std::filesystem::path();
    };
    const auto write = [&](const std::string& file, const khdays::assets::DecodedTexture& t) {
        written[file] = t.width;
    };
    kh1::add_sky(&room, w.b.data(), w.b.size(), find, write);
    kh1::add_sky(&room, w.b.data(), w.b.size(), find, write);  // a second sky on the same picture
    const auto groups = kh1::read_sky(w.b.data(), w.b.size());
    expect(groups.size() == 2 && groups[0].picture == 0x1e2a50 && groups[0].vertices.size() == 4 &&
               groups[1].vertices.size() == 3,
           "the raw groups, their picture and vertices");
    const auto& scene = room.scene;
    expect(room.report.empty(), "nothing left out: " + (room.report.empty() ? std::string() : room.report.front()));
    expect(scene.nodes.size() == 2 && scene.nodes[1].sky && scene.nodes[1].parent == 0, "one sky node, under the root");
    expect(asked == std::vector<std::string>{"1e2a50"} && written.size() == 1 && written["sky_1e2a50.png"] == 1,
           "its picture asked and written once");
    expect(scene.materials.size() == 1 && scene.materials[0].texture == "sky_1e2a50.png" &&
               scene.materials[0].alpha_mode == khdays::assets::NeutralMesh::AlphaMode::blend,
           "one blended material");
    expect(scene.meshes.size() == 4 && scene.meshes[1].node == 1, "a mesh a group, on the sky node");
    const auto& strip = scene.meshes[0].primitives.at(0);
    const auto& fading = scene.meshes[1].primitives.at(0);
    expect(strip.indices.size() == 6 && fading.indices.size() == 3, "the groups' triangles, each after the last");
    expect(std::fabs(strip.positions[0][1] - 6000) < 1e-4F, "turned upright: above");
    expect(fading.colors[0][3] == 0x40, "its vertices' alpha kept");
    bool threw = false;
    try {
        const Bytes junk(64, 0);
        kh1::add_sky(&room, junk.data(), junk.size(), find, write);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "a file that is no .gvbl refused");
    std::filesystem::remove_all(folder);
}

// A .ard container of `entries`: u32 count, count + 1 offsets from it, the entries after.
Bytes container(const std::vector<Bytes>& entries) {
    Writer w;
    w.u32(static_cast<std::uint32_t>(entries.size()));
    auto at = static_cast<std::uint32_t>(8 + 4 * entries.size());
    for (const Bytes& e : entries) {
        w.u32(at);
        at += static_cast<std::uint32_t>(e.size());
    }
    w.u32(at);
    for (const Bytes& e : entries)
        w.b.insert(w.b.end(), e.begin(), e.end());
    return w.b;
}

void joint(Writer& w, std::array<float, 3> rotation, std::array<float, 3> place, std::uint32_t parent) {
    for (float s : {1.0F, 1.0F, 1.0F, 0.0F})
        w.f32(s);
    for (float r : rotation)
        w.f32(r);
    w.u32(0);
    for (float t : place)
        w.f32(t);
    w.u32(parent);
}

void test_objects() {
    const float pi = 3.14159265F;
    // a kind: its MOBJ (its model at +0x40), two joints, the second 100 above the first and turned a quarter about z
    Writer mobj;
    mobj.u32(0x4a424f4d);
    mobj.zeros(28);
    mobj.u32(0x40);
    mobj.zeros(0x40 - 36);
    mobj.u32(2);
    mobj.u32(8);
    joint(mobj, {0, 0, 0}, {0, 0, 0}, 0x3ff);
    joint(mobj, {0, 0, pi / 2}, {0, -100, 0}, 0);
    // program 0: an object of kind 0 (id byte 2: 4) at x 1000, twice its size, turned half about y; a party member
    Writer actors;
    actors.u32(2);
    for (std::uint32_t id : {0x40000U, 0x30000U}) {
        const std::size_t start = actors.b.size();
        actors.u32(id);
        actors.zeros(24);
        for (float f : {1000.0F, 0.0F, 0.0F, 0.0F, 2.0F, 2.0F, 2.0F, 0.0F, pi, 0.0F})
            actors.f32(f);
        actors.zeros(84 - (actors.b.size() - start));
        actors.u8(3);
        actors.u8(0);
        actors.u8(0);
        actors.zeros(104 - (actors.b.size() - start));
        for (char c : std::string("mo_test"))
            actors.u8(static_cast<unsigned char>(c));
        actors.zeros(0x78 - (actors.b.size() - start));
    }
    std::vector<Bytes> root{container({container({mobj.b})})};
    root.resize(6);
    root.push_back(container({actors.b}));
    const Bytes ard = container(root);
    const auto placed = kh1::read_actors(ard.data(), ard.size(), 0);
    expect(placed.size() == 1 && placed[0].name == "mo_test" && placed[0].role == 3 && placed[0].kind == 0 &&
               placed[0].position[0] == 1000.0F && placed[0].rotation[1] == pi,
           "the program's one object");
    kh1::ObjectModel model;
    expect(kh1::read_object_model(ard.data(), ard.size(), 0, &model), "its kind's model");
    expect(model.model == 36 + 12 + 12 + 0x40 && model.joints.size() == 2 && model.joints[1].parent == 0,
           "its model's place and skeleton");
    // its .cvbl: one mesh (kind 8, texture 1), joint 1 as slot 0, a blended triangle
    Writer c;
    c.u32(0x4126);
    c.u32(1);
    c.zeros(8);
    c.u32(0x080000);
    c.u32(1);
    c.u32(0);
    c.u32(0x20);
    c.zeros(16);  // the marks
    c.u32(0x11);
    c.u32(0x80);
    c.u32(1);
    c.u32(0);
    c.zeros(0x70);
    c.u32(1);
    c.u32(32 + 48 * 3);
    c.u32(3);
    c.u32(0);
    c.u32(0x7c);
    c.zeros(12);
    for (int k = 0; k < 3; ++k) {
        c.zeros(12);
        c.u8(0);
        c.u8(0);
        c.u8(k < 2 ? 0x00 : 0x01);
        c.u8(k < 2 ? 0x10 : 0x00);
        c.f32(0.5F);
        c.f32(0.25F);
        c.f32(1);
        c.zeros(4);
        c.f32(k == 1 ? 10.0F : 0.0F);
        c.f32(k == 2 ? 10.0F : 0.0F);
        c.zeros(8);
    }
    c.u32(0x8000);
    c.u32(0);
    const auto posed = kh1::pose_object(c.b.data(), c.b.size(), model, placed[0]);
    expect(posed.skipped == 0 && posed.strips.size() == 1 && posed.strips[0].texture == 1 &&
               posed.strips[0].prim == 0x7c && posed.strips[0].vertices.size() == 3,
           "one blended strip of texture 1");
    expect(kh1::strip_triangles(posed.strips[0].vertices).size() == 1, "one triangle");
    // (10, 0, 0) on joint 1: turned to (0, 10, 0), raised to (0, -90, 0), the model's y up made KH1's down (0, 90,
    // 0), doubled, half a turn about y, then at x 1000
    const auto& p = posed.strips[0].vertices[1].position;
    expect(std::fabs(p[0] - 1000) < 1e-3F && std::fabs(p[1] - 180) < 1e-3F && std::fabs(p[2]) < 1e-3F,
           "posed on its joint where the actor stands");
    const auto& q = posed.strips[0].vertices[2].position;  // (0, 10, 0): (-10, -100, 0), (-10, 100, 0), doubled, turned
    expect(std::fabs(q[0] - 1020) < 1e-3F && std::fabs(q[1] - 200) < 1e-3F, "turned as its joint is");
    bool threw = false;
    try {
        kh1::read_actors(ard.data(), ard.size(), 1);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "a program the .ard lacks refused");

    // its MMTN (the kind's second part): motion 0, 10 frames, joint 1's z turn straight from 0 to a quarter; joint 0
    // (flags 0x100a) turned and placed by helper 2, 50 up from the root
    Writer mmtn;
    mmtn.u32(0x4e544d4d);
    mmtn.zeros(0x2c);
    mmtn.u32(0x40);
    mmtn.zeros(12);
    mmtn.u32(8);
    mmtn.u32(0);
    mmtn.u32(0);
    mmtn.u32(10);
    mmtn.f32(60);
    mmtn.u32(0);
    for (std::uint32_t v : {2U, 0x40U, 1U, 0x48U, 0U, 0xc0U, 0x50U, 2U, 0x70U, 0U, 0xc0U, 0xc0U})
        mmtn.u32(v);
    mmtn.u32(0x100a);
    mmtn.u32(0);
    mmtn.u8(1);
    mmtn.u8(0);
    mmtn.u8(6);
    mmtn.u8(2);
    mmtn.u32(0);  // its first key (u16), then padding
    for (std::uint32_t frame : {0U, 10U}) {
        mmtn.u32((frame * 256) << 8 | 1);
        mmtn.f32(frame == 0 ? 0.0F : pi / 2);
        mmtn.zeros(8);
    }
    for (float up : {0.0F, 50.0F}) {
        for (float f : {1.0F, 1.0F, 1.0F})
            mmtn.f32(f);
        mmtn.u32(up == 0.0F ? 0xffffffffU : 0U);
        mmtn.zeros(12);
        for (float f : {0.0F, up, 0.0F})
            mmtn.f32(f);
    }
    std::vector<Bytes> moving_root{container({container({mobj.b, mmtn.b})})};
    moving_root.resize(6);
    moving_root.push_back(container({actors.b}));
    const Bytes moving = container(moving_root);
    kh1::ObjectModel moving_model;
    kh1::ObjectMotion motion;
    expect(kh1::read_object_model(moving.data(), moving.size(), 0, &moving_model) &&
               kh1::read_object_motion(moving.data(), moving.size(), 0, 0, &motion),
           "its kind's motion 0");
    expect(!kh1::read_object_motion(moving.data(), moving.size(), 0, 1, &motion) &&
               kh1::read_object_motion(moving.data(), moving.size(), 0, 0, &motion),
           "no motion 1");
    expect(motion.length == 10 && motion.flags.size() == 2 && motion.channels.size() == 1 && motion.keys.size() == 2 &&
               motion.helpers.size() == 2 && motion.helpers[1].parent == 0,
           "the motion's channel, keys and helpers");
    // at frame 5: (10, 0, 0) turned an eighth, 100 down, 50 up, then KH1's half turn, doubled, the actor's turn and
    // place: (1000 - 2 (10 cos 45), 2 (50 - 10 sin 45), 0)
    const auto joints = kh1::object_joints(moving_model, placed[0], motion, 5.0F);
    const auto moved = kh1::pose_object(c.b.data(), c.b.size(), moving_model, placed[0], &joints);
    const auto& m = moved.strips[0].vertices[1].position;
    const float h = 10.0F * std::sqrt(0.5F);
    expect(std::fabs(m[0] - (1000 - 2 * h)) < 1e-2F && std::fabs(m[1] - 2 * (50 - h)) < 1e-2F &&
               std::fabs(m[2]) < 1e-2F,
           "posed at frame 5 of its motion");
    expect(moved.strips[0].joints == std::vector<int>{1, 1, 1}, "its vertices' joint");
    // a model file (.mdls: part 0 the MOBJ) and its motions (.mset: entry 0 the MMTN), read as the .ard's kind
    const Bytes mdls = container({mobj.b, {}, {}, {}}), mset = container({mmtn.b, Bytes(16, 0)});
    kh1::ObjectModel file_model;
    kh1::ObjectMotion file_motion;
    expect(kh1::read_mdls_model(mdls.data(), mdls.size(), &file_model) &&
               file_model.joints.size() == moving_model.joints.size() && file_model.model != 0 &&
               kh1::read_mset_motion(mset.data(), mset.size(), 0, &file_motion) &&
               file_motion.length == motion.length && file_motion.keys.size() == motion.keys.size(),
           "a .mdls's model and its .mset's motion 0");
    expect(!kh1::read_mset_motion(mset.data(), mset.size(), 1, &file_motion) &&
               !kh1::read_mdls_model(mset.data(), mset.size(), &file_model),
           "no motion 1; a .mset is no model");
}

}  // namespace

// Entry 6's effect places (sub_1401E1100): a 16-byte header (0x6e, the count), 80-byte records.
void test_effect_places() {
    Writer bin;
    bin.u32(7);
    bin.zeros(12);
    for (int i = 0; i < 6; ++i) {
        bin.u32(0x48);
        bin.u32(0);
    }
    bin.u32(0x48);
    bin.u32(16 + 80);
    bin.u32(0x6e);
    bin.u32(1);
    bin.zeros(8);
    for (const std::uint32_t v : {3U, 9U, 0xffffffffU, 0U})
        bin.u32(v);
    for (const float v : {100.0F, -250.0F, 30.0F, 0.0F})
        bin.f32(v);
    for (const std::uint32_t v : {0U, 0x8000U, 0U, 0U})
        bin.u32(v);
    for (const float v : {1.5F, 1.5F, 1.5F, 0.0F, 1.0F, 0.5F, 1.0F, 1.0F})
        bin.f32(v);
    const auto places = kh1::read_effect_places(bin.b.data(), bin.b.size(), kh1::kEffectPlaceEntry);
    expect(places.size() == 1 && places[0].group == 3 && places[0].id == 9 && places[0].key == 0xffffffffU,
           "the place's group, directory number and key");
    expect(places[0].place[1] == -250.0F && places[0].turn[1] == 0x8000 && places[0].scale[2] == 1.5F &&
               places[0].colour[1] == 0.5F,
           "its place, turn, size and colour");
    expect(kh1::read_effect_places(bin.b.data(), bin.b.size(), 5).empty(), "an empty entry: no places");
    bin.b[0x48] = 0x50;
    bool threw = false;
    try {
        (void)kh1::read_effect_places(bin.b.data(), bin.b.size(), kh1::kEffectPlaceEntry);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "an entry that is no list of places refused");
}

int main() {
    try {
        test_room();
        test_strip_sides();
        test_seventeenth_plain_page();
        test_collision();
        test_ground_colours();
        test_collision_set();
        test_bin_and_img();
        test_sky();
        test_objects();
        test_effect_places();
        std::cout << "KH1 map test passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "KH1 map test failed: " << e.what() << "\n";
        return 1;
    }
}
