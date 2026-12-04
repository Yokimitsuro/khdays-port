/* The port's 3D geometry: it answers what NitroSystem and the game ask of the DS's geometry engine,
 * its state the DS's in the DS's fixed point, and builds a polygon list the GPU renderer
 * (host/render/gpu_raster3d.c) and the reference rasterizer (gpu/gpu3d.c) draw. Commands run at once:
 * no FIFO, never busy; SwapBuffers closes the list. Plain C (docs/RENDERING.md, "The 3D"). */
#ifndef KHDAYS_GFX_G3D_H
#define KHDAYS_GFX_G3D_H

#include <stdint.h>

/* The DS's polygon and vertex RAM: what the DS draws of a list, in the
 * order the polygons come (the rest it drops). The port's lists have no such
 * limit: the polygons beyond are kept and drawn, marked KHDAYS_G3D_BEYOND_DS,
 * which the reference (gpu/gpu3d.c) leaves out as the DS does. */
#define KHDAYS_G3D_DS_POLYS 2048
#define KHDAYS_G3D_DS_VERTS 6144

/* A vertex of a list: clipped, through the viewport. The layout is the
 * shaders' too (port/shaders/raster3d.hlsl). */
typedef struct KhdaysG3dVertex {
    float x, y;    /* screen, pixels (y down) */
    float z;       /* z / w, -1..1 */
    float w;       /* clip w, 12 fractional bits as a float */
    float r, g, b; /* 6 bits each */
    float s, t;    /* texels, 4 fractional bits as a float */
    float a;       /* a mod's vertex alpha, 0..1, times the polygon's (the game's: 1) */
} KhdaysG3dVertex;

typedef struct KhdaysG3dPolygon {
    uint32_t attr, tex, pltt; /* POLYGON_ATTR, TEXIMAGE_PARAM, PLTT_BASE */
    int32_t first, count;     /* in the vertex list */
    float ymin, ymax;
    int32_t translucent;
    int32_t flags;       /* KHDAYS_G3D_HUD, KHDAYS_G3D_BEYOND_DS, KHDAYS_G3D_MOD */
    int32_t replacement; /* the texture drawn instead (runtime/mods/textures.h), or -1 (or a bank's, below) */
    int32_t shadow;      /* a character shadow's caster or receiver: its mask (gfx/character_shadow.h) */
} KhdaysG3dPolygon;

/* A game polygon whose texture is in a texture bank past the DS's VRAM (runtime/display/texture_banks.h):
 * its `replacement` until the frame package's list is marked (textures.h), -2 less the bank. */
#define KHDAYS_G3D_BANK_REPLACEMENT(bank) (-2 - (int32_t)(bank))
#define KHDAYS_G3D_BANK_OF(replacement) (-2 - (int32_t)(replacement))

/* A polygon as the game sent it, before clipping, in a list's `pre` arrays: its vertices in clip space
 * (the game's in fixed point, a mod's in floats, ten words each), what it was drawn with, and the key
 * that finds the same polygon in the next list (its model draw and its place in it). */
typedef struct KhdaysG3dPreVertex {
    int32_t word[10];
} KhdaysG3dPreVertex;

typedef struct KhdaysG3dPreInfo {
    uint64_t draw;       /* the model draw's resource, 0 for none (8 bytes
                           * whatever the process's pointers: a frame package
                           * records it) */
    uint32_t occurrence; /* that resource's draws before this one in the list */
    uint32_t ordinal;    /* the polygon's place in the draw (or among those outside draws) */
    uint8_t viewport[4]; /* x1, y1, x2, y2 */
    int32_t widen;       /* the clip factor, in 1/4096 */
} KhdaysG3dPreInfo;

/* The flags below share bits (8-15 a sky's layer, 18-23 a shadow's receiver ID): docs/RENDERING.md, "Polygon
 * flags", has the map and the rules for a new one. */
