// The game's own shapes drawn with a map: its marks, `game_shapes`, waves and props.
#include "geometry.h"
#include "loading.h"
#include "map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <string>
#include <utility>
#include <vector>

#include "khdays/assets/dds.h"
#include "khdays/assets/mesh.h"

#include "../../mods/names.h"

extern "C" {
#include "../../core/rom.h"
#include "../../core/session_log.h"
#include "../../mods/textures.h"
}

namespace khdays::kh2_map {

namespace {

constexpr float kStripNearer = 0.003F; // (the depth's own steps are under a tenth of it 200 units off)

} // namespace

// A `prop`'s parts of the map read: their triangles as packets in the game model's own units (the game model's first shape
// tells, as it is drawn, where its joint has it)
void load_prop(Map &map, const char *game_file, u32 offset)
{
    map.loaded = true;
    std::string path, report;
    const auto data = read_mod_file(map.file, path);
    try {
        if (data.empty())
            throw std::runtime_error("not in the mods: run the HD tool (tools/hd/kh2_maps.py)");
        std::vector<const MapPiece *> pieces;
        for (const MapPiece &piece : map.prop_pieces)
            pieces.push_back(&piece);
        std::size_t taken = 0;
        if (!pieces.empty()) {
            const std::vector<Packet> packets = model_packets(map.file, data, report, pieces);
            for (std::size_t k = 0; k < pieces.size(); ++k) {
                const std::size_t before = taken;
                for (const Packet &p : packets) {
                    std::vector<Triangle> kept = take_piece(*pieces[k], p);
                    if (kept.empty())
                        continue;
                    taken += kept.size();
                    Packet made = p;
                    made.triangles = std::move(kept);
                    map.background.push_back(std::move(made));
                }
                if (taken == before)
                    throw std::runtime_error("nothing in the box of its `prop` " + std::to_string(k + 1));
            }
        }
        if (!map.kh1_objects.empty()) { // `prop_object`: KH1 objects in the model's place, `kh1_place` in its units
            std::vector<int> groups;
            std::uint32_t alpha = 0;
            const std::size_t before = map.background.size();
            load_kh1_objects(map, groups, alpha, report);
            take_out_hidden(map, report); // (`hide_faces` and `shut` in its units, as a room's: a leaf's keyhole plate)
            shut_holes(map, report);
            lay_backs(map, report);
            for (std::size_t p = before; p < map.background.size(); ++p)
                taken += map.background[p].triangles.size();
            for (const Piece &piece : map.pieces) // (`kh1_play`'s: posed and drawn each frame by draw_prop)
                for (const Packet &p : piece.packets)
                    taken += p.triangles.size();
        }
        if (map.prop_faces) { // (drawn as the map's own of those pictures are: added beside them, then theirs taken out)
            std::vector<Packet> had = std::exchange(map.background, model_packets(map.file, data, report, {}));
            const auto maps_own = static_cast<std::ptrdiff_t>(map.background.size());
            add_faces(map, report);
            for (auto p = map.background.begin() + maps_own; p != map.background.end(); ++p) {
                taken += p->triangles.size();
                had.push_back(std::move(*p));
            }
            map.background = std::move(had);
            for (const PointFaces &faces : map.added_faces)
                if (map.prop_first.empty())
                    map.prop_first = faces.during;
        }
        if (taken == 0)
            throw std::runtime_error("no model in it (a KH2 map's MAP, a KH1 room's strips or objects)");
        std::vector<unsigned char> bmd0;
        std::size_t index = 0;
        if (!khdays_names_model_bmd0(game_file, offset, bmd0, index))
            throw std::runtime_error("its game model not in its file");
        const auto game = khdays::assets::decode_model_geometry(bmd0.data(), bmd0.size(), index);
        for (const auto &mesh : game.meshes) {
            if (mesh.vertices.empty() || mesh.vertices[0].joints[0] >= game.palette.size())
                continue;
            if (!map.prop_shape.empty() && mesh.name != map.prop_shape)
                continue;
            map.prop_list = mesh.list_offset;
            map.prop_rest = affine_inverse(game.palette[mesh.vertices[0].joints[0]]);
            break;
        }
        for (Map::PropShape &shape : map.prop_shapes) {
            for (const auto &mesh : game.meshes)
                if (mesh.name == shape.name && !mesh.vertices.empty() &&
                    mesh.vertices[0].joints[0] < game.palette.size()) {
                    shape.list = mesh.list_offset;
                    shape.rest = affine_inverse(game.palette[mesh.vertices[0].joints[0]]);
                }
            if (shape.rest[15] == 0.0F)
                throw std::runtime_error("its game model has no shape " + shape.name);
        }
        if (map.prop_rest[15] == 0.0F)
            throw std::runtime_error(map.prop_shape.empty() ? "its game model has no shape"
                                                            : "its game model has no shape " + map.prop_shape);
        khdays_log("kh2 map: a part of %s (%zu triangles) drawn in an object's place;%s", map.file.c_str(), taken,
                   report.c_str());
    } catch (const std::exception &e) {
        khdays_log("kh2 map: an object's part of %s not read (%s): the game's model drawn;%s", map.file.c_str(),
                   e.what(), report.c_str());
        map.failed = true;
        map.background.clear();
    }
}

namespace {

// A kept shape's `lay` (KeptShape::lay): an upright triangle's picture laid anew into `out` (false, left as it is,
// when not upright). Along the face's outward side right to left, downwards from each multiple of `up`; with a part
// of the picture (`from` < `to`), cut into columns `along` wide, each laid over that part alone.
bool lay_upright(const Triangle &t, const std::array<float, 4> &lay, std::vector<Triangle> &out)
{
    const auto &c = t.corners;
    const float e1[3] = {c[1].x - c[0].x, c[1].y - c[0].y, c[1].z - c[0].z};
    const float e2[3] = {c[2].x - c[0].x, c[2].y - c[0].y, c[2].z - c[0].z};
    const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    const float across = std::hypot(n[0], n[2]);
    if (across <= 2.0F * std::fabs(n[1]) || across <= 0.0F)
        return false;
    const float dir[2] = {-n[2] / across, n[0] / across}; // (x, z)
    const auto along = [&](const Corner &p) { return (p.x * dir[0] + p.z * dir[1]) / lay[0]; };
    const bool part = lay[2] < lay[3];
    float lo = along(c[0]), hi = lo;
    for (const Corner &p : c)
        lo = std::min(lo, along(p)), hi = std::max(hi, along(p));
    const float first = part ? std::floor(lo + 1e-4F) : 0.0F, last = part ? std::ceil(hi - 1e-4F) : 1.0F;
    for (float k = first; k < last; k += 1.0F) {
        // (the triangle clipped to the column, Sutherland-Hodgman)
        std::vector<Corner> poly(c.begin(), c.end());
        for (int side = 0; part && side < 2 && !poly.empty(); ++side) {
            const float edge = side == 0 ? k : k + 1.0F;
            const auto keep = [&](const Corner &p) { return side == 0 ? along(p) >= edge : along(p) <= edge; };
            std::vector<Corner> next;
            for (std::size_t i = 0; i < poly.size(); ++i) {
                const Corner &a = poly[i], &b = poly[(i + 1) % poly.size()];
                if (keep(a))
                    next.push_back(a);
                if (keep(a) != keep(b)) {
                    const float f = (edge - along(a)) / (along(b) - along(a));
                    Corner m = a;
                    const auto mix = [f](float u, float v) { return u + (v - u) * f; };
                    m.x = mix(a.x, b.x), m.y = mix(a.y, b.y), m.z = mix(a.z, b.z);
                    m.r = mix(a.r, b.r), m.g = mix(a.g, b.g), m.b = mix(a.b, b.b), m.a = mix(a.a, b.a);
                    next.push_back(m);
                }
            }
            poly = std::move(next);
        }
        if (poly.size() < 3)
            continue;
        for (Corner &p : poly) {
            const float u = along(p);
            p.s = (part ? lay[2] + (lay[3] - lay[2]) * std::clamp(u - k, 0.0F, 1.0F) : u) * kTexels;
            p.t = -p.y / lay[1] * kTexels;
        }
        for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
            Triangle piece = t;
            piece.corners = {poly[0], poly[i], poly[i + 1]};
            out.push_back(piece);
        }
    }
    return true;
}

} // namespace

