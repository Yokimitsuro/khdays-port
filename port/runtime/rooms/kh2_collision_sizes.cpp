// kh2_collision_sizes.h
#include "kh2_collision_sizes.h"

#include "../core/rom.h" // khdays_mods_find

#include <algorithm>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string_view>

namespace khdays::kh2_collision {
namespace {
namespace fs = std::filesystem;
constexpr std::string_view kTitle = "khdays-room-sizes 1";

struct World final {
    FileRead archive;
    RoomSizes sizes;
    std::vector<FileRead> read;
};
std::mutex lock;
fs::path file;
FileRead program;
std::map<std::string, World> worlds;
bool changed = false;

std::string text(const fs::path &p)
{
    const std::u8string t = p.u8string();
    return {t.begin(), t.end()};
}

FileRead looked_at(const fs::path &p)
{
    return file_read({}, text(p));
}

bool same(const FileRead &a, const FileRead &b)
{
    return a.path == b.path && a.size == b.size && a.changed == b.changed;
}

// A line: `<word> <size> <changed>` TAB `<path>` TAB `<relative>` (the path empty: no mod has it)
void write(std::ostream &out, const char *word, const FileRead &f)
{
    out << word << ' ' << f.size << ' ' << f.changed << '\t' << f.path << '\t' << f.relative << '\n';
}

bool read_line(const std::string &line, std::string &word, FileRead &f)
{
    const auto first = line.find('\t');
    const auto second = first == std::string::npos ? first : line.find('\t', first + 1);
    if (second == std::string::npos)
        return false;
    std::istringstream in(line.substr(0, first));
    if (!(in >> word >> f.size >> f.changed))
        return false;
    f.path = line.substr(first + 1, second - first - 1);
    f.relative = line.substr(second + 1);
    return true;
}

void load()
{
    std::ifstream in(file, std::ios::binary);
    std::string line, word;
    FileRead f;
    if (!std::getline(in, line) || line != kTitle || !std::getline(in, line) || !read_line(line, word, f) ||
        word != "program" || !same(f, program))
        return; // (another build of the port, whose collisions may differ)
    std::map<std::string, World> found;
    World *world = nullptr;
    bool whole = false;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::size_t member = 0, bytes = 0;
        if (line == "end") {
            whole = true;
        } else if (line.rfind("size ", 0) == 0) {
            if (world == nullptr || !(words >> word >> member >> bytes))
                return;
            world->sizes[member] = bytes;
        } else if (!read_line(line, word, f)) {
            return;
        } else if (word == "world") {
            world = &found[f.relative];
            world->archive = f;
        } else if (word == "file" && world != nullptr) {
            world->read.push_back(f);
        } else {
            return;
        }
    }
    if (whole)
        worlds = std::move(found);
}
} // namespace

FileRead file_read(const std::string &relative, const std::string &path)
{
    FileRead f{relative, path, 0, 0};
    if (path.empty())
        return f;
    std::error_code ec;
    const fs::path p(std::u8string(path.begin(), path.end()));
    const auto size = fs::file_size(p, ec);
    f.size = ec ? 0 : static_cast<std::uint64_t>(size);
    const auto time = fs::last_write_time(p, ec);
    f.changed = ec ? 0 : static_cast<std::int64_t>(time.time_since_epoch().count());
    return f;
}

void open_sizes(const fs::path &folder, const fs::path &own)
{
    const std::lock_guard<std::mutex> hold(lock);
    file = folder / "room_sizes.txt";
    program = looked_at(own);
    worlds.clear();
    changed = false;
    if (program.size != 0)
        load();
}

std::optional<RoomSizes> kept_sizes(const std::string &code, const fs::path &archive)
{
    const std::lock_guard<std::mutex> hold(lock);
    const auto w = worlds.find(code);
    if (w == worlds.end() || !same(w->second.archive, looked_at(archive)))
        return std::nullopt;
    const bool as_they_were = std::all_of(w->second.read.begin(), w->second.read.end(), [](const FileRead &f) {
        char path[512];
        const bool here = khdays_mods_find(f.relative.c_str(), path, static_cast<int>(sizeof(path))) != 0;
        return same(f, file_read(f.relative, here ? path : ""));
    });
    return as_they_were ? std::optional<RoomSizes>(w->second.sizes) : std::nullopt;
}

void keep_sizes(const std::string &code, const fs::path &archive, const RoomSizes &sizes, std::vector<FileRead> read)
{
    const std::lock_guard<std::mutex> hold(lock);
    // (an included file is read by several rooms)
    std::sort(read.begin(), read.end(), [](const auto &a, const auto &b) { return a.relative < b.relative; });
    read.erase(
        std::unique(read.begin(), read.end(), [](const auto &a, const auto &b) { return a.relative == b.relative; }),
        read.end());
    worlds[code] = {looked_at(archive), sizes, std::move(read)};
    changed = true;
}

static bool write_file()
{
    if (!changed || file.empty() || program.size == 0)
        return true;
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    fs::path part = file;
    part += ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out << kTitle << '\n';
        write(out, "program", program);
        for (const auto &[code, w] : worlds) {
            FileRead archive = w.archive;
            archive.relative = code;
            write(out, "world", archive);
            for (const auto &[member, bytes] : w.sizes)
                out << "size " << member << ' ' << bytes << '\n';
            for (const FileRead &f : w.read)
                write(out, "file", f);
        }
        out << "end\n";
        if (!out.flush())
            return false;
    }
    fs::rename(part, file, ec);
    changed = false;
    return !ec;
}

bool save_sizes()
{
    const std::lock_guard<std::mutex> hold(lock);
    return write_file();
}

void forget_sizes(const std::string &code)
{
    const std::lock_guard<std::mutex> hold(lock);
    changed = worlds.erase(code) != 0 || changed;
    write_file();
}

} // namespace khdays::kh2_collision