#define KHDAYS_G3D_HUD 0x1       /* sent by the HUD's own drawing (khdays_g3d_set_hud) */
#define KHDAYS_G3D_BEYOND_DS 0x2 /* the DS's polygon or vertex RAM would not have held it */
#define KHDAYS_G3D_MOD 0x4       /* a mod's model's, drawn instead of the game's (runtime/mods/models.h): no DS's */
#define KHDAYS_G3D_SKY 0x10      /* a mod's sky: behind everything else, its layer in bits 8-15 */
#define KHDAYS_G3D_SEQUENCE 0x20 /* ordered native sequence commands; pltt identifies the retained program */
#define KHDAYS_G3D_MARKER 0x40   /* screen-projected selection art: after world geometry, inside the 3D layer */
/* Sent through an orthographic projection (MTX_OrthoW: the field's panel, Camera_CommitMatricesEx, and the room
 * change's wipe): the screen's layer, not the world's, so KH2's fog and the lights' tint leave it. Bit 10: bits 8-15
 * are a sky's layer only with KHDAYS_G3D_SKY, which is never drawn so. */
#define KHDAYS_G3D_ORTHOGRAPHIC 0x400
/* A KH2 map's polygon (its background, pieces and alpha pass: khdays_g3d_mod_kh2_map): passes at an equal depth, as
 * KH2's GEQUAL (TEST 0x5010d, 0x5001d) does. Bit 11: in a sky's layer too, so read by KHDAYS_G3D_IS_KH2_MAP, which takes
 * a sky at its distance (KH2's own: the map's doubled vertex colour and less-or-equal test, docs/KH2_MAPS.md). */
#define KHDAYS_G3D_KH2_MAP 0x800
/* A KH2 map's piece seen through about the player (khdays_g3d_mod_kh2_spot: dk::SpotBlend): its pixels' alpha times
 * KH2's mask at the frame's spot (frame_package.h kh2_spot), drawn with the translucent polygons, writing its depth as
 * KH2 draws it (into its own buffer, its Z written). Bit 12: a sky's layer's too (KHDAYS_G3D_SKY_DISTANCE has it), so
 * read only without KHDAYS_G3D_SKY. */
#define KHDAYS_G3D_KH2_SPOT 0x1000
#define KHDAYS_G3D_CLIP 0x20000000 /* a mod model's clip volume: not drawn; the world inside it left out */
/* A KINGDOM HEARTS II effect's triangle (assets/kh2_effect.h, runtime/mods/kh2_corridors.h): after the translucent
 * polygons, before the markers, in the order sent, depth-tested; blended as the GS's ALPHA byte in its `pltt` says,
 * (A - B) * C / 128 + D, with A, B, D the source colour, the colour there or 0 and C the source alpha. Its own
 * depth rules below. (Bits 0x80, 0x100 and 0x10000-0x40000 are the shadows', and a sprite shadow's receiver ID is in
 * bits 18-23: character_shadow.h.) */
#define KHDAYS_G3D_EFFECT 0x1000000
#define KHDAYS_G3D_EFFECT_DEPTH_WRITE 0x2000000   /* writes its depth (the GS's ZBUF without ZMSK) */
#define KHDAYS_G3D_EFFECT_DEPTH_ONLY 0x4000000    /* its depth alone, no colour (the GS's TEST 0x72001) */
#define KHDAYS_G3D_EFFECT_NO_DEPTH_TEST 0x8000000 /* drawn whatever lies nearer (TEST 0x3000d) */
/* The world's own (a KH2 map's alpha pass, runtime/rooms/kh2_map.cpp): after the opaque polygons and the shadows'
 * receivers, before the translucent polygons, in the order sent, as KH2 draws a map's alpha pass before its characters
 * and effects (after them, Days's translucent prizes, effects and enemies behind it were drawn over). An effect's
 * triangle alone: bit 23 is a shadow sprite's receiver ID's otherwise (character_shadow.h), which no effect is. */
#define KHDAYS_G3D_EFFECT_WORLD 0x800000
/* (khdays_g3d_effect_polygon's `effect_flags` only) in the sky at its distance (KHDAYS_G3D_SKY_DISTANCE) */
#define KHDAYS_G3D_EFFECT_SKY KHDAYS_G3D_SKY
/* Its picture the 3D drawn the frame before, each corner showing it at the place its s, t give: sent as the screen's
 * 0..1 times 16384 (x left to right, y top to bottom), kept as the DS's pixel there in 16ths, as its corners are. KH2's
 * screen distortions (pppSnoMdlDttNorm and the others). Bit 9: bits 8-15 are a sky's layer only with KHDAYS_G3D_SKY. */
