// A made-up KH2 effect (PAX) in the layout KH2's own have (docs/FORMATS.md, "KH2's effects"), for the tests of its
// player (kh2_effect_test.cpp) and of the corridors' rules (kh2_corridor_test.cpp).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace khdays_test {

struct Bytes {
    std::vector<std::uint8_t> b;
    explicit Bytes(std::size_t n) : b(n, 0) {}
    void u8(std::size_t at, std::uint8_t v) { b.at(at) = v; }
    void u16(std::size_t at, std::uint16_t v) { std::memcpy(&b.at(at), &v, 2); }
    void u32(std::size_t at, std::uint32_t v) { std::memcpy(&b.at(at), &v, 4); }
    void s32(std::size_t at, std::int32_t v) { std::memcpy(&b.at(at), &v, 4); }
    void f32(std::size_t at, float v) { std::memcpy(&b.at(at), &v, 4); }
    void u64(std::size_t at, std::uint64_t v) { std::memcpy(&b.at(at), &v, 8); }
};

// A PAX: header -> 0x82 directory at 0x10 (no entries, one block) -> the 0x96 block at 0x40 with one emitter, one
// picture, one model. The emitter's layer: pppPoint (0, -10, 0), pppScale 2, pppColor 0x4000 each (then half its
// alpha at frame 2), pppMatrixXYZ, pppDrawMatrix, pppDrawMdl3 of model 0. `life` and `loop_end` in frames (0: never),
// `repeat` the emitter's flag.
inline std::vector<std::uint8_t> made_up(int life, int loop_end, bool repeat)
{
    Bytes x(0x1000);
    std::memcpy(x.b.data(), "PAX_", 4);
    x.u32(0xc, 0x10);           // the element table's end: the directory
    x.u32(0x10, 0x82);          // the directory, no 32-byte entries
    x.u32(0x20, 1);             // one block,
    x.u32(0x24, 0x30);          // at the directory + 0x30
    const std::size_t B = 0x40; // the block: {0x96, emitters, pictures, shapes, models, vertex lists}
    x.u32(B, 0x96);
    x.u32(B + 4, 1);
    x.u32(B + 8, 0x80); // the emitter at B + 0x80
    x.u32(B + 12, 1);
    x.u32(B + 16, 0x800); // the picture
    x.u32(B + 20, 0);     // no shape
    x.u32(B + 24, 1);
    x.u32(B + 28, 0x600); // the model
    x.u32(B + 32, 0);     // no vertex list
    const std::size_t E = B + 0x80, base = E + 0x110;
    constexpr std::int32_t F = 0x1000, never = 0x70000000;
    for (std::size_t j = 0; j < 3; ++j)
        x.f32(E + 0xa0 + 4 * j, 1.0F); // its header's size (KH2's: 1; place and turn none)
    x.s32(base, 30 * F);         // the emitter's length
    x.u32(base + 4, repeat ? 1u : 0u);
    x.u32(base + 0xc, 0x10);     // the layers' list
    x.u32(base + 0x10, 1);
    x.u32(base + 0x14, 0x20);    // the layer at base + 0x20
    const std::size_t L = base + 0x20;
    x.s32(L + 0x10, 0);
    x.s32(L + 0x14, life ? life * F : never);
    x.s32(L + 0x18, loop_end ? 0 : never);
    x.s32(L + 0x1c, loop_end ? loop_end * F : never);
    x.u16(L + 0x26, 6);
    // the commands {code, size, keys, data, slots} (from base); their data from base + 0x100, slots from + 0x180
    struct C {
        std::uint32_t code;
        std::uint16_t size, keys;
    };
    const C cmds[] = {{0x28, 0x10, 1}, {0x2a, 0x10, 1}, {0x2b, 0xc, 2}, {0x57, 4, 1}, {0x70, 4, 1}, {0x89, 0x10, 1}};
    std::size_t data = 0x100, slots = 0x180;
    // the slots: position 0x20, scale 0x40, colour 0x50, matrix [0x20, 0x30, 0x40]
    const std::int32_t slot_lists[6][3] = {{0x20, 0, 0}, {0x40, 0, 0}, {0x50, 0, 0}, {0x20, 0x30, 0x40}, {0, 0, 0},
                                           {0x50, 0, 0}};
    for (int c = 0; c < 6; ++c) {
        const std::size_t at = L + 0x28 + 16 * std::size_t(c);
        x.u32(at, cmds[c].code);
        x.u16(at + 4, cmds[c].size);
        x.u16(at + 6, cmds[c].keys);
        x.u32(at + 8, std::uint32_t(data));
        x.u32(at + 12, std::uint32_t(slots));
        for (int k = 0; k < 3; ++k)
            x.s32(base + slots + 4 * std::size_t(k), slot_lists[c][k]);
        const std::size_t d = base + data;
        switch (cmds[c].code) {
        case 0x28: x.f32(d + 8, -10.0F); break;
        case 0x2a: x.f32(d + 4, 2.0F), x.f32(d + 8, 2.0F), x.f32(d + 12, 2.0F); break;
        case 0x2b:
            for (int k = 0; k < 4; ++k)
                x.u16(d + 4 + 2 * std::size_t(k), 0x4000);
            x.s32(d + 0xc, 2 * F); // the second key, frame 2: alpha -0x2000
            x.u16(d + 0xc + 4 + 6, std::uint16_t(-0x2000));
            break;
        case 0x89: x.s32(d + 4, 0); break; // model 0
        default: break;
        }
        x.u32(d + std::size_t(cmds[c].size) * cmds[c].keys, 0xfffff000u);
        data += std::size_t(cmds[c].size) * cmds[c].keys + 4;
        slots += 0x10;
    }
    // the model: header at +0x10 {flags 7, primitives +0x20, vertices +0x80, normals, counts, ALPHA 0x48}
    const std::size_t h = B + 0x600 + 0x10;
    x.u8(h, 7);
    x.s32(h + 4, 0x20);
    x.s32(h + 8, 0x80);
    x.u16(h + 0x10, 1);
    x.u16(h + 0x12, 4);
    x.u8(h + 0x16, 0x48);
    const std::size_t p = h + 0x20;
    x.u8(p + 1, 6); // a packet of one textured quad
    x.u16(p + 2, 1);
    const std::uint64_t tex0 = 0x3000u | (2ull << 14) | (0x13ull << 20) | (1ull << 26) | (1ull << 30) | (0x3e00ull << 37);
    x.u64(p + 8, tex0);
    const std::size_t q = p + 0x10;
    for (int c = 0; c < 4; ++c) {
        for (int k = 0; k < 4; ++k)
            x.u8(q + 4 * std::size_t(c) + std::size_t(k), 0x80);
        x.u16(q + 0x10 + 2 * std::size_t(c), std::uint16_t(c));
        x.u16(q + 0x18 + 4 * std::size_t(c), std::uint16_t((c & 1) * 4096));
        x.u16(q + 0x1a + 4 * std::size_t(c), std::uint16_t((c >> 1) * 4096));
    }
    x.u8(p + 0x10 + 0x28 + 1, 0xff); // the end of the packets
    const std::int16_t v[4][3] = {{-1, -1, 0}, {1, -1, 0}, {-1, 1, 0}, {1, 1, 0}};
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k < 3; ++k)
            x.u16(h + 0x80 + 6 * std::size_t(c) + 2 * std::size_t(k), std::uint16_t(v[c][k]));
    // the picture: 2 x 2, 8-bit, indices 0..3, palette entry 1 red, 3 half-alpha white
    const std::size_t pic = B + 0x800;
    const std::uint16_t head[8] = {0x3000, 0x3e00, 2, 0x13, 0, 0, 2, 2};
    for (int k = 0; k < 8; ++k)
        x.u16(pic + 2 * std::size_t(k), head[k]);
    for (int k = 0; k < 4; ++k)
        x.u8(pic + 32 + std::size_t(k), std::uint8_t(k));
    x.u32(pic + 36 + 4 * 1, 0x800000ffu);
    x.u32(pic + 36 + 4 * 3, 0x40ffffffu);
    return x.b;
}

} // namespace khdays_test

