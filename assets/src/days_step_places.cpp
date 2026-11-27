#include "khdays/assets/days_step_places.h"

namespace khdays::assets::days {

namespace {

constexpr int N = kNoOperand;
using F = StepFrame;

StepPlaces at(std::uint8_t g, std::uint8_t c, const char* what, F by, int frame, int given, int point, int degrees = N,
              std::array<int, 3> lengths = {N, N, N}) {
    StepPlaces p;
    p.group = g;
    p.command = c;
    p.what = what;
    p.by = by;
    p.frame = frame;
    p.given = given;
    p.points = {point, N};
    p.degrees = degrees;
    p.lengths = lengths;
    return p;
}

std::vector<StepPlaces> make() {
    std::vector<StepPlaces> t;
    // group 2 (ov002)
    // Ov002_ScriptSubmitPathTask: a place to reach. Its operand 1 is the event's registry slot and 3 a value the node
    // keeps (+0x1a); the node's room (+0x1c) is left -1 (Ov002_CreateTaskNodePath): any, the players tested where they
    // are (Ov002_NodeWalkPlayersPhase) -- the room the players are in
    t.push_back(at(2, 8, "task", F::local, N, 4, 5));       // Ov002_ScriptSubmitPathTask: a place to reach
    t.push_back(at(2, 11, "actor", F::slot0, N, 1, 2, 5));  // Ov002_ScriptPlaceSlot (its places slot 0's)
    t.push_back(at(2, 12, "start", F::room, 1, 2, 3, 6));   // Ov002_ScriptMoveSlot: a start
    {
        StepPlaces s = at(2, 32, "spawner", F::slot, 1, N, 5, N, {8, 11, 15});  // Ov002_ScriptCreateSpawner
        s.points = {5, 12};
        t.push_back(s);
    }
    t.push_back(at(2, 54, "aim", F::local, N, N, 0, 3));  // Ov002_ScriptCmdAimRosterSlots
    {
        StepPlaces s = at(2, 82, "walk", F::local, N, N, N);  // Ov002_ScriptWalkPath
        s.list = 3;
        t.push_back(s);
    }
    t.push_back(at(2, 89, "sound", F::local, N, N, 2));  // Ov002_ScriptSpawnAtPoint (a sound)
    // group 4 (ov002's field pieces)
    t.push_back(at(4, 1, "piece", F::room, 2, N, 4, 7));                 // Ov002_ScriptCmdSpawnElement
    t.push_back(at(4, 3, "timed piece", F::room, 2, N, 4, 7));           // Ov002_ScriptCmdSpawnTimedElement
    t.push_back(at(4, 10, "actor piece", F::room, 2, 5, 6, 9));          // Ov002_ScriptCmdSpawnActorElement (no marker)
    t.push_back(at(4, 14, "placed piece", F::room, 2, N, 4, 7));         // Ov002_ScriptCmdSpawnPlacedPiece
    t.push_back(at(4, 17, "examine", F::room, 2, N, 12, N, {8, 9, N}));  // SpawnSpareEntry: an examine point
    t.push_back(at(4, 19, "dark corridor", F::room, 2, N, 4, 7));        // Ov002_ScriptCmdSpawnLineElement
    t.push_back(at(4, 23, "drop", F::room, 2, N, 3));                    // Ov002_ScriptCmdPublishSpawnRequest
    t.push_back(at(4, 27, "moving piece", F::room, 2, N, 4, 7));         // Ov002_ScriptCmdSpawnTravelElement
    // group 6 (ov014)
    t.push_back(at(6, 1, "element", F::room, 2, N, 4, 7));       // Ov014_MarshalFxAndDispatch4 (Ov014_SpawnElement)
    t.push_back(at(6, 5, "ov014 marker", F::room, 2, N, 4, 7));  // Ov014_MarshalFxAndDispatch (Ov014_SpawnMarker)
    // group 8 (ov016)
    {
        StepPlaces s = at(8, 3, "lift", F::room, 2, N, 5, 8, {11, N, N});
        s.heights = {9, 10};
        t.push_back(s);
    }
    t.push_back(at(8, 5, "follower range", F::room, 2, N, N, N, {5, N, N}));
    t.push_back(at(8, 7, "breakable", F::room, 2, N, 4, 7));  // Ov016_ScriptOpCreateBreakable
    t.push_back(at(8, 9, "kickable", F::room, 2, N, 4, 7));   // Ov016_ScriptOpCreateKickable
    t.push_back(at(8, 11, "hazard", F::room, 2, N, 4, 7));    // Ov016_ScriptOpCreateHazard
    // group 10 (ov015)
    t.push_back(at(10, 1, "pickup", F::room, 2, N, 5, 8));
    t.push_back(at(10, 3, "trigger", F::room, 2, N, 5, N, {9, 10, 11}));
    t.push_back(at(10, 7, "chest", F::room, 2, N, 4, 7));  // Ov015_SpawnChest
    // group 13 (ov017)
    t.push_back(at(13, 1, "deposit", F::room, 2, N, 6, 9));  // Ov017_DepositCreate
    t.push_back(at(13, 6, "item", F::room, 2, N, 6, 9));     // Ov017_ItemCreate
    // group 17 (ov021)
    t.push_back(at(17, 1, "prize box", F::room, 2, N, 4, 7));  // Ov021_PrizeBoxCreate
    t.push_back(at(17, 3, "emblem", F::room, 2, N, 4, 7));     // Ov021_EmblemCreate
    // group 1 (ov023, a scene's): its stage's slot; a point named after an anchor or a marker is an offset
    t.push_back(at(1, 2, "scene actor", F::slot0, N, 2, 3, 6));    // Ov023_CmdPlaceActor (operand 1 a draw mode)
    t.push_back(at(1, 37, "scene anchor", F::slot0, N, 2, 3, 6));  // Ov023_CmdSetAnchor
    t.push_back(at(1, 53, "scene warp", F::slot0, N, 2, 3, 6));    // Ov023_CmdWarpActor
    return t;
}

}  // namespace

const std::vector<StepPlaces>& step_places() {
    static const std::vector<StepPlaces> table = make();
    return table;
}

const StepPlaces* step_places(int group, int command) {
    for (const StepPlaces& p : step_places())
        if (p.group == group && p.command == command)
            return &p;
    return nullptr;
}

std::array<int, 3> path_task_lengths(int kind) {
    switch (kind) {
    case 0:
    case 2: return {9, N, N};
    case 1:
    case 4: return {9, 10, N};
    case 3: return {9, 10, 11};
    default: return {N, N, N};
    }
}

}  // namespace khdays::assets::days
