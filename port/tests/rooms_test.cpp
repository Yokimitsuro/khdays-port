/* The rooms the mods add (runtime/rooms/added.cpp) and the rooms' slots (runtime/rooms/slots.c): a synthetic world
 * archive of one room, a mod adding one, the archive as served read back -- its room table one room longer, the new
 * record (an id none of the world's, no exits, its collision and model members, its heights its own floors'), its
 * collision LZ-packed as the game's, room 0's model copied -- the added room's index and model; its map's picture
 * after the game's map pictures and its entry in its world's chain; a world the mod adds (its Mission Mode slot, the
 * game world it is played in, its names); and the slots past 24 rooms. */
extern "C" {
#include "../runtime/missions/worlds.h"
}
#include "../runtime/rooms/added.h"
#include "../runtime/rooms/kh1_drawn_ground.h"
#include "../runtime/rooms/kh1_steps.h"
#include "../runtime/rooms/kh2_collision.h"
#include "../runtime/rooms/kh2_map_parts.h"
#include "../runtime/rooms/kh2_map_seat.h"
#include "../runtime/rooms/kh2_map_paving.h"
#include "../runtime/rooms/kh2_map_relay.h"
#include "../runtime/rooms/kh2_map_shapes.h"
#include "../runtime/rooms/kh2_map_waves.h"
#include "../runtime/rooms/slots.h"

extern "C" {
#include "../host/render/png_io.h"
}

#include "khdays/assets/message.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static int failures;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                               \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

/* the mods taken at the start: one, in a temporary folder */
static std::string mod_path;
extern "C" int khdays_mods_started_count(void)
{
    return 1;
}
extern "C" const char *khdays_mods_started_path(int index)
{
    return index == 0 ? mod_path.c_str() : nullptr;
}
/* no KH2 map makes a collision here (runtime/rooms/kh2_collision.h) */
namespace khdays::kh2_collision {
std::map<std::size_t, std::vector<unsigned char>>
replacements(const std::string &, std::size_t, const std::function<std::vector<unsigned char>(std::size_t)> &,
             std::vector<FileRead> *)
{
    return {};
}
std::map<std::size_t, std::shared_ptr<const khdays::assets::days::RoomMove>> fits(const std::string &)
{
    return {};
}
/* the faces' keys: 1 the camera's, 2 the game's own (a gate's) */
bool camera_face(std::uint16_t key)
{
    return (key & 1) != 0;
}
bool game_face(std::uint16_t key)
{
    return (key & 2) != 0;
}
} // namespace khdays::kh2_collision
/* a mod's file, found in `mods_files` */
static fs::path mods_files;
extern "C" int khdays_mods_find(const char *relative, char *path, int size)
{
    const std::string at = (mods_files / relative).generic_string();
    if (!fs::exists(at) || at.size() + 1 > static_cast<std::size_t>(size))
        return 0;
    std::memcpy(path, at.c_str(), at.size() + 1);
    return 1;
}
/* nor moves a room's places (runtime/rooms/kh2_placements.h) */
namespace khdays::kh2_placements {
void fit_room(const std::string &, int, std::shared_ptr<const khdays::assets::days::RoomMove>) {}
} // namespace khdays::kh2_placements
extern "C" void khdays_log(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    std::vfprintf(stdout, format, args);
    va_end(args);
    std::fputc('\n', stdout);
}

static void put16(std::vector<unsigned char> &b, std::size_t at, unsigned v)
{
    b[at] = static_cast<unsigned char>(v);
    b[at + 1] = static_cast<unsigned char>(v >> 8);
}
static void put32(std::vector<unsigned char> &b, std::size_t at, unsigned v)
{
    for (int i = 0; i < 4; ++i)
        b[at + static_cast<std::size_t>(i)] = static_cast<unsigned char>(v >> (8 * i));
}
static unsigned le16(const std::vector<unsigned char> &b, std::size_t at)
{
    return b[at] | (b[at + 1] << 8);
}
static unsigned le32(const std::vector<unsigned char> &b, std::size_t at)
{
    return b[at] | (b[at + 1] << 8) | (b[at + 2] << 16) | (unsigned(b[at + 3]) << 24);
}

/* A P2 of `entries` (each one's bytes and descriptor), its tables then each on a sector. */
static std::vector<unsigned char> p2(const std::vector<std::pair<std::vector<unsigned char>, unsigned>> &entries)
{
    const unsigned n = static_cast<unsigned>(entries.size());
    const std::size_t sizes = 0x10 + ((n + 1) / 2) * 4;
    std::vector<unsigned char> b(0x200, 0);
    b[0] = 'P';
    b[1] = '2';
    put16(b, 2, n);
    put32(b, 0xc, 0x200);
    for (unsigned e = 0; e < n; ++e) {
        put16(b, 0x10 + 2 * e, static_cast<unsigned>((b.size() - 0x200) >> 9));
        put32(b, sizes + 4 * e, entries[e].second);
        b.insert(b.end(), entries[e].first.begin(), entries[e].first.end());
        b.resize((b.size() + 0x1ff) & ~std::size_t{0x1ff}, 0);
    }
    return b;
}

/* An entry of a P2 as stored, LZ-unpacked when its descriptor says so. */
static std::vector<unsigned char> entry(const std::vector<unsigned char> &b, unsigned e, unsigned *desc)
{
    const unsigned n = le16(b, 2) & 0x1ff, base = le32(b, 0xc);
    const std::size_t sizes = 0x10 + ((n + 1) / 2) * 4;
    *desc = le32(b, sizes + 4 * e);
    const std::size_t at = base + (static_cast<std::size_t>(le16(b, 0x10 + 2 * e)) << 9);
    std::vector<unsigned char> raw(b.begin() + static_cast<std::ptrdiff_t>(at),
                                   b.begin() + static_cast<std::ptrdiff_t>(at + (*desc & 0x7fffffff)));
    return (*desc & 0x80000000u) ? khdays::assets::lz_decompress(raw) : raw;
}

