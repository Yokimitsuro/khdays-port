/* KH2's pictures as textures of the card's own (see gpu_atlas.h). */
#include "gpu_atlas.h"

#include "../../runtime/core/session_log.h"

#define SIDE 2048u /* a layer's side; the most a picture's */
#define LEVELS 12u /* the arrays' levels: 2048 down to 1 */
#define MIN_LOG 4u /* the least block, 16 (a BC3 level of 4 x 4 at its fourth level) */
#define SHAPES 8u  /* block sides 16 to 2048 */
#define FIRST 4u   /* an array's layers when first made */
#define NOWHERE 0xffffffffu
#define KEPT_TRANSFER (16u << 20) /* the most an upload's memory is kept at */

enum { BC3, RGBA8, ARRAYS };
/* the most layers an array grows to (BC3's 64: about 360 MB with their levels; RGBA8's 16: about 350 MB); past
 * them the pictures least lately drawn leave */
static const uint32_t most_layers[ARRAYS] = {64u, 16u};
static uint32_t most_override; /* (khdays_gpu_atlas_set_most_layers: the tests') */

typedef struct Page {
    const KhdaysTextureBlocks *blocks;
    uint32_t drawn; /* the picture that last drew it */
    uint32_t at;    /* layer | block x / 16 << 12 | block y / 16 << 19 */
    uint8_t which;  /* its array */
    uint8_t lw, lh; /* its block's sides, log2 - MIN_LOG */
    uint8_t levels; /* its file's levels the card holds, those a BC3 block holds whole (0: none, never placed) */
    uint8_t placed, pending;
} Page;

typedef struct Free {
    uint32_t *at;
    uint32_t n, room;
} Free;

typedef struct Array {
    SDL_GPUTexture *texture, *old; /* `old`: grown from, its layers copied over at the next upload */
    uint32_t layers, old_layers, used;
    Free free[SHAPES][SHAPES];
} Array;

static SDL_GPUDevice *device;
static Array arrays[ARRAYS];
static SDL_GPUTexture *empty[ARRAYS]; /* bound while an array has no texture yet */
static SDL_GPUSampler *plain_sampler;
static int anisotropy = 6; /* (the shaders' taps: g3d_atlas.hlsli atlas_page) */
static int bc3_on_card;    /* else BC3 pictures unpacked into the RGBA8 array */
static Page *pages;
static uint32_t npages, pages_room;
static uint32_t *lookup; /* open addressing: page index + 1, 0 empty */
static uint32_t lookup_size;
static uint32_t moves;
static SDL_GPUTransferBuffer *transfer;
static uint32_t transfer_size;

static SDL_GPUTexture *make_array(uint32_t which, uint32_t layers, uint32_t side, uint32_t levels)
{
    SDL_GPUTextureCreateInfo info;
    SDL_zero(info);
    info.type = SDL_GPU_TEXTURETYPE_2D_ARRAY;
    info.format = which == BC3 ? SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = side;
    info.height = side;
    info.layer_count_or_depth = layers;
    info.num_levels = levels;
    return SDL_CreateGPUTexture(device, &info);
}

static SDL_GPUSampler *make_sampler(void)
{
    SDL_GPUSamplerCreateInfo info;
    SDL_zero(info);
    info.min_filter = SDL_GPU_FILTER_LINEAR;
    info.mag_filter = SDL_GPU_FILTER_LINEAR;
    info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.max_lod = 1000.0f;
    return SDL_CreateGPUSampler(device, &info);
}

