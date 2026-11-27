// Everything the game's missions put in one room, read from where the game reads it, moved by hand and written back
// into each mission's own files (docs/STUDIO.md, "Room places"): the script steps that place something at a point
// (starts, spawners, field pieces, examine points, triggers ...: khdays/assets/days_step_places.h), the missions'
// chests and emblems (mi/mi/trbox, evi), and the room's own gate parts (thorns, light walls, shutters: the world's
// entry 1) and arrival points (its collision's markers). Points are the room's own frame, as the game holds them.
#pragma once

#include "core/rooms/worlds.h"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace studio {

// Where a place is written.
struct PlaceRef {
    enum class Source { step, chest, emblem, gate_part, marker } source = Source::step;
    int mission = -1;                        // its mission (-1: the room's own: a gate part, a marker)
    int entry = -1, script = -1, step = -1;  // a step's: the mission file's entry, its script, the step
    int point = -1;                          // the step's point's first operand
    int degrees = -1;                        // its heading's operand
    std::array<int, 2> heights{-1, -1};      // absolute heights moved with the point (a lift's)
    int row = -1;                            // a chest's or emblem's row in its mission's set
    int gate = -1, part = -1;                // a gate model and its part
    int member = -1, marker = -1;            // a marker: the room's collision member, its index
    std::array<double, 3> offset{};          // written at the place plus this (a spawner's second point)
};

// A model the game draws there: its files in the graphics dump (`<file>/mdl/`: Ms/70.p#0/mdl/ an enemy class's,
// mo/mo#102/mdl/ a field object's, mi/wd/wd_tt#45/mdl/ a gate part's), how many, whether it is a character's (the
// players, the enemies), what it is called.
struct PlaceFigure {
    std::string model;
    int count = 1;
    bool character = false;
    std::string name;
    double scale = 1.0;  // a gate part's own scale
};

// A length or a mode of the place's own step, shown and edited (written back into the step's operand).
struct PlaceLength {
    std::string name;  // "radius", "layout", "layout size", "keep near", "trigger radius" ...
    double value = 0, was = 0;
    int operand = -1;
    bool whole = false;  // an integer (a layout's mode)
};

// How a spawner's enemies are laid out about it (Ov107_Spawner_PlaceActors: the object's +0x4a, operand 9, and
// +0x118, operand 10, as Ov002_CreateSpawner stores them): 0 all at its point, 1 random in a square that wide, 2-4
// in a line along x, y, z that long (2 and 4 from half back, 3 from the point), 5 evenly on a circle that wide.
enum class SpawnLayout { at_point = 0, square = 1, line_x = 2, line_y = 3, line_z = 4, circle = 5 };

struct RoomPlace {
    std::string what;   // start, spawner, chest, emblem, examine, trigger, task, thorn, light wall, shutter ...
    std::string label;  // what it is and whose, in words
    std::array<double, 3> at{};  // the room's own frame, the game's units
    bool turns = false;
    double heading = 0;                            // degrees: 0 faces -z, -90 +x (func_02020400(deg << 16, 360))
    std::array<double, 3> half{0.35, 0.35, 0.35};  // the box it is shown as (half sizes, units)
    bool room_guessed = false;  // a slot's step whose room was not set before it (the players' room taken)
    PlaceRef ref;
    // the same thing written elsewhere too, each with the place (plus its offset): the same step in another of the
    // mission's scripts, a spawner's second point
    std::vector<PlaceRef> also;
    // a gate part's missions: those that build it (their 2.39 flags for its exit), or every mission (the world's own
    // flags for it build it)
    std::vector<int> built_in;
    bool built_always = true;
    std::vector<int> unbuilt_in;       // built by the world's flags, but not in these (their 2.39 flags leave it out)
    std::vector<PlaceFigure> figures;  // what the game draws there
    std::vector<PlaceLength> lengths;  // its radii, sizes and layout
    std::array<double, 3> was{};       // as read
    double was_heading = 0;
    bool changed() const {
        bool lengths_changed = false;
        for (const PlaceLength& l : lengths)
            lengths_changed = lengths_changed || l.value != l.was;
        return at != was || heading != was_heading || lengths_changed;
    }
    // a length by its name, or null
    const PlaceLength* length(const std::string& name) const {
        for (const PlaceLength& l : lengths)
            if (l.name == name)
                return &l;
        return nullptr;
    }
};

// Where each of `count` enemies of a spawner stands about its point (the room's frame, its height): a layout's own
// places, a square's fixed ones (the game draws them at random in it, every time).
std::vector<std::array<double, 3>> spawn_spots(const RoomPlace& spawner, int count);

struct RoomPlaces {
    std::string world;
    int room = -1;
    int collision_member = -1;
    bool has_collision = false;
    RoomCollision collision;    // the room's own (the mod's world file when it has one, else the game's)
    std::vector<int> missions;  // the missions with places here, in order
    std::vector<RoomPlace> places;
    std::vector<std::string> notes;  // what could not be read (a mission, a step), one line each
};

// Every place of room `room` of world `code` in the game's missions (the mod's copies where it has them: `mod_dir`
// empty for the game's). False when the world or room cannot be read.
bool collect_room_places(const std::filesystem::path& nitrofs, const std::filesystem::path& mod_dir,
                         const std::string& code, int room, RoomPlaces* out, std::string* why);

// `chosen` moved towards (factor below 1) or away from their middle in the floor plan, heights too when `heights`;
// their sizes and headings left.
void spread_places(std::vector<RoomPlace>& places, const std::vector<std::size_t>& chosen, double factor, bool heights);

// The missions whose places changed, and whether the room's own did (gate parts, markers).
std::vector<int> changed_missions(const RoomPlaces& p);
bool room_own_changed(const RoomPlaces& p);

// The changed places written into the mod: each mission's own file (and its chests and emblems in trbox and evi) by
// itself, the room's gate parts and markers into the world's file; each read back as the game reads it. `written` the
// files written. False with the reason (what was written before it stays).
bool save_room_places(const std::filesystem::path& nitrofs, const std::filesystem::path& mod_dir, const RoomPlaces& p,
                      std::vector<std::string>* written, std::string* why);

}  // namespace studio
