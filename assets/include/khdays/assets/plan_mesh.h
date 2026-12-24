// A map laid out again on the floor plan (`stretch_mesh`, docs/KH2_MAPS.md): a mesh of triangles over the map's plan,
// each taken whole to another triangle and so far up, so straight walls stay straight and nothing folds. For a room whose
// plan is the map's at no one scale (Halloween Town's rooms 0 and 4 on KH1's nm00_01). The drawing's and the collision's.
#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "khdays/assets/plan_grid.h"

namespace khdays::assets::days {

struct PlanMesh {
    using Point = std::array<double, 3>;
    using Shares = std::array<Point, 3>;        // a piece's corners, each in shares of the triangle's three
    std::vector<std::array<double, 5>> points;  // x z on the map, x put there, how far up, z put there
    std::vector<std::array<std::size_t, 3>> faces;
    // `stretch_mesh_levels`: how far up at a point by the height there (height, up; rising), in proportion between, for a
    // point where two floors are over each other (a rim's foot and its top): none, its own for every height
    std::vector<std::vector<std::array<double, 2>>> levels;
    // `stretch_mesh_lean`: how far aside at a point by the height there (height, x, z; rising), as `levels`: a wall that
    // leans, or stands on another line at its top than at its foot; none, upright walls kept upright
    std::vector<std::vector<std::array<double, 3>>> leans;

    bool empty() const {
        return faces.empty();
    }
    // Where the mesh takes a place (one past it: as its nearest triangle would)
    Point put(const Point& p) const;
    // A triangle, upright ones too, cut along the mesh's edges: each piece within one face of it, so that it is taken
    // there exactly. None when one face holds it whole
    std::vector<Shares> cut(const std::array<Point, 3>& t) const;
    // A piece's corner on the map (before `put`): the same for each triangle it is a corner of
    static Point corner(const std::array<Point, 3>& t, const Point& share);

private:
    double up(std::size_t point, double y) const;                         // how far up a point takes that height
    std::array<double, 2> aside(std::size_t point, double y) const;       // and how far aside (x, z)
    double past(std::size_t face, double x, double z) const;              // how far a place is outside a face, 0 in it
    const std::vector<std::size_t>& near(const PlanGrid::Box& at) const;  // the faces that may reach a box
    PlanGrid grid;
};
// The words after `stretch_mesh`: `<x> <z> <to x> <up> <to z>` a point, any number, added; false when one is cut short.
bool parse_mesh_points(const std::string& words, PlanMesh* out);
// The words after `stretch_mesh_faces`: three points' numbers (from 0, as the lines before give them) a face, added;
// false when one is cut short, names no point given or has no area.
bool parse_mesh_faces(const std::string& words, PlanMesh* out);

// The words after `stretch_mesh_levels`: `<i> <n> <y> <up> ...` a point's number, how many heights, then each height and
// how far up it goes there, any number of points; false when one is cut short, names no point or does not rise.
bool parse_mesh_levels(const std::string& words, PlanMesh* out);

// The words after `stretch_mesh_lean`: `<i> <n> <y> <x> <z> ...`, as the levels', each height with how far aside
bool parse_mesh_leans(const std::string& words, PlanMesh* out);

}  // namespace khdays::assets::days
