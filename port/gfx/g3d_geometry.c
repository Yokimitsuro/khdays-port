/* The port's 3D geometry (g3d.h): GBATEK's arithmetic, the choice marked where it leaves the rounding
 * open; the DS's polygon and vertex RAM no longer limits a list. It runs for every command the game
 * sends, so it is optimized even in Debug builds (whose /RTC checks cannot be combined with it). */
#if defined(_MSC_VER) && !defined(__clang__)
#pragma runtime_checks("", off)
#pragma optimize("gt", on)
#endif

#include "g3d.h"
#include "../runtime/core/phases.h"
#include "character_shadow.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- Not modelled: said once ------------------------------------------------ */

enum {
    MISSING_TEXGEN_NORMAL = 1u << 0,
    MISSING_TEXGEN_VERTEX = 1u << 1,
    MISSING_BEYOND_DS = 1u << 2,
    MISSING_THIRD_LIST = 1u << 3,
    MISSING_MEMORY = 1u << 4,
};

static void missing(unsigned what, const char *text)
{
    static unsigned said;
    if (!(said & what)) {
        said |= what;
        fprintf(stderr, "g3d: %s\n", text);
        fflush(stderr);
    }
}

/* --- Fixed point ------------------------------------------------------------ */

typedef struct Mtx {
    int32_t m[16]; /* row-major, 20.12; vectors are rows: v' = v * M */
} Mtx;

static const Mtx identity = {{0x1000, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0, 0x1000}};

/* a * b */
static Mtx mul(const Mtx *a, const Mtx *b)
{
    Mtx r;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            int64_t sum = 0;
            for (int k = 0; k < 4; ++k) {
                sum += (int64_t)a->m[i * 4 + k] * b->m[k * 4 + j];
            }
            r.m[i * 4 + j] = (int32_t)(sum >> 12);
        }
    }
    return r;
}

static int32_t sext(uint32_t v, int bits)
{
    return (int32_t)(v << (32 - bits)) >> (32 - bits);
}

/* 5-bit to 6-bit, as GBATEK gives it: X*2+1, zero stays zero. */
static int expand5(int c)
{
    return c ? c * 2 + 1 : 0;
}

/* --- State -------------------------------------------------------------------- */

typedef KhdaysG3dVertex Vertex;
typedef KhdaysG3dPolygon Polygon;
typedef KhdaysG3dList List;

/* The horizontal clip factor, in 1/4096: polygons are clipped against
 * x = +-widen * w instead of +-w (khdays_g3d_set_widen). */
#define WIDEN_ONE 4096

/* The lists: the one being built, those a SwapBuffers closed that no VBlank
 * has shown yet (the DS would hold a second one behind the first), and the
 * one shown. */
static List lists[4];
static List *building = &lists[0];
static List *closed[2];
static int nclosed;
static List *shown = &lists[1];

/* A vertex in clip space, before clipping. */
typedef struct Clip {
    int32_t x, y, z, w;
    int r, g, b;    /* 6 bits */
    int32_t s, t;   /* 12.4 */
    int32_t unused; /* a mod's vertex has its alpha here; the game's polygon has one */
} Clip;
_Static_assert(sizeof(Clip) == sizeof(KhdaysG3dPreVertex), "a vertex before clipping is ten words");
_Static_assert(sizeof(KhdaysG3dClipVertex) == sizeof(KhdaysG3dPreVertex), "a mod's vertex is ten words");

static struct {
    int mode;
    Mtx proj, pos, vec, tex;
    Mtx proj_stack[1], pos_stack[32], vec_stack[32], tex_stack[1];
    int proj_sp, pos_sp, tex_sp;
    int stack_error;
    Mtx clip;
    int clip_dirty;

    uint32_t attr_pending, attr; /* POLYGON_ATTR: set / latched at BEGIN_VTXS */
    uint32_t teximage, pltt;
    int32_t bank, tex_bank; /* the texture bank in effect (khdays_g3d_texture_bank), and teximage's */
    int color[3];           /* 5 bits each */
    int32_t raw_s, raw_t, s, t;
    int32_t vx, vy, vz; /* the last vertex (for the partial VTX forms) */
    int prim;           /* BEGIN_VTXS type, -1 outside a list */
    Clip strip[4];
    int strip_count, poly_index;

    int32_t light_vec[4][3], half_vec[4][3];
    int light_color[4][3];
    int diffuse[3], ambient[3], specular[3], emission[3];
    int shininess_on;
    uint8_t shininess[128];

    uint8_t viewport[4];       /* x1, y1, x2, y2 */
    int32_t widen, widen_next; /* the list being built's horizontal clip, the next list's */
    int hud;                   /* the polygons sent now are the HUD's */
    int marker;                /* selection art in the 3D layer, after the world's polygons */
    int clip_owner;            /* mod polygons sent are a clip volume's owner's (khdays_g3d_set_clip_owner) */
    int tinted;                /* the polygons' colours multiplied by `tint` (khdays_g3d_set_tint) */
    float tint[3];
    uint64_t effect_key; /* the next KH2 effect triangle's identity, 0 none (khdays_g3d_set_effect_key) */
    uint32_t effect_index;
    float effect_order; /* the next KH2 effect triangle's place in the drawing order (khdays_g3d_set_effect_order) */
    uint32_t mod_flash; /* mod polygons sent are in a flash (khdays_g3d_mod_flash), 0 none */
    int mod_kh2_fog;    /* mod polygons sent are fogged as KH2 fogs (khdays_g3d_mod_kh2_fog) */
    int mod_kh2_map;    /* mod polygons sent are a KH2 map's (khdays_g3d_mod_kh2_map) */
    int unfogged;       /* the game's polygons sent are left out of it (khdays_g3d_unfogged) */
    int mod_kh2_spot;   /* and a piece of it seen through about the player (khdays_g3d_mod_kh2_spot) */
    float spot_order;   /* that spot's place among KH2's effects */
    int32_t mod_glow;   /* mod polygons sent glow (khdays_g3d_mod_glow) */
    uintptr_t draw;     /* the model draw the polygons come from (khdays_g3d_draw_begin) */
    uint32_t occurrence, draw_ordinal;
    /* the polygons outside model draws, numbered per material (stream_key):
     * open addressing, keys + 1 (0 free), cleared with each list */
    uint32_t *stream_keys, *stream_counts;
    int32_t stream_capacity, stream_used;
    uintptr_t *drawn; /* the resources drawn in the list being built, one per draw */
    int32_t ndrawn, drawn_capacity;
    uint32_t swap_params; /* of the last SwapBuffers: the list being built uses them */

    int box_result;
    int32_t pos_result[4];
    int16_t vec_result[3];
    uint32_t irq_mode; /* GXSTAT bits 30-31 */
} g;

/* Parameter words per command; 0 for one that takes none. */
static const int8_t param_count[0x80] = {
    [0x10] = 1,  [0x11] = 0,  [0x12] = 1, [0x13] = 1, [0x14] = 1, [0x15] = 0,  [0x16] = 16, [0x17] = 12,
    [0x18] = 16, [0x19] = 12, [0x1a] = 9, [0x1b] = 3, [0x1c] = 3, [0x20] = 1,  [0x21] = 1,  [0x22] = 1,
    [0x23] = 2,  [0x24] = 1,  [0x25] = 1, [0x26] = 1, [0x27] = 1, [0x28] = 1,  [0x29] = 1,  [0x2a] = 1,
    [0x2b] = 1,  [0x30] = 1,  [0x31] = 1, [0x32] = 1, [0x33] = 1, [0x34] = 32, [0x40] = 1,  [0x41] = 0,
    [0x50] = 1,  [0x60] = 1,  [0x70] = 3, [0x71] = 2, [0x72] = 1,
};

static int valid_command(unsigned c)
{
    return (c >= 0x10 && c <= 0x1c) || (c >= 0x20 && c <= 0x2b) || (c >= 0x30 && c <= 0x34) || c == 0x40 || c == 0x41 ||
           c == 0x50 || c == 0x60 || (c >= 0x70 && c <= 0x72);
}

int khdays_g3d_param_count(unsigned command)
{
    return command < 0x80 && valid_command(command) ? param_count[command] : -1;
}

/* A command being gathered from the ports or from packed words. */
static unsigned cur_cmd;
static int cur_have;
static uint32_t cur_params[32];

/* GXFIFO's packed-command unpacking. */
static uint8_t fifo_cmds[4];
static int fifo_ncmds, fifo_index, fifo_left;

/* --- Lists: memory of their own ------------------------------------------------ */

int khdays_g3d_list_reserve(KhdaysG3dList *l, int32_t polys, int32_t verts)
{
    if (polys > l->poly_capacity) {
        int32_t n = l->poly_capacity > 0 ? l->poly_capacity : KHDAYS_G3D_DS_POLYS;
        Polygon *grown;
        while (n < polys)
            n *= 2;
        grown = (Polygon *)realloc(l->polys, sizeof(Polygon) * (size_t)n);
        if (grown == NULL)
            return 0;
        l->polys = grown;
        l->poly_capacity = n;
    }
    if (verts > l->vert_capacity) {
        int32_t n = l->vert_capacity > 0 ? l->vert_capacity : KHDAYS_G3D_DS_VERTS;
        Vertex *grown;
        while (n < verts)
            n *= 2;
        grown = (Vertex *)realloc(l->verts, sizeof(Vertex) * (size_t)n);
        if (grown == NULL)
            return 0;
        l->verts = grown;
        l->vert_capacity = n;
    }
    return 1;
}

/* Room in `l` for `polys` polygons and `verts` vertices before clipping. */
static int pre_reserve(KhdaysG3dList *l, int32_t polys, int32_t verts)
{
    if (polys > l->pre_capacity) {
        int32_t n = l->pre_capacity > 0 ? l->pre_capacity : KHDAYS_G3D_DS_POLYS;
        Polygon *grown;
        KhdaysG3dPreInfo *grown_info;
        while (n < polys)
            n *= 2;
        grown = (Polygon *)realloc(l->pre, sizeof(Polygon) * (size_t)n);
        if (grown == NULL)
            return 0;
        l->pre = grown;
        grown_info = (KhdaysG3dPreInfo *)realloc(l->pre_info, sizeof(KhdaysG3dPreInfo) * (size_t)n);
        if (grown_info == NULL)
            return 0;
        l->pre_info = grown_info;
        l->pre_capacity = n;
    }
    if (verts > l->pre_vert_capacity) {
        int32_t n = l->pre_vert_capacity > 0 ? l->pre_vert_capacity : KHDAYS_G3D_DS_VERTS;
        KhdaysG3dPreVertex *grown;
        while (n < verts)
            n *= 2;
        grown = (KhdaysG3dPreVertex *)realloc(l->pre_verts, sizeof(KhdaysG3dPreVertex) * (size_t)n);
        if (grown == NULL)
            return 0;
        l->pre_verts = grown;
        l->pre_vert_capacity = n;
    }
    return 1;
}

static int batch_reserve(KhdaysG3dList *l, int32_t n)
{
    if (n > l->batch_capacity) {
        const int32_t room = n > 64 ? n * 2 : 128;
        struct KhdaysG3dBatch *grown = (struct KhdaysG3dBatch *)realloc(l->batches, sizeof(*grown) * (size_t)room);
        if (grown == NULL)
            return 0;
        l->batches = grown;
        l->batch_capacity = room;
    }
    return 1;
}

/* Room in `l` for `n` posed triangles */
static int posed_reserve(KhdaysG3dList *l, int32_t n)
{
    if (n > l->posed_capacity) {
        int32_t room = l->posed_capacity > 0 ? l->posed_capacity : 1024;
        while (room < n)
            room *= 2;
        struct KhdaysG3dMeshTriangle *grown =
            (struct KhdaysG3dMeshTriangle *)realloc(l->posed, sizeof(*grown) * (size_t)room);
        if (grown == NULL)
            return 0;
        l->posed = grown;
        l->posed_capacity = room;
    }
    return 1;
}

/* `to`'s batches (and the posed triangles they draw) become `from`'s */
static int copy_batches(KhdaysG3dList *to, const KhdaysG3dList *from)
{
    to->nbatches = 0;
    to->nposed = 0;
    if (from->nbatches == 0)
        return 1;
    if (!batch_reserve(to, from->nbatches) || !posed_reserve(to, from->nposed))
        return 0;
    memcpy(to->batches, from->batches, sizeof(*to->batches) * (size_t)from->nbatches);
    to->nbatches = from->nbatches;
    if (from->nposed > 0)
        memcpy(to->posed, from->posed, sizeof(*to->posed) * (size_t)from->nposed);
    to->nposed = from->nposed;
    return 1;
}

/* A batch's polygon (KhdaysG3dList's batches): `first` its batch */
static int is_batch(const Polygon *p)
{
    return p->count == 0 && (p->flags & KHDAYS_G3D_MOD) != 0;
}

int khdays_g3d_list_copy(KhdaysG3dList *to, const KhdaysG3dList *from)
{
    if (!khdays_g3d_list_reserve(to, from->npolys, from->nverts) || !pre_reserve(to, from->npre, from->npre_verts) ||
        !copy_batches(to, from)) {
        to->npolys = to->nverts = to->beyond_ds = 0;
        to->npre = to->npre_verts = 0;
        to->nbatches = 0;
        return 0;
    }
    to->flushes = from->flushes;
    memcpy(to->camera, from->camera, sizeof(to->camera));
    memcpy(to->projection, from->projection, sizeof(to->projection));
    to->npre = from->npre;
    to->npre_verts = from->npre_verts;
    if (from->npre > 0) {
        memcpy(to->pre, from->pre, sizeof(Polygon) * (size_t)from->npre);
        memcpy(to->pre_info, from->pre_info, sizeof(KhdaysG3dPreInfo) * (size_t)from->npre);
    }
    if (from->npre_verts > 0) {
        memcpy(to->pre_verts, from->pre_verts, sizeof(KhdaysG3dPreVertex) * (size_t)from->npre_verts);
    }
    to->npolys = from->npolys;
    to->nverts = from->nverts;
    to->swap_params = from->swap_params;
    to->widen = from->widen;
    to->beyond_ds = from->beyond_ds;
    to->nflares = from->nflares;
    memcpy(to->flares, from->flares, sizeof(to->flares));
    if (from->npolys > 0) {
        memcpy(to->polys, from->polys, sizeof(Polygon) * (size_t)from->npolys);
    }
    if (from->nverts > 0) {
        memcpy(to->verts, from->verts, sizeof(Vertex) * (size_t)from->nverts);
    }
    return 1;
}

void khdays_g3d_list_free(KhdaysG3dList *l)
{
    free(l->polys);
    free(l->verts);
    free(l->pre);
    free(l->pre_info);
    free(l->pre_verts);
    free(l->batches);
    free(l->posed);
    memset(l, 0, sizeof(*l));
}

/* What the DS's polygon and vertex RAM would hold of the list being built. */
static int32_t ds_polys, ds_verts;

/* The list being built's finished polygon of each polygon before clipping (its index in `polys`, -1 culled), in the
 * order recorded: the shadows' finish (khdays_g3d_swap_buffers) marks a replaced one there without finishing the
 * list again. `finished_lost`: a polygon was finished without its record (no memory), the map no longer lines up. */
