#pragma once

// A DS model's other animations beside its joints' (NitroSystem's BVA0, BMA0, BTA0 and BTP0: a KAPH's
// members 1 to 4), sampled as the game's G3D samples them, and the texture matrix its materials and
// texture animations make (docs/FORMATS.md, "Material animations").

#include "khdays/assets/mesh.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace khdays::assets {

// The texture matrix of `srt` in a texture `width` x `height` texels, made the way `mode` (a model's
// texture_matrix_mode) makes it: 0 Maya (texmtxCalc_flag_), 2 3ds Max (texmtxCalc_flag__2); the
// identity for the others, which the game has none of. A texture coordinate (s, t) in texels becomes
// (m[0] s + m[2] t + m[4], m[1] s + m[3] t + m[5]).
std::array<float, 6> texture_matrix(int mode, const TextureSrt& srt, float width, float height);

// BVA0: each node shown or not at each frame (NNSi_G3dAnmCalcNsBva). visible() is empty for a node it
// does not hold.
struct VisibilityAnimation final {
    std::string name;
    int frames = 0;
    int nodes = 0;
    std::vector<std::uint32_t> bits;  // frame * nodes + node, from bit 0 of the first word
    std::optional<bool> visible(int node, int frame) const;
};

// A material's colours (RGB555) and polygon alpha (0..31).
struct MaterialColour final {
    std::uint16_t diffuse = 0x7FFFU;
    std::uint16_t ambient = 0x7FFFU;
    std::uint16_t specular = 0U;
    std::uint16_t emission = 0U;
    std::uint8_t alpha = 31U;
};

// BMA0: materials' colours and alpha at each frame (NNSi_G3dAnmCalcNsBma).
struct MaterialColourAnimation final {
    std::string name;
    int frames = 0;
    std::vector<std::string> materials;                // the materials it moves, by name
    std::vector<std::array<std::uint32_t, 5>> tracks;  // per material: diffuse, ambient, specular, emission, alpha
    std::vector<std::uint8_t> data;                    // the animation from its header (where tracks point)
    int find(const std::string& material) const;       // -1 when it does not move that material
    MaterialColour sample(std::size_t material, int frame) const;
};

// BTA0: materials' texture scale, rotation and translation at each frame (NNSi_G3dAnmCalcNsBta).
struct TextureSrtAnimation final {
    std::string name;
    int frames = 0;
    std::vector<std::string> materials;
    std::vector<std::array<std::uint32_t, 10>> tracks;  // per material: scale S, T, rotation, translation S, T
    std::vector<std::uint8_t> data;                     // (each track a tag and its value or data offset)
    int find(const std::string& material) const;
    TextureSrt sample(std::size_t material, int frame) const;
};

// BTP0: the texture and palette each material shows at each frame (NNSi_G3dAnmCalcNsBtp).
struct TexturePatternAnimation final {
    struct Key final {
        int frame = 0;
        int texture = 0;
        int palette = 255;  // 255: the material keeps its palette
    };
    struct Track final {
        std::int32_t ratio = 0;  // keys per frame (fx16), where the search for a frame's key starts
        std::vector<Key> keys;
    };
    std::string name;
    int frames = 0;
    std::vector<std::string> materials;
    std::vector<Track> tracks;
    std::vector<std::string> textures, palettes;
    int find(const std::string& material) const;
    // The texture and palette names at `frame` (the palette empty when it keeps its own).
    std::pair<std::string, std::string> sample(std::size_t material, int frame) const;
};

struct MaterialAnimations final {
    std::vector<VisibilityAnimation> visibility;
    std::vector<MaterialColourAnimation> colour;
    std::vector<TextureSrtAnimation> srt;
    std::vector<TexturePatternAnimation> pattern;
    bool empty() const {
        return visibility.empty() && colour.empty() && srt.empty() && pattern.empty();
    }
};

// Every animation of a BVA0, BMA0, BTA0 or BTP0 file of `size` bytes (by its magic) added to `out`;
// another file adds nothing. Throws std::runtime_error on malformed data.
void load_material_animations(const std::uint8_t* data, std::size_t size, MaterialAnimations& out);

}  // namespace khdays::assets
