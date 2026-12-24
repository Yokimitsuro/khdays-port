// A loaded map as the game draws it: the state its draw, its objects' and its characters' share. Main thread.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "map.h"

namespace khdays::kh2_map {

inline std::unordered_map<std::string, std::unique_ptr<Map>> maps; // by the game model's file@offset; null: none
inline Map *drawing = nullptr;                                     // whose draw has begun
inline unsigned map_frame = 0;                                     // the game frame a KH2 map was last drawn in
// the room model's matrix as the game gave it when the draw began, and the matrices the map is drawn with
inline Mat begun_game{};
inline Mat position{}, projection{};
// the map drawn last, for the light colours, and its room's units into the world (draw_to_world) as it was drawn
inline const Map *lit_map = nullptr;
inline Mat room_world{};

// draw.cpp
Mat draw_to_world();
void pose_packet(const Packet &p, const std::vector<Mat> &bones, bool mirrored, Packet &out);
bool kept_move(const std::array<float, 3> &shift, Mat &m);

// objects.cpp
void draw_prop(Map &map, const KhdaysG3dMaterial &material);

// kh1_room.cpp
void kh1_joints(const Kh1Playing &playing, double ticks, std::vector<kh2::Mat4> &out);

// pieces.cpp
void pose_ride_object(RideObject &o, float ticks);
std::pair<std::array<float, 3>, float> effect_place(const Map &map, const Kh1EffectStart &s);
std::array<float, 3> stretched_place(const Map &map, std::array<float, 3> p);

// characters.cpp: the map's collision under what stands in it
std::uint64_t cell_key(int x, int z);
int color_index_at(const Map &map, const std::array<float, 3> &p);
int standing_colour(const Map &map, const std::array<float, 3> &p);
int shadow_level_at(const float feet[3]);
float shadow_light_alpha_of(std::uintptr_t owner, const float feet[3]);

} // namespace khdays::kh2_map
