/* The 3D's textures by name: each texture a shown list uses, named from where its bytes came from
 * (origin.h, names.h), written out as a PNG the first time it is seen while the dump is on
 * (KHDAYS_DUMP_GRAPHICS=DIR, or the setting), and drawn from a mod's PNG of that name
 * (mods/<Mod>/graphics/<name>.png, any size) while HD graphics are on. */
#ifndef KHDAYS_TEXTURES_H
#define KHDAYS_TEXTURES_H

#include "../../gfx/g3d.h"
#include "../../gpu/vram_map.h"

#include <stdint.h>

/* Whether anything wants the textures' names (then origin.c follows the
 * game's data). */
int khdays_textures_wanted(void);

/* A new list is shown: its polygons' textures, named, dumped, their
 * replacements found. */
void khdays_textures_shown(const KhdaysG3dList *list);

/* The frame package's copy of the shown list: each polygon's `replacement`,
 * the texture drawn instead, or -1. */
void khdays_textures_mark(KhdaysG3dList *list);

/* A picture the card keeps as a texture of its own (KHDAYS_REPLACEMENT_ATLAS: host/render/gpu_hd.c's atlases), its
 * stored levels as its file holds them: BC3's 4x4 blocks of 16 bytes or RGBA (red first), level 0 first, each half
 * the one before, `offsets` each level's first byte in `data` and the end (levels + 1). Kept, never freed. */
#define KHDAYS_BLOCKS_BC3 0u
#define KHDAYS_BLOCKS_RGBA8 1u
typedef struct KhdaysTextureBlocks {
    uint32_t format;
    int width, height, levels;
    const uint8_t *data;
    const uint32_t *offsets;
} KhdaysTextureBlocks;

/* A texture drawn instead of the game's: 8-bit RGBA in a word each (red in
 * the low byte), rows top to bottom; or (KHDAYS_REPLACEMENT_ATLAS) `blocks`, `rgba` NULL. */
typedef struct KhdaysTextureReplacement {
    int width, height;
    const uint32_t *rgba;
    uint32_t info; /* what it is: 0 a picture, else KHDAYS_REPLACEMENT_* */
    const KhdaysTextureBlocks *blocks;
    uint32_t key; /* an atlas picture's KHDAYS_KEY_*: how a KH2 map's opaque pass tests its alpha */
} KhdaysTextureReplacement;

/* A 2D tile sheet (tiles2d.h): its tiles in rows of `columns` (bits 16-31),
 * each `scale` times the DS's 8x8 (bits 8-15); INDEXED when its texels are
 * the game's palette indices (in their low byte) rather than colours. */
#define KHDAYS_REPLACEMENT_INDEXED 0x1u
#define KHDAYS_REPLACEMENT_TILES 0x2u

/* A bitmap the game wrote (a movie's frame, video.c): its picture drawn in
 * place of the bitmap's pixels at the picture's own size, the bitmap's rows
 * of `units` 32-byte units (bits 8-15) and `rows` rows (bits 16-31). The
 * units drawn instead are numbered from the bitmap's start (tiles2d.h). */
#define KHDAYS_REPLACEMENT_BITMAP 0x4u
#define KHDAYS_REPLACEMENT_NO_MIPS 0x10u /* atlas regions are sampled explicitly at their logical size */
/* A 3D texture (a mod's for the game's, a mod's model's or room's, a texture bank's): drawn only by the 3D's
 * polygons, so the graphics card holds it while the polygons drawn use it and may let it go past the most
 * its memory holds (host/render/gpu_hd.c). Every other picture stays on the card once there. */
#define KHDAYS_REPLACEMENT_ON_DEMAND 0x20u
/* A still picture whose texels are followed by their smaller copies (gfx/mips.h), made as it was read: the
 * renderer copies them instead of making them as it uploads it. */
#define KHDAYS_REPLACEMENT_SMALLER 0x40u
/* A KINGDOM HEARTS II picture (a KH2 model's or map's): read smoothed whatever the setting, as KH2's HD build always
 * filters its textures (RSXDeviceImpl::flushContext 0x69f578). */
#define KHDAYS_REPLACEMENT_KH2 0x80u
/* `blocks`, sampled by the card's own filtering as KH2's HD build samples its pictures (KHDAYS_REPLACEMENT_KH2 too). */
#define KHDAYS_REPLACEMENT_ATLAS 0x100u

/* An atlas picture's key: bits 0-7 the vertex alpha a KH2 map's opaque pass tests the filtered alpha against (TEST
 * 0x5010d: As = alpha x vertex alpha over 16 of 128; 0 no test), KHDAYS_KEY_GLARE its glare's texels marked
 * (kh2_map/pictures.cpp: those whose alpha is over 0x80 glow, kn::send_BG_KICK). */
