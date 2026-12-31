// The game card's ROM, rebuilt from the extracted data (rom.h): read through the card bus as on the DS,
// each file through the VFS so a mod replaces it. The layout is the original's (a bigger mod file past
// the end, the FAT patched); gaps read 0xff; the three ranges the extraction drops stop the process.
#include "rom.h"
#include "enemy_overlays.h"
#include "text_patches.h"

extern "C" {
#include "../../host/app/host.h"     // khdays_host_tell_no_data
#include "../../host/app/instance.h" // khdays_host_user_folder
#include "../mods/days.h"
#include "../mods/list.h"
#include "origin.h"
#include "session_log.h"
}
#include "../menus/saveworld.h"
#include "../rooms/added.h"
#include "../rooms/kh2_maps_switch.h"
#include "../rooms/kh2_placements.h" // khdays_kh2_cutscene

#include "khdays/assets/message.h" // lz_decompress
#include "khdays/vfs/filesystem.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <list>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

namespace fs = std::filesystem;

// A path from UTF-8 text (fs::u8path's, deprecated in C++20).
fs::path utf8_path(std::string_view text)
{
    return fs::path(std::u8string(text.begin(), text.end()));
}

struct Region {
    u32 start;
    u32 end;
    int kind;  // what serves it: see read_region
    int index; // file id for kind GAME_FILE
};

enum { HEADER, SYSTEM_BLOB, FAT, GAME_FILE, UNEXTRACTED };

std::vector<u8> header;
std::vector<u8> fat; // as the game reads it (moved mod files patched in)
struct Blob {
    u32 start;
    std::vector<u8> bytes;
};
std::vector<Blob> blobs; // arm9, arm7, overlay table, fnt
constexpr int OVERLAY_TABLE_BLOB = 2;

// The header's game code and ROM version of the US release whose layout rom.h describes.
constexpr char US_GAME_CODE[] = "YKGE";
constexpr u32 GAME_CODE_AT = 0x0c;
constexpr u32 ROM_VERSION_AT = 0x1e;
constexpr u8 US_ROM_VERSION = 0;
bool us_card;

// A US card's overlay table at the EU build's addresses: each 32-byte entry's RAM address and its
// static initializers' start and end (fields 1, 4 and 5; an empty one stays 0). Its file id and
// compressed size are the card's own.
void move_us_overlay_table(std::vector<u8> &table)
{
    constexpr u32 ENTRY = 32;
    constexpr int SHIFTED[] = {1, 4, 5};
    for (size_t at = 0; at + ENTRY <= table.size(); at += ENTRY) {
        for (const int field : SHIFTED) {
            u32 value;
            std::memcpy(&value, table.data() + at + 4 * field, 4);
            if (value != 0) {
                value += KHDAYS_US_SHIFT;
                std::memcpy(table.data() + at + 4 * field, &value, 4);
            }
        }
    }
}

// The enemies' overlays each at its own place (enemy_overlays.h): their RAM address and static initializers moved
// in the table, the DS's address kept (khdays_rom_overlay_home).
std::vector<u32> overlay_homes; // by overlay id; 0: not moved
void move_enemy_overlays(std::vector<u8> &table)
{
    constexpr u32 ENTRY = 32;
    for (size_t at = 0; at + ENTRY <= table.size(); at += ENTRY) {
        u32 entry[8];
        std::memcpy(entry, table.data() + at, sizeof(entry));
        if (entry[0] < KHDAYS_ENEMY_OVERLAY_FIRST || entry[0] > KHDAYS_ENEMY_OVERLAY_LAST) {
            continue;
        }
        const u32 home = entry[1];
        const u32 moved = KHDAYS_ENEMY_OVERLAYS + (entry[0] - KHDAYS_ENEMY_OVERLAY_FIRST) * KHDAYS_ENEMY_OVERLAY_SPAN;
        if (overlay_homes.size() <= entry[0]) {
            overlay_homes.resize(entry[0] + 1, 0);
        }
        overlay_homes[entry[0]] = home;
        for (const int field : {1, 4, 5}) {
            if (entry[field] != 0) {
                entry[field] = entry[field] - home + moved;
            }
        }
        std::memcpy(table.data() + at, entry, sizeof(entry));
    }
}