// `hang_piece`: its shape's list in the room's own model
void find_hung(Map &map, const char *game_file, u32 offset)
{
    if (map.hung.empty())
        return;
    std::vector<unsigned char> bmd0;
    std::size_t index = 0;
    if (khdays_names_model_bmd0(game_file, offset, bmd0, index)) {
        try {
            const auto game = khdays::assets::decode_model_geometry(bmd0.data(), bmd0.size(), index);
            for (Map::Hung &h : map.hung)
                for (const auto &mesh : game.meshes)
                    if (mesh.name == h.line.shape)
                        h.list = mesh.list_offset;
        } catch (const std::exception &e) {
            khdays_log("kh2 map: %s: its game model not read (%s)", map.object.c_str(), e.what());
        }
    }
    for (const Map::Hung &h : map.hung)
        if (h.list == 0)
            khdays_log("kh2 map: %s has no shape %s (`hang_piece`; its shapes: the studio's --export-model): piece %d "
                       "drawn solid throughout",
                       map.object.c_str(), h.line.shape.c_str(), h.line.piece);
}

// The `keep ... dark`, `tex` and `tint` shapes read from the room's own model (its pictures from the ROM, or the map's)
void load_marks(Map &map, const char *game_file, u32 offset)
{
    for (const KeptShape &kept : map.keep) {
        if (!kept.by_map())
            continue;
        const bool dark_alone = kept.dark[1] > 0.0F;
        const Packet *of_map = nullptr;
        for (const Packet &p : map.background)
            if (kept.texture >= 0 && p.texture == kept.texture && !p.alpha && p.replacement >= 0)
                of_map = &p;
        // (`picture`: a file of the mods, read once for every shape of the line)
        int own = -1;
        if (!kept.picture.empty()) {
            char found[512];
            try {
                if (!khdays_mods_find(kept.picture.c_str(), found, static_cast<int>(sizeof(found))))
                    throw std::runtime_error("no mod has it: run the HD tool (tools/hd/kh2_maps.py)");
                const KhdaysTextureBlocks *levels = nullptr;
                khdays::assets::DecodedTexture texture;
                read_map_picture(found, levels, texture);
                own = levels != nullptr ? register_levels(kept.picture, levels, 128)
                                        : register_picture(kept.picture, texture, 128);
            } catch (const std::exception &e) {
                khdays_log("kh2 map: keep %s: picture %s not read (%s): not drawn", kept.name.c_str(),
                           kept.picture.c_str(), e.what());
                continue;
            }
            if (own < 0)
                continue;
        }
        if (kept.texture >= 0 && of_map == nullptr) {
            khdays_log(
                "kh2 map: keep %s: the map's solid parts have no texture %d; name another after `tex`: not drawn",
                kept.name.c_str(), kept.texture);
            continue;
        }
        std::vector<unsigned char> bmd0;
        std::size_t index = 0, found = 0;
        if (!khdays_names_model_bmd0(game_file, offset, bmd0, index))
            break;
        try {
            const auto game = khdays::assets::decode_model_geometry(bmd0.data(), bmd0.size(), index);
            for (const auto &mesh : game.meshes) {
                khdays::assets::DecodedTexture picture;
                if (mesh.name != kept.name || !khdays_names_model_texture(game_file, mesh.texture_name, picture))
                    continue;
                // PS2 alpha: 0x80 is solid (the alpha pass's pictures)
                for (std::size_t i = 0; dark_alone && i + 3 < picture.rgba.size(); i += 4) {
                    const float light = (0.299F * static_cast<float>(picture.rgba[i]) +
                                         0.587F * static_cast<float>(picture.rgba[i + 1]) +
                                         0.114F * static_cast<float>(picture.rgba[i + 2])) /
                                        255.0F;
                    const float dark = std::clamp((kept.dark[1] - light) / (kept.dark[1] - kept.dark[0]), 0.0F, 1.0F);
                    picture.rgba[i + 3] = static_cast<std::uint8_t>(std::lround(dark * 128.0F));
                }
                MapMark mark;
                mark.shift = kept.shift;
                mark.packet.alpha = dark_alone;
                mark.packet.repeat_s = mark.packet.repeat_t = true;
                mark.packet.replacement = own >= 0            ? own
                                          : of_map != nullptr ? of_map->replacement
                                          : dark_alone ? register_picture(map.file + "#" + mesh.name + "_dark", picture,
                                                                          0 /* its alpha as it is */)
                                                       : register_picture(map.file + "#" + mesh.name, picture, 128);
                if (mark.packet.replacement < 0)
                    continue;
                const auto corner = [&](std::uint32_t at) {
                    const auto &v = mesh.vertices[at];
                    const auto &m = game.palette[v.joints[0]];
                    Corner c;
                    c.x = m[0] * v.position[0] + m[4] * v.position[1] + m[8] * v.position[2] + m[12];
                    c.y = m[1] * v.position[0] + m[5] * v.position[1] + m[9] * v.position[2] + m[13];
                    c.z = m[2] * v.position[0] + m[6] * v.position[1] + m[10] * v.position[2] + m[14];
                    const auto snapped = [&](float u) {
                        const float whole = std::round(u);
                        return std::fabs(u - whole) <= kept.snap ? whole : u;
                    };
                    c.s = snapped(v.texcoord[0] / static_cast<float>(picture.width)) * kTexels;
                    c.t = snapped(v.texcoord[1] / static_cast<float>(picture.height)) * kTexels;
                    c.r = static_cast<float>(v.color[0]) / 255.0F * kept.tint[0];
                    c.g = static_cast<float>(v.color[1]) / 255.0F * kept.tint[1];
                    c.b = static_cast<float>(v.color[2]) / 255.0F * kept.tint[2];
                    return c;
                };
                std::array<float, 6> box = kept.box;
                for (std::size_t a = 0; a < 3; ++a)
                    if (box[a] > box[a + 3])
                        std::swap(box[a], box[a + 3]);
                for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
                    Triangle made{{corner(mesh.indices[t]), corner(mesh.indices[t + 1]), corner(mesh.indices[t + 2])},
                                  true};
                    if (kept.boxed && !std::all_of(made.corners.begin(), made.corners.end(),
                                                   [&](const Corner &c) { return in_box(box, c); }))
                        continue;
                    if (kept.lay[0] <= 0.0F || !lay_upright(made, kept.lay, mark.packet.triangles))
                        mark.packet.triangles.push_back(made);
                }
                if (mark.packet.triangles.empty())
                    continue;
                map.marks.push_back(std::move(mark));
                ++found;
            }
        } catch (const std::exception &e) {
            khdays_log("kh2 map: the game's %s not read (%s)", kept.name.c_str(), e.what());
        }
        khdays_log("kh2 map: keep %s, %s: %zu of the game's shapes", kept.name.c_str(),
                   dark_alone ? "its dark alone" : "drawn by the map", found);
    }
}

