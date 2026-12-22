// KH2's HD pictures kept as their files hold them (see texture_levels.h).
#include "texture_levels.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "khdays/assets/dds.h"

namespace {

struct Kept final {
    khdays::assets::DdsLevels levels;
    std::vector<std::uint32_t> offsets;
    KhdaysTextureBlocks blocks{};
};

std::mutex lock;
std::unordered_map<std::string, std::unique_ptr<Kept>> by_path; // (nullptr: read, not kept)
std::vector<std::unique_ptr<Kept>> others;

const KhdaysTextureBlocks *keep(std::unique_ptr<Kept> &k)
{
    k->offsets.clear();
    for (const std::size_t at : k->levels.offsets)
        k->offsets.push_back(static_cast<std::uint32_t>(at)); // (a DDS of 16384 x 16384 at most: under 4 GB)
    k->blocks.format =
        k->levels.format == khdays::assets::DdsLevels::Format::Bc3 ? KHDAYS_BLOCKS_BC3 : KHDAYS_BLOCKS_RGBA8;
    k->blocks.width = k->levels.width;
    k->blocks.height = k->levels.height;
    k->blocks.levels = k->levels.levels();
    k->blocks.data = k->levels.data.data();
    k->blocks.offsets = k->offsets.data();
    return &k->blocks;
}

} // namespace

extern "C" const KhdaysTextureBlocks *khdays_texture_levels_dds(const char *path, char *why, int why_size)
{
    const std::lock_guard<std::mutex> hold(lock);
    if (const auto it = by_path.find(path); it != by_path.end()) {
        if (it->second == nullptr && why != nullptr && why_size > 0)
            std::snprintf(why, static_cast<std::size_t>(why_size), "not kept as it is");
        return it->second != nullptr ? &it->second->blocks : nullptr;
    }
    auto k = std::make_unique<Kept>();
    try {
        k->levels = khdays::assets::read_dds_levels(
            std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(path))));
    } catch (const std::exception &e) {
        if (why != nullptr && why_size > 0)
            std::snprintf(why, static_cast<std::size_t>(why_size), "%s", e.what());
        return nullptr; // (not remembered: the caller reads it again, as RGBA, and says why)
    }
    // (what the card keeps whole: gpu_atlas.c's layers are 2048 a side, a BC3 level whole blocks; else read as RGBA)
    const bool blocks = k->levels.format != khdays::assets::DdsLevels::Format::Bc3 ||
                        (k->levels.width % 4 == 0 && k->levels.height % 4 == 0);
    if (k->levels.levels() < 1 || k->levels.width > 2048 || k->levels.height > 2048 || !blocks) {
        if (why != nullptr && why_size > 0)
            std::snprintf(why, static_cast<std::size_t>(why_size), "not kept as it is");
        by_path.emplace(path, nullptr);
        return nullptr;
    }
    const KhdaysTextureBlocks *b = keep(k);
    by_path.emplace(path, std::move(k));
    return b;
}

extern "C" const KhdaysTextureBlocks *khdays_texture_levels_rgba(const uint8_t *rgba, int w, int h)
{
    if (rgba == nullptr || w < 1 || h < 1)
        return nullptr;
    try {
        auto k = std::make_unique<Kept>();
        const std::size_t bytes = static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4U;
        k->levels.format = khdays::assets::DdsLevels::Format::Rgba8;
        k->levels.width = w;
        k->levels.height = h;
        k->levels.data.assign(rgba, rgba + bytes);
        k->levels.offsets = {0, bytes};
        const std::lock_guard<std::mutex> hold(lock);
        const KhdaysTextureBlocks *b = keep(k);
        others.push_back(std::move(k));
        return b;
    } catch (const std::bad_alloc &) {
        return nullptr;
    }
}