static int32_t *finished_at;
static int32_t finished_capacity;
static int finished_lost;

/* After recording polygon `pre` (the list's `npre` before) and finishing it (`polys` its `npolys` before) */
static void note_finished(int32_t pre, int32_t polys)
{
    if (building->npre != pre + 1 || building->npolys > polys + 1) {
        finished_lost = 1;
        return;
    }
    if (pre >= finished_capacity) {
        const int32_t n = finished_capacity ? finished_capacity * 2 : 4096;
        int32_t *grown = (int32_t *)realloc(finished_at, sizeof(int32_t) * (size_t)(n > pre ? n : pre + 1));
        if (grown == NULL) {
            finished_lost = 1;
            return;
        }
        finished_at = grown;
        finished_capacity = n > pre ? n : pre + 1;
    }
    finished_at[pre] = building->npolys > polys ? polys : -1;
}

static void clear_list(List *l)
{
    l->flushes = 0;
    l->npolys = l->nverts = 0;
    l->npre = l->npre_verts = 0;
    l->nbatches = 0;
    l->nposed = 0;
    l->beyond_ds = 0;
    l->swap_params = 0;
    l->widen = 1.0f;
    l->nflares = 0;
}

void khdays_g3d_reset(void)
{
    khdays_shadow_reset();
    uintptr_t *drawn = g.drawn;
    const int32_t drawn_capacity = g.drawn_capacity;
    memset(&g, 0, sizeof(g));
    g.drawn = drawn;
    g.drawn_capacity = drawn_capacity;
    g.proj = g.pos = g.vec = g.tex = identity;
    g.clip = identity;
    g.prim = -1;
    g.viewport[2] = 255;
    g.viewport[3] = 191;
    g.widen = g.widen_next = WIDEN_ONE;
    for (int i = 0; i < 4; ++i) {
        clear_list(&lists[i]);
    }
    building = &lists[0];
    shown = &lists[1];
    nclosed = 0;
    ds_polys = ds_verts = 0;
    cur_cmd = 0;
    cur_have = 0;
    fifo_ncmds = fifo_index = fifo_left = 0;
}

/* --- Matrices --------------------------------------------------------------- */

static Mtx *current(void)
{
    switch (g.mode) {
    case 0: return &g.proj;
    case 3: return &g.tex;
    default: return &g.pos;
    }
}

static void set_current(const Mtx *m)
{
    if (g.mode == 0) {
        g.proj = *m;
    } else if (g.mode == 3) {
        g.tex = *m;
    } else {
        g.pos = *m;
    }
    g.clip_dirty = 1;
}

/* C = M * C, on the current matrix (and in mode 2 the vector matrix too,
 * except for MTX_SCALE). */
static void multiply(const Mtx *m, int is_scale)
{
    Mtx r = mul(m, current());
    set_current(&r);
    if (g.mode == 2 && !is_scale) {
        g.vec = mul(m, &g.vec);
    }
}

static void load(const Mtx *m)
{
    set_current(m);
    if (g.mode == 2) {
        g.vec = *m;
    }
}

static const Mtx *clip_matrix(void)
{
    if (g.clip_dirty) {
        g.clip = mul(&g.pos, &g.proj);
        g.clip_dirty = 0;
    }
    return &g.clip;
}

static void stack_push(void)
{
    if (g.mode == 0) {
        if (g.proj_sp > 0)
            g.stack_error = 1;
        g.proj_stack[0] = g.proj;
        g.proj_sp = (g.proj_sp + 1) & 1;
    } else if (g.mode == 3) {
        g.tex_stack[0] = g.tex;
        g.tex_sp = (g.tex_sp + 1) & 1;
    } else {
        if (g.pos_sp >= 31)
            g.stack_error = 1;
        g.pos_stack[g.pos_sp & 31] = g.pos;
        g.vec_stack[g.pos_sp & 31] = g.vec;
        g.pos_sp = (g.pos_sp + 1) & 63;
    }
}

static void stack_pop(uint32_t param)
{
    if (g.mode == 0) {
        g.proj_sp = (g.proj_sp - 1) & 1;
        g.proj = g.proj_stack[0];
    } else if (g.mode == 3) {
        g.tex_sp = (g.tex_sp - 1) & 1;
        g.tex = g.tex_stack[0];
    } else {
        g.pos_sp = (g.pos_sp - sext(param, 6)) & 63;
        if (g.pos_sp >= 31)
            g.stack_error = 1;
        g.pos = g.pos_stack[g.pos_sp & 31];
        g.vec = g.vec_stack[g.pos_sp & 31];
    }
    g.clip_dirty = 1;
}

static void stack_store(uint32_t param)
{
    const int n = param & 31;
    if (g.mode == 0) {
        g.proj_stack[0] = g.proj;
    } else if (g.mode == 3) {
        g.tex_stack[0] = g.tex;
    } else {
        if (n == 31)
            g.stack_error = 1;
        g.pos_stack[n] = g.pos;
        g.vec_stack[n] = g.vec;
    }
}

static void stack_restore(uint32_t param)
{
    const int n = param & 31;
    if (g.mode == 0) {
        g.proj = g.proj_stack[0];
    } else if (g.mode == 3) {
        g.tex = g.tex_stack[0];
    } else {
        if (n == 31)
            g.stack_error = 1;
        g.pos = g.pos_stack[n];
        g.vec = g.vec_stack[n];
    }
    g.clip_dirty = 1;
}

/* --- Lighting --------------------------------------------------------------- */

/* A 10-bit vector (1 sign + 9 fractional bits each) as 12 fractional bits,
 * times the vector matrix's upper-left 3x3. */
static void direction(uint32_t packed, int32_t out[3])
{
    const int64_t v[3] = {(int64_t)sext(packed, 10) << 3, (int64_t)sext(packed >> 10, 10) << 3,
                          (int64_t)sext(packed >> 20, 10) << 3};
    for (int j = 0; j < 3; ++j) {
        out[j] = (int32_t)((v[0] * g.vec.m[0 * 4 + j] + v[1] * g.vec.m[1 * 4 + j] + v[2] * g.vec.m[2 * 4 + j]) >> 12);
    }
}

static int32_t dot(const int32_t a[3], const int32_t b[3])
{
    return (int32_t)(((int64_t)a[0] * b[0] + (int64_t)a[1] * b[1] + (int64_t)a[2] * b[2]) >> 12);
}

/* GBATEK's "Internal Operation on Normal Command"; the rounding of each step
 * is not documented and is chosen here. */
static void normal(uint32_t packed)
{
    int32_t n[3];
    int color[3];
    direction(packed, n);
    if ((g.teximage >> 30) == 2) {
        missing(MISSING_TEXGEN_NORMAL,
                "texture coordinates from normals (GBATEK's shift; not verified against hardware)");
        g.s = (int32_t)((((int64_t)sext(packed, 10) * g.tex.m[0] + (int64_t)sext(packed >> 10, 10) * g.tex.m[4] +
                          (int64_t)sext(packed >> 20, 10) * g.tex.m[8]) >>
                         17) +
                        g.raw_s);
        g.t = (int32_t)((((int64_t)sext(packed, 10) * g.tex.m[1] + (int64_t)sext(packed >> 10, 10) * g.tex.m[5] +
                          (int64_t)sext(packed >> 20, 10) * g.tex.m[9]) >>
                         17) +
                        g.raw_t);
    }
    for (int c = 0; c < 3; ++c) {
        color[c] = g.emission[c] << 12;
    }
    for (int i = 0; i < 4; ++i) {
        int32_t diffuse, shine;
        if (!(g.attr & (1u << i))) {
            continue;
        }
        diffuse = -dot(g.light_vec[i], n);
        if (diffuse < 0)
            diffuse = 0;
        shine = -dot(g.half_vec[i], n);
        if (shine < 0)
            shine = 0;
        shine = (int32_t)(((int64_t)shine * shine) >> 12);
        if (shine > 0x1000)
            shine = 0x1000;
        if (g.shininess_on) {
            shine = g.shininess[shine >> 5 > 127 ? 127 : shine >> 5] << 4;
        }
        for (int c = 0; c < 3; ++c) {
            const int lc = g.light_color[i][c];
            color[c] += (g.specular[c] * lc * shine) >> 5;
            color[c] += (g.diffuse[c] * lc * diffuse) >> 5;
            color[c] += (g.ambient[c] * lc) << 7; /* (a * lc / 32) with 12 fractional bits */
        }
    }
    for (int c = 0; c < 3; ++c) {
        int v = color[c] >> 12;
        g.color[c] = v > 31 ? 31 : v;
    }
}

/* --- Polygons --------------------------------------------------------------- */

/* The polygon `in` clipped against one plane of the clip volume: `axis`
 * (0 x, 1 y, 2 z) against +w (`sign` 1) or -w (-1), the x planes at `widen`
 * times w (WIDEN_ONE: the DS's). */
static int clip_plane(const Clip *in, int n, Clip *out, int axis, int sign, int32_t widen)
{
    int m = 0;
    for (int i = 0; i < n; ++i) {
        const Clip *a = &in[i], *b = &in[(i + 1) % n];
        const int32_t *pa = &a->x, *pb = &b->x;
        const int64_t wa = axis == 0 ? ((int64_t)a->w * widen) >> 12 : a->w;
        const int64_t wb = axis == 0 ? ((int64_t)b->w * widen) >> 12 : b->w;
        const int64_t da = wa - (int64_t)sign * pa[axis]; /* >= 0 inside */
        const int64_t db = wb - (int64_t)sign * pb[axis];
        if (da >= 0) {
            out[m++] = *a;
        }
        if ((da >= 0) != (db >= 0)) {
            const double f = (double)da / (double)(da - db);
            Clip c;
            c.x = a->x + (int32_t)llround((b->x - (double)a->x) * f);
            c.y = a->y + (int32_t)llround((b->y - (double)a->y) * f);
            c.z = a->z + (int32_t)llround((b->z - (double)a->z) * f);
            c.w = a->w + (int32_t)llround((b->w - (double)a->w) * f);
            c.r = a->r + (int)lround((b->r - a->r) * f);
            c.g = a->g + (int)lround((b->g - a->g) * f);
            c.b = a->b + (int)lround((b->b - a->b) * f);
            c.s = a->s + (int32_t)llround((b->s - (double)a->s) * f);
            c.t = a->t + (int32_t)llround((b->t - (double)a->t) * f);
            c.unused = 0;
            out[m++] = c;
        }
    }
    return m;
}

static int translucent(uint32_t attr, uint32_t tex)
{
    const unsigned alpha = (attr >> 16) & 31;
    const unsigned format = (tex >> 26) & 7;
    return (alpha > 0 && alpha < 31) || format == 1 || format == 6;
}

static KhdaysG3dPolygonHook polygon_hook;

void khdays_g3d_set_polygon_hook(KhdaysG3dPolygonHook hook)
{
    polygon_hook = hook;
}

/* The polygon recorded before clipping in the list being built, with its
 * key; what it was drawn with returned (in `spare` when the list's memory is
 * short and it is not recorded, said once). */
/* A loose polygon's material: its texture, palette and attributes but its
 * alpha (a fade), and whether it is a mod's; never 0. */
static uint32_t stream_key(const Polygon *what)
{
    uint32_t h = what->tex * 2654435761u;
    h ^= (what->pltt + 0x9e3779b9u) * 0x85ebca6bu;
    h ^= (what->attr & ~(0x1fu << 16)) * 0xc2b2ae35u;
    h ^= (uint32_t)(what->flags & KHDAYS_G3D_MOD) * 0x27d4eb2fu;
    h ^= h >> 15;
    return h != 0 ? h : 1u;
}

/* The next place among the loose polygons of material `key` in the list being built. */
static uint32_t stream_ordinal(uint32_t key)
{
    if (g.stream_used * 2 >= g.stream_capacity) {
        const int32_t n = g.stream_capacity ? g.stream_capacity * 2 : 64;
        uint32_t *keys = (uint32_t *)calloc((size_t)n, sizeof(uint32_t));
        uint32_t *counts = (uint32_t *)calloc((size_t)n, sizeof(uint32_t));
        if (keys == NULL || counts == NULL) {
            free(keys);
            free(counts);
            return 0;
        }
        for (int32_t i = 0; i < g.stream_capacity; ++i) {
            if (g.stream_keys[i] == 0)
                continue;
            uint32_t at = g.stream_keys[i] & (uint32_t)(n - 1);
            while (keys[at] != 0)
                at = (at + 1) & (uint32_t)(n - 1);
            keys[at] = g.stream_keys[i];
            counts[at] = g.stream_counts[i];
        }
        free(g.stream_keys);
        free(g.stream_counts);
        g.stream_keys = keys;
        g.stream_counts = counts;
        g.stream_capacity = n;
    }
    uint32_t at = key & (uint32_t)(g.stream_capacity - 1);
    while (g.stream_keys[at] != 0 && g.stream_keys[at] != key)
        at = (at + 1) & (uint32_t)(g.stream_capacity - 1);
    if (g.stream_keys[at] == 0) {
        g.stream_keys[at] = key;
        g.stream_counts[at] = 0;
        ++g.stream_used;
    }
    return g.stream_counts[at]++;
}

static const KhdaysG3dPreInfo *record_pre(const void *vertices, int n, const Polygon *what, KhdaysG3dPreInfo *spare)
{
    Polygon *p;
    KhdaysG3dPreInfo *info;
    if (!pre_reserve(building, building->npre + 1, building->npre_verts + n)) {
        missing(MISSING_MEMORY, "no memory for a list's polygons (the ones that do not fit are left out)");
        memset(spare, 0, sizeof(*spare));
        memcpy(spare->viewport, g.viewport, 4);
        spare->widen = g.widen;
        return spare;
    }
    p = &building->pre[building->npre];
    info = &building->pre_info[building->npre];
    ++building->npre;
    *p = *what;
    p->first = building->npre_verts;
    p->count = n;
    /* a KH2 effect's triangle is none of the model draw it comes in (an enemy's effects are drawn with its
     * model, as many triangles as their tick has): the model's polygons keep their places in the draw */
    info->draw = (what->flags & KHDAYS_G3D_EFFECT) ? 0 : g.draw;
    if (info->draw != 0) {
        info->occurrence = g.occurrence;
        info->ordinal = g.draw_ordinal++;
    } else if ((what->flags & KHDAYS_G3D_EFFECT) && g.effect_key != 0) {
        /* a KH2 effect triangle with its identity: found again in the next list by it, whatever was born or ended
         * meanwhile */
        info->occurrence = (uint32_t)(g.effect_key ^ (g.effect_key >> 32));
        info->ordinal = KHDAYS_G3D_KEYED_EFFECT | (g.effect_index & ~KHDAYS_G3D_KEYED_EFFECT);
    } else {
        /* outside model draws: its material for `occurrence`, its place among
         * that material's (an effect whose count changes moves only its own) */
        info->occurrence = stream_key(what);
        info->ordinal = stream_ordinal(info->occurrence);
    }
    memcpy(info->viewport, g.viewport, 4);
    info->widen = g.widen;
    memcpy(&building->pre_verts[building->npre_verts], vertices, sizeof(KhdaysG3dPreVertex) * (size_t)n);
    building->npre_verts += n;
    khdays_shadow_record(building);
    return info;
}