namespace {

// Another game's rock for `wear` and `skin`, read once a load; null (said) when no mod has it
const khdays::assets::DecodedTexture *rock_picture(Rocks &rocks, const std::string &file)
{
    const auto [it, anew] = rocks.try_emplace(file);
    if (anew) {
        char found[512];
        try {
            if (!khdays_mods_find(file.c_str(), found, static_cast<int>(sizeof(found))))
                throw std::runtime_error("no mod has it: run the HD tool (tools/hd/kh2_maps.py) with --bbs");
            it->second = khdays::assets::read_dds(u8(found));
        } catch (const std::exception &e) {
            khdays_log("kh2 map: %s not read (%s): the game's own picture drawn", file.c_str(), e.what());
            it->second = {};
        }
    }
    return it->second.rgba.empty() ? nullptr : &it->second;
}

} // namespace

// The game's texture `name` (`picture`) as `wear` has it; false when no line names it, or its file is not there
bool wear_picture(const Map &map, const std::string &name, Rocks &rocks, khdays::assets::DecodedTexture &picture)
{
    for (const Map::Wear &w : map.wear) {
        const khdays::assets::DecodedTexture *rock = w.texture == name ? rock_picture(rocks, w.file) : nullptr;
        if (rock == nullptr)
            continue;
        picture.rgba = worn_picture(picture.rgba, picture.width, picture.height, rock->rgba, rock->width, rock->height,
                                    w.across, w.down, w.joined);
        picture.width = rock->width * w.across;
        picture.height = rock->height * w.down;
        return true;
    }
    return false;
}

