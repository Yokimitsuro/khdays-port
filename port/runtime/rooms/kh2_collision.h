// A room's collision made from a KINGDOM HEARTS II map's own as the game reads the world (docs/KH2_MAPS.md, "The
// collision"): a member of mi/wd/wd_<code> with settings graphics/mi/wd/wd_<code>#<member>/collision.kh2map.txt
// is built again from the map's ID_ (its floors and walls by KH2's flags, its shown groups) over the game's own,
// whose markers, records, exits and walls that open no new face takes are kept. Main thread.
#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "khdays/assets/days_collision_build.h"

namespace khdays::kh2_collision {

// The collisions of world `code` (its archive's `members` entries; `unpacked(member)` the game's, as it stores them
// unpacked) the mods' settings replace, by member: each made again, in the game's form. Each made or refused is said
// in the session log.
std::map<std::size_t, std::vector<unsigned char>>
replacements(const std::string &code, std::size_t members,
             const std::function<std::vector<unsigned char>(std::size_t)> &unpacked);

// The `fit` of each collision of world `code` replacements made (by member): the room's own frame onto its map's
// (docs/KH2_MAP_ROOMS.md); none for a collision with no `fit`.
std::map<std::size_t, khdays::assets::days::Similarity> fits(const std::string &code);

} // namespace khdays::kh2_collision
