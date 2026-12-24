// What stands in a map: its pieces (BOB), copies of other maps' parts, the ride's objects, its effects' places.
#include "drawing.h"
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
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "khdays/assets/kh2_bar.h"

namespace khdays::kh2_map {

namespace {

// A skeleton's joints at rest (each its parent's, then its own translation, turn and scale), model space
std::vector<kh2::Mat4> rest_pose(const kh2::MotionSkeleton &skeleton)
{
    std::vector<kh2::Mat4> out;
    for (const auto &j : skeleton.joints) {
        const Mat local =
            place_of({j.translation[0], j.translation[1], j.translation[2]},
                     turn_xyz(j.rotation[0], j.rotation[1], j.rotation[2]), {j.scale[0], j.scale[1], j.scale[2]});
        const bool parented = j.parent >= 0 && static_cast<std::size_t>(j.parent) < out.size();
        out.push_back(parented ? mul(out[static_cast<std::size_t>(j.parent)], local) : local);
    }
    return out;
}

} // namespace

// Where a KH1 room's effect starts (the model's axes, KH2 units), and how many times its size: with the part it is in,
// as its lamp, and like it left where it is by the stretches (stretched, aw00_02's ceiling flames went 0.4 to 0.6 into
// their lamps' bells and plates); with the piece it burns on (`move_pieces`); else as the stretches move its place
std::pair<std::array<float, 3>, float> effect_place(const Map &map, const Kh1EffectStart &s)
{
    if (s.placed)
        return {{s.at[0] / kDaysPerKh2, s.at[1] / kDaysPerKh2, s.at[2] / kDaysPerKh2}, s.size};
    const std::array<float, 3> from{s.place[0], -s.place[1], -s.place[2]};
    const std::array<float, 3> room{from[0] * kDaysPerKh2, from[1] * kDaysPerKh2, from[2] * kDaysPerKh2};
    if (s.mover >= 0 && static_cast<std::size_t>(s.mover) < map.named.size()) {
        const MapPiece &piece = map.named[static_cast<std::size_t>(s.mover)].piece;
        const auto to = piece.apply({room[0], room[1], room[2]});
        return {{static_cast<float>(to[0] / kDaysPerKh2), static_cast<float>(to[1] / kDaysPerKh2),
                 static_cast<float>(to[2] / kDaysPerKh2)},
                static_cast<float>(std::cbrt(std::fabs(piece.scale[0] * piece.scale[1] * piece.scale[2])))};
    }
    const auto at = moved_place(map, from);
    return {part_holding(map, room) != nullptr ? at : stretched_place(map, at), 1.0F};
}

// Where the map's stretches and warps put the place `p` (the model's axes, KH2 units)
std::array<float, 3> stretched_place(const Map &map, std::array<float, 3> p)
{
    for (const khdays::assets::days::MapStretch &st : map.stretches) {
        float &v = p[static_cast<std::size_t>(st.axis)];
        v = static_cast<float>(st.apply(v * kDaysPerKh2) / kDaysPerKh2);
    }
    for (const khdays::assets::days::MapWarp &wp : map.warps) {
        if (wp.drawing_only()) // (its pictures' alone: what stands there stays)
            continue;
        const auto q = wp.apply({p[0] * kDaysPerKh2, p[1] * kDaysPerKh2, p[2] * kDaysPerKh2});
        p[0] = static_cast<float>(q[0] / kDaysPerKh2), p[2] = static_cast<float>(q[2] / kDaysPerKh2);
        p[1] = wp.rise || wp.axis == 1 ? static_cast<float>(q[1] / kDaysPerKh2) : p[1];
    }
    if (!map.plan.empty()) {
        const auto q = map.plan.put({p[0] * kDaysPerKh2, p[1] * kDaysPerKh2, p[2] * kDaysPerKh2});
        for (std::size_t k = 0; k < 3; ++k)
            p[k] = static_cast<float>(q[k] / kDaysPerKh2);
    }
    if (!map.lay.faces.empty()) // (what stands on the ground goes with it)
        p[1] = static_cast<float>(map.lay.put({p[0] * kDaysPerKh2, p[1] * kDaysPerKh2, p[2] * kDaysPerKh2})[1] /
                                  kDaysPerKh2);
    return p;
}

// The map's pieces (BOB) and the placement table's rows (`out`), as kh2_room.cpp places them: a row in KH2's world
// axes (x, -y, -z of the models', turns x, -y, -z), its piece's bones and motion in the model's already; a row with
// no motion at y 1,000,000 waits for an event (left out)
void load_pieces(Map &map, const std::vector<std::uint8_t> &data, const kh2::MapFile &file, const std::string &stem,
                 std::string &report)
{
    for (const kh2::MapPart &part : file.parts) {
        if (part.name != "BOB")
            continue;
        Piece piece;
        piece.packets = make_packets(data, file, part, stem, report, map.pieces.size(), &map.glare);
        for (const Map::Hung &h : map.hung) // (its named pictures alone)
            if (static_cast<std::size_t>(h.line.piece) == map.pieces.size())
                std::erase_if(piece.packets, [&](const Packet &p) { return !h.line.takes(p.texture); });
        for (const Packet &p : piece.packets)
            piece.opaque_triangles += p.alpha ? 0U : static_cast<std::uint32_t>(p.triangles.size());
        const std::size_t model = file.entries[part.model_entry].offset;
        piece.skeleton = kh2::read_model_skeleton(data.data(), data.size(), model);
        if (part.motion_entry) {
            // its motions, empty entries skipped (kh2_map.cpp read_motions), each after the 0x90 bytes KH2 keeps
            for (const kh2::BarEntry &e :
                 kh2::bar_entries(data.data(), data.size(), file.entries[*part.motion_entry].offset)) {
                if (e.type != kh2::kEntryMotion || e.size <= 0x90)
                    continue;
                try {
                    piece.motions.push_back(std::make_shared<kh2::Motion>(data.data(), data.size(), e.offset + 0x90));
                } catch (const std::exception &x) {
                    report += " piece " + std::to_string(map.pieces.size()) + "'s motion " +
                              std::to_string(piece.motions.size()) + " not read (" + x.what() + ");";
                    piece.motions.push_back(nullptr);
                }
            }
        }
        map.pieces.push_back(std::move(piece));
    }
    if (!file.placements)
        return;
    const auto rows = kh2::read_placements(data.data(), data.size(), file.entries[*file.placements].offset);
    for (std::size_t r = 0; r < rows.size(); ++r) {
        const kh2::Placement &row = rows[r];
        if (row.piece < 0 || static_cast<std::size_t>(row.piece) >= map.pieces.size()) {
            report += " placement " + std::to_string(r) + "'s piece " + std::to_string(row.piece) + " not in the map;";
            continue;
        }
        if (row.motion < 0 && std::fabs(row.position[1]) >= 1000000.0F)
            continue;
        const Piece &piece = map.pieces[static_cast<std::size_t>(row.piece)];
        PiecePlace place;
        place.piece = row.piece;
        const Mat turn = turn_xyz(row.rotation[0], -row.rotation[1], -row.rotation[2]);
        const Mat days{kDaysPerKh2, 0, 0, 0, 0, kDaysPerKh2, 0, 0, 0, 0, kDaysPerKh2, 0, 0, 0, 0, 1};
        place.foot = stretched_place(map, {row.position[0], -row.position[1], -row.position[2]});
        place.place = mul(days, place_of({place.foot[0], place.foot[1], place.foot[2]}, turn, row.scale));
        // (`stretch_scale`: squeezed about its foot as the map's corners about it are, the statues' legs with their
        // bodies)
        Mat squeeze = kIdentity;
        for (const khdays::assets::days::MapStretch &st : map.stretches)
            if (st.factor > 0.0)
                squeeze[st.axis == 0 ? 0 : 10] *= static_cast<float>(st.factor);
        if (squeeze != kIdentity) {
            for (std::size_t a = 0; a < 3; a += 2)
                squeeze[12 + a] = place.foot[a] * kDaysPerKh2 * (1.0F - squeeze[a * 5]);
            place.place = mul(squeeze, place.place);
        }
        for (std::size_t h = 0; h < map.hung.size(); ++h)
            if (map.hung[h].line.piece == row.piece) {
                place.hung = static_cast<int>(h);
                place.place = mul(map.hung[h].line.move(), place.place);
            }
        place.mirrored = row.scale[0] * row.scale[1] * row.scale[2] < 0.0F;
        place.group = row.group;
        place.start_ticks = 2.0 * row.motion_offset;
        place.color_lit = (row.flags & 2U) != 0;
        place.spot = (row.flags & 1U) != 0;
        if (row.motion >= 0 && static_cast<std::size_t>(row.motion) < piece.motions.size() &&
            piece.motions[static_cast<std::size_t>(row.motion)] != nullptr) {
            place.motion = piece.motions[static_cast<std::size_t>(row.motion)];
            place.player = std::make_unique<kh2::MotionPlayer>(piece.skeleton);
        } else {
            if (row.motion >= 0)
                report += " placement " + std::to_string(r) + "'s motion " + std::to_string(row.motion) +
                          " not among its piece's: at rest;";
            place.rest = rest_pose(piece.skeleton);
        }
        map.places.push_back(std::move(place));
    }
}

// A map's model as packets: a KH2 map's MAP part (its packets the pieces `wanted` take), a KH1 room's (`.bin`) strips
std::vector<Packet> model_packets(const std::string &file, const std::vector<std::uint8_t> &data, std::string &report,
                                  const std::vector<const MapPiece *> &wanted)
{
    if (file.ends_with(".bin")) {
        Kh1Model model = kh1_model(file, data);
        if (model.missing != 0)
            report += " " + std::to_string(model.missing) + " of " + file + "'s pictures missing;";
        return std::move(model.packets);
    }
    const auto map = kh2::read_map(data.data(), data.size());
    const std::string stem = file.substr(0, file.find('.', file.rfind('/') + 1));
    std::vector<Packet> packets;
    for (const kh2::MapPart &part : map.parts)
        if (part.name == "MAP") {
            std::unordered_map<int, int> glare;
            read_glares(stem, glare);
            for (Packet &p : make_packets(data, map, part, stem, report, 0, &glare, wanted))
                packets.push_back(std::move(p));
        }
    return packets;
}

namespace {

// `copy_pieces`: which copies (by their place in `copies`) each piece of a map's joined triangles is in. A copy's places
// are looked for among the corners of every packet, whatever its group and picture
class CopiedPieces final {
public:
    CopiedPieces(std::vector<Packet> &packets, const std::vector<const MapCopy *> &copies)
    {
        std::map<std::array<float, 3>, std::vector<std::size_t>> wanted;
        for (std::size_t n = 0; n < copies.size(); ++n)
            for (const auto &p : copies[n]->at)
                wanted[p].push_back(n);
        if (wanted.empty())
            return;
        std::vector<NamedPieces> places;
        std::vector<const std::vector<std::size_t> *> takers;
        for (const auto &[p, by] : wanted) {
            places.emplace_back().at.push_back(p);
            takers.push_back(&by);
        }
        std::vector<Triangle *> all;
        for (Packet &p : packets)
            for (Triangle &t : p.triangles)
                all.push_back(&t);
        const std::vector<std::size_t> piece_of = joined(all);
        const NamedCorners corners(places);
        std::unordered_map<std::size_t, std::vector<std::size_t>> of_piece;
        for (std::size_t i = 0; i < all.size(); ++i)
            for (const Corner &c : all[i]->corners)
                if (const int n = corners.line({c.x, c.y, c.z}); n >= 0)
                    for (const std::size_t copy : *takers[static_cast<std::size_t>(n)])
                        if (auto &have = of_piece[piece_of[i]]; std::find(have.begin(), have.end(), copy) == have.end())
                            have.push_back(copy);
        std::size_t i = 0;
        for (const Packet &p : packets)
            for (std::size_t k = 0; k < p.triangles.size(); ++k, ++i)
                if (const auto found = of_piece.find(piece_of[i]); found != of_piece.end())
                    for (const std::size_t copy : found->second)
                        in_[{copy, &p}].push_back(k);
    }
    // A packet's triangles of copy `n`'s pieces, moved
    std::vector<Triangle> take(std::size_t n, const MapPiece &piece, const Packet &packet) const
    {
        std::vector<Triangle> kept;
        if (const auto mine = in_.find({n, &packet}); mine != in_.end())
            for (const std::size_t k : mine->second)
                kept.push_back(packet.triangles[k]);
        move_piece(piece, kept);
        return kept;
    }

private:
    std::map<std::pair<std::size_t, const Packet *>, std::vector<std::size_t>> in_;
};

} // namespace

// `copy`: parts of maps (this one's own among them, as its file has it) drawn with this one, each in an entry of its
// own (the settings' group), after this map's stretch. A map is read from the mods as installed for its own room (its
// pictures from kh2map/<name>/), once for all the parts copied from it.
void load_copies(Map &map, std::string &report)
{
    // (`light`: the room's own surface, as stretched, for the colours where a copy is put)
    std::vector<LitFace> room;
    if (std::any_of(map.copies.begin(), map.copies.end(), [](const MapCopy &c) { return c.piece.light; }))
        for (const Packet &p : map.background)
            for (const Triangle &t : p.triangles)
                room.push_back(lit_face(t.corners));
    std::vector<std::string> done;
    for (const MapCopy &first : map.copies) {
        if (first.piece.laid)
            continue;
        const std::string &from = first.file;
        if (std::find(done.begin(), done.end(), from) != done.end())
            continue;
        done.push_back(from);
        std::vector<const MapPiece *> pieces;
        std::vector<const MapCopy *> copies;
        for (const MapCopy &copy : map.copies)
            if (copy.file == from && !copy.piece.laid) {
                pieces.push_back(&copy.piece);
                copies.push_back(&copy);
            }
        if (pieces.empty())
            continue;
        std::string path;
        const auto data = read_mod_file(from, path);
        if (data.empty()) {
            report += " copy from " + from + " not found (install that map's room);";
            continue;
        }
        try {
            const bool named = std::any_of(copies.begin(), copies.end(), [](const auto *c) { return !c->at.empty(); });
            // (by corner: of all the map, not what may reach a part's box)
            std::vector<Packet> packets =
                model_packets(from, data, report, named ? std::vector<const MapPiece *>{} : pieces);
            const CopiedPieces by_corner(packets, copies);
            std::size_t taken = 0, empty = 0;
            for (std::size_t n = 0; n < copies.size(); ++n) {
                const MapPiece *const piece = pieces[n];
                kh2::DrawOctreeEntry entry;
                entry.group = -1; // (the settings', drawn whatever the map's groups: a KH1 area may lack group 0)
                kh2::Box box{INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
                for (const Packet &p : packets) {
                    std::vector<Triangle> kept =
                        copies[n]->at.empty() ? take_piece(*piece, p) : by_corner.take(n, *piece, p);
                    if (kept.empty())
                        continue;
                    for (const Triangle &t : kept)
                        for (const Corner &c : t.corners) {
                            // (KH2's world axes: the room's (x, -y, -z) over kDaysPerKh2)
                            const float w[3] = {c.x / kDaysPerKh2, -c.y / kDaysPerKh2, -c.z / kDaysPerKh2};
                            for (std::size_t a = 0; a < 3; ++a) {
                                box[a] = std::fmin(box[a], w[a]);
                                box[3 + a] = std::fmax(box[3 + a], w[a]);
                            }
                        }
                    if (piece->cutscene)
                        for (Triangle &t : kept)
                            t.shots |= kCutsceneOnly;
                    if (piece->light)
                        for (Triangle &t : kept) {
                            const LitFace own = lit_face(t.corners);
                            for (Corner &c : t.corners)
                                light_from(room, own, c);
                        }
                    taken += kept.size();
                    Packet made = p;
                    made.triangles = std::move(kept);
                    entry.packets.push_back(static_cast<int>(map.background.size()));
                    map.background.push_back(std::move(made));
                }
                if (entry.packets.empty()) {
                    ++empty;
                    continue;
                }
                entry.box = box;
                map.octree.entries.push_back(entry);
            }
            report += " " + std::to_string(taken) + " triangles in " + std::to_string(pieces.size()) +
                      " parts copied from " + from + ";";
            if (empty != 0)
                report += " " + std::to_string(empty) + " of them with nothing in their box or at their corners;";
        } catch (const std::exception &x) {
            report += " copy from " + from + " not read (" + x.what() + ");";
        }
    }
}

// A `ride_object` read: its .mdlx's object model (type 4) and pictures (type 7) a piece's packets (HD pictures in
// kh2map/<its name up to the first dot>/), its .mset's row `motion` (KH2's motion id, empty rows counted) its motion,
// its place a placement row's
void load_ride_object(RideObject &o, std::string &report)
{
    std::string path;
    const auto data = read_mod_file(o.model, path);
    if (data.empty()) {
        report += " ride object " + o.model + " not found;";
        return;
    }
    try {
        kh2::MapFile file;
        file.entries = kh2::bar_entries(data.data(), data.size(), 0);
        kh2::MapPart part;
        part.name = "BOB"; // (an object model, posed as a piece is)
        bool model = false, pictures = false;
        for (std::size_t i = 0; i < file.entries.size(); ++i) {
            const kh2::BarEntry &e = file.entries[i];
            if (e.type == kh2::kEntryModel && e.size != 0 && !model)
                part.model_entry = i, model = true;
            else if (e.type == kh2::kEntryTextures && e.size != 0 && !pictures)
                part.texture_entry = i, pictures = true;
        }
        if (!model || !pictures) {
            report += " ride object " + o.model + " has no model or no pictures;";
            return;
        }
        const std::string stem = o.model.substr(0, o.model.find('.', o.model.rfind('/') + 1));
        o.piece.packets = make_packets(data, file, part, stem, report);
        o.piece.skeleton = kh2::read_model_skeleton(data.data(), data.size(), file.entries[part.model_entry].offset);
        o.rest = rest_pose(o.piece.skeleton);
        if (o.motions != "-") {
            std::string set_path;
            const auto set = read_mod_file(o.motions, set_path);
            std::uint32_t rows = 0, at = 0;
            if (set.size() >= 16)
                std::memcpy(&rows, set.data() + 4, 4);
            if (o.motion >= 0 && static_cast<std::uint32_t>(o.motion) < rows)
                std::memcpy(&at, set.data() + 16 + 16 * static_cast<std::size_t>(o.motion) + 8, 4);
            if (at != 0 && at < set.size())
                for (const kh2::BarEntry &e : kh2::bar_entries(set.data(), set.size(), at))
                    if (e.type == kh2::kEntryMotion && e.size > 0x90) {
                        o.piece.motions.push_back(
                            std::make_shared<kh2::Motion>(set.data(), set.size(), e.offset + 0x90));
                        break;
                    }
            if (o.piece.motions.empty())
                report += " ride object " + o.model + ": no motion " + std::to_string(o.motion) + " in " + o.motions +
                          " (at rest);";
        }
        o.player = std::make_unique<kh2::MotionPlayer>(o.piece.skeleton);
        const Mat days{kDaysPerKh2, 0, 0, 0, 0, kDaysPerKh2, 0, 0, 0, 0, kDaysPerKh2, 0, 0, 0, 0, 1};
        o.place = mul(days, place_of({o.at[0], -o.at[1], -o.at[2]}, kIdentity, {1.0F, 1.0F, 1.0F}));
        report += " ride object " + o.model + ";";
    } catch (const std::exception &x) {
        o.piece.packets.clear();
        report += " ride object " + o.model + " not read (" + x.what() + ");";
    }
}

// A ride object's bones at `ticks` of the ride (its motion's time, held at its end; at rest with none)
void pose_ride_object(RideObject &o, float ticks)
{
    const std::vector<kh2::Mat4> *joints = &o.rest;
    if (!o.piece.motions.empty() && o.piece.motions[0] != nullptr) {
        const kh2::Motion &m = *o.piece.motions[0];
        o.player->evaluate(m, std::fmin(ticks, m.length_ticks()), kIdentity, nullptr);
        joints = &o.player->joints();
    }
    o.bones.resize(std::max<std::size_t>(joints->size(), 1));
    for (std::size_t j = 0; j < joints->size(); ++j)
        o.bones[j] = mul(o.place, (*joints)[j]);
    if (joints->empty())
        o.bones[0] = o.place;
}

} // namespace khdays::kh2_map