#define KHDAYS_G3D_EFFECT_SCREEN 0x200
/* A mod's model's polygon in a colour's flash (khdays_g3d_mod_flash): its pixels' colour mixed with that colour as
 * the PS2 GS's fog mixes, F / 255 the pixel's and the rest the colour's, F in its `pltt`'s bits 0-7 and the colour's
 * red, green and blue in bits 8-15, 16-23 and 24-31 (KH2's object fog: a weapon appearing, YS::WEAPON::appear). */
#define KHDAYS_G3D_MOD_FLASH 0x10000000
#define KHDAYS_G3D_CLIP_OWNER 0x40000000 /* a polygon of a model with a clip volume: drawn inside one */
/* Fogged as KINGDOM HEARTS II fogs (khdays_g3d_mod_kh2_fog): each pixel's colour F / 255 its own and the rest the
 * frame's KH2 fog colour before it blends, F = 255 (far - w) / (far - near) kept between the fog's min and max
 * (kn::VU1Draw::setFogRange, setFogLimiter; the GS's fog), w its distance (runtime/display/frame_package.h kh2_fog). */
#define KHDAYS_G3D_KH2_FOG ((int32_t)0x80000000u)
/* Its pixels glow as KH2's glare marks them (kn::send_BG_KICK, the frame's KH2 glow: frame_package.h kh2_glow): all of
 * them (KHDAYS_G3D_GLOW: glare 2, or a corner's vertex alpha over 0x80), or those whose replacement's texel has the
 * alpha 255 (KHDAYS_G3D_GLOW_TEXELS: glare 3, the HD picture's alpha over 0x80, registered so). In a shadow sprite's
 * receiver bits (character_shadow.h: 18-23), which no polygon that glows has. */
#define KHDAYS_G3D_GLOW 0x200000
#define KHDAYS_G3D_GLOW_TEXELS 0x400000
#define KHDAYS_G3D_SKY_LAYER(flags) (((flags) & KHDAYS_G3D_SKY) ? ((flags) >> 8) & 0xff : 0)
/* A sky's layer that is none: its pixels' depth by their distance (shaders/g3d_polygon.hlsli polygon_depth), tested
 * less or equal, as a KH2 map's far pixels: KH2's HD build tests its map against its skies (the Z clear after a sky,
 * kn::send_VU1DRAW_CLEARZBUFFER, clears nothing). 0xfc: bits 8 and 9 clear, as an effect's screen bit. */
#define KHDAYS_G3D_SKY_DISTANCE 0xfc
#define KHDAYS_G3D_SKY_AT_DISTANCE(flags) (KHDAYS_G3D_SKY_LAYER(flags) == KHDAYS_G3D_SKY_DISTANCE)
/* Whether a polygon is a KH2 map's (KHDAYS_G3D_KH2_MAP): a sky only at its distance (KH2's own skies, whose layer has
 * the bit); a mod's sky of another layer has bits 8-15 for its layer, not these flags (nor bits 9, 10 and 12's) */
#define KHDAYS_G3D_IS_KH2_MAP(flags)                                                                                   \
    (((flags) & KHDAYS_G3D_SKY) ? KHDAYS_G3D_SKY_AT_DISTANCE(flags) : ((flags) & KHDAYS_G3D_KH2_MAP) != 0)
#define KHDAYS_G3D_OVER_2D                                                                                             \
    0x8 /* a HUD polygon the DS shows over all its 2D (its BG0 the top layer): the one
                                  * picture puts it in front of its shapes, widescreen leaves it in place (the
                                  * game over's floating orb, by the menu's line) */

/* A pointer member in 8 bytes whatever the process's pointers are: a frame
 * package (runtime/display/frame_package.h) records the list as it is in memory,
 * and is read the same by any build that writes one. */
#define KHDAYS_G3D_POINTER(type, name)                                                                                 \
    union {                                                                                                            \
        type *name;                                                                                                    \
        uint64_t name##_slot;                                                                                          \
    }

/* A list in drawing order: opaque, projected shadows, translucent (Y-sorted unless manual), then selection
 * markers in submission order. It holds its polygons and vertices in memory of its own. */
