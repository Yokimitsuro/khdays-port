// The room places editor's core: a room's KH2 settings and their pins, the pin finder, spreading places.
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

// An upright wall from (x0, z0) to (x1, z1), 3 high
RoomFace wall(double x0, double z0, double x1, double z1) {
    return quad({x0, 0, z0}, {x1, 0, z1}, {x1, 3, z1}, {x0, 3, z0});
}

// A square room 24 across with four square pillars, and the same walls as a map's, moved by `shift`
void square_room(std::array<double, 2> shift, RoomCollision* room, Kh2MapGeometry* map) {
    room->faces[kGround].push_back(quad({-12, 0, -12}, {12, 0, -12}, {12, 0, 12}, {-12, 0, 12}));
    std::vector<std::array<double, 4>> walls = {
        {-12, -12, 12, -12}, {12, -12, 12, 12}, {12, 12, -12, 12}, {-12, 12, -12, -12}};
    for (const double px : {-6.0, 6.0})
        for (const double pz : {-6.0, 6.0}) {
            walls.push_back({px - 1, pz - 1, px + 1, pz - 1});
            walls.push_back({px + 1, pz - 1, px + 1, pz + 1});
            walls.push_back({px + 1, pz + 1, px - 1, pz + 1});
            walls.push_back({px - 1, pz + 1, px - 1, pz - 1});
        }
    for (const auto& w : walls) {
        room->faces[kWall].push_back(wall(w[0], w[1], w[2], w[3]));
        const float x0 = static_cast<float>(w[0] + shift[0]), z0 = static_cast<float>(w[1] + shift[1]);
        const float x1 = static_cast<float>(w[2] + shift[0]), z1 = static_cast<float>(w[3] + shift[1]);
        map->walls.push_back({{{x0, 0, z0}, {x1, 0, z1}, {x1, 3, z1}}});
        map->walls.push_back({{{x0, 0, z0}, {x1, 3, z1}, {x0, 3, z0}}});
    }
    map->grounds.push_back({{{-30, 0, -30}, {30, 0, -30}, {30, 0, 30}}});
    map->grounds.push_back({{{-30, 0, -30}, {30, 0, 30}, {-30, 0, 30}}});
}

}  // namespace

TEST(a_rooms_kh2_settings_keep_every_line_but_the_pins_they_are_given) {
    Kh2RoomSettings s;
    std::string why;
    CHECK(parse_kh2_room_settings("# the alley\nmap kh2map/tt03.map\ngroups 7\nfit 0.833333 0 4.85 -0.04 11.85\n"
                                  "pin 1 2 3 4\n# a note between\npin 5 6 7 8\nwall 3 col_wall\n",
                                  &s, &why));
    CHECK(s.map == "kh2map/tt03.map" && s.groups == 7 && s.has_fit && s.pins.size() == 2);
    CHECK(std::fabs(s.fit.scale - 0.833333) < 1e-9 && std::fabs(s.fit.shift[2] - 11.85) < 1e-9);
    const std::string text = kh2_room_settings_with_pins(s, {{-1.5, 2.25, 3.125, -4.5}});
    CHECK(text == "# the alley\nmap kh2map/tt03.map\ngroups 7\nfit 0.833333 0 4.85 -0.04 11.85\n"
                  "pin -1.50 2.25 3.125 -4.500\n# a note between\nwall 3 col_wall\n");
    Kh2RoomSettings again;
    CHECK(parse_kh2_room_settings(text, &again, &why) && again.pins.size() == 1 && again.pins[0].map_x == 3.125);
    CHECK(!parse_kh2_room_settings("pin 1 2 3\n", &again, &why));  // says which line, how to write it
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

TEST(the_pin_finder_puts_a_room_on_a_map_its_fit_misses) {
    RoomCollision room;
    Kh2MapGeometry map;
    square_room({0.6, -0.3}, &room, &map);
    const Similarity fit;  // the fit alone: 0.6 and 0.3 off everywhere
    const PinFound found = find_pins(room, map, fit, {});
    CHECK(found.before_median > 0.2);
    CHECK(!found.pins.empty());
    CHECK(found.after_median < 0.05);
    CHECK(found.worst_stretch < 1.3);
    const PinFound again = measure_pins(room, map, fit, found.pins);
    CHECK(std::fabs(again.after_median - found.after_median) < 1e-9);
}
