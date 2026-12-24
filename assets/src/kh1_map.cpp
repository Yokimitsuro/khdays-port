#include "khdays/assets/kh1_map.h"

#include <algorithm>
#include <array>
#include <functional>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <stdexcept>
#include <utility>

#include "khdays/assets/dds.h"

namespace khdays::assets::kh1 {

namespace {

// What a room's files hold (docs/FORMATS.md, "KINGDOM HEARTS FINAL MIX's rooms"):
// .bin: u32 entry count, then from +0x10 each entry's offset and size (u32 each); the room's model is an entry whose
// remastered asset is an .mvbl (named by the entry's offset).
// .img: its texture pages from the u32 at +0x18, their bytes at +0x1c, 64 KB each. Their HD pictures are named
// <that + page x 0x10000 + n>, n the texture's place among those of its page, the pages counted as the remaster
// numbers them: the plain ones from the lowest address, sixteen at most (0x2600 to 0x3500, a megabyte of the PS2's
// video memory), then those in the picture buffer's spare bits. A plain page past the sixteen (dc00_01's 0x3600) has
// the .img's one HD picture without a number, "_NoName".
// .mvbl: u32 0x9696, its mesh table's length (u32 at +4) and its textures' (u32 at +8); the textures from +0x10, 16
// bytes each (the PS2's TEX0 and CLAMP words: the page at TEX0's bits 0-13, its kind at 20-25, 0x1b one in the
// picture buffer's spare bits); each mesh's box (8 corners, f32 x4 each); the marks 0x11111111 ... 0x44444444; the
// mesh table, 16 bytes a mesh (u32 0x30000000 for a mesh, its offset). A mesh: u32 0x01234567, u32 1, 8 bytes, u32,
// u32 its vertex count at +0x14, 8 bytes, its texture's 16 bytes at +0x20, then its vertices, 32 bytes each: position
// f32 x3, colour (R G B A, 0x80 is 1), u, v f32 (0..1 over its texture, past it repeated), u32 what it ends (0x1000
// nothing: a strip starts; 1 or 2 a triangle, the strip's parity; 0 a triangle), u32 0.
constexpr std::uint32_t kMvbl = 0x9696;
constexpr std::uint32_t kMesh = 0x30000000;
constexpr std::uint32_t kMeshMagic = 0x01234567;
constexpr std::size_t kMeshHeader = 0x30;
constexpr std::size_t kVertexSize = 32;
constexpr std::size_t kTextureSize = 16;
constexpr std::size_t kBoxSize = 0x80;
// a vertex's `ends` bits (sub_140121290, the PC's index builder): 0x1000 ends no triangle, 2 turns its triangle; a
// strip with bit 0 or 1 in any is drawn one-sided (sub_14019A020)
constexpr std::uint32_t kStripStart = 0x1000, kOdd = 2, kOneSided = 3;
constexpr std::uint32_t kPageStride = 0x10000;
constexpr unsigned kHalfPicture = 0x1b;  // PSMT8H: a page kept in the picture buffer's spare bits, given after the rest
constexpr const char* kNoName = "_NoName";
constexpr std::uint32_t kPlainPagesNumbered = 16;
// A .bin's collision entry: u32 0x48 (its header's length), then each section's offset and length (u32 each, from
// the entry), each section after the one before: the second its vertices (f32 x3), the third its normals (i16 x4: x, y,
// z at 8192, then one more), the fourth its faces, 20 bytes each: corners (i16 x4, the fourth -1 for a triangle), u16
// its normal's index, u16, f32 its plane's distance, u32 what it is. The corners run against the normal (every face of
// al00_02's 6463): a face is turned to its normal, as the game reads it.
constexpr std::uint32_t kCollisionHeader = 0x48;
constexpr std::uint32_t kPieceCollisionHeader = 0x28;  // a piece's: five sections, its box in the first
constexpr std::size_t kCollisionVertex = 12;
constexpr std::size_t kCollisionNormal = 8;
constexpr std::size_t kCollisionFace = 20;
// A .gvbl (a sky): u32 0x4989, its group count at +0x14, the groups from +0x20, each after the one before: u32 its
// kind (0x25c; 0x21c in Deep Jungle's tz00_08, laid out the same), u32 its vertex count, 8 bytes, u32 its picture's
// offset in the .bin (the remaster's asset named by it), u32, u32 0 or 5, u32, then its vertices as an .mvbl mesh's.
constexpr std::uint32_t kGvbl = 0x4989;
constexpr std::size_t kSkyHeader = 0x20;
constexpr std::size_t kSkyGroupHeader = 0x20;

class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size) : d_(data), n_(size) {}
    template <typename T> T get(std::size_t at) const {
        if (at + sizeof(T) > n_ || at + sizeof(T) < at)
            throw std::runtime_error("past the file's end");
        T v;
        std::memcpy(&v, d_ + at, sizeof(T));
        return v;
    }

private:
    const std::uint8_t* d_;
    std::size_t n_;
};

// A PS2 colour (0x80 = 1.0) as glTF's (255 = 1.0); brighter than 1.0 is kept at 1.0.
std::array<std::uint8_t, 4> gltf_color(const std::array<std::uint8_t, 4>& c) {
    std::array<std::uint8_t, 4> out{};
    for (std::size_t i = 0; i < 4; ++i)
        out[i] = static_cast<std::uint8_t>(std::min(255, c[i] * 2));
    return out;
}

// The 32-byte vertex at `at` (an .mvbl mesh's, a .gvbl group's).
RawVertex raw_vertex(const Reader& r, std::size_t p) {
    RawVertex out;
    out.position = {r.get<float>(p), r.get<float>(p + 4), r.get<float>(p + 8)};
    for (std::size_t c = 0; c < 4; ++c)
        out.color[c] = r.get<std::uint8_t>(p + 12 + c);
    out.uv = {r.get<float>(p + 16), r.get<float>(p + 20)};
    out.ends = r.get<std::uint32_t>(p + 24);
    return out;
}

// `count` 32-byte vertices from `at` (an .mvbl mesh's, a .gvbl group's) added to `prim`, their strips as triangles.
void add_strips(const Reader& r, std::size_t at, std::size_t count, ScenePrimitive* prim) {
    const auto base = static_cast<std::uint32_t>(prim->positions.size());
    for (std::size_t k = 0; k < count; ++k) {
        const std::size_t v = at + k * kVertexSize;
        // KH1's axes, y down, turned upright about x
        prim->positions.push_back({r.get<float>(v), -r.get<float>(v + 4), -r.get<float>(v + 8)});
        prim->colors.push_back(gltf_color({r.get<std::uint8_t>(v + 12), r.get<std::uint8_t>(v + 13),
                                           r.get<std::uint8_t>(v + 14), r.get<std::uint8_t>(v + 15)}));
        prim->uvs.push_back({r.get<float>(v + 16), r.get<float>(v + 20)});
        const auto ends = r.get<std::uint32_t>(v + 24);
        if (k < 2 || (ends & kStripStart) != 0)
            continue;
        const auto c = base + static_cast<std::uint32_t>(k);
        if ((ends & kOdd) != 0)
            prim->indices.insert(prim->indices.end(), {c - 1, c - 2, c});
        else
            prim->indices.insert(prim->indices.end(), {c - 2, c - 1, c});
    }
}

}  // namespace

std::vector<Entry> bin_entries(const std::uint8_t* data, std::size_t size) {
    const Reader r(data, size);
    const auto count = r.get<std::uint32_t>(0);
    std::vector<Entry> out;
    for (std::size_t i = 0; i < count; ++i) {
        const Entry e{r.get<std::uint32_t>(0x10 + 8 * i), r.get<std::uint32_t>(0x14 + 8 * i)};
        if (e.offset + e.size > size || e.offset + e.size < e.offset)
            throw std::runtime_error("a .bin entry past the file's end");
        out.push_back(e);
    }
    return out;
}

ImgPages img_pages(const std::uint8_t* data, std::size_t size) {
    const Reader r(data, size);
    return {r.get<std::uint32_t>(0x18), r.get<std::uint32_t>(0x1c) / kPageStride};
}

std::vector<std::array<std::uint32_t, 3>> strip_triangles(const std::vector<RawVertex>& vertices) {
    std::vector<std::array<std::uint32_t, 3>> out;
    for (std::uint32_t k = 2; k < vertices.size(); ++k) {
        if ((vertices[k].ends & kStripStart) != 0)
            continue;
        out.push_back((vertices[k].ends & kOdd) != 0 ? std::array<std::uint32_t, 3>{k - 1, k - 2, k}
                                                     : std::array<std::uint32_t, 3>{k - 2, k - 1, k});
    }
    return out;
}