static void a_mods_room_added_to_a_world(void)
{
    const fs::path mod = fs::temp_directory_path() / "khdays_rooms_test";
    std::error_code ec;
    fs::remove_all(mod, ec);
    fs::create_directories(mod / "rooms" / "eh" / "plaza");
    mod_path = mod.string();
    std::ofstream(mod / "rooms" / "rooms.txt") << "# a room\nplaza eh\nnot-a-world\ncove isle\ncave nowhere\n";
    // a world of its own played in he, and one with no game world (left out)
    std::ofstream(mod / "rooms" / "worlds.txt")
        << "# its worlds\n[world isle]\nlike = he\nname en = Isle\nname es = Isla del sol\n"
           "[world nowhere]\nname = None\n";
    fs::create_directories(mod / "rooms" / "isle" / "cove");
    std::ofstream(mod / "rooms" / "isle" / "cove" / "room.gltf") << "{}";
    std::ofstream(mod / "rooms" / "isle" / "cove" / "collision.bin") << "c";
    std::ofstream(mod / "rooms" / "eh" / "plaza" / "room.gltf") << "{}";
    const std::vector<unsigned char> collision(0x123, 0x5a);
    std::ofstream(mod / "rooms" / "eh" / "plaza" / "collision.bin", std::ios::binary)
        .write(reinterpret_cast<const char *>(collision.data()), static_cast<std::streamsize>(collision.size()));
    // its map: see-through but its first two pixels (a floor, an edge)
    std::vector<unsigned char> map(192 * 160, 15);
    map[0] = 14;
    map[1] = 10;
    std::vector<unsigned char> greys(16 * 3, 128);
    CHECK(khdays_png_write_indexed((mod / "rooms" / "eh" / "plaza" / "map.png").string().c_str(), map.data(), 192, 160,
                                   greys.data(), 16, 0) == nullptr);
    std::ofstream(mod / "rooms" / "eh" / "plaza" / "map.txt")
        << "# its map\norigin 60 40\nsize 15 10\ncell 0.4\nname Plaza\nname.es Plaza mayor\n";

    // the world: its room table (one room, id 0: its collision member 2, its model member 3), packed
    std::vector<unsigned char> table(8 + 0x28, 0);
    table[0] = 1;
    put32(table, 4, 8);
    table[8] = 0;                   // id
    table[9] = 0;                   // exits
    table[10] = 1;                  // objects
    table[11] = 2;                  // collision
    put32(table, 8 + 0x14, 0x1234); // a word not read, kept
    put32(table, 8 + 0x1c, 0x24);
    put32(table, 8 + 0x20, 0x24);
    table[8 + 0x24] = 0x80;
    table[8 + 0x25] = 3;
    const auto packed = khdays::assets::lz11_literals(table);
    const std::vector<unsigned char> model{'K', 'A', 'P', 'H', 1, 2, 3, 4};
    const auto world = p2({{packed, static_cast<unsigned>(packed.size()) | 0x80000000u},
                           {{}, 0},
                           {std::vector<unsigned char>(16, 7), 16},
                           {model, static_cast<unsigned>(model.size())}});

    khdays_rooms_load();
    std::vector<unsigned char> out;
    CHECK(!khdays_rooms_merge("mi/wd/wd_tt", world, out)); /* no room added to tt */
    CHECK(!khdays_rooms_merge("mi/mi/0001", world, out));
    CHECK(khdays_rooms_merge("mi/wd/wd_eh", world, out));
    CHECK((le16(out, 2) & 0x1ff) == 6);
    unsigned desc = 0;
    const auto rooms = entry(out, 0, &desc);
    CHECK((desc & 0x80000000u) == 0 && rooms[0] == 2);
    // room 0 where it was, its offset moved past the longer table
    CHECK(le32(rooms, 4) == 12 && rooms[12] == 0 && rooms[15] == 2);
    const std::size_t added = le32(rooms, 8);
    CHECK(rooms[added] == 1 && rooms[added + 1] == 0 && rooms[added + 2] == 1 && rooms[added + 3] == 4);
    CHECK(le32(rooms, added + 0x14) == 0x1234);
    CHECK(le32(rooms, added + 8) == 0 && le32(rooms, added + 0x10) == 0); // a collision not read: room 0's heights
    CHECK(rooms[added + le32(rooms, added + 0x20)] == 0x80 && rooms[added + le32(rooms, added + 0x20) + 1] == 5);
    // its collision packed, room 0's model copied
    const auto c = entry(out, 4, &desc);
    CHECK((desc & 0x80000000u) != 0 && c == collision);
    CHECK(entry(out, 5, &desc) == model);
    // its heights its own grounds' (a floor at 5 m, one at -3 and 12 m): the fall's 30 m under the lowest corner, the
    // camera's top 30 m over the highest, the player's 100
    std::vector<unsigned char> floors(0xb0 + 2 * 0x88, 0);
    put16(floors, 0x7c, 2);
    put32(floors, 0xa0, 0xb0);
    for (unsigned g = 0; g < 2; ++g) {
        put16(floors, 0xb0 + 0x88 * g + 0x12, 3);
        for (unsigned k = 0; k < 4; ++k) // (a triangle's fourth corner is not one of its own)
            put32(floors, 0xb0 + 0x88 * g + 0x50 + 12 * k + 4,
                  static_cast<unsigned>(g == 0 ? (k == 3 ? 500 : 5) * 4096 : (k == 0 ? -3 : 12) * 4096));
    }
    std::ofstream(mod / "rooms" / "eh" / "plaza" / "collision.bin", std::ios::binary)
        .write(reinterpret_cast<const char *>(floors.data()), static_cast<std::streamsize>(floors.size()));
    CHECK(khdays_rooms_merge("mi/wd/wd_eh", world, out));
    const auto heights = entry(out, 0, &desc);
    CHECK(static_cast<int>(le32(heights, added + 4)) == -3 * 4096);
    CHECK(static_cast<int>(le32(heights, added + 8)) == -33 * 4096);
    CHECK(static_cast<int>(le32(heights, added + 0xc)) == 42 * 4096);
    CHECK(static_cast<int>(le32(heights, added + 0x10)) == 112 * 4096);

    // a world a mod replaces: the room whose collision is the mod's and whose floors (to 12 m) stand above its tops is
    // given its own; one whose heights hold them, or the game's own room, is left as it is
    const auto world_of = [&](const std::vector<unsigned char> &floor, int fall, int camera, int player) {
        std::vector<unsigned char> t = table;
        put32(t, 8 + 8, static_cast<unsigned>(fall * 4096));
        put32(t, 8 + 0xc, static_cast<unsigned>(camera * 4096));
        put32(t, 8 + 0x10, static_cast<unsigned>(player * 4096));
        return p2({{t, static_cast<unsigned>(t.size())},
                   {{}, 0},
                   {floor, static_cast<unsigned>(floor.size())},
                   {model, static_cast<unsigned>(model.size())}});
    };
    const std::vector<unsigned char> game_floor(0x123, 0x5a);
    auto replaced = world_of(floors, -30, 5, 5);
    CHECK(khdays_rooms_own_heights(world_of(game_floor, -30, 5, 5), replaced));
    const auto raised = entry(replaced, 0, &desc);
    CHECK(static_cast<int>(le32(raised, 8 + 8)) == -33 * 4096 && static_cast<int>(le32(raised, 8 + 0xc)) == 42 * 4096 &&
          static_cast<int>(le32(raised, 8 + 0x10)) == 112 * 4096);
    CHECK(entry(replaced, 2, &desc) == floors);
    auto held = world_of(floors, -30, 20, 20); // (its heights hold its floors)
    const auto held_before = held;
    CHECK(!khdays_rooms_own_heights(world_of(game_floor, -30, 20, 20), held) && held == held_before);
    auto same = world_of(floors, -30, 5, 5); // (the game's own collision)
    CHECK(!khdays_rooms_own_heights(world_of(floors, -30, 5, 5), same));
    CHECK(khdays_rooms_index(mod_path.c_str(), "plaza", "eh") == 1);
    CHECK(khdays_rooms_index(mod_path.c_str(), "plaza", "tt") == -1);
    char path[512];
    CHECK(khdays_rooms_model("mi/wd/wd_eh#5/mdl/eh_00", path, sizeof(path)) &&
          std::strstr(path, "room.gltf") != nullptr);
    CHECK(!khdays_rooms_model("mi/wd/wd_eh#3/mdl/eh_00", path, sizeof(path)));

    // its map: an NCGR as the game's (20 x 24 tiles of 4 bits), the picture after it
    std::vector<unsigned char> ncgr(0x30 + 0x3c00 + 0x10, 0xff);
    std::memcpy(ncgr.data(), "RGCN", 4);
    std::memcpy(ncgr.data() + 0x10, "RAHC", 4);
    put16(ncgr, 0x18, 20);
    put16(ncgr, 0x1a, 24);
    put32(ncgr, 0x1c, 3);
    put32(ncgr, 0x28, 0x3c00);
    put32(ncgr, 0x2c, 0x18);
    const auto pictures = p2({{ncgr, static_cast<unsigned>(ncgr.size())}});
    KhdaysGameFiles game;
    game.read = [&](const std::string &file) {
        return file == "UI/btl/mapchr.p2" ? pictures : file == "mi/wd/wd_eh" ? world : std::vector<unsigned char>();
    };
    CHECK(khdays_rooms_serves("UI/btl/mapchr.p2") && khdays_rooms_serves("UI/btl/es/map.p2") &&
          khdays_rooms_serves("mi/wd/wd_eh") && !khdays_rooms_serves("UI/btl/es/mapx.p2"));
    CHECK(khdays_rooms_merge("UI/btl/mapchr.p2", pictures, out, game));
    CHECK((le16(out, 2) & 0x1ff) == 2);
    const auto picture = entry(out, 1, &desc);
    CHECK(picture.size() == ncgr.size() && picture[0x30] == (14 | (10 << 4)) && picture[0x31] == 0xff &&
          picture[0x30 + 0x3c00] == 0xff);
    // its world's chain (eh's, the game's fifth): one entry of the game's (id 7, "A"), ended by -1
    std::vector<unsigned char> chain(0x1c + 4, 0);
    put32(chain, 0, 0x1c);
    put16(chain, 4, 0x18);
    put16(chain, 6, 7);
    chain[0x18] = 'A';
    put32(chain, 0x1c, 0xffffffffu);
    const auto packed_chain = khdays::assets::lz11_literals(chain);
    const std::vector<unsigned char> none{0xff, 0xff, 0xff, 0xff};
    const auto maps = p2({{none, 4},
                          {none, 4},
                          {none, 4},
                          {none, 4},
                          {packed_chain, static_cast<unsigned>(packed_chain.size()) | 0x80000000u}});
    CHECK(khdays_rooms_merge("UI/btl/es/map.p2", maps, out, game));
    const auto merged = entry(out, 4, &desc);
    const std::size_t at = le32(merged, 0);
    CHECK((desc & 0x80000000u) == 0 && at == 0x1c);
    // after the game's: its id, where its origin falls, the part held, its scale, its picture, its Spanish name
    CHECK(le16(merged, at + 6) == 1 && le16(merged, at + 8) == 60 && le16(merged, at + 0xa) == 40 &&
          le16(merged, at + 0xc) == 15 && le16(merged, at + 0xe) == 10 && le32(merged, at + 0x10) == 1638 &&
          le32(merged, at + 0x14) == 1);
    const char *spanish = "Plaza mayor";
    for (std::size_t i = 0; i <= std::strlen(spanish); ++i)
        CHECK(le16(merged, at + 0x18 + 2 * i) == static_cast<unsigned char>(spanish[i]));
    CHECK(le32(merged, at + le32(merged, at)) == 0xffffffffu);
    CHECK(entry(out, 1, &desc) == none);
    CHECK(khdays_rooms_merge("UI/btl/en/map.p2", maps, out, game));
    CHECK(le16(entry(out, 4, &desc), at + 0x18) == 'P');

    // its world: Mission Mode's slot 13, past the game's twelve and their thirteenth name, shown at he's place
    char like[3] = "";
    CHECK(khdays_mission_slots() == 14);
    CHECK(khdays_mod_world(mod_path.c_str(), "isle", like) == 13 && std::strcmp(like, "he") == 0);
    CHECK(khdays_mod_world(mod_path.c_str(), "nowhere", like) == -1);
    CHECK(khdays_mission_slot_shown(13) == khdays_world_index("he") && khdays_mission_slot_shown(5) == 5);
    // its name after the game's thirteen, in each language (English where it has none)
    std::vector<unsigned char> names(8, 0);
    put32(names, 0, 8);
    put32(names, 4, 13);
    for (int i = 0; i < 13; ++i) {
        const std::size_t at_name = names.size();
        names.resize(at_name + 8, 0);
        put32(names, at_name, 8);
        names[at_name + 4] = static_cast<unsigned char>('A' + i);
    }
    const auto packed_names = khdays::assets::lz11_literals(names);
    CHECK(khdays_rooms_serves("UI/cm/str/world_id_es.s.z") && !khdays_rooms_serves("UI/cm/str/world_id_es.s"));
    CHECK(khdays_rooms_merge("UI/cm/str/world_id_es.s.z", packed_names, out, game));
    auto served = khdays::assets::lz_decompress(out);
    CHECK(le32(served, 4) == 14 && served.size() == names.size() + 4 + 2 * (std::strlen("Isla del sol") + 1));
    CHECK(le16(served, names.size() + 4) == 'I' && le16(served, names.size() + 4 + 2 * 5) == 'd');
    CHECK(khdays_rooms_merge("UI/cm/str/world_id_de.s.z", packed_names, out, game));
    served = khdays::assets::lz_decompress(out);
    CHECK(le32(served, names.size()) == 4 + 2 * (std::strlen("Isle") + 1));
    fs::remove_all(mod, ec);
}

static void slots_past_24_rooms(void)
{
    CHECK(khdays_room_slot(30) == -1);
    khdays_room_slot_set(30, 2);
    khdays_room_slot_set(3, 1);
    CHECK(khdays_room_slot(30) == 2 && khdays_room_slot(3) == 1 && khdays_room_slot(29) == -1);
    khdays_room_slot_set(30, -1);
    CHECK(khdays_room_slot(30) == -1);
    khdays_room_slots_clear();
    CHECK(khdays_room_slot(3) == -1 && khdays_room_slot(-1) == -1);
}

// `stretch_lay`: ranges of a map laid end to end, flat and along an arch
static void a_part_laid_anew(void)
{
    using khdays::kh2_map::MapLay;
    const auto read = [](const char *line, MapLay &lay) {
        std::istringstream words(line);
        lay = {};
        return khdays::kh2_map::read_lay(words, lay);
    };
    const auto near = [](double a, double b) { return std::fabs(a - b) < 1e-6; };
    MapLay lay;
    // a wall of two bays (0 to 4) drawn out to 6: three, the middle one half the second and that turned over
    CHECK(read("x 0 0 0 4 9 1 0 2 2 3 3 2 2 4 tex 1 3", lay) && lay.takes(3) && !lay.takes(2));
    const auto drawn_out = [](double at, double) { return at > 2.0 ? at + 2.0 : at; };
    auto slabs = lay.slabs(drawn_out);
    CHECK(slabs.size() == 4 && near(slabs[0].to[0], 0.0) && near(slabs[3].to[1], 6.0));
    CHECK(near(slabs[2].from[0], 3.0) && near(slabs[2].from[1], 2.0) && near(slabs[2].to[0], 3.0) &&
          near(slabs[2].to[1], 4.0) && near(slabs[2].up[0], 0.0));
    // a gable (springing 0 and 6, its ridge 4 high) put twice as wide: cut at either ridge, each end on the new line
    CHECK(read("x 0 0 0 6 4 1 0 3 1 3 3 5 3 6 arch 0 0 3 4 6 0", lay));
    slabs = lay.slabs([](double at, double) { return 2.0 * at; });
    for (std::size_t i = 0; i < slabs.size(); ++i) {
        CHECK(i == 0 || near(slabs[i].to[0], slabs[i - 1].to[1]));
        for (std::size_t k = 0; k < 2; ++k) {
            const double own = 4.0 - std::fabs(slabs[i].from[k] - 3.0) * 4.0 / 3.0;
            const double put = 4.0 - std::fabs(slabs[i].to[k] - 6.0) * 4.0 / 6.0;
            CHECK(near(slabs[i].up[k], put - own));
        }
    }
    CHECK(near(slabs.front().to[0], 0.0) && near(slabs.back().to[1], 12.0));
    CHECK(!read("x 0 0 0 4 9 1 0 2 2", lay));                // a range's half
    CHECK(!read("x 0 0 0 4 9 1 0 2 arch 0 0", lay));         // an arch of one point
    CHECK(!read("x 0 0 0 4 9 1 2 0", lay));                  // ends before it starts
    CHECK(!read("y 0 0 0 4 9 1 0 2", lay));                  // not along x or z
    CHECK(!read("x 0 0 0 4 9 1 0 2 arch 0 0 2 1 tex", lay)); // no texture after `tex`
    // raised as a height is (`follow`), lit where it is put (`light`)
    CHECK(read("x 0 0 0 4 9 1 0 2 2 4 follow 3.75 light tex 2", lay) && near(lay.follow, 3.75) && lay.light);
    CHECK(read("x 0 0 0 4 9 1 0 2", lay) && std::isnan(lay.follow) && !lay.light);
    CHECK(!read("x 0 0 0 4 9 1 0 2 follow tex 2", lay)); // no height after `follow`
    // a floor of slabs laid along z too (`across`), not with an arch
    CHECK(read("x -9 0 -9 9 1 9 -9 -3 -3 3 -3 3 3 9 across -9 -3 -3 3 3 9 light tex 16", lay) &&
          lay.across.size() == 3 && lay.ranges.size() == 4 && lay.light && lay.takes(16));
    CHECK(!read("x 0 0 0 4 9 1 0 2 across 2 0", lay));              // ends before it starts
    CHECK(!read("x 0 0 0 4 9 1 0 2 across 0 2 arch 0 0 2 1", lay)); // with an arch
}