namespace {

// One `game_shapes` line's shapes of the model `game` (in `file`), placed on the map, with their pictures
void read_shapes(const Map &map, const GameShapes &want, const std::string &file,
                 const khdays::assets::NeutralModel &game, std::vector<ShapeMesh> &out,
                 std::vector<khdays::assets::DecodedTexture> &pictures, Rocks &rocks)
{
    const Mat put = fit_matrix(want.place);
    khdays::assets::DecodedTexture skin;
    if (want.skin.find('/') != std::string::npos) {
        if (const auto *rock = rock_picture(rocks, want.skin); rock != nullptr)
            skin = *rock;
    } else if (!want.skin.empty()) {
        const auto worn = std::find_if(game.meshes.begin(), game.meshes.end(), [&](const auto &m) {
            return m.name == want.skin || m.material_name == want.skin;
        });
        if (worn == game.meshes.end() || !khdays_names_model_texture(file.c_str(), worn->texture_name, skin)) {
            khdays_log("kh2 map: %s: the game's %s has no shape %s for `skin`; name one of its own: the card's picture "
                       "kept",
                       map.file.c_str(), want.model.c_str(), want.skin.c_str());
            skin = {};
        }
    }
    for (const auto &mesh : game.meshes) {
        khdays::assets::DecodedTexture picture;
        if (!(want.names(mesh.name) || want.names(mesh.material_name)) ||
            !khdays_names_model_texture(file.c_str(), mesh.texture_name, picture))
            continue;
        clear_foot(picture.rgba, picture.width, picture.height, want.foot);
        std::vector<ShapeTriangle> made;
        for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
            ShapeTriangle tri;
            for (std::size_t k = 0; k < 3; ++k) {
                const auto &v = mesh.vertices[mesh.indices[t + k]];
                const auto &m = game.palette[v.joints[0]];
                for (std::size_t r = 0; r < 3; ++r) {
                    tri[k].at[r] =
                        m[r] * v.position[0] + m[4 + r] * v.position[1] + m[8 + r] * v.position[2] + m[12 + r];
                    tri[k].colour[r] = static_cast<float>(v.color[r]) / 255.0F * want.tint[r];
                }
                tri[k].uv = {v.texcoord[0] / static_cast<float>(picture.width),
                             v.texcoord[1] / static_cast<float>(picture.height)};
            }
            if (want.takes({tri[0].at, tri[1].at, tri[2].at}))
                made.push_back(tri);
        }
        if (want.solid) {
            ShapeMask mask{picture.width, picture.height, {}};
            for (std::size_t i = 3; i < picture.rgba.size(); i += 4)
                mask.solid.push_back(picture.rgba[i] > 127 ? 1 : 0);
            ShapeSkin worn;
            if (!skin.rgba.empty())
                worn = shape_skin(picture.rgba, picture.width, picture.height, skin.rgba, skin.width, skin.height,
                                  want.skin_size);
            std::vector<ShapeTriangle> bodies;
            for (std::size_t t = 0; t + 1 < made.size(); t += 2)
                for (const ShapeTriangle &b :
                     solid_card(made[t], made[t + 1], mask, 0.8F, skin.rgba.empty() ? nullptr : &worn))
                    bodies.push_back(b);
            made = std::move(bodies);
            if (skin.rgba.empty())
                fill_clear(picture.rgba, picture.width, picture.height);
            else
                picture = skin;
        }
        if (made.empty())
            continue;
        for (ShapeTriangle &t : made)
            for (ShapeCorner &c : t) {
                const std::array<float, 3> a = c.at;
                for (std::size_t r = 0; r < 3; ++r)
                    c.at[r] = put[r] * a[0] + put[4 + r] * a[1] + put[8 + r] * a[2] + put[12 + r];
            }
        const std::string key = want.model + "#" + mesh.material_name + (want.solid ? "_solid" : "");
        const auto same = std::find_if(out.begin(), out.end(), [&](const ShapeMesh &m) { return m.key == key; });
        const int number = same != out.end() ? same->picture : static_cast<int>(pictures.size());
        if (same == out.end()) { // (another line's picture is the same one)
            if (!want.solid)
                wear_picture(map, mesh.texture_name, rocks, picture);
            pictures.push_back(std::move(picture));
        }
        out.push_back({key, number, want.both || mesh.double_sided, want.ground, std::move(made), mesh.material_name});
    }
}