bool strip_one_sided(const std::vector<RawVertex>& vertices) {
    return std::any_of(vertices.begin(), vertices.end(), [](const RawVertex& v) { return (v.ends & kOneSided) != 0; });
}

std::vector<RawSkyGroup> read_sky(const std::uint8_t* data, std::size_t size) {
    const Reader r(data, size);
    if (size < kSkyHeader || r.get<std::uint32_t>(0) != kGvbl)
        throw std::runtime_error("not a .gvbl");
    std::vector<RawSkyGroup> out;
    std::size_t at = kSkyHeader;
    for (std::uint32_t g = 0, groups = r.get<std::uint32_t>(0x14); g < groups; ++g) {
        const auto count = r.get<std::uint32_t>(at + 4);
        if (at + kSkyGroupHeader + std::size_t{count} * kVertexSize > size)
            throw std::runtime_error("a .gvbl group past the file's end");
        RawSkyGroup group;
        group.picture = r.get<std::uint32_t>(at + 0x10);
        for (std::uint32_t v = 0; v < count; ++v)
            group.vertices.push_back(raw_vertex(r, at + kSkyGroupHeader + std::size_t{v} * kVertexSize));
        out.push_back(std::move(group));
        at += kSkyGroupHeader + std::size_t{count} * kVertexSize;
    }
    return out;
}

RoomSettings read_settings(const std::uint8_t* img, std::size_t img_size) {
    const Reader r(img, img_size);
    const std::size_t at = r.get<std::uint32_t>(8);
    RoomSettings s;
    s.fog_min = r.get<std::uint8_t>(at + 33);
    s.fog_max = r.get<std::uint8_t>(at + 34);
    for (std::size_t c = 0; c < 3; ++c)
        s.fog_color[c] = r.get<std::uint8_t>(at + 35 + c);
    s.sky_turn = r.get<float>(at + 52);
    s.fog_near = r.get<float>(at + 56);
    s.fog_far = r.get<float>(at + 60);
    for (std::size_t i = 0; i < 16; ++i)
        for (std::size_t k = 0; k < 2; ++k)
            s.scroll[i][k] = r.get<float>(at + 64 + 8 * i + 4 * k) / 16384.0F;  // sub_140180D10's 0.000061035156
    return s;
}

RawRoom read_room(const std::uint8_t* mvbl, std::size_t mvbl_size, const std::uint8_t* img, std::size_t img_size,
                  const std::uint8_t* bin, std::size_t bin_size) {
    const Reader r(mvbl, mvbl_size);
    if (mvbl_size < 0x10 || r.get<std::uint32_t>(0) != kMvbl)
        throw std::runtime_error("not an .mvbl");
    const auto mesh_count = r.get<std::uint32_t>(4);
    const auto texture_count = r.get<std::uint32_t>(8);
    const std::size_t boxes = 0x10 + std::size_t{texture_count} * kTextureSize;
    const std::size_t table = boxes + std::size_t{mesh_count} * kBoxSize + 0x10;  // past the marks 0x11111111 ...
    if (r.get<std::uint32_t>(table - 0x10) != 0x11111111 || r.get<std::uint32_t>(table - 4) != 0x44444444)
        throw std::runtime_error("an .mvbl without its marks after the boxes");

    // the pages' HD pictures (sub_140198450, sub_14010D850): the .img's sixteen pages at 0x2600 + 0x100 k and its
    // pictures of the spare bits at 0x400 j, page 16 + j; a model with more (its PS2 model's float at +124 past 20,
    // sub_14019BB80) has them at 0x3600 + 0x100 k, kept at the .bin's model entry's end
    const Reader ri(img, img_size);
    const auto img_base = ri.get<std::uint32_t>(0x18);
    const auto entries = bin_entries(bin, bin_size);
    if (entries.size() <= kModelEntry)
        throw std::runtime_error("a .bin without its model entry");
    const Reader rb(bin, bin_size);
    const Entry model = entries[kModelEntry];
    const float pages_said = rb.get<float>(model.offset + 124);
    const auto extra = pages_said != 1.0F && pages_said > 20.0F ? static_cast<std::uint32_t>(pages_said) - 20U : 0U;
    const std::uint32_t extra_base = model.offset + model.size - (extra << 16);
    RawRoom room;
    std::map<std::uint32_t, std::uint32_t> taken;  // pictures named so far, by page
    for (std::size_t i = 0; i < texture_count; ++i) {
        RawTexture t;
        t.tex0 = r.get<std::uint64_t>(0x10 + i * kTextureSize);
        t.clamp = r.get<std::uint64_t>(0x18 + i * kTextureSize);
        t.repeat_u = (t.clamp & 3) == 0 || (t.clamp & 3) == 3;
        t.repeat_v = ((t.clamp >> 2) & 3) == 0 || ((t.clamp >> 2) & 3) == 3;
        const auto tbp = static_cast<std::uint32_t>(t.tex0 & 0x3fff);
        const std::uint32_t n = taken[tbp]++;
        std::uint32_t name = 0;
        if (tbp >= 0x3600 && extra != 0) {
            t.in_bin = true;
            name = extra_base + (((tbp - 0x3600) >> 8) << 16) + n;
        } else if (tbp >= 0x2600) {
            name = img_base + (((tbp - 0x2600) >> 8) << 16) + n;
        } else {
            name = img_base + ((16 + tbp / 0x400) << 16) + n;
        }
        char hex[16];
        std::snprintf(hex, sizeof(hex), "-%x", name);
        t.picture = hex;
        room.textures.push_back(std::move(t));
    }

    // the mesh table: a DMA tag (u32 0x30000000, the mesh's offset) for the opaque pass in words 0-1, for the
    // blended pass in words 2-3 (sub_140198B60's slots); each mesh's box, 8 corners of f32 x4: when the first's w is
    // not 0 the fifth's w is its group (sub_14019BB80)
    for (std::size_t m = 0; m < mesh_count; ++m) {
        RawMesh mesh;
        const std::size_t entry = table + m * 16;
        const bool opaque = r.get<std::uint32_t>(entry) == kMesh;
        if (!opaque && r.get<std::uint32_t>(entry + 8) != kMesh)
            throw std::runtime_error("an .mvbl mesh in neither pass");
        mesh.slot = opaque ? 0 : 1;
        const std::size_t box = boxes + m * kBoxSize;
        mesh.box = {1e30F, 1e30F, 1e30F, -1e30F, -1e30F, -1e30F};
        for (std::size_t c = 0; c < 8; ++c)
            for (std::size_t a = 0; a < 3; ++a) {
                const float v = r.get<float>(box + c * 16 + a * 4);
                mesh.box[a] = std::min(mesh.box[a], v);
                mesh.box[a + 3] = std::max(mesh.box[a + 3], v);
            }
        if (r.get<float>(box + 12) != 0.0F)
            mesh.group = static_cast<int>(r.get<float>(box + 76)) & 31;
        std::size_t at = r.get<std::uint32_t>(entry + (opaque ? 4 : 12));
        if (r.get<std::uint32_t>(at) != kMeshMagic)
            throw std::runtime_error("an .mvbl mesh without its mark");
        const auto items = r.get<std::uint32_t>(at + 4);
        at += 16;
        for (std::uint32_t k = 0; k < items; ++k) {
            RawItem item;
            item.prim = r.get<std::uint32_t>(at);
            const auto count = r.get<std::uint32_t>(at + 4);
            const auto tex0 = r.get<std::uint64_t>(at + 16);
            const auto clamp = r.get<std::uint64_t>(at + 24);
            for (std::size_t t = 0; t < room.textures.size() && item.texture < 0; ++t)
                if (room.textures[t].tex0 == tex0 && room.textures[t].clamp == clamp)
                    item.texture = static_cast<int>(t);
            for (std::uint32_t v = 0; v < count; ++v) {
                item.vertices.push_back(raw_vertex(r, at + 32 + std::size_t{v} * kVertexSize));
            }
            at += 32 + std::size_t{count} * kVertexSize;
            mesh.items.push_back(std::move(item));
        }
        room.meshes.push_back(std::move(mesh));
    }
    return room;
}