// A picture that tiles kept in its place (`stretch_still`) on a part drawn out
static void a_picture_kept_in_its_place(void)
{
    using namespace khdays::kh2_map;
    const auto read = [](const char *line, MapStill &still) {
        std::istringstream words(line);
        still = {};
        return read_still(words, still);
    };
    MapStill still;
    CHECK(read("0 0 0 4 1 4 tex 5 14:t 23:s", still) && still.textures.size() == 3);
    CHECK(still.textures[0] == std::make_pair(5, 3) && still.textures[1] == std::make_pair(14, 2) &&
          still.textures[2] == std::make_pair(23, 1));
    CHECK(!read("0 0 0 4 1 4", still));            // no texture
    CHECK(!read("0 0 0 4 1 4 tex 5:none", still)); // `none` is `stretch_tile`'s
    CHECK(read("0 0 0 4 1 4 like 1.25 0 2 tex 1", still) && still.like && still.at[0] == 1.25F && still.at[2] == 2.0F &&
          still.textures.size() == 1);
    CHECK(!read("0 0 0 4 1 4 like 1.25 0 tex 1", still)); // a place has three numbers
    std::pair<int, int> item;
    CHECK(read_ways("24:none", true, item) && item == std::make_pair(24, 0));
    CHECK(!read_ways("24:u", true, item) && !read_ways("t", true, item));
    // a floor's picture 4 units wide: a corner moved from x 4 to 6 takes the picture's place there, height aside
    PicturePlace place;
    CHECK(picture_place({{{0, 0, 0, 0, 0}, {4, 0, 0, 1, 0}, {0, 0, 4, 0, 1}}}, 3, place));
    CHECK(std::fabs(place.value(0, {6, 2, 1}) - 1.5F) < 1e-6F && std::fabs(place.value(1, {6, 2, 1}) - 0.25F) < 1e-6F);
    CHECK(!picture_place({{{0, 0, 0, 0, 0}, {1, 0, 0, 1, 0}, {2, 0, 0, 2, 0}}}, 3, place)); // no area
}

// A part sized below 0 on one axis is inside out, on two not; 0 is refused
static void a_part_mirrored(void)
{
    using khdays::kh2_map::MapPiece;
    const auto read = [](const char *line, MapPiece &piece) {
        std::istringstream words(line);
        piece = {};
        return khdays::kh2_map::read_piece(words, piece);
    };
    MapPiece piece;
    CHECK(read("0 0 0 4 1 4 10 0 0 10 -5 0 0 scale -1 1 1 cut tex 34", piece) && piece.mirrored());
    CHECK(read("0 0 0 4 1 4 0 0 0 0 0 0 0 scale -1 1 -1", piece) && !piece.mirrored());
    CHECK(!read("0 0 0 4 1 4 0 0 0 0 0 0 0 scale 0 1 1", piece));
    CHECK(!piece.cutscene && read("0 0 0 4 1 4 0 0 0 0 0.1 0 0 cutscene tex 2", piece) && piece.cutscene);
    // (`tilt`: degrees about x, kept as radians; a number is needed)
    CHECK(read("0 0 0 4 1 4 0 1 0 0 1 0 0 tilt -90 tex 2", piece) && std::fabs(piece.tilt + 1.5707963) < 1e-6);
    CHECK(!read("0 0 0 4 1 4 0 0 0 0 0 0 0 tilt", piece));
}

// One tree of several (`apart`): the pieces nearer its own place than the others'
static void a_tree_of_several(void)
{
    khdays::kh2_map::MapPiece piece;
    std::istringstream line("0 0 0 9 9 9 2 0 2 20 0 2 0 scale 1 1 1 apart 6 2 -2 2.5 tex 28 30");
    CHECK(khdays::kh2_map::read_piece(line, piece) && piece.apart.size() == 2 && piece.takes(30) && !piece.takes(33));
    // A card 2 high leaning on the stem to its west or east (`way`), its middle at x
    const auto card = [](double x, double way) {
        khdays::kh2_map::PieceShape shape;
        shape.add({{{x - way, 2, 1}, {x - way, 2, 3}, {x + way, 0, 2}}});
        return shape;
    };
    CHECK(piece.own(card(3.5, 1)) && !piece.own(card(4.5, -1)));
    CHECK(piece.own(card(4.5, 1)) && !piece.own(card(3.5, -1))); // past the other's, or short of it: by its slope
    khdays::kh2_map::PieceShape flat;                            // faces nowhere: the nearest
    flat.add({{{3, 1, 1}, {4, 1, 1}, {3.5, 1, 3}}});
    CHECK(piece.own(flat));
    std::istringstream none("0 0 0 9 9 9 2 0 2 20 0 2 0 apart tex 28");
    khdays::kh2_map::MapPiece nobody;
    CHECK(!khdays::kh2_map::read_piece(none, nobody));
}

// `stretch_corners`: the corners named put where they go, heights too, every other left, whole faces uncut
static void corners_put_where_named(void)
{
    using khdays::assets::days::MapWarp;
    MapWarp w;
    CHECK(khdays::assets::days::parse_map_corners("y -0.1 0.1 1 2 1.5 -0.3 2.5 4 4 4 -0.3 4", &w));
    CHECK(w.corners.size() == 2 && w.by_places() && w.rise && !w.cut);
    const auto at = [&](double x, double y, double z, double tx, double ty, double tz) {
        const auto p = w.apply({x, y, z});
        return std::fabs(p[0] - tx) < 1e-9 && std::fabs(p[1] - ty) < 1e-9 && std::fabs(p[2] - tz) < 1e-9;
    };
    CHECK(at(1.01, 0.05, 2.0, 1.5, -0.25, 2.5)); // named (near enough), as far down as said
    CHECK(at(1.0, 0.5, 2.0, 1.0, 0.5, 2.0));     // over the heights
    CHECK(at(1.1, 0.0, 2.0, 1.1, 0.0, 2.0));     // another corner
    const MapWarp::Face face{{{1, 0, 2}, {4, 0, 4}, {1, 0, 4}}};
    CHECK(w.pieces(face, true).size() == 1);
    MapWarp two; // two named within reach of one another: each its own, the nearest
    CHECK(khdays::assets::days::parse_map_corners("1 2 1.5 0 2.5 1.012 2 1.6 0 2.5", &two));
    CHECK(std::fabs(two.apply({1.0, 0, 2})[0] - 1.5) < 1e-9 && std::fabs(two.apply({1.012, 0, 2})[0] - 1.6) < 1e-9);
    CHECK(!khdays::assets::days::parse_map_corners("1 2 1.5 -0.3", &w)); // a number missing
    CHECK(!khdays::assets::days::parse_map_corners("", &w));
}

// `stretch_ground`: every place raised by the grid's even height there, nothing past its sides
static void ground_put_by_a_grid(void)
{
    using khdays::assets::days::parse_map_ground;
    khdays::assets::days::MapWarp w;
    CHECK(parse_map_ground("10 20 2 3 0 1 0 0 -1 0.5", &w));
    CHECK(w.by_places() && w.rise && !w.cut && w.ups.size() == 6);
    const auto up = [&](double x, double z) { return w.apply({x, 5.0, z})[1] - 5.0; };
    CHECK(std::fabs(up(12, 20) - 1.0) < 1e-9 && std::fabs(up(12, 22) + 1.0) < 1e-9); // its places
    CHECK(std::fabs(up(11, 20) - 0.5) < 1e-9 && std::fabs(up(12, 21)) < 1e-9);       // between them
    CHECK(std::fabs(up(14, 22) - 0.5) < 1e-9 && up(14.1, 22) == 0.0 && up(9.9, 20) == 0.0 && up(12, 22.1) == 0.0);
    CHECK(w.apply({13, 1, 21})[0] == 13.0 && w.apply({13, 1, 21})[2] == 21.0); // straight up
    CHECK(parse_map_ground("y -1 2 10 20 2 3 0 1 0 0 -1 0.5", &w) && w.ups.size() == 6);
    CHECK(w.apply({12, 2, 20})[1] == 3.0 && w.apply({12, 2.1, 20})[1] == 2.1); // nothing over its heights
    CHECK(!parse_map_ground("y 2 -1 10 20 2 3 0 1 0 0 -1 0.5", &w));
    CHECK(!parse_map_ground("10 20 2 3 0 1 0 0 -1", &w));     // a row cut short
    CHECK(!parse_map_ground("10 20 2 3 0 1 0", &w));          // one row
    CHECK(!parse_map_ground("10 20 0 3 0 1 0 0 -1 0.5", &w)); // no step
}

// `stretch_mesh`: places taken with their triangle, what crosses an edge cut there, an upright wall on an edge too
static void mesh_lays_the_plan_again(void)
{
    using namespace khdays::assets::days;
    PlanMesh m; // a square two wide, its right half drawn out to twice and raised by 1 at its far side
    CHECK(parse_mesh_points("0 0 0 0 0 1 0 1 0 0 2 0 3 1 0", &m) &&
          parse_mesh_points("0 2 0 0 2 1 2 1 0 2 2 2 3 1 2", &m));
    CHECK(parse_mesh_faces("0 1 4 0 4 3 1 2 5 1 5 4", &m));
    CHECK(!parse_mesh_faces("0 1 6", &m) && !parse_mesh_faces("0 1 2", &m) && !parse_mesh_faces("0 1", &m));
    CHECK(!parse_mesh_points("0 0 0 0", &m) && m.points.size() == 6 && m.faces.size() == 4);
    const auto at = [&](double x, double y, double z, double tx, double ty, double tz) {
        const auto p = m.put({x, y, z});
        return std::fabs(p[0] - tx) < 1e-9 && std::fabs(p[1] - ty) < 1e-9 && std::fabs(p[2] - tz) < 1e-9;
    };
    CHECK(at(0.5, 5, 1, 0.5, 5, 1) && at(1.5, 0, 0.5, 2, 0.5, 0.5) &&
          at(2.5, 0, 1, 4, 1.5, 1));                                       // (past it: its nearest)
    CHECK(m.cut({{{0.2, 0, 0.1}, {0.8, 0, 0.1}, {0.8, 0, 0.5}}}).empty()); // in one face
    const auto area = [&](const std::array<PlanMesh::Point, 3> &t, const std::vector<PlanMesh::Shares> &pieces) {
        double sum = 0.0;
        for (const auto &s : pieces) {
            std::array<PlanMesh::Point, 3> c;
            for (std::size_t k = 0; k < 3; ++k)
                c[k] = PlanMesh::corner(t, s[k]);
            const double u[3]{c[1][0] - c[0][0], c[1][1] - c[0][1], c[1][2] - c[0][2]};
            const double v[3]{c[2][0] - c[0][0], c[2][1] - c[0][1], c[2][2] - c[0][2]};
            sum += std::hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]) / 2.0;
        }
        return sum;
    };
    const std::array<PlanMesh::Point, 3> floor{{{0, 0, 0}, {2, 0, 0}, {0, 0, 2}}};
    CHECK(std::fabs(area(floor, m.cut(floor)) - 2.0) < 1e-3);
    const std::array<PlanMesh::Point, 3> across{{{0, 0, 1}, {2, 0, 1}, {0, 3, 1}}}; // upright, over every face
    CHECK(std::fabs(area(across, m.cut(across)) - 3.0) < 1e-3);
    const std::array<PlanMesh::Point, 3> on_edge{{{1, 0, 0}, {1, 0, 2}, {1, 3, 0}}}; // upright on two faces' side: once
    CHECK(m.cut(on_edge).empty());
    CHECK(parse_mesh_levels("0 2 -1 0 1 0.5 3 1 0 0", &m) && at(0, -2, 0, 0, -2, 0) && at(0, 0, 0, 0, 0.25, 0));
    CHECK(at(0, 4, 0, 0, 4.5, 0) && at(0.5, 4, 0, 0.5, 4.25, 0)); // (the next point's own above)
    CHECK(!parse_mesh_levels("0 2 1 0 1 0", &m) && !parse_mesh_levels("9 1 0 0", &m) &&
          !parse_mesh_levels("0 2 1", &m));
    CHECK(parse_mesh_leans("0 2 0 0 0 2 1 -0.5", &m) && at(0, 0, 0, 0, 0.25, 0) && at(0, 1, 0, 0.5, 1.5, -0.25) &&
          at(0, 4, 0, 1, 4.5, -0.5) && at(0.5, 4, 0, 1, 4.25, -0.25)); // (leans by height; the next point's upright)
    CHECK(!parse_mesh_leans("0 2 0 0 0 0 1 1", &m) && !parse_mesh_leans("0 1 0 0", &m));
}