/* A game polygon `v` (n vertices, clip space) into `out`: culled, clipped
 * and through the viewport, with what `in` and `info` say it was drawn with;
 * `ds` the DS's polygon and vertex RAM so far for the list. `report`: the
 * game's own list (said once, the trace hook) -- not the host's pictures. */
static void finish_polygon(List *out, int32_t ds[2], const Clip *v, int n, const Polygon *in,
                           const KhdaysG3dPreInfo *info, int report)
{
    Clip a[10], b[10];
    int count = n;
    Polygon *p;
    double det;
    int front;
    const uint32_t attr = in->attr;
    /* facing: the winding of the first three vertices on screen (y up) */
    det = (double)v[0].x * ((double)v[1].y * v[2].w - (double)v[2].y * v[1].w) -
          (double)v[1].x * ((double)v[0].y * v[2].w - (double)v[2].y * v[0].w) +
          (double)v[2].x * ((double)v[0].y * v[1].w - (double)v[1].y * v[0].w);
    front = det > 0;
    if (det != 0 && ((front && !(attr & 0x80)) || (!front && !(attr & 0x40)))) {
        return;
    }
    if (!(attr & 0x1000)) { /* far-plane intersecting polygons hidden */
        for (int i = 0; i < n; ++i) {
            if (v[i].z > v[i].w) {
                return;
            }
        }
    }
    memcpy(a, v, sizeof(Clip) * n);
    for (int axis = 0; axis < 3 && count > 0; ++axis) {
        count = clip_plane(a, count, b, axis, 1, info->widen);
        count = clip_plane(b, count, a, axis, -1, info->widen);
    }
    if (count < 3 && !(count > 0 && n >= 3)) {
        return;
    }
    if (count == 0) {
        return;
    }
    if (!khdays_g3d_list_reserve(out, out->npolys + 1, out->nverts + count)) {
        if (report) {
            missing(MISSING_MEMORY, "no memory for a list's polygons (the ones that do not fit are left out)");
        }
        return;
    }
    p = &out->polys[out->npolys++];
    p->flags = in->flags & (KHDAYS_G3D_HUD | KHDAYS_G3D_OVER_2D | KHDAYS_G3D_MARKER | KHDAYS_G3D_SHADOW_REPLACED |
                            KHDAYS_G3D_ORTHOGRAPHIC | KHDAYS_G3D_UNFOGGED);
    p->replacement = in->replacement;
    p->shadow = 0; /* a game's polygon is no shadow's caster or receiver */
    /* the DS keeps a polygon while its RAM has room for it, and drops the rest */
    if (ds[0] < KHDAYS_G3D_DS_POLYS && ds[1] + count <= KHDAYS_G3D_DS_VERTS) {
        ++ds[0];
        ds[1] += count;
    } else {
        p->flags |= KHDAYS_G3D_BEYOND_DS;
        ++out->beyond_ds;
        if (report) {
            missing(MISSING_BEYOND_DS, "a list holds more than the DS's polygon and vertex RAM: the port draws them "
                                       "all, the reference only what the DS would");
        }
    }
    p->attr = attr;
    p->tex = in->tex;
    p->pltt = in->pltt;
    p->first = out->nverts;
    p->count = count;
    p->translucent = translucent(attr, in->tex);
    p->ymin = 1e9f;
    p->ymax = -1e9f;
    {
        const float x1 = info->viewport[0], y1 = info->viewport[1];
        const float vw = (float)(info->viewport[2] - info->viewport[0] + 1);
        const float vh = (float)(info->viewport[3] - info->viewport[1] + 1);
        for (int i = 0; i < count; ++i) {
            Vertex *o = &out->verts[out->nverts++];
            const float w = a[i].w != 0 ? (float)a[i].w : 1.0f;
            o->x = ((float)a[i].x + w) * vw / (2 * w) + x1;
            o->y = 192.0f - (((float)a[i].y + w) * vh / (2 * w) + y1);
            o->z = (float)a[i].z / w;
            o->w = w;
            o->r = (float)a[i].r;
            o->g = (float)a[i].g;
            o->b = (float)a[i].b;
            o->s = (float)a[i].s;
            o->t = (float)a[i].t;
            o->a = 1.0f;
            if (o->y < p->ymin)
                p->ymin = o->y;
            if (o->y > p->ymax)
                p->ymax = o->y;
        }
    }
    if (report && polygon_hook != NULL) {
        polygon_hook(p, &out->verts[p->first]);
    }
}

static float polygon_fade = 1.0f;

void khdays_g3d_set_tint(float r, float g_, float b)
{
    g.tinted = r != 1.0f || g_ != 1.0f || b != 1.0f;
    g.tint[0] = r;
    g.tint[1] = g_;
    g.tint[2] = b;
}

/* The projection is orthographic (its w column 0, 0, 0, W: MTX_OrthoW), as the screen's layer is drawn
 * (KHDAYS_G3D_ORTHOGRAPHIC); a perspective one, with the camera in it or not, has a z to w. */
static int orthographic(void)
{
    return g.proj.m[3] == 0 && g.proj.m[7] == 0 && g.proj.m[11] == 0;
}

/* A colour of 6 bits times the tint's channel, held to 63 */
static int tint6(int c, float k)
{
    const int t = (int)((float)c * k + 0.5f);
    return t < 0 ? 0 : t > 63 ? 63 : t;
}

void khdays_g3d_set_fade(float fade)
{
    polygon_fade = fade;
}

/* A polygon's attributes with its alpha faded; 0 when nothing is left of it (the DS's alpha 0 is a wireframe). */
static int faded(uint32_t *attr)
{
    if (polygon_fade < 1.0f) {
        const unsigned alpha = (unsigned)((float)((*attr >> 16) & 31u) * polygon_fade + 0.5f);
        if (alpha == 0) {
            return 0;
        }
        *attr = (*attr & ~(31u << 16)) | (alpha << 16);
    }
    return 1;
}

static void emit_polygon(const Clip *v, int n)
{
    Polygon what;
    int32_t ds[2] = {ds_polys, ds_verts};
    memset(&what, 0, sizeof(what));
    what.attr = g.attr;
    if (!faded(&what.attr)) {
        return;
    }
    what.tex = g.teximage;
    what.pltt = g.pltt;
    what.flags = (g.hud ? KHDAYS_G3D_HUD | (g.hud == 2 ? KHDAYS_G3D_OVER_2D : 0) : 0) |
                 (g.marker ? KHDAYS_G3D_MARKER : 0) | (orthographic() ? KHDAYS_G3D_ORTHOGRAPHIC : 0) |
                 (g.unfogged ? KHDAYS_G3D_UNFOGGED : 0);
    what.replacement = g.tex_bank != 0 && ((g.teximage >> 26) & 7) != 0 ? KHDAYS_G3D_BANK_REPLACEMENT(g.tex_bank) : -1;
    KhdaysG3dPreInfo spare;
    const int32_t pre = building->npre, polys = building->npolys;
    finish_polygon(building, ds, v, n, &what, record_pre(v, n, &what, &spare), 1);
    note_finished(pre, polys);
    ds_polys = ds[0];
    ds_verts = ds[1];
}

static void vertex(int32_t x, int32_t y, int32_t z)
{
    const Mtx *m = clip_matrix();
    Clip c;
    g.vx = x;
    g.vy = y;
    g.vz = z;
    if (g.prim < 0) {
        return; /* outside BEGIN_VTXS */
    }
    if ((g.teximage >> 30) == 3) {
        missing(MISSING_TEXGEN_VERTEX,
                "texture coordinates from vertices (GBATEK's shift; not verified against hardware)");
        g.s =
            (int32_t)((((int64_t)x * g.tex.m[0] + (int64_t)y * g.tex.m[4] + (int64_t)z * g.tex.m[8]) >> 20) + g.raw_s);
        g.t =
            (int32_t)((((int64_t)x * g.tex.m[1] + (int64_t)y * g.tex.m[5] + (int64_t)z * g.tex.m[9]) >> 20) + g.raw_t);
    }
    c.x = (int32_t)(((int64_t)x * m->m[0] + (int64_t)y * m->m[4] + (int64_t)z * m->m[8] + ((int64_t)m->m[12] << 12)) >>
                    12);
    c.y = (int32_t)(((int64_t)x * m->m[1] + (int64_t)y * m->m[5] + (int64_t)z * m->m[9] + ((int64_t)m->m[13] << 12)) >>
                    12);
    c.z = (int32_t)(((int64_t)x * m->m[2] + (int64_t)y * m->m[6] + (int64_t)z * m->m[10] + ((int64_t)m->m[14] << 12)) >>
                    12);
    c.w = (int32_t)(((int64_t)x * m->m[3] + (int64_t)y * m->m[7] + (int64_t)z * m->m[11] + ((int64_t)m->m[15] << 12)) >>
                    12);
    c.r = expand5(g.color[0]);
    c.g = expand5(g.color[1]);
    c.b = expand5(g.color[2]);
    if (g.tinted && !g.hud && !orthographic()) {
        c.r = tint6(c.r, g.tint[0]);
        c.g = tint6(c.g, g.tint[1]);
        c.b = tint6(c.b, g.tint[2]);
    }
    c.s = (int16_t)g.s;
    c.t = (int16_t)g.t;
    c.unused = 0;

    g.strip[g.strip_count++] = c;
    switch (g.prim) {
    case 0: /* separate triangles */
        if (g.strip_count == 3) {
            emit_polygon(g.strip, 3);
            g.strip_count = 0;
        }
        break;
    case 1: /* separate quads */
        if (g.strip_count == 4) {
            emit_polygon(g.strip, 4);
            g.strip_count = 0;
        }
        break;
    case 2: /* triangle strip: every second triangle is wound the other way */
        if (g.strip_count == 3) {
            Clip t[3];
            if (g.poly_index & 1) {
                t[0] = g.strip[1];
                t[1] = g.strip[0];
            } else {
                t[0] = g.strip[0];
                t[1] = g.strip[1];
            }
            t[2] = g.strip[2];
            emit_polygon(t, 3);
            ++g.poly_index;
            g.strip[0] = g.strip[1];
            g.strip[1] = g.strip[2];
            g.strip_count = 2;
        }
        break;
    default: /* quad strip: v0 v1 v3 v2 */
        if (g.strip_count == 4) {
            Clip q[4] = {g.strip[0], g.strip[1], g.strip[3], g.strip[2]};
            emit_polygon(q, 4);
            g.strip[0] = g.strip[2];
            g.strip[1] = g.strip[3];
            g.strip_count = 2;
        }
        break;
    }
}

/* --- A mod's model ---------------------------------------------------------- */

void khdays_g3d_matrices(float position[16], float vector[16], float projection[16])
{
    for (int i = 0; i < 16; ++i) {
        position[i] = (float)g.pos.m[i] / 4096.0f;
        vector[i] = (float)g.vec.m[i] / 4096.0f;
        projection[i] = (float)g.proj.m[i] / 4096.0f;
    }
}

void khdays_g3d_texture_matrix(float out[16])
{
    for (int i = 0; i < 16; ++i) {
        out[i] = (float)g.tex.m[i] / 4096.0f;
    }
}

void khdays_g3d_material(KhdaysG3dMaterial *out)
{
    out->attr = g.attr_pending;
    out->tex = g.teximage;
    out->pltt = g.pltt;
    for (int c = 0; c < 3; ++c) {
        out->color[c] = g.color[c];
        out->diffuse[c] = g.diffuse[c];
        out->ambient[c] = g.ambient[c];
        out->specular[c] = g.specular[c];
        out->emission[c] = g.emission[c];
    }
}

void khdays_g3d_lights(int colors[4][3], int vectors[4][3])
{
    for (int i = 0; i < 4; ++i) {
        for (int c = 0; c < 3; ++c) {
            colors[i][c] = g.light_color[i][c];
            vectors[i][c] = (int)g.light_vec[i][c];
        }
    }
}

/* normal()'s steps, in floats: the lights' vectors and colours, the
 * material's colours and the shininess table as they are now. */
void khdays_g3d_light(const KhdaysG3dMaterial *m, const float n[3], float rgb[3])
{
    float color[3];
    if ((m->attr & 0xf) == 0) {
        for (int c = 0; c < 3; ++c) {
            rgb[c] = (float)m->color[c] * 63.0f / 31.0f;
        }
        return;
    }
    for (int c = 0; c < 3; ++c) {
        color[c] = (float)m->emission[c];
    }
    for (int i = 0; i < 4; ++i) {
        float diffuse, shine;
        if (!(m->attr & (1u << i))) {
            continue;
        }
        diffuse =
            -((float)g.light_vec[i][0] * n[0] + (float)g.light_vec[i][1] * n[1] + (float)g.light_vec[i][2] * n[2]) /
            4096.0f;
        if (diffuse < 0)
            diffuse = 0;
        shine = -((float)g.half_vec[i][0] * n[0] + (float)g.half_vec[i][1] * n[1] + (float)g.half_vec[i][2] * n[2]) /
                4096.0f;
        if (shine < 0)
            shine = 0;
        shine *= shine;
        if (shine > 1)
            shine = 1;
        if (g.shininess_on) {
            const int k = (int)(shine * 4096.0f) >> 5;
            shine = (float)g.shininess[k > 127 ? 127 : k] / 256.0f;
        }
        for (int c = 0; c < 3; ++c) {
            const float lc = (float)g.light_color[i][c];
            color[c] +=
                ((float)m->specular[c] * shine + (float)m->diffuse[c] * diffuse + (float)m->ambient[c]) * lc / 32.0f;
        }
    }
    for (int c = 0; c < 3; ++c) {
        rgb[c] = (color[c] > 31.0f ? 31.0f : color[c]) * 63.0f / 31.0f;
    }
}

/* clip_plane in floats; `made` set when it makes a corner. A corner made on an edge is found from the edge's inside
 * end, so the same edge gives the same corner whichever way the polygon runs (native3d_finish.hlsl clip_side). */
static int clip_plane_f(const KhdaysG3dClipVertex *in, int n, KhdaysG3dClipVertex *out, int axis, int sign, float widen,
                        int *made)
{
    int m = 0;
    for (int i = 0; i < n; ++i) {
        const KhdaysG3dClipVertex *a = &in[i], *b = &in[(i + 1) % n];
        const float *pa = &a->x, *pb = &b->x;
        const float wa = axis == 0 ? a->w * widen : a->w;
        const float wb = axis == 0 ? b->w * widen : b->w;
        const float da = wa - (float)sign * pa[axis];
        const float db = wb - (float)sign * pb[axis];
        if (da >= 0) {
            out[m++] = *a;
        }
        if ((da >= 0) != (db >= 0)) {
            const KhdaysG3dClipVertex *i0 = da >= 0 ? a : b, *o0 = da >= 0 ? b : a;
            const float di = da >= 0 ? da : db, dout = da >= 0 ? db : da;
            const float f = di / (di - dout);
            KhdaysG3dClipVertex c;
            c.x = i0->x + (o0->x - i0->x) * f;
            c.y = i0->y + (o0->y - i0->y) * f;
            c.z = i0->z + (o0->z - i0->z) * f;
            c.w = i0->w + (o0->w - i0->w) * f;
            c.r = i0->r + (o0->r - i0->r) * f;
            c.g = i0->g + (o0->g - i0->g) * f;
            c.b = i0->b + (o0->b - i0->b) * f;
            c.s = i0->s + (o0->s - i0->s) * f;
            c.t = i0->t + (o0->t - i0->t) * f;
            c.a = i0->a + (o0->a - i0->a) * f;
            out[m++] = c;
            *made = 1;
        }
    }
    return m;
}

