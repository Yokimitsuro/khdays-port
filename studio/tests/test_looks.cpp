// A DS model's other animations (BVA0, BMA0, BTA0, BTP0) read and sampled as the game's G3D samples them, the
// texture matrices of its two ways, and a game model's meshes looked at a frame (core/models/game_looks.h).
// Every file made here.
#include "test.h"

#include "core/models/game_looks.h"

#include "khdays/assets/material_animation.h"

#include <cmath>
#include <cstring>

using namespace studio;
namespace assets = khdays::assets;

namespace {

using Bytes = std::vector<std::uint8_t>;

void add8(Bytes& d, std::uint32_t v) {
    d.push_back(static_cast<std::uint8_t>(v & 0xFF));
}
void add16(Bytes& d, std::uint32_t v) {
    add8(d, v);
    add8(d, v >> 8);
}
void add32(Bytes& d, std::uint32_t v) {
    add16(d, v & 0xFFFF);
    add16(d, v >> 16);
}
void put32(Bytes& d, std::size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        d[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF);
}
void add_name(Bytes& d, const std::string& name) {
    for (std::size_t i = 0; i < 16; ++i)
        add8(d, i < name.size() ? static_cast<std::uint8_t>(name[i]) : 0);
}

// A NitroSystem dictionary: each entry's `unit` bytes of data, then the names.
Bytes dictionary(const std::vector<std::pair<std::string, Bytes>>& entries, std::size_t unit) {
    Bytes d;
    const std::size_t tree = 8 + 4 * (entries.size() + 1);
    add8(d, 0);
    add8(d, static_cast<std::uint32_t>(entries.size()));
    add16(d, 0);  // its size, written below
    add16(d, 0);
    add16(d, static_cast<std::uint32_t>(tree));
    d.resize(tree, 0);
    add16(d, static_cast<std::uint32_t>(unit));
    add16(d, static_cast<std::uint32_t>(4 + unit * entries.size()));
    for (const auto& [name, data] : entries) {
        Bytes padded = data;
        padded.resize(unit, 0);
        d.insert(d.end(), padded.begin(), padded.end());
    }
    for (const auto& [name, data] : entries)
        add_name(d, name);
    d[2] = static_cast<std::uint8_t>(d.size() & 0xFF);
    d[3] = static_cast<std::uint8_t>(d.size() >> 8);
    return d;
}

// An animation file of one animation `anim` named `name` (its offsets counted from its start).
Bytes animation_file(const char* magic, const char* block, const std::string& name, const Bytes& anim) {
    Bytes f;
    for (int i = 0; i < 4; ++i)
        add8(f, static_cast<std::uint8_t>(magic[i]));
    add16(f, 0xFEFF);
    add16(f, 1);
    add32(f, 0);
    add16(f, 0x10);
    add16(f, 1);
    add32(f, 0x14);
    const std::size_t at = f.size();
    for (int i = 0; i < 4; ++i)
        add8(f, static_cast<std::uint8_t>(block[i]));
    add32(f, 0);
    Bytes offset;
    const Bytes probe = dictionary({{name, Bytes(4, 0)}}, 4);
    add32(offset, static_cast<std::uint32_t>(8 + probe.size()));
    const Bytes dict = dictionary({{name, offset}}, 4);
    f.insert(f.end(), dict.begin(), dict.end());
    f.insert(f.end(), anim.begin(), anim.end());
    put32(f, at + 4, static_cast<std::uint32_t>(f.size() - at));
    put32(f, 8, static_cast<std::uint32_t>(f.size()));
    return f;
}

bool near(float a, float b) {
    return std::fabs(a - b) < 1e-3f;
}

}  // namespace

TEST(texture_matrix_as_maya_and_3ds_max_make_it) {
    // scale 2, translation -1/4 in a 32 x 32 texture (an effect's quarter circle drawn whole)
    assets::TextureSrt srt;
    srt.scale = {2, 2};
    srt.translation = {-0.25f, -0.25f};
    const auto max = assets::texture_matrix(2, srt, 32, 32);
    CHECK(near(max[0], 2) && near(max[1], 0) && near(max[2], 0) && near(max[3], 2));
    CHECK(near(max[4], 0) && near(max[5], -32));  // texmtxCalc_flagR__2: scale * (-W/2 - tS W) + W/2 ...
    const auto maya = assets::texture_matrix(0, srt, 32, 32);
    CHECK(near(maya[4], 16) && near(maya[5], -48));  // texmtxCalc_flagR_: -S tS W; (1 - S) H + S tT H
    // scale one, no rotation: both only move it (texmtxCalc_flagRS_ and _2: -tS W, tT H)
    assets::TextureSrt moved;
    moved.translation = {0.5f, 0.25f};
    for (int mode : {0, 2}) {
        const auto m = assets::texture_matrix(mode, moved, 16, 8);
        CHECK(near(m[0], 1) && near(m[3], 1) && near(m[4], -8) && near(m[5], 2));
    }
    // a quarter turn about the texture's middle (texmtxCalc_flagTS__2)
    assets::TextureSrt turned;
    turned.sin = 1;
    turned.cos = 0;
    const auto t = assets::texture_matrix(2, turned, 32, 32);
    CHECK(near(t[0], 0) && near(t[1], 1) && near(t[2], -1) && near(t[3], 0) && near(t[4], 32) && near(t[5], 0));
    // the game has no other way
    const auto none = assets::texture_matrix(1, srt, 32, 32);
    CHECK(none[0] == 1 && none[3] == 1 && none[4] == 0 && none[5] == 0);
}