typedef struct KhdaysG3dList {
    int32_t npolys, nverts;
    uint32_t swap_params; /* the SwapBuffers bits it is drawn with */
    float widen;          /* its horizontal clip factor (1 at 4:3) */
    int32_t beyond_ds;    /* how many of its polygons the DS would have dropped */
    KHDAYS_G3D_POINTER(KhdaysG3dPolygon, polys);
    KHDAYS_G3D_POINTER(KhdaysG3dVertex, verts);
    int32_t poly_capacity, vert_capacity; /* what `polys` and `verts` have room for */
    /* The same polygons before clipping, in the order sent, the culled ones
     * too: `pre` holds what each was drawn with (first and
     * count into `pre_verts`), `pre_info` its key. */
    /* The camera NitroSystem sent for it (NNS_G3dGlbFlushP: its projection
     * and camera matrices, the DS's fixed point, as the first flush of the
     * list gave them) and how many flushes it had. */
    int32_t flushes;
    int32_t camera[12], projection[16];
    int32_t npre, npre_verts;
    KHDAYS_G3D_POINTER(KhdaysG3dPolygon, pre);
    KHDAYS_G3D_POINTER(KhdaysG3dPreInfo, pre_info);
    KHDAYS_G3D_POINTER(KhdaysG3dPreVertex, pre_verts);
    int32_t pre_capacity, pre_vert_capacity;
} KhdaysG3dList;

/* `to` becomes a copy of `from`, its memory grown as needed; 0 when there is
 * no memory for it (`to` is then left empty). */
int khdays_g3d_list_copy(KhdaysG3dList *to, const KhdaysG3dList *from);

/* Room in `list` for `polys` polygons and `verts` vertices; 0 if there is
 * no memory. */
int khdays_g3d_list_reserve(KhdaysG3dList *list, int32_t polys, int32_t verts);

void khdays_g3d_list_free(KhdaysG3dList *list);

/* `out` becomes the list built from `from`'s polygons before clipping -- culled, clipped and put
 * through the viewport as the game's lists are -- with `vertices` in place of `from`'s pre_verts when
 * not NULL (gfx/g3d_interp.h). Touches nothing shared: safe on any thread. 0 when out of memory. */
int khdays_g3d_finish(const KhdaysG3dList *from, const KhdaysG3dPreVertex *vertices, KhdaysG3dList *out);

/* The model draws (runtime/mods/models.cpp): the polygons sent from now on come
 * from a draw of `resource`, until khdays_g3d_draw_end -- their key (above). */
void khdays_g3d_draw_begin(const void *resource);

/* The texture bank the textures sent from now on are in (runtime/display/texture_banks.h): 0 the DS's
 * VRAM. */
void khdays_g3d_texture_bank(int32_t bank);

/* A PLTT_BASE carrying a bank (texture_banks.h khdays_texture_banks_tag_pltt): the DS reads only its 13 low
 * bits, so the port puts the bank above them for the textures the game sets apart from a model's draw (the
 * field's prize pictures): the bit, and the bank in bits 16-30. The texture set before it is the bank's. */
#define KHDAYS_G3D_PLTT_BANK_TAG 0x80000000u
#define KHDAYS_G3D_PLTT_BANK(word) ((int32_t)(((word) >> 16) & 0x7fffu))

/* NNS_G3dGlbFlushP (prepare.py HOOKS): the camera of the list being built. */
void khdays_g3d_frame_camera(const int32_t projection[16], const int32_t camera[12]);
void khdays_g3d_draw_end(void);

/* The camera (world to view) of the latest flush, the draws' after it, as a
 * float matrix like khdays_g3d_matrices'; 0 before the first flush. */
int khdays_g3d_camera(float camera[16]);

/* The camera of the list being built's first flush (the frame's field camera: the enemies' own flushes after it fold
 * it into the projection and leave the identity there), as khdays_g3d_camera's; 0 before it. */
int khdays_g3d_list_camera(float camera[16]);

/* NNS_G3dGlbFlush and NNS_G3dGlbFlushP (prepare.py HOOKS): the base transform
 * the flush sends (NNSG3dGlb +0x94: rotation 3x3, translation, scale, fx32).
 * Flush multiplies it onto the camera in the position matrix; FlushP folds
 * camera and base into the projection and leaves the position at identity
 * (`in_projection`). */
void khdays_g3d_flush_base(const int32_t base[15], int in_projection);
/* The latest flush's base transform (a model's place in the world, without the
 * camera) as a float matrix like khdays_g3d_matrices': translation x rotation x
 * scale. 1: Flush's (the position matrix starts at camera x base), 2: FlushP's
 * (it starts at identity), 0: none yet. */
