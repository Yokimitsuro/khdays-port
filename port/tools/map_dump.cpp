// What tools/hd/kh1_rooms/make.py works from: a KH2 or KH1 map as a room's settings draw it, a KH1 map's own collision
// and a Days room's, as text. The port's own code reads them (runtime/rooms/kh2_map/); nothing is drawn.
//
//   khdays-map-dump drawing <mod> <settings> <out> [--over <folder>] [--prop <bmd0> [--state <texture>]] [--precise]
//   khdays-map-dump kh1-collision <file.bin> <out>
//   khdays-map-dump days-collision <file> <out>
//
// `drawing`: `<settings>` as the port names a model (mi/wd/wd_nm#3/mdl/nm_01_1), read under --over's graphics/ first,
// then the mod's. A triangle a line: picture, texture, group, shown, alpha pass, three corners x y z s t (map units),
// their colours r g b a, `sides 1|2`. --prop: an object's settings, its game model's BMD0; --state: what is drawn while
// that model shows this texture alone. `kh1-collision`: group, trigger, flags, three corners. `days-collision`:
// ground, wall or ceiling, flags, the corners, then `# <name>` of each record its slots name.
#include "../runtime/rooms/kh2_map/loading.h"

#include <array>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "khdays/assets/days_collision.h"

// (what the port has around a map, done without below)
#include "../runtime/mods/kh2_fx_draw.h"
#include "../runtime/mods/kh2_fx_play.h"
#include "../runtime/mods/names.h"
#include "../runtime/rooms/kh2_maps_switch.h"
#include "../runtime/rooms/kh2_placements.h"

extern "C" {
#include "../gfx/character_shadow.h"
#include "../gfx/g3d.h"
#include "../host/app/host.h"
#include "../host/app/hud_settings.h"
#include "../runtime/core/rom.h"
#include "../runtime/core/session_log.h"
#include "../runtime/core/window.h"
#include "../runtime/mods/texture_levels.h"
#include "../runtime/mods/textures.h"
#include "../runtime/scripts/game_link.h"
}

