#pragma once

// KINGDOM HEARTS FINAL MIX's rooms (the 1.5+2.5 collection's <w>00_<nn>.bin and .img), read from the player's own
// copy: the remaster's model of a room (the .bin's room entry's .mvbl asset), its textures the .img's HD pictures, its
// skies the .bin's .gvbl assets (docs/FORMATS.md, "KINGDOM HEARTS FINAL MIX's rooms").

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "khdays/assets/gltf_export.h"  // Scene
#include "khdays/assets/texture.h"      // DecodedTexture

namespace khdays::assets::kh1 {

struct Room final {
    Scene scene;
    std::vector<std::string> report;  // what was left out, for the player
};

// A texture's HD picture by its name among the .img's remastered assets (f900, 1f903: hexadecimal), or an empty path
// when the copy has none.
using PictureFinder = std::function<std::filesystem::path(const std::string& name)>;
// A picture the scene names, handed over as it is made (file name beside the .gltf, picture).
using PictureSink = std::function<void(const std::string& file, const DecodedTexture& picture)>;

// The entries of a room's .bin: offset and size each.
struct Entry final {
    std::uint32_t offset = 0, size = 0;
};
std::vector<Entry> bin_entries(const std::uint8_t* data, std::size_t size);

// Where a room's .img holds its texture pages and how many (its header's u32 at +0x18 and its pages' bytes at +0x1c,
// 64 KB a page): the HD pictures are named from them.
struct ImgPages final {
    std::uint32_t at = 0, count = 0;
};
ImgPages img_pages(const std::uint8_t* data, std::size_t size);

// --- A room's model as the PC exe draws it (docs/FORMATS.md, "The model as the PC draws it") ---

// A vertex of a mesh's strip: KH1's place (centimetres, y down), its colour (0x80 is 1), its place on its texture's
// region (0..1, past it repeated where the texture repeats), what it ends (0x1000 nothing, 2 a triangle turned).
struct RawVertex final {
    std::array<float, 3> position{};
    std::array<std::uint8_t, 4> color{};
    std::array<float, 2> uv{};
    std::uint32_t ends = 0;
};
// A texture of the .mvbl's table (TEX0 and CLAMP) and its HD picture: `-<hex>.dds` among the .img's remastered
// assets, or the .bin's (`in_bin`: a page past the .img's, sub_14019BB80); its region repeated along u or v.
struct RawTexture final {
    std::uint64_t tex0 = 0, clamp = 0;
    std::string picture;
    bool in_bin = false;
    bool repeat_u = false, repeat_v = false;
};
// A strip of one texture: its GS PRIM word (bit 6 blended, bit 5 fogged), its texture (an index into the table, -1
// when its TEX0 and CLAMP are none of it) and vertices.
struct RawItem final {
    std::uint32_t prim = 0;
    int texture = -1;
    std::vector<RawVertex> vertices;
};
// A mesh: drawn in the opaque pass (slot 0) or the blended one (1); its draw group (0..31, the area's mask's bit) and
// box (KH1's axes: x0 y0 z0 x1 y1 z1).
struct RawMesh final {
    int slot = 0;
    int group = 0;
    std::array<float, 6> box{};
    std::vector<RawItem> items;
};
struct RawRoom final {
    std::vector<RawTexture> textures;
    std::vector<RawMesh> meshes;
};
// `mvbl` the .bin's model entry's .mvbl, `img` and `bin` the room's files. Throws std::runtime_error when one is not
// what it should be.
RawRoom read_room(const std::uint8_t* mvbl, std::size_t mvbl_size, const std::uint8_t* img, std::size_t img_size,
                  const std::uint8_t* bin, std::size_t bin_size);
// A strip's triangles (indices into its vertices), each facing as the GS drew it.
std::vector<std::array<std::uint32_t, 3>> strip_triangles(const std::vector<RawVertex>& vertices);
// Whether the PC draws a room strip one-sided: a vertex's `ends` has bit 0 or 1 (sub_14019A020 sets the strip's bit
// 31, sub_140198B60 draws it under D3D12's CULL_MODE_FRONT), else both sides. The side kept is the one
// strip_triangles' corners turn counterclockwise about, upright (measured against the rooms' collision).
bool strip_one_sided(const std::vector<RawVertex>& vertices);
// A room's settings: the .img's block at its u32 +8 (sub_1401810D0 -> sub_140180D10). Fog (sub_14018CC10): F 255 at
// `fog_near`, then a / w + b, `fog_min` at `fog_far` (sub_1402A0760); `sky_turn` its second sky's turn about y, radians
// a frame (sub_140182190); `scroll` 16 (u, v) speeds, a texture's width a frame (sub_14018CC10).
struct RoomSettings final {
    float fog_near = 0.0F, fog_far = 0.0F;
    std::uint8_t fog_min = 255, fog_max = 255;
    std::array<std::uint8_t, 3> fog_color{};
    float sky_turn = 0.0F;
    std::array<std::array<float, 2>, 16> scroll{};
};
// Throws std::runtime_error when the block lies past the file's end.
RoomSettings read_settings(const std::uint8_t* img, std::size_t img_size);
// A group of a .gvbl (a sky): its picture's offset in the .bin (its HD picture `-<hex>.dds` among the .bin's assets),
// its strips' vertices, in KH1's place as the room's; drawn blended, in order.
struct RawSkyGroup final {
    std::uint32_t picture = 0;
    std::vector<RawVertex> vertices;
};
// Throws std::runtime_error when it is no .gvbl.
std::vector<RawSkyGroup> read_sky(const std::uint8_t* data, std::size_t size);
// The .bin's entries holding its skies (sub_140180AB0: drawn in this order), as `-<offset>.gvbl` assets.
constexpr std::array<std::size_t, 2> kSkyEntries{2, 3};
// The .bin's entry whose remastered asset is the room's .mvbl (the second: `-<its offset in hex>.mvbl`).
constexpr std::size_t kModelEntry = 1;

// `data` a room's .mvbl, `name` the room's (tw00_02), `pages` its .img's. Its meshes in KH1's units (centimetres)
// turned upright (x, -y, -z), drawn both sides; each mesh's texture its HD picture (found by `find`, written by
// `write_picture`), cut out by its alpha. Throws std::runtime_error when it is no .mvbl.
Room room_model(const std::uint8_t* data, std::size_t size, const std::string& name, const ImgPages& pages,
                const PictureFinder& find, const PictureSink& write_picture);

// `data` one of a room's .gvbl (its skies: the remaster's assets of the .bin's third and fourth entries): its meshes
// added to `room` under a sky node (drawn around the camera, behind everything), blended by their vertices' and
// pictures' alpha, in its order; each one's HD picture the .bin's asset named by the offset the mesh gives (found by
// `find` from that offset in hexadecimal, written by `write_picture` as sky_<offset>.png). Throws std::runtime_error
// when it is no .gvbl.
void add_sky(Room* room, const std::uint8_t* data, std::size_t size, const PictureFinder& find,
             const PictureSink& write_picture);

// A face of a room's collision (the .bin's entry of eight chained sections, sub_140180AB0's first): a triangle (a
// four-sided face given as two) in KH1's units turned upright (x, -y, -z), facing its normal; its flags word
// (sub_140195180: bit 0 off, bits 1-2 taken by no query, 4-7 its type, 9 passed by the default mover), its event
// trigger (+10) and group (+11).
struct CollisionFace final {
    std::array<std::array<float, 3>, 3> corners{};
    std::uint32_t flags = 0;
    std::uint8_t trigger = 0, group = 0;
};
std::vector<CollisionFace> read_collision(const std::uint8_t* data, std::size_t size);
// The same of the .bin's entry `entry` (its camera's: camera_collision_entry). Throws when it holds no collision.
std::vector<CollisionFace> read_collision(const std::uint8_t* data, std::size_t size, std::size_t entry);

// A collision as KH1's queries read it (sub_140190BF0, sub_140191AE0: nine (offset, size) sections), in the file's own
// axes (y down). Each face: its 3 or 4 vertices (+0, the fourth -1 when none), its normal (+8: an s16 normal x 2^-13,
// sub_1401907F0), its plane's w (+12: n.p + w = 0, sub_140190080), flags (+16), trigger and group (+10, +11). Each node:
// its box (min xyz, max xyz) and faces. The grid over x and z (section 0: +0/+8/+12 x's origin, step and cells, +32/
// +40/+44 z's) gives each cell's nodes (sections 5 and 7), cell z + x * z cells (sub_140190540).
struct CollisionSet final {
    struct Face final {
        std::array<std::int16_t, 4> corners{};
        std::array<float, 3> normal{};
        float w = 0.0F;
        std::uint32_t flags = 0;
        std::uint8_t trigger = 0, group = 0;
    };
    struct Node final {
        std::array<float, 6> box{};
        std::vector<std::uint16_t> faces;
    };
    std::vector<std::array<float, 3>> vertices;
    std::vector<Face> faces;
    std::vector<Node> nodes;
    std::array<float, 2> origin{}, step{};
    std::array<int, 2> cells{};
    std::vector<std::vector<std::uint16_t>> cell_nodes;
};
// The collision in the .bin's entry `entry`. Throws std::runtime_error when that entry holds none.
CollisionSet read_collision_set(const std::uint8_t* data, std::size_t size, std::size_t entry);
// The .bin's entries holding the room's collision (sub_140180AB0's first) and its camera's: the tenth when the .bin has
// it and it is not empty (sub_140180AB0, qword_142336BB8; sub_1401919D0 makes it the camera's queries'), else the first.
constexpr std::size_t kCollisionEntry = 0, kCameraCollisionEntry = 9;
// The colours a room gives what stands in it (its fifth entry, qword_142336BF0: sixteen of i32 r g b a, 0x80 one; the
// alpha its shadow's) and which of them a collision face's flags word names (sub_140191F40: bits 11 to 14).
constexpr std::size_t kGroundColourEntry = 4;
std::array<std::array<std::uint8_t, 4>, 16> read_ground_colours(const std::uint8_t* data, std::size_t size);
constexpr unsigned ground_colour(std::uint32_t flags) {
    return (flags >> 11) & 15U;
}
std::size_t camera_collision_entry(const std::uint8_t* data, std::size_t size);

// `data` a room's .bin: its floors and walls (its first entry of eight chained sections: vertices in the second,
// faces in the fourth), turned upright as the model is, as KH2's collision scene is made. Throws std::runtime_error
// when the .bin holds none.
Scene collision_scene(const std::uint8_t* data, std::size_t size, const std::string& name);

// --- A room's objects: its area's .ard (docs/FORMATS.md, "KH1's objects") ---

// An object a .ard's program places (its root entry 6 + program, that entry's first part: u32 count, 0x78-byte actors
// of which those whose id's byte 2 is 4 are objects, 9 objects that break, 5 pieces: sub_140290D60 places them alike): its kind (the root's
// first entry's; a piece's: its item, the root's second entry's), role (+84: 3 an object, 8 a chest), place
// (centimetres, y down), turn (radians) and size. A piece has no name: it is named `item<kind>`.
struct Actor final {
    std::string name;
    int kind = 0, role = 0;
    bool piece = false;
    std::array<float, 3> position{}, rotation{}, scale{};
};
// Throws std::runtime_error when the .ard has no such program or a part lies past its end.
std::vector<Actor> read_actors(const std::uint8_t* ard, std::size_t size, int program);
// A piece's model (the .ard's root entry 1, its item's part 0: a .bin of entries, the second the model as the room's
// skies are, sub_140182110): where it lies in the .ard (its remastered `-<hex>.gvbl` named by it). False when the item
// has none.
bool read_piece_model(const std::uint8_t* ard, std::size_t size, int item, std::uint32_t* out);
// A piece's own collision (its .bin's first entry: a room's faces after a header of five sections, the first its box;
// centimetres, y down, about its place), posed as pose_piece poses its model and then turned by `turn` (radians) about
// its place as `kh1_place` turns it, upright as read_collision's faces. Empty when it has none.
std::vector<CollisionFace> read_piece_collision(const std::uint8_t* ard, std::size_t size, const Actor& actor,
                                                float turn = 0.0F);
// A piece's groups (read_sky) posed where its actor stands: sized, turned and placed, the model in KH1's world (y down).
void pose_piece(std::vector<RawSkyGroup>& groups, const Actor& actor);

// A joint of an object's skeleton: its size, turn and place under its parent (-1 none).
struct Joint final {
    std::array<float, 3> scale{}, rotation{}, translation{};
    int parent = -1;
};
// An object kind's model: where its MOBJ's model lies in the .ard (its remastered `-<hex>.cvbl` named by it) and its
// skeleton (the model's u32 +0 joints, 48 bytes each from its u32 +4).
struct ObjectModel final {
    std::uint32_t model = 0;
    std::vector<Joint> joints;
};
// False when the kind has no MOBJ; throws std::runtime_error when its skeleton is not one.
bool read_object_model(const std::uint8_t* ard, std::size_t size, int kind, ObjectModel* out);
// A model file's (`.mdls`, KH1's characters' and the Doorknob's: its part 0 an MOBJ as a kind's; its remastered
// `-<hex>.cvbl` named by its offset in the file). False when its part 0 is no MOBJ.
bool read_mdls_model(const std::uint8_t* mdls, std::size_t size, ObjectModel* out);

// A strip of an object posed where its actor stands, as the PC exe draws its .cvbl (sub_1401DEBE0, sub_1401DD7F0):
// its picture's number (`-<model + 0x100 + texture>.dds` beside the .cvbl, sub_1401DC100), its GS PRIM word (bit 6
// blended) and vertices in KH1's place, colour 0x80.
struct ObjectStrip final {
    int texture = 0;
    std::uint32_t prim = 0;
    std::vector<RawVertex> vertices;
    std::vector<int> joints;  // each vertex's joint (-1: weighted over several)
};
struct PosedObject final {
    std::vector<ObjectStrip> strips;
    int skipped = 0;  // meshes of a kind not read (10)
};
// Throws std::runtime_error when the .cvbl is not one or names a joint the skeleton lacks. `joints` (row-major,
// p' = M p, a joint each) poses it in place of its actor's rest pose; each strip's `joints` names its vertices' joint.
using JointMatrix = std::array<float, 16>;
PosedObject pose_object(const std::uint8_t* cvbl, std::size_t size, const ObjectModel& model, const Actor& actor,
                        const std::vector<JointMatrix>* joints = nullptr);

// An object kind's motion: its MMTN (the kind's second part; sub_1401D6230, the motion table's offsets at +0x30, -1
// none), a motion's +4 frames, +0x10 twelve u32: joints, their flags, channels, channels of its helper nodes, keys,
// helpers (40 bytes: scale, i32 parent, turn, place), constants (u16 joint, u16 value, f32), as sub_140391C70 reads
// them. A channel: u16 joint (or helper), byte its value (1-3 size, 4-6 turn, 7-9 place) and modes before its first
// key (bits 4-5) and after its last (6-7), byte its keys, u16 its first; a key 16 bytes: u32 its time in 1/256 frame
// (high 24 bits) and kind (0 held, 1 straight, 2 Hermite), its value, tangents in and out (per 1/256 frame).
struct ObjectMotion final {
    struct Channel final {
        std::uint16_t target = 0;
        std::uint8_t modes = 0, count = 0;
        std::uint16_t first = 0;
    };
    struct Key final {
        std::int32_t time = 0;
        int kind = 0;
        float value = 0, in = 0, out = 0;
    };
    struct Helper final {
        std::array<float, 3> scale{}, rotation{}, translation{};
        int parent = -1;
    };
    struct Constant final {
        int joint = 0, value = 0;
        float to = 0;
    };
    std::uint32_t length = 0;  // frames
    std::vector<std::uint32_t> flags;
    std::vector<Channel> channels, helper_channels;
    std::vector<Key> keys;
    std::vector<Helper> helpers;
    std::vector<Constant> constants;
};
// False when the kind has no motion of that number; throws std::runtime_error when its MMTN is not one.
bool read_object_motion(const std::uint8_t* ard, std::size_t size, int kind, int motion, ObjectMotion* out);
// A `.mset`'s motion (its entry 0 an MMTN as a kind's; xa_aw_1090.mset, the Doorknob's), as read_object_motion.
bool read_mset_motion(const std::uint8_t* mset, std::size_t size, int motion, ObjectMotion* out);
// The object's joints where its actor stands at `frame` of the motion (sub_14038F550, sub_140391C70, sub_1403900B0),
// as pose_object takes them; KH1 plays motion 0 from the spawn, a frame each 60th of a second, over again at its end
// (sub_14029F0A0). Throws std::runtime_error for a joint it can't pose (aimed, IK or keeping its place).
std::vector<JointMatrix> object_joints(const ObjectModel& model, const Actor& actor, const ObjectMotion& motion,
                                       float frame);

// A room's effect started where its .bin places it (entries 6 and 8, the .dpx of entries 5 and 7's; sub_1401E1100):
// its group (the area's + 1 at load, sub_140192520), the directory id it names (+8 of a .dpx entry), its script key,
// and the place it starts at (the effect's own place, turn and size: KH1's centimetres, 0x10000 a turn) and colour.
struct EffectPlace final {
    int group = 0;
    std::uint32_t id = 0, key = 0;
    std::array<float, 3> place{}, scale{};
    std::array<std::int32_t, 3> turn{};
    std::array<float, 4> colour{};  // 1 as the effect is
};
// The places of a .bin entry (0 records when the entry is empty); throws std::runtime_error when it is not a list.
std::vector<EffectPlace> read_effect_places(const std::uint8_t* bin, std::size_t size, int entry);
constexpr int kEffectPlaceEntry = 6;        // entry 5's .dpx's places (sub_140180AB0)
constexpr int kScriptEffectPlaceEntry = 8;  // entry 7's .dpx's places, started by scripts (syscall 163)

}  // namespace khdays::assets::kh1