TEST(material_colours_sampled_by_their_steps) {
    // one material: diffuse every second frame (red, green), alpha every fourth to frame 8, then every frame
    Bytes anim;
    for (char c : {'M', '\0', 'A', 'M'})
        add8(anim, static_cast<std::uint8_t>(c));
    add16(anim, 10);  // frames
    add16(anim, 0);
    const std::size_t dict_size = dictionary({{"mat", Bytes(20, 0)}}, 20).size();
    const std::uint32_t colours = static_cast<std::uint32_t>(8 + dict_size), alphas = colours + 4;
    Bytes tracks;
    add32(tracks, 0x40000000u | (9u << 16) | colours);  // diffuse, step 2
    add32(tracks, 0x20000000u | 0x7FFF);                // ambient constant
    add32(tracks, 0x20000000u);
    add32(tracks, 0x20000000u);
    add32(tracks, 0x80000000u | (8u << 16) | alphas);  // alpha, step 4, last stepped frame 8
    const Bytes dict = dictionary({{"mat", tracks}}, 20);
    anim.insert(anim.end(), dict.begin(), dict.end());
    add16(anim, 0x001F);
    add16(anim, 0x03E0);
    for (std::uint32_t a : {0u, 8u, 31u, 20u})
        add8(anim, a);
    const Bytes file = animation_file("BMA0", "MAT0", "fx00", anim);
    assets::MaterialAnimations all;
    assets::load_material_animations(file.data(), file.size(), all);
    CHECK(all.colour.size() == 1 && all.colour[0].name == "fx00" && all.colour[0].frames == 10);
    const auto& c = all.colour[0];
    CHECK(c.find("mat") == 0 && c.find("other") == -1);
    CHECK(c.sample(0, 0).diffuse == 0x001F && c.sample(0, 2).diffuse == 0x03E0);
    CHECK(c.sample(0, 1).diffuse == 0x01EF);  // the middle, red and blue apart from green (func_01ff9fd4)
    CHECK(c.sample(0, 0).ambient == 0x7FFF);
    // GetMatColAnmuAlphaValue_: 3 to 1 nearest a key, the middle between, each frame after the last stepped
    CHECK(c.sample(0, 0).alpha == 0 && c.sample(0, 1).alpha == 2 && c.sample(0, 2).alpha == 4);
    CHECK(c.sample(0, 3).alpha == 6 && c.sample(0, 4).alpha == 8 && c.sample(0, 8).alpha == 31);
    CHECK(c.sample(0, 9).alpha == 20);
}

