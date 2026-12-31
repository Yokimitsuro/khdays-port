// What the port's KH2 effects share (kh2_corridors.h, kh2_effects.h): a PAX the mods have under kh2fx/ with KH2's
// resident pictures (kh2fx/texcommon.dpd) and the HD pages of both as the port's textures, the matrices a model's
// draw starts with, KH2's ticks run for the game's frames, the triangles drawn as effect polygons, and the 3D list's
// close heard by each (docs/RUNTIME_MAP.md, "The Dark Corridors"; docs/KH2_MODELS.md, "KH2 effects"). Main thread.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "khdays/assets/kh2_effect.h"

namespace khdays::kh2_fx {

namespace kh2 = khdays::assets::kh2;
using Matrix = kh2::EffectMatrix; // row vectors, as the port's float matrices lie (g3d.h khdays_g3d_matrices)

Matrix multiply(const Matrix &a, const Matrix &b); // a, then b
Matrix inverse_affine(const Matrix &m);            // a 3x3 and a translation (the last row)
bool near_identity(const Matrix &m);

// Where an effect is drawn: the model's space to the view, and the view to the clip space.
struct Place final {
    Matrix view{}, projection{};
};

// The matrices as a model's draw starts (after the 3D engine's Flush; after FlushP the camera and the place taken
// back out of the projection, g3d.h khdays_g3d_base).
Place place_now();

// KH2 steps an effect 30 times a second (pppPartCalc: once each 2.0 of ppvFrameTime, dk::Vsync::s_frameTime 1.0 a
// 60 Hz frame); the game's frames are 1, 2 or 3 V-blanks (game_link.h). Its steps a game's frame, and the whole steps
// `frames` of them make with the part step `owed` carries (the part left in it).
double steps_per_frame();
unsigned steps_for(unsigned frames, double &owed, double rate = 1.0);

// A mod's file (from the mods' root), empty with `why` when no mod has it or it cannot be read.
std::vector<std::uint8_t> read_mod_file(const char *relative, std::string &why);

// A PAX of the mods (`relative`, kh2fx/<file>: a PAX, or a BAR whose entry of type 0x12 is one) with the pictures
// KH2 keeps resident (kh2fx/texcommon.dpd), and their HD pages kh2fx/<stem>/-<n>.dds -- the stem the file's name
// up to its first dot; one a page, in the order of a block's pictures' pages (their tbp, ascending). A Re:Chain of
// Memories .dpx (recomfx/<file>) plays with that game's resident pictures, recomfx/texcommon.dpd, and a KINGDOM
// HEARTS one (kh1fx/<file>) with KH1's, kh1fx/texcommon.dpd (common_file()).
std::string common_file(const std::string &relative);
class Effects final {
public:
    // Null, `why` saying what is missing or broken; `log` names who reads it in the session log.
    // `page_offset`: its HD pages numbered after that many others (a map's PAX: after the map's models' pictures, in
    // the same folder, kh2map/<name>/).
    static std::unique_ptr<Effects> load(const std::string &relative, const char *log, std::string &why,
                                         int page_offset = 0);

    const std::string &relative() const
    {
        return relative_;
    }
    const std::vector<std::shared_ptr<const kh2::EffectBlock>> &blocks() const
    {
        return blocks_;
    }
    const std::vector<kh2::EffectElement> &elements() const
    {
        return elements_;
    }

    // A draw's picture in `block`: its TEX0's view of the block's and the resident pages as a texture of the port's;
    // the HD picture of its page when `hd` and the mod has one of the same view, one of its pictures in that palette
    // (kh2_effects_fit.h hd_numbers); `grey`: its texels made grey (a coloured effect's, grey_texels); -1 none.
    int page(std::size_t block, std::uint64_t tex0, bool hd, bool trace, bool grey = false);

private:
    std::string relative_, stem_, log_, common_file_;
    int page_offset_ = 0;
    std::vector<std::shared_ptr<const kh2::EffectBlock>> blocks_;
    std::vector<kh2::EffectElement> elements_;
    kh2::EffectBlock common_;
    // (block, TEX0, HD | grey << 1) -> texture
    std::map<std::pair<std::size_t, std::pair<std::uint64_t, int>>, int> pages_;
    std::vector<std::unique_ptr<std::vector<std::uint8_t>>> texels_; // theirs: textures.h keeps them, never copied
};

// An effect's run against the game's frames: as many KH2 ticks as the game's frames since the last (none in the
// same frame: its last draws again), what to draw from the last tick into `draws`.
struct Clock final {
    unsigned frame = 0;
    bool started = false;
    double owed = 0.0; // a part step carried
    unsigned skip = 0; // steps run undrawn at the first advance (`skip`)
    float rate = 1.0F; // its steps this many times as fast (`rate`)
    // `cull`: out of view (its last drawn tick's box, `low` to `high` in the camera's world space, off the view's
    // sides or behind the eye) it runs undrawn, drawn again each kRedrawn steps to keep the box current
    bool cull = false, bounded = false;
    std::array<float, 3> low{}, high{};
    unsigned undrawn = 0; // steps run undrawn since it was last drawn
};
// One step; an effect that fails in it (a damaged file) is over, said once.
void tick(kh2::EffectInstance &fx, const kh2::EffectCamera &camera, std::vector<kh2::EffectDraw> *draws);
void advance(kh2::EffectInstance &fx, Clock &clock, const kh2::EffectCamera &camera,
             std::vector<kh2::EffectDraw> &draws);

// `draws` (of `block` of `effects`) as effect polygons of the 3D list being built: their clip space times `units`
// (Days's units a KH2 unit: what the effect's camera divided them by), their pages as textures. `colour` (not null):
// the effect coloured as a `colour` line says, its pages grey and its vertex colours grey times the colour;
// `opacity` times each vertex's alpha.
void submit(Effects &effects, std::size_t block, const std::vector<kh2::EffectDraw> &draws, float units, bool trace,
            const std::array<float, 3> *colour = nullptr, float opacity = 1.0F);

// KHDAYS_PROFILE: `sent` triangles handed to the 3D list by `who` (a PAX, a KH2 map's pass) and `left_out` off the
// view; each 60 game frames the log says them a frame, the most first
void count_sent(const char *who, unsigned sent, unsigned left_out);

// `hook` runs as each 3D list closes (khdays_g3d_add_swap_hook), after those added before it.
void on_list_closing(void (*hook)());

} // namespace khdays::kh2_fx