struct GameFile {
    fs::path path; // resolved through the VFS
    u32 size;
    std::vector<u8> bytes; // the port's wording of a file (text_patches.h), served from memory
    // a world's archive whose rooms KH2's maps stand in for: the same without them (rooms/kh2_maps_switch.h), both
    // padded to one size; which one is served is chosen as the game reads its start (its header, once a world's load; its
    // members are read later, as each room's needed)
    std::vector<u8> without_kh2_maps;
    int serving_kh2_maps = -1; // 0 without, 1 with (`bytes`)
    int later = -1;            // the one of `worlds_later` whose bytes are those with the maps
    // a cutscene's stage's member (its bytes' range): read with the game's own collision while the cutscene runs (its
    // places are the room's own, the map drawn in the room's frame, rooms/kh2_map/draw.cpp); 0, 0 none
    u32 stage_from = 0, stage_to = 0;
};
std::vector<GameFile> files;

// The worlds' archives with KH2's maps the start left for later, their layout known by the sizes kept from another
// start (rooms/kh2_collision_sizes.h): made in turn by one thread, begun when the maps are first wanted. The list is
// whole before the thread starts; it writes each one's bytes, read by the others once `worlds_made`.
struct WorldLater {
    std::string game_path;
    fs::path source;
    KhdaysRoomSizes sizes;
    u32 size = 0; // the archive's, as laid out
    std::vector<u8> bytes;
    bool without = false; // they did not fit that layout: Days's own rooms until the next start
};
std::vector<WorldLater> worlds_later;
std::atomic<bool> worlds_made{false};
std::mutex worlds_lock;
std::condition_variable worlds_told;
std::thread worlds_thread;
std::vector<std::string> game_paths; // by file id: the FNT's name, or _unnamed/file_NNNNN.bin
std::map<std::string, u32> file_ids; // the game's paths, as the FNT names them
std::vector<Region> regions;         // sorted by start
u32 image_end;                       // past everything placed

// The files the mods add (khdays_rom_add_file), by their paths in lower case: the image's range and id.
struct Added {
    u32 top, bottom, id;
};
std::map<std::string, Added> added;

std::string lower(std::string_view text)
{
    std::string s(text);
    for (char &c : s) {
        c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    return s;
}

u32 le32(const u8 *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | static_cast<u32>(p[3]) << 24;
}
u16 le16(const u8 *p)
{
    return static_cast<u16>(p[0] | p[1] << 8);
}

// A path as UTF-8 (the message box's).
std::string utf8(const fs::path &p)
{
    const auto u = p.u8string();
    return std::string(u.begin(), u.end());
}

[[noreturn]] void fail(const std::string &what)
{
    std::fprintf(stderr, "rom: %s\n", what.c_str());
    std::fflush(stderr);
    // the player told too (a window's message box: the port may run with no console)
    std::error_code ec;
    const fs::path root = fs::absolute(khdays::vfs::data_root(), ec);
    khdays_host_tell_no_data(utf8(ec ? khdays::vfs::data_root() : root).c_str(), what.c_str());
    std::exit(8);
}

std::vector<u8> read_whole(const fs::path &path)
{
    std::ifstream in{path, std::ios::binary};
    if (!in) {
        fail("cannot read " + path.string());
    }
    return {std::istreambuf_iterator<char>(in), {}};
}

// FNT: file id -> game path.
void walk_fnt(const std::vector<u8> &fnt, u32 dir, const std::string &prefix, std::map<u32, std::string> &names)
{
    const u8 *entry = fnt.data() + 8 * (dir & 0xfff);
    const u8 *p = fnt.data() + le32(entry);
    u32 id = le16(entry + 4);
    for (;;) {
        const u8 type = *p++;
        if (type == 0) {
            return;
        }
        const std::string name(reinterpret_cast<const char *>(p), type & 0x7f);
        p += type & 0x7f;
        if (type & 0x80) {
            const u32 sub = le16(p);
            p += 2;
            walk_fnt(fnt, sub, prefix + name + "/", names);
        } else {
            names[id++] = prefix + name;
        }
    }
}

} // namespace

// Open files, most recently used first. The game reads a file in 0x200-byte blocks and opening costs
// most (a field's load reads about a hundred files), so up to 192 stay open, each with a buffer of up
// to 64 KB; a read that goes on where the last ended does not seek. Each thread has a reader of its
// own.
struct OpenFile {
    int id;
    std::vector<char> buffer;
    std::ifstream in;
    u32 at = ~0u; // where the next read would start without a seek
};
struct KhdaysRomReader {
    std::list<OpenFile> open_files;
};

