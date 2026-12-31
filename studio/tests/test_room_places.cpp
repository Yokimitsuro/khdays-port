// The room places editor's core: a room's KH2 settings, its frame and heights on the map, spreading places.
#include "test.h"

#include "core/rooms/kh2_room_move.h"
#include "core/rooms/room_places.h"

#include <cmath>

using namespace studio;

namespace {

constexpr std::int32_t kUnit = 4096;

RoomFace quad(std::array<double, 3> a, std::array<double, 3> b, std::array<double, 3> c, std::array<double, 3> d) {
    RoomFace f;
    f.corners = 4;
    const auto fx = [](const std::array<double, 3>& p) {
        return std::array<std::int32_t, 3>{static_cast<std::int32_t>(p[0] * kUnit),
                                           static_cast<std::int32_t>(p[1] * kUnit),
                                           static_cast<std::int32_t>(p[2] * kUnit)};
    };
    f.v = {fx(a), fx(b), fx(c), fx(d)};
    return f;
}

}  // namespace

TEST(a_rooms_kh2_settings_keep_every_line_and_take_a_map_frame_after_the_map) {
    Kh2RoomSettings s;
    std::string why;
    CHECK(parse_kh2_room_settings("# the alley\nmap kh2map/tt03.map\ngroups 7\nwall 3 col_wall\n", &s, &why));
    CHECK(s.map == "kh2map/tt03.map" && s.groups == 7 && !s.has_frame && !s.drawn_only);
    khdays::assets::days::MapFrame f;
    f.scale = {1.2, 1.2, 1.2};
    f.turn = {-90.0, 0.0, 0.0};
    f.shift = {4.85, -0.04, 11.85};
    const std::string text = kh2_room_settings_with_frame(s, f);
    CHECK(text.rfind("# the alley\nmap kh2map/tt03.map\n# map_frame", 0) == 0);
    CHECK(text.find("\ngroups 7\nwall 3 col_wall\n") != std::string::npos);
    Kh2RoomSettings again;
    CHECK(parse_kh2_room_settings(text, &again, &why) && again.has_frame);
    CHECK(kh2_room_frame(again).shift == f.shift && kh2_room_frame(again).turn == f.turn);
    // the line replaced where it is; a short one refused (saying which line, how to write it)
    CHECK(kh2_room_settings_with_frame(again, f) == text);
    CHECK(!parse_kh2_room_settings("map_frame 1 1\n", &again, &why));
}

TEST(a_drawn_maps_room_frame_is_undone_into_the_maps_place_in_the_room) {
    // a model's `room_frame` (the room onto the map: p' = scale Ry(turn) p + shift); the map put in the room by it
    // undone takes a room point, onto the map and back, to where it was
    Kh2RoomSettings s;
    std::string why;
    CHECK(parse_kh2_room_settings("map kh2map/tt08.map\nroom_frame 0.83 17.2 -7.2 0.4 2.5\n", &s, &why));
    CHECK(s.has_room_frame && !s.has_frame);
    const double t = 17.2 * 3.14159265358979323846 / 180.0;
    const std::array<double, 3> p{4.0, 1.5, -9.0};
    const std::array<double, 3> on_map{0.83 * (std::cos(t) * p[0] + std::sin(t) * p[2]) - 7.2, 0.83 * p[1] + 0.4,
                                       0.83 * (-std::sin(t) * p[0] + std::cos(t) * p[2]) + 2.5};
    const auto back = kh2_room_frame(s).apply(on_map);
    CHECK(std::fabs(back[0] - p[0]) < 1e-9 && std::fabs(back[1] - p[1]) < 1e-9 && std::fabs(back[2] - p[2]) < 1e-9);
}

TEST(a_rooms_places_stand_on_the_map_put_in_the_room_by_its_frame) {
    // the room's floor at 0; the map's at 0 in its own units, put 0.5 up and 3 east by its frame
    RoomCollision room;
    room.faces[kGround].push_back(quad({-12, 0, -12}, {12, 0, -12}, {12, 0, 12}, {-12, 0, 12}));
    Kh2MapGeometry map;
    map.grounds.push_back({{{-30, 0, -30}, {30, 0, -30}, {30, 0, 30}}});
    map.grounds.push_back({{{-30, 0, -30}, {30, 0, 30}, {-30, 0, 30}}});
    Kh2RoomSettings s;
    std::string why;
    CHECK(parse_kh2_room_settings("map kh2map/tt03.map\nmap_frame 1 1 1 0 0 0 3 0.5 0\n"
                                  "place 2 0 2 -1 0 2\n",
                                  &s, &why));
    const Kh2MapGeometry framed = framed_kh2_map(map, kh2_room_frame(s));
    CHECK(framed.grounds[0][1] == (std::array<float, 3>{33, 0.5f, -30}));
    const RoomMove m = kh2_room_move(s, room, framed);
    CHECK(m.grounded());
    const auto stands = m.apply({1, 1, 1});  // its place on the floor plan kept, 1 over the map's floor
    CHECK(stands[0] == 1 && stands[2] == 1 && std::fabs(stands[1] - 1.5) < 1e-6);
    CHECK(m.apply({2, 0, 2}) == (std::array<double, 3>{2, 0.5, 2}));  // a `place` framed as the map is
    // a map only drawn: the game's own places
    s.drawn_only = true;
    CHECK(!kh2_room_move(s, room, framed).grounded());
}

TEST(spreading_places_draws_them_to_their_middle_and_leaves_the_others) {
    std::vector<RoomPlace> places(3);
    places[0].at = {0, 1, 0};
    places[1].at = {4, 3, 0};
    places[2].at = {10, 0, 10};
    spread_places(places, {0, 1}, 0.5, false);
    CHECK(places[0].at == (std::array<double, 3>{1, 1, 0}) && places[1].at == (std::array<double, 3>{3, 3, 0}));
    CHECK(places[2].at == (std::array<double, 3>{10, 0, 10}));
    spread_places(places, {0, 1}, 2.0, true);  // heights too when asked
    CHECK(places[0].at == (std::array<double, 3>{0, 0, 0}) && places[1].at == (std::array<double, 3>{4, 4, 0}));
    CHECK(places[1].changed() && !places[2].changed() == false);
}