int khdays_g3d_base(float base[16]);
/* Gfx_ApplyBaseTransform (prepare.py HOOKS; Obj_RenderModel's draws, the battle's shots Ov022_DrawShot): it loads
 * the projection, multiplies the camera onto it and loads the base into the position, without a flush: the
 * position then holds the model's place in the world. Set by it, cleared by the next NNS_G3dGlbFlush(P);
 * khdays_g3d_camera_in_projection: 1 while so (khdays_g3d_base still says the last flush's). */
void khdays_g3d_camera_in_projection_set(void);
int khdays_g3d_camera_in_projection(void);
/* A base transform's words (NNSG3dGlb +0x94: rotation rows, translation,
 * scale, fx32) as such a matrix: the GE's MTX_MULT_4x3 of the rotation and
 * translation, then MTX_SCALE (a vertex scaled, turned, moved). */
static inline void khdays_g3d_base_matrix(const int32_t words[15], float base[16])
{
    for (int i = 0; i < 16; ++i)
        base[i] = 0.0f;
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r)
            base[c * 4 + r] = (float)words[c * 3 + r] / 4096.0f * ((float)words[12 + c] / 4096.0f);
    for (int r = 0; r < 3; ++r)
        base[12 + r] = (float)words[9 + r] / 4096.0f;
    base[15] = 1.0f;
}

void khdays_g3d_reset(void);

/* --- What the game sends ---------------------------------------------------------- */

/* How many parameter words `command` takes; -1 for a number that is no
 * command (it takes none, and does nothing). */
int khdays_g3d_param_count(unsigned command);

/* One command with its parameters, run at once. */
void khdays_g3d_command(unsigned command, const uint32_t *params);

/* Words as GXFIFO takes them: a word of up to four packed command numbers,
 * then their parameters in order. A packed command's parameters may come in
 * later calls (the decoding carries over). */
void khdays_g3d_words(const uint32_t *words, uint32_t count);

/* One store to a command port, 0x04000440-0x040005ff (`offset` from
 * 0x04000000): one parameter of its command, or the command itself for one
 * that takes none. */
void khdays_g3d_port(uint32_t offset, uint32_t value);

/* --- What the game reads back ----------------------------------------------------- */

/* A status or result register, 0x04000600-0x040006a3 (`offset` from
 * 0x04000000): GXSTAT (never busy, the FIFO always empty, the matrix stack
 * levels and error, the box test), RAM_COUNT (what the DS's RAM would hold),
 * the position and vector test results, the clip and vector matrices. */
uint32_t khdays_g3d_read(uint32_t offset);

/* GXSTAT written: bit 15 acknowledges a matrix stack error (and resets the
 * projection and texture stacks' levels), bits 30-31 the FIFO's IRQ mode. */
void khdays_g3d_status_written(uint32_t value);

/* Whether the geometry FIFO's interrupt condition holds (GXSTAT bits 30-31:
 * less than half full, or empty -- with no FIFO, both always). */
int khdays_g3d_fifo_irq(void);

/* --- The lists ---------------------------------------------------------------------- */

/* Whether a SwapBuffers has closed a list the next VBlank shows. */
int khdays_g3d_swap_pending(void);

/* SwapBuffers so far: one per logic frame the game draws (KHDAYS_TRACE_TIMING). */
uint32_t khdays_g3d_swap_count(void);

/* VBlank: the oldest closed list becomes the one shown; returns whether
 * one did. */
int khdays_g3d_vblank(void);

/* The list shown, in drawing order (valid until the next VBlank). */
const KhdaysG3dList *khdays_g3d_shown(void);

/* --- The port's own marks (nothing the game reads or the DS draws changes) ------- */

/* A wider picture (widescreen): from the next list on, polygons are clipped
 * at x = +-k*w instead of +-w, keeping what lies beside the DS's view (the
 * vertices beyond its 256 columns get x < 0 or >= 256). 1 is the DS's. The
 * matrices and the tests stay the DS's. */
void khdays_g3d_set_widen(float k);

/* The polygons sent from now on are the HUD's (1), the HUD's shown over the
 * 2D (2: KHDAYS_G3D_OVER_2D), or not (0), so that widescreen can keep the HUD
 * to the sides and the one picture's 3D shapes place it (host/render/gpu_raster3d.c). */
void khdays_g3d_set_hud(int on);

/* What the polygons drawn from now on are faded by, 0..1 (1: as they are; a polygon faded out is not drawn). */
void khdays_g3d_set_fade(float fade);