namespace {

KhdaysRomReader card_reader;

OpenFile &handle(KhdaysRomReader &reader, int id)
{
    auto &open_files = reader.open_files;
    for (auto it = open_files.begin(); it != open_files.end(); ++it) {
        if (it->id == id) {
            open_files.splice(open_files.begin(), open_files, it);
            return open_files.front();
        }
    }
    if (open_files.size() >= 192) {
        open_files.pop_back();
    }
    open_files.emplace_front();
    OpenFile &f = open_files.front();
    f.id = id;
    f.buffer.resize(std::min<std::size_t>(64 * 1024, files[id].size + 1u));
    f.in.rdbuf()->pubsetbuf(f.buffer.data(), static_cast<std::streamsize>(f.buffer.size()));
    f.in.open(files[id].path, std::ios::binary);
    if (!f.in) {
        fail("cannot open " + files[id].path.string());
    }
    return f;
}

void make_worlds_later();

void read_region(KhdaysRomReader &reader, const Region &r, u32 offset, u8 *out, u32 size)
{
    const u32 at = offset - r.start;
    switch (r.kind) {
    case HEADER: std::memcpy(out, header.data() + at, size); return;
    case SYSTEM_BLOB: std::memcpy(out, blobs[r.index].bytes.data() + at, size); return;
    case FAT: std::memcpy(out, fat.data() + at, size); return;
    case GAME_FILE: {
        GameFile &g = files[r.index];
        if (!g.without_kh2_maps.empty()) {
            // (only the game's own read of its start begins a load: names.cpp's readers read headers in a room's middle)
            const bool game = &reader == &card_reader;
            if ((game && at == 0) || g.serving_kh2_maps < 0) {
                bool wanted = khdays_kh2_maps_wanted() != 0;
                if (wanted && g.later >= 0) { // (waited for before any thread is told it is served)
                    make_worlds_later();
                    wanted = !worlds_later[static_cast<std::size_t>(g.later)].without;
                }
                g.serving_kh2_maps = wanted;
                if (game)
                    khdays_kh2_maps_served(g.serving_kh2_maps);
            }
            const std::vector<u8> &with_maps =
                g.later >= 0 ? worlds_later[static_cast<std::size_t>(g.later)].bytes : g.bytes;
            // a cutscene's stage (Ov023_CmdLoadActor -> Archive_LoadFile reads its member at its own place): the member
            // its 1.0 names (`2:<member>`), read with the game's own collision while the cutscene runs, whenever its
            // reads come; every other member as served (both versions keep one layout, so a read may mix them)
            if (g.serving_kh2_maps == 0 || khdays_kh2_cutscene() == 0) {
                g.stage_from = g.stage_to = 0;
            } else if (khdays_kh2_stage_member() >= 0 && with_maps.size() >= 0x10) {
                const std::vector<u8> &b = with_maps;
                const u32 count = (b[2] | (b[3] << 8)) & 0x1ffu, base = le32(b.data() + 0xc);
                const u32 sizes = 0x10 + ((count + 1) / 2) * 4, e = static_cast<u32>(khdays_kh2_stage_member());
                if (e < count && sizes + 4 * e + 4 <= b.size()) {
                    const u32 from = base + ((b[0x10 + 2 * e] | (b[0x11 + 2 * e] << 8)) << 9);
                    const u32 to = from + (le32(b.data() + sizes + 4 * e) & 0x7fffffffu);
                    if (from != g.stage_from || to != g.stage_to)
                        khdays_log("rom: %s member %u read with the game's own collision while the cutscene runs (its "
                                   "stage)",
                                   g.path.filename().string().c_str(), e);
                    g.stage_from = from;
                    g.stage_to = to;
                }
            }
            const bool kh2 = g.serving_kh2_maps != 0;
            const std::vector<u8> &served = kh2 ? with_maps : g.without_kh2_maps;
            std::memcpy(out, served.data() + at, size);
            if (kh2 && g.stage_to > g.stage_from) {
                const u32 from = std::max(at, g.stage_from), to = std::min(at + size, g.stage_to);
                if (from < to)
                    std::memcpy(out + (from - at), g.without_kh2_maps.data() + from, to - from);
            }
            return;
        }
        if (!g.bytes.empty()) {
            std::memcpy(out, g.bytes.data() + at, size);
            return;
        }
        OpenFile &f = handle(reader, r.index);
        if (f.at != at || !f.in) {
            f.in.clear();
            f.in.seekg(at);
        }
        f.in.read(reinterpret_cast<char *>(out), size);
        f.at = f.in ? at + size : ~0u;
        return;
    }
    default: {
        char message[96];
        std::snprintf(message, sizeof(message), "the game read ROM bytes the extraction does not keep (0x%08x)",
                      offset);
        fail(message);
    }
    }
}

} // namespace