/* A clipped polygon's corners turned to start at its least (x, then y, z, w): the same triangle sent from another
 * corner (a KH1 room's decal drawn again on its floor's triangle) is clipped to the same corners, fanned alike, so its
 * depth is the same to the last bit, as on KH1's card, which clips no side (native3d_finish.hlsl start_least) */
static void start_least(KhdaysG3dClipVertex *a, int n)
{
    KhdaysG3dClipVertex t[10];
    int least = 0;
    for (int i = 1; i < n; ++i) {
        const KhdaysG3dClipVertex *p = &a[i], *q = &a[least];
        if (p->x < q->x ||
            (p->x == q->x && (p->y < q->y || (p->y == q->y && (p->z < q->z || (p->z == q->z && p->w < q->w))))))
            least = i;
    }
    if (least == 0)
        return;
    for (int i = 0; i < n; ++i)
        t[i] = a[(least + i) % n];
    memcpy(a, t, sizeof(*a) * (size_t)n);
}

/* A mod's depths (z / w): a room's farthest, then the sky's band behind it, short of 1. Each sky
 * layer is a step nearer than the one before, as KH2 paints its skies in turn. */
#define MOD_FAR 0.9999f
#define MOD_SKY_END 0.99995f
#define MOD_SKY_LAYERS 32

static void finish_mod_polygon(List *out, const KhdaysG3dClipVertex *v, int n, const Polygon *in,
                               const KhdaysG3dPreInfo *info, int report)
{
    KhdaysG3dClipVertex a[10], b[10];
    int count = n;
    Polygon *p;
    const uint32_t attr = in->attr;
    const float widen = (float)info->widen / 4096.0f;
    const double det = (double)v[0].x * ((double)v[1].y * v[2].w - (double)v[2].y * v[1].w) -
                       (double)v[1].x * ((double)v[0].y * v[2].w - (double)v[2].y * v[0].w) +
                       (double)v[2].x * ((double)v[0].y * v[1].w - (double)v[1].y * v[0].w);
    const int front = det > 0;
    if (n < 3 || n > 4) {
        return;
    }
    if (det != 0 && ((front && !(attr & 0x80)) || (!front && !(attr & 0x40)))) {
        return;
    }
    /* clipped on every side but the far one: a big floor triangle reaching past it must not vanish */
    memcpy(a, v, sizeof(*v) * n);
    int inside = 1; /* wholly inside each side clip_plane_f tests (its own sums): clipping leaves it as it is */
    int made = 0;   /* a corner made by clipping */
    for (int i = 0; i < n && inside; ++i) {
        const float wx = v[i].w * widen;
        inside = wx - v[i].x >= 0 && wx + v[i].x >= 0 && v[i].w - v[i].y >= 0 && v[i].w + v[i].y >= 0 &&
                 v[i].w + v[i].z >= 0;
    }
    for (int axis = 0; axis < 3 && count > 0 && !inside; ++axis) {
        /* Sequence HUD bounds can extend beyond the DS view before one-screen placement. */
        if (axis < 2 &&
            (in->flags & (KHDAYS_G3D_SEQUENCE | KHDAYS_G3D_HUD)) == (KHDAYS_G3D_SEQUENCE | KHDAYS_G3D_HUD)) {
            continue;
        }
        if (axis == 2) {
            memcpy(b, a, sizeof(*a) * (size_t)count);
        } else {
            count = clip_plane_f(a, count, b, axis, 1, widen, &made);
        }
        count = clip_plane_f(b, count, a, axis, -1, widen, &made);
    }
    if (count < 3) {
        return;
    }
    if (made) {
        start_least(a, count);
    }
    /* the depth, only after clipping with the true one: past the far plane, at it; a sky, its layer */
    {
        const int layer =
            KHDAYS_G3D_SKY_LAYER(in->flags) < MOD_SKY_LAYERS ? KHDAYS_G3D_SKY_LAYER(in->flags) : MOD_SKY_LAYERS;
        const float sky = MOD_SKY_END - (float)(layer - 1) * ((MOD_SKY_END - MOD_FAR) / (float)MOD_SKY_LAYERS);
        for (int i = 0; i < count; ++i) {
            if (KHDAYS_G3D_SKY_AT_DISTANCE(in->flags)) {
                a[i].z = a[i].w * MOD_SKY_END; /* (its depth the pixel's distance: native3d.hlsl, raster3d.hlsl) */
            } else if (layer > 0) {
                a[i].z = a[i].w * sky;
            } else if (a[i].z > a[i].w * MOD_FAR) {
                a[i].z = a[i].w * MOD_FAR;
            }
        }
    }
    if (!khdays_g3d_list_reserve(out, out->npolys + 1, out->nverts + count)) {
        if (report) {
            missing(MISSING_MEMORY, "no memory for a list's polygons (the ones that do not fit are left out)");
        }
        return;
    }
    p = &out->polys[out->npolys++];
    p->flags = in->flags;
    p->replacement = in->replacement;
    p->shadow = in->shadow;
    p->attr = attr;
    p->tex = in->tex;
    p->pltt = in->pltt;
    p->first = out->nverts;
    p->count = count;
    p->translucent = in->translucent;
    p->ymin = 1e9f;
    p->ymax = -1e9f;
    {
        const float x1 = info->viewport[0], y1 = info->viewport[1];
        const float vw = (float)(info->viewport[2] - info->viewport[0] + 1);
        const float vh = (float)(info->viewport[3] - info->viewport[1] + 1);
        for (int i = 0; i < count; ++i) {
            Vertex *o = &out->verts[out->nverts++];
            const float w = a[i].w != 0 ? a[i].w : 1.0f / 4096.0f;
            o->x = (a[i].x + w) * vw / (2 * w) + x1;
            o->y = 192.0f - ((a[i].y + w) * vh / (2 * w) + y1);
            o->z = a[i].z / w;
            o->w = w * 4096.0f;
            o->r = a[i].r;
            o->g = a[i].g;
            o->b = a[i].b;
            o->s = a[i].s;
            o->t = a[i].t;
            /* (an effect's alone: a mod's sky has its layer in these bits) */
            if ((in->flags & (KHDAYS_G3D_EFFECT | KHDAYS_G3D_EFFECT_SCREEN)) ==
                (KHDAYS_G3D_EFFECT | KHDAYS_G3D_EFFECT_SCREEN)) {
                /* the screen's place it shows, through the viewport as its corners: the DS's pixel, in 16ths */
                o->s = ((a[i].s / 16384.0f) * vw + x1) * 16.0f;
                o->t = (192.0f - ((1.0f - a[i].t / 16384.0f) * vh + y1)) * 16.0f;
            }
            o->a = a[i].a;
            if (o->y < p->ymin)
                p->ymin = o->y;
            if (o->y > p->ymax)
                p->ymax = o->y;
        }
    }
    if (report && polygon_hook != NULL) {
        polygon_hook(p, &out->verts[p->first]);
    }
}

int khdays_g3d_shadow_polygon(const KhdaysG3dClipVertex *v, int n, const Polygon *polygon,
                              const KhdaysG3dPreInfo *identity_)
{
    if (!pre_reserve(building, building->npre + 1, building->npre_verts + n))
        return 0;
    Polygon *p = &building->pre[building->npre];
    *p = *polygon;
    p->first = building->npre_verts;
    p->count = n;
    building->pre_info[building->npre++] = *identity_;
    memcpy(&building->pre_verts[building->npre_verts], v, (size_t)n * sizeof(*v));
    building->npre_verts += n;
    return 1;
}

static void mod_polygon(const KhdaysG3dClipVertex *v, int n, uint32_t attr, uint32_t tex, uint32_t pltt,
                        int32_t replacement, int translucent_, int sky, int flags)
{
    Polygon what;
    if (n < 3 || n > 4 || ((flags & KHDAYS_G3D_CLIP) == 0 && !faded(&attr))) {
        return;
    }
    memset(&what, 0, sizeof(what));
    what.attr = attr;
    what.tex = replacement >= 0 ? tex : 0;
    what.pltt = pltt;
    what.flags = KHDAYS_G3D_MOD | flags | (g.marker ? KHDAYS_G3D_MARKER : 0) |
                 (g.clip_owner ? KHDAYS_G3D_CLIP_OWNER : 0) | (g.mod_kh2_fog ? KHDAYS_G3D_KH2_FOG : 0) |
                 (sky > 0 ? KHDAYS_G3D_SKY | (((sky < 255 ? sky : 255) & 0xff) << 8) : 0) |
                 ((flags & KHDAYS_G3D_EFFECT) ? 0 : g.mod_glow) |
                 (g.hud ? KHDAYS_G3D_HUD | (g.hud == 2 ? KHDAYS_G3D_OVER_2D : 0) : 0) |
                 (sky == 0 && orthographic() ? KHDAYS_G3D_ORTHOGRAPHIC : 0) |
                 (sky == 0 && g.mod_kh2_map ? KHDAYS_G3D_KH2_MAP : 0) |
                 (sky == 0 && g.mod_kh2_spot ? KHDAYS_G3D_KH2_SPOT : 0);
    what.replacement = replacement;
    if (sky == 0 && g.mod_kh2_spot) /* (KH2 draws its spot among its effects: a SpotBlend, its type 4) */
        memcpy(&what.shadow, &g.spot_order, sizeof(what.shadow));
    else if (flags & KHDAYS_G3D_EFFECT) {
        memcpy(&what.shadow, &g.effect_order, sizeof(what.shadow)); /* (no effect casts or takes a shadow) */
    }
    what.translucent = translucent_ || translucent(attr, 0);
    if (sky == 0 && g.mod_kh2_spot && !(flags & KHDAYS_G3D_EFFECT)) {
        what.attr |= 0x800u; /* its translucent pixels write their depth */
        what.translucent = 1;
    }
    KhdaysG3dPreInfo spare;
    const int32_t pre = building->npre, polys = building->npolys;
    finish_mod_polygon(building, v, n, &what, record_pre(v, n, &what, &spare), 1);
    note_finished(pre, polys);
}

void khdays_g3d_mod_polygon(const KhdaysG3dClipVertex *v, int n, uint32_t attr, uint32_t tex, int32_t replacement,
                            int translucent_, int sky)
{
    /* a mod polygon's pltt is free (its picture a replacement, or none): a flash's there */
    const int flags = g.mod_flash != 0 ? KHDAYS_G3D_MOD_FLASH : 0;
    if (g.tinted && !g.hud && !orthographic() && n >= 3 && n <= 4) {
        KhdaysG3dClipVertex t[4];
        /* a KH2 map's vertex colour reaches twice the full one (KHDAYS_G3D_KH2_MAP: KH2's MODULATE) */
        const float most = g.mod_kh2_map ? 126.0f : 63.0f;
        for (int i = 0; i < n; ++i) {
            t[i] = v[i];
            t[i].r = t[i].r * g.tint[0] > most ? most : t[i].r * g.tint[0];
            t[i].g = t[i].g * g.tint[1] > most ? most : t[i].g * g.tint[1];
            t[i].b = t[i].b * g.tint[2] > most ? most : t[i].b * g.tint[2];
        }
        mod_polygon(t, n, attr, tex, g.mod_flash, replacement, translucent_, sky, flags);
        return;
    }
    mod_polygon(v, n, attr, tex, g.mod_flash, replacement, translucent_, sky, flags);
}

static void keep_batch_polygon(List *out, const Polygon *in);

/* --- Batches: a KH2 map's packets kept in the card's memory (g3d.h KhdaysG3dBatch) ------------------------------ */

#if defined(_MSC_VER)
#include <intrin.h>
#define PUBLISH(at, v) _InterlockedExchange((volatile long *)&(at), (long)(v))
#define PUBLISHED(at) _InterlockedCompareExchange((volatile long *)&(at), 0, 0)
#else
#define PUBLISH(at, v) __atomic_store_n(&(at), (long)(v), __ATOMIC_RELEASE)
#define PUBLISHED(at) __atomic_load_n(&(at), __ATOMIC_ACQUIRE)
#endif

#define MESHES 64
static struct {
    KhdaysG3dMeshTriangle *triangles;
    int32_t n;
    float *bounds; /* each KHDAYS_G3D_MESH_BLOCK triangles' lowest x, y, z and highest */
} meshes[MESHES];
static volatile long mesh_count; /* (published after its mesh: read by any thread) */
static int batches_on;

uint32_t khdays_g3d_mesh_add(const KhdaysG3dMeshTriangle *triangles, int32_t n)
{
    const long at = PUBLISHED(mesh_count);
    if (n <= 0 || at >= MESHES)
        return 0;
    KhdaysG3dMeshTriangle *copy = (KhdaysG3dMeshTriangle *)malloc(sizeof(*copy) * (size_t)n);
    if (copy == NULL)
        return 0;
    memcpy(copy, triangles, sizeof(*copy) * (size_t)n);
    const int32_t blocks = (n + KHDAYS_G3D_MESH_BLOCK - 1) / KHDAYS_G3D_MESH_BLOCK;
    float *bounds = (float *)malloc(sizeof(float) * 6 * (size_t)blocks);
    if (bounds == NULL) {
        free(copy);
        return 0;
    }
    for (int32_t k = 0; k < blocks; ++k) {
        float *o = &bounds[k * 6];
        o[0] = o[1] = o[2] = 1e30f;
        o[3] = o[4] = o[5] = -1e30f;
        for (int32_t t = k * KHDAYS_G3D_MESH_BLOCK; t < n && t < (k + 1) * KHDAYS_G3D_MESH_BLOCK; ++t)
            for (int c = 0; c < 3; ++c)
                for (int a = 0; a < 3; ++a) {
                    const float v = (&copy[t].corners[c].x)[a];
                    o[a] = v < o[a] ? v : o[a];
                    o[3 + a] = v > o[3 + a] ? v : o[3 + a];
                }
    }
    meshes[at].bounds = bounds;
    meshes[at].triangles = copy;
    meshes[at].n = n;
    PUBLISH(mesh_count, at + 1);
    return (uint32_t)at + 1u;
}

uint32_t khdays_g3d_mesh_count(void)
{
    return (uint32_t)PUBLISHED(mesh_count);
}

const float *khdays_g3d_mesh_bounds(uint32_t id)
{
    if (id == 0 || id > (uint32_t)PUBLISHED(mesh_count)) /* (KHDAYS_G3D_POSED none) */
        return NULL;
    return meshes[id - 1].bounds;
}