// A wave strip's two ends as the map's own strip has them (`texture`, see-through, along the waterline): KH1's on a hull
// (`standing`) has its picture's s up it, its higher corners the far end; the one on the water its t outward, its clear
// corners that end. Null without such a packet.
const Packet *wave_ends(const Map &map, int texture, bool standing, float water, WaveEnds &out)
{
    const Packet *own = nullptr;
    std::array<float, 2> corners{};
    for (WaveEnd &end : out)
        end.colour = {};
    for (const Packet &p : map.background) {
        if (p.texture != texture || !p.alpha || p.triangles.empty())
            continue;
        own = own == nullptr ? &p : own;
        for (const Triangle &t : p.triangles)
            for (const Corner &c : t.corners) {
                const std::size_t far = (standing ? c.y > water + 0.1F : c.a < 0.5F) ? 1 : 0;
                corners[far] += 1.0F;
                out[far].picture += (standing ? c.s : c.t) / kTexels;
                out[far].colour[0] += c.r, out[far].colour[1] += c.g, out[far].colour[2] += c.b;
            }
    }
    for (std::size_t k = 0; k < 2; ++k) {
        if (corners[k] == 0.0F)
            return nullptr;
        out[k].picture /= corners[k];
        for (float &v : out[k].colour)
            v /= corners[k];
    }
    return own;
}