namespace {

using Place = std::function<std::array<float, 3>(const std::array<float, 3>&)>;

// The faces of entry `e` (a room's or a piece's), each vertex put by `place` (KH1's world, y down) when given; empty
// when it holds no collision
std::vector<CollisionFace> collision_faces(const Reader& r, const Entry& e, const Place& place = {}) {
    {
        const std::uint32_t header = e.size >= 4 ? r.get<std::uint32_t>(e.offset) : 0;
        if ((header != kCollisionHeader && header != kPieceCollisionHeader) || e.size < header)
            return {};
        const std::size_t sections = header == kCollisionHeader ? 8 : 5;
        // the sections chained: each one's offset its last's end
        std::array<std::uint32_t, 8> at{}, length{};
        bool chained = true;
        for (std::size_t s = 0; s < sections && chained; ++s) {
            at[s] = r.get<std::uint32_t>(e.offset + 8 * s);
            length[s] = r.get<std::uint32_t>(e.offset + 8 * s + 4);
            chained = (s == 0 || at[s] == at[s - 1] + length[s - 1]) && at[s] + length[s] <= e.size;
        }
        if (!chained)
            return {};
        const std::size_t vertices = length[1] / kCollisionVertex, normals = length[2] / kCollisionNormal;
        const std::size_t faces = length[3] / kCollisionFace;
        auto raw = [&](std::int16_t i) {
            const std::size_t v = e.offset + at[1] + static_cast<std::size_t>(i) * kCollisionVertex;
            return std::array<float, 3>{r.get<float>(v), r.get<float>(v + 4), r.get<float>(v + 8)};
        };
        auto vertex = [&](std::int16_t i) {  // (turned upright: x, -y, -z)
            const auto p = raw(i);
            return std::array<float, 3>{p[0], -p[1], -p[2]};
        };
        auto placed = [&](std::int16_t i) {
            const auto p = place ? place(raw(i)) : raw(i);
            return std::array<float, 3>{p[0], -p[1], -p[2]};
        };
        std::vector<CollisionFace> out;
        for (std::size_t f = 0; f < faces; ++f) {
            const std::size_t face = e.offset + at[3] + f * kCollisionFace;
            const std::array<std::int16_t, 4> c{r.get<std::int16_t>(face), r.get<std::int16_t>(face + 2),
                                                r.get<std::int16_t>(face + 4), r.get<std::int16_t>(face + 6)};
            auto within = [&](std::int16_t i) { return i >= 0 && static_cast<std::size_t>(i) < vertices; };
            if (!within(c[0]) || !within(c[1]) || !within(c[2]) || (c[3] >= 0 && !within(c[3])))
                continue;  // (none seen in the rooms read)
            // its normal, turned upright as the vertices are; without one, the corners' order turned (as every face
            // read runs against its normal)
            const std::size_t index = r.get<std::uint16_t>(face + 8);
            std::array<float, 3> n{0.0F, 0.0F, 0.0F};
            const bool has_normal = index < normals;
            if (has_normal) {
                const std::size_t at_n = e.offset + at[2] + index * kCollisionNormal;
                n = {static_cast<float>(r.get<std::int16_t>(at_n)), -static_cast<float>(r.get<std::int16_t>(at_n + 2)),
                     -static_cast<float>(r.get<std::int16_t>(at_n + 4))};
            }
            CollisionFace made;
            made.flags = r.get<std::uint32_t>(face + 16);
            made.trigger = r.get<std::uint8_t>(face + 10);
            made.group = r.get<std::uint8_t>(face + 11);
            auto triangle = [&](std::int16_t a, std::int16_t b, std::int16_t d) {
                const auto pa = vertex(a), pb = vertex(b), pd = vertex(d);
                const std::array<float, 3> e0{pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]};
                const std::array<float, 3> e1{pd[0] - pa[0], pd[1] - pa[1], pd[2] - pa[2]};
                const std::array<float, 3> m{e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2],
                                             e0[0] * e1[1] - e0[1] * e1[0]};
                const bool turn = has_normal ? m[0] * n[0] + m[1] * n[1] + m[2] * n[2] < 0 : true;
                made.corners = {placed(a), placed(turn ? d : b), placed(turn ? b : d)};
                out.push_back(made);
            };
            triangle(c[0], c[1], c[2]);
            if (c[3] >= 0)  // a four-sided face, as two triangles
                triangle(c[0], c[2], c[3]);
        }
        return out;
    }
}

}  // namespace

std::vector<CollisionFace> read_collision(const std::uint8_t* data, std::size_t size) {
    const Reader r(data, size);
    for (const Entry& e : bin_entries(data, size))
        if (auto out = collision_faces(r, e); !out.empty())
            return out;
    throw std::runtime_error("no collision entry in the .bin");
}

std::vector<CollisionFace> read_collision(const std::uint8_t* data, std::size_t size, std::size_t entry) {
    const auto entries = bin_entries(data, size);
    if (entry >= entries.size())
        throw std::runtime_error("the .bin has no entry " + std::to_string(entry));
    auto out = collision_faces(Reader(data, size), entries[entry]);
    if (out.empty())
        throw std::runtime_error("the .bin's entry " + std::to_string(entry) + " holds no collision");
    return out;
}

std::array<std::array<std::uint8_t, 4>, 16> read_ground_colours(const std::uint8_t* data, std::size_t size) {
    const Reader r(data, size);
    const auto entries = bin_entries(data, size);
    std::array<std::array<std::uint8_t, 4>, 16> out{};
    if (entries.size() <= kGroundColourEntry || entries[kGroundColourEntry].size < 16 * out.size())
        throw std::runtime_error("the .bin holds no ground colours");
    for (std::size_t i = 0; i < out.size(); ++i)
        for (std::size_t k = 0; k < 4; ++k)
            out[i][k] = static_cast<std::uint8_t>(
                std::clamp(r.get<std::int32_t>(entries[kGroundColourEntry].offset + 16 * i + 4 * k), 0, 255));
    return out;
}

CollisionSet read_collision_set(const std::uint8_t* data, std::size_t size, std::size_t entry) {
    const Reader r(data, size);
    const auto entries = bin_entries(data, size);
    if (entry >= entries.size() || entries[entry].size < kCollisionHeader + 8 ||
        r.get<std::uint32_t>(entries[entry].offset) != kCollisionHeader)
        throw std::runtime_error("the .bin's entry " + std::to_string(entry) + " holds no collision");
    const Entry e = entries[entry];
    std::array<std::uint32_t, 9> at{}, length{};
    for (std::size_t s = 0; s < 9; ++s) {
        at[s] = r.get<std::uint32_t>(e.offset + 8 * s);
        length[s] = r.get<std::uint32_t>(e.offset + 8 * s + 4);
        if (at[s] + std::size_t{length[s]} > e.size)
            throw std::runtime_error("a collision section past its entry's end");
    }
    const std::size_t base = e.offset;
    CollisionSet out;
    for (std::size_t v = 0; v < length[1] / kCollisionVertex; ++v) {
        const std::size_t p = base + at[1] + v * kCollisionVertex;
        out.vertices.push_back({r.get<float>(p), r.get<float>(p + 4), r.get<float>(p + 8)});
    }
    const std::size_t normals = length[2] / kCollisionNormal;
    for (std::size_t f = 0; f < length[3] / kCollisionFace; ++f) {
        const std::size_t p = base + at[3] + f * kCollisionFace;
        CollisionSet::Face face;
        for (std::size_t k = 0; k < 4; ++k)
            face.corners[k] = r.get<std::int16_t>(p + 2 * k);
        for (std::size_t k = 0; k < 4; ++k)
            if ((k < 3 || face.corners[k] >= 0) &&
                (face.corners[k] < 0 || static_cast<std::size_t>(face.corners[k]) >= out.vertices.size()))
                throw std::runtime_error("a collision face's corner past its vertices");
        const std::size_t n = r.get<std::uint16_t>(p + 8);
        if (n >= normals)
            throw std::runtime_error("a collision face's normal past its normals");
        for (std::size_t k = 0; k < 3; ++k)
            face.normal[k] =
                static_cast<float>(r.get<std::int16_t>(base + at[2] + n * kCollisionNormal + 2 * k)) * (1.0F / 8192.0F);
        face.trigger = r.get<std::uint8_t>(p + 10);
        face.group = r.get<std::uint8_t>(p + 11);
        face.w = r.get<float>(p + 12);
        face.flags = r.get<std::uint32_t>(p + 16);
        out.faces.push_back(face);
    }
    const std::size_t grid = base + at[0];
    out.origin = {r.get<float>(grid), r.get<float>(grid + 32)};
    out.step = {r.get<float>(grid + 8), r.get<float>(grid + 40)};
    out.cells = {r.get<std::int32_t>(grid + 12), r.get<std::int32_t>(grid + 44)};
    if (out.cells[0] <= 0 || out.cells[1] <= 0 ||
        std::size_t{length[5]} / 4 != static_cast<std::size_t>(out.cells[0]) * static_cast<std::size_t>(out.cells[1]))
        throw std::runtime_error("a collision whose grid does not match its cells");
    for (std::size_t n = 0; n < length[6] / 4; ++n) {
        const std::size_t p = base + at[8] + r.get<std::uint32_t>(base + at[6] + 4 * n);
        CollisionSet::Node node;
        for (std::size_t k = 0; k < 6; ++k)
            node.box[k] = r.get<float>(p + 4 * k);
        const auto count = r.get<std::uint16_t>(p + 24);
        for (std::size_t k = 0; k < count; ++k) {
            node.faces.push_back(r.get<std::uint16_t>(p + 26 + 2 * k));
            if (node.faces.back() >= out.faces.size())
                throw std::runtime_error("a collision node's face past its faces");
        }
        out.nodes.push_back(std::move(node));
    }
    for (std::size_t c = 0; c < length[5] / 4; ++c) {
        std::vector<std::uint16_t> nodes;
        const auto list = r.get<std::uint32_t>(base + at[5] + 4 * c);
        if (list != 0xFFFFFFFFU) {
            const std::size_t p = base + at[7] + list;
            const auto count = r.get<std::uint16_t>(p);
            for (std::size_t k = 0; k < count; ++k) {
                nodes.push_back(r.get<std::uint16_t>(p + 2 + 2 * k));
                if (nodes.back() >= out.nodes.size())
                    throw std::runtime_error("a collision cell's node past its nodes");
            }
        }
        out.cell_nodes.push_back(std::move(nodes));
    }
    return out;
}