const KhdaysG3dMeshTriangle *khdays_g3d_mesh(uint32_t id, int32_t *n)
{
    if (id == 0 || id > (uint32_t)PUBLISHED(mesh_count))
        return NULL;
    *n = meshes[id - 1].n;
    return meshes[id - 1].triangles;
}

int khdays_g3d_tint(float rgb[3])
{
    memcpy(rgb, g.tint, sizeof(g.tint));
    return g.tinted;
}

int khdays_g3d_batches_on(void)
{
    return batches_on;
}

void khdays_g3d_set_batches(int on)
{
    batches_on = on != 0;
}

/* (kh2_map/sender.h past_sides) */
static unsigned past_sides_of(float x, float y, float w, float kx, float ky)
{
    return (x > kx * w ? 1u : 0u) | (x < -kx * w ? 2u : 0u) | (y > ky * w ? 4u : 0u) | (y < -ky * w ? 8u : 0u);
}

/* Sender::place and send (kh2_map/sender.h), then khdays_g3d_mod_polygon's tint, in the same order of operations */
int khdays_g3d_batch_place(const KhdaysG3dBatchFrame *f, const KhdaysG3dMeshTriangle *t, KhdaysG3dClipVertex v[3])
{
    const float *m = f->m;
    unsigned past = 0xfu;
    if ((t->shots & f->shots) != 0)
        return 0;
    for (int c = 0; c < 3; ++c) {
        const KhdaysG3dMeshCorner *k = &t->corners[c];
        KhdaysG3dClipVertex *o = &v[c];
        o->x = m[0] * k->x + m[4] * k->y + m[8] * k->z + m[12];
        o->y = m[1] * k->x + m[5] * k->y + m[9] * k->z + m[13];
        o->z = m[2] * k->x + m[6] * k->y + m[10] * k->z + m[14];
        o->w = m[3] * k->x + m[7] * k->y + m[11] * k->z + m[15];
        past &= f->cull ? past_sides_of(o->x, o->y, o->w, f->kx, f->ky) : 0u;
        const float r = f->light[0] * k->r, g_ = f->light[1] * k->g, b = f->light[2] * k->b;
        o->r = r < f->limit ? r : f->limit; /* (std::min(limit, r)) */
        o->g = g_ < f->limit ? g_ : f->limit;
        o->b = b < f->limit ? b : f->limit;
        o->a = 1.0f;
        o->s = k->s + f->ds;
        o->t = k->t + f->dt;
        if (f->specular) {
            const float *view = f->view;
            const float x = view[0] * k->nx + view[4] * k->ny + view[8] * k->nz;
            const float y = view[1] * k->nx + view[5] * k->ny + view[9] * k->nz;
            const float z = view[2] * k->nx + view[6] * k->ny + view[10] * k->nz;
            const float length = sqrtf(x * x + y * y + z * z);
            if (length > 0.0f) {
                o->s = (0.5f + 0.5f * x / length) * 16384.0f;
                o->t = (0.5f - 0.5f * y / length) * 16384.0f;
            }
        }
    }
    if (past != 0)
        return 0;
    if (f->tinted) {
        const float most = f->most > 0.0f ? f->most : 126.0f; /* (khdays_g3d_mod_polygon's: a KH2 map's 126) */
        for (int c = 0; c < 3; ++c) {
            v[c].r = v[c].r * f->tint[0] > most ? most : v[c].r * f->tint[0];
            v[c].g = v[c].g * f->tint[1] > most ? most : v[c].g * f->tint[1];
            v[c].b = v[c].b * f->tint[2] > most ? most : v[c].b * f->tint[2];
        }
    }
    return 1;
}

int32_t khdays_g3d_posed_add(KhdaysG3dList *list, const KhdaysG3dMeshTriangle *t, int32_t n)
{
    const int32_t at = list->nposed;
    if (n < 0 || !posed_reserve(list, at + n))
        return -1;
    if (n > 0)
        memcpy(&list->posed[at], t, sizeof(*t) * (size_t)n);
    list->nposed += n;
    return at;
}

int khdays_g3d_batch_corners(const KhdaysG3dBatch *b, const KhdaysG3dBatchFrame *f, const KhdaysG3dMeshTriangle *t,
                             KhdaysG3dClipVertex v[3])
{
    if (!(b->kind & KHDAYS_G3D_BATCH_CLIP)) {
        if (!khdays_g3d_batch_place(f, t, v))
            return 0;
    } else {
        unsigned past = 0xfu;
        for (int c = 0; c < 3; ++c) {
            const KhdaysG3dMeshCorner *k = &t->corners[c];
            KhdaysG3dClipVertex *o = &v[c];
            o->x = k->x;
            o->y = k->y;
            o->z = k->z;
            o->w = k->nx;
            o->r = k->r;
            o->g = k->g;
            o->b = k->b;
            o->s = k->s;
            o->t = k->t;
            past &= f->cull ? past_sides_of(o->x, o->y, o->w, f->kx, f->ky) : 0u;
        }
        if (past != 0)
            return 0;
    }
    for (int c = 0; c < 3; ++c)
        v[c].a = (b->kind & KHDAYS_G3D_BATCH_ALPHA) ? t->corners[c].a : 1.0f;
    return 1;
}

const KhdaysG3dMeshTriangle *khdays_g3d_batch_mesh(const KhdaysG3dList *list, const KhdaysG3dBatch *b, int32_t *n)
{
    if (b->mesh != KHDAYS_G3D_POSED)
        return khdays_g3d_mesh(b->mesh, n);
    *n = list->nposed;
    return list->nposed > 0 ? list->posed : NULL;
}

int khdays_g3d_batch_polygon(const KhdaysG3dList *list, const KhdaysG3dBatch *b, uint32_t i, KhdaysG3dClipVertex v[3],
                             uint32_t *attr, int32_t *flags)
{
    int32_t n;
    const KhdaysG3dMeshTriangle *mesh = khdays_g3d_batch_mesh(list, b, &n);
    if (mesh == NULL || i >= b->count || b->first + i >= (uint32_t)n)
        return 0;
    const KhdaysG3dMeshTriangle *t = &mesh[b->first + i];
    if (!khdays_g3d_batch_corners(b, &b->now, t, v))
        return 0;
    KhdaysG3dClipVertex o[3];
    const uint32_t older = (b->kind & KHDAYS_G3D_BATCH_PAIRED) ? t->unused[0] : b->older_first + i;
    if (b->has_older && older < (uint32_t)n && khdays_g3d_batch_corners(b, &b->older, &mesh[older], o)) {
        /* as g3d_interp.c blend(): place, colour and alpha, in doubles; the texture coordinates the newer's */
        const double at = b->t;
        for (int c = 0; c < 3; ++c) {
            float fa[10], fb[10];
            memcpy(fa, &o[c], sizeof(fa));
            memcpy(fb, &v[c], sizeof(fb));
            for (int w = 0; w < 10; ++w)
                if (w != 7 && w != 8)
                    fb[w] = (float)((double)fa[w] + ((double)fb[w] - (double)fa[w]) * at);
            memcpy(&v[c], fb, sizeof(fb));
        }
    }
    *attr = (b->attr & ~0xc0u) | ((t->bits & KHDAYS_G3D_MESH_TWO_SIDED) ? 0xc0u : 0x80u);
    *flags = b->flags | (b->glow_on ? ((t->bits & KHDAYS_G3D_MESH_BRIGHT) ? KHDAYS_G3D_GLOW : b->glow) &
                                          (KHDAYS_G3D_GLOW | KHDAYS_G3D_GLOW_TEXELS)
                                    : 0);
    return 1;
}

/* A model's batch polygon: mod_polygon's attributes and flags (not a sky, the HUD's, a marker's, orthographic or a
 * spot's: those are sent as polygons) */
static Polygon model_batch(uint32_t attr, uint32_t tex, int32_t replacement)
{
    Polygon what;
    memset(&what, 0, sizeof(what));
    what.attr = attr;
    what.tex = replacement >= 0 ? tex : 0;
    what.pltt = g.mod_flash;
    what.replacement = replacement;
    what.flags = KHDAYS_G3D_MOD | (g.mod_flash != 0 ? KHDAYS_G3D_MOD_FLASH : 0) |
                 (g.clip_owner ? KHDAYS_G3D_CLIP_OWNER : 0) | (g.mod_kh2_fog ? KHDAYS_G3D_KH2_FOG : 0) |
                 (g.mod_kh2_map ? KHDAYS_G3D_KH2_MAP : 0);
    return what;
}

/* The batch of `count` triangles of `mesh` from `first` (`kind` KHDAYS_G3D_BATCH_*) drawn as `what` (its attr faded),
 * its polygon kept in the list; `key` its identity between lists, or NULL for the model draw's next triangles */
static int add_batch(uint32_t mesh, uint32_t first, uint32_t count, const Polygon *what, int32_t glow, int glow_on,
                     const KhdaysG3dBatchFrame *frame, uint32_t kind, const KhdaysG3dPreInfo *key)
{
    if (!batch_reserve(building, building->nbatches + 1) || !pre_reserve(building, building->npre + 1, 0) ||
        !khdays_g3d_list_reserve(building, building->npolys + 1, building->nverts)) {
        return 0;
    }
    KhdaysG3dBatch *b = &building->batches[building->nbatches];
    memset(b, 0, sizeof(*b));
    b->mesh = mesh;
    b->first = first;
    b->count = count;
    b->attr = what->attr;
    b->tex = what->tex;
    b->pltt = what->pltt;
    b->replacement = what->replacement;
    b->flags = what->flags;
    b->glow = glow;
    b->glow_on = glow_on != 0;
    b->now = *frame;
    /* (khdays_g3d_mod_polygon's tint: a KH2 effect's none) */
    b->now.tinted = g.tinted != 0 && !(what->flags & KHDAYS_G3D_EFFECT);
    b->now.most = g.mod_kh2_map ? 126.0f : 63.0f;
    memcpy(b->now.tint, g.tint, sizeof(b->now.tint));
    if (key != NULL) {
        b->info = *key;
    } else {
        b->info.draw = g.draw;
        b->info.occurrence = g.occurrence;
        b->info.ordinal = g.draw_ordinal;
        g.draw_ordinal += count; /* each triangle's place in the draw, sent or not */
    }
    memcpy(b->info.viewport, g.viewport, 4);
    b->info.widen = g.widen;
    b->older_first = first;
    b->kind = kind;
    b->shadow = what->shadow;

    Polygon *p = &building->pre[building->npre];
    *p = *what;
    p->first = building->nbatches;
    p->count = 0;
    p->translucent = (kind & KHDAYS_G3D_BATCH_TRANSLUCENT) != 0;
    building->pre_info[building->npre] = b->info;
    const int32_t pre = building->npre, polys = building->npolys;
    ++building->npre;
    ++building->nbatches;
    khdays_shadow_record_batch(building); /* (a KH2 effect's only as a map's alpha pass: shadow_record_body) */
    keep_batch_polygon(building, p);
    note_finished(pre, polys);
    return 1;
}

int khdays_g3d_mod_batch(uint32_t mesh, uint32_t first, uint32_t count, uint32_t attr, uint32_t tex,
                         int32_t replacement, int32_t glow, int glow_on, const KhdaysG3dBatchFrame *frame)
{
    int32_t n;
    if (!batches_on || count == 0 || g.draw == 0 || g.hud || g.marker || orthographic() || g.mod_kh2_spot ||
        khdays_g3d_mesh(mesh, &n) == NULL || first + count > (uint32_t)n || first + count < first)
        return 0;
    if (!faded(&attr))
        return 1; /* nothing left of it: mod_polygon makes nothing, khdays_g3d_mod_skip counts nothing */
    if (translucent(attr, 0))
        return 0; /* (sorted with the translucent ones: sent as polygons) */
    const Polygon what = model_batch(attr, tex, replacement);
    return add_batch(mesh, first, count, &what, glow, glow_on, frame, 0, NULL);
}

int khdays_g3d_posed_batch(const KhdaysG3dMeshTriangle *triangles, uint32_t count, uint32_t attr, uint32_t tex,
                           int32_t replacement, const KhdaysG3dBatchFrame *frame)
{
    const uint32_t sides = attr & 0xc0u;
    if (!batches_on || count == 0 || count > 0x1000000u || g.draw == 0 || g.hud || g.marker || orthographic() ||
        g.mod_kh2_spot || (sides != 0x80u && sides != 0xc0u))
        return 0; /* (a batch's triangle shows its front, or both sides) */
    if (!faded(&attr))
        return 1;
    if (translucent(attr, 0))
        return 0;
    const int32_t at = building->nposed;
    if (!posed_reserve(building, at + (int32_t)count))
        return 0;
    KhdaysG3dMeshTriangle *t = &building->posed[at];
    memcpy(t, triangles, sizeof(*t) * count);
    for (uint32_t i = 0; i < count; ++i) {
        t[i].bits = sides == 0xc0u ? KHDAYS_G3D_MESH_TWO_SIDED : 0u;
        t[i].shots = 0;
    }
    building->nposed += (int32_t)count;
    const Polygon what = model_batch(attr, tex, replacement);
    if (!add_batch(KHDAYS_G3D_POSED, (uint32_t)at, count, &what, g.mod_glow, g.mod_glow != 0, frame, 0, NULL)) {
        building->nposed = at;
        return 0;
    }
    return 1;
}

int khdays_g3d_effect_batch(const KhdaysG3dMeshTriangle *triangles, uint32_t count, int32_t replacement,
                            uint32_t gs_alpha, uint32_t effect_flags)
{
    /* (khdays_g3d_effect_polygon's: not a sky's, the screen's, the HUD's, a marker's, orthographic or a spot's) */
    if (!batches_on || count == 0 || count > 0x1000000u || g.hud || g.marker || orthographic() || g.mod_kh2_spot ||
        (effect_flags & (KHDAYS_G3D_EFFECT_SKY | KHDAYS_G3D_EFFECT_SCREEN)))
        return 0;
    const int32_t at = building->nposed;
    if (!posed_reserve(building, at + (int32_t)count))
        return 0;
    KhdaysG3dMeshTriangle *t = &building->posed[at];
    memcpy(t, triangles, sizeof(*t) * count);
    for (uint32_t i = 0; i < count; ++i) {
        t[i].bits = KHDAYS_G3D_MESH_TWO_SIDED;
        t[i].unused[0] = KHDAYS_G3D_NO_OLDER; /* (its `shots` its identity: the frame hides none) */
    }
    building->nposed += (int32_t)count;
    Polygon what;
    memset(&what, 0, sizeof(what));
    what.attr = 0xc0u | (31u << 16);
    what.tex = replacement >= 0 ? (7u << 26) | (7u << 23) | (7u << 20) | (1u << 17) | (1u << 16) : 0u;
    what.pltt = gs_alpha & 0xffu;
    what.replacement = replacement;
    what.flags = KHDAYS_G3D_MOD | KHDAYS_G3D_EFFECT |
                 (int)(effect_flags & (KHDAYS_G3D_EFFECT_DEPTH_WRITE | KHDAYS_G3D_EFFECT_DEPTH_ONLY |
                                       KHDAYS_G3D_EFFECT_NO_DEPTH_TEST | KHDAYS_G3D_EFFECT_WORLD)) |
                 (g.clip_owner ? KHDAYS_G3D_CLIP_OWNER : 0) | (g.mod_kh2_fog ? KHDAYS_G3D_KH2_FOG : 0) |
                 (g.mod_kh2_map ? KHDAYS_G3D_KH2_MAP : 0);
    memcpy(&what.shadow, &g.effect_order, sizeof(what.shadow));
    what.translucent = 1;
    /* its identity: how it is drawn, and how many effect batches drawn so came before it in the list (its
     * triangles are found again by their own) */
    KhdaysG3dPreInfo own;
    memset(&own, 0, sizeof(own));
    own.occurrence = ((uint32_t)replacement * 2654435761u) ^ ((gs_alpha & 0xffu) << 24) ^ (uint32_t)what.flags;
    uint32_t before = 0;
    for (int32_t i = 0; i < building->nbatches; ++i)
        before += building->batches[i].kind == KHDAYS_G3D_BATCH_EFFECT &&
                  building->batches[i].info.occurrence == own.occurrence;
    own.ordinal = KHDAYS_G3D_KEYED_EFFECT | (before & ~KHDAYS_G3D_KEYED_EFFECT);
    KhdaysG3dBatchFrame frame;
    memset(&frame, 0, sizeof(frame));
    const int done =
        add_batch(KHDAYS_G3D_POSED, (uint32_t)at, count, &what, 0, 0, &frame, KHDAYS_G3D_BATCH_EFFECT, &own);
    g.effect_key = 0;
    g.effect_order = 0.0f;
    if (!done)
        building->nposed = at;
    return done;
}