// `stretch_mesh_tile`: a wall drawn out takes more of its bricks, their size and courses kept, two pictures still
// meeting at a whole one; a wall only turned keeps its own
static void pictures_laid_at_their_size(void)
{
    using khdays::kh2_map::RelayTriangle;
    const auto wall = [](double x0, double x1, double to0, double to1, double u0, double u1, int picture) {
        RelayTriangle a, b;
        a.picture = b.picture = picture;
        const std::array<double, 3> w[4]{{x0, 0, 0}, {x1, 0, 0}, {x1, 1, 0}, {x0, 1, 0}};
        const std::array<double, 3> n[4]{{to0, 0, 0}, {to1, 0, 0}, {to1, 1, 0}, {to0, 1, 0}};
        const std::array<double, 2> uv[4]{{u0, 0}, {u1, 0}, {u1, 1}, {u0, 1}};
        a.was = {w[0], w[1], w[2]}, a.now = {n[0], n[1], n[2]}, a.uv = {uv[0], uv[1], uv[2]};
        b.was = {w[0], w[2], w[3]}, b.now = {n[0], n[2], n[3]}, b.uv = {uv[0], uv[2], uv[3]};
        return std::array<RelayTriangle, 2>{a, b};
    };
    std::vector<RelayTriangle> t;
    for (const auto &w : {wall(0, 1, 0, 2.9, 0, 1, 2), wall(1, 2, 2.9, 5.2, 0.004, 0.996, 4)}) // (KH1's places short)
        t.insert(t.end(), w.begin(), w.end());
    khdays::kh2_map::relay_pictures(t);
    CHECK(std::fabs(t[0].uv[1][0] - t[0].uv[0][0] - 2.9) < 1e-2); // as many bricks as it is long
    const double met = t[0].uv[1][0] - std::round(t[0].uv[1][0]), start = t[2].uv[0][0] - std::round(t[2].uv[0][0]);
    CHECK(std::fabs(met) < 1e-2 && std::fabs(start) < 1e-2);
    CHECK(std::fabs(t[2].uv[1][0] - t[2].uv[0][0] - 2.3) < 0.05);
    for (const RelayTriangle &r : t)
        for (std::size_t c = 0; c < 3; ++c)
            CHECK(std::fabs(r.uv[c][1] - r.was[c][1]) < 2e-2); // its courses where they were
    auto turned = wall(0, 1, 0, 1, 0, 1, 2);
    std::vector<RelayTriangle> one(turned.begin(), turned.end());
    for (RelayTriangle &r : one)
        for (auto &p : r.now)
            p = {0, p[1], -p[0]};
    khdays::kh2_map::relay_pictures(one);
    CHECK(std::fabs(one[0].uv[1][0] - 1.0) < 1e-3 && std::fabs(one[0].uv[2][1] - 1.0) < 1e-3);
}

// `stretch_mesh_tile size`: a floor of a map drawn larger takes fewer of its stones, as much larger; `turn`: its rows
// free to turn with the floor, at their own size whichever way they lie
static void a_floors_stones_at_the_maps_size(void)
{
    using khdays::kh2_map::RelayTriangle;
    const auto floor = [](double times, double size, bool turns, bool sheared) {
        std::vector<RelayTriangle> t(2);
        const std::array<double, 3> w[4]{{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}};
        const std::size_t corner[2][3]{{0, 1, 2}, {0, 2, 3}};
        for (std::size_t i = 0; i < 2; ++i)
            for (std::size_t c = 0; c < 3; ++c) {
                const auto &p = w[corner[i][c]];
                t[i].was[c] = p, t[i].uv[c] = {p[0], p[2]};
                t[i].now[c] = {times * (p[0] + (sheared ? p[2] : 0.0)), 0, times * p[2]};
                t[i].size = size, t[i].turns = turns;
            }
        khdays::kh2_map::relay_pictures(t);
        return t;
    };
    const auto along = [](const std::vector<RelayTriangle> &t) { return std::fabs(t[0].uv[1][0] - t[0].uv[0][0]); };
    CHECK(std::fabs(along(floor(4, 1, false, false)) - 4.0) < 1e-2);
    CHECK(std::fabs(along(floor(4, 2, false, false)) - 2.0) < 1e-2);
    for (const RelayTriangle &r : floor(3, 1, true, true)) { // as many stones as it has room for, sheared or not
        const double u[2]{r.uv[1][0] - r.uv[0][0], r.uv[1][1] - r.uv[0][1]};
        const double v[2]{r.uv[2][0] - r.uv[0][0], r.uv[2][1] - r.uv[0][1]};
        CHECK(std::fabs(std::fabs(u[0] * v[1] - u[1] * v[0]) - 9.0) < 0.2);
    }
}

// `move_pieces`, `move_faces`, `drop_faces`: pieces told by a corner, the first line naming it, a dropped face dropped
// whatever else names it; and an actor told from the others of its name
static void pieces_told_by_a_corner(void)
{
    using namespace khdays::kh2_map;
    NamedPieces moved, again, dropped;
    std::istringstream one("1 0 2 11 5 12 90 scale 2 2 2 at 1 0 2 3 0 4"), two("0 0 0 1 0 0 0 at 3 0 4");
    CHECK(read_named_pieces(one, moved) && read_named_pieces(two, again) && moved.at.size() == 2);
    const auto to = moved.piece.apply({1, 0, 2}), off = moved.piece.apply({2, 1, 2});
    CHECK(std::fabs(to[0] - 11) < 1e-4 && std::fabs(to[1] - 5) < 1e-4 && std::fabs(to[2] - 12) < 1e-4);
    CHECK(std::fabs(off[0] - 11) < 1e-4 && std::fabs(off[1] - 7) < 1e-4 &&
          std::fabs(std::fabs(off[2] - 12) - 2) < 1e-4);
    for (const char *wrong : {"1 0 2 11 5 12 90", "1 0 2 11 5 12 90 at", "1 0 2 11 5 12 90 at 1 0",
                              "1 0 2 11 5 at 1 0 2", "1 0 2 11 5 12 90 at 1 0 2 x"}) {
        std::istringstream words(wrong);
        NamedPieces n;
        CHECK(!read_named_pieces(words, n));
    }
    const NamedCorners corners({moved, again});
    CHECK(corners.line({1.005F, 0, 2}) == 0 && corners.line({3, 0, 4}) == 0 && corners.line({1.02F, 0, 2}) == -1);
    dropped.piece.gone = true, dropped.at = {{3, 0, 4}};
    const auto sorted = dropped_first({moved, again, dropped});
    const NamedCorners faces(sorted);
    CHECK(sorted.size() == 3 && sorted[0].piece.gone && faces.line({3, 0, 4}) == 0 && faces.line({1, 0, 2}) == 1);

    struct Actor final {
        std::string name;
        int id;
    };
    const std::vector<Actor> actors{{"item1", 1}, {"item2", 2}, {"item1", 3}};
    CHECK(named_actor(actors, "item1")->id == 1 && named_actor(actors, "item1:2")->id == 3);
    CHECK(named_actor(actors, "item1:3") == actors.end() && named_actor(actors, "item3") == actors.end());
}

// `move_pieces ... seat <reach>`: a piece's open foot carried down into the ground under it, its top and sides left
static void a_foot_seated_on_the_ground(void)
{
    using namespace khdays::kh2_map;
    NamedPieces named, bad;
    std::istringstream one("1 0 2 11 5 12 0 seat 1.5 at 1 0 2"), wrong("1 0 2 11 5 12 0 seat 0 at 1 0 2");
    CHECK(read_named_pieces(one, named) && named.seat == 1.5F && !read_named_pieces(wrong, bad));

    const std::vector<FootSeat::Face> wall{{{{0, 1, 0}, {4, 1, 0}, {4, 3, 0}}}, {{{0, 1, 0}, {4, 3, 0}, {0, 3, 0}}}};
    const auto slope = [](double x, double, double y, double reach) {
        const double g = 1.0 - x / 4.0; // (level with the foot at one end, 1 below it at the other)
        return std::fabs(g - y) <= reach ? g : NAN;
    };
    const auto seated = FootSeat::lowered(wall, 1.5, slope);
    CHECK(seated.size() == 2);
    CHECK(std::fabs(seated.at(FootSeat::key({0, 1, 0})) - 0.95) < 1e-9);
    CHECK(std::fabs(seated.at(FootSeat::key({4, 1, 0})) + 0.05) < 1e-9);
    const auto hump = [](double x, double, double, double) { return x > 1.9 && x < 2.1 ? 0.5 : 1.0; };
    CHECK(FootSeat::lowered(wall, 1.5, hump).at(FootSeat::key({4, 1, 0})) < 0.46); // (a hollow midway)
    const auto none = [](double, double, double, double) { return static_cast<double>(NAN); };
    const auto over = [](double, double, double, double) { return 2.0; };
    CHECK(FootSeat::lowered(wall, 1.5, none).empty() && FootSeat::lowered(wall, 1.5, over).empty());
}

// `hang_piece`: a piece where a shape of the game's hangs, turned upright and sized about its middle
static void a_hung_piece(void)
{
    using namespace khdays::kh2_map;
    HungPiece h;
    // (KH2's heart moon: its card's right and up as eh18 has them, tilted down at its room)
    std::istringstream line("0 heart 1157.4 1828.4 -2802.3 25 26 -104.6 12 -18.36 0.0124 tex 0 1 2");
    CHECK(read_hung_piece(line, h) && h.piece == 0 && h.shape == "heart" && h.takes(2) && !h.takes(3));
    const auto m = h.move();
    const auto put = [&](float x, float y, float z) {
        return std::array<float, 3>{m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13],
                                    m[2] * x + m[6] * y + m[10] * z + m[14]};
    };
    const auto near_to = [](const std::array<float, 3> &a, float x, float y, float z) {
        return std::fabs(a[0] - x) < 0.01F && std::fabs(a[1] - y) < 0.01F && std::fabs(a[2] - z) < 0.01F;
    };
    CHECK(near_to(put(1157.4F, 1828.4F, -2802.3F), 25.0F, 26.0F, -104.6F));
    CHECK(near_to(put(1157.4F + 978.15F, 1828.4F, -2802.3F + 207.91F), 25.0F + 12.4F, 26.0F, -104.6F));
    CHECK(near_to(put(1157.4F - 65.5F, 1828.4F + 949.08F, -2802.3F + 308.16F), 25.0F, 26.0F + 12.4F, -104.6F));
    for (const char *wrong :
         {"0 heart 1 2 3 4 5 6 0 0 1", "0 heart 1 2 3 4 5 6 0 0 0 tex 1", "-1 h 1 2 3 4 5 6 0 0 1 tex 1",
          "0 heart 1 2 3 4 5 6 0 0 1 tex", "0 heart 1 2 3 4 5 6 0 0 1 tex x"}) {
        std::istringstream words(wrong);
        HungPiece n;
        CHECK(!read_hung_piece(words, n));
    }
}

// `hide_pieces`: pieces so named not drawn, or those pictures of theirs alone; `add_point_faces`: triangles of the
// points named before it
static void a_ground_drawn_anew(void)
{
    using namespace khdays::kh2_map;
    NamedPieces all, some;
    std::istringstream one("at 1 0 2 3 0 4"), two("tex 5 12 at 1 0 2");
    CHECK(read_hidden_pieces(one, all) && all.piece.gone && all.piece.textures.empty() && all.at.size() == 2);
    CHECK(read_hidden_pieces(two, some) && some.piece.textures == std::vector<int>({5, 12}) && some.at.size() == 1);
    for (const char *wrong : {"1 0 2", "at", "at 1 0", "tex x at 1 0 2", "tex -1 at 1 0 2", "tex 5"}) {
        std::istringstream words(wrong);
        NamedPieces n;
        CHECK(!read_hidden_pieces(words, n));
    }
    PointFaces plain, paved;
    std::istringstream three("7 0 1 2 2 1 3"), four("7 paved 3 1 0");
    CHECK(read_point_faces(three, 4, plain) && plain.texture == 7 && !plain.paved && plain.points.size() == 6);
    CHECK(read_point_faces(four, 4, paved) && paved.paved && paved.points == std::vector<std::size_t>({3, 1, 0}));
    PointFaces state;
    std::istringstream five("2 while nm03_hole.2 0 1 2");
    CHECK(read_point_faces(five, 4, state) && state.during == "nm03_hole.2" && state.points.size() == 3);
    CHECK(plain.during.empty() && !state.paved);
    for (const char *wrong : {"7", "7 0 1", "7 0 1 4", "7 0 1 -1", "-1 0 1 2", "7 pave 0 1 2", "7 0 1 2 x", "7 while",
                              "7 while a", "7 while a while b 0 1 2"}) {
        std::istringstream words(wrong);
        PointFaces f;
        CHECK(!read_point_faces(words, 4, f));
    }
}

