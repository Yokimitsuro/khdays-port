#pragma once

// KINGDOM HEARTS II's effects (PAX) read and played as KH2's own effect interpreter plays them (docs/FORMATS.md,
// "KH2's effects"): a PAX's 0x96 blocks -- each an effect: its emitter (layers of commands with keyed records),
// pictures, shapes, models and vertex lists -- and an instance that runs one at KH2's 60 ticks a second, opening,
// holding while it repeats and closing once told to stop, and gives what to draw each tick: triangles in clip
// space with their picture page, colour and the GS blend the game draws them with. Our own reading of the files
// and of the game's executable; no game data here.

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <vector>

namespace khdays::assets::kh2 {

using EffectMatrix = std::array<float, 16>; // row vectors: v . M, the translation in the last row

struct EffectCommand final {
    std::uint32_t code = 0;                       // the command (its descriptor's index: pppPoint is 0x28 ...)
    std::vector<std::vector<std::uint8_t>> keys;  // its keyed records, each starting with its frame (1/4096)
    std::array<std::int32_t, 4> slots{};          // the slots it uses in an object's memory (from its +0xa0)
};

struct EffectLayer final {
    std::int32_t start = 0, life = 0, loop_start = 0, loop_end = 0; // in 1/4096 frames; 0x70000000 = never
    std::uint16_t order = 0;                                         // the drawing order among the layers
    bool keep_scroll = false; // its loop made by the port (not KH2's own): its UV scrolls run on through it
    std::vector<EffectCommand> commands;
};

struct EffectPrimitive final {
    std::uint8_t kind = 0;                 // 0-2 triangles, 4-7 quads; 2, 6, 7 textured
    std::uint64_t tex0 = 0;                // the GS TEX0 of its packet (0 untextured)
    std::uint8_t corners = 3;              // 3 or 4 (a quad a strip: 0-1-2, 1-3-2)
    std::array<std::uint16_t, 4> vertex{}; // the model's vertices
    std::array<std::array<std::uint8_t, 4>, 4> colour{}; // RGBA each corner, 0x80 = 1
    std::array<std::array<float, 2>, 4> uv{};            // fractions of the page (textured kinds)
    std::array<std::uint16_t, 3> normal{};               // kind 1: each corner's in the model's normals
};

struct EffectModel final {
    std::uint8_t flags = 0, alpha = 0x44, fix = 0; // its header's flags, GS ALPHA_1 byte and FIX
    std::vector<std::array<float, 3>> vertices;
    // its normals (header +0xc, 4.12 fixed: x 1/4096, as pppSnoMdlDttNormDraw scales them), those kind 1 names
    std::vector<std::array<float, 3>> normals;
    std::vector<EffectPrimitive> primitives;
};

struct EffectShapeLayer final {
    std::array<std::array<float, 2>, 4> corners{}; // top-left, top-right, bottom-left, bottom-right (12.4 read)
    std::array<float, 4> rect{};                    // its part of the page: left, top, width, height (fractions)
    std::array<std::uint8_t, 4> colour{};           // 0x80 = 1
    std::uint8_t alpha = 0x44;                      // its GS ALPHA byte
};

struct EffectShapeFrame final {
    std::uint16_t wait = 0x200; // KH2 frames in 1/256
    bool loop = false;          // after the last, back to the first
    std::uint64_t tex0 = 0;
    std::vector<EffectShapeLayer> layers;
};

struct EffectShape final {
    std::vector<EffectShapeFrame> frames;
};

struct EffectVertexList final {
    std::uint32_t model = 0;
    std::vector<std::uint16_t> vertices;
};

struct EffectPicture final {
    std::uint16_t tbp = 0, cbp = 0, tbw = 0, psm = 0, x = 0, y = 0, w = 0, h = 0;
    std::vector<std::uint8_t> indices;                         // w x h, rows top to bottom
    std::array<std::array<std::uint8_t, 4>, 256> palette{};    // RGBA, alpha 0x80 = 1
    std::vector<std::uint8_t> rgba; // a direct-colour one's (PSMCT32): w x h RGBA, alpha 0x80 = 1; no indices
};

struct EffectEmitter final {
    std::int32_t length = 0; // in 1/4096 frames
    bool repeat = false;     // runs until stopped
    // its own place, turn (KH2's angles, 0x10000 a turn) and size under the place it is started at: its header's +0x80,
    // +0x90 and +0xa0 (pppSetMatrix's local matrix; e.g. Re:COM's EF2060 0, -90, 0: 90 cm up)
    std::array<float, 3> place{}, scale{1, 1, 1};
    std::array<std::int32_t, 3> turn{};
    std::vector<EffectLayer> layers;
};

struct EffectBlock final {
    std::vector<EffectEmitter> emitters;
    std::vector<EffectModel> models;
    std::vector<EffectShape> shapes;
    std::vector<EffectVertexList> vertex_lists;
    std::vector<EffectPicture> pictures;
};

// Every 0x96 block of a PAX (`PAX_` first), or of its 0x82 directory alone (KH1's and Re:Chain of Memories'
// .dpx); throws std::runtime_error naming what breaks the layout.
std::vector<EffectBlock> read_effect(const std::uint8_t *data, std::size_t size);
// A bare 0x96 block at `at` (effect/texcommon.dpd, KH2's resident pictures).
EffectBlock read_effect_block(const std::uint8_t *data, std::size_t size, std::size_t at);

// A PAX's elements: each the block, by its place in read_effect()'s list, and the emitter its 0x82 directory's
// 32-byte entry plays. A PAX with its header has one element per KH2 record, in their order (ryj::PAX::ELEM, the
// header's table at +0x10, 80 bytes each, as many as at +8), each on the entry whose number (+8) its +0 names, then
// the entries none names; a .dpx (no records) one per entry. A record gives the id KH2 starts it by (ryj::PAX::start), the bone it is
// bound to, its flags, its translate, rotate (radians) and scale on that bone, and with flag 0x10000 the two points the game gives it from the bones each frame
// (ryj::PAX::MANAGER::get_obj_data): point i on bone `point_bone[i]` at the bone's length times `point_ratio[i]`
// along its x, with `point_adjust` moved by `translate` (the first) and `rotate` (the second) turned as their bone.
struct EffectElement final {
    std::size_t block = 0;
    std::uint32_t emitter = 0;
    std::uint32_t number = 0;  // its directory entry's number (+8): what a KH1 room's effect places name
    // its entry's masks (+0x10, +0x14, +0x18), what KH1 finds a step's effect by (sub_1401DFFE0): the kinds of
    // ground, the events of motions and the characters it is for (0 in KH2's)
    std::uint32_t grounds = 0, events = 0;
    std::uint64_t characters = 0;
    bool has_record = false;
    std::uint16_t id = 0, bone = 0;
    // ryj::PAX::ELEM: Group +4 (a map's PAX starts a group's elements as the group is shown: ryj::PAX::start_group),
    // Category +8 (what ryj::PAX::search_id matches: a footprint's ground's bit and its action's, 32 + action, from
    // YS::OBJ::footprint), StartWait +0x14 (frames before it starts)
    std::uint8_t group = 0;
    std::uint64_t category = 0;
    float start_wait = 0.0F;
    std::uint32_t flags = 0;
    std::array<float, 3> translate{}, rotate{}, scale{1, 1, 1};
    std::array<std::uint16_t, 2> point_bone{};
    std::array<float, 2> point_ratio{};
    bool point_adjust = false;
};
std::vector<EffectElement> read_effect_elements(const std::uint8_t *data, std::size_t size);

// A TEX0's view of the pictures' pages (PSMT8, a page 128 x 64; PSMCT32, a page 64 x 32): width x height RGBA,
// alpha 0..255 (0x80 = 255).
struct EffectPage final {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};
EffectPage effect_page(const std::vector<const EffectPicture *> &pictures, std::uint64_t tex0);

struct EffectVertex final {
    float x = 0, y = 0, z = 0, w = 1; // clip space
    float u = 0, v = 0;               // the page, fractions (may run past 1: the page repeats)
    float r = 1, g = 1, b = 1, a = 1; // the GS's colour / 128 (1 = as the picture is; up to 2)
};

// A run of triangles drawn alike, in the order given (KH2's order: the layers', each model's far to near).
struct EffectDraw final {
    std::uint64_t tex0 = 0;      // 0: untextured
    std::uint8_t alpha = 0x44;   // the GS ALPHA byte: (A - B) * C / 128 + D
    bool depth_test = true;      // only nearer than what is drawn (TEST 0x7000d); false: always (0x3000d)
    bool depth_write = false;    // the ZBUF's ZMSK clear
    bool depth_only = false;     // TEST 0x72001: the depth alone, no colour
    // the picture is the screen behind it (KH2's frame buffer: pppKeMdlDtt, pppKeShpDtt, pppSnoMdlDttNorm), each
    // corner's u, v the place on the screen it shows (0..1 across the view, from the top left)
    bool screen = false;
    std::vector<EffectVertex> triangles;
    // Its identity from one tick to the next, for pictures drawn between two ticks (0: none; EffectInstance::tick
    // sets it): its object's, its command's, the particle's it is of and its place among that particle's draws. And
    // each triangle's own place in it (a model's primitive: a depth sort reorders them from tick to tick); empty:
    // their order.
    std::uint64_t key = 0;
    std::vector<std::uint32_t> triangle_keys;
    // Its instance's place in KH2's draw order (ryj::EFFECT::SortEffect 0x2b1018: far to near): the instance's draw
    // priority (pppRyjMngFlag's bDrawPriority: odd 1-11 first, even 2-12 last, pppIsDrawFirst / pppIsDrawLast) and
    // the w of the place it is played at (pppPartMngGetPos) in the camera's clip space, its distance.
    std::uint8_t priority = 0;
    float place_w = 0;
    // Its place in its instance's drawing (pppPartDraw 0x2aebf0): -1 sent at once, in the run's order; else its
    // bucket in the instance's ordering table, drawn after the run in op_otz_init's chain (0-15 the "before"
    // buckets, 16 + KH2's 256 far to near, 272-287 "after"), first in first out. `triangle_ot`: each triangle's
    // (a model's primitives, setOT); empty: `ot` for all. EffectInstance::tick hands the draws over in that order.
    std::int16_t ot = -1;
    std::vector<std::int16_t> triangle_ot;
};

// A point the game gives an effect (KINGDOM HEARTS II's list at 0x140b60268, as many as at 0x140b60264): its place
// and four bytes. pppRyjDrawShipolyBone reads the first two, a weapon's base and tip, for its swing's trail; the
// prizes' and users' spawners read them as where to start.
struct EffectPoint final {
    std::array<float, 3> place{};
    std::array<std::uint8_t, 4> bytes{};
};

// A matrix the game gives an effect (KINGDOM HEARTS II's list at 0x140b60270, as many as at 0x140b60278: the gummi
// ships' game's, Xemnas's): its rows (row vectors, its place the fourth); plain (KH2's last float 1.0) or the four
// bytes KH2 keeps there: an alpha (0: not drawn), a frame, one unused, a size x 10. pppRyjMegaBirthUserCtrl2 and 3
// draw at them.
struct EffectGameMatrix final {
    EffectMatrix matrix{};
    bool plain = true;
    std::array<std::uint8_t, 4> bytes{};
};

struct EffectCamera final {
    EffectMatrix world{}, view{}, projection{}; // the instance's place, the camera, the projection
    // How much of a lens flare's source is seen (0..1): a rectangle of half_x by half_y (view units) about `at`
    // (the view's space) facing the view, tested against what is drawn (pppKeLnsLpTOtFunc); `line` the flare line's
    // number (LS_50_KeLns_LpTCnt's, its +0x8c), the same each time it is tested. Empty: always seen.
    std::function<float(std::uint32_t line, const std::array<float, 3> &at, float half_x, float half_y)> seen;
};

// `draws` emptied, their storage kept for the draws ticks make next on this thread: a rain's thousands of draws a
// step made without allocating (the same draws as from an empty list)
void recycle_draws(std::vector<EffectDraw> &draws);

// One effect running. Not thread-safe; cheap to move.
class EffectInstance final {
public:
    // Plays the block's `emitter`; throws std::runtime_error if it uses a command or primitive not read.
    EffectInstance(std::shared_ptr<const EffectBlock> block, std::size_t emitter, std::uint32_t seed);
    ~EffectInstance();
    EffectInstance(EffectInstance &&) noexcept;
    EffectInstance &operator=(EffectInstance &&) noexcept;