/* A batch's polygon `in` into `out` as it is (the card or khdays_g3d_expanded finishes its triangles) */
static void keep_batch_polygon(List *out, const Polygon *in)
{
    if (!khdays_g3d_list_reserve(out, out->npolys + 1, out->nverts))
        return;
    Polygon *p = &out->polys[out->npolys++];
    *p = *in;
    p->first = in->first;
    p->count = 0;
    p->ymin = p->ymax = 0.0f;
}

int khdays_g3d_batch_finished(const KhdaysG3dList *in, const KhdaysG3dPolygon *q, uint32_t k, KhdaysG3dPolygon *out,
                              KhdaysG3dVertex verts[8])
{
    static KhdaysG3dList one;
    if (!is_batch(q) || q->first < 0 || q->first >= in->nbatches || !khdays_g3d_list_reserve(&one, 1, 8))
        return 0;
    const KhdaysG3dBatch *b = &in->batches[q->first];
    KhdaysG3dClipVertex v[3];
    Polygon what = *q;
    one.npolys = one.nverts = 0;
    if (!khdays_g3d_batch_polygon(in, b, k, v, &what.attr, &what.flags))
        return 0;
    what.count = 3;
    finish_mod_polygon(&one, v, 3, &what, &b->info, 0);
    if (one.npolys == 0)
        return 0;
    *out = one.polys[0];
    memcpy(verts, one.verts, sizeof(Vertex) * (size_t)one.polys[0].count);
    return 1;
}

int khdays_g3d_expand_from(const KhdaysG3dList *in, int32_t from, KhdaysG3dList *scratch)
{
    if (!khdays_g3d_list_reserve(scratch, in->npolys, in->nverts))
        return 0;
    scratch->npolys = scratch->nverts = 0;
    scratch->npre = scratch->npre_verts = scratch->nbatches = 0;
    scratch->swap_params = in->swap_params;
    scratch->widen = in->widen;
    scratch->beyond_ds = in->beyond_ds;
    scratch->flushes = in->flushes;
    memcpy(scratch->camera, in->camera, sizeof(scratch->camera));
    memcpy(scratch->projection, in->projection, sizeof(scratch->projection));
    for (int32_t i = 0; i < in->npolys; ++i) {
        const Polygon *q = &in->polys[i];
        if (is_batch(q) && i < from) {
            if (!khdays_g3d_list_reserve(scratch, scratch->npolys + 1, scratch->nverts))
                return 0;
            scratch->polys[scratch->npolys++] = *q;
            continue;
        }
        if (is_batch(q)) {
            if (q->first < 0 || q->first >= in->nbatches)
                continue;
            const KhdaysG3dBatch *b = &in->batches[q->first];
            for (uint32_t k = 0; k < b->count; ++k) {
                KhdaysG3dClipVertex v[3];
                Polygon what = *q;
                if (!khdays_g3d_batch_polygon(in, b, k, v, &what.attr, &what.flags))
                    continue;
                what.count = 3;
                finish_mod_polygon(scratch, v, 3, &what, &b->info, 0);
            }
            continue;
        }
        if (!khdays_g3d_list_reserve(scratch, scratch->npolys + 1, scratch->nverts + q->count))
            return 0;
        Polygon *p = &scratch->polys[scratch->npolys++];
        *p = *q;
        p->first = scratch->nverts;
        memcpy(&scratch->verts[scratch->nverts], &in->verts[q->first], sizeof(Vertex) * (size_t)q->count);
        scratch->nverts += q->count;
    }
    return 1;
}

const KhdaysG3dList *khdays_g3d_expanded(const KhdaysG3dList *in, KhdaysG3dList *scratch)
{
    if (in->nbatches == 0)
        return in;
    return khdays_g3d_expand_from(in, 0, scratch) ? scratch : NULL;
}

void khdays_g3d_mod_glow(int32_t flags)
{
    g.mod_glow = flags & (KHDAYS_G3D_GLOW | KHDAYS_G3D_GLOW_TEXELS);
}

void khdays_g3d_mod_kh2_fog(int on)
{
    g.mod_kh2_fog = on != 0;
}

void khdays_g3d_unfogged(int on)
{
    g.unfogged = on != 0;
}

void khdays_g3d_mod_kh2_map(int on)
{
    g.mod_kh2_map = on != 0;
}

void khdays_g3d_mod_kh2_spot(int on, float order)
{
    g.mod_kh2_spot = on != 0;
    g.spot_order = order;
}

void khdays_g3d_mod_flash(uint32_t flash)
{
    g.mod_flash = (flash & 0xffu) == 0xffu ? 0u : flash; /* all of the pixel shown: no flash */
}

int khdays_g3d_mod_cull_sides(float *kx, float *ky)
{
    if (g.draw == 0) {
        return 0; /* outside a model draw a polygon's place is its material's count (stream_ordinal) */
    }
    /* the sides finish_mod_polygon clips at (x by the widened view), each this many times as far */
    *kx = KHDAYS_G3D_CULL_MARGIN * (float)g.widen / WIDEN_ONE;
    *ky = KHDAYS_G3D_CULL_MARGIN;
    return 1;
}

void khdays_g3d_mod_skip(uint32_t attr, uint32_t polygons)
{
    if (g.draw != 0 && faded(&attr)) {
        g.draw_ordinal += polygons; /* as mod_polygon would have recorded them */
    }
}

void khdays_g3d_effect_polygon(const KhdaysG3dClipVertex *v, int n, int32_t replacement, uint32_t gs_alpha,
                               uint32_t effect_flags)
{
    /* both sides, alpha 31 (the blend is the GS's, the vertices' alpha its source alpha), polygon ID 0; a 1024 x
     * 1024 texture repeated as a mod model's when it has a picture */
    const uint32_t tex = replacement >= 0 ? (7u << 26) | (7u << 23) | (7u << 20) | (1u << 17) | (1u << 16) : 0u;
    const int flags =
        KHDAYS_G3D_EFFECT |
        (int)(effect_flags & (KHDAYS_G3D_EFFECT_DEPTH_WRITE | KHDAYS_G3D_EFFECT_DEPTH_ONLY |
                              KHDAYS_G3D_EFFECT_NO_DEPTH_TEST | KHDAYS_G3D_EFFECT_SCREEN | KHDAYS_G3D_EFFECT_WORLD));
    mod_polygon(v, n, 0xc0u | (31u << 16), tex, gs_alpha & 0xffu, replacement, 1,
                (effect_flags & KHDAYS_G3D_EFFECT_SKY) ? KHDAYS_G3D_SKY_DISTANCE : 0, flags);
    g.effect_key = 0; /* (one triangle's) */
    g.effect_order = 0.0f;
}

void khdays_g3d_set_effect_order(float key)
{
    g.effect_order = key;
}

/* (through the viewport as khdays_g3d_finish puts a vertex) */
int khdays_g3d_flare_test(uint32_t key, const float centre[4], float half_x, float half_y)
{
    List *l = building;
    const float w = centre[3];
    if (l == NULL || !(w > 0.0f) || l->nflares >= KHDAYS_G3D_FLARES)
        return 0;
    {
        KhdaysG3dFlare *f = &l->flares[l->nflares++];
        const float x1 = g.viewport[0], y1 = g.viewport[1];
        const float vw = (float)(g.viewport[2] - g.viewport[0] + 1), vh = (float)(g.viewport[3] - g.viewport[1] + 1);
        const float x = (centre[0] + w) * vw / (2 * w) + x1, y = 192.0f - ((centre[1] + w) * vh / (2 * w) + y1);
        const float hx = fabsf(half_x) * vw / (2 * w), hy = fabsf(half_y) * vh / (2 * w);
        f->key = key;
        f->x0 = x - hx;
        f->x1 = x + hx;
        f->y0 = y - hy;
        f->y1 = y + hy;
        f->z = centre[2] / w;
        f->w = w * 4096.0f;
    }
    return 1;
}

void khdays_g3d_set_effect_key(uint64_t key, uint32_t index)
{
    g.effect_key = key;
    g.effect_index = index;
}

void khdays_g3d_clip_polygon(const KhdaysG3dClipVertex *v)
{
    /* both sides, opaque (alpha 31), polygon ID 0: never drawn */
    mod_polygon(v, 3, 0xc0u | (31u << 16), 0, 0, -1, 0, 0, KHDAYS_G3D_CLIP);
}

void khdays_g3d_set_clip_owner(int on)
{
    g.clip_owner = on != 0;
}

void khdays_g3d_sequence_polygon(const KhdaysG3dClipVertex *v, int n, uint32_t attr, int32_t atlas, uint32_t program)
{
    mod_polygon(v, n, attr, 7u << 26, program, atlas, 1, 0, KHDAYS_G3D_SEQUENCE);
}

/* --- Tests ------------------------------------------------------------------ */