// A KH1 room's step effects: a motion's action as the bits it asks for, the element with them all, the water's ground
// by its depth, and the rings of one standing still
static void a_kh1_step_finds_its_effect(void)
{
    using namespace khdays::kh1_steps;
    CHECK(event_bits(1) == 0x80000002U && event_bits(10) == 0x40000004U && event_bits(18) == 0x20000004U);
    CHECK(water_ground(1.4F) == kShallow && water_ground(44.0F) == kWading && water_ground(50.0F) == kDeep);
    CHECK(is_water(0x290150U) && ground_kind(0x290150U) == 10 && !is_water(0x10U) && !is_water(0x56U));
    // nm00_02.dpx's masks: a walk's rings, a run's splash, its wake, the plunge of Sora and of others
    std::vector<khdays::assets::kh2::EffectElement> e(5);
    const std::uint32_t masks[5][3] = {{0x1800, 0x80000002, 0x3ff},
                                       {0x800, 0xc0000005, 0x3ff},
                                       {0x800, 0x20000004, 0x3ff},
                                       {0x800, kSplash, 0x3fbfe},
                                       {0x800, kSplash, 1}};
    for (std::size_t i = 0; i < 5; ++i)
        e[i].grounds = masks[i][0], e[i].events = masks[i][1], e[i].characters = masks[i][2];
    CHECK(find(e, kWading, event_bits(1)) == 0 && find(e, kWading, event_bits(2)) == 1);
    CHECK(find(e, kWading, event_bits(8)) == 1 && find(e, kWading, event_bits(18)) == 2);
    CHECK(find(e, kWading, kSplash) == 4); // (the fourth is not Sora's)
    CHECK(find(e, kWading, event_bits(11)) == 5 && find(e, 1, event_bits(1)) == 5);
    CHECK(events_of(0).size() == 1 && events_of(2).size() == 5 && events_of(3).size() == 3 && events_of(8).empty());
    CHECK(idle_foot(0, 2) == 0 && idle_foot(2, 4) == -1 && idle_foot(8, 10) == 1 && idle_foot(120, 122) == 0);
}

// `bank_drawn`: a hill's drawn faces taken once each, turned to their front, laid by the mesh and cut off at the plan;
// what hangs out over the plan's edge kept whole
static void a_drawn_hill_walked_on(void)
{
    using khdays::kh2_map::DrawnGround;
    DrawnGround g;
    std::istringstream bad("1 ef 0 0 1 0"), words("1 ef whole 4 0 0 9 9 0 0 2 0 2 2 0 2");
    CHECK(!khdays::kh2_map::parse_drawn_ground(bad, g)); // a plan of two points is refused
    g = {};
    CHECK(khdays::kh2_map::parse_drawn_ground(words, g) && g.picture == 1 && g.groups == 0xEF && g.wholes &&
          g.high == 4.0 && g.in.size() == 4); // a drawn bank read
    khdays::assets::days::PlanMesh mesh;      // (everything 1 up)
    CHECK(khdays::assets::days::parse_mesh_points("-9 -9 -9 1 -9 9 -9 9 1 -9 9 9 9 1 9 -9 9 -9 1 9", &mesh) &&
          khdays::assets::days::parse_mesh_faces("0 1 2 0 2 3", &mesh)); // the mesh read
    // a square 4 wide twice over, its halves turned each its own way; a face in the air past the plan
    const std::vector<DrawnGround::Face> faces{{{{0, 0, 0}, {4, 0, 0}, {4, 0, 4}}},
                                               {{{0, 0, 0}, {4, 0, 4}, {0, 0, 4}}},
                                               {{{0, 0, 0}, {4, 0, 4}, {4, 0, 0}}},
                                               {{{5, 5, 5}, {6, 5, 5}, {6, 5, 6}}}};
    const auto made = khdays::kh2_map::drawn_ground(faces, mesh, {}, g);
    double low = 0.0, high = 0.0;
    bool up = true, laid = true;
    for (const DrawnGround::Face &f : made) {
        const double area = khdays::kh2_map::upward(f) / 2.0;
        up = up && area > 0.0;
        (f[0][1] > 4.0 ? high : low) += area;
        for (const DrawnGround::Point &p : f)
            laid = laid && (std::fabs(p[1] - 1.0) < 1e-9 || std::fabs(p[1] - 6.0) < 1e-9);
    }
    CHECK(up);                           // each looks up
    CHECK(laid);                         // each laid 1 up
    CHECK(std::fabs(low - 4.0) < 1e-6);  // the ground cut off at the plan, taken once
    CHECK(std::fabs(high - 0.5) < 1e-6); // what hangs out taken whole
    DrawnGround moved;
    std::istringstream by("1 ef whole 4 0 0 9 9 by 1 2 3 0 0 2 0 2 2 0 2");
    CHECK(khdays::kh2_map::parse_drawn_ground(by, moved) && moved.in.size() == 4); // `by` read before the plan
    const auto there = khdays::kh2_map::drawn_ground(faces, mesh, {}, moved);
    bool follows = there.size() == made.size();
    for (std::size_t i = 0; follows && i < made.size(); ++i)
        for (std::size_t c = 0; c < 3; ++c)
            for (std::size_t a = 0; a < 3; ++a)
                follows = follows && std::fabs(there[i][c][a] - made[i][c][a] - moved.by[a]) < 1e-9;
    CHECK(follows); // the same faces, each moved so
}

// `include`: another file's lines in its place, its own files too; one missing or within itself told and left out
static void settings_include_others(void)
{
    const std::map<std::string, std::string> files{{"graphics/a.txt", "one\n  include b.txt\nthree\n"},
                                                   {"graphics/b.txt", "two\n"},
                                                   {"graphics/round.txt", "x\ninclude round.txt\n"}};
    std::vector<std::string> missing;
    const auto read = [&](const std::string &f) { return files.contains(f) ? files.at(f) : std::string(); };
    const auto miss = [&](const std::string &f) { missing.push_back(f); };
    using khdays::kh2_map::with_includes;
    CHECK(with_includes("zero\ninclude a.txt\n# include b.txt\n", read, miss) ==
          "zero\none\ntwo\nthree\n# include b.txt\n");
    CHECK(missing.empty() && with_includes("include c.txt\nlast", read, miss) == "last\n");
    CHECK(missing == std::vector<std::string>{"c.txt"});
    CHECK(with_includes("include round.txt\n", read, miss) == "x\nx\nx\nx\n" && missing.size() == 2);
}

// `lay_ground ... flat`: a rim's side is no ground, but cut where the ground it meets is
static void a_rims_side_is_no_ground(void)
{
    namespace days = khdays::assets::days;
    days::GroundLay g;
    CHECK(days::parse_ground_lay("1 0 flat tex 8 walk 0 0 4 0 4 4 0 4", &g) && g.flat && g.textures.size() == 1);
    CHECK(days::parse_ground_face("0 0 0 4 0 0 4 0 4", &g) && days::parse_ground_face("0 0 0 4 0 4 0 0 4", &g));
    CHECK(g.takes({{{0, 0, 0}, {1, 0.5, 0}, {0, 0, 1}}}) && !g.takes({{{0, 0, 0}, {1, 3, 0}, {0, 0, 1}}}));
    CHECK(g.takes({{{0, 0, 0}, {0, 0, 1}, {1, 0.5, 0}}})); // (whichever way it faces)
    const auto at = g.crossings({0, 0, 1}, {4, 0, 1});     // the faces' shared side, x = z
    CHECK(std::any_of(at.begin(), at.end(), [](double s) { return std::fabs(s - 0.25) < 1e-3; }));
    g.flat = false;
    CHECK(g.takes({{{0, 0, 0}, {1, 3, 0}, {0, 0, 1}}}));
}

// The floor plan's area of a paving's pieces, each checked against `laid`: its corners' places and picture places
template <typename Laid>
static double paved(const khdays::kh2_map::Paving &p, const std::array<std::array<double, 2>, 3> &t, const Laid &laid)
{
    double area = 0.0;
    for (const auto &piece : khdays::kh2_map::pave(p, t)) {
        std::array<std::array<double, 2>, 3> c{}, uv{};
        for (std::size_t k = 0; k < 3; ++k) {
            for (std::size_t i = 0; i < 3; ++i)
                for (std::size_t a = 0; a < 2; ++a)
                    c[k][a] += piece.corners[k].share[i] * t[i][a];
            uv[k] = piece.corners[k].uv;
        }
        area += std::fabs((c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) - (c[1][1] - c[0][1]) * (c[2][0] - c[0][0])) / 2.0;
        laid(piece, c, uv);
    }
    return area;
}

static khdays::kh2_map::Paving paving(khdays::kh2_map::PavingKind kind, const char *words)
{
    khdays::kh2_map::Paving p;
    std::istringstream in(words);
    CHECK(khdays::kh2_map::read_paving(in, kind, p));
    return p;
}

// `pave_disc`, `pave_rings`, `pave_path`, `pave_edge`: a floor's triangle cut where the pictures join, all of it once,
// its stones at their size
static void floors_paved(void)
{
    using namespace khdays::kh2_map;
    using Two = std::array<std::array<double, 2>, 3>;
    const Two t{{{-3, -2}, {5, -1}, {0, 6}}}; // 30.5 of the plan
    const auto near = [](double a, double b, double by) { return std::fabs(a - b) < by; };

    const Paving disc = paving(PavingKind::disc, "0 0 0 2 43 22 19 15 in -9 -9 9 -9 9 9 -9 9");
    CHECK(near(paved(disc, t,
                     [&](const PavingPiece &piece, const Two &c, const Two &uv) {
                         const double x = (c[0][0] + c[1][0] + c[2][0]) / 3, z = (c[0][1] + c[1][1] + c[2][1]) / 3;
                         const int want = disc.textures[(std::fabs(x) > 2 ? 1U : 0U) + (std::fabs(z) > 2 ? 2U : 0U)];
                         CHECK(piece.texture == want);
                         for (std::size_t k = 0; k < 3 && std::fabs(x) < 2 && std::fabs(z) < 2;
                              ++k) // the middle at s 1 t 0
                             CHECK(near(uv[k][0], 1 - std::fabs(c[k][0]) / 2, 5e-3) &&
                                   near(uv[k][1], std::fabs(c[k][1]) / 2, 5e-3));
                     }),
               30.5, 1e-3));

    const Paving rings = paving(PavingKind::rings, "1 1 2 2 8 30 in -9 -9 9 -9 9 9 -9 9");
    CHECK(near(paved(rings, t,
                     [&](const PavingPiece &, const Two &c, const Two &uv) {
                         double lo = 1e9, hi = -1e9;
                         for (std::size_t k = 0; k < 3; ++k) {
                             CHECK(near(uv[k][0] * 2, std::hypot(c[k][0] - 1, c[k][1] - 1),
                                        0.02)); // rows run round the middle
                             lo = std::min(lo, uv[k][0]), hi = std::max(hi, uv[k][0]);
                         }
                         CHECK(std::floor(lo + 1e-4) >= std::ceil(hi - 1e-4) - 1); // in one ring
                     }),
               30.5, 1e-3));

    const Paving path = paving(PavingKind::path, "4 2 8 line -9 0 9 0 in -9 -9 9 -9 9 9 -9 9");
    CHECK(near(paved(path, t,
                     [&](const PavingPiece &, const Two &c, const Two &uv) {
                         for (std::size_t k = 0; k < 3; ++k)
                             CHECK(near(uv[k][0], (c[k][0] + 9) / 4, 1e-6) && near(uv[k][1], c[k][1] / 2, 1e-6));
                     }),
               30.5, 1e-3));

    const Paving edge = paving(PavingKind::edge, "3 .5 1 2 30 line -9 0 9 0 in -9 -9 9 -9 9 9 -9 9");
    double strip = 0.0;
    CHECK(near(paved(edge, t,
                     [&](const PavingPiece &piece, const Two &c, const Two &uv) {
                         for (std::size_t k = 0; k < 3 && piece.laid; ++k) {
                             CHECK(c[k][1] > -1e-3 && c[k][1] < 2 + 1e-3); // its strip two wide
                             CHECK(near(uv[k][0], .5 + c[k][1] / 4, 1e-6) && near(uv[k][1], (c[k][0] + 9) / 3, 1e-6));
                         }
                         strip += piece.laid ? std::fabs((c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) -
                                                         (c[1][1] - c[0][1]) * (c[2][0] - c[0][0])) /
                                                   2.0
                                             : 0.0;
                     }),
               30.5, 1e-3));
    CHECK(strip > 8.0 && strip < 16.0);
    CHECK(pave(edge, {{{0, 3}, {1, 3}, {0, 4}}}).empty()); // clear of it: as it was
    CHECK(paving_holds(edge, 0, 0) && !paving_holds(edge, 10, 0));
    for (const auto &[kind, words] : {std::pair{PavingKind::disc, "0 0 0 2 43 22 19 in 0 0 1 0 1 1"},
                                      {PavingKind::rings, "0 0 2 2 in 0 0 1 0 1 1"},
                                      {PavingKind::rings, "0 0 2 2 8 in 0 0 1 0 1"},
                                      {PavingKind::path, "4 2 8 line 0 0 in 0 0 1 0 1 1"},
                                      {PavingKind::edge, "3 0 1 0 8 line 0 0 1 0 in 0 0 1 0 1 1"}}) {
        Paving p;
        std::istringstream in(words);
        CHECK(!read_paving(in, kind, p));
    }
}