namespace {
std::vector<std::string> g_roots, g_pictures;
std::string g_prop;

std::vector<unsigned char> read_file(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::FILE *output(const char *path)
{
    std::FILE *out = std::fopen(path, "w");
    if (out == nullptr)
        std::fprintf(stderr, "map-dump: cannot write %s: check the folder exists\n", path);
    return out;
}

int days_collision(const char *file, const char *to)
{
    namespace days = khdays::assets::days;
    days::RoomCollision c;
    std::string why;
    if (!days::parse_collision(read_file(file), &c, &why)) {
        std::fprintf(stderr, "map-dump: %s: %s\n", file, why.c_str());
        return 1;
    }
    std::FILE *out = output(to);
    if (out == nullptr)
        return 1;
    const char *kinds[3] = {"ground", "wall", "ceiling"};
    for (int kind = 0; kind < 3; ++kind)
        for (const auto &f : c.faces[kind]) {
            std::fprintf(out, "%s %u", kinds[kind], unsigned(f.flags));
            for (int k = 0; k < (f.corners >= 4 ? 4 : 3); ++k)
                std::fprintf(out, " %.4f %.4f %.4f", f.v[k][0] / 4096.0, f.v[k][1] / 4096.0, f.v[k][2] / 4096.0);
            for (std::size_t k = 0; k < 4; ++k)
                if (days::slot_names(kind, k) && f.slots[k] != 0xff && f.slots[k] < c.named.size())
                    std::fprintf(out, " # %s", c.named[f.slots[k]].text().c_str());
            std::fprintf(out, "\n");
        }
    std::fclose(out);
    return 0;
}

int kh1_collision(const char *file, const char *to)
{
    const auto data = read_file(file);
    std::FILE *out = output(to);
    if (out == nullptr)
        return 1;
    for (const auto &f : khdays::assets::kh1::read_collision(data.data(), data.size())) {
        std::fprintf(out, "%d %d %u", int(f.group), int(f.trigger), unsigned(f.flags));
        for (const auto &c : f.corners)
            std::fprintf(out, " %.4f %.4f %.4f", c[0], c[1], c[2]);
        std::fprintf(out, "\n");
    }
    std::fclose(out);
    return 0;
}

int drawing(const char *settings, const char *to, const std::string &state, bool precise)
{
    auto map = khdays::kh2_map::read_settings(settings);
    if (!map) {
        std::fprintf(stderr, "map-dump: no graphics/%s.kh2map.txt under the folders given\n", settings);
        return 1;
    }
    if (!g_prop.empty()) {
        khdays::kh2_map::load_prop(*map, settings, 0);
        map->groups = ~0ULL;
        for (auto &p : map->background)
            if (!state.empty() && !p.during.empty() && p.during != state)
                p.triangles.clear();
    } else {
        khdays::kh2_map::load(*map);
    }
    std::FILE *out = output(to);
    if (out == nullptr)
        return 1;
    std::fprintf(out, "groups %llx\n", static_cast<unsigned long long>(map->groups));
    for (std::size_t p = 0; p < map->background.size(); ++p) {
        const auto &pk = map->background[p];
        int group = -1;
        if (p < map->packet_entry.size() && map->packet_entry[p] < map->octree.entries.size())
            group = map->octree.entries[map->packet_entry[p]].group;
        const bool shown = group < 0 || ((map->groups >> group) & 1U) != 0;
        const bool named = pk.replacement >= 0 && std::size_t(pk.replacement) < g_pictures.size();
        for (const auto &t : pk.triangles) {
            std::fprintf(out, "%s %d %d %d %d", named ? g_pictures[std::size_t(pk.replacement)].c_str() : "-",
                         pk.texture, group, shown ? 1 : 0, pk.alpha ? 1 : 0);
            for (const auto &c : t.corners)
                if (precise)
                    std::fprintf(out, " %.9g %.9g %.9g %.4f %.4f", c.x, c.y, c.z, c.s, c.t);
                else
                    std::fprintf(out, " %.4f %.4f %.4f %.4f %.4f", c.x, c.y, c.z, c.s, c.t);
            for (const auto &c : t.corners)
                std::fprintf(out, " %.3f %.3f %.3f %.3f", c.r, c.g, c.b, c.a);
            std::fprintf(out, " sides %d\n", t.two_sided ? 2 : 1);
        }
    }
    std::fclose(out);
    return 0;
}

int usage()
{
    std::fprintf(stderr,
                 "map-dump drawing <mod> <settings> <out> [--over <folder>] [--prop <bmd0> [--state <texture>]] "
                 "[--precise]\nmap-dump kh1-collision <file.bin> <out>\nmap-dump days-collision <file> <out>\n");
    return 2;
}
} // namespace

int main(int argc, char **argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    if (argc == 4 && what == "days-collision")
        return days_collision(argv[2], argv[3]);
    if (argc == 4 && what == "kh1-collision")
        return kh1_collision(argv[2], argv[3]);
    if (argc < 5 || what != "drawing")
        return usage();
    std::string state;
    bool precise = false;
    g_roots = {argv[2]};
    for (int i = 5; i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--precise")
            precise = true;
        else if (option == "--over" && i + 1 < argc)
            g_roots.insert(g_roots.begin(), argv[++i]);
        else if (option == "--prop" && i + 1 < argc)
            g_prop = argv[++i];
        else if (option == "--state" && i + 1 < argc)
            state = argv[++i];
        else
            return usage();
    }
    return drawing(argv[3], argv[4], state, precise);
}

// The port's own around it: the mod's files and the pictures' names; the rest does nothing, as nothing is drawn.
extern "C" {
int khdays_mods_find(const char *relative, char *path, int size)
{
    for (const std::string &root : g_roots) {
        const std::string p = root + "/" + relative;
        if (std::filesystem::exists(p)) {
            std::snprintf(path, std::size_t(size), "%s", p.c_str());
            return 1;
        }
    }
    return 0;
}
void khdays_log(const char *format, ...)
{
    va_list a;
    va_start(a, format);
    std::vfprintf(stderr, format, a);
    va_end(a);
    std::fputc('\n', stderr);
}
int khdays_textures_add_info(const char *name, int, int, const uint32_t *, uint32_t)
{
    g_pictures.emplace_back(name);
    return int(g_pictures.size()) - 1;
}
int khdays_textures_add_blocks(const char *name, const KhdaysTextureBlocks *, uint32_t, uint32_t)
{
    g_pictures.emplace_back(name);
    return int(g_pictures.size()) - 1;
}
int khdays_textures_known(const char *)
{
    return -1;
}
void khdays_textures_worn(void) {}
const KhdaysTextureBlocks *khdays_texture_levels_dds(const char *, char *, int)
{
    return nullptr;
}
int khdays_names_model(const char *, u32, char *, int)
{
    return 0;
}
int khdays_character_shadows_enabled(void)
{
    return 0;
}
int khdays_host_flare_seen(uint32_t, float *)
{
    return 0;
}
int khdays_host_graphics_flags(void)
{
    return 0;
}
int khdays_kh2_cutscene(void)
{
    return -1;
}
int khdays_kh2_stage_member(void)
{
    return -1;
}
void khdays_rom_kh2_maps_wait(void) {}
int khdays_kh2_maps_live(void)
{
    return 1;
}
int khdays_link_position(float *)
{
    return 0;
}
unsigned khdays_link_frame(void)
{
    return 0;
}
double khdays_link_frame_seconds(void)
{
    return 1.0 / 30.0;
}
int khdays_g3d_base(float *)
{
    return 0;
}
int khdays_g3d_batch_place(const KhdaysG3dBatchFrame *, const KhdaysG3dMeshTriangle *, KhdaysG3dClipVertex *)
{
    return 0;
}
int khdays_g3d_batches_on(void)
{
    return 0;
}
int khdays_g3d_camera(float *)
{
    return 0;
}
int khdays_g3d_camera_in_projection(void)
{
    return 0;
}
int khdays_g3d_flare_test(uint32_t, const float *, float, float)
{
    return 0;
}
void khdays_g3d_light(const KhdaysG3dMaterial *, const float *, float *) {}
void khdays_g3d_matrices(float *, float *, float *) {}
uint32_t khdays_g3d_mesh_add(const KhdaysG3dMeshTriangle *, int32_t)
{
    return 0;
}
int khdays_g3d_mod_batch(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, int32_t, int32_t, int,
                         const KhdaysG3dBatchFrame *)
{
    return 0;
}
int khdays_g3d_mod_cull_sides(float *, float *)
{
    return 0;
}
void khdays_g3d_mod_glow(int32_t) {}
void khdays_g3d_mod_kh2_fog(int) {}
void khdays_g3d_mod_kh2_map(int) {}
void khdays_g3d_mod_kh2_spot(int, float) {}
void khdays_g3d_mod_polygon(const KhdaysG3dClipVertex *, int, uint32_t, uint32_t, int32_t, int, int) {}
void khdays_g3d_mod_skip(uint32_t, uint32_t) {}
void khdays_g3d_texture_matrix(float *) {}
int khdays_g3d_tint(float *)
{
    return 0;
}
int khdays_shadow_entry(int, const float (*)[4])
{
    return -1;
}
void khdays_shadow_entry_again(int) {}
void khdays_shadow_entry_end(void) {}
unsigned khdays_shadow_lists_finished(void)
{
    return 0;
}
const KhdaysShadowOutcome *khdays_shadow_outcome(uintptr_t)
{
    return nullptr;
}
void khdays_shadow_own_begin(uintptr_t, int) {}
void khdays_shadow_own_end(void) {}
void khdays_shadow_set_depth(float) {}
void khdays_shadow_set_level_at(int (*)(const float *)) {}
void khdays_shadow_set_light_alpha_of(float (*)(uintptr_t, const float *)) {}
}

KhdaysRef khdays_reference(const void *)
{
    return {};
}
unsigned char *khdays_window = nullptr;

bool khdays_names_find_model(const std::string &, std::string &, u32 &)
{
    return false;
}
bool khdays_names_model_texture(const char *, const std::string &, khdays::assets::DecodedTexture &)
{
    return false;
}
bool khdays_names_model_bmd0(const char *, u32, std::vector<unsigned char> &bmd0, std::size_t &index)
{
    bmd0 = read_file(g_prop);
    index = 0;
    return !g_prop.empty() && !bmd0.empty();
}

namespace khdays::kh2_fx {
double steps_per_frame()
{
    return 1.0;
}
std::unique_ptr<Effects> Effects::load(const std::string &, const char *, std::string &why, int)
{
    why = "effects are not dumped";
    return nullptr;
}
void advance(kh2::EffectInstance &, Clock &, const kh2::EffectCamera &, std::vector<kh2::EffectDraw> &) {}
void count_sent(const char *, unsigned, unsigned) {}
void submit(Effects &, std::size_t, const std::vector<kh2::EffectDraw> &, float, bool, const std::array<float, 3> *,
            float)
{
}
void send_triangle(const KhdaysG3dClipVertex *, std::uint64_t, std::uint32_t, int, std::uint32_t, std::uint32_t, float)
{
}
void send_flush() {}
} // namespace khdays::kh2_fx