static void box_test(const uint32_t *p)
{
    const int32_t x = sext(p[0], 16), y = sext(p[0] >> 16, 16), z = sext(p[1], 16);
    const int32_t w = sext(p[1] >> 16, 16), h = sext(p[2], 16), d = sext(p[2] >> 16, 16);
    const Mtx *m = clip_matrix();
    Clip corner[8];
    static const int faces[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
    for (int i = 0; i < 8; ++i) {
        const int64_t cx = x + ((i & 1) ? w : 0), cy = y + ((i & 2) ? h : 0), cz = z + ((i & 4) ? d : 0);
        memset(&corner[i], 0, sizeof(Clip));
        corner[i].x = (int32_t)((cx * m->m[0] + cy * m->m[4] + cz * m->m[8] + ((int64_t)m->m[12] << 12)) >> 12);
        corner[i].y = (int32_t)((cx * m->m[1] + cy * m->m[5] + cz * m->m[9] + ((int64_t)m->m[13] << 12)) >> 12);
        corner[i].z = (int32_t)((cx * m->m[2] + cy * m->m[6] + cz * m->m[10] + ((int64_t)m->m[14] << 12)) >> 12);
        corner[i].w = (int32_t)((cx * m->m[3] + cy * m->m[7] + cz * m->m[11] + ((int64_t)m->m[15] << 12)) >> 12);
    }
    g.box_result = 0;
    for (int f = 0; f < 6 && !g.box_result; ++f) {
        Clip a[10], b[10];
        int count = 4;
        for (int i = 0; i < 4; ++i) {
            a[i] = corner[faces[f][i]];
        }
        for (int axis = 0; axis < 3 && count > 0; ++axis) {
            /* the DS's volume, widened or not: the game reads the result */
            count = clip_plane(a, count, b, axis, 1, WIDEN_ONE);
            count = clip_plane(b, count, a, axis, -1, WIDEN_ONE);
        }
        g.box_result = count > 0;
    }
}

/* --- The lists ------------------------------------------------------------------ */

static int compare_translucent(const void *a, const void *b)
{
    const Polygon *pa = (const Polygon *)a, *pb = (const Polygon *)b;
    if (pa->ymin != pb->ymin)
        return pa->ymin < pb->ymin ? -1 : 1;
    if (pa->ymax != pb->ymax)
        return pa->ymax < pb->ymax ? -1 : 1;
    return pa->first < pb->first ? -1 : pa->first > pb->first; /* as submitted */
}

static float effect_order(const Polygon *p)
{
    float key;
    memcpy(&key, &p->shadow, sizeof(key));
    return key;
}

#if defined(_MSC_VER)
#define THREAD_OWN __declspec(thread)
#else
#define THREAD_OWN _Thread_local
#endif

/* KH2's effects (`n` of `a`) by their order key, largest first; those alike as sent (a merge sort: a batch's
 * polygon has no vertices whose place says when it was sent). Unsorted without the memory. */
static void sort_effects(Polygon *a, int n)
{
    static THREAD_OWN Polygon *spare; /* (per thread, as finish_body's sort) */
    static THREAD_OWN int spare_room;
    if (n < 2)
        return;
    if (n > spare_room) {
        Polygon *grown = (Polygon *)realloc(spare, sizeof(Polygon) * (size_t)n);
        if (grown == NULL)
            return;
        spare = grown;
        spare_room = n;
    }
    for (int width = 1; width < n; width *= 2) {
        for (int lo = 0; lo < n; lo += 2 * width) {
            const int mid = lo + width < n ? lo + width : n, hi = lo + 2 * width < n ? lo + 2 * width : n;
            int i = lo, j = mid, k = lo;
            while (i < mid && j < hi)
                spare[k++] = effect_order(&a[j]) > effect_order(&a[i]) ? a[j++] : a[i++];
            while (i < mid)
                spare[k++] = a[i++];
            while (j < hi)
                spare[k++] = a[j++];
        }
        memcpy(a, spare, sizeof(Polygon) * (size_t)n);
    }
}

/* A KH2 map's piece seen through about the player (KHDAYS_G3D_KH2_SPOT, whose bit a sky's layer shares) */
static int spot_pass(const Polygon *p)
{
    return (p->flags & (KHDAYS_G3D_KH2_SPOT | KHDAYS_G3D_SKY)) == KHDAYS_G3D_KH2_SPOT;
}

/* A KH2 sky's alpha pass triangle (KHDAYS_G3D_EFFECT with KHDAYS_G3D_SKY_DISTANCE: kh2_map/draw.cpp's skies) */
static int sky_effect(const Polygon *p)
{
    return (p->flags & KHDAYS_G3D_EFFECT) && KHDAYS_G3D_SKY_AT_DISTANCE(p->flags);
}

/* An effect drawn before the game's see-through polygons (KHDAYS_G3D_EFFECT_BEHIND) */
static int behind_effect(const Polygon *p)
{
    return (p->flags & (KHDAYS_G3D_EFFECT | KHDAYS_G3D_EFFECT_WORLD | KHDAYS_G3D_MARKER)) == KHDAYS_G3D_EFFECT &&
           !sky_effect(p) && !spot_pass(p) && effect_order(p) >= KHDAYS_G3D_EFFECT_BEHIND;
}

/* Clip volumes, opaque, then translucent (Y-sorted unless manual), then selection markers in submission order.
 * Markers remain inside BG0's 3D layer. Vertices stay where they are. */
static void into_drawing_order_with(List *l, Polygon **order_, int32_t *order_capacity, int report)
{
    Polygon *order;
    int n = 0, first_translucent;
    if (l->npolys == 0) {
        return;
    }
    if (l->npolys > *order_capacity) {
        Polygon *grown = (Polygon *)realloc(*order_, sizeof(Polygon) * (size_t)l->npolys);
        if (grown == NULL) {
            if (report) {
                missing(MISSING_MEMORY, "no memory for a list's polygons (the ones that do not fit are left out)");
            }
            return; /* left in the order they came */
        }
        *order_ = grown;
        *order_capacity = l->npolys;
    }
    order = *order_;
    for (int i = 0; i < l->npolys && n < l->npolys; ++i) {
        if (l->polys[i].flags & KHDAYS_G3D_CLIP)
            order[n++] = l->polys[i];
    }
    /* a KH2 sky's alpha pass in its place, after its opaque pass and before the map: KH2 draws a sky's two passes
     * before the scene, the alpha one writing no depth (kn::VU1Draw::flush, flush_Alpha's ZMSK), so the map and its
     * pieces cover its clouds wherever they lie before the sky's opaque depth */
    for (int i = 0; i < l->npolys && n < l->npolys; ++i) {
        if ((!l->polys[i].translucent &&
             !(l->polys[i].flags & (KHDAYS_G3D_MARKER | KHDAYS_G3D_SHADOW_RECEIVER | KHDAYS_G3D_CLIP))) ||
            sky_effect(&l->polys[i]))
            order[n++] = l->polys[i];
    }
    for (int i = 0; i < l->npolys && n < l->npolys; ++i) { /* the world's own KH2 effects (a map's alpha pass) */
        if ((l->polys[i].flags & (KHDAYS_G3D_EFFECT | KHDAYS_G3D_EFFECT_WORLD | KHDAYS_G3D_MARKER)) ==
                (KHDAYS_G3D_EFFECT | KHDAYS_G3D_EFFECT_WORLD) &&
            !sky_effect(&l->polys[i]) && !spot_pass(&l->polys[i]))
            order[n++] = l->polys[i];
    }
    /* the shadows after the map's alpha pass, as KH2's (kn::VU1Draw::flush 0x11a518: BG_ALPHA, then flush_Shadow) */
    for (int i = 0; i < l->npolys && n < l->npolys; ++i) {
        if (l->polys[i].flags & KHDAYS_G3D_SHADOW_RECEIVER)
            order[n++] = l->polys[i];
    }
    for (int i = 0; i < l->npolys && n < l->npolys; ++i) { /* the effects behind all that follows, as sent */
        if (behind_effect(&l->polys[i]))
            order[n++] = l->polys[i];
    }
    first_translucent = n;
    for (int i = 0; i < l->npolys && n < l->npolys; ++i) {
        if (l->polys[i].translucent &&
            !(l->polys[i].flags & (KHDAYS_G3D_MARKER | KHDAYS_G3D_SHADOW_RECEIVER | KHDAYS_G3D_EFFECT)) &&
            !spot_pass(&l->polys[i]))
            order[n++] = l->polys[i];
    }
    if (!(l->swap_params & 1)) { /* auto-sort by Y */
        qsort(order + first_translucent, (size_t)(n - first_translucent), sizeof(order[0]), compare_translucent);
    }
    const int first_effect = n;
    /* the spot among them by its key (ryj::EFFECT::Create 0x2b2e18 makes the SpotBlend an effect of type 4, sorted
     * by SortEffect 0x2b1018 with the rest): its pieces' own pass, then their alpha one */
    for (int i = 0; i < l->npolys && n < l->npolys; ++i)
        if (spot_pass(&l->polys[i]) && !(l->polys[i].flags & KHDAYS_G3D_EFFECT))
            order[n++] = l->polys[i];
    for (int i = 0; i < l->npolys && n < l->npolys; ++i)
        if (spot_pass(&l->polys[i]) &&
            (l->polys[i].flags & (KHDAYS_G3D_EFFECT | KHDAYS_G3D_MARKER)) == KHDAYS_G3D_EFFECT)
            order[n++] = l->polys[i];
    for (int i = 0; i < l->npolys && n < l->npolys; ++i) { /* KH2's effects: after the world, in KH2's order */
        if ((l->polys[i].flags & (KHDAYS_G3D_EFFECT | KHDAYS_G3D_EFFECT_WORLD | KHDAYS_G3D_MARKER)) ==
                KHDAYS_G3D_EFFECT &&
            !spot_pass(&l->polys[i]) && !behind_effect(&l->polys[i]))
            order[n++] = l->polys[i];
    }
    sort_effects(order + first_effect, n - first_effect);
    for (int i = 0; i < l->npolys && n < l->npolys; ++i) {
        if (l->polys[i].flags & KHDAYS_G3D_MARKER)
            order[n++] = l->polys[i];
    }
    memcpy(l->polys, order, sizeof(Polygon) * (size_t)n);
}

static void into_drawing_order(List *l)
{
    static Polygon *order;
    static int32_t order_capacity;
    into_drawing_order_with(l, &order, &order_capacity, 1);
}

static int finish_body(const KhdaysG3dList *from, const KhdaysG3dPreVertex *vertices, KhdaysG3dList *out)
{
    const KhdaysG3dPreVertex *source = vertices != NULL ? vertices : from->pre_verts;
    int32_t ds[2] = {0, 0};
    /* the sort's room kept per thread (the game's thread and the picture's both finish lists), not
     * allocated and freed on every call */
    static THREAD_OWN Polygon *order;
    static THREAD_OWN int32_t order_capacity;
    out->npolys = out->nverts = out->beyond_ds = 0;
    out->npre = out->npre_verts = 0;
    out->swap_params = from->swap_params;
    out->widen = from->widen;
    out->nflares = from->nflares; /* (the renderer keeps the depth for their test: gpu_native3d.c) */
    memcpy(out->flares, from->flares, sizeof(out->flares));
    if (!copy_batches(out, from))
        return 0;
    for (int32_t i = 0; i < from->npre; ++i) {
        const Polygon *in = &from->pre[i];
        if (is_batch(in)) {
            keep_batch_polygon(out, in);
        } else if (in->flags & KHDAYS_G3D_MOD) {
            KhdaysG3dClipVertex v[4];
            memcpy(v, &source[in->first], sizeof(KhdaysG3dPreVertex) * (size_t)in->count);
            finish_mod_polygon(out, v, in->count, in, &from->pre_info[i], 0);
        } else {
            Clip v[4];
            memcpy(v, &source[in->first], sizeof(KhdaysG3dPreVertex) * (size_t)in->count);
            finish_polygon(out, ds, v, in->count, in, &from->pre_info[i], 0);
        }
    }
    into_drawing_order_with(out, &order, &order_capacity, 0);
    return out->npolys == 0 || out->polys != NULL;
}

/* KHDAYS_PROFILE: timed (runtime/core/phases.h) */
int khdays_g3d_finish(const KhdaysG3dList *from, const KhdaysG3dPreVertex *vertices, KhdaysG3dList *out)
{
    const unsigned long long t = khdays_phase_start();
    const int r = finish_body(from, vertices, out);
    khdays_phase_end(KHDAYS_PHASE_G3D_FINISH, t);
    return r;
}

/* --- The model draws' keys ------------------------------------------------------- */

void khdays_g3d_draw_begin(const void *resource)
{
    const uintptr_t r = (uintptr_t)resource;
    uint32_t occurrence = 0;
    for (int32_t i = 0; i < g.ndrawn; ++i) {
        occurrence += g.drawn[i] == r;
    }
    if (g.ndrawn == g.drawn_capacity) {
        const int32_t n = g.drawn_capacity ? g.drawn_capacity * 2 : 64;
        uintptr_t *grown = (uintptr_t *)realloc(g.drawn, sizeof(uintptr_t) * (size_t)n);
        if (grown != NULL) {
            g.drawn = grown;
            g.drawn_capacity = n;
        }
    }
    if (g.ndrawn < g.drawn_capacity) {
        g.drawn[g.ndrawn++] = r;
    }
    g.draw = r;
    g.occurrence = occurrence;
    g.draw_ordinal = 0;
}

void khdays_g3d_draw_end(void)
{
    g.draw = 0;
}

static int32_t flushed_camera[12];
static int camera_flushed;

int khdays_g3d_camera(float camera[16])
{
    if (!camera_flushed)
        return 0;
    memset(camera, 0, 16 * sizeof(float));
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 3; ++r)
            camera[c * 4 + r] = (float)flushed_camera[c * 3 + r] / 4096.0f;
    camera[15] = 1.0f;
    return 1;
}

int khdays_g3d_list_camera(float camera[16])
{
    if (building->flushes == 0)
        return 0;
    memset(camera, 0, 16 * sizeof(float));
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 3; ++r)
            camera[c * 4 + r] = (float)building->camera[c * 3 + r] / 4096.0f;
    camera[15] = 1.0f;
    return 1;
}

static int32_t flushed_base[15];
static int base_flushed;
static int camera_in_projection; /* khdays_g3d_camera_in_projection */

void khdays_g3d_flush_base(const int32_t base[15], int in_projection)
{
    memcpy(flushed_base, base, sizeof(flushed_base));
    base_flushed = in_projection ? 2 : 1;
    camera_in_projection = 0;
}

void khdays_g3d_camera_in_projection_set(void)
{
    camera_in_projection = 1;
}

int khdays_g3d_camera_in_projection(void)
{
    return camera_in_projection;
}

int khdays_g3d_base(float base[16])
{
    if (!base_flushed)
        return 0;
    khdays_g3d_base_matrix(flushed_base, base);
    return base_flushed;
}

void khdays_g3d_texture_bank(int32_t bank)
{
    g.bank = bank;
}

void khdays_g3d_frame_camera(const int32_t projection[16], const int32_t camera[12])
{
    memcpy(flushed_camera, camera, sizeof(flushed_camera));
    camera_flushed = 1;
    khdays_shadow_camera(projection, camera);
    if (building->flushes++ == 0) {
        memcpy(building->camera, camera, sizeof(building->camera));
        memcpy(building->projection, projection, sizeof(building->projection));
    }
}

static List *free_list(void)
{
    for (int i = 0; i < 4; ++i) {
        List *l = &lists[i];
        if (l != building && l != shown && (nclosed < 1 || l != closed[0]) && (nclosed < 2 || l != closed[1])) {
            return l;
        }
    }
    return NULL; /* cannot happen: four lists, at most three in use besides */
}

/* SwapBuffers: the list being built is closed, with the parameters of the
 * SwapBuffers before (they apply to the list after them), and the next one
 * starts. The DS holds whatever follows a SwapBuffers until the VBlank; here
 * it goes into the next list at once, which comes to the same picture. */
static uint32_t swaps;

static KhdaysG3dSwapHook *swap_hooks;
static int swap_hook_count;

void khdays_g3d_add_swap_hook(KhdaysG3dSwapHook hook)
{
    for (int i = 0; i < swap_hook_count; ++i) {
        if (swap_hooks[i] == hook) {
            return;
        }
    }
    KhdaysG3dSwapHook *grown = realloc(swap_hooks, sizeof(*grown) * (size_t)(swap_hook_count + 1));
    if (grown == NULL) {
        return;
    }
    swap_hooks = grown;
    swap_hooks[swap_hook_count++] = hook;
}

/* The shadows' polygons (character_shadow.c: `l`'s past its first `original`) finished onto `l` as it was finished
 * while recorded, the polygons they replace marked there: the list finishing it whole gives (finish_body; its
 * order then is into_drawing_order's), the rest not clipped again. 0 when the record of what each polygon was
 * finished into does not line up with the list: it must then be finished whole. */
static int shadows_finished_in_place(List *l, int32_t original)
{
    int32_t finished = 0;
    if (finished_lost || original > finished_capacity) {
        return 0;
    }
    for (int32_t i = 0; i < original; ++i) {
        finished += finished_at[i] >= 0;
    }
    if (finished != l->npolys) {
        return 0;
    }
    for (int32_t i = 0; i < original; ++i) {
        if ((l->pre[i].flags & KHDAYS_G3D_SHADOW_REPLACED) && finished_at[i] >= 0) {
            l->polys[finished_at[i]].flags |= KHDAYS_G3D_SHADOW_REPLACED;
        }
    }
    for (int32_t i = original; i < l->npre; ++i) {
        const Polygon *in = &l->pre[i];
        if (in->count > 4 || in->count < 3) {
            return 0; /* (not the shadows': finish_body's room) */
        }
        if (in->flags & KHDAYS_G3D_MOD) {
            KhdaysG3dClipVertex v[4];
            memcpy(v, &l->pre_verts[in->first], sizeof(KhdaysG3dPreVertex) * (size_t)in->count);
            finish_mod_polygon(l, v, in->count, in, &l->pre_info[i], 0);
        } else {
            Clip v[4];
            int32_t ds[2] = {ds_polys, ds_verts};
            memcpy(v, &l->pre_verts[in->first], sizeof(KhdaysG3dPreVertex) * (size_t)in->count);
            finish_polygon(l, ds, v, in->count, in, &l->pre_info[i], 0);
            ds_polys = ds[0];
            ds_verts = ds[1];
        }
    }
    return 1;
}

/* KHDAYS_CHECK_SHADOW_FINISH: `l` (its shadows finished in place, in drawing order) against the list finishing it
 * whole gives, said in the log when they differ */
static void check_shadow_finish(const List *l)
{
    static int on = -1;
    static List whole;
    if (on < 0) {
        on = getenv("KHDAYS_CHECK_SHADOW_FINISH") != NULL;
    }
    if (!on || !khdays_g3d_list_reserve(&whole, l->npre, l->npre * 10)) {
        return;
    }
    khdays_g3d_finish(l, NULL, &whole);
    if (whole.npolys != l->npolys || whole.nverts != l->nverts || whole.beyond_ds != l->beyond_ds ||
        memcmp(whole.polys, l->polys, sizeof(Polygon) * (size_t)l->npolys) != 0 ||
        memcmp(whole.verts, l->verts, sizeof(Vertex) * (size_t)l->nverts) != 0) {
        int32_t at = 0;
        while (at < l->npolys && at < whole.npolys && memcmp(&whole.polys[at], &l->polys[at], sizeof(Polygon)) == 0)
            ++at;
        fprintf(stderr,
                "3D: list %u: its shadows finished in place differ from the list finished whole (%d/%d polygons, "
                "%d/%d vertices, the first differing polygon %d)\n",
                (unsigned)swaps, l->npolys, whole.npolys, l->nverts, whole.nverts, at);
    } else {
        static unsigned said;
        if (said++ % 300u == 0u) {
            fprintf(stderr, "3D: list %u: its shadows finished in place, the same as finished whole\n",
                    (unsigned)swaps);
        }
    }
}

