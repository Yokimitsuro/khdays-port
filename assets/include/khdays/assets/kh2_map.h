#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "khdays/assets/kh2_bar.h"
#include "khdays/assets/texture.h"  // DecodedTexture

// KINGDOM HEARTS II FINAL MIX's maps (map/<world><nn>.map in the player's
// KINGDOM HEARTS HD 1.5+2.5 ReMIX copy), read for the studio's KH2 rooms: the
// BAR archive and its entries, texture containers, map and object models, piece
// placements and motions, collision and radar pictures. Written from public
// descriptions of the formats and the files themselves; every reader throws
// std::runtime_error naming what it could not read.
namespace khdays::assets::kh2 {

// Entry types in a map's BAR.
inline constexpr std::uint32_t kEntryModel = 0x04;            // MAP, SK0, SK1, BOB
inline constexpr std::uint32_t kEntryCollision = 0x06;        // ID_<w>: where characters walk (COCT)
inline constexpr std::uint32_t kEntryTextures = 0x07;         // the model of the same name's textures
inline constexpr std::uint32_t kEntryRadar = 0x0a;            // rada: the room's top view (TIM2)
inline constexpr std::uint32_t kEntryPlacements = 0x15;       // out: where each piece (BOB) stands
inline constexpr std::uint32_t kEntryMotions = 0x1e;          // low 16 bits: a piece's motions (a BAR)
inline constexpr std::uint32_t kEntryMotion = 0x09;           // in a motion BAR: one motion
inline constexpr std::uint32_t kEntryDrawOctree = 0x05;       // DOCT: the background's draw entries and their boxes
inline constexpr std::uint32_t kEntryCameraCollision = 0x0b;  // CH_<w>: what the camera stops at (COCT)
inline constexpr std::uint32_t kEntryMapColor = 0x0e;         // the background colour, the light colours, the fog
inline constexpr std::uint32_t kEntryColorCollision = 0x0f;   // COL_: which light colour lights what stands there
inline constexpr std::uint32_t kEntryPax = 0x12;              // the map's own effects (a PAX)

// --- Textures ---

// One texture of a container (a GS info): its GS registers TEX0 (size) and
// CLAMP (wrap modes and region). Wrap modes are the GS's: 0 repeat, 1 clamp,
// 2 region clamp (texels MIN..MAX), 3 region repeat (u = (u & MIN) | MAX).
struct GsTexture final {
    int width = 0;
    int height = 0;
    int wrap_u = 0;
    int wrap_v = 0;
    int min_u = 0;
    int max_u = 0;
    int min_v = 0;
    int max_v = 0;
    // The part of the texture in use, in texels: what its HD picture covers.
    int region_x = 0;
    int region_y = 0;
    int region_width = 0;
    int region_height = 0;
};

// Texture coordinates over the whole texture (as the models store them) moved
// into the used region's own 0..1, the HD picture's.
std::array<float, 2> region_uv(const GsTexture& texture, float u, float v);

// UVSC: a scroll speed by its index (the model's groups name the index).
struct UvScroll final {
    std::uint32_t index = 0;
    float u = 0.0F;  // as stored: 2^31 = a texture's width per game frame (not yet checked in motion)
    float v = 0.0F;
};

// One step of a texture animation's frame table.
struct TextureFrame final {
    enum class Kind { Sprite, Base, Jump, Stop };
    Kind kind = Kind::Sprite;
    int jump = 0;        // Jump: steps to move (negative: back)
    int min_length = 0;  // game frames; a length between min and max is drawn at random
    int max_length = 0;
    int sprite = 0;
};

// TEXA: sprites drawn over part of a texture in turn (blinking lights, eyes). Laid out as KH2's PS3 build
// reads it (kn::TEXAnmWork::getSequenceNo, set, play, getPixelData): u16 target at +2, layers +4, bits per
// pixel +6, first and last slot id +8 and +10, animation count +12, sprite count +14, x (low 12 bits) +16,
// y +18, width +20, height +22; offsets of the slot table +24, the animation table +28, the sprites' pixels +32;
// the default animation +36.
struct TextureAnimation final {
    int target = 0;  // GS info index in the container
    int sprite_count = 0;
    int x = 0;  // where the sprites go in the texture, texels
    int y = 0;
    int width = 0;
    int height = 0;
    int default_animation = 0;
    std::vector<std::vector<TextureFrame>> animations;
    int hd_sheet = -1;  // its sprites' HD sheet, numbered within the container (see TextureContainer)
    // the animation a slot id picks (ids first_slot + k, -1 none): what a motion's range or an event names
    // (kn::ModelObj::setTexanm); an id outside the table is not this animation's
    int first_slot = 0;
    std::vector<int> slot_animation;
    int bits_per_pixel = 8;      // the sprites' pixels: indices into the target's palette
    std::size_t sprites_at = 0;  // where the sprites' pixels start in the file (0: none)
};

struct TextureContainer final {
    std::vector<GsTexture> textures;
    std::vector<UvScroll> scrolls;
    std::vector<TextureAnimation> animations;
    // The HD pictures (-N.dds) of a map run through its containers in BAR order:
    // each GS info, followed by one sprite sheet per TEXA aimed at it. Here,
    // within this container: GS info i is hd_pictures[i]; hd_count in all.
    std::vector<int> hd_pictures;
    int hd_count = 0;
};

TextureContainer read_textures(const std::uint8_t* data, std::size_t size, std::size_t at);

// Where each container of the texture entry at `entry` starts: the entry itself, or, for one that holds several
// (u32 0xFFFFFFFF, u32 their count, then each one's offset from the entry: Hades's B_HE030_CLSM, the Thresholder's
// B_BB100), each of them in order. Throws std::runtime_error when the list runs past the file.
std::vector<std::size_t> texture_containers(const std::uint8_t* data, std::size_t size, std::size_t entry);

// A container's pictures in a model of the GS's memory, uploaded once as its packets send them, on first need. The
// data must outlive this. Both throw std::runtime_error naming what they cannot decode.
class TexturePictures final {
public:
    TexturePictures(const std::uint8_t* data, std::size_t size, std::size_t at);
    ~TexturePictures();