std::size_t camera_collision_entry(const std::uint8_t* data, std::size_t size) {
    const auto entries = bin_entries(data, size);
    return entries.size() > kCameraCollisionEntry && entries[kCameraCollisionEntry].size != 0 ? kCameraCollisionEntry
                                                                                              : kCollisionEntry;
}

Scene collision_scene(const std::uint8_t* data, std::size_t size, const std::string& name) {
    Scene scene;
    scene.name = name + " collision";
    scene.nodes.push_back({"room"});
    SceneMaterial mat;
    mat.name = "kh1 collision";
    mat.double_sided = true;  // a wall stops from both sides
    scene.materials.push_back(mat);
    ScenePrimitive prim;
    for (const CollisionFace& f : read_collision(data, size))
        for (const auto& p : f.corners) {
            prim.indices.push_back(static_cast<std::uint32_t>(prim.positions.size()));
            prim.positions.push_back(p);
            prim.uvs.push_back({0.0F, 0.0F});
            prim.colors.push_back({255, 255, 255, 255});
        }
    scene.meshes.push_back({"collision", 0, {}, {std::move(prim)}});
    return scene;
}

Room room_model(const std::uint8_t* data, std::size_t size, const std::string& name, const ImgPages& img,
                const PictureFinder& find, const PictureSink& write_picture) {
    const Reader r(data, size);
    if (size < 0x10 || r.get<std::uint32_t>(0) != kMvbl)
        throw std::runtime_error("not an .mvbl");
    const auto meshes = r.get<std::uint32_t>(4);
    const auto textures = r.get<std::uint32_t>(8);

    // each texture's HD picture: its page's place (the plain pages by their address, then those in the picture
    // buffer's spare bits), then its own among its page's
    struct Texture {
        std::array<std::uint8_t, kTextureSize> words{};
        std::string picture;  // its HD picture's name
        bool repeat_u = false, repeat_v = false;
    };
    if (size < 0x10 + textures * kTextureSize)
        throw std::runtime_error("an .mvbl cut short in its textures");
    std::vector<Texture> list(textures);
    std::map<std::pair<bool, std::uint32_t>, std::vector<std::size_t>> pages;
    for (std::size_t i = 0; i < textures; ++i) {
        const std::size_t at = 0x10 + i * kTextureSize;
        std::memcpy(list[i].words.data(), data + at, kTextureSize);
        const auto tex0 = r.get<std::uint64_t>(at);
        const auto clamp = r.get<std::uint64_t>(at + 8);
        list[i].repeat_u = (clamp & 3) == 3;  // REGION_REPEAT
        list[i].repeat_v = ((clamp >> 2) & 3) == 3;
        pages[{((tex0 >> 20) & 0x3f) == kHalfPicture, static_cast<std::uint32_t>(tex0 & 0x3fff)}].push_back(i);
    }
    std::uint32_t page = 0, plain = 0;
    for (const auto& [key, members] : pages) {
        const bool held = key.first || plain++ < kPlainPagesNumbered;
        for (std::size_t n = 0; n < members.size(); ++n) {
            char hex[16];
            std::snprintf(hex, sizeof(hex), "%x", img.at + page * kPageStride + static_cast<std::uint32_t>(n));
            list[members[n]].picture = held ? hex : kNoName;
        }
        page += held ? 1 : 0;
    }

    Room room;
    room.scene.name = name;
    room.scene.nodes.push_back({name, -1});
    std::map<std::size_t, int> material_of;     // by texture
    std::map<std::string, bool> picture_alpha;  // written pictures (textures may share one): whether they cut out
    std::map<int, SceneMesh> by_material;
    auto material = [&](std::size_t texture) {
        if (auto found = material_of.find(texture); found != material_of.end())
            return found->second;
        const Texture& t = list[texture];
        SceneMaterial m;
        m.name = name + "_" + t.picture + "_" + std::to_string(texture);
        m.double_sided = true;
        m.repeat = {t.repeat_u, t.repeat_v};
        auto written = picture_alpha.find(t.picture);
        if (written == picture_alpha.end()) {
            const std::filesystem::path hd = find(t.picture);
            if (!hd.empty()) {
                try {
                    const DecodedTexture picture = read_dds(hd);
                    bool alpha = false;
                    for (std::size_t i = 3; i < picture.rgba.size() && !alpha; i += 4)
                        alpha = picture.rgba[i] < 250;
                    write_picture(t.picture + ".png", picture);
                    written = picture_alpha.emplace(t.picture, alpha).first;
                } catch (const std::exception& e) {
                    room.report.push_back(t.picture + ": " + e.what());
                }
            } else {
                room.report.push_back(t.picture + ": no HD picture in the copy; its surfaces in their colours");
            }
        }
        if (written != picture_alpha.end()) {
            m.texture = t.picture + ".png";
            m.alpha_mode = written->second ? NeutralMesh::AlphaMode::mask : NeutralMesh::AlphaMode::opaque;
        }
        const int index = static_cast<int>(room.scene.materials.size());
        room.scene.materials.push_back(m);
        material_of.emplace(texture, index);
        return index;
    };

    // the mesh table follows the textures, each mesh's box and the marks
    const std::size_t marks = 0x10 + textures * kTextureSize + meshes * kBoxSize;
    if (r.get<std::uint32_t>(marks) != 0x11111111 || r.get<std::uint32_t>(marks + 12) != 0x44444444)
        throw std::runtime_error("an .mvbl whose mesh table is not where its counts put it");
    const std::size_t table = marks + 0x10;
    for (std::size_t i = 0; i < meshes; ++i) {
        if (r.get<std::uint32_t>(table + 16 * i) != kMesh)
            continue;
        const std::size_t at = r.get<std::uint32_t>(table + 16 * i + 4);
        if (r.get<std::uint32_t>(at) != kMeshMagic) {
            room.report.push_back("mesh " + std::to_string(i) + ": not read (no mesh at its offset)");
            continue;
        }
        const auto count = r.get<std::uint32_t>(at + 0x14);
        std::array<std::uint8_t, kTextureSize> words{};
        if (size < kTextureSize + 0x20 || at > size - kTextureSize - 0x20)
            throw std::runtime_error("a mesh past the .mvbl's end");
        std::memcpy(words.data(), data + at + 0x20, kTextureSize);
        const auto texture = std::find_if(list.begin(), list.end(), [&](const Texture& t) { return t.words == words; });
        if (texture == list.end()) {
            room.report.push_back("mesh " + std::to_string(i) + ": its texture not among the room's");
            continue;
        }
        const int m = material(static_cast<std::size_t>(texture - list.begin()));
        SceneMesh& mesh = by_material[m];
        if (mesh.primitives.empty()) {
            mesh.name = room.scene.materials[static_cast<std::size_t>(m)].name;
            mesh.primitives.push_back({m});
        }
        add_strips(r, at + kMeshHeader, count, &mesh.primitives.front());
    }
    for (auto& [m, mesh] : by_material)
        room.scene.meshes.push_back(std::move(mesh));
    return room;
}