/* What the colours of the game's and the mods' polygons drawn from now on are multiplied by, a channel each (1 as they
 * are; held to the brightest): KH2's lights a boss's script has on (runtime/kh2_enemies/shell.h). Never the HUD's
 * polygons nor KH2's effects' (their colours their own). Back to 1 with khdays_g3d_reset. */
void khdays_g3d_set_tint(float r, float g, float b);

/* Selection-marker draws only. Does not change HUD placement or the ordering of the 2D layers. */
void khdays_g3d_set_marker(int on);

/* The building list's stable slot (0..3), for transient images retained with that list. */
int khdays_g3d_build_slot(void);

/* --- A mod's model, drawn instead of the game's (runtime/mods/models.h) ---------------- */

/* The matrices now as floats (1.0 the DS's 0x1000): position, vector and
 * projection. The DS's row-major arrays for row vectors are, read as they
 * lie, column-major matrices for column vectors: the same transform. */
void khdays_g3d_matrices(float position[16], float vector[16], float projection[16]);

/* What the next polygons would be drawn with: the material and the colour
 * as the game set them. */
typedef struct KhdaysG3dMaterial {
    uint32_t attr;                                        /* POLYGON_ATTR as set (latched at the next BEGIN_VTXS) */
    uint32_t tex, pltt;                                   /* TEXIMAGE_PARAM, PLTT_BASE */
    int color[3];                                         /* the vertex colour, 5 bits each */
    int diffuse[3], ambient[3], specular[3], emission[3]; /* 5 bits each */
} KhdaysG3dMaterial;
void khdays_g3d_material(KhdaysG3dMaterial *out);
/* The texture matrix now (1.0 the DS's 0x1000; its translation in 16ths of a texel), as a material's texture
 * animation left it: applied to TEXCOORD when TEXIMAGE_PARAM's bits 30-31 are 1. */
void khdays_g3d_texture_matrix(float out[16]);

/* The colour a vertex of unit normal `n` (in the vector matrix's space) gets
 * from `m` and the lights now -- the DS's lighting (GBATEK's "Internal
 * Operation on Normal Command") with the lights `m->attr` turns on, in
 * floats and not rounded; `m->color` when it turns none on. 6 bits a
 * channel. */
void khdays_g3d_light(const KhdaysG3dMaterial *m, const float n[3], float rgb[3]);
/* The four lights now (a diagnosis's): each one's colour, 5 bits a channel, and its vector as LIGHT_VECTOR
 * left it (in the vector matrix's space, 1.0 the DS's 0x1000). */
void khdays_g3d_lights(int colors[4][3], int vectors[4][3]);

/* A vertex of a mod's polygon in clip space, in floats (1.0 the DS's
 * 0x1000). */
typedef struct KhdaysG3dClipVertex {
    float x, y, z, w;
    float r, g, b; /* 6 bits */
    float s, t;    /* texels, 4 fractional bits */
    float a;       /* alpha, 0..1, blended across the polygon */
} KhdaysG3dClipVertex;

/* A polygon of a mod's model into the list being built, culled and clipped as the DS's are except at
 * the far plane: what lies past it is drawn at its depth. `sky` > 0 makes it a sky layer, behind
 * everything and in front of the layers before it. `replacement` is its texture
 * (runtime/mods/textures.h), -1 for none. */
void khdays_g3d_mod_polygon(const KhdaysG3dClipVertex *v, int n, uint32_t attr, uint32_t tex, int32_t replacement,
                            int translucent, int sky);

/* How far past the view's sides a piece or a polygon of a mod's model must lie, wholly, to be left
 * out (khdays_g3d_mod_cull_sides): this many times the view's half-width and half-height, so that a
 * picture between two of the game's steps (g3d_interp.h), the camera turning, finds everything it
 * shows. */
#define KHDAYS_G3D_CULL_MARGIN 2.0f

/* Whether a mod's polygons can be left out of what is being drawn (in a model draw: not otherwise,
 * where a polygon's place is its material's count) and, if so, the view's sides they must lie wholly
 * past, in clip space: x > *kx * w or x < -*kx * w, y > *ky * w or y < -*ky * w
 * (KHDAYS_G3D_CULL_MARGIN times the sides finish_mod_polygon clips at). */
int khdays_g3d_mod_cull_sides(float *kx, float *ky);

