// KINGDOM HEARTS FINAL MIX's rooms: their strips, skies, objects, effects and colours (docs/KH2_MAPS.md, "KH1 rooms").
#include "drawing.h"
#include "geometry.h"
#include "loading.h"
#include "map.h"
#include "../kh1_steps.h"
#include "../kh2_map_relay.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "khdays/assets/dds.h"

extern "C" {
#include "../../core/rom.h"
#include "../../core/session_log.h"
#include "../../mods/textures.h"
}

namespace khdays::kh2_map {

namespace {

// `kh1_place ... tile`: objects' pictures laid again at KH1's own size where their places sized or knotted them
// (repeated, not drawn out). Corners KH1 joins (one place, one picture, picture places within 2% of whole pictures
// apart: its hedge's quads run 64 to 16256), across objects too, are solved as one by least squares toward each
// triangle's ideal (its corners' moves read through its own laying), edges weighted 1 / length: joined where KH1's are,
// a little drawn out where both can't be (docs/KH2_MAPS.md, "The Queen's Castle court")
struct Kh1Relay final {
    std::vector<std::vector<khdays::assets::kh1::RawVertex>> own, sized; // each strip's, at KH1's place and at ours
    std::vector<int> pictures;                                           // each strip's
    khdays::assets::kh1::Actor kh1_place, placed;
    std::vector<Packet> packets;
};

void relay_kh1_pictures(std::vector<Kh1Relay> &objects)
{
    using Point = std::array<double, 3>;
    const auto from = [](const std::array<float, 3> &p, const std::array<float, 3> &at) {
        return Point{(p[0] - at[0]) * kDaysPerKh2, (at[1] - p[1]) * kDaysPerKh2, (at[2] - p[2]) * kDaysPerKh2};
    };
    const auto dot = [](const Point &a, const Point &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    // the joined corners: by (picture, KH1's place) rounded, each one's picture place (its first corner's); each
    // corner's own picture place past that kept (`offs`)
    std::map<std::array<long long, 4>, std::vector<std::pair<std::array<double, 2>, std::size_t>>> keys;
    std::vector<std::array<double, 2>> want; // each corner's ideals summed (its anchor)
    std::vector<int> wants;                  // and how many
    struct Edge final {
        std::size_t to;
        std::array<double, 2> want; // to's picture place - this one's
        double weight;              // 1 / its length: long edges held nearer, thin bevels take the rest
    };
    std::vector<std::vector<Edge>> edges;
    std::vector<std::array<std::size_t, 3>> of; // each triangle's corners, object by object, strip by strip in order
    std::vector<std::array<std::array<double, 2>, 3>> offs;
    for (Kh1Relay &o : objects)
        for (std::size_t s = 0; s < o.packets.size() && s < o.own.size() && s < o.sized.size(); ++s) {
            if (o.own[s].size() != o.sized[s].size())
                continue;
            const auto triangles = khdays::assets::kh1::strip_triangles(o.own[s]);
            for (std::size_t t = 0; t < triangles.size() && t < o.packets[s].triangles.size(); ++t) {
                const std::array<Corner, 3> &corners = o.packets[s].triangles[t].corners;
                std::array<Point, 3> was{}, now{};
                std::array<std::size_t, 3> at{};
                std::array<std::array<double, 2>, 3> off{};
                for (std::size_t c = 0; c < 3; ++c) {
                    const auto &v = o.own[s][triangles[t][c]];

                    was[c] = from(v.position, o.kh1_place.position);
                    now[c] = from(o.sized[s][triangles[t][c]].position, o.placed.position);
                    auto &here = keys[{o.pictures[s], std::llround(v.position[0] * kDaysPerKh2 * 1e4),
                                       std::llround(v.position[1] * kDaysPerKh2 * 1e4),
                                       std::llround(v.position[2] * kDaysPerKh2 * 1e4)}];
                    const auto whole_apart = [&](double a, double b) {
                        const double d = (a - b) / kTexels;
                        return std::fabs(d - std::round(d)) < 0.02;
                    };
                    const std::size_t joined =
                        static_cast<std::size_t>(std::find_if(here.begin(), here.end(),
                                                              [&](const auto &h) {
                                                                  return whole_apart(corners[c].s, h.first[0]) &&
                                                                         whole_apart(corners[c].t, h.first[1]);
                                                              }) -
                                                 here.begin());
                    if (joined == here.size()) {
                        here.push_back({{corners[c].s, corners[c].t}, want.size()});
                        want.push_back({0.0, 0.0}), wants.push_back(0);
                        edges.emplace_back();
                    }
                    const auto &h = here[joined];
                    at[c] = h.second;
                    off[c] = {corners[c].s - h.first[0], corners[c].t - h.first[1]};
                }
                of.push_back(at);
                offs.push_back(off);
                const Point e1{was[1][0] - was[0][0], was[1][1] - was[0][1], was[1][2] - was[0][2]};
                const Point e2{was[2][0] - was[0][0], was[2][1] - was[0][1], was[2][2] - was[0][2]};
                const double g11 = dot(e1, e1), g12 = dot(e1, e2), g22 = dot(e2, e2), det = g11 * g22 - g12 * g12;
                std::array<std::array<double, 2>, 3> ideal{};
                for (std::size_t c = 0; c < 3; ++c)
                    ideal[c] = {corners[c].s, corners[c].t};
                if (det > 1e-12) {
                    const double s1 = corners[1].s - corners[0].s, s2 = corners[2].s - corners[0].s;
                    const double t1 = corners[1].t - corners[0].t, t2 = corners[2].t - corners[0].t;
                    for (std::size_t c = 0; c < 3; ++c) {
                        const Point d{now[c][0] - was[c][0], now[c][1] - was[c][1], now[c][2] - was[c][2]};
                        const double p1 = dot(e1, d), p2 = dot(e2, d);
                        const double a = (g22 * p1 - g12 * p2) / det, b = (g11 * p2 - g12 * p1) / det;
                        ideal[c][0] += a * s1 + b * s2;
                        ideal[c][1] += a * t1 + b * t2;
                    }
                    for (std::size_t c = 0; c < 3; ++c) {
                        const std::size_t i = at[c], j = at[(c + 1) % 3];
                        if (i == j)
                            continue;
                        const std::size_t d = (c + 1) % 3;
                        const std::array<double, 2> g{(ideal[d][0] - off[d][0]) - (ideal[c][0] - off[c][0]),
                                                      (ideal[d][1] - off[d][1]) - (ideal[c][1] - off[c][1])};
                        const Point e{was[d][0] - was[c][0], was[d][1] - was[c][1], was[d][2] - was[c][2]};
                        const double weight = 1.0 / std::sqrt(std::fmax(dot(e, e), 1e-4));
                        edges[i].push_back({j, g, weight});
                        edges[j].push_back({i, {-g[0], -g[1]}, weight});
                    }
                }
                for (std::size_t c = 0; c < 3; ++c) {
                    want[at[c]][0] += ideal[c][0] - off[c][0], want[at[c]][1] += ideal[c][1] - off[c][1];
                    ++wants[at[c]];
                }
            }
        }
    // (L + w I) u = b + w anchor, by conjugate gradients, each picture axis alone: L the corners' edges' Laplacian
    const std::size_t n = want.size();
    constexpr double w = 1e-3;
    std::vector<std::array<double, 2>> solved(n);
    for (std::size_t axis = 0; axis < 2; ++axis) {
        std::vector<double> x(n), b(n), r(n), p(n), q(n);
        for (std::size_t i = 0; i < n; ++i) {
            x[i] = want[i][axis] / wants[i];
            b[i] = w * x[i];
            for (const Edge &e : edges[i])
                b[i] -= e.weight * e.want[axis]; // (an edge i->j wants u_j - u_i = want)
        }
        const auto apply = [&](const std::vector<double> &v, std::vector<double> &out) {
            for (std::size_t i = 0; i < n; ++i) {
                double sum = w * v[i];
                for (const Edge &e : edges[i])
                    sum += e.weight * (v[i] - v[e.to]);
                out[i] = sum;
            }
        };
        apply(x, q);
        double rr = 0.0, bb = 0.0;
        for (std::size_t i = 0; i < n; ++i)
            r[i] = b[i] - q[i], p[i] = r[i], rr += r[i] * r[i], bb += b[i] * b[i];
        for (int k = 0; k < 4000 && rr > 1e-18 * (bb + 1.0); ++k) {
            apply(p, q);
            double pq = 0.0;
            for (std::size_t i = 0; i < n; ++i)
                pq += p[i] * q[i];
            if (!(pq > 0.0))
                break;
            const double alpha = rr / pq;
            double next = 0.0;
            for (std::size_t i = 0; i < n; ++i)
                x[i] += alpha * p[i], r[i] -= alpha * q[i], next += r[i] * r[i];
            for (std::size_t i = 0; i < n; ++i)
                p[i] = r[i] + (next / rr) * p[i];
            rr = next;
        }
        for (std::size_t i = 0; i < n; ++i)
            solved[i][axis] = x[i];
    }
    std::size_t k = 0;
    for (Kh1Relay &o : objects)
        for (std::size_t s = 0; s < o.packets.size() && s < o.own.size() && s < o.sized.size(); ++s) {
            if (o.own[s].size() != o.sized[s].size())
                continue;
            const std::size_t count =
                std::min(khdays::assets::kh1::strip_triangles(o.own[s]).size(), o.packets[s].triangles.size());
            for (std::size_t t = 0; t < count; ++t, ++k)
                for (std::size_t c = 0; c < 3; ++c) {
                    o.packets[s].triangles[t].corners[c].s = static_cast<float>(solved[of[k][c]][0] + offs[k][c][0]);
                    o.packets[s].triangles[t].corners[c].t = static_cast<float>(solved[of[k][c]][1] + offs[k][c][1]);
                }
        }
}

// A KH1 room's skies (the .bin's entries 2 and 3, the remaster's kh1map/<room>/bin/-<offset>.gvbl), each group a
// blended packet (PRIM 0x25c: ABE, no FGE) of its picture (-<offset>.dds there), repeated: a group's CLAMP word (+0x18,
// 0 or 5) is not read by the exe's upload (sub_14019F110), and al00_05's ring runs u -3 to 1 under a 5.
// One `hide_sky` names keeps its place, empty (the second's turn and the keys count from it)
void load_kh1_skies(Map &map, const std::vector<std::uint8_t> &bin, const std::string &stem, std::string &report)
{
    namespace kh1 = khdays::assets::kh1;
    const auto entries = kh1::bin_entries(bin.data(), bin.size());
    for (std::size_t k = 0; k < kh1::kSkyEntries.size(); ++k) {
        const std::size_t e = kh1::kSkyEntries[k];
        if (e >= entries.size() || entries[e].size == 0)
            continue;
        if (map.sky_off[k]) {
            map.skies.emplace_back();
            map.sky_names.emplace_back("off");
            report += " sky " + std::to_string(k + 1) + " off;";
            continue;
        }
        char name[32];
        std::snprintf(name, sizeof(name), "/bin/-%x.gvbl", entries[e].offset);
        std::string path;
        const auto gvbl = read_mod_file(stem + name, path);
        if (gvbl.empty()) {
            report += " no " + stem + name + ": its sky not drawn (run the HD tool again);";
            continue;
        }
        std::vector<Packet> sky;
        std::uint32_t first = 0;
        for (const kh1::RawSkyGroup &group : kh1::read_sky(gvbl.data(), gvbl.size())) {
            Packet packet;
            packet.alpha = true;
            packet.first = first;
            char picture[32];
            std::snprintf(picture, sizeof(picture), "/bin/-%x.dds", group.picture);
            char found[512];
            try {
                if (!khdays_mods_find((stem + picture).c_str(), found, static_cast<int>(sizeof(found))))
                    throw std::runtime_error("no mod has it");
                const KhdaysTextureBlocks *levels = nullptr;
                khdays::assets::DecodedTexture texels;
                read_map_picture(found, levels, texels);
                const std::string key = stem + picture + "#sky";
                packet.replacement =
                    levels != nullptr ? register_levels(key, levels, 0) : register_picture(key, texels, 0);
            } catch (const std::exception &why) {
                khdays_log("kh1 map: %s%s (%s); its sky drawn in its vertex colours", stem.c_str(), picture,
                           why.what());
            }
            add_kh1_strips(group.vertices, packet);
            if (map.sky_ends[k]) // (a blended triangle's picture always repeats: kept a 256th inside its ends)
                for (Triangle &t : packet.triangles)
                    for (Corner &c : t.corners)
                        c.t = std::clamp(c.t, kTexels / 256.0F, kTexels * 255.0F / 256.0F);
            first += static_cast<std::uint32_t>(packet.triangles.size());
            sky.push_back(std::move(packet));
        }
        map.skies.push_back(std::move(sky));
        map.sky_names.push_back(name + 6);
    }
}

// A KH1 model's picture 0 with its face patch (`kh1_face`): frame `frame` of its strip (-<model + 0x200>.dds, frames
// two thirds as tall as it is wide, from its top) over the picture's lower left, where its eyes are (the Doorknob's:
// the strip 192 wide, the eyes in xa_aw_1090's -1c0 0..192 by 128..256; inferred from the pictures, KH1's copy not
// read)
int kh1_face_picture(const std::string &base, const std::string &strip, int frame)
{
    const std::string key = base + "#face" + std::to_string(frame);
    if (const int known = khdays_textures_known(key.c_str()); known >= 0)
        return known;
    char found[512], found_strip[512];
    try {
        if (!khdays_mods_find(base.c_str(), found, static_cast<int>(sizeof(found))) ||
            !khdays_mods_find(strip.c_str(), found_strip, static_cast<int>(sizeof(found_strip))))
            throw std::runtime_error("no mod has it");
        khdays::assets::DecodedTexture texels = khdays::assets::read_dds(u8(found));
        const khdays::assets::DecodedTexture eyes = khdays::assets::read_dds(u8(found_strip));
        const int fw = eyes.width, fh = eyes.width * 2 / 3;
        if (fw > texels.width || fh > texels.height || (frame + 1) * fh > eyes.height)
            throw std::runtime_error("its strip has no frame " + std::to_string(frame) + " of its picture's size");
        for (int y = 0; y < fh; ++y)
            std::copy_n(&eyes.rgba[(static_cast<std::size_t>(frame * fh + y) * eyes.width) * 4],
                        static_cast<std::size_t>(fw) * 4,
                        &texels.rgba[(static_cast<std::size_t>(texels.height - fh + y) * texels.width) * 4]);
        for (std::size_t i = 3; i < texels.rgba.size(); i += 4)
            texels.rgba[i] = texels.rgba[i] > 0 ? 255 : 0;
        return register_picture(key, texels, 0);
    } catch (const std::exception &e) {
        khdays_log("kh1 map: %s's face %d from %s (%s); drawn as it is", base.c_str(), frame, strip.c_str(), e.what());
    }
    return -1;
}

// A picture's hues turned by `degrees`, each texel's lightest and darkest channel kept (its value and fullness)
void turn_hue(khdays::assets::DecodedTexture &texels, float degrees)
{
    const float turn = degrees / 60.0F;
    for (std::size_t i = 0; i + 3 < texels.rgba.size(); i += 4) {
        const float r = texels.rgba[i], g = texels.rgba[i + 1], b = texels.rgba[i + 2];
        const float hi = std::max({r, g, b}), lo = std::min({r, g, b}), span = hi - lo;
        if (span <= 0.0F)
            continue;
        const float sixth = hi == r ? (g - b) / span : hi == g ? 2.0F + (b - r) / span : 4.0F + (r - g) / span;
        for (std::size_t k = 0; k < 3; ++k) { // (each channel from how far the hue is from its own: 0, 2 and 4)
            float off = std::fabs(std::remainder(sixth + turn - 2.0F * static_cast<float>(k), 6.0F));
            off = std::clamp(2.0F - off, 0.0F, 1.0F);
            texels.rgba[i + k] = static_cast<std::uint8_t>(std::lround(lo + span * off));
        }
    }
}

// The opaque pass's: TEST_2 0x5010d (ATST GREATER, AREF 0x10: unk_1404DD110, which sub_140182250 queues before the
// opaque list), made GREATER 2 * 16 - 1 of 255 by sub_140385A70
constexpr int kRoomCut = 31;
// A piece's: TEST_2 0x507fd (GREATER 0x7f: unk_1404DD0A0, which sub_140181E70 queues at 40000 before each)
constexpr int kPieceCut = 253;

// A KH1 picture (a mod's file) registered for drawing, -1 when it cannot be had: for the blended pass as the map's
// are; for the opaque one its texels solid, those of alpha `cut` (of 255) or under gone: kRoomCut for a room's strips,
// kPieceCut for a piece's, 0 for an object's (TEST_1 GEQUAL AREF, GREATER 2 AREF - 3 at least 0, AREF the object's own,
// not found). `hue` (`kh1_hue`): its colours turned that many degrees round the wheel, each as light and full as it
// was.
int kh1_picture(const std::string &relative, bool blended, int cut = 0, float hue = 0.0F)
{
    const std::string key = relative +
                            (blended   ? "#blend"
                             : cut > 0 ? "#cut" + std::to_string(cut)
                                       : "#solid") +
                            (hue != 0.0F ? "#hue" + std::to_string(std::lround(hue)) : std::string());
    if (const int known = khdays_textures_known(key.c_str()); known >= 0)
        return known;
    char found[512];
    try {
        if (!khdays_mods_find(relative.c_str(), found, static_cast<int>(sizeof(found))))
            throw std::runtime_error("no mod has it");
        const KhdaysTextureBlocks *levels = nullptr;
        khdays::assets::DecodedTexture texels;
        if (blended && hue == 0.0F)
            read_map_picture(found, levels, texels);
        else
            texels = khdays::assets::read_dds(u8(found));
        if (levels != nullptr)
            return register_levels(key, levels, 0);
        if (hue != 0.0F)
            turn_hue(texels, hue);
        if (!blended)
            for (std::size_t i = 3; i < texels.rgba.size(); i += 4)
                texels.rgba[i] = texels.rgba[i] > cut ? 255 : 0;
        return register_picture(key, texels, 0);
    } catch (const std::exception &e) {
        khdays_log("kh1 map: %s (%s); its strips drawn in their vertex colours", relative.c_str(), e.what());
    }
    return -1;
}

// A `kh1_play` object made a piece standing where its actor does, its corners on their joints, posed each frame by
// its motion (0, or `kh1_motion`'s; kh1_joints). False, its reason in the report, when its kind has no such motion or
// this can't pose it (a vertex weighted over joints, a joint aimed or bent by IK): drawn at rest then.
bool play_kh1_object(Map &map, const std::function<bool(int, khdays::assets::kh1::ObjectMotion *)> &read_motion,
                     const std::vector<std::uint8_t> &cvbl, const khdays::assets::kh1::ObjectModel &model,
                     const khdays::assets::kh1::Actor &actor, float turn,
                     const std::function<int(const khdays::assets::kh1::ObjectModel &, int, bool)> &picture_of,
                     std::string &report)
{
    namespace kh1 = khdays::assets::kh1;
    try {
        auto playing = std::make_shared<Kh1Playing>();
        const auto chosen = map.kh1_motions.find(actor.name);
        const auto pose = map.kh1_poses.find(actor.name);
        if (pose != map.kh1_poses.end())
            playing->held = pose->second.second;
        const int number = pose != map.kh1_poses.end()       ? pose->second.first
                           : chosen != map.kh1_motions.end() ? chosen->second
                                                             : 0;
        if (!read_motion(number, &playing->motion))
            throw std::runtime_error("it has no motion " + std::to_string(number));
        playing->model = model;
        playing->actor = actor;
        (void)kh1::object_joints(model, actor, playing->motion, 0.0F);
        const std::vector<kh1::JointMatrix> unmoved(model.joints.size(),
                                                    kh1::JointMatrix{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
        const kh1::PosedObject local = kh1::pose_object(cvbl.data(), cvbl.size(), model, actor, &unmoved);
        Piece piece;
        std::uint32_t alpha_first = 0;
        for (const kh1::ObjectStrip &strip : local.strips) {
            if (std::find(strip.joints.begin(), strip.joints.end(), -1) != strip.joints.end())
                throw std::runtime_error("a vertex weighted over joints");
            Packet packet;
            packet.alpha = (strip.prim & 0x40U) != 0;
            packet.replacement = picture_of(model, strip.texture, packet.alpha);
            add_kh1_strips(strip.vertices, packet, false); // (one-sided: load_kh1_objects)
            const auto triangles = kh1::strip_triangles(strip.vertices);
            for (std::size_t t = 0; t < triangles.size() && t < packet.triangles.size(); ++t)
                for (std::size_t c = 0; c < 3; ++c)
                    packet.triangles[t].corners[c].bone = strip.joints[triangles[t][c]];
            if (packet.alpha) {
                packet.first = alpha_first;
                alpha_first += static_cast<std::uint32_t>(packet.triangles.size());
            } else {
                piece.opaque_triangles += static_cast<std::uint32_t>(packet.triangles.size());
            }
            piece.packets.push_back(std::move(packet));
        }
        // moved whole as a drawn object's group is where the map is stretched (`stretch_whole group ... at`)
        khdays::assets::days::StretchWhole whole;
        whole.follows = true;
        whole.at = {actor.position[0] * kDaysPerKh2, -actor.position[2] * kDaysPerKh2};
        const auto shift = whole.shift(map.stretches);
        PiecePlace place;
        place.piece = static_cast<int>(map.pieces.size());
        // (its `kh1_place`'s turn, about where it stands)
        const float c = std::cos(turn), s = std::sin(turn);
        const auto x = static_cast<float>(whole.at[0]), z = static_cast<float>(whole.at[1]);
        place.place = kIdentity;
        place.place[0] = place.place[10] = c;
        place.place[2] = -s;
        place.place[8] = s;
        place.place[12] = static_cast<float>(shift[0]) + x - (c * x + s * z);
        place.place[14] = static_cast<float>(shift[2]) + z - (c * z - s * x);
        place.kh1 = std::move(playing);
        map.pieces.push_back(std::move(piece));
        map.places.push_back(std::move(place));
        if (local.skipped != 0)
            report += " object " + actor.name + ": " + std::to_string(local.skipped) + " meshes of kind 10 not drawn;";
        return true;
    } catch (const std::exception &e) {
        report += " object " + actor.name + " not played (" + e.what() + "): at rest;";
        return false;
    }
}

} // namespace

// A KH1 object's joints at the map's `ticks` (KH1 a frame each 60th of a second from its spawn, over again at its
// motion's end: sub_14029F0A0), from KH1's world into the room's as its corners are (add_kh1_strips)
void kh1_joints(const Kh1Playing &playing, double ticks, std::vector<kh2::Mat4> &out)
{
    const double length = playing.motion.length;
    const auto frame = static_cast<float>(length > 0.0 ? std::fmod(std::max(0.0, ticks), length) : 0.0);
    const auto joints = khdays::assets::kh1::object_joints(playing.model, playing.actor, playing.motion, frame);
    out.resize(joints.size());
    constexpr float flip[3] = {1.0F, -1.0F, -1.0F}; // (x, -y, -z)
    for (std::size_t j = 0; j < joints.size(); ++j) {
        const auto &m = joints[j];
        kh2::Mat4 &o = out[j];
        for (std::size_t r = 0; r < 3; ++r) {
            for (std::size_t c = 0; c < 3; ++c)
                o[4 * c + r] = flip[r] * flip[c] * m[4 * r + c];
            o[4 * r + 3] = 0.0F;
            o[12 + r] = flip[r] * m[4 * r + 3] * kDaysPerKh2;
        }
        o[15] = 1.0F;
    }
}

// The first `move_part` whose box holds a place of the map's (its units), as move_parts takes a triangle; none, null
const MapPiece *part_holding(const Map &map, const std::array<float, 3> &p)
{
    for (const MapPiece &part : map.parts)
        if (part.holds(p[0], p[1], p[2]))
            return &part;
    return nullptr;
}

// Where `move_part` puts a place of the model's (KH2 units, the model's axes): a KH1 room's effect with its lamp
std::array<float, 3> moved_place(const Map &map, std::array<float, 3> p)
{
    const MapPiece *part = part_holding(map, {p[0] * kDaysPerKh2, p[1] * kDaysPerKh2, p[2] * kDaysPerKh2});
    if (part == nullptr)
        return p;
    const auto at = part->apply({p[0] * kDaysPerKh2, p[1] * kDaysPerKh2, p[2] * kDaysPerKh2});
    return {static_cast<float>(at[0] / kDaysPerKh2), static_cast<float>(at[1] / kDaysPerKh2),
            static_cast<float>(at[2] / kDaysPerKh2)};
}

namespace {

// The faces a KH1 room's shadow falls on: its collision's (the .bin's first entry) gathered by query mode 0
// (sub_1402BDA80 -> sub_140194720: bit 0 clear; filters sub_140192A60, sub_140192870: bits 1-2 and 0x100 clear) that
// face against the shadow (sub_1402BEAD0); the port's shadow falls straight down, so those facing up. In the model's
// units, binned by x and z (kShadowCell) for `on_kh1_receiver`
struct Kh1Receivers final {
    struct Face final {
        std::array<std::array<float, 3>, 3> c{};
        std::array<float, 3> n{};
    };
    std::vector<Face> faces;
    std::unordered_map<std::int64_t, std::vector<std::uint32_t>> cells;
};
constexpr float kShadowCell = 1.0F;

std::int64_t shadow_cell_key(int x, int z)
{
    return (static_cast<std::int64_t>(x) << 32) ^ static_cast<std::uint32_t>(z);
}

Kh1Receivers kh1_receivers(const std::vector<khdays::assets::kh1::CollisionFace> &faces)
{
    namespace kh1 = khdays::assets::kh1;
    Kh1Receivers out;
    for (const kh1::CollisionFace &f : faces) {
        if ((f.flags & 0x107U) != 0)
            continue;
        Kh1Receivers::Face face;
        for (std::size_t c = 0; c < 3; ++c)
            for (std::size_t k = 0; k < 3; ++k)
                face.c[c][k] = f.corners[c][k] * kDaysPerKh2;
        const auto &c = face.c; // (its corners run about its normal: kh1::read_collision)
        const std::array<float, 3> a{c[1][0] - c[0][0], c[1][1] - c[0][1], c[1][2] - c[0][2]};
        const std::array<float, 3> b{c[2][0] - c[0][0], c[2][1] - c[0][1], c[2][2] - c[0][2]};
        std::array<float, 3> n{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
        const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (length < 1e-9F || n[1] <= 0.0F)
            continue;
        for (float &v : n)
            v /= length;
        face.n = n;
        const auto index = static_cast<std::uint32_t>(out.faces.size());
        const auto lo = [&](std::size_t k) {
            return static_cast<int>(std::floor(std::min({c[0][k], c[1][k], c[2][k]}) / kShadowCell));
        };
        const auto hi = [&](std::size_t k) {
            return static_cast<int>(std::floor(std::max({c[0][k], c[1][k], c[2][k]}) / kShadowCell));
        };
        for (int x = lo(0); x <= hi(0); ++x)
            for (int z = lo(2); z <= hi(2); ++z)
                out.cells[shadow_cell_key(x, z)].push_back(index);
        out.faces.push_back(face);
    }
    return out;
}

// Whether a drawn KH1 triangle lies on a face its shadows fall on: its middle within kOn of one's plane, inside it
// (an assumption: KH1 draws the shadow on the collision itself, sub_1402BEAD0, not on the drawn room)
bool on_kh1_receiver(const Kh1Receivers &r, const Triangle &t)
{
    constexpr float kOn = 0.05F, kEdge = 0.02F; // (Days's units)
    const std::array<float, 3> p{(t.corners[0].x + t.corners[1].x + t.corners[2].x) / 3.0F,
                                 (t.corners[0].y + t.corners[1].y + t.corners[2].y) / 3.0F,
                                 (t.corners[0].z + t.corners[1].z + t.corners[2].z) / 3.0F};
    const auto cell = r.cells.find(shadow_cell_key(static_cast<int>(std::floor(p[0] / kShadowCell)),
                                                   static_cast<int>(std::floor(p[2] / kShadowCell))));
    if (cell == r.cells.end())
        return false;
    for (const std::uint32_t i : cell->second) {
        const Kh1Receivers::Face &f = r.faces[i];
        const auto &c = f.c;
        float d = 0.0F;
        for (std::size_t k = 0; k < 3; ++k)
            d += f.n[k] * (p[k] - c[0][k]);
        if (std::fabs(d) > kOn)
            continue;
        bool inside = true; // (each edge's side, the plane's normal about it; kEdge outside kept)
        for (std::size_t e = 0; e < 3 && inside; ++e) {
            const auto &u = c[e], &v = c[(e + 1) % 3];
            const std::array<float, 3> edge{v[0] - u[0], v[1] - u[1], v[2] - u[2]};
            const std::array<float, 3> out{edge[1] * f.n[2] - edge[2] * f.n[1], edge[2] * f.n[0] - edge[0] * f.n[2],
                                           edge[0] * f.n[1] - edge[1] * f.n[0]};
            const float olen = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
            float s = 0.0F;
            for (std::size_t k = 0; k < 3; ++k)
                s += out[k] * (p[k] - u[k]);
            inside = olen < 1e-9F || s / olen <= kEdge;
        }
        if (inside)
            return true;
    }
    return false;
}

Kh1Receivers kh1_receivers(const std::vector<std::uint8_t> &bin)
{
    namespace kh1 = khdays::assets::kh1;
    try {
        return kh1_receivers(kh1::read_collision(bin.data(), bin.size(), kh1::kCollisionEntry));
    } catch (const std::exception &) {
        return {}; // (no collision: nothing takes a shadow, as in KH1)
    }
}

// A packet of KH1's as packets of its runs of triangles on (or off) a face its shadows fall on (`no_shadow` the
// others), in its order, each put in `packets` with its group (an alpha run's first triangle counted on)
void add_kh1_receiving_runs(Packet packet, const Kh1Receivers &receivers, int group, std::vector<Packet> &packets,
                            std::vector<int> &packet_group, std::uint32_t &alpha_triangles, kh2::DrawOctreeEntry &entry)
{
    std::vector<Triangle> all = std::move(packet.triangles);
    for (std::size_t start = 0; start < all.size();) {
        const bool receives = on_kh1_receiver(receivers, all[start]);
        std::size_t end = start + 1;
        while (end < all.size() && on_kh1_receiver(receivers, all[end]) == receives)
            ++end;
        Packet run = packet;
        run.triangles.assign(all.begin() + static_cast<std::ptrdiff_t>(start),
                             all.begin() + static_cast<std::ptrdiff_t>(end));
        run.no_shadow = !receives;
        if (run.alpha) {
            run.first = alpha_triangles;
            alpha_triangles += static_cast<std::uint32_t>(run.triangles.size());
        }
        entry.packets.push_back(static_cast<int>(packets.size()));
        packet_group.push_back(group);
        packets.push_back(std::move(run));
        start = end;
    }
}

// A `kh1_eyes` object just made a piece (play_kh1_object): its packets showing its face picture (`shown`), and that
// picture with each frame of its strip the line names (kh1_face_picture), switched as the game model's eyes change
void follow_eyes(Map &map, Map::Kh1Eyes &eyes, const std::string &folder, const khdays::assets::kh1::ObjectModel &model,
                 int shown, std::string &report)
{
    eyes.piece = static_cast<int>(map.pieces.size()) - 1;
    const auto &packets = map.pieces.back().packets;
    for (std::size_t p = 0; p < packets.size(); ++p)
        if (shown >= 0 && packets[p].replacement == shown)
            eyes.packets.push_back(p);
    char dds[32], strip[32];
    std::snprintf(dds, sizeof(dds), "/-%x.dds", static_cast<unsigned>(model.model) + 0x100);
    std::snprintf(strip, sizeof(strip), "/-%x.dds", static_cast<unsigned>(model.model) + 0x200);
    for (const auto &[texture, frame] : eyes.frames) // (none: its own picture, the one the packets show unpatched)
        eyes.pictures.emplace_back(texture, frame < 0 ? shown : kh1_face_picture(folder + dds, folder + strip, frame));
    report += " its eyes following the game's (" + std::to_string(eyes.packets.size()) + " strips);";
}

} // namespace

// A KH1 room's `objects` (kh1::read_actors, pose_object): each posed where its program places it, one draw entry shown
// whatever the groups, its strips packets of its pictures (kh1map/<area>/-<model + 0x100 + texture>.dds), moved whole
// by the stretches as far as its place is (a group of its own past the map's 64, `stretch_whole group` there)
void load_kh1_objects(Map &map, std::vector<int> &packet_group, std::uint32_t &alpha_triangles, std::string &report)
{
    namespace kh1 = khdays::assets::kh1;
    if (map.kh1_objects.empty())
        return;
    const std::string stem = map.file.substr(0, map.file.find_last_of('/') + 1) + map.kh1_area;
    std::string path;
    std::vector<std::uint8_t> ard;
    std::vector<kh1::Actor> actors;
    if (!map.kh1_area.empty()) {
        ard = read_mod_file(stem + ".ard", path);
        if (ard.empty()) {
            report += " no " + stem + ".ard: its objects not drawn (run the HD tool again);";
            return;
        }
        try {
            actors = kh1::read_actors(ard.data(), ard.size(), map.kh1_program);
        } catch (const std::exception &e) {
            report += " " + stem + ".ard: " + e.what() + ";";
            return;
        }
    }
    // an object's pictures: -<its model + 0x100 + texture>.dds in its folder (the area's, or a `kh1_model`'s own)
    // (with `kh1_hue`, by its degrees too)
    std::map<std::tuple<std::string, int, float>, int> pictures[2];
    const auto pictures_in = [&](const std::string &folder, int face, float hue) {
        return [&pictures, folder, face, hue](const kh1::ObjectModel &model, int texture, bool alpha) {
            const int number = static_cast<int>(model.model) + 0x100 + texture;
            if (face >= 0 && texture == 0 && !alpha) {
                char dds[32], strip[32];
                std::snprintf(dds, sizeof(dds), "/-%x.dds", static_cast<unsigned>(number));
                std::snprintf(strip, sizeof(strip), "/-%x.dds", static_cast<unsigned>(model.model) + 0x200);
                return kh1_face_picture(folder + dds, folder + strip, face);
            }
            auto &known_ones = pictures[alpha ? 1 : 0];
            auto known = known_ones.find({folder, number, hue});
            if (known == known_ones.end()) {
                char dds[32];
                std::snprintf(dds, sizeof(dds), "/-%x.dds", static_cast<unsigned>(number));
                known =
                    known_ones.emplace(std::make_tuple(folder, number, hue), kh1_picture(folder + dds, alpha, 0, hue))
                        .first;
            }
            return known->second;
        };
    };
    // a piece's pictures: -<its group's picture>.dds beside the area's objects' (the .ard's offsets), opaque
    std::map<std::uint32_t, int> piece_pictures;
    const auto piece_picture = [&](int number) {
        const auto n = static_cast<std::uint32_t>(number);
        auto known = piece_pictures.find(n);
        if (known == piece_pictures.end()) {
            char dds[32];
            std::snprintf(dds, sizeof(dds), "/-%x.dds", n);
            known = piece_pictures.emplace(n, kh1_picture(stem + dds, false, kPieceCut)).first;
        }
        return known->second;
    };
    // a piece's group wholly under the pieces' alpha test (a conifer's shadow, 0x33 at every corner): KH1 shows none
    const auto cut_whole = [](const kh1::RawSkyGroup &g) {
        return std::all_of(g.vertices.begin(), g.vertices.end(),
                           [](const kh1::RawVertex &v) { return v.color[3] < 0x80; });
    };
    int drawn = 0, played = 0;
    // (`tile` objects held to the end, their pictures laid again together: relay_kh1_pictures)
    struct Relaid final {
        Kh1Relay relay;
        Kh1Receivers receivers;
        int group = 0;
        kh2::DrawOctreeEntry entry;
        khdays::assets::days::StretchWhole whole;
    };
    std::vector<Relaid> relaid_objects;
    for (const std::string &name : map.kh1_objects) {
        const auto file = map.kh1_models.find(name);
        const bool own = file != map.kh1_models.end(); // (a `kh1_model`: its own file, standing at its `kh1_place`)
        kh1::Actor own_actor;
        own_actor.name = name;
        own_actor.scale = {1.0F, 1.0F, 1.0F};
        const auto actor = own ? &own_actor : [&]() -> const kh1::Actor * {
            const auto a = named_actor(actors, name);
            return a == actors.end() ? nullptr : &*a;
        }();
        try {
            if (actor == nullptr)
                throw std::runtime_error(map.kh1_area.empty() ? "no `objects` area nor `kh1_model` names it"
                                                              : "not in program " + std::to_string(map.kh1_program));
            if (own && map.kh1_places.count(name) == 0)
                throw std::runtime_error("a `kh1_model` needs its `kh1_place` (KH1 places it by script)");
            // `kh1_place`: posed there and sized, then turned about that place (KH1's y turns the other way)
            kh1::Actor placed = *actor;
            float turn = 0.0F;
            std::array<float, 2> tilt{};
            if (const auto p = map.kh1_places.find(name); p != map.kh1_places.end()) {
                for (std::size_t a = 0; a < 3; ++a) {
                    placed.scale[a] *= p->second.scale[a];
                    placed.position[a] = (a == 0 ? 1.0F : -1.0F) * p->second.to[a] / kDaysPerKh2;
                }
                turn = p->second.turn;
                tilt = p->second.tilt;
            } else if (const MapPiece *part =
                           part_holding(map, {placed.position[0] * kDaysPerKh2, -placed.position[1] * kDaysPerKh2,
                                              -placed.position[2] * kDaysPerKh2})) {
                // (none: as KH1 places it, moved, sized and turned with the part it stands in, as its doorway)
                const auto q = part->apply({placed.position[0] * kDaysPerKh2, -placed.position[1] * kDaysPerKh2,
                                            -placed.position[2] * kDaysPerKh2});
                for (std::size_t a = 0; a < 3; ++a) {
                    placed.scale[a] *= static_cast<float>(std::fabs(part->scale[a]));
                    placed.position[a] = (a == 0 ? 1.0F : -1.0F) * static_cast<float>(q[a]) / kDaysPerKh2;
                }
                turn = static_cast<float>(part->move.turn);
            }
            const float c = std::cos(-turn), sn = std::sin(-turn);
            const auto turned = [&](std::vector<kh1::RawVertex> &vertices) {
                for (kh1::RawVertex &v : vertices) {
                    const float x = v.position[0] - placed.position[0], z = v.position[2] - placed.position[2];
                    v.position[0] = placed.position[0] + c * x + sn * z;
                    v.position[2] = placed.position[2] - sn * x + c * z;
                }
            };
            const auto place = map.kh1_places.find(name);
            const Map::Kh1Place *how = place != map.kh1_places.end() ? &place->second : nullptr;
            // (`tile`: each strip's corners as KH1 places it too, its pictures laid from those: relay_kh1_pictures)
            const bool relaid = how != nullptr && how->tile;
            std::vector<std::vector<kh1::RawVertex>> unsized;
            kh1::PosedObject posed;
            kh1::ObjectModel model;
            std::function<int(const kh1::ObjectModel &, int, bool)> picture_of;
            char file_name[32], cvbl_name[32];
            if (actor->piece) {
                std::uint32_t at = 0;
                if (!kh1::read_piece_model(ard.data(), ard.size(), actor->kind, &at))
                    throw std::runtime_error("its item has no model");
                std::snprintf(file_name, sizeof(file_name), "/-%x.gvbl", at);
                const auto gvbl = read_mod_file(stem + file_name, path);
                if (gvbl.empty())
                    throw std::runtime_error("no " + stem + file_name + " (run the HD tool again)");
                auto groups = kh1::read_sky(gvbl.data(), gvbl.size());
                std::erase_if(groups, cut_whole);
                if (relaid) {
                    auto own_place = groups;
                    kh1::pose_piece(own_place, *actor);
                    for (const kh1::RawSkyGroup &g : own_place)
                        unsized.push_back(g.vertices);
                }
                kh1::pose_piece(groups, placed);
                for (kh1::RawSkyGroup &g : groups) {
                    kh1::ObjectStrip &strip = posed.strips.emplace_back();
                    strip.texture = -static_cast<int>(g.picture) - 1; // (its own picture: piece_picture)
                    strip.vertices = std::move(g.vertices);
                }
            } else {
                const std::string folder = own ? file->second : stem;
                std::vector<std::uint8_t> mdls, mset;
                if (own) {
                    mdls = read_mod_file(folder + ".mdls", path);
                    if (mdls.empty())
                        throw std::runtime_error("no " + folder + ".mdls (run the HD tool again)");
                    if (!kh1::read_mdls_model(mdls.data(), mdls.size(), &model))
                        throw std::runtime_error(folder + ".mdls has no model");
                } else if (!kh1::read_object_model(ard.data(), ard.size(), actor->kind, &model)) {
                    throw std::runtime_error("its kind has no model");
                }
                std::snprintf(cvbl_name, sizeof(cvbl_name), "/-%x.cvbl", model.model);
                const auto cvbl = read_mod_file(folder + cvbl_name, path);
                if (cvbl.empty())
                    throw std::runtime_error("no " + folder + cvbl_name + " (run the HD tool again)");
                const auto face = map.kh1_faces.find(name);
                const auto hue = map.kh1_hues.find(name);
                picture_of = pictures_in(folder, face != map.kh1_faces.end() ? face->second : -1,
                                         hue != map.kh1_hues.end() ? hue->second : 0.0F);
                if (std::find(map.kh1_playing.begin(), map.kh1_playing.end(), name) != map.kh1_playing.end()) {
                    if (own)
                        mset = read_mod_file(folder + ".mset", path);
                    const auto read_motion = [&](int number, kh1::ObjectMotion *out) {
                        return own ? !mset.empty() && kh1::read_mset_motion(mset.data(), mset.size(), number, out)
                                   : kh1::read_object_motion(ard.data(), ard.size(), actor->kind, number, out);
                    };
                    if (play_kh1_object(map, read_motion, cvbl, model, placed, turn, picture_of, report)) {
                        ++played;
                        map.places.back().actor =
                            std::find(map.kh1_actors.begin(), map.kh1_actors.end(), name) != map.kh1_actors.end();
                        if (const auto eyes = map.kh1_eyes.find(name);
                            eyes != map.kh1_eyes.end() && face != map.kh1_faces.end())
                            follow_eyes(map, eyes->second, folder, model, picture_of(model, 0, false), report);
                        continue;
                    }
                }
                std::vector<kh1::JointMatrix> held; // (`kh1_pose`)
                if (const auto pose = map.kh1_poses.find(name); pose != map.kh1_poses.end()) {
                    kh1::ObjectMotion motion;
                    if (own)
                        mset = read_mod_file(folder + ".mset", path);
                    const int n = pose->second.first;
                    if (own ? mset.empty() || !kh1::read_mset_motion(mset.data(), mset.size(), n, &motion)
                            : !kh1::read_object_motion(ard.data(), ard.size(), actor->kind, n, &motion))
                        throw std::runtime_error("it has no motion " + std::to_string(n));
                    held = kh1::object_joints(model, placed, motion, pose->second.second);
                }
                posed = kh1::pose_object(cvbl.data(), cvbl.size(), model, placed, held.empty() ? nullptr : &held);
                if (relaid)
                    for (kh1::ObjectStrip &strip : kh1::pose_object(cvbl.data(), cvbl.size(), model, *actor).strips)
                        unsized.push_back(std::move(strip.vertices));
            }
            // (`knots`: the map's places, y up and z KH1's the other way; such an object is neither turned nor tilted)
            std::vector<std::vector<kh1::RawVertex>> sized;
            if (how != nullptr) {
                for (kh1::ObjectStrip &strip : posed.strips)
                    for (kh1::RawVertex &v : strip.vertices)
                        for (std::size_t a = 0; a < 3; ++a) {
                            const float sign = a == 0 ? 1.0F : -1.0F;
                            v.position[a] =
                                sign *
                                static_cast<float>(knot_place(how->knots[a], sign * v.position[a] * kDaysPerKh2)) /
                                kDaysPerKh2;
                        }
                if (relaid)
                    for (const kh1::ObjectStrip &strip : posed.strips)
                        sized.push_back(strip.vertices);
            }
            // (`tilt`: in the map's axes, y up and z KH1's the other way: about x, then z, through its place)
            if (tilt[0] != 0.0F || tilt[1] != 0.0F)
                for (kh1::ObjectStrip &strip : posed.strips)
                    for (kh1::RawVertex &v : strip.vertices) {
                        float x = v.position[0] - placed.position[0], y = placed.position[1] - v.position[1],
                              z = placed.position[2] - v.position[2];
                        const float cx = std::cos(tilt[0]), sx = std::sin(tilt[0]);
                        const float cz = std::cos(tilt[1]), sz = std::sin(tilt[1]);
                        const float y1 = cx * y - sx * z;
                        z = sx * y + cx * z;
                        y = y1;
                        const float x1 = cz * x - sz * y;
                        y = sz * x + cz * y;
                        x = x1;
                        v.position[0] = placed.position[0] + x;
                        v.position[1] = placed.position[1] - y;
                        v.position[2] = placed.position[2] - z;
                    }
            if (turn != 0.0F)
                for (kh1::ObjectStrip &strip : posed.strips)
                    turned(strip.vertices);
            const int group = 64 + drawn++;
            kh2::DrawOctreeEntry entry;
            entry.group = -1;
            entry.box = {INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
            // its shadows on its own collision's faces as the room's (a piece's, in the area's query, sub_1402BDA80);
            // a model with none in the room's collision takes none (sub_1402BEAD0 draws on those faces alone)
            const Kh1Receivers receivers =
                actor->piece ? kh1_receivers(kh1::read_piece_collision(ard.data(), ard.size(), placed, turn))
                             : Kh1Receivers{};
            std::vector<Packet> packets(posed.strips.size());
            std::vector<int> strip_pictures;
            for (std::size_t s = 0; s < posed.strips.size(); ++s) {
                const kh1::ObjectStrip &strip = posed.strips[s];
                Packet &packet = packets[s];
                packet.alpha = (strip.prim & 0x40U) != 0;
                packet.replacement = strip.texture < 0 ? piece_picture(-strip.texture - 1)
                                                       : picture_of(model, strip.texture, packet.alpha);
                strip_pictures.push_back(strip.texture);
                // (a piece's strip one-sided as the room's: sub_14019E020, its slots' marker 0x41260001; an object's
                // always: sub_1401DE700 culls by bit 7 of 16 x its mesh's kind, 8 to 10, sub_1401D4070)
                add_kh1_strips(strip.vertices, packet, actor->piece && !kh1::strip_one_sided(strip.vertices));
                for (const kh1::RawVertex &v : strip.vertices)
                    for (std::size_t a = 0; a < 3; ++a) {
                        entry.box[a] = std::fmin(entry.box[a], v.position[a]);
                        entry.box[a + 3] = std::fmax(entry.box[a + 3], v.position[a]);
                    }
            }
            khdays::assets::days::StretchWhole whole;
            whole.group = group;
            whole.follows = true;
            whole.at = {placed.position[0] * kDaysPerKh2, -placed.position[2] * kDaysPerKh2};
            if (relaid) {
                Relaid &held = relaid_objects.emplace_back();
                held.relay = {std::move(unsized), std::move(sized), std::move(strip_pictures), *actor, placed,
                              std::move(packets)};
                held.receivers = receivers;
                held.group = group;
                held.entry = std::move(entry);
                held.whole = whole;
            } else {
                const std::size_t before = map.background.size();
                for (Packet &packet : packets)
                    add_kh1_receiving_runs(std::move(packet), receivers, group, map.background, packet_group,
                                           alpha_triangles, entry);
                if (how != nullptr && !how->on.empty() && map.prop) {
                    for (std::size_t p = before; p < map.background.size(); ++p)
                        map.background[p].on = static_cast<int>(map.prop_shapes.size());
                    map.prop_shapes.push_back({.name = how->on});
                }
                map.octree.entries.push_back(std::move(entry));
                map.wholes.push_back(whole);
            }
            if (posed.skipped != 0)
                report += " object " + name + ": " + std::to_string(posed.skipped) + " meshes of kind 10 not drawn;";
        } catch (const std::exception &e) {
            report += " object " + name + ": " + e.what() + ";";
        }
    }
    if (!relaid_objects.empty()) {
        std::vector<Kh1Relay> relays;
        for (Relaid &held : relaid_objects)
            relays.push_back(std::move(held.relay));
        relay_kh1_pictures(relays);
        for (std::size_t i = 0; i < relaid_objects.size(); ++i) {
            Relaid &held = relaid_objects[i];
            for (Packet &packet : relays[i].packets)
                add_kh1_receiving_runs(std::move(packet), held.receivers, held.group, map.background, packet_group,
                                       alpha_triangles, held.entry);
            map.octree.entries.push_back(std::move(held.entry));
            map.wholes.push_back(held.whole);
        }
    }
    report += " " + std::to_string(drawn + played) + " KH1 objects (" + std::to_string(played) + " moving);";
}

namespace {

// A KH1 room's effects started as its area loads (sub_140192520 -> sub_1401E1100): the places of its .bin's entry 6
// whose group is the area + 1, each naming its .dpx's (entry 5's, kh1fx/<room>.dpx) directory number; a number the .dpx
// lacks starts nothing (sub_1401E0100). With them, `kh1_script_effect`'s: entry 8's places of those keys in the same
// group, naming entry 7's .dpx's (kh1fx/<room>_7.dpx), which KH1's scripts start (syscall 163, not run here)
void load_kh1_effects(Map &map, const std::vector<std::uint8_t> &bin, std::string &report)
{
    namespace kh1 = khdays::assets::kh1;
    if (map.kh1_wdt_area < 0)
        return;
    const std::size_t slash = map.file.find_last_of('/') + 1;
    const std::string stem = "kh1fx/" + map.file.substr(slash, map.file.size() - 4 - slash);
    const auto load = [&](bool script) {
        const std::vector<std::uint32_t> &keys = script ? map.kh1_script_effects : map.kh1_effects_off;
        if (script && keys.empty())
            return;
        std::vector<kh1::EffectPlace> places;
        try {
            for (const kh1::EffectPlace &p : kh1::read_effect_places(
                     bin.data(), bin.size(), script ? kh1::kScriptEffectPlaceEntry : kh1::kEffectPlaceEntry))
                if (p.group == map.kh1_wdt_area + 1 &&
                    (std::find(keys.begin(), keys.end(), p.key) != keys.end()) == script)
                    places.push_back(p);
        } catch (const std::exception &x) {
            report += std::string(" its effects' places not read (") + x.what() + ");";
            return;
        }
        if (places.empty())
            return;
        const std::string file = stem + (script ? "_7.dpx" : ".dpx");
        std::string why;
        std::unique_ptr<fx::Effects> &effects = script ? map.script_effects : map.effects;
        effects = fx::Effects::load(file, "kh2 map", why, 0);
        if (effects == nullptr) {
            report += " its effects not played (" + why + "; the HD tool's --kh1 installs " + file + ");";
            return;
        }
        const auto &elements = effects->elements();
        int lacking = 0, started = 0;
        for (const kh1::EffectPlace &p : places) {
            const auto it = std::find_if(elements.begin(), elements.end(),
                                         [&](const kh2::EffectElement &e) { return e.number == p.id; });
            if (it == elements.end()) {
                ++lacking;
                continue;
            }
            Kh1EffectStart s;
            s.element = static_cast<std::size_t>(it - elements.begin());
            s.place = p.place;
            s.scale = p.scale;
            s.colour = p.colour;
            s.script = script;
            const auto &behind = map.kh1_effects_behind;
            s.behind = std::find(behind.begin(), behind.end(), p.key) != behind.end();
            s.key = p.key;
            s.number = p.id;
            for (const Kh1EffectPlacing &placing : map.kh1_effect_places)
                if (placing.key == p.key && placing.element == p.id && !script)
                    s.placed = true, s.at = placing.at, s.size = placing.size, s.over = placing.over;
            for (std::size_t a = 0; a < 3; ++a) // (0x10000 a turn)
                s.turn[a] = static_cast<float>(p.turn[a] * (2.0 * 3.14159265358979323846 / 65536.0));
            map.kh1_effects.push_back(s);
            ++started;
        }
        report += " " + std::to_string(started) + (script ? " KH1 script effects (" : " KH1 effects (") +
                  std::to_string(lacking) + " naming none);";
    };
    load(false);
    load(true);
}

} // namespace

Kh1Model kh1_model(const std::string &file, const std::vector<std::uint8_t> &bin)
{
    namespace kh1 = khdays::assets::kh1;
    Kh1Model out;
    const std::string stem = file.substr(0, file.size() - 4);
    std::string path;
    const auto img = read_mod_file(stem + ".img", path);
    const auto entries = kh1::bin_entries(bin.data(), bin.size());
    if (img.empty() || entries.size() <= kh1::kModelEntry)
        throw std::runtime_error("no " + stem + ".img beside it, or its .bin has no model");
    char name[32];
    std::snprintf(name, sizeof(name), "/bin/-%x.mvbl", entries[kh1::kModelEntry].offset);
    const auto mvbl = read_mod_file(stem + name, path);
    if (mvbl.empty())
        throw std::runtime_error("no " + stem + name);
    const kh1::RawRoom room = kh1::read_room(mvbl.data(), mvbl.size(), img.data(), img.size(), bin.data(), bin.size());
    // each texture's picture, by pass (0 opaque, 1 blended)
    std::vector<std::array<int, 2>> ids(room.textures.size(), {-2, -2});
    int &missing = out.missing;
    const auto picture = [&](int texture, bool blended) {
        int &id = ids[static_cast<std::size_t>(texture)][blended ? 1 : 0];
        if (id == -2) {
            const kh1::RawTexture &t = room.textures[static_cast<std::size_t>(texture)];
            id = kh1_picture(stem + (t.in_bin ? "/bin/" : "/") + t.picture + ".dds", blended, kRoomCut);
            missing += id < 0 ? 1 : 0;
        }
        return id;
    };
    out.settings = kh1::read_settings(img.data(), img.size());
    const kh1::RoomSettings &settings = out.settings;
    const Kh1Receivers receivers = kh1_receivers(bin);
    std::uint32_t alpha_triangles = 0;
    for (const kh1::RawMesh &mesh : room.meshes) {
        kh2::DrawOctreeEntry entry;
        entry.group = mesh.group;
        for (std::size_t a = 0; a < 6; ++a)
            entry.box[a] = mesh.box[a];
        for (const kh1::RawItem &item : mesh.items) {
            Packet packet;
            packet.alpha = mesh.slot == 1 || (item.prim & 0x40U) != 0;
            packet.texture = item.texture;
            if (item.texture >= 0) {
                const kh1::RawTexture &t = room.textures[static_cast<std::size_t>(item.texture)];
                packet.repeat_s = t.repeat_u;
                packet.repeat_t = t.repeat_v;
                packet.replacement = picture(item.texture, packet.alpha);
            }
            // its scroll: the vertices' slot k (their end word's bits 16-31; the remaster's room shader adds
            // LocalProjection[k + 1]'s w column to u, v) moves by the settings' speed k - 1 a V-blank, 0 none
            const std::uint32_t slot = item.vertices.empty() ? 0U : item.vertices.front().ends >> 16;
            if (slot >= 1 && slot <= settings.scroll.size()) {
                packet.scroll_s = settings.scroll[slot - 1][0] * kTexels;
                packet.scroll_t = settings.scroll[slot - 1][1] * kTexels;
            }
            add_kh1_strips(item.vertices, packet, !kh1::strip_one_sided(item.vertices));
            add_kh1_receiving_runs(std::move(packet), receivers, mesh.group, out.packets, out.packet_group,
                                   alpha_triangles, entry);
        }
        out.entries.push_back(std::move(entry));
    }
    return out;
}

namespace {

// What a KH1 room colours its characters with: the colour its collision's face beneath them names (kh1::ground_colour,
// sub_140191F40) of the room's sixteen (the .bin's fifth entry). The faces of query mode 3 (sub_140192C20: bits 1 to 3
// clear) as KH2's colour faces, moved with the map's parts and warps.
void load_kh1_colours(Map &map, const std::vector<std::uint8_t> &bin, std::string &report)
{
    namespace kh1 = khdays::assets::kh1;
    try {
        map.color.on_colors = kh1::read_ground_colours(bin.data(), bin.size());
        for (const kh1::CollisionFace &f : kh1::read_collision(bin.data(), bin.size(), kh1::kCollisionEntry)) {
            const bool water = khdays::kh1_steps::is_water(f.flags);
            if (!water && (f.flags & 0xEU) != 0)
                continue;
            kh2::CollisionFace face;
            face.corners = f.corners;
            face.color = static_cast<std::uint8_t>(kh1::ground_colour(f.flags));
            face.surface = f.flags; // (its ground kind: kh1_steps.h)
            stretch_face(map, face);
            if (!water && !map.lay.faces.empty())
                for (auto &c : face.corners)
                    c[1] = static_cast<float>(
                        map.lay.put({c[0] * kDaysPerKh2, c[1] * kDaysPerKh2, c[2] * kDaysPerKh2})[1] / kDaysPerKh2);
            // (a character stands in the water, on the floor below it: that floor's colour, sub_14029B4E0)
            (water ? map.water_faces : map.color_faces).push_back(face);
        }
        bin_faces(map.color_faces, map.color_cells);
        report += " " + std::to_string(map.color_faces.size()) + " colour faces;";
        if (!map.water_faces.empty())
            report += " " + std::to_string(map.water_faces.size()) + " of water, the first at " +
                      std::to_string(map.water_faces.front().corners[0][1] * kDaysPerKh2) + ";";
    } catch (const std::exception &e) {
        map.color_faces.clear();
        map.water_faces.clear();
        report += std::string(" its characters' colours not read (") + e.what() + ");";
    }
}

} // namespace

// A KINGDOM HEARTS FINAL MIX room (`map kh1map/<room>.bin`, docs/KH2_MAPS.md "KH1 rooms") made into the map's packets
// and draw entries as the PC exe draws it (kh1_model), its objects, skies, effects and colours with them
void load_kh1(Map &map, const std::vector<std::uint8_t> &bin, std::vector<int> &packet_group, std::string &report)
{
    const std::string stem = map.file.substr(0, map.file.size() - 4);
    Kh1Model model = kh1_model(map.file, bin);
    const auto &settings = model.settings;
    std::uint32_t alpha_triangles = 0;
    for (const Packet &p : model.packets)
        alpha_triangles += p.alpha ? static_cast<std::uint32_t>(p.triangles.size()) : 0U;
    const std::size_t meshes = model.entries.size();
    map.background = std::move(model.packets);
    packet_group = std::move(model.packet_group);
    map.octree.entries = std::move(model.entries);
    load_kh1_objects(map, packet_group, alpha_triangles, report);
    // its fog and its second sky's turn (kh1::read_settings), its skies
    map.kh1 = true;
    map.sky_turn = settings.sky_turn;
    map.color.fog_near = settings.fog_near;
    map.color.fog_far = settings.fog_far;
    map.color.fog_min = settings.fog_min;
    map.color.fog_max = settings.fog_max;
    map.color.fog_color = {settings.fog_color[0], settings.fog_color[1], settings.fog_color[2], 0x80};
    load_kh1_skies(map, bin, stem, report);
    load_kh1_effects(map, bin, report);
    load_kh1_colours(map, bin, report);
    report += " " + std::to_string(meshes) + " KH1 meshes, " + std::to_string(map.skies.size()) + " skies;";
    if (model.missing != 0)
        report += " " + std::to_string(model.missing) + " pictures missing;";
}

} // namespace khdays::kh2_map