void add_sky(Room* room, const std::uint8_t* data, std::size_t size, const PictureFinder& find,
             const PictureSink& write_picture) {
    const Reader r(data, size);
    if (size < kSkyHeader || r.get<std::uint32_t>(0) != kGvbl)
        throw std::runtime_error("not a .gvbl");
    Scene& scene = room->scene;
    if (scene.nodes.empty())
        scene.nodes.push_back({scene.name, -1});
    // the room's sky node, under its root: made by the first sky
    int node = -1;
    for (std::size_t n = 0; n < scene.nodes.size() && node < 0; ++n)
        node = scene.nodes[n].sky ? static_cast<int>(n) : -1;
    if (node < 0) {
        SceneNode sky;
        sky.name = "sky";
        sky.parent = 0;
        sky.sky = true;
        scene.nodes.push_back(sky);
        node = static_cast<int>(scene.nodes.size() - 1);
    }
    const auto groups = r.get<std::uint32_t>(0x14);
    std::size_t at = kSkyHeader;
    for (std::size_t g = 0; g < groups; ++g) {
        const auto count = r.get<std::uint32_t>(at + 4);
        if (at + kSkyGroupHeader + std::size_t{count} * kVertexSize > size)
            throw std::runtime_error("a .gvbl group past the file's end");
        char hex[16];
        std::snprintf(hex, sizeof(hex), "%x", r.get<std::uint32_t>(at + 0x10));
        // its material: blended (the skies' layers fade by their vertices' alpha), one a picture
        const std::string file = std::string("sky_") + hex + ".png";
        int m = -1;
        for (std::size_t i = 0; i < scene.materials.size() && m < 0; ++i)
            m = scene.materials[i].texture == file ? static_cast<int>(i) : -1;
        if (m < 0) {
            SceneMaterial mat;
            mat.name = scene.name + "_sky_" + hex;
            mat.double_sided = true;
            mat.alpha_mode = NeutralMesh::AlphaMode::blend;
            const std::filesystem::path hd = find(hex);
            if (!hd.empty()) {
                try {
                    write_picture(file, read_dds(hd));
                    mat.texture = file;
                } catch (const std::exception& e) {
                    room->report.push_back(std::string("sky ") + hex + ": " + e.what());
                }
            } else {
                room->report.push_back(std::string("sky ") + hex + ": no HD picture in the copy; in its colours");
            }
            m = static_cast<int>(scene.materials.size());
            scene.materials.push_back(mat);
        }
        SceneMesh mesh;
        mesh.name = scene.name + "_sky_" + std::to_string(g) + "_" + hex;
        mesh.node = node;
        mesh.primitives.push_back({m});
        add_strips(r, at + kSkyGroupHeader, count, &mesh.primitives.front());
        scene.meshes.push_back(std::move(mesh));
        at += kSkyGroupHeader + std::size_t{count} * kVertexSize;
    }
}

namespace {

// A .ard's container (and each of its entries'): u32 count, then count + 1 u32 offsets from it, each entry from one to
// the next. Its root's entry 0 the object kinds (each's part 0 an MOBJ), entry 6 + n program n.
std::vector<Entry> container(const Reader& r, std::size_t at) {
    const auto count = r.get<std::uint32_t>(at);
    if (count > 0x10000)
        throw std::runtime_error("not a .ard container");
    std::vector<Entry> out;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto a = r.get<std::uint32_t>(at + 4 + 4 * i), b = r.get<std::uint32_t>(at + 8 + 4 * i);
        out.push_back({static_cast<std::uint32_t>(at + a), b > a ? b - a : 0});
    }
    return out;
}

constexpr std::size_t kActorSize = 0x78;
constexpr std::uint32_t kObjectActor = 4;        // an actor's id byte 2: of the object kinds
constexpr std::uint32_t kBreakActor = 9;         // of the object kinds too: a thing that breaks (al01's mo_al_pot)
constexpr std::uint32_t kPieceActor = 5;         // of the items (sub_140290D60's `v73 - 4 <= 1`)
constexpr std::size_t kPieceModelEntry = 1;      // a piece's .bin's model (sub_140182110's a1[6])
constexpr std::size_t kPieceCollisionEntry = 0;  // its collision (a room's faces, a five-section header)
constexpr std::uint32_t kMobj = 0x4a424f4d;
constexpr std::size_t kJointSize = 48;
constexpr std::uint32_t kNoParent = 0x3ff;  // a joint's link word's bits 0-9
// A .cvbl (sub_1401DC100, sub_1401DEBE0): u32 0x4126, u32 its meshes, u32 its flags (bit 16: the low 16 bits a count
// of 32-byte textures from +0x10), then 16 bytes a mesh: +2 its kind (8: one joint a vertex, 9: up to six, 10 not
// read here), +4 its texture, +12 its data, which after four marks holds chunks (u32 type, u32 length): 0x11 a joint
// (+8) set as a slot (+12) of the matrices its vertices take (sub_1401D7FB0), 0x8000 the end, any other a strip: its
// vertex count +8, GS PRIM +16, vertices from +32. Kind 8's 48 bytes: +12 u16 its slot, +14 u16 what it ends (as an
// .mvbl's), +16 u, v, +32 position; kind 9's 80: +12 u16 its slots, +24 six slot bytes, +48 six f32 weights.
constexpr std::uint32_t kCvbl = 0x4126;
constexpr std::uint32_t kJointChunk = 0x11, kEndChunk = 0x8000;
constexpr std::size_t kChunksAt = 16, kStripVertices = 32;

using Matrix = std::array<float, 16>;  // row-major, p' = M p

// Size, then turns about x, y and z, then place (Rz Ry Rx: the flower's seven joints and every actor come out whole
// so, not the other way).
Matrix place_matrix(const std::array<float, 3>& s, const std::array<float, 3>& r, const std::array<float, 3>& t) {
    const float cx = std::cos(r[0]), sx = std::sin(r[0]), cy = std::cos(r[1]), sy = std::sin(r[1]), cz = std::cos(r[2]),
                sz = std::sin(r[2]);
    const float m[3][3] = {{cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx},
                           {sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx},
                           {-sy, cy * sx, cy * cx}};
    Matrix out{};
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < 3; ++j)
            out[4 * i + j] = m[i][j] * s[j];
        out[4 * i + 3] = t[i];
    }
    out[15] = 1.0F;
    return out;
}

Matrix multiply(const Matrix& a, const Matrix& b) {
    Matrix out{};
    for (std::size_t i = 0; i < 4; ++i)
        for (std::size_t j = 0; j < 4; ++j)
            for (std::size_t k = 0; k < 4; ++k)
                out[4 * i + j] += a[4 * i + k] * b[4 * k + j];
    return out;
}

// Where an actor's model stands: the model y up, turned half about x into KH1's world (y down) under the actor's place,
// as KH2's map pieces are (the tea party's seven chairs face their table so; mirrored, away). KH1 turns so
// (sub_140391C70 negates the actor matrix's rows y and z) but sizes the joints after (a unit-sized actor the same).
Matrix actor_frame(const Actor& actor) {
    return multiply(place_matrix(actor.scale, actor.rotation, actor.position),
                    Matrix{1, 0, 0, 0, 0, -1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1});
}

std::array<float, 3> apply(const Matrix& m, const std::array<float, 3>& p) {
    std::array<float, 3> out{};
    for (std::size_t i = 0; i < 3; ++i)
        out[i] = m[4 * i] * p[0] + m[4 * i + 1] * p[1] + m[4 * i + 2] * p[2] + m[4 * i + 3];
    return out;
}

}  // namespace

