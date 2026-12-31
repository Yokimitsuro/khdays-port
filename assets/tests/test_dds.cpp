#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "khdays/assets/dds.h"

// DDS pictures made here byte by byte (docs/FORMATS.md, "DDS"): decode_dds_levels keeps a DXT5's blocks and a plain
// one's texels as RGBA, each level the file holds, a level cut short left out, a kind it does not keep empty.

namespace {

using Bytes = std::vector<std::uint8_t>;
using khdays::assets::DdsLevels;

void expect(bool ok, const std::string& what) {
    if (!ok)
        throw std::runtime_error(what);
}

void u32(Bytes& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}

// A header: its size, its levels (0: no level count), its kind ("DXT5", "DXT1" or plain 32-bit BGRA)
Bytes header(std::uint32_t width, std::uint32_t height, std::uint32_t levels, const char* fourcc) {
    Bytes b = {'D', 'D', 'S', ' '};
    u32(b, 124);
    u32(b, 0x1007U | (levels > 0 ? 0x20000U : 0U));
    u32(b, height);
    u32(b, width);
    u32(b, 0);
    u32(b, 0);
    u32(b, levels);
    b.resize(76, 0);
    u32(b, 32);
    if (fourcc != nullptr) {
        u32(b, 0x4);  // DDPF_FOURCC
        for (int i = 0; i < 4; ++i)
            b.push_back(static_cast<std::uint8_t>(fourcc[i]));
        b.resize(128, 0);
        return b;
    }
    u32(b, 0x41);  // RGB with alpha
    u32(b, 0);
    u32(b, 32);
    u32(b, 0x00FF0000U);
    u32(b, 0x0000FF00U);
    u32(b, 0x000000FFU);
    u32(b, 0xFF000000U);
    b.resize(128, 0);
    return b;
}

void test_dxt5_levels() {
    // 8 x 8, three levels: 4 blocks, then 1, then 1 (the 2 x 2 level a whole block too)
    Bytes file = header(8, 8, 3, "DXT5");
    for (int i = 0; i < 6 * 16; ++i)
        file.push_back(static_cast<std::uint8_t>(i));
    const DdsLevels l = khdays::assets::decode_dds_levels(file.data(), file.size(), "dxt5");
    expect(l.format == DdsLevels::Format::Bc3, "a DXT5 is kept as BC3");
    expect(l.width == 8 && l.height == 8 && l.levels() == 3, "a DXT5's size and its three levels");
    expect(l.offsets == std::vector<std::size_t>({0, 64, 80, 96}), "a DXT5's levels one after another");
    expect(l.data.size() == 96 && l.data[0] == 0 && l.data[95] == 95, "a DXT5's blocks kept as they are");
}

void test_plain_levels() {
    // 2 x 1, its levels said as five: 2 x 1, then 1 x 1, and no more (a level of 1 x 1 is the last)
    Bytes file = header(2, 1, 5, nullptr);
    for (const std::uint32_t texel : {0x80102030U, 0xFF405060U, 0x11223344U})
        u32(file, texel);
    const DdsLevels l = khdays::assets::decode_dds_levels(file.data(), file.size(), "plain");
    expect(l.format == DdsLevels::Format::Rgba8, "a plain DDS is kept as RGBA");
    expect(l.levels() == 2 && l.offsets == std::vector<std::size_t>({0, 8, 12}), "a plain DDS's two levels");
    // BGRA in the file (red in bits 16-23): RGBA kept
    expect(l.data[0] == 0x10 && l.data[1] == 0x20 && l.data[2] == 0x30 && l.data[3] == 0x80, "plain texels as RGBA");
    expect(l.data[8] == 0x22 && l.data[9] == 0x33 && l.data[10] == 0x44 && l.data[11] == 0x11,
           "a plain DDS's smaller level as RGBA");
}

void test_cut_short() {
    // 8 x 8 DXT5 said to hold four levels, the file ending inside the second: the first alone
    Bytes file = header(8, 8, 4, "DXT5");
    file.resize(file.size() + 64 + 8, 0);
    const DdsLevels l = khdays::assets::decode_dds_levels(file.data(), file.size(), "short");
    expect(l.levels() == 1 && l.data.size() == 64, "a level cut short left out, with those after it");
    // none whole: an error
    Bytes none = header(8, 8, 1, "DXT5");
    none.resize(none.size() + 10, 0);
    bool threw = false;
    try {
        (void)khdays::assets::decode_dds_levels(none.data(), none.size(), "none");
    } catch (const std::runtime_error&) {
        threw = true;
    }
    expect(threw, "a DDS without one whole level is an error");
}

void test_not_kept() {
    // a DXT1 (and no level count: one level) is not kept as it is: no levels, the caller reads it as RGBA
    Bytes file = header(4, 4, 0, "DXT1");
    file.resize(file.size() + 8, 0);
    const DdsLevels l = khdays::assets::decode_dds_levels(file.data(), file.size(), "dxt1");
    expect(l.levels() == 0 && l.width == 4, "a DXT1 is not kept as it is");
}

}  // namespace

int main() {
    try {
        test_dxt5_levels();
        test_plain_levels();
        test_cut_short();
        test_not_kept();
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
    std::cout << "dds: all passed\n";
    return 0;
}
