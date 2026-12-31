// A map's loading, step by step (load.cpp runs them in their order). What each does is told where it is defined.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "map.h"

#include "khdays/assets/mesh.h"

extern "C" {
#include "../../mods/texture_levels.h" // KhdaysTextureBlocks
}

namespace khdays::kh2_map {

// load.cpp
void load(Map &map);
std::string key_of(const char *file, u32 offset); // a game model's key in `maps`

// settings.cpp; null when the model `name` has none
std::unique_ptr<Map> read_settings(const std::string &name);
// by map file, the groups a `group` model stands for, in any room
inline std::unordered_map<std::string, std::array<bool, 64>> group_linked;

// pictures.cpp: the mods' files, the pictures, and a KH2 model's packets
std::filesystem::path u8(const std::string &path);
std::vector<std::uint8_t> read_mod_file(const std::string &relative, std::string &path_out);
int register_picture(const std::string &key, const khdays::assets::DecodedTexture &picture, int vertex_alpha,
                     bool mark = false);
int register_levels(const std::string &key, const KhdaysTextureBlocks *levels, int vertex_alpha, bool mark = false);
void read_map_picture(const char *found, const KhdaysTextureBlocks *&levels, khdays::assets::DecodedTexture &texture);
bool read_glares(const std::string &stem, std::unordered_map<int, int> &glare);
std::vector<Packet> make_packets(const std::vector<std::uint8_t> &data, const kh2::MapFile &file,
                                 const kh2::MapPart &part, const std::string &pictures, std::string &report,
                                 std::size_t number = 0, const std::unordered_map<int, int> *glare = nullptr,
                                 const std::vector<const MapPiece *> &wanted = {});
void add_kh1_strips(const std::vector<khdays::assets::kh1::RawVertex> &vertices, Packet &packet, bool two_sided = true);

// kh1_room.cpp: KINGDOM HEARTS FINAL MIX's rooms
//
// A room's model (`file`, its .bin `bin`): a packet of each strip list, an entry of each mesh (its group)
struct Kh1Model final {
    std::vector<Packet> packets;
    std::vector<int> packet_group;
    std::vector<kh2::DrawOctreeEntry> entries;
    khdays::assets::kh1::RoomSettings settings;
    int missing = 0; // pictures not found
};
Kh1Model kh1_model(const std::string &file, const std::vector<std::uint8_t> &bin);
void load_kh1(Map &map, const std::vector<std::uint8_t> &bin, std::vector<int> &packet_group, std::string &report);
void load_kh1_objects(Map &map, std::vector<int> &packet_group, std::uint32_t &alpha_triangles, std::string &report);
const MapPiece *part_holding(const Map &map, const std::array<float, 3> &p);
std::array<float, 3> moved_place(const Map &map, std::array<float, 3> p);

// pieces.cpp: what stands in the map (its pieces, copies of other maps' parts, the ride's objects)
void load_pieces(Map &map, const std::vector<std::uint8_t> &data, const kh2::MapFile &file, const std::string &stem,
                 std::string &report);
std::vector<Packet> model_packets(const std::string &file, const std::vector<std::uint8_t> &data, std::string &report,
                                  const std::vector<const MapPiece *> &wanted);
void load_copies(Map &map, std::string &report);
void load_ride_object(RideObject &o, std::string &report);

// faces.cpp: the settings' changes to faces and parts, before the stretches (cut_holes: after them)
void repaint(Map &map, const std::vector<int> &packet_group, std::string &report);
void take_out_hidden(Map &map, std::string &report);
void mark_shots(Map &map, std::string &report);
void copy_laid(Map &map, std::vector<int> &packet_group, std::string &report);
void shut_holes(Map &map, std::string &report);
void lay_backs(Map &map, std::string &report);
void move_parts(Map &map, std::string &report);
void cut_holes(Map &map, std::string &report);
void move_piece(const MapPiece &piece, std::vector<Triangle> &triangles);
std::vector<Triangle> take_piece(const MapPiece &piece, const Packet &packet);

// stretch.cpp: the map drawn out along its axes
void stretch_background(Map &map, std::string &report, const std::vector<int> &packet_group);
void stretch_face(const Map &map, kh2::CollisionFace &f);

// laid_light.cpp: the light of what is laid or copied, taken from the surface it is put on
//
// A triangle's corners, colours and plane
struct LitFace final {
    std::array<std::array<float, 3>, 3> place{};
    std::array<std::array<float, 4>, 3> colour{};
    std::array<float, 3> normal{};
    float offset = 0.0F;
};
LitFace lit_face(const std::array<Corner, 3> &cs);
void light_from(const std::vector<LitFace> &faces, const LitFace &own, Corner &c);
void light_laid(const Map &map, std::size_t before, std::vector<Triangle> &kept);

// still_pictures.cpp: `stretch_still` parts, whose pictures stay in their place and size
//
// A `stretch_still` part's triangles as they were, binned by kStillCell on x, y and z: where a corner comes to lie, the
// picture that was there (its own estimate kept where none of them lies)
struct StillSource final {
    struct Face final {
        std::array<std::array<float, 5>, 3> c{};
        std::array<float, 3> normal{};
        float offset = 0.0F;
        std::size_t drop = 0;
    };
    std::vector<Face> faces;
    std::unordered_map<std::int64_t, std::vector<std::uint32_t>> cells;
};
// `stretch_still`: where its triangles have their pictures before anything moves them, and their pictures put there
// after
struct StillPictures final {
    std::vector<PicturePlace> places;
    std::vector<StillSource> sources; // (a `by_corner` place's, its `source`)
};
StillPictures still_pictures(Map &map);
void put_pictures_back(Map &map, const StillPictures &still);

// ground.cpp: the ground, the paving and the settings' own faces
int carried_on(const Map &map, const Packet &p);
int listed_ways(const Map &map, const Packet &p);
void add_faces(Map &map, std::string &report);
void add_floors(Map &map, std::string &report);
void lay_ground(Map &map, std::string &report);
void lay_mesh(Map &map, std::string &report);
void lay_paving(Map &map, std::string &report);
void seat_named(Map &map, std::string &report);

// game_shapes.cpp: the game's own shapes and objects drawn with the map
//
// Another game's rocks for `wear` and `skin` by file, each read once a load
using Rocks = std::map<std::string, khdays::assets::DecodedTexture>;
void load_game_shapes(Map &map, std::string &report);
void load_marks(Map &map, const char *game_file, u32 offset);
void load_prop(Map &map, const char *game_file, u32 offset);
void find_hung(Map &map, const char *game_file, u32 offset);
bool wear_picture(const Map &map, const std::string &name, Rocks &rocks, khdays::assets::DecodedTexture &picture);

// characters.cpp: collision faces put in every square of the map's floor plan their corners touch
void bin_faces(const std::vector<kh2::CollisionFace> &faces,
               std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> &cells);

} // namespace khdays::kh2_map