// A world's archive, the map pictures or a language's map chains with what the rooms the mods add put in them and a
// replaced world's rooms' own heights (runtime/rooms/added.h) into `out`; false when they change nothing.
static bool added_rooms(const std::string &game_path, const fs::path &source, std::vector<u8> &out, int kh2_maps = 1,
                        KhdaysRoomSizes *sizes = nullptr)
{
    khdays_rooms_load();
    std::ifstream in(source, std::ios::binary);
    std::vector<u8> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    // a world's archive a mod replaces: its rooms' heights their own floors', where the game's do not hold them
    bool raised = false;
    if (game_path.rfind("mi/wd/wd_", 0) == 0 && khdays::vfs::find_in_mods(fs::path("files") / utf8_path(game_path))) {
        std::ifstream own(khdays::vfs::data_root() / "nitrofs" / utf8_path(game_path), std::ios::binary);
        const std::vector<u8> game_bytes((std::istreambuf_iterator<char>(own)), std::istreambuf_iterator<char>());
        raised = khdays_rooms_own_heights(game_bytes, bytes);
    }
    KhdaysGameFiles game;
    game.read = [](const std::string &other) {
        std::vector<u8> b;
        if (const auto path = khdays::vfs::resolve_original(other)) {
            std::ifstream file(*path, std::ios::binary);
            b.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        }
        return b;
    };
    if (!khdays_rooms_merge(game_path, bytes, out, game, kh2_maps, sizes)) {
        if (kh2_maps && !raised)
            return false;
        out = std::move(bytes); // the game's own, its heights raised (and as `without_kh2_maps`)
    }
    return true;
}

// A world's archive's code when its collisions' sizes can be kept: the game's own archive, no mod's room added to it
static std::string kept_world(const std::string &game_path)
{
    if (game_path.rfind("mi/wd/wd_", 0) != 0 || khdays::vfs::find_in_mods(fs::path("files") / utf8_path(game_path)))
        return {};
    khdays_rooms_load();
    const std::string code = game_path.substr(9);
    return khdays_rooms_added_to(code) ? std::string{} : code;
}

// World `code`'s archive laid out by the sizes kept from another start, its collisions with KH2's maps left for later;
// false when they must be made now
static bool world_later(const std::string &code, const std::string &game_path, const fs::path &source, GameFile &out)
{
    auto kept = khdays::kh2_collision::kept_sizes(code, source);
    if (!kept)
        return false;
    out = {source, static_cast<u32>(fs::file_size(source)), {}};
    if (kept->empty())
        return true; // (no map replaces any of its collisions)
    WorldLater w;
    w.game_path = game_path;
    w.source = source;
    w.sizes.sizes = std::move(*kept);
    w.sizes.known = true;
    if (!added_rooms(game_path, source, out.without_kh2_maps, 0, &w.sizes))
        return false;
    out.size = w.size = static_cast<u32>(out.without_kh2_maps.size());
    out.later = static_cast<int>(worlds_later.size());
    worlds_later.push_back(std::move(w));
    return true;
}

namespace {

void make_worlds()
{
    const auto from = std::chrono::steady_clock::now();
    for (WorldLater &w : worlds_later) {
        std::vector<u8> made;
        if (!added_rooms(w.game_path, w.source, made, 1, &w.sizes) || w.sizes.outgrown || made.size() != w.size) {
            khdays_log("rom: %s with KH2's maps does not fit the sizes kept from another start: Days's own rooms until "
                       "the game is started again",
                       w.game_path.c_str());
            khdays::kh2_collision::forget_sizes(w.game_path.substr(9));
            w.without = true;
            continue;
        }
        w.bytes = std::move(made);
    }
    khdays_log(
        "rom: %zu worlds' collisions made from KH2's maps in %lld ms, off the game's thread", worlds_later.size(),
        static_cast<long long>(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - from).count()));
    {
        const std::lock_guard<std::mutex> hold(worlds_lock);
        worlds_made = true;
    }
    worlds_told.notify_all();
}

void begin_worlds_later()
{
    static std::once_flag once;
    std::call_once(once, [] {
        // (joined before the statics it writes go: those handlers run last registered first)
        std::atexit([] {
            if (worlds_thread.joinable())
                worlds_thread.join();
        });
        worlds_thread = std::thread(make_worlds);
    });
}

void make_worlds_later()
{
    if (worlds_made)
        return;
    begin_worlds_later();
    std::unique_lock<std::mutex> hold(worlds_lock);
    worlds_told.wait(hold, [] { return worlds_made.load(); });
}

} // namespace

extern "C" void khdays_rom_kh2_maps_begin(void)
{
    if (!worlds_later.empty() && khdays_kh2_maps_wanted())
        begin_worlds_later();
}

extern "C" void khdays_rom_kh2_maps_wait(void)
{
    if (!worlds_later.empty() && khdays_kh2_maps_wanted())
        make_worlds_later();
}