// A camera's face through three corners, turned as they wind
static khdays::kh2_collision::BodyFace camera_wall(const std::array<std::array<double, 3>, 3> &at, std::uint16_t key)
{
    khdays::kh2_collision::BodyFace f;
    f.list = 1, f.key = key, f.count = 3;
    double e[2][3];
    for (int k = 0; k < 3; ++k) {
        const double a = at[0][k], b = at[1][k], c = at[2][k];
        f.v[0][k] = a, f.v[1][k] = b, f.v[2][k] = c;
        f.lo[k] = std::min({a, b, c}), f.hi[k] = std::max({a, b, c});
        e[0][k] = b - a, e[1][k] = c - a;
    }
    const double n[3]{e[0][1] * e[1][2] - e[0][2] * e[1][1], e[0][2] * e[1][0] - e[0][0] * e[1][2],
                      e[0][0] * e[1][1] - e[0][1] * e[1][0]};
    const double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int k = 0; k < 3; ++k)
        f.n[k] = n[k] / l;
    f.d = f.n[0] * at[0][0] + f.n[1] * at[0][1] + f.n[2] * at[0][2];
    return f;
}

// The KH2 camera's line and KH1's sphere: a leaning wall met where it stands (Days's cast met it where its plane
// crosses height 0), never from behind, where a player past it was: the camera closed in on them
static void camera_meets_walls_where_they_stand(void)
{
    using namespace khdays::kh2_collision;
    BodyRoom room; // faces -x, leaning out by 0.5 a unit up: x 4 at height 0, 5 at height 2
    room.faces.push_back(camera_wall({{{4, 0, -20}, {4, 0, 20}, {14, 20, 0}}}, 1));
    CHECK(room.faces[0].n[0] < 0.0);
    const double from[3]{0, 2, 0}, out[3]{10, 0, 0};
    const auto hit = camera_line(room, from, out);
    CHECK(hit && std::fabs(hit->fraction - 0.5) < 1e-9 && hit->face == &room.faces[0]);
    const double behind[3]{9, 2, 0}, back[3]{-8, 0, 0}, away[3]{4, 0, 0}, short_of[3]{4.9, 0, 0};
    CHECK(!camera_line(room, behind, back)); // the player past the wall: its back holds nothing off
    CHECK(!camera_line(room, behind, away) && !camera_line(room, from, short_of));
    const double over[3]{0, 25, 0};
    CHECK(!camera_line(room, over, out)); // over its top
    room.faces.push_back(camera_wall({{{3, 0, -20}, {3, 0, 20}, {3, 20, 0}}}, 3));
    room.faces.push_back(camera_wall({{{2, 0, -20}, {2, 0, 20}, {2, 20, 0}}}, 0));
    CHECK(std::fabs(camera_line(room, from, out)->fraction - 0.5) < 1e-9); // a gate's unasked for, another's
    const auto up = [](const BodyFace &) { return false; };
    const auto off = [](const BodyFace &) { return true; };
    CHECK(std::fabs(camera_line(room, from, out, up)->fraction - 0.3) < 1e-9); // the gate's while it is up
    CHECK(std::fabs(camera_line(room, from, out, off)->fraction - 0.5) < 1e-9);
    // a floor of the game's stood nearly on edge (nm room 7's by the bridge): nothing past its ends
    BodyRoom sliver;
    sliver.faces.push_back(
        camera_wall({{{-7.6553, -1.6904, -1.373}, {-7.6543, -0.7402, -1.373}, {-7.4639, -0.8203, -2.6123}}}, 3));
    const double head[3]{-6.893, 1.141, -6.886}, eye[3]{2.796, 3.5, 4.145}, at_it[3]{-8.6, -1, -1.9}, east[3]{2, 0, 0};
    CHECK(!camera_line(sliver, head, eye, up));
    CHECK(camera_line(sliver, at_it, east, up).has_value());
    room.faces.resize(1);
    double near[3]{4.9, 2, 0}, past[3]{5.1, 2, 0};
    CHECK(!camera_keep(room, near)); // a KH2 map's has no sphere
    room.camera_reach = kCameraReach;
    CHECK(camera_keep(room, near) && !camera_keep(room, past));
    const BodyFace &f = room.faces[0];
    CHECK(std::fabs(near[0] * f.n[0] + near[1] * f.n[1] + near[2] * f.n[2] - f.d - kCameraReach) < 1e-9);
    // a wall of the game's own (al room 4's col_wall00, across its alcoves) while it is up alone
    room.faces[0].key = 3;
    double by[3]{4.9, 2, 0};
    CHECK(!camera_keep(room, by) && !camera_keep(room, by, off) && by[0] == 4.9);
    CHECK(camera_keep(room, by, up) && by[0] < 4.9);
}

// `lay_ground`: a ground cut where the room's creases and put on it, the map's own again past `fade`, in `bare` and
// what a `pit`'s cover hides; whole where no face reaches
static void ground_laid_on_the_rooms(void)
{
    using khdays::assets::days::GroundLay;
    namespace days = khdays::assets::days;
    GroundLay g;
    CHECK(days::parse_ground_lay("1 2 tex 11 walk 0 0 8 0 8 8 0 8 bare 6 6 8 6 8 8 6 8 pit 1 5 2 5 2 6 1 6", &g));
    CHECK(g.walk.size() == 4 && g.bare.size() == 4 && g.pit.size() == 4 && g.textures.size() == 1);
    // a roof along x 4: 0 at its sides, 0.4 at its crease (wide past the walk)
    CHECK(days::parse_ground_face("-4 -0.4 -4 4 0.4 -4 4 0.4 12", &g) &&
          days::parse_ground_face("-4 -0.4 -4 4 0.4 12 -4 -0.4 12", &g));
    CHECK(days::parse_ground_face("4 0.4 -4 12 -0.4 -4 12 -0.4 12", &g) &&
          days::parse_ground_face("4 0.4 -4 12 -0.4 12 4 0.4 12", &g));
    const auto up = [&](double x, double y, double z) { return g.put({x, y, z})[1]; };
    CHECK(std::fabs(up(4, 0, 4) - 0.4) < 1e-9 && std::fabs(up(2, 0.1, 2) - 0.2) < 1e-9);
    CHECK(std::fabs(up(4, 0, -1) - 0.2) < 1e-9 && up(4, 0, -2.5) == 0.0); // half way out, past it
    GroundLay gap = g; // (two faces a hair apart at the crease, as short numbers leave them)
    gap.faces[0][1][0] = gap.faces[0][2][0] = gap.faces[1][1][0] = 3.998;
    CHECK(std::fabs(gap.put({3.999, 0, 4})[1] - 0.4) < 1e-3);
    CHECK(up(4, 2, 4) == 2.0);                             // out of reach
    CHECK(up(7, 0, 7) == 0.0 && up(1.5, 0.0, 5.5) == 0.0); // `bare`, the pit under its cover ...
    CHECK(std::fabs(up(1.5, 0.3, 5.5) - 0.15) < 1e-9);     // ... the cover itself
    const std::array<GroundLay::Point, 3> t{{{1, 0, 1}, {3, 0, 5}, {7, 0, 2}}};
    const auto pieces = g.cut(t);
    double area = 0.0;
    for (const auto &piece : pieces) {
        std::array<GroundLay::Point, 3> c{};
        for (std::size_t k = 0; k < 3; ++k)
            c[k] = g.corner(t, piece[k]);
        area += (c[1][2] - c[0][2]) * (c[2][0] - c[0][0]) - (c[1][0] - c[0][0]) * (c[2][2] - c[0][2]);
        // each on the roof wholly: its middle too, which a triangle across the crease has not
        const double x = (c[0][0] + c[1][0] + c[2][0]) / 3.0, y = (c[0][1] + c[1][1] + c[2][1]) / 3.0;
        CHECK(std::fabs(y - (0.4 - 0.1 * std::fabs(x - 4.0))) < 1e-3);
    }
    CHECK(pieces.size() == 3 && std::fabs(std::fabs(area) - 22.0) < 0.05); // all of it, once
    // the same triangle named from another corner is cut into the same: a picture blended over it lies on the same
    // planes
    const auto made_of = [&g](const std::array<GroundLay::Point, 3> &whole) {
        std::set<std::set<std::pair<long, long>>> made;
        for (const auto &piece : g.cut(whole)) {
            std::set<std::pair<long, long>> corners;
            for (const auto &share : piece) {
                const auto p = g.corner(whole, share);
                corners.emplace(std::lround(p[0] * 1024), std::lround(p[2] * 1024));
            }
            made.insert(corners);
        }
        return made;
    };
    CHECK(made_of(t) == made_of({t[1], t[2], t[0]}) && made_of(t) == made_of({t[2], t[0], t[1]}));
    CHECK(made_of(t) == made_of({t[0], t[2], t[1]}));
    CHECK(g.cut({{{20, 0, 20}, {21, 0, 25}, {25, 0, 20}}}).empty());
    CHECK(!days::parse_ground_lay("1 2 walk 0 0 8 0", &g) && !days::parse_ground_lay("0 2 walk 0 0 8 0 8 8", &g));
    CHECK(!days::parse_ground_face("0 0 0 0 5 0 0 9 0", &g) && !days::parse_ground_face("0 0 0 1 0 0 0 0", &g));
}

// Two triangles of one plane joined into a quad whose first three corners lie near a line: the plane the game works
// from those must still hold the fourth (al room 3's dune stood a figure 0.28 over its sand)
static void a_quads_corners_on_its_plane(void)
{
    namespace days = khdays::assets::days;
    using Point = std::array<float, 3>;
    const Point a{12.8728F, 0.0271F, 7.0142F}, b{12.8298F, -0.1133F, 5.3169F}, c{12.7595F, -0.3408F, 2.5679F},
        d{12.2791F, -0.2239F, 6.0718F};
    days::CollisionSource source;
    source.triangles = {{a, b, d}, {b, c, d}};
    days::RoomCollision original, made;
    original.header.assign(0xb0, 0);
    days::CollisionReport report;
    std::string why;
    CHECK(days::build_collision(source, original, {}, &made, &report, &why));
    CHECK(!made.faces[0].empty());
    for (const days::RoomFace &f : made.faces[0]) {
        double e[2][3], n[3]; // (RoomPoly_BuildPlanes: the cross of v1 - v0 and v2 - v0, each term (+ 0x800) >> 12)
        for (std::size_t k = 0; k < 3; ++k) {
            e[0][k] = f.v[1][k] - f.v[0][k];
            e[1][k] = f.v[2][k] - f.v[0][k];
        }
        for (std::size_t k = 0; k < 3; ++k)
            n[k] = std::floor((e[0][(k + 1) % 3] * e[1][(k + 2) % 3] - e[0][(k + 2) % 3] * e[1][(k + 1) % 3] + 2048.0) /
                              4096.0);
        const double l = std::hypot(n[0], n[1], n[2]);
        CHECK(l > 0.0 && n[1] > 0.0);
        for (std::size_t i = 0; i < f.corners; ++i) {
            double off = 0.0;
            for (std::size_t k = 0; k < 3; ++k)
                off += (f.v[i][k] - f.v[0][k]) * n[k] / l;
            CHECK(std::fabs(off) < 0.01 * 4096.0);
        }
    }
}

