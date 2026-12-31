// The maps' files and pictures from the mods, and a KH2 model made into packets.
#include "loading.h"
#include "map.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "khdays/assets/dds.h"

extern "C" {
#include "../../../gfx/mips.h"
#include "../../core/rom.h"
#include "../../core/session_log.h"
#include "../../mods/texture_levels.h"
#include "../../mods/textures.h"
}

namespace khdays::kh2_map {

namespace {

constexpr float kScrollUnit = 268435456.0F; // UVSC: 2^28 the used region a KH2 tick (kn::UVScrollWork)

} // namespace

// A UTF-8 path (the mods' finder's) as the file system's (model_parts.h u8)
std::filesystem::path u8(const std::string &path)
{
    return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

std::vector<std::uint8_t> read_mod_file(const std::string &relative, std::string &path_out)
{
    char path[512];
    if (!khdays_mods_find(relative.c_str(), path, static_cast<int>(sizeof(path))))
        return {};
    path_out = path;
    std::ifstream in(u8(path), std::ios::binary);
    return {(std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()};
}

// A picture of the map registered as a texture the port draws (textures.h), its smaller copies made. The PC's HD
// pictures hold full-range alpha (tt08's: every opaque one 255 throughout, not the PS2's 0x80), so a texel's alpha is
// used as it is (the PS3 build's setTextureAlphaDoubleEnable is for PS2-range pictures). For the opaque pass its
// texels then solid or gone as KH2's alpha test there leaves them (TEST 0x5010d: As greater than 16 of 128, As the
// texel's / 255 times the vertices' `vertex_alpha`); for the alpha pass (`vertex_alpha` 0) blended.
// -1 when it cannot be had.
// `mark` (KH2's glare 3: kn::send_BG_KICK marks the texels whose HD alpha is over 0x80): those texels drawn take the
// alpha 255, the others drawn 254 at most (as solid), for the glow's shader (g3d_polygon.hlsli glow_at).
int register_picture(const std::string &key, const khdays::assets::DecodedTexture &picture, int vertex_alpha, bool mark)
{
    if (const int known = khdays_textures_known(key.c_str()); known >= 0)
        return known;
    const auto w = static_cast<std::uint32_t>(picture.width), h = static_cast<std::uint32_t>(picture.height);
    const std::size_t bytes = picture.rgba.size();
    auto *texels = static_cast<std::uint8_t *>(std::malloc(bytes + std::size_t{khdays_mips_words(w, h)} * 4U));
    if (texels == nullptr)
        return -1;
    std::memcpy(texels, picture.rgba.data(), bytes);
    for (std::size_t i = 3; i < bytes; i += 4) {
        const int raw = texels[i];
        int a = vertex_alpha <= 0 ? raw : raw * vertex_alpha > 16 * 255 ? 255 : 0;
        if (mark)
            a = raw > 0x80 ? (a > 0 ? 255 : 0) : std::min(a, 254);
        texels[i] = static_cast<std::uint8_t>(a);
    }
    // kept for as long as the port runs: the renderer reads it from any thread
    const int id = khdays_textures_add_info(
        key.c_str(), picture.width, picture.height, reinterpret_cast<const std::uint32_t *>(texels),
        KHDAYS_REPLACEMENT_ON_DEMAND | KHDAYS_REPLACEMENT_SMALLER | KHDAYS_REPLACEMENT_KH2);
    if (id < 0) {
        std::free(texels);
        return -1;
    }
    khdays_mips_make(texels, w, h, texels + bytes);
    return id;
}

// The same for a picture kept as its file holds it, on the card (texture_levels.h): its levels its file's alone
// (KH2's), KH2's alpha test made there with `vertex_alpha` (g3d_atlas.hlsli atlas_passes), one copy on the card
// for every vertex alpha and mark.
int register_levels(const std::string &key, const KhdaysTextureBlocks *levels, int vertex_alpha, bool mark)
{
    return khdays_textures_add_blocks(key.c_str(), levels, 0,
                                      static_cast<std::uint32_t>(std::clamp(vertex_alpha, 0, 255)) |
                                          (mark ? KHDAYS_KEY_GLARE : 0u));
}

// A map's HD picture at `found` (khdays_mods_find's): kept as its file holds it where it can be (`levels`), else
// read as RGBA (`texture`); throws when it cannot be read.
void read_map_picture(const char *found, const KhdaysTextureBlocks *&levels, khdays::assets::DecodedTexture &texture)
{
    levels = khdays_texture_levels_dds(found, nullptr, 0);
    if (levels == nullptr)
        texture = khdays::assets::read_dds(u8(found));
}

// Each HD picture's glare of the map at `stem` (collection_archive.py's assets.txt: `-<n>.dds <word>`, bits 29-30);
// false when it is not there
bool read_glares(const std::string &stem, std::unordered_map<int, int> &glare)
{
    std::string path;
    const auto listing = read_mod_file(stem + "/assets.txt", path);
    std::istringstream lines(std::string(listing.begin(), listing.end()));
    std::string name, word;
    while (lines >> name >> word)
        if (name.size() > 5 && name[0] == '-')
            glare[std::atoi(name.c_str() + 1)] = static_cast<int>((std::strtoul(word.c_str(), nullptr, 16) >> 29) & 3U);
    return !listing.empty();
}

// A model of the map (the background or a sky) made into packets: its triangles at the room's size, each
// packet's picture by its texture's HD picture (-N.dds beside the map, in a folder of its name up to its first dot).
// `wanted`: the groups of those with a triangle that may reach a part's box alone (the others' pictures not read)
std::vector<Packet> make_packets(const std::vector<std::uint8_t> &data, const kh2::MapFile &file,
                                 const kh2::MapPart &part, const std::string &pictures, std::string &report,
                                 std::size_t number, const std::unordered_map<int, int> *glare,
                                 const std::vector<const MapPiece *> &wanted)
{
    // a piece (an object model): its corners left in their bones' space and KH2's units, posed each frame; its
    // groups translucent or added by their attribute (kn::ModelSKLRAWAttribute bits 1 and 27)
    const bool piece = part.name == "BOB";
    const auto model = kh2::read_model(data.data(), data.size(), file.entries[part.model_entry].offset);
    const auto textures = kh2::read_textures(data.data(), data.size(), file.entries[part.texture_entry].offset);
    struct Picture final {
        khdays::assets::DecodedTexture texture;
        const KhdaysTextureBlocks *levels = nullptr; // (kept as its file holds it: texture_levels.h)
        bool loaded = false;
        int glare = 1;                    // its HD picture's (the map's assets.txt; 1 when not said: none)
        std::unordered_map<int, int> ids; // by register_picture's vertex alpha (0 the alpha pass's)
    };
    std::unordered_map<int, Picture> by_texture;
    int missing = 0;
    std::uint32_t alpha_triangles = 0;
    std::vector<Packet> packets;
    packets.reserve(model.groups.size());
    const auto reaches = [](const kh2::Group &group, const MapPiece &piece_wanted) {
        return piece_wanted.takes(group.texture) &&
               std::any_of(group.triangles.begin(), group.triangles.end(), [&](const kh2::Triangle &t) {
                   for (std::size_t a = 0; a < 3; ++a) {
                       const auto v = [&](std::size_t c) { return t.corners[c].position[a] * kDaysPerKh2; };
                       if (std::max({v(0), v(1), v(2)}) < piece_wanted.box[a] ||
                           std::min({v(0), v(1), v(2)}) > piece_wanted.box[a + 3])
                           return false;
                   }
                   return true;
               });
    };
    for (const kh2::Group &group : model.groups) {
        if (!wanted.empty() &&
            std::none_of(wanted.begin(), wanted.end(), [&](const MapPiece *w) { return reaches(group, *w); }))
            continue;
        Packet packet;
        packet.alpha = piece ? (group.attribute & 0x2u) != 0 || (group.attribute & 0x8000000u) != 0 : group.transparent;
        packet.part = piece ? static_cast<int>((group.attribute >> 6) & 31u) : -1;
        packet.gs_alpha = piece                            ? ((group.attribute & 0x8000000u) != 0 ? 0x48u : 0x44u)
                          : (group.uv_option & 0x40u) != 0 ? 0x48u
                          : (group.uv_option & 0x80u) != 0 ? 0x42u
                                                           : 0x44u;
        if (packet.alpha) {
            packet.first = alpha_triangles;
            alpha_triangles += static_cast<std::uint32_t>(group.triangles.size());
        }
        // the opaque pass's alpha test takes the vertices' alpha in (one in all of a packet's on tt08): the least
        int vertex_alpha = 255;
        for (const kh2::Triangle &t : group.triangles)
            for (const kh2::Vertex &v : t.corners)
                vertex_alpha = std::min<int>(vertex_alpha, v.color[3]);
        const int picture_key = packet.alpha ? 0 : std::max(1, vertex_alpha);
        const bool known = group.texture >= 0 && static_cast<std::size_t>(group.texture) < textures.textures.size();
        const kh2::GsTexture *gs = known ? &textures.textures[static_cast<std::size_t>(group.texture)] : nullptr;
        if (gs != nullptr) {
            Picture &pic = by_texture[group.texture];
            if (!pic.loaded) {
                pic.loaded = true;
                const int hd = part.first_hd_picture + textures.hd_pictures[static_cast<std::size_t>(group.texture)];
                if (glare != nullptr)
                    if (const auto g = glare->find(hd); g != glare->end())
                        pic.glare = g->second;
                std::string path;
                char found[512];
                const std::string relative = pictures + "/-" + std::to_string(hd) + ".dds";
                try {
                    if (!khdays_mods_find(relative.c_str(), found, static_cast<int>(sizeof(found))))
                        throw std::runtime_error("no mod has it");
                    read_map_picture(found, pic.levels, pic.texture);
                } catch (const std::exception &e) {
                    ++missing;
                    khdays_log("kh2 map: %s: %s (%s); its packets drawn in their vertex colours", part.name.c_str(),
                               relative.c_str(), e.what());
                    pic.texture = {};
                }
            }
            if (pic.levels != nullptr || pic.texture.width > 0) {
                const auto [slot, added] = pic.ids.try_emplace(picture_key, -1);
                const std::string name = pictures + "/-" + std::to_string(group.texture) + "@" + part.name +
                                         std::to_string(number) + "#" + std::to_string(picture_key) +
                                         (pic.glare == 3 ? "g" : "");
                if (added)
                    slot->second = pic.levels != nullptr
                                       ? register_levels(name, pic.levels, picture_key, pic.glare == 3)
                                       : register_picture(name, pic.texture, picture_key, pic.glare == 3);
                packet.replacement = slot->second;
                packet.glow = pic.glare == 2 ? KHDAYS_G3D_GLOW : pic.glare == 3 ? KHDAYS_G3D_GLOW_TEXELS : 0;
            }
            packet.specular = group.specular;
            packet.no_shadow = (group.uv_option & 1U) != 0;
            packet.texture = group.texture;
            packet.repeat_s = gs->wrap_u == 0 || gs->wrap_u == 3;
            packet.repeat_t = gs->wrap_v == 0 || gs->wrap_v == 3;
            // kn::ModelBG::drawCommon scrolls only a texture whose CLAMP's u mode is repeat or region repeat (0, 3)
            if (const auto index = group.scroll_index(); index && packet.repeat_s) {
                for (const kh2::UvScroll &scroll : textures.scrolls) {
                    if (scroll.index != static_cast<std::uint32_t>(*index))
                        continue;
                    // kn::UVScrollWork::play adds the speed to an accumulator each tick; getUValueF gives
                    // (acc * cw / tw) >> 16 & 0xfff over 4096 of the whole texture: the used region (cw of tw
                    // texels, what the HD picture covers) moved once each 2^28
                    packet.scroll_s = scroll.u / kScrollUnit * kTexels;
                    packet.scroll_t = scroll.v / kScrollUnit * kTexels;
                }
            }
        }
        packet.triangles.reserve(group.triangles.size());
        for (const kh2::Triangle &t : group.triangles) {
            Triangle out;
            out.two_sided = t.two_sided;
            for (std::size_t c = 0; c < 3; ++c) {
                const kh2::Vertex &v = t.corners[c];
                Corner &o = out.corners[c];
                const float scale = piece ? 1.0F : kDaysPerKh2;
                o.x = v.position[0] * scale;
                o.y = v.position[1] * scale;
                o.z = v.position[2] * scale;
                o.bone = v.bone; // (a blended vertex: its first bone's share; KH2's pieces have one bone each)
                const auto uv = gs != nullptr ? kh2::region_uv(*gs, v.uv[0], v.uv[1]) : v.uv;
                o.s = uv[0] * kTexels;
                o.t = uv[1] * kTexels;
                o.r = static_cast<float>(v.color[0]) / 128.0F;
                o.g = static_cast<float>(v.color[1]) / 128.0F;
                o.b = static_cast<float>(v.color[2]) / 128.0F;
                o.a = static_cast<float>(v.color[3]) / 128.0F;
                o.nx = v.normal[0];
                o.ny = v.normal[1];
                o.nz = v.normal[2];
                out.bright = out.bright || v.color[3] > 0x80;
            }
            packet.triangles.push_back(out);
        }
        packets.push_back(std::move(packet));
    }
    if (missing != 0)
        report += " " + std::to_string(missing) + " of " + part.name + "'s pictures missing;";
    return packets;
}

// A KH1 strip's triangles (khdays::assets::kh1::strip_triangles) added to `packet`, upright in the map's units; one
// side only where the PC culls it (a room's: kh1::strip_one_sided; an object's always), else both
void add_kh1_strips(const std::vector<khdays::assets::kh1::RawVertex> &vertices, Packet &packet, bool two_sided)
{
    for (const auto &tri : khdays::assets::kh1::strip_triangles(vertices)) {
        Triangle out;
        out.two_sided = two_sided;
        for (std::size_t c = 0; c < 3; ++c) {
            const khdays::assets::kh1::RawVertex &v = vertices[tri[c]];
            Corner &o = out.corners[c];
            o.x = v.position[0] * kDaysPerKh2;
            o.y = -v.position[1] * kDaysPerKh2;
            o.z = -v.position[2] * kDaysPerKh2;
            o.s = v.uv[0] * kTexels;
            o.t = v.uv[1] * kTexels;
            o.r = static_cast<float>(v.color[0]) / 128.0F;
            o.g = static_cast<float>(v.color[1]) / 128.0F;
            o.b = static_cast<float>(v.color[2]) / 128.0F;
            o.a = static_cast<float>(v.color[3]) / 128.0F;
            out.bright = out.bright || v.color[3] > 0x80;
        }
        packet.triangles.push_back(out);
    }
}

} // namespace khdays::kh2_map