// The VFS reads the mods on as the game started, in the list's order (runtime/mods/list.h).
static void give_vfs_the_mods()
{
    std::vector<fs::path> active;
    for (int i = 0; i < khdays_mods_started_count(); ++i) {
        if (const char *path = khdays_mods_started_path(i)) {
            active.push_back(utf8_path(path));
        }
    }
    khdays::vfs::set_mods(std::move(active));
}

extern "C" int khdays_rom_init(void)
{
    khdays_days_unpack_all("mods");                      // the .days mods' files copied out where the VFS reads them
    khdays_mods_scan("mods", khdays_host_user_folder()); // the VFS's mods root, beside the game
    khdays_mods_start();
    give_vfs_the_mods();
    if (!khdays::vfs::autodetect_data_root()) {
        std::error_code ec;
        const fs::path searched = fs::absolute("data/extracted", ec);
        std::fprintf(stderr, "rom: no extracted data under data/extracted\n");
        khdays_host_tell_no_data(utf8(ec ? fs::path("data/extracted") : searched).c_str(), nullptr);
        return 0;
    }
    char program[1024];
    khdays::kh2_collision::open_sizes(utf8_path(khdays_host_user_folder()),
                                      khdays_host_own_program(program, sizeof(program)) ? utf8_path(program)
                                                                                        : fs::path());
    khdays_days_check_originals(utf8(khdays::vfs::data_root() / "nitrofs").c_str());
    const fs::path system = khdays::vfs::data_root() / "system";
    header = read_whole(system / "header.bin");
    if (header.size() != 0x200) {
        fail("system/header.bin is not a 0x200-byte cartridge header (re-run the extractor)");
    }
    const auto field = [](u32 offset) { return le32(header.data() + offset); };
    us_card =
        std::memcmp(header.data() + GAME_CODE_AT, US_GAME_CODE, 4) == 0 && header[ROM_VERSION_AT] == US_ROM_VERSION;

    const struct {
        const char *name;
        u32 offset_field;
        u32 size_field;
    } system_files[] = {
        {"arm9.bin", 0x20, 0x2c},
        {"arm7.bin", 0x30, 0x3c},
        {"arm9_overlay_table.bin", 0x50, 0x54},
        {"fnt.bin", 0x40, 0x44},
    };
    regions.push_back({0, 0x200, HEADER, 0});
    for (const auto &s : system_files) {
        Blob blob{field(s.offset_field), read_whole(system / s.name)};
        if (blob.bytes.size() != field(s.size_field)) {
            fail(std::string("system/") + s.name + " does not match the header's size");
        }
        regions.push_back({blob.start, blob.start + static_cast<u32>(blob.bytes.size()), SYSTEM_BLOB,
                           static_cast<int>(blobs.size())});
        blobs.push_back(std::move(blob));
    }
    if (us_card) {
        move_us_overlay_table(blobs[OVERLAY_TABLE_BLOB].bytes);
    }
    move_enemy_overlays(blobs[OVERLAY_TABLE_BLOB].bytes);
    fat = read_whole(system / "fat.bin");
    regions.push_back({field(0x48), field(0x48) + static_cast<u32>(fat.size()), FAT, 0});

    // Data the extraction does not keep (see the file comment).
    regions.push_back({0x200, 0x4000, UNEXTRACTED, 0});
    regions.push_back({field(0x20) + field(0x2c), field(0x50), UNEXTRACTED, 0});
    if (field(0x68) != 0) {
        const u32 banner = field(0x68);
        // Banner version 1 is 0x840 bytes; later versions are larger, and
        // the start is enough to stop on.
        regions.push_back({banner, banner + 0x840, UNEXTRACTED, 0});
    }

    // Files, by FAT id, through the VFS.
    std::map<u32, std::string> names;
    walk_fnt(blobs[3].bytes, 0xf000, "", names);
    for (const auto &[id, name] : names) {
        file_ids[name] = id;
    }
    const u32 count = static_cast<u32>(fat.size() / 8);
    u32 rom_end = field(0x80);
    files.resize(count);
    game_paths.resize(count);
    for (u32 id = 0; id < count; ++id) {
        const u32 start = le32(fat.data() + 8 * id);
        const u32 end = le32(fat.data() + 8 * id + 4);
        char unnamed[32];
        std::snprintf(unnamed, sizeof(unnamed), "_unnamed/file_%05u.bin", id);
        const auto it = names.find(id);
        const std::string game_path = it != names.end() ? it->second : unnamed;
        const auto path = khdays::vfs::resolve_original(game_path);
        if (!path) {
            fail("no file for " + game_path);
        }
        // a mission world a mod replaces (the studio's map editor): its rooms' models named from the start,
        // so the mod's are drawn even with HD graphics off (models.cpp)
        if (game_path.rfind("mi/wd/wd_", 0) == 0 &&
            khdays::vfs::find_in_mods(fs::path("files") / utf8_path(game_path))) {
            khdays_origin_want();
        }
        std::vector<u8> worded;
        const std::string kept = kept_world(game_path);
        KhdaysRoomSizes sizes;
        bool known = false; // its sizes were kept
        if (khdays_text_patch(game_path, *path, worded)) {
            const u32 bytes = static_cast<u32>(worded.size());
            files[id] = {*path, bytes, std::move(worded)};
        } else if (!kept.empty() && (known = world_later(kept, game_path, *path, files[id]))) {
            if (files[id].later >= 0)
                khdays_origin_want(); // (as below)
        } else if (khdays_rooms_serves(game_path) && added_rooms(game_path, *path, worded, 1, &sizes)) {
            // the mods' rooms put after the world's own, with KH2's maps; a world's again without them when they change
            // it (rooms/kh2_maps_switch.h), the two padded to one size for the FAT
            std::vector<u8> without;
            sizes.known = true;
            if (game_path.rfind("mi/wd/wd_", 0) == 0 && added_rooms(game_path, *path, without, 0, &sizes) &&
                without != worded) {
                // one layout (added.cpp): every member at the same place in all, as the models are named by it
                const auto place = [](const std::vector<u8> &b, u32 e) {
                    return b.size() >= 0x12 + 2 * e ? b[0x10 + 2 * e] | (b[0x11 + 2 * e] << 8) : -1;
                };
                const u32 members = worded.size() >= 4 ? ((worded[2] | (worded[3] << 8)) & 0x1ffu) : 0u;
                u32 differs = members;
                for (u32 e = 0; e < members && differs == members; ++e)
                    if (place(worded, e) != place(without, e))
                        differs = e;
                if (differs == members)
                    khdays_log("rom: %s with KH2's maps' collisions and without: one layout (%u "
                               "members)",
                               game_path.c_str(), members);
                else
                    khdays_log("rom: %s with KH2's maps' collisions and without: member %u stands "
                               "elsewhere (its models are named by their place: a cutscene's stage may be drawn as the "
                               "game's)",
                               game_path.c_str(), differs);
                const std::size_t longest = std::max(worded.size(), without.size());
                worded.resize(longest, 0);
                without.resize(longest, 0);
            } else {
                without.clear();
            }
            const u32 bytes = static_cast<u32>(worded.size());
            files[id] = {*path, bytes, std::move(worded), std::move(without)};
            if (game_path.rfind("mi/wd/wd_", 0) == 0)
                khdays_origin_want(); // their models named from the start, drawn as the mods' (models.cpp)
        } else {
            files[id] = {*path, static_cast<u32>(fs::file_size(*path)), {}};
        }
        if (!kept.empty() && !known)
            khdays::kh2_collision::keep_sizes(kept, *path, sizes.sizes, std::move(sizes.read));
        const u32 size = files[id].size;
        game_paths[id] = game_path;
        u32 placed = start;
        if (size != end - start) {
            // A mod of another size: past everything else, 0x200-aligned.
            placed = (rom_end + 0x1ff) & ~0x1ffu;
            rom_end = placed + size;
            for (int b = 0; b < 4; ++b) {
                fat[8 * id + b] = static_cast<u8>(placed >> (8 * b));
                fat[8 * id + 4 + b] = static_cast<u8>((placed + size) >> (8 * b));
            }
        }
        if (size != 0) {
            regions.push_back({placed, placed + size, GAME_FILE, static_cast<int>(id)});
        }
    }
    std::sort(regions.begin(), regions.end(), [](const Region &a, const Region &b) { return a.start < b.start; });
    image_end = rom_end;
    if (!khdays::kh2_collision::save_sizes())
        std::fprintf(stderr, "rom: cannot write room_sizes.txt in the saves folder: KH2's maps' collisions are made at "
                             "every start (check the folder can be written)\n");
    return 1;
}

