// The mission script steps that put something at a point of a room, and where in each step its point, heading and
// lengths are (docs/KH2_MAP_ROOMS.md, "The steps"): read by the port to move a room's places onto a KH2 map
// (port/runtime/rooms/kh2_placements.cpp) and by the studio's room places (studio/core/rooms/room_places.h).
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace khdays::assets::days {

// What names the room a step's point is in.
enum class StepFrame : std::uint8_t {
    room,   // the operand is a room index of the world (a field piece's +0x10)
    slot,   // the operand is a slot (the room loaded there: an actor's +0x66, a scene's container)
    slot0,  // slot 0's (a scene's stage)
    local,  // the local player's slot (the commands that move or aim every player, a sound)
    // a player's start (a session marker): the room named while its area loads it, else the one room the area loads
    // -- Ov022_BeginScene's Ov002_RefreshSessionMarkerDestinations moves a marker whose room is in no slot to a loaded
    // room (Ov002_FindCodeOwner); every game area whose 2.12 names a room it doesn't load loads one other room
    marker,
};

constexpr int kNoOperand = -1;

// Operand indices count 8-byte slots ({s16 mode, s16 sel, s32 value}; mode 1 an integer, 0x10 a 20.12).
struct StepPlaces {
    std::uint8_t group = 0, command = 0;
    const char* what = "";  // what it puts there: "start", "spawner", "chest" ... (the studio's labels)
    StepFrame by = StepFrame::room;
    int frame = kNoOperand;  // the room's or slot's operand
    int given = kNoOperand;  // the point is the room's only while this operand's mode is 0 (no marker, no anchor)
    std::array<int, 2> points{kNoOperand, kNoOperand};               // a point's first operand (x, then y, z)
    std::array<int, 2> offsets{kNoOperand, kNoOperand};              // an offset from a marker or an anchor named
    int degrees = kNoOperand;                                        // a heading in degrees (an integer)
    std::array<int, 3> lengths{kNoOperand, kNoOperand, kNoOperand};  // radii, spreads, half sizes, speeds
    std::array<int, 2> heights{kNoOperand, kNoOperand};              // absolute heights (a lift's top and bottom)
    int list = kNoOperand;  // a list of points: its count's operand, the points after it (2.82)
};

// Every step with places, each read from its handler; a class's extents (4.0, 4.2 ...) are its pieces' in every room
// and not listed.
const std::vector<StepPlaces>& step_places();
// The layout of step `group`.`command`, or null.
const StepPlaces* step_places(int group, int command);

// 2.8's lengths by its kind (the value of operand 8, -1 not an integer): 0 a sphere's radius (9), 1 a flat radius and a
// height (9, 10), 2 a flat radius (9), 3 a box's half sizes (9-11), 4 a flat box's (9, 10) -- Ov002_NodeWalkPlayersPhase
std::array<int, 3> path_task_lengths(int kind);

}  // namespace khdays::assets::days