// `waves`: the strips about the shapes, as packets like the map's own (picture, blend, scroll), last of its alpha pass
std::size_t load_waves(Map &map, const std::vector<ShapeMesh> &meshes, float water, std::uint32_t first)
{
    std::size_t made = 0;
    for (const ShapeWaves &want : map.waves) {
        const auto lines = water_lines(meshes, want, water);
        std::array<WaveEnds, 2> ends;
        for (const std::size_t flat : {std::size_t{1}, std::size_t{0}}) { // (the water's first, as KH1's)
            const Packet *own = wave_ends(map, want.texture[flat], flat == 0, water, ends[flat]);
            if (own == nullptr) {
                khdays_log("kh2 map: %s: its see-through parts have no waves of texture %d at the water of its "
                           "`reflect`; name the map's own after `waves`: not drawn",
                           map.file.c_str(), want.texture[flat]);
                continue;
            }
            // (half the hull's picture up from the water is clear: pp00_02's reaches 0.34 of it)
            const auto waves = flat != 0 ? water_waves(lines, want, water, ends[1])
                                         : hull_waves(meshes, lines, want, water, ends[0], 0.45F);
            Packet packet = *own;
            packet.triangles.clear();
            packet.first = first;
            packet.no_shadow = true;
            packet.nearer = kStripNearer;
            kh2::DrawOctreeEntry entry;
            entry.group = -1;
            entry.box = {1e30F, 1e30F, 1e30F, -1e30F, -1e30F, -1e30F};
            for (const WaveTriangle &w : waves) {
                Triangle t;
                t.two_sided = flat != 0;
                for (std::size_t k = 0; k < 3; ++k) {
                    Corner &c = t.corners[k];
                    c.x = w[k].at[0], c.y = w[k].at[1], c.z = w[k].at[2];
                    c.s = (flat != 0 ? w[k].along : w[k].across) * kTexels;
                    c.t = (flat != 0 ? w[k].across : w[k].along) * kTexels;
                    c.r = w[k].colour[0], c.g = w[k].colour[1], c.b = w[k].colour[2], c.a = w[k].alpha;
                    const float at[3] = {c.x / kDaysPerKh2, -c.y / kDaysPerKh2, -c.z / kDaysPerKh2};
                    for (std::size_t r = 0; r < 3; ++r) {
                        entry.box[r] = std::fmin(entry.box[r], at[r]);
                        entry.box[r + 3] = std::fmax(entry.box[r + 3], at[r]);
                    }
                }
                packet.triangles.push_back(t);
            }
            if (packet.triangles.empty())
                continue;
            first += static_cast<std::uint32_t>(packet.triangles.size());
            made += packet.triangles.size();
            entry.packets.push_back(static_cast<int>(map.background.size()));
            map.octree.entries.push_back(entry);
            map.background.push_back(std::move(packet));
        }
    }
    return made;
}

} // namespace