#define KHDAYS_KEY_GLARE 0x100u

/* A texture from a file's data, as the port draws it, into `rgba` (width x
 * height x 4 bytes, the sizes of `param`): `param` its TEXIMAGE_PARAM (the
 * place is ignored), `texels` its data, `index4x4` a 4x4 texture's palette
 * indices (format 5; else NULL), `palette` its palette (NULL for format 7).
 * For the dump without a game (--dump-graphics). */
void khdays_textures_decode(uint32_t param, const uint8_t *texels, uint32_t texel_bytes, const uint8_t *index4x4,
                            uint32_t index_bytes, const uint8_t *palette, uint32_t palette_bytes, uint8_t *rgba);

/* The texture TEXIMAGE_PARAM `param` and PLTT_BASE `pltt` place in `pages`, as the port draws it: its
 * texels as 8-bit RGBA words (red low, rows top to bottom; the caller frees them), NULL without memory. */
uint32_t *khdays_textures_decode_pages(const KhdaysVramPages *pages, uint32_t param, uint32_t pltt);

/* A mod's texture for `name` (mods/<Mod>/graphics/<name>.png, read once), drawn instead of one with
 * TEXIMAGE_PARAM `param`; -1 if there is none. */
int khdays_textures_mod_replacement(const char *name, uint32_t param);

/* `rgba` (width x height) as a PNG at `path`, its directories made; says why
 * not. */
int khdays_textures_write_png(const char *path, const uint8_t *rgba, int width, int height);

/* Where what is drawn is written out now (KHDAYS_DUMP_GRAPHICS=DIR, or the
 * video settings' "Dump graphics"), or "" when nothing is. */
const char *khdays_textures_dump_dir(void);

/* Whether the replacements are drawn: the video settings' "HD graphics",
 * or KHDAYS_HD_GRAPHICS=1 without a window. */
int khdays_textures_hd(void);

/* `rgba` (8-bit RGBA, red first, rows top to bottom; kept, never freed) as
 * a texture drawn instead under `name` -- a mod's model's own (models.h), a 3D
 * texture (KHDAYS_REPLACEMENT_ON_DEMAND): its id, the one already added under
 * that name, or -1 when there is no room. */
int khdays_textures_add(const char *name, int width, int height, const uint8_t *rgba);

/* The same for texels of any kind, with what they are (`info`). */
int khdays_textures_add_info(const char *name, int width, int height, const uint32_t *texels, uint32_t info);

/* The id already added under `name` (its texels then need not be made again), or -1. */
int khdays_textures_known(const char *name);

/* A picture KH2's maps put on an object's texture (kh2_map/objects.cpp, `wear`), added under KHDAYS_WORN and the
 * texture's own name: drawn in its place while the maps are on. khdays_textures_worn says one was added. */
#define KHDAYS_WORN "worn:"
void khdays_textures_worn(void);

/* `blocks` (kept, never freed; one may serve several names) as a 3D texture drawn instead under `name`, sampled from
 * the card's atlases (KHDAYS_REPLACEMENT_ATLAS | ON_DEMAND | KH2 with `info`), tested as `key` says. */
int khdays_textures_add_blocks(const char *name, const KhdaysTextureBlocks *blocks, uint32_t info, uint32_t key);

/* Indices (one a pixel) as an indexed PNG at `path`, its directories made,
 * with `colours` RGB entries of `palette`, index 0 transparent; says why
 * not. */
int khdays_textures_write_indexed_png(const char *path, const uint8_t *indices, int width, int height,
                                      const uint8_t *palette, int colours);

/* How many there are, and each one -- for the renderer, on any thread: one
 * counted here never changes, but for a changing one's texels. */
int khdays_textures_replacements(void);
const KhdaysTextureReplacement *khdays_textures_replacement(int id);
/* The name replacement `id` was found under (the texture's: names.h), or NULL. */
const char *khdays_textures_name(int id);

/* A replacement whose texels the runtime changes as the game runs (a movie's frame: video.c), zero at
 * first: written between khdays_textures_change_begin and _end, which moves its version; read on
 * another thread between khdays_textures_read_begin and _end. One that never changes has version 0. */
int khdays_textures_add_changing(const char *name, int width, int height, uint32_t info);
uint32_t *khdays_textures_change_begin(int id);
void khdays_textures_change_end(int id);
uint32_t khdays_textures_version(int id);
void khdays_textures_read_begin(int id);
void khdays_textures_read_end(int id);

#endif
