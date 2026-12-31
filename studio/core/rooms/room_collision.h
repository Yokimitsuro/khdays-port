// A room's collision quadtree: what the game's walk relies on, built from faces, and compared
// (docs/FORMATS.md, "Mission worlds"). Shared with the port: khdays/assets/days_collision_build.h.
#pragma once

#include "core/rooms/worlds.h"
#include "khdays/assets/days_collision_build.h"

namespace studio {

using khdays::assets::days::build_collision;
using khdays::assets::days::build_tree;
using khdays::assets::days::check_collision;
using khdays::assets::days::check_tree;
using khdays::assets::days::CollisionReport;
using khdays::assets::days::CollisionRules;
using khdays::assets::days::CollisionSource;
using khdays::assets::days::compare_walks;
using khdays::assets::days::compute_planes;
using khdays::assets::days::ground_under;
using khdays::assets::days::kLargestShippedCollision;
using khdays::assets::days::kTreeLevels;
using khdays::assets::days::RoomWarning;
using khdays::assets::days::warning_text;

}  // namespace studio
