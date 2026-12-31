// The room each KH2 map's collision takes in its world's archive, kept between starts (<saves>/room_sizes.txt), so that
// a start lays the archives out without making the collisions: they are made later, off the game's thread, and only
// with KH2's maps on (core/rom.cpp). Kept with every file they were made from; any changed, moved, added or gone, or
// another build of the port, and the world's are made at the start again.
#pragma once

#include "kh2_collision.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace khdays::kh2_collision {

// By the collision's member, the bytes both its versions (the map's, packed, and the game's) are padded to
using RoomSizes = std::map<std::size_t, std::size_t>;

// `folder`: where the file is; `program`: this build's own file. Main thread, before the others are called.
void open_sizes(const std::filesystem::path &folder, const std::filesystem::path &program);
// Those of world `code` made from `archive`; none when they must be made again (an empty map: no map replaces any)
std::optional<RoomSizes> kept_sizes(const std::string &code, const std::filesystem::path &archive);
// Just made, from the files `read`; written by save_sizes
void keep_sizes(const std::string &code, const std::filesystem::path &archive, const RoomSizes &sizes,
                std::vector<FileRead> read);
// The file written again when keep_sizes changed it; whether it could be (true: nothing to write)
bool save_sizes();
// The world's forgotten and the file written: what was made did not fit what was kept
void forget_sizes(const std::string &code);

} // namespace khdays::kh2_collision