// `game_shapes`: each line's shapes as the map's own packets, one draw entry apiece, always shown; those `reflect`
// mirrors kept apart, about the height of its water
void load_game_shapes(Map &map, std::string &report)
{
    if (map.shapes.empty())
        return;
    float water = 0.0F;
    const Packet *surface = nullptr;
    for (const Packet &p : map.background)
        if (map.reflect_texture >= 0 && p.texture == map.reflect_texture && p.alpha && !p.triangles.empty())
            surface = &p;
    if (surface != nullptr) {
        water = surface->triangles[0].corners[0].y;
        map.reflect_over = reflect_layers(surface->triangles[0].corners[0].a, map.reflect_share);
    } else if (map.reflect_texture >= 0) {
        khdays_log("kh2 map: %s: its see-through parts have no texture %d; name its water's after `reflect`: nothing "
                   "mirrored",
                   map.file.c_str(), map.reflect_texture);
    }
    std::size_t triangles = 0;
    std::vector<ShapeMesh> meshes;
    std::vector<khdays::assets::DecodedTexture> pictures;
    Rocks rocks;
    for (const GameShapes &want : map.shapes) {
        std::string file;
        u32 offset = 0;
        std::vector<unsigned char> bmd0;
        std::size_t index = 0;
        const std::size_t before = meshes.size();
        if (!khdays_names_find_model(want.model, file, offset) ||
            !khdays_names_model_bmd0(file.c_str(), offset, bmd0, index)) {
            khdays_log("kh2 map: the game has no model %s; name it as --dump-graphics does: not drawn",
                       want.model.c_str());
            continue;
        }
        try {
            read_shapes(map, want, file, khdays::assets::decode_model_geometry(bmd0.data(), bmd0.size(), index), meshes,
                        pictures, rocks);
        } catch (const std::exception &e) {
            khdays_log("kh2 map: the game's %s not read (%s)", want.model.c_str(), e.what());
        }
        if (meshes.size() == before)
            khdays_log("kh2 map: the game's %s has none of the shapes its `game_shapes` line names",
                       want.model.c_str());
    }
    const std::size_t sealed = map.seal_shapes ? seal_shapes(meshes, surface != nullptr ? water : -INFINITY) : 0;
    const std::size_t strips = meshes.size(); // (the first strip's number)
    for (const ShapeEdge &edge : map.edges) { // (after the shapes: over them)
        const auto *rock = rock_picture(rocks, edge.picture);
        auto made = rock != nullptr ? edge_strips(meshes, edge) : std::vector<ShapeMesh>{};
        for (ShapeMesh &strip : made) {
            const auto &top = pictures[static_cast<std::size_t>(strip.picture)];
            khdays::assets::DecodedTexture picture = *rock;
            edge_picture(picture.rgba, picture.width, picture.height, top.rgba, top.width, top.height);
            strip.picture = static_cast<int>(pictures.size());
            pictures.push_back(std::move(picture));
            meshes.push_back(std::move(strip));
        }
    }
    std::uint32_t alpha_triangles = 0;
    for (const Packet &p : map.background)
        alpha_triangles += p.alpha ? static_cast<std::uint32_t>(p.triangles.size()) : 0U;
    std::vector<int> registered;
    for (std::size_t p = 0; p < pictures.size(); ++p) {
        const auto of = std::find_if(meshes.begin(), meshes.end(),
                                     [p](const ShapeMesh &m) { return m.picture == static_cast<int>(p); });
        const bool strip = static_cast<std::size_t>(of - meshes.begin()) >= strips;
        registered.push_back(register_picture(of->key, pictures[p], strip ? 0 : 128));
    }
    for (const ShapeMesh &mesh : meshes) {
        const bool strip = static_cast<std::size_t>(&mesh - meshes.data()) >= strips;
        Packet packet;
        if (strip) {
            packet.alpha = true;
            packet.nearer = kStripNearer;
            packet.first = alpha_triangles;
            alpha_triangles += static_cast<std::uint32_t>(mesh.triangles.size());
        }
        packet.no_shadow = !mesh.ground;
        packet.replacement = registered[static_cast<std::size_t>(mesh.picture)];
        if (packet.replacement < 0)
            continue;
        kh2::DrawOctreeEntry entry;
        entry.group = -1;
        entry.box = {1e30F, 1e30F, 1e30F, -1e30F, -1e30F, -1e30F};
        for (const ShapeTriangle &tri : mesh.triangles) {
            Triangle t;
            t.two_sided = mesh.two_sided;
            for (std::size_t k = 0; k < 3; ++k) {
                Corner &c = t.corners[k];
                c.x = tri[k].at[0], c.y = tri[k].at[1], c.z = tri[k].at[2];
                c.s = tri[k].uv[0] * kTexels;
                c.t = tri[k].uv[1] * kTexels;
                c.r = tri[k].colour[0], c.g = tri[k].colour[1], c.b = tri[k].colour[2];
                const float w[3] = {c.x / kDaysPerKh2, -c.y / kDaysPerKh2, -c.z / kDaysPerKh2};
                for (std::size_t r = 0; r < 3; ++r) {
                    entry.box[r] = std::fmin(entry.box[r], w[r]);
                    entry.box[r + 3] = std::fmax(entry.box[r + 3], w[r]);
                }
            }
            packet.triangles.push_back(t);
        }
        if (surface != nullptr && !strip) {
            Packet under = packet;
            under.alpha = under.no_shadow = true; // (solid, its picture too, but drawn between the water's layers)
            under.first = static_cast<std::uint32_t>(triangles);
            under.triangles.clear();
            // (both end at the water: a foot under it would hide the mirrored one, and rise out of it mirrored)
            for (const Triangle &t : packet.triangles)
                fan(cut({t.corners.begin(), t.corners.end()}, 1, water, false), t, under.triangles);
            packet.triangles = under.triangles;
            for (Triangle &t : under.triangles) {
                for (Corner &c : t.corners) {
                    c.y = 2.0F * water - c.y;
                    c.r *= map.reflect_light, c.g *= map.reflect_light, c.b *= map.reflect_light;
                }
                std::swap(t.corners[1], t.corners[2]);
            }
            if (!under.triangles.empty())
                map.reflected.push_back(std::move(under));
        }
        triangles += packet.triangles.size();
        entry.packets.push_back(static_cast<int>(map.background.size()));
        map.octree.entries.push_back(entry);
        map.background.push_back(std::move(packet));
    }
    const std::size_t waves = surface != nullptr ? load_waves(map, meshes, water, alpha_triangles) : 0;
    if (surface == nullptr && !map.waves.empty())
        khdays_log("kh2 map: %s: `waves` need the water's texture named by `reflect`: not drawn", map.file.c_str());
    report += " " + std::to_string(strips) + " of the game's shapes drawn with it (" + std::to_string(triangles) +
              " triangles" +
              (meshes.size() != strips ? ", " + std::to_string(meshes.size() - strips) + " edge strips" : "") +
              (waves != 0 ? ", waves of " + std::to_string(waves) + " triangles about them" : "") +
              (sealed != 0 ? ", " + std::to_string(sealed) + " holes sealed)" : ")") +
              (map.reflected.empty() ? ";" : ", mirrored in its water;");
}

} // namespace khdays::kh2_map