int khdays_gpu_atlas_open(SDL_GPUDevice *d)
{
    if (device == d && plain_sampler != NULL)
        return 1;
    khdays_gpu_atlas_close();
    device = d;
    bc3_on_card = SDL_GPUTextureSupportsFormat(d, SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM, SDL_GPU_TEXTURETYPE_2D_ARRAY,
                                               SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (!bc3_on_card)
        khdays_log("hd: the card does not read BC3: KH2's pictures are unpacked as they load");
    empty[BC3] = make_array(BC3, 1, 4, 1);
    empty[RGBA8] = make_array(RGBA8, 1, 4, 1);
    plain_sampler = make_sampler();
    if (empty[RGBA8] == NULL || plain_sampler == NULL || (bc3_on_card && empty[BC3] == NULL)) {
        khdays_gpu_atlas_close();
        return 0;
    }
    return 1;
}

static void forget_free(Array *a)
{
    for (uint32_t i = 0; i < SHAPES; ++i)
        for (uint32_t j = 0; j < SHAPES; ++j)
            a->free[i][j].n = 0;
}

void khdays_gpu_atlas_close(void)
{
    if (device == NULL)
        return;
    for (int k = 0; k < ARRAYS; ++k) {
        if (arrays[k].texture != NULL)
            SDL_ReleaseGPUTexture(device, arrays[k].texture);
        if (arrays[k].old != NULL)
            SDL_ReleaseGPUTexture(device, arrays[k].old);
        if (empty[k] != NULL)
            SDL_ReleaseGPUTexture(device, empty[k]);
        for (uint32_t i = 0; i < SHAPES; ++i)
            for (uint32_t j = 0; j < SHAPES; ++j)
                SDL_free(arrays[k].free[i][j].at);
        SDL_zero(arrays[k]);
        empty[k] = NULL;
    }
    if (plain_sampler != NULL)
        SDL_ReleaseGPUSampler(device, plain_sampler);
    if (transfer != NULL)
        SDL_ReleaseGPUTransferBuffer(device, transfer);
    plain_sampler = NULL;
    transfer = NULL;
    transfer_size = 0;
    for (uint32_t i = 0; i < npages; ++i)
        pages[i].placed = pages[i].pending = 0; /* (the pages stay known: the table's ids keep naming them) */
    device = NULL;
}

/* --- Pages ------------------------------------------------------------------------- */

static uint32_t hash_of(const void *p)
{
    uint64_t x = (uint64_t)(uintptr_t)p;
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdull;
    x ^= x >> 33;
    return (uint32_t)x;
}

static int grow_lookup(void)
{
    const uint32_t size = lookup_size ? lookup_size * 2u : 256u;
    uint32_t *more = (uint32_t *)SDL_calloc(size, sizeof(uint32_t));
    if (more == NULL)
        return 0;
    for (uint32_t i = 0; i < npages; ++i) {
        uint32_t k = hash_of(pages[i].blocks) & (size - 1u);
        while (more[k] != 0)
            k = (k + 1u) & (size - 1u);
        more[k] = i + 1u;
    }
    SDL_free(lookup);
    lookup = more;
    lookup_size = size;
    return 1;
}

static uint32_t log2_up(uint32_t v)
{
    uint32_t l = 0;
    while ((1u << l) < v)
        ++l;
    return l;
}

int khdays_gpu_atlas_page(const KhdaysTextureBlocks *b)
{
    if (b == NULL)
        return -1;
    if (lookup_size != 0) {
        for (uint32_t k = hash_of(b) & (lookup_size - 1u); lookup[k] != 0; k = (k + 1u) & (lookup_size - 1u))
            if (pages[lookup[k] - 1u].blocks == b)
                return (int)(lookup[k] - 1u);
    }
    if (2u * (npages + 1u) > lookup_size && !grow_lookup())
        return -1;
    if (npages == pages_room) {
        const uint32_t room = pages_room ? pages_room * 2u : 256u;
        Page *more = (Page *)SDL_realloc(pages, room * sizeof(Page));
        if (more == NULL)
            return -1;
        pages = more;
        pages_room = room;
    }
    {
        Page *p = &pages[npages];
        const int bc3 = b->format == KHDAYS_BLOCKS_BC3;
        const uint32_t bw = 1u << SDL_max(MIN_LOG, log2_up((uint32_t)b->width));
        const uint32_t bh = 1u << SDL_max(MIN_LOG, log2_up((uint32_t)b->height));
        SDL_zerop(p);
        p->blocks = b;
        p->which = (uint8_t)(bc3 && bc3_on_card ? BC3 : RGBA8);
        p->lw = (uint8_t)(log2_up(bw) - MIN_LOG);
        p->lh = (uint8_t)(log2_up(bh) - MIN_LOG);
        if (bw <= SIDE && bh <= SIDE) {
            /* a BC3 level is uploaded in whole blocks at a place a whole block from the layer's corner */
            for (uint32_t l = 0; l < (uint32_t)b->levels && l < LEVELS; ++l) {
                const uint32_t w = SDL_max(1u, (uint32_t)b->width >> l), h = SDL_max(1u, (uint32_t)b->height >> l);
                if (bc3 && (w % 4u != 0 || h % 4u != 0))
                    break;
                p->levels = (uint8_t)(l + 1u);
            }
        }
        {
            uint32_t k = hash_of(b) & (lookup_size - 1u);
            while (lookup[k] != 0)
                k = (k + 1u) & (lookup_size - 1u);
            lookup[k] = npages + 1u;
        }
        return (int)npages++;
    }
}

void khdays_gpu_atlas_drawn(int page, uint32_t now)
{
    pages[page].drawn = now;
}

int khdays_gpu_atlas_placed(int page)
{
    return page >= 0 && pages[page].placed;
}

uint32_t khdays_gpu_atlas_moves(void)
{
    return moves;
}

void khdays_gpu_atlas_set_most_layers(uint32_t layers)
{
    most_override = layers;
}

SDL_GPUTexture *khdays_gpu_atlas_array(int which)
{
    return which >= 0 && which < ARRAYS ? arrays[which].texture : NULL;
}

/* --- Room ---------------------------------------------------------------------------- */

static int push_free(Free *f, uint32_t at)
{
    if (f->n == f->room) {
        const uint32_t room = f->room ? f->room * 2u : 16u;
        uint32_t *more = (uint32_t *)SDL_realloc(f->at, room * sizeof(uint32_t));
        if (more == NULL)
            return 0;
        f->at = more;
        f->room = room;
    }
    f->at[f->n++] = at;
    return 1;
}

/* A block lw x lh (log2 - MIN_LOG) from the free ones: one that size, else the smallest larger one split down. */
static uint32_t take(Array *a, uint32_t lw, uint32_t lh)
{
    uint32_t best_w = SHAPES, best_h = SHAPES;
    for (uint32_t w = lw; w < SHAPES; ++w)
        for (uint32_t h = lh; h < SHAPES; ++h)
            if (a->free[w][h].n > 0 && (best_w == SHAPES || w + h < best_w + best_h)) {
                best_w = w;
                best_h = h;
            }
    if (best_w == SHAPES)
        return NOWHERE;
    {
        uint32_t at = a->free[best_w][best_h].at[--a->free[best_w][best_h].n];
        uint32_t w = best_w, h = best_h;
        while (w > lw || h > lh) {
            /* halved along its longer side, the second half free -- never a side already the picture's (a tall
             * narrow one's block, its height halved, gave its lower half to another picture: tt04's door) */
            const uint32_t layer = at & 0xfffu, bx = (at >> 12) & 127u, by = (at >> 19) & 127u;
            if (w > lw && (w >= h || h == lh)) {
                --w;
                push_free(&a->free[w][h], layer | (bx + (1u << w)) << 12 | by << 19);
            } else {
                --h;
                push_free(&a->free[w][h], layer | bx << 12 | (by + (1u << h)) << 19);
            }
        }
        return at;
    }
}

/* One more layer in use: the array made or grown (twice its layers, up to the most), its old layers copied over at
 * the upload. 0 at the most, or refused by the card. */
static int add_layer(uint32_t which)
{
    Array *a = &arrays[which];
    if (a->used == a->layers) {
        const uint32_t most = most_override ? most_override : most_layers[which];
        const uint32_t layers = SDL_min(a->layers ? a->layers * 2u : FIRST, most);
        SDL_GPUTexture *grown;
        if (layers <= a->layers)
            return 0;
        grown = make_array(which, layers, SIDE, LEVELS);
        khdays_log("hd: KH2's %s pictures on the card: %u layers%s", which == BC3 ? "BC3" : "RGBA", layers,
                   grown == NULL ? " -- refused by the card" : "");
        if (grown == NULL)
            return 0;
        if (a->texture != NULL) {
            if (a->old == NULL) {
                a->old = a->texture; /* (copied from at the upload) */
                a->old_layers = a->layers;
            } else {
                SDL_ReleaseGPUTexture(device, a->texture); /* grown twice before an upload: from the first */
            }
        }
        a->texture = grown;
        a->layers = layers;
    }
    return push_free(&a->free[SHAPES - 1][SHAPES - 1], a->used++);
}

static int place(Page *p)
{
    Array *a = &arrays[p->which];
    uint32_t at = take(a, p->lw, p->lh);
    while (at == NOWHERE && add_layer(p->which))
        at = take(a, p->lw, p->lh);
    if (at == NOWHERE)
        return 0;
    p->at = at;
    p->placed = p->pending = 1;
    return 1;
}

/* No room in array `which`: all of it let go, the pages drawn in this picture placed again (uploaded again with
 * the rest), the others leave. A new layer's room is never merged back, so this is also how it is put in order. */
static void start_again(uint32_t which, uint32_t now)
{
    Array *a = &arrays[which];
    forget_free(a);
    a->used = 0;
    if (a->old != NULL) {
        SDL_ReleaseGPUTexture(device, a->old); /* (nothing of it is kept) */
        a->old = NULL;
    }
    for (uint32_t i = 0; i < npages; ++i)
        if (pages[i].which == which)
            pages[i].placed = pages[i].pending = 0;
    for (uint32_t i = 0; i < npages; ++i)
        if (pages[i].which == which && pages[i].drawn == now && pages[i].levels > 0)
            place(&pages[i]);
    ++moves;
    khdays_log("hd: KH2's %s pictures on the card were full: those not drawn now left it",
               which == BC3 ? "BC3" : "RGBA");
}

int khdays_gpu_atlas_place(int page, uint32_t now)
{
    Page *p = &pages[page];
    if (device == NULL || p->levels == 0)
        return 0;
    if (p->placed)
        return 1;
    p->drawn = now;
    if (place(p))
        return 1;
    start_again(p->which, now);
    return p->placed || place(p);
}

/* --- Uploads ------------------------------------------------------------------------- */

static uint32_t align_up(uint32_t v, uint32_t a)
{
    return (v + a - 1u) & ~(a - 1u);
}

/* Level `l` of page `p` in the transfer buffer: its rows' pitch (256 bytes a multiple, so no backend copies them
 * again), its rows (of blocks for BC3) and bytes. */
static void level_layout(const Page *p, uint32_t l, uint32_t *pitch, uint32_t *rows, uint32_t *bytes)
{
    const uint32_t w = SDL_max(1u, (uint32_t)p->blocks->width >> l), h = SDL_max(1u, (uint32_t)p->blocks->height >> l);
    const int blocks = p->which == BC3;
    *pitch = align_up(blocks ? w / 4u * 16u : w * 4u, 256u);
    *rows = blocks ? h / 4u : h;
    *bytes = *pitch * *rows;
}

static uint8_t bc3_alpha(const uint8_t *b, uint32_t k)
{
    const uint32_t a0 = b[0], a1 = b[1];
    const uint64_t bits = (uint64_t)b[2] | (uint64_t)b[3] << 8 | (uint64_t)b[4] << 16 | (uint64_t)b[5] << 24 |
                          (uint64_t)b[6] << 32 | (uint64_t)b[7] << 40;
    const uint32_t i = (uint32_t)(bits >> (3u * k)) & 7u;
    if (i < 2)
        return (uint8_t)(i == 0 ? a0 : a1);
    if (a0 > a1)
        return (uint8_t)(((8u - i) * a0 + (i - 1u) * a1) / 7u);
    return (uint8_t)(i == 6 ? 0u : i == 7 ? 255u : ((6u - i) * a0 + (i - 1u) * a1) / 5u);
}

/* A BC3 level unpacked to RGBA rows of `pitch` bytes (a card that does not read BC3). */
static void unpack_bc3(const uint8_t *in, uint32_t w, uint32_t h, uint8_t *out, uint32_t pitch)
{
    for (uint32_t by = 0; by < (h + 3u) / 4u; ++by)
        for (uint32_t bx = 0; bx < (w + 3u) / 4u; ++bx) {
            const uint8_t *b = in + ((size_t)by * ((w + 3u) / 4u) + bx) * 16u;
            const uint32_t c[2] = {(uint32_t)b[8] | (uint32_t)b[9] << 8, (uint32_t)b[10] | (uint32_t)b[11] << 8};
            uint8_t rgb[4][3];
            for (int e = 0; e < 2; ++e) {
                rgb[e][0] = (uint8_t)(((c[e] >> 11) & 31u) * 255u / 31u);
                rgb[e][1] = (uint8_t)(((c[e] >> 5) & 63u) * 255u / 63u);
                rgb[e][2] = (uint8_t)((c[e] & 31u) * 255u / 31u);
            }
            for (int ch = 0; ch < 3; ++ch) {
                rgb[2][ch] = (uint8_t)((2u * rgb[0][ch] + rgb[1][ch]) / 3u);
                rgb[3][ch] = (uint8_t)((rgb[0][ch] + 2u * rgb[1][ch]) / 3u);
            }
            for (uint32_t k = 0; k < 16; ++k) {
                const uint32_t x = bx * 4u + (k & 3u), y = by * 4u + (k >> 2);
                const uint32_t i = ((uint32_t)b[12 + k / 4u] >> (2u * (k & 3u))) & 3u;
                uint8_t *px;
                if (x >= w || y >= h)
                    continue;
                px = out + (size_t)y * pitch + x * 4u;
                px[0] = rgb[i][0];
                px[1] = rgb[i][1];
                px[2] = rgb[i][2];
                px[3] = bc3_alpha(b, k);
            }
        }
}

int khdays_gpu_atlas_upload(SDL_GPUCopyPass *copy)
{
    uint64_t size = 0;
    uint8_t *mapped;
    uint32_t at = 0;
    for (int k = 0; k < ARRAYS; ++k) {
        Array *a = &arrays[k];
        if (a->old != NULL) {
            /* every level of every layer the old array held, copied over on the card -- a BC3 one's while whole
             * blocks (D3D12 refuses the frame's commands for a smaller copy; no page holds those levels) */
            const uint32_t levels = k == BC3 ? LEVELS - 2u : LEVELS;
            for (uint32_t layer = 0; layer < a->old_layers; ++layer)
                for (uint32_t l = 0; l < levels; ++l) {
                    SDL_GPUTextureLocation from, to;
                    SDL_zero(from);
                    SDL_zero(to);
                    from.texture = a->old;
                    from.mip_level = l;
                    from.layer = layer;
                    to.texture = a->texture;
                    to.mip_level = l;
                    to.layer = layer;
                    SDL_CopyGPUTextureToTexture(copy, &from, &to, SIDE >> l, SIDE >> l, 1, false);
                }
            SDL_ReleaseGPUTexture(device, a->old); /* (released once the card is done with it) */
            a->old = NULL;
        }
    }
    for (uint32_t i = 0; i < npages; ++i)
        if (pages[i].pending)
            for (uint32_t l = 0; l < pages[i].levels; ++l) {
                uint32_t pitch, rows, bytes;
                level_layout(&pages[i], l, &pitch, &rows, &bytes);
                size = align_up((uint32_t)size, 512u) + (uint64_t)bytes;
            }
    if (size == 0)
        return 1;
    if (size > 0xffffffffull)
        return 0;
    if (size > transfer_size) {
        SDL_GPUTransferBufferCreateInfo info;
        if (transfer != NULL)
            SDL_ReleaseGPUTransferBuffer(device, transfer);
        SDL_zero(info);
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        info.size = (Uint32)size;
        transfer = SDL_CreateGPUTransferBuffer(device, &info);
        transfer_size = transfer != NULL ? (uint32_t)size : 0;
    }
    mapped = transfer != NULL ? (uint8_t *)SDL_MapGPUTransferBuffer(device, transfer, true) : NULL;
    if (mapped == NULL) {
        for (uint32_t i = 0; i < npages; ++i)
            if (pages[i].pending)
                pages[i].placed = pages[i].pending = 0;
        return 0;
    }
    for (uint32_t i = 0; i < npages; ++i) {
        Page *p = &pages[i];
        if (!p->pending)
            continue;
        for (uint32_t l = 0; l < p->levels; ++l) {
            const KhdaysTextureBlocks *b = p->blocks;
            const uint32_t w = SDL_max(1u, (uint32_t)b->width >> l), h = SDL_max(1u, (uint32_t)b->height >> l);
            uint32_t pitch, rows, bytes;
            SDL_GPUTextureTransferInfo src;
            SDL_GPUTextureRegion dst;
            level_layout(p, l, &pitch, &rows, &bytes);
            at = align_up(at, 512u);
            if (b->format == KHDAYS_BLOCKS_BC3 && p->which == RGBA8) {
                unpack_bc3(b->data + b->offsets[l], w, h, mapped + at, pitch);
            } else {
                const uint8_t *level = b->data + b->offsets[l];
                const uint32_t row = p->which == BC3 ? w / 4u * 16u : w * 4u;
                for (uint32_t r = 0; r < rows; ++r)
                    SDL_memcpy(mapped + at + (size_t)r * pitch, level + (size_t)r * row, row);
            }
            SDL_zero(src);
            src.transfer_buffer = transfer;
            src.offset = at;
            src.pixels_per_row = p->which == BC3 ? pitch / 16u * 4u : pitch / 4u;
            src.rows_per_layer = h;
            SDL_zero(dst);
            dst.texture = arrays[p->which].texture;
            dst.mip_level = l;
            dst.layer = p->at & 0xfffu;
            dst.x = (((p->at >> 12) & 127u) * 16u) >> l;
            dst.y = (((p->at >> 19) & 127u) * 16u) >> l;
            dst.w = w;
            dst.h = h;
            dst.d = 1;
            SDL_UploadToGPUTexture(copy, &src, &dst, false);
            at += bytes;
        }
        p->pending = 0;
    }
    SDL_UnmapGPUTransferBuffer(device, transfer);
    if (transfer_size > KEPT_TRANSFER) { /* a room's pictures: its memory not kept for the few that come later */
        SDL_ReleaseGPUTransferBuffer(device, transfer); /* (released once the card is done with it) */
        transfer = NULL;
        transfer_size = 0;
    }
    return 1;
}

void khdays_gpu_atlas_entry(int page, uint32_t info, uint32_t key, uint32_t entry[4])
{
    const Page *p = &pages[page];
    entry[0] = p->at | (uint32_t)p->which << 26;
    entry[1] = (uint32_t)p->blocks->width;
    entry[2] = (uint32_t)p->blocks->height;
    /* g3d_atlas.hlsli: KH2's flag, 0x100 an atlas page, its last level in bits 9-12, its key in 16-23 */
    entry[3] = (info & KHDAYS_REPLACEMENT_KH2) | 0x100u | ((uint32_t)(p->levels - 1u) & 15u) << 9 | (key & 0xffu) << 16;
}

/* --- Binding ------------------------------------------------------------------------- */

void khdays_gpu_atlas_set_anisotropy(int samples)
{
    anisotropy = samples < 1 ? 1 : samples > 16 ? 16 : samples;
}

int khdays_gpu_atlas_anisotropy(void)
{
    return anisotropy;
}

static void bindings(SDL_GPUTextureSamplerBinding out[KHDAYS_ATLAS_BINDINGS])
{
    for (int k = 0; k < ARRAYS; ++k) {
        SDL_GPUTexture *t = arrays[k].texture != NULL ? arrays[k].texture : empty[k];
        out[k].texture = t != NULL ? t : empty[RGBA8]; /* (a card without BC3: none placed in it) */
        out[k].sampler = plain_sampler;
    }
}

void khdays_gpu_atlas_bind_fragment(SDL_GPURenderPass *pass)
{
    SDL_GPUTextureSamplerBinding b[KHDAYS_ATLAS_BINDINGS];
    bindings(b);
    SDL_BindGPUFragmentSamplers(pass, 0, b, KHDAYS_ATLAS_BINDINGS);
}

void khdays_gpu_atlas_bind_compute(SDL_GPUComputePass *pass)
{
    SDL_GPUTextureSamplerBinding b[KHDAYS_ATLAS_BINDINGS];
    bindings(b);
    SDL_BindGPUComputeSamplers(pass, 0, b, KHDAYS_ATLAS_BINDINGS);
}
