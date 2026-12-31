// A map loaded: its file, then each step of loading.h in its order.
#include "drawing.h" // color_index_at
#include "loading.h"
#include "map.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <string>
#include <vector>

extern "C" {
#include "../../core/session_log.h"
}

namespace khdays::kh2_map {

namespace {

constexpr std::uint32_t kSurfaceWater = 5U; // dk::ATTR_BIT's KIND_WATER

// Whether a step's effect stands on a face (dk::Octree::intersectFootPrint 0x6d454: setSelectMask(0xF, 4, not, water)
// in dk::OctCollFile::selectPolygon 0x9096c): not a STEP, and a WATER (kind 5) or stopping the player
bool steps_on(const kh2::CollisionFace &f)
{
    const std::uint32_t kind = f.surface & kh2::kSurfaceKind;
    return kind != kh2::kSurfaceStep && (kind == kSurfaceWater || (f.surface & kh2::kStopsPlayer) != 0);
}

} // namespace

void load(Map &map)
{
    map.loaded = true;
    std::string path;
    const auto data = read_mod_file(map.file, path);
    if (data.empty()) {
        khdays_log("kh2 map: %s not found in the mods: run the HD tool (tools/hd/kh2_maps.py); the game's room "
                   "drawn",
                   map.file.c_str());
        map.failed = true;
        return;
    }
    try {
        std::string report;
        std::size_t triangles = 0;
        // a KINGDOM HEARTS FINAL MIX room's .bin (`map kh1map/<room>.bin`): its model, its stretches and parts
        if (map.file.size() > 4 && map.file.compare(map.file.size() - 4, 4, ".bin") == 0) {
            std::vector<int> packet_group;
            load_kh1(map, data, packet_group, report);
            take_out_hidden(map, report);
            mark_shots(map, report);
            copy_laid(map, packet_group, report);
            shut_holes(map, report);
            lay_backs(map, report);
            move_parts(map, report);
            stretch_background(map, report, packet_group);
            add_faces(map, report);
            cut_holes(map, report);
            for (const Packet &p : map.background)
                triangles += p.triangles.size();
        } else {
            const auto file = kh2::read_map(data.data(), data.size());
            const std::string stem = map.file.substr(0, map.file.find('.', map.file.rfind('/') + 1));
            if (!read_glares(stem, map.glare) && map.glow)
                report += " no " + stem + "/assets.txt: its glare not drawn (run the HD tool again);";
            if (file.draw_octree) // (first: what is added to the map below gets entries of its own)
                map.octree = kh2::read_draw_octree(data.data(), data.size(), file.entries[*file.draw_octree].offset,
                                                   file.entries[file.parts[0].model_entry].offset);
            const bool listed = std::any_of(map.octree.entries.begin(), map.octree.entries.end(),
                                            [](const kh2::DrawOctreeEntry &e) { return !e.packets.empty(); });
            for (const kh2::MapPart &part : file.parts) {
                if (part.name == "MAP") {
                    map.background = make_packets(data, file, part, stem, report, 0, &map.glare);
                    take_out_hidden(map, report);
                    mark_shots(map, report);
                    // (the packets' groups, for `stretch_whole group`: the draw octree's entries name them)
                    std::vector<int> packet_group;
                    if (listed) {
                        packet_group.assign(map.background.size(), -1);
                        for (const kh2::DrawOctreeEntry &e : map.octree.entries)
                            for (int pk : e.packets)
                                if (pk >= 0 && static_cast<std::size_t>(pk) < packet_group.size())
                                    packet_group[static_cast<std::size_t>(pk)] = e.group;
                    }
                    copy_laid(map, packet_group, report);
                    shut_holes(map, report);
                    lay_backs(map, report);
                    move_parts(map, report);
                    stretch_background(map, report, packet_group);
                    add_faces(map, report);
                    cut_holes(map, report);
                } else if (part.name.rfind("SK", 0) == 0) {
                    map.skies.push_back(make_packets(data, file, part, stem, report, 0, &map.glare));
                    map.sky_names.push_back(part.name);
                }
            }
            load_pieces(map, data, file, stem, report);
            for (RideObject &o : map.ride_objects)
                load_ride_object(o, report);
            if (file.map_color) {
                map.color = kh2::read_map_color(data.data(), data.size(), file.entries[*file.map_color].offset);
                if (map.fog_limits[1] > 0.0F) {
                    map.color.fog_min = map.fog_limits[0];
                    map.color.fog_max = map.fog_limits[1];
                }
            }
            if (file.pax) {
                std::string why;
                map.effects = fx::Effects::load(map.file, "kh2 map", why, file.hd_pictures);
                report += map.effects ? " " + std::to_string(map.effects->elements().size()) + " effect elements;"
                                      : " its effects not played (" + why + ");";
            }
            if (file.collision) {
                for (kh2::CollisionFace f :
                     kh2::read_collision(data.data(), data.size(), file.entries[*file.collision].offset)) {
                    stretch_face(map, f);
                    if ((f.surface & kh2::kSurfaceIk) != 0)
                        map.ik_faces.push_back(f);
                    if (steps_on(f))
                        map.step_faces.push_back(f);
                }
                bin_faces(map.ik_faces, map.ik_cells);
                bin_faces(map.step_faces, map.step_cells);
                report += " " + std::to_string(map.ik_faces.size()) + " faces for feet, " +
                          std::to_string(map.step_faces.size()) + " for steps;";
            }
            if (file.color_collision) {
                map.color_faces =
                    kh2::read_collision(data.data(), data.size(), file.entries[*file.color_collision].offset);
                for (kh2::CollisionFace &f : map.color_faces)
                    stretch_face(map, f);
                bin_faces(map.color_faces, map.color_cells);
                report += " " + std::to_string(map.color_faces.size()) + " colour faces;";
            }
            // a piece lit by its place's colour takes it once, as it is made (dk::BgObj::BgObj: getOnPolygonInfo there)
            for (PiecePlace &place : map.places) {
                if (!place.color_lit || map.color_faces.empty())
                    continue;
                const int index = color_index_at(map, {place.foot[0], place.foot[1] + 50.0F, place.foot[2]});
                for (std::size_t k = 0; k < 3; ++k)
                    place.light[k] =
                        static_cast<float>(map.color.on_colors[static_cast<std::size_t>(index)][k]) / 128.0F;
            }
            if (map.color.fog_on())
                report += " fog " + std::to_string(static_cast<int>(map.color.fog_near)) + ".." +
                          std::to_string(static_cast<int>(map.color.fog_far)) + " between " +
                          std::to_string(static_cast<int>(map.color.fog_min)) + " and " +
                          std::to_string(static_cast<int>(map.color.fog_max)) + ";";
            for (const Packet &p : map.background)
                triangles += p.triangles.size();
            // without an octree (or one whose entries list no packet): one entry of every packet, group 0
            if (!listed) {
                map.octree = {};
                kh2::DrawOctreeEntry all;
                for (std::size_t p = 0; p < map.background.size(); ++p)
                    all.packets.push_back(static_cast<int>(p));
                all.box = {-1e30F, -1e30F, -1e30F, 1e30F, 1e30F, 1e30F};
                map.octree.entries.push_back(all);
                report += " no draw octree: drawn whole;";
            }
        }
        // `stretch`: the entries' boxes (KH2's world axes: x the room's, z the room's turned, over kDaysPerKh2) as
        // large as what they hold
        for (const khdays::assets::days::MapStretch &st : map.stretches)
            for (kh2::DrawOctreeEntry &e : map.octree.entries) {
                const float sign = st.axis == 0 ? 1.0F : -1.0F;
                const auto lo = static_cast<std::size_t>(st.axis);
                const float a = static_cast<float>(st.apply(sign * e.box[lo] * kDaysPerKh2) * sign / kDaysPerKh2);
                const float b = static_cast<float>(st.apply(sign * e.box[lo + 3] * kDaysPerKh2) * sign / kDaysPerKh2);
                e.box[lo] = std::fmin(a, b);
                e.box[lo + 3] = std::fmax(a, b);
            }
        load_copies(map, report);
        if (!map.stretches.empty() || !map.warps.empty() || !map.plan.empty() || !map.copies.empty() ||
            !map.parts.empty() || !map.named.empty() || !map.holes.empty() || !map.lay.faces.empty() ||
            !map.added.empty() || !map.added_faces.empty()) {
            // each entry's box grown to hold its packets' triangles as stretched (a `stretch_repeat` part's copies
            // stand past a box that ended before the line: culled with it), KH2's world axes (the room's x, -y, -z)
            for (kh2::DrawOctreeEntry &e : map.octree.entries)
                for (int p : e.packets)
                    for (const Triangle &t : map.background[static_cast<std::size_t>(p)].triangles)
                        for (const Corner &c : t.corners) {
                            const float w[3] = {c.x / kDaysPerKh2, -c.y / kDaysPerKh2, -c.z / kDaysPerKh2};
                            for (std::size_t a = 0; a < 3; ++a) {
                                e.box[a] = std::fmin(e.box[a], w[a]);
                                e.box[a + 3] = std::fmax(e.box[a + 3], w[a]);
                            }
                        }
            // the alpha pass's triangles numbered again in order (their effect keys): stretching and copying
            // changed how many each packet has
            std::uint32_t next = 0;
            for (Packet &p : map.background)
                if (p.alpha) {
                    p.first = next;
                    next += static_cast<std::uint32_t>(p.triangles.size());
                }
        }
        load_game_shapes(map, report);
        // (the opaque pass's polygons counted when their entry is left out; the alpha pass's are effect triangles,
        // found again by their own keys, g3d.h khdays_g3d_set_effect_key, none of the room's count)
        map.packet_entry.assign(map.background.size(), 0);
        for (std::size_t e = 0; e < map.octree.entries.size(); ++e)
            for (int p : map.octree.entries[e].packets)
                map.packet_entry[static_cast<std::size_t>(p)] = e;
        // `move_group`: its entries' packets (each listed by one entry alone) moved, corners in the room's units,
        // and its boxes (KH2's world axes: the room's (x, -y, -z) over kDaysPerKh2), so it is culled where it is
        for (const khdays::assets::days::GroupMove &m : map.moves) {
            std::size_t entries_moved = 0;
            for (kh2::DrawOctreeEntry &e : map.octree.entries) {
                if (e.group != m.group)
                    continue;
                ++entries_moved;
                for (int p : e.packets)
                    for (Triangle &t : map.background[static_cast<std::size_t>(p)].triangles)
                        for (Corner &c : t.corners) {
                            const auto at = m.apply({c.x, c.y, c.z});
                            const auto n = m.turned({c.nx, c.ny, c.nz});
                            c.x = static_cast<float>(at[0]), c.y = static_cast<float>(at[1]);
                            c.z = static_cast<float>(at[2]);
                            c.nx = static_cast<float>(n[0]), c.ny = static_cast<float>(n[1]);
                            c.nz = static_cast<float>(n[2]);
                        }
                kh2::Box box{1e30F, 1e30F, 1e30F, -1e30F, -1e30F, -1e30F};
                for (int k = 0; k < 8; ++k) {
                    const auto at =
                        m.apply({e.box[(k & 1) != 0 ? 3 : 0] * kDaysPerKh2, -e.box[(k & 2) != 0 ? 4 : 1] * kDaysPerKh2,
                                 -e.box[(k & 4) != 0 ? 5 : 2] * kDaysPerKh2});
                    const float w[3] = {static_cast<float>(at[0] / kDaysPerKh2),
                                        static_cast<float>(-at[1] / kDaysPerKh2),
                                        static_cast<float>(-at[2] / kDaysPerKh2)};
                    for (int a = 0; a < 3; ++a) {
                        box[a] = std::min(box[a], w[a]);
                        box[3 + a] = std::max(box[3 + a], w[a]);
                    }
                }
                e.box = box;
            }
            report += " group " + std::to_string(m.group) + " moved (" + std::to_string(entries_moved) + " entries);";
        }
        map.alpha_packets.clear();
        for (std::size_t p = 0; p < map.background.size(); ++p)
            if (map.background[p].alpha)
                map.alpha_packets.push_back(static_cast<int>(p));
        khdays_log("kh2 map: %s read: %zu packets (%zu of the alpha pass), %zu triangles, %zu draw entries, %zu skies, "
                   "%zu pieces in %zu places, groups %016llx;%s",
                   map.file.c_str(), map.background.size(), map.alpha_packets.size(), triangles,
                   map.octree.entries.size(), map.skies.size(), map.pieces.size(), map.places.size(),
                   static_cast<unsigned long long>(map.groups), report.c_str());
    } catch (const std::exception &e) {
        khdays_log("kh2 map: %s cannot be read (%s): extract it again; the game's room drawn", map.file.c_str(),
                   e.what());
        map.failed = true;
        map.background.clear();
        map.reflected.clear();
        map.skies.clear();
        map.pieces.clear();
        map.places.clear();
    }
}

std::string key_of(const char *file, u32 offset)
{
    return std::string(file) + "@" + std::to_string(offset);
}

} // namespace khdays::kh2_map