std::vector<Actor> read_actors(const std::uint8_t* ard, std::size_t size, int program) {
    const Reader r(ard, size);
    const auto root = container(r, 0);
    const std::size_t entry = 6 + static_cast<std::size_t>(program);
    if (program < 0 || entry >= root.size())
        throw std::runtime_error("the .ard has no program " + std::to_string(program));
    std::vector<Actor> out;
    if (root[entry].size == 0)
        return out;
    const auto parts = container(r, root[entry].offset);
    if (parts.empty() || parts[0].size < 4)
        return out;
    const std::size_t at = parts[0].offset;
    for (std::uint32_t i = 0, n = r.get<std::uint32_t>(at); i < n; ++i) {
        const std::size_t a = at + 4 + kActorSize * i;
        const auto type = (r.get<std::uint32_t>(a) >> 16) & 0xff;
        if (type != kObjectActor && type != kBreakActor && type != kPieceActor)
            continue;
        Actor actor;
        actor.piece = type == kPieceActor;
        for (std::size_t c = 0; c < 3; ++c) {
            actor.position[c] = r.get<float>(a + 28 + 4 * c);
            actor.scale[c] = r.get<float>(a + 44 + 4 * c);
            actor.rotation[c] = r.get<float>(a + 56 + 4 * c);
        }
        actor.role = r.get<std::int8_t>(a + 84);
        actor.kind = r.get<std::uint8_t>(a + 86);
        if (actor.piece)
            actor.name = "item" + std::to_string(actor.kind);
        else
            for (std::size_t c = 0; c < 16 && r.get<char>(a + 104 + c) != '\0'; ++c)
                actor.name += r.get<char>(a + 104 + c);
        out.push_back(std::move(actor));
    }
    return out;
}

namespace {

// An item's entry `entry` of its part 0's .bin (sub_140288030), where it lies in the .ard; false when it has none
bool piece_entry(const std::uint8_t* ard, std::size_t size, int item, std::size_t entry, Entry* out) {
    const Reader r(ard, size);
    const auto root = container(r, 0);
    if (root.size() < 2 || root[1].size == 0)
        return false;
    const auto items = container(r, root[1].offset);
    if (item < 0 || static_cast<std::size_t>(item) >= items.size() || items[static_cast<std::size_t>(item)].size == 0)
        return false;
    const auto parts = container(r, items[static_cast<std::size_t>(item)].offset);
    if (parts.empty() || parts[0].size < 0x20 || parts[0].offset > size || parts[0].size > size - parts[0].offset)
        return false;
    const auto entries = bin_entries(ard + parts[0].offset, parts[0].size);
    if (entries.size() <= entry || entries[entry].size == 0)
        return false;
    *out = {parts[0].offset + entries[entry].offset, entries[entry].size};
    return true;
}

}  // namespace

bool read_piece_model(const std::uint8_t* ard, std::size_t size, int item, std::uint32_t* out) {
    Entry e{};
    if (!piece_entry(ard, size, item, kPieceModelEntry, &e))
        return false;
    *out = e.offset;
    return true;
}

std::vector<CollisionFace> read_piece_collision(const std::uint8_t* ard, std::size_t size, const Actor& actor,
                                                float turn) {
    Entry e{};
    if (!actor.piece || !piece_entry(ard, size, actor.kind, kPieceCollisionEntry, &e))
        return {};
    const Matrix at = place_matrix(actor.scale, actor.rotation, actor.position);
    const float c = std::cos(-turn), sn = std::sin(-turn);
    return collision_faces(Reader(ard, size), e, [&](const std::array<float, 3>& p) {
        auto q = (apply)(at, p);
        const float x = q[0] - actor.position[0], z = q[2] - actor.position[2];
        q[0] = actor.position[0] + c * x + sn * z;
        q[2] = actor.position[2] - sn * x + c * z;
        return q;
    });
}

void pose_piece(std::vector<RawSkyGroup>& groups, const Actor& actor) {
    // (its .gvbl is in KH1's world already, y down as the room's: the chair's runs y 0 to -428; no half turn)
    const Matrix at = place_matrix(actor.scale, actor.rotation, actor.position);
    for (RawSkyGroup& g : groups)
        for (RawVertex& v : g.vertices)
            v.position = (apply)(at, v.position);  // (not std::apply)
}

namespace {

// An MOBJ's first model (its +32) and that model's skeleton
bool read_mobj(const Reader& r, const Entry& mobj, ObjectModel* out) {
    if (mobj.size < 0x40 || r.get<std::uint32_t>(mobj.offset) != kMobj)
        return false;
    out->model = mobj.offset + r.get<std::uint32_t>(mobj.offset + 32);
    out->joints.clear();
    const auto count = r.get<std::uint32_t>(out->model), skeleton = r.get<std::uint32_t>(out->model + 4);
    if (count > 0x400)
        throw std::runtime_error("an object's skeleton is not one");
    for (std::uint32_t j = 0; j < count; ++j) {
        const std::size_t a = std::size_t{out->model} + skeleton + kJointSize * j;
        Joint joint;
        for (std::size_t c = 0; c < 3; ++c) {
            joint.scale[c] = r.get<float>(a + 4 * c);
            joint.rotation[c] = r.get<float>(a + 16 + 4 * c);
            joint.translation[c] = r.get<float>(a + 32 + 4 * c);
        }
        const auto parent = r.get<std::uint32_t>(a + 44) & kNoParent;
        if (parent != kNoParent && parent >= j)
            throw std::runtime_error("an object's joint before its parent");
        joint.parent = parent == kNoParent ? -1 : static_cast<int>(parent);
        out->joints.push_back(joint);
    }
    return true;
}

}  // namespace

bool read_object_model(const std::uint8_t* ard, std::size_t size, int kind, ObjectModel* out) {
    const Reader r(ard, size);
    const auto root = container(r, 0);
    if (root.empty())
        return false;
    const auto kinds = container(r, root[0].offset);
    if (kind < 0 || static_cast<std::size_t>(kind) >= kinds.size() || kinds[static_cast<std::size_t>(kind)].size == 0)
        return false;
    const auto parts = container(r, kinds[static_cast<std::size_t>(kind)].offset);
    return !parts.empty() && read_mobj(r, parts[0], out);
}

bool read_mdls_model(const std::uint8_t* mdls, std::size_t size, ObjectModel* out) {
    const Reader r(mdls, size);
    const auto parts = container(r, 0);
    return !parts.empty() && read_mobj(r, parts[0], out);
}

PosedObject pose_object(const std::uint8_t* cvbl, std::size_t size, const ObjectModel& model, const Actor& actor,
                        const std::vector<JointMatrix>* posed) {
    const Reader r(cvbl, size);
    if (r.get<std::uint32_t>(0) != kCvbl)
        throw std::runtime_error("not a .cvbl");
    std::vector<Matrix> joints;
    if (posed != nullptr) {
        joints = *posed;
    } else {
        const Matrix at = actor_frame(actor);
        for (const Joint& j : model.joints) {
            const Matrix local = place_matrix(j.scale, j.rotation, j.translation);
            joints.push_back(multiply(j.parent < 0 ? at : joints[static_cast<std::size_t>(j.parent)], local));
        }
    }
    const auto flags = r.get<std::uint32_t>(8);
    const std::size_t textures = (flags & 0x10000U) != 0 ? (flags & 0xffffU) : 0;
    PosedObject out;
    for (std::uint32_t m = 0, meshes = r.get<std::uint32_t>(4); m < meshes; ++m) {
        const std::size_t record = 0x10 + 32 * textures + 16 * std::size_t{m};
        const auto kind = r.get<std::uint8_t>(record + 2);
        if (kind != 8 && kind != 9) {
            ++out.skipped;
            continue;
        }
        const int texture = static_cast<int>(r.get<std::uint32_t>(record + 4));
        std::map<std::uint32_t, std::size_t> slots;  // a matrix slot's joint, as the chunks so far set them
        const auto number_of = [&](std::uint32_t slot) {
            const auto s = slots.find(slot);
            if (s == slots.end() || s->second >= joints.size())
                throw std::runtime_error("a .cvbl vertex takes a joint the skeleton lacks");
            return s->second;
        };
        const auto joint_of = [&](std::uint32_t slot) -> const Matrix& { return joints[number_of(slot)]; };
        std::size_t chunk = r.get<std::uint32_t>(record + 12) + kChunksAt;
        for (;;) {
            const auto type = r.get<std::uint32_t>(chunk), length = r.get<std::uint32_t>(chunk + 4);
            if (type == kEndChunk)
                break;
            if (length < 8)
                throw std::runtime_error("a .cvbl chunk without length");
            if (type == kJointChunk) {
                slots[r.get<std::uint32_t>(chunk + 12)] = r.get<std::uint32_t>(chunk + 8);
            } else {
                ObjectStrip strip;
                strip.texture = texture;
                strip.prim = r.get<std::uint32_t>(chunk + 16);
                const std::size_t stride = kind == 8 ? 48 : 80;
                for (std::uint32_t k = 0, n = r.get<std::uint32_t>(chunk + 8); k < n; ++k) {
                    const std::size_t v = chunk + kStripVertices + stride * k;
                    RawVertex out_v;
                    const std::array<float, 3> p{r.get<float>(v + 32), r.get<float>(v + 36), r.get<float>(v + 40)};
                    if (kind == 8) {
                        out_v.position = apply(joint_of(r.get<std::uint16_t>(v + 12)), p);
                        strip.joints.push_back(static_cast<int>(number_of(r.get<std::uint16_t>(v + 12))));
                    } else {
                        strip.joints.push_back(-1);
                        // sum of weight x each slot's joint (the remaster's six-matrix shader, 0x1403b95f0)
                        const auto n_slots = std::min<std::uint16_t>(r.get<std::uint16_t>(v + 12), 6);
                        for (std::uint16_t i = 0; i < n_slots; ++i) {
                            const auto q = apply(joint_of(r.get<std::uint8_t>(v + 24 + i)), p);
                            const float w = r.get<float>(v + 48 + 4 * std::size_t{i});
                            for (std::size_t c = 0; c < 3; ++c)
                                out_v.position[c] += w * q[c];
                        }
                    }
                    out_v.color = {0x80, 0x80, 0x80, 0x80};
                    out_v.uv = {r.get<float>(v + 16), r.get<float>(v + 20)};
                    out_v.ends = r.get<std::uint16_t>(v + 14);
                    strip.vertices.push_back(out_v);
                }
                out.strips.push_back(std::move(strip));
            }
            chunk += length;
        }
    }
    return out;
}

