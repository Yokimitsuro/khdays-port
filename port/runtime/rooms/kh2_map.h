// KINGDOM HEARTS II's maps drawn in place of Days's room models, read from the map itself as the game runs
// (docs/KH2_MAPS.md): a game model with settings `graphics/<file>/mdl/<model>.kh2map.txt` has the map it names drawn
// where the room's model would be -- its background culled by its own draw octree and groups as KH2 culls it, its
// skies around the camera -- as the port's own polygons, the room's material and matrices taken. Main thread.
#pragma once

#include <array>
#include <string>
#include <vector>

extern "C" {
#include "../../gfx/g3d.h"
#include "../../hal/hal.h" // u32
}

namespace khdays::kh2_map {

// Whether the game model at `file`@`offset` (its DS address's file) has map settings, read once: its draw is the
// map's (or, with `hide`, nothing). A model's settings that cannot be read are said once in the session log.
bool claims(const char *file, u32 offset);

// The map the room was drawn as this game frame or the last (kh1map/nm00_01.bin), "" none.
std::string drawn_map();

// The claimed draw begins: its matrices kept (the room's place, the camera, the projection). `ride`: how far the room
// model's own joint animation has played (0 to 1; -1 none), the settings' `ride_groups` and `ride_object` lines' clock.
void begin(const char *file, u32 offset, float ride = -1.0F);

// The texture the game's texture pattern animation shows on the claimed draw's model now (its eyes; "" none): a
// `kh1_eyes` line's face follows it.
void eyes(const std::string &texture);
// The claimed draw's model's joint animation now (its name, as the names give it, and its frame; frame < 0 none): a
// `kh1_follow` line's object is posed by it.
void clip(const std::string &name, float frame);

// A shape of the claimed draw, `material` the game's as it set it for that shape (and its texture matrix now): a
// `group` model's state read (closed or not); `list` where its list lies, from the model's start.
void shape(const KhdaysG3dMaterial &material, std::uint32_t list);

// The light colour of a model whose draw begins now (its matrices the game's), standing in a KH2 map drawn this game
// frame or the last, as KH2 lights what stands there: the map's colour (0x80 one, `rgb` each channel's factor) of
// the colour collision's face beneath it (docs/KH2_MAPS.md, "The colours and the fog"). False with no such map.
// `index` (if given) the colour's number, `at` (if given) where the model was taken to stand (the room's units).
// In a KH1 room the same with KH1's (its collision's faces and the room's sixteen colours, sub_1402998A0 and
// sub_140191F40; docs/KH2_MAPS.md, "Characters"): `index` kNoGroundUnder over no face, where KH1 keeps the last.
constexpr int kNoGroundUnder = 16;
bool light(float rgb[3], int *index = nullptr, float at[3] = nullptr);
// How far that colour moves toward a new one in a 60th of a second, each channel of 1: 16 of 128 in KH2
// (YS::OBJ::move_at_bg), 4 in KH1 (sub_1402A1320)
float light_step();
// Whether the map lit on colours effects too: KH2's does (ryj::PAX::MANAGER::set_bg_color), KH1's its actors alone (its
// table's readers: an actor's move, a motion's command and an event's; docs/KH1_REFERENCE.md, "Characters' colours")
bool lights_effects();

// Feet on a KH2 map drawn this game frame or the last (KH2's IKAdjust: dk::Octree::intersectLineIk, its ID_'s faces of
// the `ik` bit in the groups shown): the first point of the segment `from`-`to` (Days's world) on one into `hit`. False
// with no such map (the game's collision then) or none met.
bool ik_ray(const std::array<float, 3> &from, const std::array<float, 3> &to, std::array<float, 3> &hit);
// A step's effect on a KH2 map drawn this game frame or the last (KH2's YS::OBJ::footprint, docs/KH2_MAPS.md, "Steps"):
// its PAX's element for the ground under `body` and `action` (0-19 a foot's: even the left), on the floor under `foot`
// facing its `toes`; other actions, or no foot, at `body` facing `facing` (Days's world). False with none played.
bool step(int action, const std::array<float, 3> &body, const std::array<float, 3> *foot,
          const std::array<float, 3> *toes, const std::array<float, 3> &facing);
// The same of a KH1 room's water for `who`, each draw (docs/KH2_MAPS.md, "Steps in a KH1 room"): the splash as it comes
// down into it from the air (not `grounded`), and the rings about its `feet` (null: its place) while it stands `still`.
void wade(const void *who, const std::array<float, 3> &body, const std::array<std::array<float, 3>, 2> *feet,
          const std::array<float, 3> &facing, bool grounded, bool still);
// The eye of the camera a KH2 map was drawn with this game frame or the last (Days's world). False with none.
bool camera_eye(std::array<float, 3> &eye);

// It ends: the map drawn with the game's `material` (its attributes: alpha, polygon ID, fog), as begin() placed it.
void end(const KhdaysG3dMaterial &material);

// A `keep` line: the game's shapes it names (a shape's name; a prefix ending in *), how far each is shifted in the
// room (`shift <x> <y> <z>`, the room model's units: onto the map's surface it would be inside of) and, `box <x0> <y0>
// <z0> <x1> <y1> <z1>`, only its triangles wholly in that box of the room model (a part of a larger shape)
struct KeptShape {
    std::string name;
    std::array<float, 3> shift{};
    bool boxed = false;
    std::array<float, 6> box{};
    // `dark <full> <none>`: only the dark of its picture, solid at the first brightness (0..1), gone at the
    // second (a mark whose picture has the game's own floor about it)
    std::array<float, 2> dark{};
    // `tex <n>`: the map's own picture in place of its own; `tint <r> <g> <b>`: its vertex colours times these
    int texture = -1;
    std::array<float, 3> tint{1.0F, 1.0F, 1.0F};
    // `snap <d>`: its picture coordinates within d of a whole picture put on it (Days insets a block's edges by a
    // texel of its small picture, which cuts a larger picture's rim off)
    float snap = 0.0F;
    // `picture <file>`: a picture of the mods (a DDS) in place of its own (KH1's: kh1map/...); `lay <along> <up>
    // [<from> <to>]`: its upright faces' pictures laid anew, a picture every `along` along them (or that part of its
    // width, 0..1, one that tiles) and every `up` upwards, a top at each multiple of `up` (the Coliseum's platforms)
    std::string picture;
    std::array<float, 4> lay{};
    bool by_map() const // drawn by the map, as the map's own triangles are, not as the game draws it
    {
        return dark[1] > 0.0F || texture >= 0 || !picture.empty() || tint != std::array<float, 3>{1.0F, 1.0F, 1.0F};
    }
};
// The model at `file`@`offset`'s settings' `shift` (its own units and axes), while its `room` map is drawn: the game's
// model drawn moved by it. False when not (claims() reads the settings first).
bool object_shift(const char *file, u32 offset, std::array<float, 3> &shift);
// Whether that model's settings are `unfogged` and their `room` map is drawn: the game's model, which the map's fog
// leaves alone (KHDAYS_G3D_UNFOGGED). claims() reads the settings first.
bool object_unfogged(const char *file, u32 offset);
// That model's settings' `tint`, while their `room` map is drawn: the game's model in it, not the map's light, and taking
// shadows as the map does until object_tint_end. False when none. claims() reads the settings first.
bool object_tint(const char *file, u32 offset, std::array<float, 3> &tint);
void object_tint_end();
// That model's shape about to be drawn: the matrix (16 floats, as khdays_g3d_matrices') its current one is multiplied
// by to move it `shift` in the frame `base` (the position matrix as the model's draw began).
void object_shift_move(const float base[16], const std::array<float, 3> &shift, float out[16]);
// The model at `file`@`offset`'s map settings' `keep` lines (a hidden model's too): its shapes drawn as the game draws
// them, with the map. Empty when it keeps none or is no map's.
std::vector<KeptShape> kept_shapes(const char *file, u32 offset);
// A kept shape of the map being drawn (begun), `shift` its line's (the room model's units): the matrix (16 floats, as
// khdays_g3d_matrices') its current one is multiplied by to shift it in the room's frame. False when it is not
// shifted (drawn where the game has it).
bool kept_shape_move(const std::array<float, 3> &shift, float out[16]);

} // namespace khdays::kh2_map