    // GS info `index` decoded to RGBA (its whole TW x TH, PS2 alpha widened). 8-bit textures only.
    DecodedTexture picture(std::size_t index);
    // TEXA `animation`'s sprites decoded to RGBA (width x height each) through the palette of the GS info it is drawn
    // over, as KH2 uploads them into that texture (kn::TEXAnmWork::getPixelData). 8-bit sprites only.
    std::vector<std::vector<std::uint8_t>> sprites(const TextureAnimation& animation);

private:
    struct Memory;
    Memory& memory();
    const std::uint8_t* data_;
    std::size_t size_, at_;
    std::unique_ptr<Memory> memory_;
};

// TIM2 pictures (radar): 4-bit, 8-bit (palette in the PS2's order) or 32-bit;
// PS2 alpha (0x80 = opaque) widened to 0..255.
std::vector<DecodedTexture> read_tim2(const std::uint8_t* data, std::size_t size, std::size_t at);

// --- Models ---

// One bone's share of a blended vertex: the vertex in that bone's space, scaled
// by its weight, and the weight in w (the bone's matrix times this, summed over
// the shares, places the vertex).
struct Influence final {
    int bone = 0;
    std::array<float, 4> position{};
};

struct Vertex final {
    std::array<float, 3> position{};                            // KH2 units; object models: in its bone's space
    std::array<float, 2> uv{};                                  // over the whole texture, as stored
    std::array<std::uint8_t, 4> color{0x80, 0x80, 0x80, 0x80};  // as stored: 0x80 = 1.0
    int bone = 0;
    // A vertex blended from several bones (characters), up to seven; empty
    // for one of a single bone. `position` and `bone` are then its first's.
    std::vector<Influence> influences;
    // A map model's specular packet's (Group::specular): its normal, model space (unit). Zero otherwise.
    std::array<float, 3> normal{};
};

struct Triangle final {
    std::array<Vertex, 3> corners{};
    bool two_sided = false;  // a strip vertex flag 0x00 (cloth seen from both sides)
};

// A map model's DMA chain or an object model's subpart: one texture.
struct Group final {
    int texture = 0;  // GS info index in the model's container
    bool transparent = false;
    bool light = false;          // an object's light added over the model (its chain's flag 0x400000)
    std::uint8_t uv_option = 0;  // as stored: bits 1-5 the UVSC index + 1 (0 none), bit 6 added, bit 7 taken away
    // A map model's chain with the specular bit (its row's u16 +6 bit 0; kn::createVBSubSub keys it) whose packets
    // carry their strip vertices' normals (a fifth header row: count, address; V3-32, as kn::mergeVB skips them):
    // the PS2's reflection, its picture placed by the normals seen from the camera (docs/KH2_MAPS.md, "Specular").
    bool specular = false;
    // Object models: the subpart's attribute word as stored (kn::ModelSKLRAWAttribute):
    // bit 1 translucent, bits 16-20 its drawing priority, bit 27 additive.
    std::uint32_t attribute = 0;
    std::vector<Triangle> triangles;

