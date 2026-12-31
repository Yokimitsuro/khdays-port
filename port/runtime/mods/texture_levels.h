/* KH2's HD pictures kept as their files hold them, for the card (textures.h KHDAYS_REPLACEMENT_ATLAS,
 * host/render/gpu_atlas.h): a DXT5 or plain DDS's levels as they are, another picture as one RGBA level. Each is
 * kept for as long as the port runs (the renderer reads it from any thread); a file read once, however many
 * pictures name it. */
#ifndef KHDAYS_TEXTURE_LEVELS_H
#define KHDAYS_TEXTURE_LEVELS_H

#include "textures.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The DDS file at `path` (UTF-8, as khdays_mods_find gives it). NULL when it cannot be read or is of a kind not kept
 * so (DXT1, DXT3, ...: the caller reads it as RGBA); the reason in `why` (may be NULL). */
const KhdaysTextureBlocks *khdays_texture_levels_dds(const char *path, char *why, int why_size);

/* RGBA texels (red low, w x h) as one level, copied. NULL without memory. */
const KhdaysTextureBlocks *khdays_texture_levels_rgba(const uint8_t *rgba, int w, int h);

#ifdef __cplusplus
}
#endif

#endif
