// The HD picture of an effect's page showing the pictures beside the first one (runtime/mods/kh2_fx_draw.h,
// hd_shared_palettes): Wonderland's pages hold two cards each, with a palette of its own.
#include "../runtime/mods/kh2_fx_draw.h"

#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <vector>

#include "khdays/assets/dds.h"
#include "khdays/assets/image.h"

// What kh2_fx_draw.cpp asks of the rest of the port. None of it is used by what is tested here.
extern "C" {
#include "../gfx/g3d.h"
#include "../runtime/core/rom.h"
#include "../runtime/core/session_log.h"
#include "../runtime/mods/textures.h"

void khdays_log(const char *, ...) {}
int khdays_mods_find(const char *, char *, int)
{
    return 0;
}
int khdays_textures_hd(void)
{
    return 1;
}
int khdays_textures_add(const char *, int, int, const uint8_t *)
{
    return 1;
}
int khdays_textures_write_png(const char *, const uint8_t *, int, int)
{
    return 0;
}
const KhdaysTextureReplacement *khdays_textures_replacement(int)
{
    return nullptr;
}
void khdays_g3d_set_effect_key(uint64_t, uint32_t) {}
void khdays_g3d_effect_polygon(const KhdaysG3dClipVertex *, int, int32_t, uint32_t, uint32_t) {}
}

namespace khdays::assets {
DecodedTexture read_dds(const std::filesystem::path &)
{
    throw std::runtime_error("no pictures here");
}
DecodedTexture read_image(const std::filesystem::path &)
{
    throw std::runtime_error("no pictures here");
}
} // namespace khdays::assets

namespace kh2 = khdays::assets::kh2;
using khdays::kh2_fx::hd_shared_palettes;

namespace {

int failures;

void check(bool ok, const char *what)
{
    if (!ok) {
        std::fprintf(stderr, "kh2_fx_palettes: failed: %s\n", what);
        ++failures;
    }
}

kh2::EffectPicture picture(std::uint16_t tbp, std::uint16_t cbp, std::uint16_t x, std::uint16_t y)
{
    kh2::EffectPicture p;
    p.tbp = tbp;
    p.cbp = cbp;
    p.x = x;
    p.y = y;
    p.w = 64;
    p.h = 128;
    return p;
}

} // namespace

int main()
{
    const kh2::EffectPicture left = picture(0x3800, 0x10, 0, 0);
    const kh2::EffectPicture right = picture(0x3800, 0x20, 64, 0);
    { // one picture on a page: nothing to share
        check(hd_shared_palettes({&left}).empty(), "a page with one picture");
    }
    { // two cards side by side: the second's palette is shown by the page's HD picture too
        const auto also = hd_shared_palettes({&left, &right});
        check(also.size() == 1 && also[0] == 0x20, "side by side: the second palette is shared");
    }
    { // the same place again: the same drawing in another palette, which the HD picture does not have
        const kh2::EffectPicture recolour = picture(0x3800, 0x30, 0, 0);
        check(hd_shared_palettes({&left, &recolour}).empty(), "the same place: a recolour is not shared");
        const kh2::EffectPicture half = picture(0x3800, 0x30, 32, 0);
        check(hd_shared_palettes({&left, &half}).empty(), "a picture over half of another is not shared");
    }
    { // a palette the first picture has already: nothing more to name
        const kh2::EffectPicture same = picture(0x3800, 0x10, 64, 0);
        check(hd_shared_palettes({&left, &same}).empty(), "the first picture's own palette is not named again");
    }
    { // a third picture on top of the second is a recolour of it
        const kh2::EffectPicture on_right = picture(0x3800, 0x30, 64, 0);
        const auto also = hd_shared_palettes({&left, &right, &on_right});
        check(also.size() == 1 && also[0] == 0x20, "a picture on the second's place is not shared");
    }
    { // a page's HD picture is one, however many palettes it covers
        kh2::EffectBlock block;
        block.pictures = {picture(0x3800, 0x10, 0, 0), picture(0x3800, 0x20, 64, 0), picture(0x3840, 0x40, 0, 0)};
        khdays::kh2_fx::Pages pages("test");
        check(pages.add({&block}, "kh2fx/test") == 2, "two pages, so two HD pictures");
    }
    if (failures == 0)
        std::puts("kh2_fx_palettes: ok");
    return failures == 0 ? 0 : 1;
}