// A part's `pins`: each place put where its pin goes, what is between following, its heights kept
static void a_part_bent_by_pins(void)
{
    using khdays::kh2_map::MapPiece;
    const auto read = [](const char *line, MapPiece &piece) {
        std::istringstream words(line);
        piece = {};
        return khdays::kh2_map::read_piece(words, piece);
    };
    MapPiece piece;
    // (moved 10 along x first: the pins' places are the moved part's)
    CHECK(read("0 0 0 4 4 4 0 0 0 10 0 0 0 pins 10 0 10 0 14 0 15 0 10 4 10 4 14 4 14 4 joined tex 5", piece));
    CHECK(piece.joined && piece.takes(5) && !piece.takes(6));
    const auto pinned = piece.apply({4.0, 3.0, 0.0}), kept = piece.apply({0.0, 1.0, 4.0});
    CHECK(std::fabs(pinned[0] - 15.0) < 1e-6 && std::fabs(pinned[1] - 3.0) < 1e-9 && std::fabs(pinned[2]) < 1e-6);
    CHECK(std::fabs(kept[0] - 10.0) < 1e-6 && std::fabs(kept[1] - 1.0) < 1e-9 && std::fabs(kept[2] - 4.0) < 1e-6);
    const auto between = piece.apply({4.0, 0.0, 2.0});
    CHECK(between[0] > 14.1 && between[0] < 14.9);
    // an upright face keeps an upright normal, of length 1, square to the face as bent
    const auto n = piece.normal({1.0, 0.0, 0.0}, {4.0, 1.0, 2.0});
    const auto a = piece.apply({4.0, 1.0, 1.99}), b = piece.apply({4.0, 1.0, 2.01});
    CHECK(std::fabs(n[1]) < 1e-9 && std::fabs(std::hypot(n[0], n[2]) - 1.0) < 1e-9 && n[0] > 0.9);
    CHECK(std::fabs(n[0] * (b[0] - a[0]) + n[2] * (b[2] - a[2])) < 1e-4);
    CHECK(!read("0 0 0 4 4 4 0 0 0 10 0 0 0 pins 10 0 10 0 14 0 15 0", piece));         // two pins
    CHECK(!read("0 0 0 4 4 4 0 0 0 10 0 0 0 pins 10 0 10 0 14 0 15 0 10 4 10", piece)); // a number missing
}

// `game_shapes ... solid`: a card's painted rocks as bodies, their outline the picture's
static void a_painted_rock_made_solid()
{
    using namespace khdays::kh2_map;
    GameShapes line;
    std::istringstream good("mi/wd/wd_pp:3/mdl/pp_2 0.5 90 1 2 3 box 5 0 0 1 4 4 but 1 0 0 2 1 1 "
                            "solid skin c 8 both ground tint 1 .5 1 shapes a b");
    CHECK(read_game_shapes(good, line) && line.solid && line.both && line.ground && line.boxed && line.box[0] == 1.0F);
    CHECK(line.takes({{{1, 0, 0}, {3, 0, 0}, {1, 1, 1}}}) && !line.takes({{{1, 0, 0}, {2, 0, 0}, {1, 1, 1}}}));
    CHECK(!line.takes({{{0, 0, 0}, {3, 0, 0}, {1, 1, 1}}}));
    CHECK(line.place[1] == 90.0 && line.names("b") && !line.names("c") && line.skin == "c" && line.skin_size == 8.0F &&
          line.model == "mi/wd/wd_pp#3/mdl/pp_2");
    for (const char *bad :
         {"m 0 0 0 0 0 shapes a", "m 1 0 0 0 0 shapes", "m 1 0 0 0 0 solid", "m 1 0 0 0 0 wide shapes a",
          "m 1 0 0 0 0 foot 0.6 shapes a", "m 1 0 0 0 0 skin c 8 shapes a", "m 1 0 0 0 0 solid skin c 0 shapes a"}) {
        GameShapes none;
        std::istringstream words(bad);
        CHECK(!read_game_shapes(words, none));
    }
    // two peaks on one foot, a lone texel beside them
    const char *rows[] = {"................", "...#............", "..###.....#.....", "..###....###....",
                          ".#####...####...", ".#####..#####..#", ".############...", "##############.."};
    ShapeMask mask{16, 8, {}};
    for (const char *row : rows)
        for (int x = 0; x < 16; ++x)
            mask.solid.push_back(row[x] == '#' ? 1 : 0);
    const auto outlines = shape_outlines(mask, 0, 0, 16, 8);
    CHECK(outlines.size() == 2 && outlines[0].rows.size() + outlines[1].rows.size() == 13);
    // the card 16 by 8 units at z 2, its picture upright: the bodies as wide and as tall, their fronts outwards
    const auto corner = [](float x, float y) {
        return ShapeCorner{{x, y, 2.0F}, {x / 16.0F, 1.0F - y / 8.0F}, {1.0F, 1.0F, 1.0F}};
    };
    const ShapeTriangle first{corner(0, 0), corner(16, 0), corner(16, 8)};
    const ShapeTriangle second{corner(0, 0), corner(16, 8), corner(0, 8)};
    const auto body = solid_card(first, second, mask);
    CHECK(!body.empty());
    float low[3] = {1e9F, 1e9F, 1e9F}, high[3] = {-1e9F, -1e9F, -1e9F};
    double volume = 0.0;
    for (const ShapeTriangle &t : body) {
        for (const ShapeCorner &c : t)
            for (std::size_t k = 0; k < 3; ++k)
                low[k] = std::min(low[k], c.at[k]), high[k] = std::max(high[k], c.at[k]);
        const auto &a = t[0].at, &b = t[1].at, &c = t[2].at;
        volume += static_cast<double>(a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) +
                                      a[2] * (b[0] * c[1] - b[1] * c[0])) /
                  6.0;
    }
    CHECK(std::fabs(low[0]) < 0.01F && std::fabs(high[0] - 14.0F) < 0.01F);
    CHECK(std::fabs(low[1]) < 0.01F && std::fabs(high[1] - 7.0F) < 0.01F);
    CHECK(low[2] < 1.0F && high[2] > 3.0F && volume > 0.0);
    // the water's two layers come to it alone where nothing is mirrored
    const auto over = reflect_layers(0.9F, 0.6F);
    const float through = (1.0F - 0.9F * over[0]) * (1.0F - 0.9F * over[1]);
    CHECK(std::fabs(through - 0.1F) < 1e-4F && std::fabs(1.0F - 0.9F * over[1] - 0.6F) < 1e-4F);
    // a picture's foot as the rows over it, mirrored
    std::vector<std::uint8_t> rows_of{1, 1, 1, 255, 2, 2, 2, 255, 3, 3, 3, 255, 9, 9, 9, 255};
    clear_foot(rows_of, 1, 4, 0.25F);
    CHECK(rows_of[12] == 3 && rows_of[8] == 3);
    clear_foot(rows_of, 1, 4, 0.5F);
    CHECK(rows_of[12] == 1 && rows_of[8] == 2 && rows_of[4] == 2);
    // the card leaning back: its body's foot level all the same, on the card's lowest row
    const auto lean = [&](ShapeTriangle t) {
        for (ShapeCorner &c : t)
            c.at[2] += c.at[1] * 0.5F;
        return t;
    };
    std::size_t foot = 0, off = 0;
    for (const ShapeTriangle &t : solid_card(lean(first), lean(second), mask))
        for (const ShapeCorner &c : t) {
            foot += std::fabs(c.at[1]) < 1e-3F ? 1 : 0;
            off += c.at[1] < 0.99F && std::fabs(c.at[1]) >= 1e-3F ? 1 : 0;
        }
    CHECK(foot >= 10 && off == 0);
    // worn rock in place of the card's picture: as wide as asked, as dark as the card's rows, its own picture's colour
    std::vector<std::uint8_t> card, rock{200, 100, 50, 255};
    for (const char solid : mask.solid)
        for (const int v : {100, 50, 25, solid != 0 ? 255 : 0})
            card.push_back(static_cast<std::uint8_t>(v));
    const ShapeSkin skin = shape_skin(card, 16, 8, rock, 1, 1, 2.0F);
    const auto worn = solid_card(first, second, mask, 0.8F, &skin);
    CHECK(worn.size() == body.size());
    for (std::size_t i = 0; i < worn.size(); ++i)
        for (std::size_t k = 0; k < 3; ++k) {
            CHECK(std::fabs(worn[i][k].colour[0] - body[i][k].colour[0] * 0.5F) < 1e-3F);
            CHECK(std::fabs(worn[i][k].uv[0] * 2.0F - worn[i][k].at[0]) < 1e-3F ||
                  std::fabs(worn[i][k].uv[0] * 2.0F - worn[i][k].at[2]) < 1e-3F);
        }
    // another game's rock in a picture's place: as light as its rows, as clear as it, twice down it
    const std::vector<std::uint8_t> two{100, 100, 100, 255, 100, 100, 100, 0}; // (one row)
    const std::vector<std::uint8_t> grain{40, 40, 40, 255, 60, 60, 60, 255, 60, 60, 60, 255, 40, 40, 40, 255};
    const auto wears = worn_picture(two, 2, 1, grain, 2, 2, 1, 2, false);
    CHECK(wears.size() == 2U * 4U * 4U && wears[0] == 80 && wears[4] == 120 && wears[3] == 255 && wears[7] == 0);
    CHECK(wears[8] == 120 && wears[16] == 80 && wears[20] == 120);
    // (a rim along its top: not again where it comes a second time)
    std::vector<std::uint8_t> rimmed(16U * 4U, 255), plain{100, 100, 100, 255};
    for (std::size_t y = 1; y < 16; ++y)
        std::fill_n(&rimmed[y * 4], 3, std::uint8_t{90});
    const auto down = worn_picture(plain, 1, 1, rimmed, 1, 16, 1, 2, true);
    CHECK(down.size() == 32U * 4U && down[0] > 200);
    for (std::size_t y = 2; y < 32; ++y)
        CHECK(down[y * 4] == down[8]);
    const auto tiled = worn_picture(plain, 1, 1, grain, 2, 2, 2, 1, false); // (twice across)
    CHECK(tiled.size() == 4U * 2U * 4U && tiled[0] == 80 && tiled[4] == 120 && tiled[8] == 80 && tiled[12] == 120);
    // the clear texels take the nearest colour
    std::vector<std::uint8_t> row{9, 8, 7, 255, 0, 0, 0, 0, 0, 0, 0, 0};
    fill_clear(row, 3, 1);
    CHECK(row[8] == 9 && row[10] == 7 && row[11] == 255);
}

