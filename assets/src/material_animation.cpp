// A DS model's visibility, material colour, texture SRT and texture pattern animations, read and sampled as
// NitroSystem's G3D does in the game (the functions named at each step, in the decompilation's libs/nns), and the
// texture matrices of the two ways the game makes them (docs/FORMATS.md, "Material animations").
#include "khdays/assets/material_animation.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <utility>

namespace khdays::assets {

namespace {

constexpr std::uint32_t kConstant = 0x20000000U;  // NNS_G3D_MATCANM_ELEM_CONST / _TEXSRTANM_ELEM_CONST
constexpr std::uint32_t kStep2 = 0x40000000U;
constexpr std::uint32_t kStep4 = 0x80000000U;
constexpr std::uint32_t kFx16 = 0x10000000U;  // a texture SRT track's values are 16 bits

struct Reader {
    const std::uint8_t* data;
    std::size_t size;
    std::uint32_t u8(std::size_t at) const {
        need(at, 1U);
        return data[at];
    }
    std::uint32_t u16(std::size_t at) const {
        need(at, 2U);
        return static_cast<std::uint32_t>(data[at] | data[at + 1U] << 8U);
    }
    std::uint32_t u32(std::size_t at) const {
        need(at, 4U);
        return static_cast<std::uint32_t>(data[at]) | static_cast<std::uint32_t>(data[at + 1U]) << 8U |
               static_cast<std::uint32_t>(data[at + 2U]) << 16U | static_cast<std::uint32_t>(data[at + 3U]) << 24U;
    }
    std::string name(std::size_t at) const {
        need(at, 16U);
        const auto* p = reinterpret_cast<const char*>(data + at);
        return std::string(p, strnlen(p, 16U));
    }
    void need(std::size_t at, std::size_t n) const {
        if (at > size || n > size - at)
            throw std::runtime_error("material animation data past its file");
    }
};

// A NitroSystem dictionary (NNSG3dResDict) at `at`: each entry's name and where its data starts.
std::vector<std::pair<std::string, std::size_t>> dictionary(const Reader& r, std::size_t at) {
    const std::uint32_t count = r.u8(at + 1U);
    const std::size_t entries = at + r.u16(at + 6U);
    const std::uint32_t unit = r.u16(entries);
    const std::size_t names = entries + r.u16(entries + 2U);
    std::vector<std::pair<std::string, std::size_t>> out;
    for (std::uint32_t i = 0; i < count; ++i)
        out.emplace_back(r.name(names + 16U * i), entries + 4U + static_cast<std::size_t>(unit) * i);
    return out;
}

// One element of an animation's data, 0 past it (a broken track draws as zero, not out of bounds).
std::int32_t element(const std::vector<std::uint8_t>& d, std::size_t at, unsigned bytes, bool is_signed) {
    if (at > d.size() || bytes > d.size() - at)
        return 0;
    std::uint32_t v = 0;
    for (unsigned i = 0; i < bytes; ++i)
        v |= static_cast<std::uint32_t>(d[at + i]) << (8U * i);
    if (is_signed && bytes < 4U && (v & (1U << (8U * bytes - 1U))) != 0U)
        v |= ~((1U << (8U * bytes)) - 1U);
    return static_cast<std::int32_t>(v);
}

// The frame's value of a stepped track, as the game's samplers find it (GetMatColAnmuAlphaValue_,
// func_01ff9fd4, GetTexSRTAnmVectorVal_, GetTexSRTAnmSinCosVal_ share the steps): every frame kept; or
// every second / fourth frame up to `last` (between them the middle, or three parts to one), each frame
// after it kept. `at(i)` reads the i-th value, `half(a, b)` and `quarter(near, far)` mix two.
template <class T, class At, class Half, class Quarter>
T stepped(std::uint32_t tag, std::uint32_t last, std::uint32_t frame, At at, Half half, Quarter quarter) {
    if ((tag & (kStep2 | kStep4)) == 0U)
        return at(frame);
    if ((tag & kStep2) != 0U) {
        if ((frame & 1U) == 0U)
            return at(frame >> 1U);
        if (frame > last)
            return at((last >> 1U) + 1U);
        return half(at(frame >> 1U), at((frame >> 1U) + 1U));
    }
    if ((frame & 3U) == 0U)
        return at(frame >> 2U);
    if (frame > last)
        return at((last >> 2U) + (frame & 3U));
    if ((frame & 1U) == 0U)
        return half(at(frame >> 2U), at((frame >> 2U) + 1U));
    // frame 1 of 4 is nearest the key before, frame 3 the key after
    const std::uint32_t before = frame >> 2U;
    return (frame & 2U) != 0U ? quarter(at(before + 1U), at(before)) : quarter(at(before), at(before + 1U));
}

std::int32_t half_int(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>((static_cast<std::int64_t>(a) + b) >> 1);
}
std::int32_t quarter_int(std::int32_t near, std::int32_t far) {
    return static_cast<std::int32_t>((static_cast<std::int64_t>(near) * 3 + far) >> 2);
}

// RGB555 mixed channel by channel (func_01ff9fd4): red and blue together, green apart.
std::int32_t half_colour(std::int32_t a, std::int32_t b) {
    return (((a & 0x7C1F) + (b & 0x7C1F)) >> 1 & 0x7C1F) | (((a & 0x03E0) + (b & 0x03E0)) >> 1 & 0x03E0);
}
std::int32_t quarter_colour(std::int32_t near, std::int32_t far) {
    const std::int32_t red_blue = (near & 0x7C1F) * 3 + (far & 0x7C1F);
    const std::int32_t green = (near & 0x03E0) * 3 + (far & 0x03E0);
    return (red_blue >> 2 & 0x7C1F) | (green >> 2 & 0x03E0);
}

std::uint32_t clamp_frame(int frame, int frames) {
    return static_cast<std::uint32_t>(std::clamp(frame, 0, std::max(0, frames - 1)));
}

float fx(std::int32_t v) {
    return static_cast<float>(v) / 4096.0F;
}

template <class A> int find_in(const A& a, const std::string& material) {
    const auto it = std::find(a.materials.begin(), a.materials.end(), material);
    return it == a.materials.end() ? -1 : static_cast<int>(it - a.materials.begin());
}

// An animation file's animations: (name, where it starts, where its block ends), checking its magic.
std::vector<std::tuple<std::string, std::size_t, std::size_t>> animations_of(const Reader& r, const char* category) {
    std::vector<std::tuple<std::string, std::size_t, std::size_t>> out;
    if (r.u16(4U) != 0xFEFFU)
        throw std::runtime_error("material animation file not little-endian");
    const std::uint32_t blocks = r.u16(0x0EU);
    for (std::uint32_t b = 0; b < blocks; ++b) {
        const std::size_t block = r.u32(0x10U + 4U * b);
        const std::size_t end = std::min(r.size, block + r.u32(block + 4U));
        for (const auto& [name, entry] : dictionary(r, block + 8U)) {
            const std::size_t at = block + r.u32(entry);
            r.need(at, 8U);
            if (std::memcmp(r.data + at, category, 4U) != 0)
                throw std::runtime_error("material animation " + name + " has another kind's header");
            out.emplace_back(name, at, std::max(end, at + 8U));
        }
    }
    return out;
}

}  // namespace

std::array<float, 6> texture_matrix(int mode, const TextureSrt& srt, float width, float height) {
    const float ss = srt.scale[0], st = srt.scale[1], sn = srt.sin, cs = srt.cos;
    const float ts = srt.translation[0], tt = srt.translation[1];
    const float hw = width > 0.0F ? height / width : 1.0F, wh = height > 0.0F ? width / height : 1.0F;
    if (mode == 0) {
        // texmtxCalc_flag_ (maya.c): T measured from the texture's bottom
        return {ss * cs,
                -st * sn * hw,
                ss * sn * wh,
                st * cs,
                (ss - ss * sn - ss * cs) * width * 0.5F - ss * ts * width,
                (st * sn - st * cs - st + 2.0F) * height * 0.5F + st * tt * height};
    }
    if (mode == 2) {
        // texmtxCalc_flag__2 (3dsmax.c): turned and scaled about the texture's middle
        const float p = -width * 0.5F - ts * width, q = -height * 0.5F + tt * height;
        return {ss * cs,
                st * sn * hw,
                -ss * sn * wh,
                st * cs,
                ss * cs * p - ss * sn * q + width * 0.5F,
                st * sn * p + st * cs * q + height * 0.5F};
    }
    return {1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F};
}

std::optional<bool> VisibilityAnimation::visible(int node, int frame) const {
    if (node < 0 || node >= nodes)
        return std::nullopt;
    const std::size_t at = static_cast<std::size_t>(clamp_frame(frame, frames)) * static_cast<std::size_t>(nodes) +
                           static_cast<std::size_t>(node);
    if (at / 32U >= bits.size())
        return std::nullopt;
    return (bits[at / 32U] >> (at % 32U) & 1U) != 0U;
}

int MaterialColourAnimation::find(const std::string& material) const {
    return find_in(*this, material);
}

MaterialColour MaterialColourAnimation::sample(std::size_t material, int frame) const {
    MaterialColour out;
    if (material >= tracks.size())
        return out;
    const std::uint32_t f = clamp_frame(frame, frames);
    const auto& t = tracks[material];
    // GetMatColAnm_: a constant in the tag's low half, else values from its offset; colours 16 bits, alpha 8
    const auto value = [&](std::uint32_t tag, bool alpha) {
        if ((tag & kConstant) != 0U)
            return static_cast<std::int32_t>(tag & 0xFFFFU);
        const std::size_t base = tag & 0xFFFFU;
        const std::uint32_t last = (tag >> 16U) & 0x1FFFU;
        if (alpha) {
            return stepped<std::int32_t>(
                tag, last, f, [&](std::uint32_t i) { return element(data, base + i, 1U, false); }, half_int,
                quarter_int);
        }
        return stepped<std::int32_t>(
            tag, last, f, [&](std::uint32_t i) { return element(data, base + 2U * i, 2U, false); }, half_colour,
            quarter_colour);
    };
    out.diffuse = static_cast<std::uint16_t>(value(t[0], false) & 0x7FFF);
    out.ambient = static_cast<std::uint16_t>(value(t[1], false) & 0x7FFF);
    out.specular = static_cast<std::uint16_t>(value(t[2], false) & 0x7FFF);
    out.emission = static_cast<std::uint16_t>(value(t[3], false) & 0x7FFF);
    out.alpha = static_cast<std::uint8_t>(value(t[4], true) & 0x1F);
    return out;
}

int TextureSrtAnimation::find(const std::string& material) const {
    return find_in(*this, material);
}

TextureSrt TextureSrtAnimation::sample(std::size_t material, int frame) const {
    TextureSrt out;
    if (material >= tracks.size())
        return out;
    const std::uint32_t f = clamp_frame(frame, frames);
    const auto& t = tracks[material];
    // GetTexSRTAnmVectorVal_: the tag's low half is the last stepped frame, the next word the constant
    // or the values' offset (16 or 32 bits each)
    const auto vector = [&](std::size_t k) {
        const std::uint32_t tag = t[k], word = t[k + 1U];
        if ((tag & kConstant) != 0U)
            return fx(static_cast<std::int32_t>(word));
        const unsigned bytes = (tag & kFx16) != 0U ? 2U : 4U;
        return fx(stepped<std::int32_t>(
            tag, tag & 0xFFFFU, f, [&](std::uint32_t i) { return element(data, word + bytes * i, bytes, true); },
            half_int, quarter_int));
    };
    // GetTexSRTAnmSinCosVal_: sine and cosine, 16 bits each, mixed apart
    const auto sin_cos = [&]() -> std::pair<std::int32_t, std::int32_t> {
        const std::uint32_t tag = t[4], word = t[5];
        const auto split = [](std::uint32_t w) {
            return std::pair<std::int32_t, std::int32_t>{static_cast<std::int16_t>(w & 0xFFFFU),
                                                         static_cast<std::int16_t>(w >> 16U)};
        };
        if ((tag & kConstant) != 0U)
            return split(word);
        using Pair = std::pair<std::int32_t, std::int32_t>;
        return stepped<Pair>(
            tag, tag & 0xFFFFU, f,
            [&](std::uint32_t i) {
                return Pair{element(data, word + 4U * i, 2U, true), element(data, word + 4U * i + 2U, 2U, true)};
            },
            [](Pair a, Pair b) { return Pair{half_int(a.first, b.first), half_int(a.second, b.second)}; },
            [](Pair a, Pair b) { return Pair{quarter_int(a.first, b.first), quarter_int(a.second, b.second)}; });
    };
    out.scale = {vector(0U), vector(2U)};
    const auto [s, c] = sin_cos();
    out.sin = fx(s);
    out.cos = fx(c);
    out.translation = {vector(6U), vector(8U)};
    return out;
}

int TexturePatternAnimation::find(const std::string& material) const {
    return find_in(*this, material);
}

std::pair<std::string, std::string> TexturePatternAnimation::sample(std::size_t material, int frame) const {
    if (material >= tracks.size() || tracks[material].keys.empty())
        return {};
    const auto& keys = tracks[material].keys;
    const int f = static_cast<int>(clamp_frame(frame, frames));
    // NNSi_G3dGetTexPatAnmFV: a first guess from the keys per frame, then back and on to the frame's key
    std::size_t i = std::min(keys.size() - 1U,
                             static_cast<std::size_t>(static_cast<std::uint32_t>(tracks[material].ratio * f) >> 12U));
    while (i > 0U && keys[i].frame >= f)
        --i;
    while (i + 1U < keys.size() && keys[i + 1U].frame <= f)
        ++i;
    const Key& k = keys[i];
    std::pair<std::string, std::string> out;
    if (k.texture >= 0 && static_cast<std::size_t>(k.texture) < textures.size())
        out.first = textures[static_cast<std::size_t>(k.texture)];
    if (k.palette != 255 && k.palette >= 0 && static_cast<std::size_t>(k.palette) < palettes.size())
        out.second = palettes[static_cast<std::size_t>(k.palette)];
    return out;
}

void load_material_animations(const std::uint8_t* data, std::size_t size, MaterialAnimations& out) {
    const Reader r{data, size};
    r.need(0U, 0x14U);
    const std::string_view magic(reinterpret_cast<const char*>(data), 4U);
    const auto copy = [&](std::size_t from, std::size_t to) {
        return std::vector<std::uint8_t>(data + from, data + std::min(to, size));
    };
    if (magic == "BVA0") {
        // NNSG3dResVisAnm: frames, nodes, size, then the bits
        for (const auto& [name, at, end] : animations_of(r, "V\0AV")) {
            VisibilityAnimation a;
            a.name = name;
            a.frames = static_cast<int>(r.u16(at + 4U));
            a.nodes = static_cast<int>(r.u16(at + 6U));
            const std::size_t words =
                (static_cast<std::size_t>(a.frames) * static_cast<std::size_t>(a.nodes) + 31U) / 32U;
            for (std::size_t w = 0; w < words; ++w)
                a.bits.push_back(r.u32(at + 0x0CU + 4U * w));
            out.visibility.push_back(std::move(a));
        }
    } else if (magic == "BMA0") {
        // NNSG3dResMatCAnm: frames, flag, then the materials' five tracks
        for (const auto& [name, at, end] : animations_of(r, "M\0AM")) {
            MaterialColourAnimation a;
            a.name = name;
            a.frames = static_cast<int>(r.u16(at + 4U));
            for (const auto& [material, entry] : dictionary(r, at + 8U)) {
                a.materials.push_back(material);
                std::array<std::uint32_t, 5> t{};
                for (std::size_t k = 0; k < t.size(); ++k)
                    t[k] = r.u32(entry + 4U * k);
                a.tracks.push_back(t);
            }
            a.data = copy(at, end);
            out.colour.push_back(std::move(a));
        }
    } else if (magic == "BTA0") {
        // NNSG3dResTexSRTAnm: frames, flag, its own texture matrix mode (unused: the model's is), then the
        // materials' five tag and value pairs
        for (const auto& [name, at, end] : animations_of(r, "M\0AT")) {
            TextureSrtAnimation a;
            a.name = name;
            a.frames = static_cast<int>(r.u16(at + 4U));
            for (const auto& [material, entry] : dictionary(r, at + 8U)) {
                a.materials.push_back(material);
                std::array<std::uint32_t, 10> t{};
                for (std::size_t k = 0; k < t.size(); ++k)
                    t[k] = r.u32(entry + 4U * k);
                a.tracks.push_back(t);
            }
            a.data = copy(at, end);
            out.srt.push_back(std::move(a));
        }
    } else if (magic == "BTP0") {
        // NNSG3dResTexPatAnm: frames, texture and palette counts and names, then per material its keys
        // (NNSG3dResDictTexPatAnmData: count, flag, keys per frame, offset; a key: frame, texture, palette)
        for (const auto& [name, at, end] : animations_of(r, "M\0PT")) {
            TexturePatternAnimation a;
            a.name = name;
            a.frames = static_cast<int>(r.u16(at + 4U));
            const std::uint32_t textures = r.u8(at + 6U), palettes = r.u8(at + 7U);
            for (std::uint32_t i = 0; i < textures; ++i)
                a.textures.push_back(r.name(at + r.u16(at + 8U) + 16U * i));
            for (std::uint32_t i = 0; i < palettes; ++i)
                a.palettes.push_back(r.name(at + r.u16(at + 0x0AU) + 16U * i));
            for (const auto& [material, entry] : dictionary(r, at + 0x0CU)) {
                a.materials.push_back(material);
                TexturePatternAnimation::Track t;
                const std::uint32_t count = r.u16(entry);
                t.ratio = static_cast<std::int16_t>(r.u16(entry + 4U));
                const std::size_t keys = at + r.u16(entry + 6U);
                for (std::uint32_t k = 0; k < count; ++k) {
                    t.keys.push_back({static_cast<int>(r.u16(keys + 4U * k)),
                                      static_cast<int>(r.u8(keys + 4U * k + 2U)),
                                      static_cast<int>(r.u8(keys + 4U * k + 3U))});
                }
                a.tracks.push_back(std::move(t));
            }
            out.pattern.push_back(std::move(a));
        }
    }
}

}  // namespace khdays::assets