TEST(texture_srt_visibility_and_patterns_sampled) {
    // BTA0: scale 2, a quarter turn, translation S every frame (16 bits)
    Bytes srt;
    for (char ch : {'M', '\0', 'A', 'T'})
        add8(srt, static_cast<std::uint8_t>(ch));
    add16(srt, 2);
    add8(srt, 0);
    add8(srt, 0);
    const std::uint32_t values = static_cast<std::uint32_t>(8 + dictionary({{"mat", Bytes(40, 0)}}, 40).size());
    Bytes t;
    add32(t, 0x20000000u);
    add32(t, 0x2000);  // scale S 2
    add32(t, 0x20000000u);
    add32(t, 0x1000);
    add32(t, 0x20000000u);
    add32(t, 0x1000);  // sine 1, cosine 0
    add32(t, 0x10000000u | 1);
    add32(t, values);  // translation S: 1/4, 1/2
    add32(t, 0x20000000u);
    add32(t, 0);
    const Bytes srt_dict = dictionary({{"mat", t}}, 40);
    srt.insert(srt.end(), srt_dict.begin(), srt_dict.end());
    add16(srt, 0x0400);
    add16(srt, 0x0800);
    // BVA0: two nodes, three frames, the second shown at frame 1 only
    Bytes vis;
    for (char ch : {'V', '\0', 'A', 'V'})
        add8(vis, static_cast<std::uint8_t>(ch));
    add16(vis, 3);
    add16(vis, 2);
    add16(vis, 0);
    add16(vis, 0);
    add32(vis, 0x1D);
    // BTP0: texture a until frame 5, then b in palette pb
    Bytes pat;
    for (char ch : {'M', '\0', 'P', 'T'})
        add8(pat, static_cast<std::uint8_t>(ch));
    add16(pat, 10);
    add8(pat, 2);
    add8(pat, 2);
    const std::size_t pat_dict = dictionary({{"mat", Bytes(8, 0)}}, 8).size();
    const std::uint32_t keys = static_cast<std::uint32_t>(0x0C + pat_dict), names = keys + 8;
    add16(pat, names);
    add16(pat, names + 32);
    Bytes track;
    add16(track, 2);
    add16(track, 0);
    add16(track, 819);  // two keys in ten frames
    add16(track, keys);
    const Bytes d = dictionary({{"mat", track}}, 8);
    pat.insert(pat.end(), d.begin(), d.end());
    add16(pat, 0);
    add8(pat, 0);
    add8(pat, 255);
    add16(pat, 5);
    add8(pat, 1);
    add8(pat, 1);
    add_name(pat, "a");
    add_name(pat, "b");
    add_name(pat, "pa");
    add_name(pat, "pb");

    assets::MaterialAnimations all;
    for (const Bytes& f : {animation_file("BTA0", "SRT0", "fx", srt), animation_file("BVA0", "VIS0", "fx", vis),
                           animation_file("BTP0", "PAT0", "fx", pat)})
        assets::load_material_animations(f.data(), f.size(), all);
    CHECK(all.srt.size() == 1 && all.visibility.size() == 1 && all.pattern.size() == 1);
    const auto s0 = all.srt[0].sample(0, 0), s1 = all.srt[0].sample(0, 1);
    CHECK(near(s0.scale[0], 2) && near(s0.scale[1], 1) && near(s0.sin, 1) && near(s0.cos, 0));
    CHECK(near(s0.translation[0], 0.25f) && near(s1.translation[0], 0.5f));
    const auto& v = all.visibility[0];
    CHECK(v.visible(0, 0) == true && v.visible(1, 0) == false && v.visible(1, 1) == true && v.visible(1, 2) == false);
    CHECK(!v.visible(2, 0).has_value());
    const auto& p = all.pattern[0];
    CHECK(p.sample(0, 4) == std::make_pair(std::string("a"), std::string()));
    CHECK(p.sample(0, 5) == std::make_pair(std::string("b"), std::string("pb")));
    CHECK(p.sample(0, 9).first == "b");
}

TEST(game_looks_follow_the_animations_of_their_name) {
    // a material at alpha 0 that its colour animation fades in, on a node its visibility animation hides
    Bytes anim;
    for (char c : {'M', '\0', 'A', 'M'})
        add8(anim, static_cast<std::uint8_t>(c));
    add16(anim, 3);
    add16(anim, 0);
    const std::uint32_t alphas = static_cast<std::uint32_t>(8 + dictionary({{"glow", Bytes(20, 0)}}, 20).size());
    Bytes tracks;
    add32(tracks, 0x20000000u | 0x001F);  // red
    add32(tracks, 0x20000000u);
    add32(tracks, 0x20000000u);
    add32(tracks, 0x20000000u);
    add32(tracks, (2u << 16) | alphas);
    const Bytes dict = dictionary({{"glow", tracks}}, 20);
    anim.insert(anim.end(), dict.begin(), dict.end());
    for (std::uint32_t a : {0u, 31u, 31u})
        add8(anim, a);
    Bytes vis;
    for (char ch : {'V', '\0', 'A', 'V'})
        add8(vis, static_cast<std::uint8_t>(ch));
    add16(vis, 3);
    add16(vis, 2);
    add16(vis, 0);
    add16(vis, 0);
    add32(vis, 0x0E);  // node 1 shown at frames 0 and 1 (bits 1, 3), node 0 at frame 1 (bit 2)

    GameModel g;
    g.model.texture_matrix_mode = 2;
    assets::NeutralMesh mesh;
    mesh.material_name = "glow";
    mesh.material_alpha = 0;
    mesh.node = 1;
    mesh.texture_srt_set = true;
    mesh.texture_srt.scale = {2, 2};
    mesh.texture_size = {32, 32};
    g.model.meshes.push_back(mesh);
    for (const Bytes& f :
         {animation_file("BMA0", "MAT0", "glow00", anim), animation_file("BVA0", "VIS0", "glow00", vis)})
        assets::load_material_animations(f.data(), f.size(), g.looks);

    const auto rest = game_looks(g, {}, 0);
    CHECK(rest.size() == 1 && !rest[0].shown);  // alpha 0 at rest: the game draws none of it
    CHECK(rest[0].texture_matrix && near(rest[0].uv[0], 2));
    CHECK(!game_looks(g, "glow00", 0)[0].shown);  // still alpha 0
    const auto lit = game_looks(g, "glow00", 1.5f);
    CHECK(lit[0].shown && near(lit[0].alpha, 1) && near(lit[0].colour[0], 1) && near(lit[0].colour[1], 0));
    CHECK(!game_looks(g, "glow00", 2)[0].shown);  // its node hidden
    const auto only = look_only_animations(g);
    CHECK(only.size() == 1 && only[0].first == "glow00" && only[0].second == 3);
    CHECK(look_frames(g, "glow00") == 3 && look_frames(g, "none") == 0);
}
