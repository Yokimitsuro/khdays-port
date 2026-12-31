#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "khdays/assets/texture.h"  // DecodedTexture

namespace khdays::assets {

// A DDS picture decoded to top-down RGBA: the two kinds the KH2 remaster's map
// pictures use, BC3 (four-character code DXT5) and plain 32-bit (code 0, the
// channels by the header's masks). Any other kind throws std::runtime_error
// naming its code.
DecodedTexture decode_dds(const std::uint8_t* data, std::size_t size, const std::string& name);
DecodedTexture read_dds(const std::filesystem::path& path);

// A DDS picture's stored levels as a graphics card takes them, unpacked no further: BC3's 4x4 blocks as they are,
// plain 32-bit as RGBA (red first). Level 0 first, each half the one before, `offsets` each one's first byte (and
// the end). No levels for a kind decode_dds does not read; cut short, too few levels or a throw.
struct DdsLevels final {
    enum class Format { Bc3, Rgba8 } format = Format::Rgba8;
    int width = 0;
    int height = 0;
    std::vector<std::size_t> offsets;
    std::vector<std::uint8_t> data;
    [[nodiscard]] int levels() const {
        return offsets.empty() ? 0 : static_cast<int>(offsets.size()) - 1;
    }
};
DdsLevels decode_dds_levels(const std::uint8_t* data, std::size_t size, const std::string& name);
DdsLevels read_dds_levels(const std::filesystem::path& path);

}  // namespace khdays::assets