/* The mod polygons sent from now (khdays_g3d_mod_polygon) in a colour's flash, `flash` as KHDAYS_G3D_MOD_FLASH's
 * `pltt` (bits 0-7 how much of the pixel shows, 255 all; the colour above); 0: none. */
void khdays_g3d_mod_flash(uint32_t flash);

/* The mod polygons and the map's alpha pass sent from now fogged as KH2 fogs (KHDAYS_G3D_KH2_FOG), or not (0). */
void khdays_g3d_mod_kh2_fog(int on);

/* The mod polygons and KH2 effect triangles sent from now are a KH2 map's (KHDAYS_G3D_KH2_MAP), or not (0). */
void khdays_g3d_mod_kh2_map(int on);

/* The mod polygons and KH2 effect triangles sent from now are a KH2 map's piece seen through about the player
 * (KHDAYS_G3D_KH2_SPOT), or not (0). */
void khdays_g3d_mod_kh2_spot(int on);

/* The mod polygons sent from now glow (KHDAYS_G3D_GLOW, KHDAYS_G3D_GLOW_TEXELS: `flags` one of them), or not (0). */
void khdays_g3d_mod_glow(int32_t flags);

/* `polygons` polygons of a mod's, of attributes `attr`, left out of the model draw: counted as made
 * without making them, so that each later polygon of the draw keeps its place (the pictures between
 * steps pair polygons by it). */
void khdays_g3d_mod_skip(uint32_t attr, uint32_t polygons);

/* A KH2 effect's triangle or quad (KHDAYS_G3D_EFFECT): `gs_alpha` the GS ALPHA byte it blends with, `effect_flags`
 * its KHDAYS_G3D_EFFECT_* depth rules, `replacement` its picture (runtime/mods/textures.h, -1 for none: its vertex
 * colours alone). Its vertices' colours are factors x 63 (the GS's 0x80, 1, is 63; up to twice that), their
 * alpha 0..1, s and t as a mod model's (a 1024 x 1024 texture repeated). */
void khdays_g3d_effect_polygon(const KhdaysG3dClipVertex *v, int n, int32_t replacement, uint32_t gs_alpha,
                               uint32_t effect_flags);
/* The identity of the next KH2 effect triangle sent (its draw's key, kh2::EffectDraw::key, and its place in it), kept
 * for that one triangle: the pictures between two game frames find it in the older list (g3d_interp.h) and place it
 * between, as a model's polygons; a triangle with none (key 0) is drawn where the newer list has it. */
void khdays_g3d_set_effect_key(uint64_t key, uint32_t index);
#define KHDAYS_G3D_KEYED_EFFECT 0x80000000u /* a KhdaysG3dPreInfo's ordinal: an effect triangle's with its identity */

/* A triangle of a mod model's closed clip volume (runtime/mods/secondary model_link.h clip_volumes), both sides,
 * first in the drawing order: not drawn; a polygon not of such a model (not KHDAYS_G3D_CLIP_OWNER) is left out
 * where it lies between the nearest and the farthest of the volumes a pixel shows (docs/RENDERING.md). */
void khdays_g3d_clip_polygon(const KhdaysG3dClipVertex *v);
/* While on, the mod polygons sent are a clip volume's owner's (KHDAYS_G3D_CLIP_OWNER). */
void khdays_g3d_set_clip_owner(int on);

/* A screen-projected sequence in the 3D layer; its program is retained in the frame package.
 * The shader samples the atlas and blends each element against the scene at full alpha precision. */
void khdays_g3d_sequence_polygon(const KhdaysG3dClipVertex *v, int n, uint32_t attr, int32_t atlas, uint32_t program);

/* What runs as the game closes each 3D list (its SwapBuffers), before the list is put in its drawing order: the
 * port's polygons that belong to no model's draw of that list (runtime/mods/kh2_corridors.h's corridors closing
 * where their oval was, runtime/kh2_enemies/shell.h's enemies ending after their Days enemy is gone). Each hook
 * added once, run in the order added. */
typedef void (*KhdaysG3dSwapHook)(void);
void khdays_g3d_add_swap_hook(KhdaysG3dSwapHook hook);

/* For traces: `hook` hears of each polygon added to the list being built,
 * as it is added (NULL: none). */
typedef void (*KhdaysG3dPolygonHook)(const KhdaysG3dPolygon *polygon, const KhdaysG3dVertex *vertices);
void khdays_g3d_set_polygon_hook(KhdaysG3dPolygonHook hook);

#endif