namespace {

constexpr std::uint32_t kMmtn = 0x4e544d4d;
constexpr float kPi = 3.1415927F;

float wrap_turn(float a) {
    if (!(std::fabs(a) < 1000.0F))  // (a file's nonsense: not turned back round by round)
        return std::isfinite(a) ? std::remainder(a, 2.0F * kPi) : 0.0F;
    while (a > kPi)
        a -= 2.0F * kPi;
    while (a < -kPi)
        a += 2.0F * kPi;
    return a;
}

// A channel's value at `t` (1/256 frames): sub_14038F820, its modes before its first key and after its last 0 held,
// 1 carried on along the end's slope, 2 repeated
float channel_value(const ObjectMotion& m, const ObjectMotion::Channel& ch, std::int32_t t) {
    const auto key = [&](std::size_t i) -> const ObjectMotion::Key& {
        if (std::size_t{ch.first} + i >= m.keys.size())
            throw std::runtime_error("a motion's channel names keys past its last");
        return m.keys[ch.first + i];
    };
    const ObjectMotion::Key& first = key(0);
    if (ch.count <= 1)
        return first.value;
    const ObjectMotion::Key& last = key(ch.count - 1u);
    const std::int32_t span = last.time - first.time;
    if (t <= first.time) {
        const int before = (ch.modes >> 4) & 3;
        if (before == 0)
            return first.value;
        if (before == 1) {
            const ObjectMotion::Key& next = key(1);
            const float slope = first.kind == 1 && next.time != first.time
                                    ? (next.value - first.value) / static_cast<float>(next.time - first.time)
                                    : first.in;
            return first.value - static_cast<float>(first.time - t) * slope;
        }
        if (before == 2 && span > 0)
            while (first.time > t)
                t += span;
    }
    if (t >= last.time) {
        const int after = ch.modes >> 6;
        if (after == 0)
            return last.value;
        if (after == 1) {
            const ObjectMotion::Key& previous = key(ch.count - 2u);
            const float slope = last.kind == 1 && last.time != previous.time
                                    ? (last.value - previous.value) / static_cast<float>(last.time - previous.time)
                                    : last.out;
            return last.value + static_cast<float>(t - last.time) * slope;
        }
        if (after == 2 && span > 0)
            while (t > last.time)
                t -= span;
    }
    std::size_t lo = 0, hi = ch.count - 1u;
    while (hi - lo > 1) {
        const std::size_t mid = (lo + hi) / 2;
        if (t == key(mid).time)
            return key(mid).value;
        (t > key(mid).time ? lo : hi) = mid;
    }
    const ObjectMotion::Key &a = key(hi - 1), &b = key(hi);
    if (a.kind == 0 || b.time == a.time)
        return a.value;
    const float length = static_cast<float>(b.time - a.time), x = static_cast<float>(t - a.time), u = x / length;
    if (a.kind == 1)
        return a.value + u * (b.value - a.value);
    return (2 * u * u * u - 3 * u * u + 1) * a.value + (3 * u * u - 2 * u * u * u) * b.value +
           length * (u * u * u - 2 * u * u + u) * a.out + length * (u * u * u - u * u) * b.in;
}

// The value a channel or constant sets (1-3 size, 4-6 turn, 7-9 place) of a joint's or helper's
void set_value(std::array<float, 3>& scale, std::array<float, 3>& rotation, std::array<float, 3>& translation,
               int value, float to) {
    if (value >= 1 && value <= 3)
        scale[static_cast<std::size_t>(value - 1)] = to;
    else if (value >= 4 && value <= 6)
        rotation[static_cast<std::size_t>(value - 4)] = wrap_turn(to);
    else if (value >= 7 && value <= 9)
        translation[static_cast<std::size_t>(value - 7)] = to;
}

}  // namespace

namespace {

// An MMTN's motion `motion` (its table's offsets at +0x30, -1 none, 0 the end)
bool read_mmtn(const Reader& r, const Entry& part, int motion, ObjectMotion* out) {
    if (part.size < 0x34 || r.get<std::uint32_t>(part.offset) != kMmtn)
        return false;
    const std::size_t mmtn = part.offset, table = mmtn + r.get<std::uint32_t>(mmtn + 0x30);
    std::size_t end = mmtn + part.size;
    std::int32_t at = -1;
    for (std::size_t i = 0, o = table; o + 4 <= end; ++i, o += 4) {
        const auto v = r.get<std::int32_t>(o);
        if (v == 0)
            break;
        if (v != -1)
            end = std::min(end, table + static_cast<std::size_t>(v));
        if (i == static_cast<std::size_t>(motion)) {
            at = v;
            break;
        }
    }
    if (motion < 0 || at < 0)
        return false;
    const std::size_t m = table + static_cast<std::size_t>(at);
    std::uint32_t h[12];
    for (std::size_t i = 0; i < 12; ++i)
        h[i] = r.get<std::uint32_t>(m + 0x10 + 4 * i);
    const std::uint32_t joints = h[0], flags_at = h[1], channels = h[2], channels_at = h[3], helper_channels = h[4],
                        helper_channels_at = h[5], keys_at = h[6], helpers = h[7], helpers_at = h[8], constants = h[9],
                        constants_at = h[10];
    if (joints > 0x400 || channels > 0x10000 || helper_channels > 0x10000 || helpers > 0x400 || constants > 0x10000)
        throw std::runtime_error("an object's motion is not one");
    *out = ObjectMotion{};
    out->length = r.get<std::uint32_t>(m + 4);
    for (std::uint32_t j = 0; j < joints; ++j)
        out->flags.push_back(r.get<std::uint32_t>(m + flags_at + 4 * std::size_t{j}));
    std::size_t key_count = 0;
    const auto read_channels = [&](std::uint32_t count, std::uint32_t from, std::vector<ObjectMotion::Channel>& to) {
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::size_t c = m + from + 6 * std::size_t{i};
            ObjectMotion::Channel ch;
            ch.target = r.get<std::uint16_t>(c);
            ch.modes = r.get<std::uint8_t>(c + 2);
            ch.count = r.get<std::uint8_t>(c + 3);
            ch.first = r.get<std::uint16_t>(c + 4);
            key_count = std::max(key_count, std::size_t{ch.first} + ch.count);
            to.push_back(ch);
        }
    };
    read_channels(channels, channels_at, out->channels);
    read_channels(helper_channels, helper_channels_at, out->helper_channels);
    for (std::size_t i = 0; i < key_count; ++i) {
        const std::size_t k = m + keys_at + 16 * i;
        const auto word = r.get<std::uint32_t>(k);
        out->keys.push_back({static_cast<std::int32_t>(word >> 8), static_cast<int>(word & 0xff), r.get<float>(k + 4),
                             r.get<float>(k + 8), r.get<float>(k + 12)});
    }
    for (std::uint32_t i = 0; i < helpers; ++i) {
        const std::size_t a = m + helpers_at + 40 * std::size_t{i};
        ObjectMotion::Helper helper;
        for (std::size_t c = 0; c < 3; ++c) {
            helper.scale[c] = r.get<float>(a + 4 * c);
            helper.rotation[c] = r.get<float>(a + 16 + 4 * c);
            helper.translation[c] = r.get<float>(a + 28 + 4 * c);
        }
        helper.parent = r.get<std::int32_t>(a + 12);
        out->helpers.push_back(helper);
    }
    for (std::uint32_t i = 0; i < constants; ++i) {
        const std::size_t a = m + constants_at + 8 * std::size_t{i};
        out->constants.push_back({r.get<std::uint16_t>(a), r.get<std::uint16_t>(a + 2), r.get<float>(a + 4)});
    }
    return true;
}

}  // namespace