    std::optional<int> scroll_index() const;
};

struct Bone final {
    int parent = -1;
    bool no_envelope = false;  // +0xC bit 0 (PS3 kn::Model::getParentEnvelope skips such a bone)
    std::array<float, 3> scale{1.0F, 1.0F, 1.0F};
    float length = 0.0F;              // the scale's w: the bone's own length along its x (kn::ModelHRC)
    std::array<float, 3> rotation{};  // radians, x y z
    std::array<float, 3> translation{};
};

struct Model final {
    int kind = 0;  // 2 map model (background, sky), 3 object model (piece)
    // kn::ModelHeader::subtype (+4): 1 sets an object's solid groups' alpha test (kn::VU1Draw::getGsTEST, 0x117464)
    int subtype = 0;
    std::vector<Group> groups;
    std::vector<Bone> bones;
};

Model read_model(const std::uint8_t* data, std::size_t size, std::size_t at);

// --- Pieces ---

// A row of the placement table (u32 8, u32 length, 0x68-byte rows), in KH2's
// world axes (y down, z back: the model's are (x, -y, -z)). A piece hidden until
// an event stands at y 1,000,000.
struct Placement final {
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};  // radians
    std::array<float, 3> scale{1.0F, 1.0F, 1.0F};
    int piece = 0;    // which BOB, in BAR order
    int motion = -1;  // which of its motions it plays; -1 none
    // (dk::ObjEntry::create, dk::BgObj::BgObj:) +40 its group (made while the map's group is shown), +48 where its
    // motion starts (dk::Motion::start at twice it), +52 its flags: 1 a spot ("BGOBJ SPOT"), 2 lit by the colour of
    // the colour collision under its place ("BGOBJ COLOR ON")
    int group = 0;
    std::uint32_t motion_offset = 0;
    std::uint32_t flags = 0;
};

std::vector<Placement> read_placements(const std::uint8_t* data, std::size_t size, std::size_t at);

struct MotionKey final {
    float time = 0.0F;  // motion frames (at the motion's fps)
    float value = 0.0F;
    int interpolation = 0;  // 0 constant, 1 linear, 2 Hermite
    float tangent_in = 0.0F;
    float tangent_out = 0.0F;
};

// A joint's channel over time: channels 0-2 scale, 3-5 rotation (radians), 6-8
// translation, x y z each. Cycle types before/after the keys: 0 hold the end key,
// 1 offset, 2 repeat, 3 zero.
struct MotionCurve final {
    int joint = 0;
    int channel = 0;
    int pre = 0;
    int post = 0;
    std::vector<MotionKey> keys;
};

struct PoseValue final {
    int joint = 0;
    int channel = 0;
    float value = 0.0F;
};

// An interpolated motion (the only kind seen in pieces: F-curves, no
// constraints or expressions), in KH2's world axes like the placements.
struct PieceMotion final {
    float start = 0.0F;  // motion frames
    float end = 0.0F;
    float fps = 0.0F;
    float loop_from = 0.0F;  // where it continues after the end
    std::vector<PoseValue> pose;
    std::vector<MotionCurve> curves;
    bool has_constraints = false;  // not played; reported
};

// The motions of a piece's motion BAR, in its order (empty entries skipped).
std::vector<PieceMotion> read_motions(const std::uint8_t* data, std::size_t size, std::size_t at);
float evaluate(const MotionCurve& curve, float time);

// --- Collision ---

// A face of a COCT collision, its corners in the model's axes (the COCT stores
// (x, -y, -z)), quads split in two.
struct CollisionFace final {
    std::array<std::array<float, 3>, 3> corners{};
    std::uint32_t surface = 0;  // the COCT's surface flags
    // The face record's first two bytes (dk::Octree::getOnPolygonInfo): in COL_ the light colour it gives what
    // stands on it (MapColor::on_colors, under 16), and its floor level; in ID_ the first is its ground kind
    // (CollPolygon::m_ground, OnPolygonInfo::OnGround: dk::DbgGround's GROUND_NULL 0, STONE 1 ... DEEPWATER 14 ...).
    std::uint8_t color = 0;
    std::uint8_t level = 0;
    // The group of its run of faces (the 20-byte run table at header +32: a box, its first and end face at +12 and
    // +14, shown +16, group +17; dk::OctCollFile::setVisibleGroup): the map's groups turn collision on and off too.
    std::uint8_t group = 0;
};

