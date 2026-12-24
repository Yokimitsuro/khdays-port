#include "khdays/assets/days_collision.h"

#include <algorithm>
#include <cstring>

namespace khdays::assets::days {

namespace {

std::uint32_t le16(const std::vector<std::uint8_t>& d, std::size_t at) {
    return at + 2 <= d.size() ? static_cast<std::uint32_t>(d[at] | d[at + 1] << 8) : 0;
}
std::uint32_t le32(const std::vector<std::uint8_t>& d, std::size_t at) {
    return at + 4 <= d.size() ? static_cast<std::uint32_t>(d[at] | d[at + 1] << 8 | d[at + 2] << 16 |
                                                           static_cast<std::uint32_t>(d[at + 3]) << 24)
                              : 0;
}
void put16(std::vector<std::uint8_t>& d, std::size_t at, std::uint32_t v) {
    d[at] = static_cast<std::uint8_t>(v);
    d[at + 1] = static_cast<std::uint8_t>(v >> 8);
}
void put32(std::vector<std::uint8_t>& d, std::size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        d[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v >> (8 * i));
}
void add16(std::vector<std::uint8_t>& d, std::uint32_t v) {
    d.push_back(static_cast<std::uint8_t>(v));
    d.push_back(static_cast<std::uint8_t>(v >> 8));
}
void add32(std::vector<std::uint8_t>& d, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        d.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}

// Collision header fields.
constexpr std::size_t kHeader = 0xb0;
constexpr std::size_t kRecords18 = 0x76, kPointers = 0x78, kNodes = 0x7a, kCounts = 0x7c, kNamedCount = 0x82;
constexpr std::size_t kRoot = 0x84, kField94 = 0x94, kPointerTable = 0x98, kTree = 0x9c, kLists = 0xa0, kNamed = 0xac;
constexpr std::size_t kFaceSize[3] = {0x88, 0x84, 0x84};

}  // namespace

std::string NamedRecord::text() const {
    // its 8 characters, then (a name of 8 going on: FindEntryByExactName's 12) the next word's printable ones
    std::array<char, 12> all{};
    std::memcpy(all.data(), name.data(), name.size());
    for (std::size_t k = 0; k < 4; ++k)
        all[8 + k] = static_cast<char>((kept >> (8 * k)) & 0xffu);
    std::size_t n = 0;
    while (n < all.size() && all[n] != '\0' && (n < 8 || (all[n] >= 0x20 && all[n] < 0x7f)))
        ++n;
    return std::string(all.data(), n);
}

void NamedRecord::set_text(const std::string& text) {
    name.fill('\0');
    kept = 0;
    for (std::size_t k = 0; k < text.size() && k < 12; ++k) {
        if (k < 8)
            name[k] = text[k];
        else
            kept |= static_cast<std::uint32_t>(static_cast<unsigned char>(text[k])) << (8 * (k - 8));
    }
}

std::int32_t RoomCollision::root(int word) const {
    return static_cast<std::int32_t>(le32(header, kRoot + 4 * static_cast<std::size_t>(word)));
}

void RoomCollision::set_root(std::int32_t centre_x, std::int32_t centre_z, std::int32_t size, std::int32_t smallest) {
    if (header.size() < kHeader)
        header.resize(kHeader, 0);
    put32(header, kRoot, static_cast<std::uint32_t>(centre_x));
    put32(header, kRoot + 4, static_cast<std::uint32_t>(centre_z));
    put32(header, kRoot + 8, static_cast<std::uint32_t>(size));
    put32(header, kRoot + 12, static_cast<std::uint32_t>(smallest));
}

std::vector<Marker> markers(const RoomCollision& c) {
    std::vector<Marker> out;
    for (std::size_t at = 0; at + 0x18 <= c.records18.size(); at += 0x18) {
        Marker m;
        std::size_t n = 0;
        while (n < 8 && c.records18[at + n] != 0)
            ++n;
        m.name.assign(reinterpret_cast<const char*>(&c.records18[at]), n);
        for (std::size_t a = 0; a < 3; ++a)
            m.place[a] = static_cast<std::int32_t>(le32(c.records18, at + 8 + 4 * a));
        m.extra = static_cast<std::int32_t>(le32(c.records18, at + 0x14));
        out.push_back(std::move(m));
    }
    return out;
}

void set_markers(RoomCollision* c, const std::vector<Marker>& m) {
    for (std::size_t k = 0; k < m.size() && 0x18 * (k + 1) <= c->records18.size(); ++k) {
        const std::size_t at = 0x18 * k;
        for (std::size_t a = 0; a < 3; ++a)
            put32(c->records18, at + 8 + 4 * a, static_cast<std::uint32_t>(m[k].place[a]));
        put32(c->records18, at + 0x14, static_cast<std::uint32_t>(m[k].extra));
    }
}

bool parse_collision(const std::vector<std::uint8_t>& d, RoomCollision* out, std::string* why) {
    auto fail = [&](const std::string& reason) {
        if (why != nullptr)
            *why = reason;
        return false;
    };
    if (d.size() < kHeader)
        return fail("shorter than a collision header");
    RoomCollision c;
    c.header.assign(d.begin(), d.begin() + kHeader);
    if (le16(d, kPointers) != 0)
        return fail("a pointer table (none in the game's rooms; not read)");
    const std::size_t n18 = le16(d, kRecords18), nodes = le16(d, kNodes), named = le16(d, kNamedCount);
    const std::size_t counts[3] = {le16(d, kCounts), le16(d, kCounts + 2), le16(d, kCounts + 4)};
    const std::size_t at18 = le32(d, kField94), tree = le32(d, kTree), named_at = le32(d, kNamed);
    auto inside = [&](std::size_t at, std::size_t bytes) { return at <= d.size() && bytes <= d.size() - at; };
    if (!inside(at18, n18 * 0x18) || !inside(tree, nodes * 0x20) || !inside(named_at, named * 0x14)) {
        return fail("a section outside the data");
    }
    c.records18.assign(d.begin() + static_cast<std::ptrdiff_t>(at18),
                       d.begin() + static_cast<std::ptrdiff_t>(at18 + n18 * 0x18));
    for (std::size_t k = 0; k < nodes; ++k) {
        const std::size_t o = tree + 0x20 * k;
        RoomNode n;
        n.flags = static_cast<std::uint16_t>(le16(d, o));
        for (int l = 0; l < 3; ++l)
            n.first[static_cast<std::size_t>(l)] =
                static_cast<std::int16_t>(le16(d, o + 2 + 2 * static_cast<std::size_t>(l)));
        n.objects = le32(d, o + 8);
        n.parent = static_cast<std::int32_t>(le32(d, o + 0xc));
        for (std::size_t ch = 0; ch < 4; ++ch)
            n.children[ch] = static_cast<std::int32_t>(le32(d, o + 0x10 + 4 * ch));
        c.nodes.push_back(n);
    }
    for (int l = 0; l < 3; ++l) {
        const std::size_t base = le32(d, kLists + 4 * static_cast<std::size_t>(l)), size = kFaceSize[l];
        if (!inside(base, counts[l] * size))
            return fail("a face list outside the data");
        for (std::size_t k = 0; k < counts[l]; ++k) {
            const std::size_t o = base + size * k;
            RoomFace f;
            for (std::size_t b = 0; b < 4; ++b)
                f.bounds[b] = static_cast<std::int32_t>(le32(d, o + 4 * b));
            f.flags = static_cast<std::uint16_t>(le16(d, o + 0x10));
            f.corners = static_cast<std::uint16_t>(le16(d, o + 0x12));
            if (f.corners > f.v.size())
                return fail("a face of more than four corners");
            std::copy(d.begin() + static_cast<std::ptrdiff_t>(o + 0x14),
                      d.begin() + static_cast<std::ptrdiff_t>(o + 0x50), f.planes.begin());
            for (std::size_t v = 0; v < 4; ++v) {
                for (std::size_t a = 0; a < 3; ++a)
                    f.v[v][a] = static_cast<std::int32_t>(le32(d, o + 0x50 + 12 * v + 4 * a));
            }
            for (std::size_t s = 0; s < 4; ++s)
                f.slots[s] = d[o + 0x80 + s];
            if (size == 0x88)
                f.extra = le32(d, o + 0x84);
            c.faces[static_cast<std::size_t>(l)].push_back(f);
        }
    }
    for (std::size_t k = 0; k < named; ++k) {
        const std::size_t o = named_at + 0x14 * k;
        NamedRecord r;
        std::memcpy(r.name.data(), &d[o], 8);
        r.kept = le32(d, o + 8);
        for (std::size_t t = 0; t < 4; ++t)
            r.tags[t] = d[o + 0xc + t];
        r.pointer = le32(d, o + 0x10);
        c.named.push_back(r);
    }
    *out = std::move(c);
    return true;
}

std::vector<std::uint8_t> write_collision(const RoomCollision& c) {
    // header, the 0x18-byte records, tree, grounds, walls, ceilings, named records
    std::vector<std::uint8_t> d = c.header;
    d.resize(kHeader, 0);
    put16(d, kRecords18, static_cast<std::uint32_t>(c.records18.size() / 0x18));
    put16(d, kPointers, 0);
    put16(d, kNodes, static_cast<std::uint32_t>(c.nodes.size()));
    for (std::size_t l = 0; l < 3; ++l)
        put16(d, kCounts + 2 * l, static_cast<std::uint32_t>(c.faces[l].size()));
    put16(d, kNamedCount, static_cast<std::uint32_t>(c.named.size()));
    put32(d, kField94, kHeader);
    d.insert(d.end(), c.records18.begin(), c.records18.end());
    put32(d, kPointerTable, static_cast<std::uint32_t>(d.size()));  // empty, where the tree starts
    put32(d, kTree, static_cast<std::uint32_t>(d.size()));
    for (const auto& n : c.nodes) {
        add16(d, n.flags);
        for (const auto f : n.first)
            add16(d, static_cast<std::uint16_t>(f));
        add32(d, n.objects);
        add32(d, static_cast<std::uint32_t>(n.parent));
        for (const auto ch : n.children)
            add32(d, static_cast<std::uint32_t>(ch));
    }
    for (std::size_t l = 0; l < 3; ++l) {
        put32(d, kLists + 4 * l, static_cast<std::uint32_t>(d.size()));
        for (const auto& f : c.faces[l]) {
            for (const auto b : f.bounds)
                add32(d, static_cast<std::uint32_t>(b));
            add16(d, f.flags);
            add16(d, f.corners);
            d.insert(d.end(), f.planes.begin(), f.planes.end());
            for (const auto& v : f.v) {
                for (const auto a : v)
                    add32(d, static_cast<std::uint32_t>(a));
            }
            d.insert(d.end(), f.slots.begin(), f.slots.end());
            if (kFaceSize[l] == 0x88)
                add32(d, f.extra);
        }
    }
    put32(d, kNamed, static_cast<std::uint32_t>(d.size()));
    for (const auto& r : c.named) {
        d.insert(d.end(), r.name.begin(), r.name.end());
        add32(d, r.kept);
        d.insert(d.end(), r.tags.begin(), r.tags.end());
        add32(d, r.pointer);
    }
    return d;
}

}  // namespace khdays::assets::days