namespace {

// A file the game does not have placed past everything else: read from `where`, or served from `bytes`.
int add(const char *path, const fs::path &where, std::uint64_t size, std::vector<u8> bytes)
{
    if (size == 0 || size > 0xffffffffull - image_end - 0x200u) {
        return 0;
    }
    const u32 placed = (image_end + 0x1ff) & ~0x1ffu;
    const u32 id = static_cast<u32>(files.size());
    image_end = placed + static_cast<u32>(size);
    files.push_back({where, static_cast<u32>(size), std::move(bytes)});
    game_paths.emplace_back(path);
    regions.push_back({placed, image_end, GAME_FILE, static_cast<int>(id)}); // the last: still in order
    added[lower(path)] = {placed, image_end, id};
    return 1;
}

} // namespace

extern "C" int khdays_rom_add_file(const char *path, const char *disk)
{
    const fs::path where = utf8_path(disk);
    std::error_code ec;
    const auto size = fs::file_size(where, ec);
    return !ec && add(path, where, size, {});
}

extern "C" int khdays_rom_add_bytes(const char *path, const unsigned char *data, unsigned int size)
{
    return add(path, {}, size, std::vector<u8>(data, data + size));
}

extern "C" int khdays_rom_add_alias(const char *path, const char *game_path)
{
    const auto it = file_ids.find(game_path);
    if (it == file_ids.end()) {
        return 0;
    }
    const u32 id = it->second;
    added[lower(path)] = {le32(fat.data() + 8 * id), le32(fat.data() + 8 * id + 4), id};
    return 1;
}