static void swap_buffers(uint32_t params)
{
    for (int i = 0; i < swap_hook_count; ++i) {
        swap_hooks[i](); /* their polygons into the list closing */
    }
    List *l = building;
    ++swaps;
    l->swap_params = g.swap_params;
    l->widen = (float)g.widen / WIDEN_ONE;
    const int original_pre = l->npre, original_vertices = l->npre_verts;
    /* the shadows' polygons finished onto the list as it is, else it is finished whole again */
    const int shadows_changed = khdays_shadow_finish(l);
    const int in_place = shadows_changed && shadows_finished_in_place(l, original_pre);
    if (shadows_changed && !in_place) {
        /* rebuilt into a spare list whose buffers then trade places with the closing list's: kept from
         * frame to frame, not allocated and freed each time */
        static List rebuilt;
        if (l->npre <= INT32_MAX / 10 && khdays_g3d_list_reserve(&rebuilt, l->npre, l->npre * 10)) {
            Polygon *polys = l->polys;
            Vertex *verts = l->verts;
            const int32_t poly_capacity = l->poly_capacity, vert_capacity = l->vert_capacity;
            khdays_g3d_finish(l, NULL, &rebuilt);
            l->polys = rebuilt.polys;
            l->verts = rebuilt.verts;
            l->npolys = rebuilt.npolys;
            l->nverts = rebuilt.nverts;
            l->poly_capacity = rebuilt.poly_capacity;
            l->vert_capacity = rebuilt.vert_capacity;
            l->beyond_ds = rebuilt.beyond_ds;
            rebuilt.polys = polys;
            rebuilt.verts = verts;
            rebuilt.poly_capacity = poly_capacity;
            rebuilt.vert_capacity = vert_capacity;
        } else {
            l->npre = original_pre;
            l->npre_verts = original_vertices;
            for (int i = 0; i < original_pre; ++i)
                l->pre[i].flags &= ~KHDAYS_G3D_SHADOW_REPLACED;
        }
    }
    into_drawing_order(l);
    if (in_place) {
        check_shadow_finish(l);
    }
    if (nclosed == 2) {
        missing(MISSING_THIRD_LIST, "a third SwapBuffers before a VBlank showed the first: the oldest is dropped");
        closed[0] = closed[1];
        nclosed = 1;
    }
    closed[nclosed++] = l;
    building = free_list();
    clear_list(building);
    ds_polys = ds_verts = 0;
    finished_lost = 0;
    g.ndrawn = 0;
    if (g.stream_capacity > 0) {
        memset(g.stream_keys, 0, sizeof(uint32_t) * (size_t)g.stream_capacity);
        g.stream_used = 0;
    }
    g.swap_params = params & 3;
    g.widen = g.widen_next;
}

int khdays_g3d_swap_pending(void)
{
    return nclosed > 0;
}

uint32_t khdays_g3d_swap_count(void)
{
    return swaps;
}

int khdays_g3d_build_slot(void)
{
    return (int)(building - lists);
}

int khdays_g3d_vblank(void)
{
    if (nclosed == 0) {
        return 0;
    }
    shown = closed[0];
    closed[0] = closed[1];
    --nclosed;
    return 1;
}

const KhdaysG3dList *khdays_g3d_shown(void)
{
    return shown;
}

void khdays_g3d_set_hud(int on)
{
    g.hud = on;
}

void khdays_g3d_set_marker(int on)
{
    g.marker = on != 0;
}

void khdays_g3d_set_widen(float k)
{
    g.widen_next = (int32_t)lroundf(k * WIDEN_ONE);
}

/* --- Commands ----------------------------------------------------------------- */

void khdays_g3d_command(unsigned cmd, const uint32_t *p)
{
    Mtx m;
    switch (cmd) {
    case 0x10: g.mode = p[0] & 3; break;
    case 0x11: stack_push(); break;
    case 0x12: stack_pop(p[0]); break;
    case 0x13: stack_store(p[0]); break;
    case 0x14: stack_restore(p[0]); break;
    case 0x15: load(&identity); break;
    case 0x16:
        for (int i = 0; i < 16; ++i)
            m.m[i] = (int32_t)p[i];
        load(&m);
        break;
    case 0x17:
    case 0x19:
    case 0x1a:
        m = identity;
        for (int r = 0; r < (cmd == 0x1a ? 3 : 4); ++r) {
            for (int c = 0; c < 3; ++c) {
                m.m[r * 4 + c] = (int32_t)p[r * 3 + c];
            }
        }
        if (cmd == 0x17)
            load(&m);
        else
            multiply(&m, 0);
        break;
    case 0x18:
        for (int i = 0; i < 16; ++i)
            m.m[i] = (int32_t)p[i];
        multiply(&m, 0);
        break;
    case 0x1b:
        m = identity;
        m.m[0] = (int32_t)p[0];
        m.m[5] = (int32_t)p[1];
        m.m[10] = (int32_t)p[2];
        multiply(&m, 1);
        break;
    case 0x1c:
        m = identity;
        m.m[12] = (int32_t)p[0];
        m.m[13] = (int32_t)p[1];
        m.m[14] = (int32_t)p[2];
        multiply(&m, 0);
        break;
    case 0x20:
        g.color[0] = p[0] & 31;
        g.color[1] = (p[0] >> 5) & 31;
        g.color[2] = (p[0] >> 10) & 31;
        break;
    case 0x21: normal(p[0]); break;
    case 0x22:
        g.raw_s = sext(p[0], 16);
        g.raw_t = sext(p[0] >> 16, 16);
        if ((g.teximage >> 30) == 1) {
            g.s =
                (int32_t)(((int64_t)g.raw_s * g.tex.m[0] + (int64_t)g.raw_t * g.tex.m[4] + g.tex.m[8] + g.tex.m[12]) >>
                          12);
            g.t =
                (int32_t)(((int64_t)g.raw_s * g.tex.m[1] + (int64_t)g.raw_t * g.tex.m[5] + g.tex.m[9] + g.tex.m[13]) >>
                          12);
        } else {
            g.s = g.raw_s;
            g.t = g.raw_t;
        }
        break;
    case 0x23: vertex(sext(p[0], 16), sext(p[0] >> 16, 16), sext(p[1], 16)); break;
    case 0x24: vertex(sext(p[0], 10) << 6, sext(p[0] >> 10, 10) << 6, sext(p[0] >> 20, 10) << 6); break;
    case 0x25: vertex(sext(p[0], 16), sext(p[0] >> 16, 16), g.vz); break;
    case 0x26: vertex(sext(p[0], 16), g.vy, sext(p[0] >> 16, 16)); break;
    case 0x27: vertex(g.vx, sext(p[0], 16), sext(p[0] >> 16, 16)); break;
    case 0x28:
        vertex((int16_t)(g.vx + sext(p[0], 10)), (int16_t)(g.vy + sext(p[0] >> 10, 10)),
               (int16_t)(g.vz + sext(p[0] >> 20, 10)));
        break;
    case 0x29: g.attr_pending = p[0]; break;
    case 0x2a:
        g.teximage = p[0];
        g.tex_bank = g.bank;
        break;
    case 0x2b:
        g.pltt = p[0] & 0x1fff;
        if (p[0] & KHDAYS_G3D_PLTT_BANK_TAG) {
            g.tex_bank = KHDAYS_G3D_PLTT_BANK(p[0]); /* a bank's texture set apart from a model's draw */
        }
        break;
    case 0x30:
        g.diffuse[0] = p[0] & 31;
        g.diffuse[1] = (p[0] >> 5) & 31;
        g.diffuse[2] = (p[0] >> 10) & 31;
        g.ambient[0] = (p[0] >> 16) & 31;
        g.ambient[1] = (p[0] >> 21) & 31;
        g.ambient[2] = (p[0] >> 26) & 31;
        if (p[0] & 0x8000) {
            memcpy(g.color, g.diffuse, sizeof(g.color));
        }
        break;
    case 0x31:
        g.specular[0] = p[0] & 31;
        g.specular[1] = (p[0] >> 5) & 31;
        g.specular[2] = (p[0] >> 10) & 31;
        g.shininess_on = (p[0] >> 15) & 1;
        g.emission[0] = (p[0] >> 16) & 31;
        g.emission[1] = (p[0] >> 21) & 31;
        g.emission[2] = (p[0] >> 26) & 31;
        break;
    case 0x32: {
        const int i = p[0] >> 30;
        direction(p[0], g.light_vec[i]);
        g.half_vec[i][0] = g.light_vec[i][0] / 2;
        g.half_vec[i][1] = g.light_vec[i][1] / 2;
        g.half_vec[i][2] = (g.light_vec[i][2] - 0x1000) / 2;
        break;
    }
    case 0x33: {
        const int i = p[0] >> 30;
        g.light_color[i][0] = p[0] & 31;
        g.light_color[i][1] = (p[0] >> 5) & 31;
        g.light_color[i][2] = (p[0] >> 10) & 31;
        break;
    }
    case 0x34:
        for (int i = 0; i < 32; ++i) {
            for (int b = 0; b < 4; ++b) {
                g.shininess[i * 4 + b] = (uint8_t)(p[i] >> (8 * b));
            }
        }
        break;
    case 0x40:
        g.attr = g.attr_pending;
        g.prim = p[0] & 3;
        g.strip_count = 0;
        g.poly_index = 0;
        break;
    case 0x41: break; /* END_VTXS does nothing on the hardware */
    case 0x50: swap_buffers(p[0]); break;
    case 0x60:
        g.viewport[0] = (uint8_t)p[0];
        g.viewport[1] = (uint8_t)(p[0] >> 8);
        g.viewport[2] = (uint8_t)(p[0] >> 16);
        g.viewport[3] = (uint8_t)(p[0] >> 24);
        break;
    case 0x70: box_test(p); break;
    case 0x71: {
        const Mtx *c = clip_matrix();
        const int64_t x = sext(p[0], 16), y = sext(p[0] >> 16, 16), z = sext(p[1], 16);
        g.vx = (int32_t)x;
        g.vy = (int32_t)y;
        g.vz = (int32_t)z;
        for (int j = 0; j < 4; ++j) {
            g.pos_result[j] =
                (int32_t)((x * c->m[j] + y * c->m[4 + j] + z * c->m[8 + j] + ((int64_t)c->m[12 + j] << 12)) >> 12);
        }
        break;
    }
    case 0x72: {
        int32_t v[3];
        direction(p[0], v);
        for (int j = 0; j < 3; ++j) {
            g.vec_result[j] = (int16_t)sext((uint32_t)v[j], 13); /* 4-bit sign, 12 fractional */
        }
        break;
    }
    default: break;
    }
}

/* One parameter word for the command `cmd` (or the command itself, for one
 * that takes none). */
static void entry(unsigned cmd, uint32_t param)
{
    if (!valid_command(cmd)) {
        return; /* invalid commands fetch no parameters (GBATEK) */
    }
    if (param_count[cmd] == 0) {
        khdays_g3d_command(cmd, NULL);
        return;
    }
    if (cur_have == 0) {
        cur_cmd = cmd;
    }
    cur_params[cur_have++] = param;
    if (cur_have == param_count[cur_cmd]) {
        cur_have = 0;
        khdays_g3d_command(cur_cmd, cur_params);
    }
}

/* Moves the packed-command state past commands that take no parameters. */
static void fifo_advance(void)
{
    while (fifo_index < fifo_ncmds) {
        const unsigned cmd = fifo_cmds[fifo_index];
        const int n = valid_command(cmd) ? param_count[cmd] : 0;
        if (n > 0) {
            fifo_left = n;
            return;
        }
        if (cmd != 0) {
            entry(cmd, 0);
        }
        ++fifo_index;
    }
    fifo_ncmds = 0;
}

static void fifo_word(uint32_t value)
{
    if (fifo_ncmds == 0) {
        for (int i = 0; i < 4; ++i) {
            fifo_cmds[i] = (uint8_t)(value >> (8 * i));
        }
        fifo_ncmds = 4;
        while (fifo_ncmds > 1 && fifo_cmds[fifo_ncmds - 1] == 0) {
            --fifo_ncmds;
        }
        fifo_index = 0;
        fifo_advance();
        return;
    }
    entry(fifo_cmds[fifo_index], value);
    if (--fifo_left == 0) {
        ++fifo_index;
        fifo_advance();
    }
}

void khdays_g3d_words(const uint32_t *words, uint32_t count)
{
    const unsigned long long started = khdays_phase_start();
    for (uint32_t i = 0; i < count; ++i) {
        fifo_word(words[i]);
    }
    khdays_phase_end(KHDAYS_PHASE_G3D_COMMANDS, started);
}

void khdays_g3d_port(uint32_t offset, uint32_t value)
{
    const unsigned long long started = khdays_phase_start();
    entry((offset - 0x400) / 4, value);
    khdays_phase_end(KHDAYS_PHASE_G3D_COMMANDS, started);
}

/* --- What the game reads back ----------------------------------------------------- */

void khdays_g3d_status_written(uint32_t value)
{
    if (value & 0x8000) {
        g.stack_error = 0;
        g.proj_sp = 0;
        g.tex_sp = 0;
    }
    g.irq_mode = value & 0xc0000000u;
}

uint32_t khdays_g3d_read(uint32_t offset)
{
    if (offset == 0x600) {
        /* GXSTAT: no test or matrix stack busy (bits 0, 14), the box test's
         * result (1), the stack levels (8-12, 13) and error (15), the FIFO
         * empty (16-24 its level, 25 less than half full, 26 empty), the
         * geometry not busy (27), the IRQ mode (30-31) */
        return (uint32_t)g.box_result << 1 | (uint32_t)(g.pos_sp & 31) << 8 | (uint32_t)(g.proj_sp & 1) << 13 |
               (uint32_t)g.stack_error << 15 | 1u << 25 | 1u << 26 | g.irq_mode;
    }
    if (offset == 0x604) {
        return (uint32_t)ds_polys | (uint32_t)ds_verts << 16;
    }
    if (offset >= 0x620 && offset < 0x630) {
        return (uint32_t)g.pos_result[(offset - 0x620) / 4];
    }
    if (offset >= 0x630 && offset < 0x636) {
        const int i = (offset - 0x630) / 2;
        return (uint16_t)g.vec_result[i] | (i < 2 ? (uint32_t)(uint16_t)g.vec_result[i + 1] << 16 : 0);
    }
    if (offset >= 0x640 && offset < 0x680) {
        return (uint32_t)clip_matrix()->m[(offset - 0x640) / 4];
    }
    if (offset >= 0x680 && offset < 0x6a4) {
        const int i = (offset - 0x680) / 4; /* 3x3: rows of the 4x4 */
        return (uint32_t)g.vec.m[(i / 3) * 4 + i % 3];
    }
    return 0;
}

int khdays_g3d_fifo_irq(void)
{
    const uint32_t mode = g.irq_mode >> 30;
    return mode == 1 || mode == 2; /* less than half full; empty */
}