bool read_object_motion(const std::uint8_t* ard, std::size_t size, int kind, int motion, ObjectMotion* out) {
    const Reader r(ard, size);
    const auto root = container(r, 0);
    if (root.empty())
        return false;
    const auto kinds = container(r, root[0].offset);
    if (kind < 0 || static_cast<std::size_t>(kind) >= kinds.size() || kinds[static_cast<std::size_t>(kind)].size == 0)
        return false;
    const auto parts = container(r, kinds[static_cast<std::size_t>(kind)].offset);
    return parts.size() >= 2 && read_mmtn(r, parts[1], motion, out);
}

bool read_mset_motion(const std::uint8_t* mset, std::size_t size, int motion, ObjectMotion* out) {
    const Reader r(mset, size);
    const auto parts = container(r, 0);
    return !parts.empty() && read_mmtn(r, parts[0], motion, out);
}

std::vector<JointMatrix> object_joints(const ObjectModel& model, const Actor& actor, const ObjectMotion& motion,
                                       float frame) {
    struct Values final {
        std::array<float, 3> scale, rotation, translation;
    };
    // the rest, then the motion's constants (sub_14038F550), then its channels at the frame (sub_140391C70)
    std::vector<Values> rest;
    for (const Joint& j : model.joints)
        rest.push_back({j.scale, j.rotation, j.translation});
    for (const ObjectMotion::Constant& c : motion.constants)
        if (static_cast<std::size_t>(c.joint) < rest.size())
            set_value(rest[static_cast<std::size_t>(c.joint)].scale, rest[static_cast<std::size_t>(c.joint)].rotation,
                      rest[static_cast<std::size_t>(c.joint)].translation, c.value, c.to);
    std::vector<Values> now = rest;
    const auto t = static_cast<std::int32_t>(frame * 256.0F);
    for (const ObjectMotion::Channel& ch : motion.channels)
        if (ch.target < now.size())
            set_value(now[ch.target].scale, now[ch.target].rotation, now[ch.target].translation, ch.modes & 0xf,
                      channel_value(motion, ch, t));
    std::vector<ObjectMotion::Helper> helpers = motion.helpers;
    for (const ObjectMotion::Channel& ch : motion.helper_channels)
        if (ch.target < helpers.size())
            set_value(helpers[ch.target].scale, helpers[ch.target].rotation, helpers[ch.target].translation,
                      ch.modes & 0xf, channel_value(motion, ch, t));
    // the helper nodes in the model's space: the first the model's root (the actor's frame, sub_140391C70)
    std::vector<Matrix> held;
    for (std::size_t i = 0; i < helpers.size(); ++i) {
        const ObjectMotion::Helper& h = helpers[i];
        const Matrix local = place_matrix(h.scale, h.rotation, h.translation);
        if (i == 0)
            held.push_back(Matrix{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
        else
            held.push_back(h.parent >= 0 && static_cast<std::size_t>(h.parent) < i
                               ? multiply(held[static_cast<std::size_t>(h.parent)], local)
                               : local);
    }
    // each joint (sub_1403900B0): its turn under its parent's unsized one (flag 0x1000000: under the root's; 0x2000000:
    // its rest and constants', built once), its size the parent's times its own, its place from the parent's matrix;
    // flags & 3 == 2: its turn from a helper (bits 2-10, 27), bits 11-19 and 28 a helper giving its place. KH1 keeps
    // a 0x4000000 joint's last matrix: built here as the others.
    const Matrix at = actor_frame(actor);
    std::vector<Matrix> turns, worlds;
    std::vector<std::array<float, 3>> sizes;
    std::vector<JointMatrix> out;
    const auto helper = [&](std::uint32_t n) -> const Matrix& {
        if (n == 0 || n > held.size())
            throw std::runtime_error("a joint names a helper the motion lacks");
        return held[n - 1];
    };
    for (std::size_t j = 0; j < model.joints.size(); ++j) {
        const std::uint32_t f = j < motion.flags.size() ? motion.flags[j] : 0;
        if ((f & 0xe00000U) != 0 || (f & 3U) == 1 || (f & 3U) == 3)
            throw std::runtime_error("a joint aimed, bent by IK or keeping its place (flags " + std::to_string(f) +
                                     ")");
        const int parent = model.joints[j].parent;
        const Matrix identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        const Matrix& parent_turn = parent < 0 ? identity : turns[static_cast<std::size_t>(parent)];
        const Matrix& parent_world = parent < 0 ? identity : worlds[static_cast<std::size_t>(parent)];
        std::array<float, 3> size = now[j].scale;
        if (parent >= 0)
            for (std::size_t c = 0; c < 3; ++c)
                size[c] *= sizes[static_cast<std::size_t>(parent)][c];
        const std::uint32_t place_from = ((f & 0xff800U) | ((f >> 8) & 0x100000U)) >> 11;
        const std::uint32_t turn_from = ((f & 0x7fcU) | ((f >> 16) & 0x800U)) >> 2;
        std::array<float, 3> place{};
        if (place_from != 0) {
            const Matrix& h = helper(place_from);
            place = {h[3], h[7], h[11]};
        } else {
            const std::array<float, 3>& own = now[j].translation;  // (const: not std::apply)
            place = apply(parent_world, own);
        }
        Matrix turn{};
        if ((f & 3U) == 2) {
            turn = helper(turn_from);
            for (std::size_t c = 0; c < 3; ++c) {
                const float n = std::sqrt(turn[c] * turn[c] + turn[4 + c] * turn[4 + c] + turn[8 + c] * turn[8 + c]);
                for (std::size_t row = 0; row < 3 && n > 0.0F; ++row)
                    turn[4 * row + c] /= n;
            }
            turn[3] = turn[7] = turn[11] = 0.0F;
        } else {
            const auto& rotation = (f & 0x2000000U) != 0 ? rest[j].rotation : now[j].rotation;
            const Matrix own = place_matrix({1.0F, 1.0F, 1.0F}, rotation, {0.0F, 0.0F, 0.0F});
            turn = (f & 0x1000000U) != 0 ? own : multiply(parent_turn, own);
        }
        Matrix world = turn;
        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t c = 0; c < 3; ++c)
                world[4 * row + c] *= size[c];
            world[4 * row + 3] = place[row];
        }
        turns.push_back(turn);
        sizes.push_back(size);
        worlds.push_back(world);
        out.push_back(multiply(at, world));
    }
    return out;
}

std::vector<EffectPlace> read_effect_places(const std::uint8_t* bin, std::size_t size, int entry) {
    const auto entries = bin_entries(bin, size);
    if (entry < 0 || static_cast<std::size_t>(entry) >= entries.size())
        throw std::runtime_error("the .bin has no entry " + std::to_string(entry));
    const Entry e = entries[static_cast<std::size_t>(entry)];
    std::vector<EffectPlace> out;
    if (e.size == 0)
        return out;
    // +0 0x6e (0x64 in some rooms, laid out the same), +4 the count, 80-byte records from +16 (sub_1401E1100)
    const Reader r(bin + e.offset, e.size);
    const auto mark = r.get<std::uint32_t>(0);
    if (mark != 0x6e && mark != 0x64)
        throw std::runtime_error("entry " + std::to_string(entry) + " is not a list of effect places");
    const auto count = r.get<std::uint32_t>(4);
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t at = 16 + 80 * i;
        EffectPlace p;
        p.group = static_cast<int>(r.get<std::uint32_t>(at));
        p.id = r.get<std::uint32_t>(at + 4);
        p.key = r.get<std::uint32_t>(at + 8);
        for (std::size_t j = 0; j < 3; ++j) {
            p.place[j] = r.get<float>(at + 16 + 4 * j);
            p.turn[j] = r.get<std::int32_t>(at + 32 + 4 * j);
            p.scale[j] = r.get<float>(at + 48 + 4 * j);
        }
        for (std::size_t j = 0; j < 4; ++j)
            p.colour[j] = r.get<float>(at + 64 + 4 * j);
        out.push_back(p);
    }
    return out;
}

}  // namespace khdays::assets::kh1