extern "C" int khdays_rom_added_file(const char *path, unsigned int *bounds)
{
    if (added.empty()) {
        return 0;
    }
    while (*path == '/') {
        ++path;
    }
    const auto it = added.find(lower(path));
    if (it == added.end()) {
        return 0;
    }
    bounds[0] = it->second.top;
    bounds[1] = it->second.bottom;
    bounds[2] = it->second.id;
    khdays_log("rom: the game opened %s, a mod's (the image's 0x%08x-0x%08x)", path, it->second.top, it->second.bottom);
    return 1;
}

extern "C" const u8 *khdays_rom_header(void)
{
    return header.data();
}

extern "C" int khdays_rom_is_us(void)
{
    return us_card ? 1 : 0;
}

extern "C" u32 khdays_rom_overlay_home(int id)
{
    return id >= 0 && static_cast<size_t>(id) < overlay_homes.size() ? overlay_homes[static_cast<size_t>(id)] : 0;
}

extern "C" int khdays_rom_language(int language)
{
    constexpr int ENGLISH = 1;
    constexpr int FRENCH = 2;
    return us_card && language != ENGLISH && language != FRENCH ? ENGLISH : language;
}

namespace {

// The regions are read-only once khdays_rom_init has built them, so any
// thread can read them with a reader of its own.
void read_rom(KhdaysRomReader &reader, u32 offset, u8 *destination, u32 size)
{
    while (size != 0) {
        // The last region starting at or before offset.
        auto it = std::upper_bound(regions.begin(), regions.end(), offset,
                                   [](u32 value, const Region &r) { return value < r.start; });
        u32 chunk;
        if (it != regions.begin() && offset < std::prev(it)->end) {
            const Region &r = *std::prev(it);
            chunk = std::min(size, r.end - offset);
            read_region(reader, r, offset, destination, chunk);
        } else {
            // Padding up to the next region.
            const u32 next = it != regions.end() ? it->start : 0xffffffffu;
            chunk = std::min(size, next - offset);
            std::memset(destination, 0xff, chunk);
        }
        offset += chunk;
        destination += chunk;
        size -= chunk;
    }
}

} // namespace

extern "C" void khdays_rom_read(u32 offset, u8 *destination, u32 size)
{
    khdays_saveworld_card_read(offset); /* the mission worlds' archives read: the save list's world */
    read_rom(card_reader, offset, destination, size);
}

extern "C" KhdaysRomReader *khdays_rom_reader_new(void)
{
    return new KhdaysRomReader;
}

extern "C" void khdays_rom_reader_read(KhdaysRomReader *reader, u32 offset, u8 *destination, u32 size)
{
    read_rom(*reader, offset, destination, size);
}

extern "C" int khdays_rom_file_data(KhdaysRomReader *reader, const char *path, int entry, u8 **data, u32 *size)
{
    u32 top = 0, bytes = 0;
    std::vector<u8> out;
    bool packed = false;
    *data = nullptr;
    *size = 0;
    if (!khdays_rom_find(path, &top, &bytes)) {
        return 0;
    }
    if (entry < 0) {
        const std::size_t n = std::strlen(path);
        out.resize(bytes);
        read_rom(*reader, top, out.data(), bytes);
        packed = n > 2 && std::strcmp(path + n - 2, ".z") == 0;
    } else {
        u8 head[0x10], at[2], raw[4];
        if (bytes < sizeof(head)) {
            return 0;
        }
        read_rom(*reader, top, head, sizeof(head));
        const u32 count = le16(head + 2) & 0x1ffu;
        if (head[0] != 'P' || head[1] != '2' || static_cast<u32>(entry) >= count) {
            return 0;
        }
        read_rom(*reader, top + 0x10 + 2 * static_cast<u32>(entry), at, sizeof(at));
        read_rom(*reader, top + 0x10 + (count + 1) / 2 * 4 + 4 * static_cast<u32>(entry), raw, sizeof(raw));
        const u32 within = le32(head + 0xc) + (static_cast<u32>(le16(at)) << 9);
        const u32 length = le32(raw) & 0x7fffffffu;
        if (within > bytes || length > bytes - within) {
            return 0;
        }
        out.resize(length);
        read_rom(*reader, top + within, out.data(), length);
        packed = (le32(raw) & 0x80000000u) != 0;
    }
    if (packed) {
        try {
            out = khdays::assets::lz_decompress(out);
        } catch (...) {
            return 0;
        }
    }
    *data = static_cast<u8 *>(std::malloc(out.empty() ? 1 : out.size()));
    if (*data == nullptr) {
        return 0;
    }
    if (!out.empty()) {
        std::memcpy(*data, out.data(), out.size());
    }
    *size = static_cast<u32>(out.size());
    return 1;
}