// A surface word's fields (`dk::ATTR_BIT`, read from the PS3 build): its kind in the low four bits (KIND_NULL 0,
// FLOOR 1, WALL 2, DUMMY0 3, STEP 4, WATER 5), then whom it stops (the faces a test reads, `setSelectMask`).
constexpr std::uint32_t kSurfaceKind = 0xFU;
constexpr std::uint32_t kSurfaceWall = 2U;
constexpr std::uint32_t kSurfaceStep = 4U;
constexpr std::uint32_t kSurfaceIk = 0x200U;      // what feet stand on (dk::Octree::intersectLineIk's mask)
constexpr std::uint32_t kSurfaceDangle = 0x400U;  // a ledge one hangs from (dk::OctCollFile::getDanglePoint's)
constexpr std::uint32_t kStopsPlayer = 0x10U;
constexpr std::uint32_t kStopsEnemy = 0x20U;
constexpr std::uint32_t kStopsFlyingEnemy = 0x40U;
constexpr std::uint32_t kStopsAttack = 0x80U;

std::vector<CollisionFace> read_collision(const std::uint8_t* data, std::size_t size, std::size_t at);

// --- The map ---

// A model and its textures: the background (MAP), a sky (SK0, SK1) or a piece (BOB).
struct MapPart final {
    std::string name;
    std::size_t model_entry = 0;  // indices into MapFile::entries
    std::size_t texture_entry = 0;
    std::optional<std::size_t> motion_entry;  // pieces that move
    int first_hd_picture = 0;                 // its container's first -N.dds
};

struct MapFile final {
    std::vector<BarEntry> entries;
    std::vector<MapPart> parts;  // BAR order: the background first
    std::optional<std::size_t> placements;
    std::optional<std::size_t> collision;  // ID_
    std::vector<std::size_t> radar;
    int hd_pictures = 0;  // the -N.dds the parts' textures take
    // the first entry of each of these types (kEntry...), when the map has one
    std::optional<std::size_t> draw_octree, camera_collision, map_color, color_collision, pax;
};

MapFile read_map(const std::uint8_t* data, std::size_t size);

// --- The background's draw entries (DOCT, PS3 dk::OctDrawFile) ---

// A box: its least corner, then its greatest (dk::Aabbox), in KH2's world axes (a model vertex's (x, -y, -z); seen:
// tt08's 53,373 corners all in their entries' boxes so, most outside them unflipped).
using Box = std::array<float, 6>;

// A node of the tree: up to eight children (-1 none), its box, and the draw entries it holds (first .. end).
struct DrawOctreeNode final {
    std::array<int, 8> children{-1, -1, -1, -1, -1, -1, -1, -1};
    Box box{};
    int first_entry = 0;
    int end_entry = 0;
};

// A draw entry (dk::DrawModelInfo, 28 bytes: +0 shown, +1 group, +2 floor level, +4 its box): the background's
// packets (its chains, in read_model's group order) it draws, from the model's group table
// (kn::ModelBG::setDisplayFlag: per entry an offset to the packets' indices, ending at a negative one).
struct DrawOctreeEntry final {
    int group = 0;  // 0..63: shown while the map's groups have it (dk::Map::setVisibleGroup)
    int floor = 0;
    Box box{};
    std::vector<int> packets;
};

struct DrawOctree final {
    std::vector<DrawOctreeNode> nodes;  // the root first
    std::vector<DrawOctreeEntry> entries;
};

// The octree at `doct_at` (its header "DOCT", version 2: words 5 and 6 the nodes' offset and size, 48 bytes each;
// 7 and 8 the entries', 28 bytes each) and the packets of each entry from the background model at `model_at` (its
// BAR entry: the header at +0x90, its group count u16 at +0x16 and table at +0x18). A model without the table (its
// count 0) gives each entry no packet. Throws std::runtime_error when either cannot be read.
DrawOctree read_draw_octree(const std::uint8_t* data, std::size_t size, std::size_t doct_at, std::size_t model_at);

// --- The map's colours (entry type 0x0e, PS3 dk::MapColor, 88 bytes) ---

using Rgba = std::array<std::uint8_t, 4>;  // as stored: 0x80 = 1.0

struct MapColor final {
    Rgba background{};                 // +0
    std::array<Rgba, 16> on_colors{};  // +4: the light colours COL_'s faces pick (dk::MapColor::setOnColorTable)
    Rgba fog_color{};                  // +0x44 (dk::Fog)
    float fog_near = 0.0F, fog_far = 0.0F, fog_min = 0.0F, fog_max = 255.0F;
    // KH2 draws no fog when min is 0, max 255 and the colour 0x80 grey (dk::MapColor::setup); a max of 0 is 255
    bool fog_on() const;
};

MapColor read_map_color(const std::uint8_t* data, std::size_t size, std::size_t at);

}  // namespace khdays::assets::kh2