namespace khdays_test {

// A made-up block built from parts, for the commands' own tests: its layers (each its commands with their keys and
// slots), models (vertices, then primitives of one kind each: a kind, its corners' vertices, their UV in 1/4096) and
// vertex lists. Laid out as KH2's: the directory at 0x10, the block at 0x40, everything else after it.
struct MadeCommand {
    std::uint32_t code = 0;
    std::uint16_t size = 4;                     // a key's bytes (its frame first)
    std::vector<std::vector<std::uint8_t>> keys; // each `size` bytes
    std::int32_t slots[4] = {0, 0, 0, 0};
};
struct MadeLayer {
    std::int32_t start = 0, life = 0x70000000, loop_start = 0x70000000, loop_end = 0x70000000;
    std::uint16_t order = 0;
    std::vector<MadeCommand> commands;
};
struct MadePrimitive {
    std::uint8_t kind = 0;  // 0, 1, 2 triangles; 4, 6 quads
    std::uint16_t vertex[4] = {0, 0, 0, 0};
    std::uint16_t uv[4][2] = {};
    std::uint16_t normal[3] = {0, 0, 0};  // kind 1: its corners' normals
};
struct MadeModel {
    std::vector<std::array<std::int16_t, 3>> vertices;
    std::vector<std::array<std::int16_t, 3>> normals;  // 4.12 fixed, after the vertices (header +0xc)
    std::vector<MadePrimitive> primitives;
    std::uint8_t flags = 7, alpha = 0x44;
};
struct MadeVertexList {
    std::uint32_t model = 0;
    std::vector<std::uint16_t> vertices;
};

// a key: its frame (in KH2 frames) and the bytes after it, `size` in all
inline std::vector<std::uint8_t> made_key(int frame, std::size_t size)
{
    std::vector<std::uint8_t> k(size, 0);
    const std::int32_t f = frame * 0x1000;
    std::memcpy(k.data(), &f, 4);
    return k;
}
template <class T> void put(std::vector<std::uint8_t> &k, std::size_t at, T v)
{
    std::memcpy(&k.at(at), &v, sizeof v);
    (void)k.at(at + sizeof v - 1);
}

inline std::vector<std::uint8_t> made_block(const std::vector<MadeLayer> &layers, const std::vector<MadeModel> &models,
                                            const std::vector<MadeVertexList> &lists, int length, bool repeat)
{
    std::vector<std::uint8_t> out(0x40, 0);
    std::memcpy(out.data(), "PAX_", 4);
    const auto u32 = [&](std::size_t at, std::uint32_t v) { std::memcpy(&out.at(at), &v, 4); };
    const auto grow = [&](std::size_t n) {
        const std::size_t at = (out.size() + 15) & ~std::size_t(15);
        out.resize(at + n, 0);
        return at;
    };
    u32(0xc, 0x10);
    u32(0x10, 0x82);
    u32(0x20, 1);
    u32(0x24, 0x30);
    const std::size_t B = grow(4 + 5 * 4 + 4 * (1 + models.size() + lists.size()));
    // the block's lists: emitters (1), pictures (0), shapes (0), models, vertex lists; filled below
    std::size_t at = B;
    u32(at, 0x96);
    at += 4;
    const std::size_t emitter_list = at;
    u32(at, 1);
    at += 8;
    u32(at, 0); // pictures
    at += 4;
    u32(at, 0); // shapes
    at += 4;
    const std::size_t model_list = at;
    u32(at, std::uint32_t(models.size()));
    at += 4 + 4 * models.size();
    const std::size_t vl_list = at;
    u32(at, std::uint32_t(lists.size()));
    // the emitter
    const std::size_t E = grow(0x110 + 0x20 + 4 * layers.size());
    u32(emitter_list + 4, std::uint32_t(E - B));
    const std::size_t base = E + 0x110;
    for (std::size_t j = 0; j < 3; ++j)
        u32(E + 0xa0 + 4 * j, 0x3f800000u); // its header's size 1.0 (place and turn none)
    u32(base, std::uint32_t(length * 0x1000));
    u32(base + 4, repeat ? 1u : 0u);
    u32(base + 0xc, 0x10);
    u32(base + 0x10, std::uint32_t(layers.size()));
    for (std::size_t l = 0; l < layers.size(); ++l) {
        const auto &L = layers[l];
        const std::size_t la = grow(0x28 + 16 * L.commands.size());
        u32(base + 0x14 + 4 * l, std::uint32_t(la - base));
        u32(la + 0x10, std::uint32_t(L.start));
        u32(la + 0x14, std::uint32_t(L.life));
        u32(la + 0x18, std::uint32_t(L.loop_start));
        u32(la + 0x1c, std::uint32_t(L.loop_end));
        std::memcpy(&out.at(la + 0x24), &L.order, 2);
        const std::uint16_t n = std::uint16_t(L.commands.size());
        std::memcpy(&out.at(la + 0x26), &n, 2);
        for (std::size_t c = 0; c < L.commands.size(); ++c) {
            const auto &C = L.commands[c];
            const std::size_t data = grow(C.size * C.keys.size() + 4), slots = grow(16);
            for (std::size_t k = 0; k < C.keys.size(); ++k)
                std::memcpy(&out.at(data + C.size * k), C.keys[k].data(), C.size);
            u32(data + C.size * C.keys.size(), 0xfffff000u);
            for (int s = 0; s < 4; ++s)
                u32(slots + 4 * std::size_t(s), std::uint32_t(C.slots[s]));
            const std::size_t ca = la + 0x28 + 16 * c;
            u32(ca, C.code);
            const std::uint16_t size = C.size, keys = std::uint16_t(C.keys.size());
            std::memcpy(&out.at(ca + 4), &size, 2);
            std::memcpy(&out.at(ca + 6), &keys, 2);
            u32(ca + 8, std::uint32_t(data - base));
            u32(ca + 12, std::uint32_t(slots - base));
        }
    }
    for (std::size_t m = 0; m < models.size(); ++m) {
        const auto &M = models[m];
        std::size_t prims = 0;
        const auto size = [](int kind) -> std::size_t {
            return kind == 0 ? 0x14 : kind == 1 ? 0x1c : kind == 2 ? 0x20 : kind == 4 ? 0x18 : 0x28;
        };
        for (const auto &p : M.primitives)
            prims += 0x10 + size(p.kind);
        const std::size_t mo = grow(0x30 + prims + 0x10 + 6 * M.vertices.size() + 6 * M.normals.size());
        u32(model_list + 4 + 4 * m, std::uint32_t(mo - B));
        const std::size_t h = mo + 0x10;
        out[h] = M.flags;
        u32(h + 4, 0x20);
        u32(h + 8, std::uint32_t(0x20 + prims + 0x10));
        if (!M.normals.empty())
            u32(h + 0xc, std::uint32_t(0x20 + prims + 0x10 + 6 * M.vertices.size()));
        const std::int16_t nv = std::int16_t(M.vertices.size());
        std::memcpy(&out.at(h + 0x12), &nv, 2);
        out[h + 0x16] = M.alpha;
        std::size_t p = h + 0x20;
        for (const auto &P : M.primitives) {
            out[p + 1] = P.kind;
            out[p + 2] = 1;
            if (P.kind == 2 || P.kind == 6)
                u32(p + 8, 0x3000u | (2u << 14) | (0x13u << 20) | (1u << 26) | (1u << 30));
            const std::size_t it = p + 0x10;
            const int corners = P.kind >= 4 ? 4 : 3;
            const std::size_t vat = corners == 4 ? 0x10 : 0xc, uvat = corners == 4 ? 0x18 : 0x14;
            for (int c = 0; c < corners; ++c) {
                for (int k = 0; k < 4; ++k)
                    out[it + 4 * std::size_t(c) + std::size_t(k)] = 0x80;
                std::memcpy(&out.at(it + vat + 2 * std::size_t(c)), &P.vertex[c], 2);
                if (P.kind == 1)
                    std::memcpy(&out.at(it + 0x14 + 2 * std::size_t(c)), &P.normal[c], 2);
                if (P.kind == 2 || P.kind == 6) {
                    std::memcpy(&out.at(it + uvat + 4 * std::size_t(c)), &P.uv[c][0], 2);
                    std::memcpy(&out.at(it + uvat + 2 + 4 * std::size_t(c)), &P.uv[c][1], 2);
                }
            }
            p = it + size(P.kind);
        }
        out[p + 1] = 0xff;
        for (std::size_t v = 0; v < M.vertices.size(); ++v)
            std::memcpy(&out.at(h + 0x20 + prims + 0x10 + 6 * v), M.vertices[v].data(), 6);
        for (std::size_t n = 0; n < M.normals.size(); ++n)
            std::memcpy(&out.at(h + 0x20 + prims + 0x10 + 6 * (M.vertices.size() + n)), M.normals[n].data(), 6);
    }
    for (std::size_t l = 0; l < lists.size(); ++l) {
        const auto &V = lists[l];
        const std::size_t vo = grow(12 + 2 * V.vertices.size());
        u32(vl_list + 4 + 4 * l, std::uint32_t(vo - B));
        u32(vo + 4, V.model);
        u32(vo + 8, std::uint32_t(V.vertices.size()));
        for (std::size_t k = 0; k < V.vertices.size(); ++k)
            std::memcpy(&out.at(vo + 12 + 2 * k), &V.vertices[k], 2);
    }
    // the block's offsets are from the directory (0x10): the directory's list said 0x30 -> the block at 0x40
    return out;
}

} // namespace khdays_test