extern "C" int khdays_rom_find(const char *path, u32 *offset, u32 *size)
{
    while (*path == '/') {
        ++path;
    }
    const auto it = file_ids.find(path);
    if (it == file_ids.end()) {
        const auto more = added.find(lower(path)); // a file a mod adds
        if (more == added.end()) {
            return 0;
        }
        *offset = more->second.top;
        *size = more->second.bottom - more->second.top;
        return 1;
    }
    *offset = le32(fat.data() + 8 * it->second);
    *size = le32(fat.data() + 8 * it->second + 4) - *offset;
    return 1;
}

extern "C" int khdays_rom_file_count(void)
{
    return static_cast<int>(fat.size() / 8); // the table's files, not the mods' added ones
}

extern "C" int khdays_rom_file_info(int id, char *path, int size, u32 *offset, u32 *bytes)
{
    if (id < 0 || id >= khdays_rom_file_count()) {
        return 0;
    }
    const std::string &name = game_paths[static_cast<std::size_t>(id)];
    if (name.size() + 1 > static_cast<std::size_t>(size)) {
        return 0;
    }
    std::memcpy(path, name.c_str(), name.size() + 1);
    *offset = le32(fat.data() + 8 * id);
    *bytes = le32(fat.data() + 8 * id + 4) - *offset;
    return 1;
}

extern "C" int khdays_rom_file_at(u32 offset, char *path, int size, u32 *within)
{
    const auto it = std::upper_bound(regions.begin(), regions.end(), offset,
                                     [](u32 value, const Region &r) { return value < r.start; });
    if (it == regions.begin() || offset >= std::prev(it)->end || std::prev(it)->kind != GAME_FILE) {
        return 0;
    }
    const Region &r = *std::prev(it);
    const std::string &name = game_paths[static_cast<std::size_t>(r.index)];
    if (name.size() + 1 > static_cast<std::size_t>(size)) {
        return 0;
    }
    std::memcpy(path, name.c_str(), name.size() + 1);
    *within = offset - r.start;
    return 1;
}

extern "C" int khdays_rom_area_at(u32 offset, char *name, int size, u32 *start, u32 *end)
{
    // the system blobs in the order khdays_rom_init reads them
    static const char *const blob_names[] = {"(the ARM9 binary)", "(the ARM7 binary)", "(the overlay table)",
                                             "(the FNT)"};
    const auto it = std::upper_bound(regions.begin(), regions.end(), offset,
                                     [](u32 value, const Region &r) { return value < r.start; });
    if (it == regions.begin() || offset >= std::prev(it)->end) {
        return 0;
    }
    const Region &r = *std::prev(it);
    std::string what;
    switch (r.kind) {
    case HEADER: what = "(the header)"; break;
    case SYSTEM_BLOB: what = r.index >= 0 && r.index < 4 ? blob_names[r.index] : "(a system file)"; break;
    case FAT: what = "(the FAT)"; break;
    case GAME_FILE: what = game_paths[static_cast<std::size_t>(r.index)]; break;
    default: return 0;
    }
    if (what.size() + 1 > static_cast<std::size_t>(size)) {
        return 0;
    }
    std::memcpy(name, what.c_str(), what.size() + 1);
    *start = r.start;
    *end = r.end;
    return 1;
}

extern "C" int khdays_mods_find(const char *relative, char *path, int size)
{
    const auto found = khdays::vfs::find_in_mods(utf8_path(relative));
    if (!found) {
        return 0;
    }
    const auto utf8 = found->u8string();
    const std::string text(utf8.begin(), utf8.end());
    if (text.size() + 1 > static_cast<std::size_t>(size)) {
        return 0;
    }
    std::memcpy(path, text.c_str(), text.size() + 1);
    return 1;
}
