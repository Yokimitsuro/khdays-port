// A Days room's collision (a member of a mission world's archive, `mi/wd/wd_<code>`) as the game reads
// it, and written back: its header, markers, faces, quadtree and named records (docs/FORMATS.md,
// "Mission worlds"). What is not read is kept byte for byte.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace khdays::assets::days {

// A face: 3 or 4 corners in 20.12, their bounds on x and z, its flags, its plane and edge planes,
// four slots (0 gates, 1 and 2 surfaces and opening walls; a ground's 3 a kind) and a ground's word,
// its low halfword the colour a character on it is drawn in (docs/FORMATS.md, "Mission worlds").
struct RoomFace {
    std::array<std::int32_t, 4> bounds{};  // min x, min z, max x, max z
    std::uint16_t flags = 0;
    std::uint16_t corners = 0;
    std::array<std::uint8_t, 0x3c> planes{};
    std::array<std::array<std::int32_t, 3>, 4> v{};
    std::array<std::uint8_t, 4> slots{0xff, 0xff, 0xff, 0xff};
    std::uint32_t extra = 0;
};

// A quadtree node: its flags (bits 0-3 grounds, 4-7 walls, 8-11 ceilings: bit
// c when child c's subtree holds faces of that list), the first face of its
// run in each list (-1: none), a word set at run time, its parent and children
// (indices, -1: none).
struct RoomNode {
    std::uint16_t flags = 0;
    std::array<std::int16_t, 3> first{-1, -1, -1};
    std::uint32_t objects = 0;
    std::int32_t parent = -1;
    std::array<std::int32_t, 4> children{-1, -1, -1, -1};
};

// A named record: what faces name (surface tags `nohit` ..., gates `gate%02d`,
// switchable walls `col_wall%02d` ...): its name, up to 12 characters (the game's
// FindEntryByExactName compares 12: its first 8 here, its last 4 `kept`'s bytes,
// low first), its tags (the game writes them at load for the surface tags'
// names), a pointer (0 on disk).
struct NamedRecord {
    std::array<char, 8> name{};
    std::uint32_t kept = 0;
    std::array<std::uint8_t, 4> tags{};
    std::uint32_t pointer = 0;
    std::string text() const;
    void set_text(const std::string& text);  // (its first 12 characters)
};

// The surface tags' names, in the order of the game's table (`data_ov002_0207e640`: tags 2 to 8).
inline constexpr std::array<const char*, 7> kSurfaceTags{"nohit", "nocatch", "sea", "nocam", "slide", "sea2", "sicon"};

enum FaceList { kGround = 0, kWall = 1, kCeiling = 2 };

// Whether slot `position` of a face of list `list` names a record (see RoomFace).
inline bool slot_names(int list, std::size_t position) {
    return !(list == kGround && position == 3);
}

struct RoomCollision {
    std::vector<std::uint8_t> header;     // 0xb0 bytes as read; counts and offsets set when written
    std::vector<std::uint8_t> records18;  // the header's +0x76 records of 0x18 bytes
    std::vector<RoomNode> nodes;
    std::array<std::vector<RoomFace>, 3> faces;  // grounds, walls, ceilings
    std::vector<NamedRecord> named;

    // the quadtree's root: its centre on x and z, its size and the smallest node's
    std::int32_t root(int word) const;
    void set_root(std::int32_t centre_x, std::int32_t centre_z, std::int32_t size, std::int32_t smallest);
};

// A placement marker (the collision's 0x18-byte records): its name, its place (20.12) and a word whose values read as a
// facing in 65536ths of a turn. `pentKK_i` is the i-th place a character
// entering through gate KK appears (`Ov002_ResolveNamedPlacement`).
struct Marker {
    std::string name;
    std::array<std::int32_t, 3> place{};
    std::int32_t extra = 0;
};
std::vector<Marker> markers(const RoomCollision& c);
// The markers written back into `c` (the same names, in the same order).
void set_markers(RoomCollision* c, const std::vector<Marker>& m);

bool parse_collision(const std::vector<std::uint8_t>& data, RoomCollision* out, std::string* why);
std::vector<std::uint8_t> write_collision(const RoomCollision& c);

}  // namespace khdays::assets::days