// `edge`: a strip round a box's top, over its sides: from the picture's middle down, a whole number of times round
static void a_tops_rock_over_its_edge()
{
    using namespace khdays::kh2_map;
    std::istringstream words("cl02m.dds 3 8 rock00 rock02");
    ShapeEdge want;
    CHECK(read_shape_edge(words, want) && want.names("rock02") && !want.names("rock01"));
    std::vector<ShapeMesh> rock(2);
    rock[0].name = "rock00", rock[0].picture = 5, rock[1].name = "rock01";
    const std::array<std::array<float, 3>, 4> ring{{{0, 10, 0}, {0, 10, 10}, {10, 10, 10}, {10, 10, 0}}};
    const auto corner = [](std::array<float, 3> at, float y) {
        ShapeCorner c;
        c.at = {at[0], y, at[2]};
        return c;
    };
    rock[0].triangles = {{corner(ring[0], 10), corner(ring[1], 10), corner(ring[2], 10)},
                         {corner(ring[0], 10), corner(ring[2], 10), corner(ring[3], 10)}};
    for (std::size_t k = 0; k < 4; ++k) {
        const auto &a = ring[k], &b = ring[(k + 1) % 4];
        rock[1].triangles.push_back({corner(a, 10), corner(a, 0), corner(b, 0)});
        rock[1].triangles.push_back({corner(a, 10), corner(b, 0), corner(b, 10)});
    }
    const auto strips = edge_strips(rock, want);
    CHECK(strips.size() == 1 && strips[0].picture == 5 && strips[0].triangles.size() == 12);
    float widest = 0.0F;
    for (const ShapeTriangle &t : strips.empty() ? std::vector<ShapeTriangle>{} : strips[0].triangles) {
        float least = INFINITY, most = -INFINITY;
        for (const ShapeCorner &c : t) {
            CHECK(std::fabs(c.uv[1] - (0.5F + (10.0F - c.at[1]) / 8.0F)) < 2e-3F);
            CHECK(c.at[0] < 0.001F || c.at[0] > 9.999F || c.at[2] < 0.001F || c.at[2] > 9.999F); // (out of its side)
            CHECK(c.uv[1] < 0.981F);                                                             // (cut off at its end)
            least = std::min(least, c.uv[0]), most = std::max(most, c.uv[0]);
        }
        widest = std::max(widest, most - least);
    }
    CHECK(std::fabs(widest - 13.0F / 4.0F) < 1e-3F); // (40 round, 3 wide: 13 times; a side a quarter)
    // a shallow one's smaller: its feet (about 2 under the edge) where the picture ends
    for (ShapeTriangle &t : rock[1].triangles)
        for (ShapeCorner &c : t)
            c.at[1] = c.at[1] < 5.0F ? 8.0F : c.at[1];
    for (const ShapeMesh &strip : edge_strips(rock, want))
        for (const ShapeTriangle &t : strip.triangles)
            for (const ShapeCorner &c : t)
                CHECK(std::fabs(c.uv[1] - (0.5F + (10.0F - c.at[1]) / 4.0F)) < 3e-3F);
    // its picture in the top's colour, solid at the middle and clear at the end
    std::vector<std::uint8_t> strip{50, 50, 50, 200, 50, 50, 50, 200, 50, 50, 50, 200, 50, 50, 50, 200};
    edge_picture(strip, 1, 4, {100, 80, 60, 255}, 1, 1);
    CHECK(strip[4] == 100 && strip[5] == 80 && strip[6] == 60 && strip[7] == 255 && strip[15] == 100);
}

// `waves`: a square rock 20 wide standing through water at 0: a ring round it on the water, and a strip on its walls
static void waves_about_a_rock()
{
    using namespace khdays::kh2_map;
    ShapeWaves want;
    std::istringstream bad("56 9.5 1 5 8 2"), words("56 10 1 5 8 2 rock01");
    CHECK(!read_shape_waves(bad, want));
    want = {};
    CHECK(read_shape_waves(words, want) && want.names("rock01") && !want.names("rock00"));
    const std::array<std::array<float, 2>, 4> foot{{{0, 0}, {0, 20}, {20, 20}, {20, 0}}};
    std::vector<ShapeMesh> rock(1);
    rock[0].name = "rock01";
    const auto corner = [](const std::array<float, 2> &at, float y) {
        ShapeCorner c;
        c.at = {at[0], y, at[1]};
        return c;
    };
    for (std::size_t k = 0; k < 4; ++k) { // (looking outward)
        const auto &a = foot[k], &b = foot[(k + 1) % 4];
        rock[0].triangles.push_back({corner(a, 10), corner(a, -5), corner(b, -5)});
        rock[0].triangles.push_back({corner(a, 10), corner(b, -5), corner(b, 10)});
    }
    const auto lines = water_lines(rock, want, 0.0F);
    CHECK(lines.size() == 1 && lines[0].closed && std::fabs(lines[0].length - 80.0F) < 1e-3F);
    const WaveEnds ends{{{0.5F, {0.4F, 0.4F, 0.4F}}, {0.0F, {0.2F, 0.2F, 0.2F}}}};
    const auto outside = [](const std::array<float, 3> &p) {
        return std::hypot(std::max({-p[0], p[0] - 20.0F, 0.0F}), std::max({-p[2], p[2] - 20.0F, 0.0F}));
    };
    for (const WaveTriangle &t : water_waves(lines, want, 0.0F, ends)) {
        const float up = (t[1].at[2] - t[0].at[2]) * (t[2].at[0] - t[0].at[0]) -
                         (t[1].at[0] - t[0].at[0]) * (t[2].at[2] - t[0].at[2]);
        CHECK(std::fabs(up) > 1e-3F);
        for (const WaveCorner &c : t) { // (2 out all round, its picture's middle at the rock, clear at its end)
            const float off = outside(c.at);
            CHECK(c.at[1] == 0.0F && (off < 1e-3F || std::fabs(off - 2.0F) < 0.02F));
            CHECK(std::fabs(c.alpha - (1.0F - off / 2.0F)) < 0.02F &&
                  std::fabs(c.across - 0.25F * (2.0F - off)) < 0.01F);
        }
    }
    float area = 0.0F, most = 0.0F;
    for (const WaveTriangle &t : hull_waves(rock, lines, want, 0.0F, ends, 0.5F)) {
        const float along =
            std::max({t[0].along, t[1].along, t[2].along}) - std::min({t[0].along, t[1].along, t[2].along});
        CHECK(along < 0.41F); // (cut where the waves turn)
        std::array<float, 3> e{}, f{};
        for (std::size_t k = 0; k < 3; ++k)
            e[k] = t[1].at[k] - t[0].at[k], f[k] = t[2].at[k] - t[0].at[k];
        area += 0.5F * std::hypot(e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]);
        for (const WaveCorner &c : t) {
            CHECK(c.at[1] >= 0.0F && c.at[1] <= 0.501F && std::fabs(c.across - 0.5F * (1.0F - c.at[1])) < 1e-3F);
            most = std::max(most, c.alpha);
        }
    }
    CHECK(std::fabs(area - 40.0F) < 0.1F && most > 0.99F); // (all round, half a unit high)
}

// `seal_shapes`: a rock with no back (a box's front, sides and top, in two shapes) shut down to the water, no more
static void a_rocks_back_sealed()
{
    using namespace khdays::kh2_map;
    std::vector<ShapeMesh> rock(2);
    const auto face = [](ShapeMesh &m, std::array<std::array<float, 3>, 4> p) {
        std::array<ShapeCorner, 4> c;
        for (std::size_t k = 0; k < 4; ++k)
            c[k].at = p[k], c[k].uv = {k == 1 || k == 2 ? 1.0F : 0.0F, k > 1 ? 1.0F : 0.0F};
        m.triangles.push_back({c[0], c[1], c[2]});
        m.triangles.push_back({c[0], c[2], c[3]});
    };
    face(rock[0], {{{0, 0, 4}, {4, 0, 4}, {4, 4, 4}, {0, 4, 4}}});
    face(rock[0], {{{0, 0, 0}, {0, 0, 4}, {0, 4, 4}, {0, 4, 0}}});
    face(rock[0], {{{4, 0, 4}, {4, 0, 0}, {4, 4, 0}, {4, 4, 4}}});
    face(rock[1], {{{0, 4, 4}, {4, 4, 4}, {4, 4, 0}, {0, 4, 0}}});
    CHECK(std::fabs(picture_size(rock[0].triangles) - 4.0F) < 1e-3F);
    CHECK(seal_shapes(rock, 0.5F) == 1 && rock[0].triangles.size() == 10 && rock[1].triangles.size() == 2);
    for (std::size_t i = 6; i < 10; ++i) { // (flat at the back, looking out)
        const auto &t = rock[0].triangles[i];
        const float nz = (t[1].at[0] - t[0].at[0]) * (t[2].at[1] - t[0].at[1]) -
                         (t[1].at[1] - t[0].at[1]) * (t[2].at[0] - t[0].at[0]);
        CHECK(t[0].at[2] == 0.0F && t[1].at[2] == 0.0F && t[2].at[2] == 0.0F && nz < 0.0F);
    }
    CHECK(seal_shapes(rock, 0.5F) == 0); // (whole now)
    // a picture painted from top to waterline keeps its height on the new face; one laid upside down is laid anew
    CHECK(rock[0].triangles[6][0].uv[1] < 0.01F && rock[0].triangles[6][0].uv[1] > -1.01F);
    std::vector<ShapeCorner> ring(4);
    for (std::size_t k = 0; k < 4; ++k)
        ring[k].at = {0, k < 2 ? 0.0F : 4.0F, 0}, ring[k].uv = {0, k < 2 ? 1.0F : 0.0F};
    CHECK(laid_by_height(ring));
    for (ShapeCorner &c : ring)
        c.uv[1] = 1.0F - c.uv[1];
    CHECK(!laid_by_height(ring));
}

/* the made collisions' sizes kept between starts (runtime/rooms/kh2_collision_sizes.h): given back while every file
 * they came from is as it was, and not once one changed, came, went, or the program did */
static void sizes_kept_between_starts()
{
    using namespace khdays::kh2_collision;
    const fs::path folder = fs::temp_directory_path() / "khdays-rooms-sizes-test";
    fs::remove_all(folder);
    fs::create_directories(folder / "mod");
    const auto put = [&](const char *name, const char *bytes) {
        std::ofstream(folder / name, std::ios::binary | std::ios::trunc) << bytes;
    };
    put("program.exe", "one");
    put("wd_nm", "archive");
    put("mod/a room.txt", "settings");
    mods_files = folder / "mod";
    const fs::path saves = folder / "saves", program = folder / "program.exe", archive = folder / "wd_nm";
    const RoomSizes sizes{{3, 0x120}, {17, 0x4000}};
    const auto looked = [&](const char *name) {
        char path[512];
        return file_read(name, khdays_mods_find(name, path, static_cast<int>(sizeof(path))) ? path : "");
    };
    const auto keep = [&] {
        open_sizes(saves, program);
        keep_sizes("nm", archive, sizes, {looked("a room.txt"), looked("none.txt"), looked("a room.txt")});
        CHECK(save_sizes());
        open_sizes(saves, program); // the next start's
    };
    open_sizes(saves, program);
    CHECK(!kept_sizes("nm", archive)); // (no start before)
    keep();
    CHECK(kept_sizes("nm", archive) == sizes);
    CHECK(!kept_sizes("tt", archive));
    put("mod/a room.txt", "other settings"); // one changed
    CHECK(!kept_sizes("nm", archive));
    keep();
    put("mod/none.txt", "here now"); // one came
    CHECK(!kept_sizes("nm", archive));
    keep();
    fs::remove(folder / "mod" / "a room.txt"); // one went
    CHECK(!kept_sizes("nm", archive));
    keep();
    put("wd_nm", "another archive");
    CHECK(!kept_sizes("nm", archive));
    keep();
    CHECK(kept_sizes("nm", archive) == sizes);
    put("program.exe", "another build");
    open_sizes(saves, program);
    CHECK(!kept_sizes("nm", archive));
    keep();
    forget_sizes("nm");
    open_sizes(saves, program);
    CHECK(!kept_sizes("nm", archive));
    keep();
    fs::resize_file(saves / "room_sizes.txt", fs::file_size(saves / "room_sizes.txt") - 5); // (written in part)
    open_sizes(saves, program);
    CHECK(!kept_sizes("nm", archive));
    fs::remove_all(folder);
}

int main(void)
{
    sizes_kept_between_starts();
    a_tops_rock_over_its_edge();
    waves_about_a_rock();
    a_rocks_back_sealed();
    a_painted_rock_made_solid();
    a_part_mirrored();
    a_part_bent_by_pins();
    corners_put_where_named();
    ground_put_by_a_grid();
    mesh_lays_the_plan_again();
    pictures_laid_at_their_size();
    a_floors_stones_at_the_maps_size();
    pieces_told_by_a_corner();
    a_foot_seated_on_the_ground();
    a_hung_piece();
    a_ground_drawn_anew();
    a_drawn_hill_walked_on();
    a_kh1_step_finds_its_effect();
    settings_include_others();
    a_rims_side_is_no_ground();
    floors_paved();
    ground_laid_on_the_rooms();
    a_quads_corners_on_its_plane();
    camera_meets_walls_where_they_stand();
    a_tree_of_several();
    a_part_laid_anew();
    a_picture_kept_in_its_place();
    a_mods_room_added_to_a_world();
    slots_past_24_rooms();
    if (failures != 0) {
        std::fprintf(stderr, "rooms test: %d failed\n", failures);
        return 1;
    }
    std::printf("rooms test passed\n");
    return 0;
}