    // One KH2 step (1/30 s: pppPartCalc steps once each two 60 Hz frames) with the camera given; `draws` gets what to draw when not null.
    void tick(const EffectCamera &camera, std::vector<EffectDraw> *draws);

    // The same for a stopped one (ryj::EFFECT::is_stop): drawn as it is with the camera given, nothing moved on.
    void hold(const EffectCamera &camera, std::vector<EffectDraw> *draws);
    // A repeating effect closes: its layers stop looping and it ends when its objects have.
    void stop();
    // Nothing born from now on (not KH2's: a Days model's effect cut short): no layer started, no child, no
    // particle; what lives runs out its life (a never-ending object while its particles do), then it is done.
    void stop_spawning();
    // Over at once (done), nothing more drawn: for one that failed.
    void end();
    // The points the game gives the effect (EffectPoint), kept until given again.
    void set_points(std::vector<EffectPoint> points);
    // The matrices the game gives the effect (EffectGameMatrix), kept until given again.
    void set_matrices(std::vector<EffectGameMatrix> matrices);
    // ... and both as the effect left them: KH2's list is the game's own memory, which its sprites write back -- a
    // frame moved on, a finished sprite's alpha 0 (the game then takes that slot again: Final Xemnas's lasers' hits)
    const std::vector<EffectPoint> &points() const;
    const std::vector<EffectGameMatrix> &matrices() const;
    // The instance's colour, 1 each by default (KINGDOM HEARTS II's pppMngSt::parCol, set by ryj::EFFECT::set_color
    // as COLOR / 128 and its alpha scaled by its fades): pppColor's colours are multiplied by it.
    void set_colour(const std::array<float, 4> &rgba);
    // bZcrct sprites (0xc9 with its +0xe) as KH2 takes them under its event patch (PS3 pppRyjDrawMegaBirth_0 with
    // g_EventPatch 1: ZcrctPos's z a depth bias alone): moved by ZcrctPos, its z toward the camera, as the KH2
    // enemies' rooms want them (Hades's flame before his hair). Off, ZcrctPos moves their depth alone (the rest).
    void set_event_depth(bool on);
    // KH1's file (.dpx): a one-sided model's front is clockwise on the screen, not counter-clockwise (its closed
    // one-sided models are wound so: nm00_01's pumpkin masks, drawn from the face side in KH1, the user's shots), and
    // its smoke about the camera (0xe5, pppRyjMegaBirthModelFilter) is drawn without the depth test
    void set_kh1(bool on);
    // How far its records pull their draws' depths off their places (ZcrctPos, pppKeZCrct's Pos), times k (1): an
    // effect drawn larger than its file's keeps its pull toward the camera in proportion (a Days model's `depth`), to
    // a quarter of its distance from the eye at most
    void set_depth_pull(float k);
    // Its pppDrawMatrixFront draws (0x71, facing the camera, the model's axes the screen's) drawn upright as
    // pppDrawMatrixWood's (0x73: the model's y the world's up, turned about it to the camera): not KH2's, for an
    // effect made for a fixed camera (Re:COM's) under one that turns.
    void set_upright(bool on);
    bool done() const;
    std::size_t objects() const;
    const EffectBlock &block() const;

private:
    // the draws from `from` on given the instance's place in KH2's draw order (EffectDraw::priority, place_w)
    void stamp(const EffectCamera &camera, std::vector<EffectDraw> *draws, std::size_t from) const;
    struct State;
    std::unique_ptr<State> state;
};

} // namespace khdays::assets::kh2
