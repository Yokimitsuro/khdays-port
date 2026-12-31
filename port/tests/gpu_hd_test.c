/* The HD pictures on the graphics card (host/render/gpu_hd.c): a larger buffer keeps every picture it had,
 * past the most it holds the 3D's pictures (KHDAYS_REPLACEMENT_ON_DEMAND) leave the card and come back as
 * the polygons drawn need them, a larger table there makes room by letting pictures go, and no picture ever
 * covers another's texels or the white texel those not on the card read.
 *   ctest --test-dir build/port/obj-release-x64 -R khdays-gpu-hd --output-on-failure */
#include "../host/render/gpu_atlas.h"
#include "../host/render/gpu_hd.h"
#include "../runtime/mods/textures.h"

#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);                                                    \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static SDL_GPUDevice *device;

/* The replacements, as runtime/mods/textures.c keeps them: each picture one colour of its own. */
static KhdaysTextureReplacement *pictures;
static int npictures, room;

int khdays_textures_replacements(void)
{
    return npictures;
}

const KhdaysTextureReplacement *khdays_textures_replacement(int id)
{
    return id >= 0 && id < npictures ? &pictures[id] : NULL;
}

uint32_t khdays_textures_version(int id)
{
    (void)id;
    return 0;
}

void khdays_textures_read_begin(int id)
{
    (void)id;
}

void khdays_textures_read_end(int id)
{
    (void)id;
}

void khdays_log(const char *format, ...)
{
    va_list a;
    va_start(a, format);
    vfprintf(stderr, format, a);
    va_end(a);
    fputc('\n', stderr);
}

static uint32_t colour_of(int id)
{
    return 0xff000000u | ((uint32_t)(id + 1) * 0x2f3b47u & 0x7fffffu);
}

static int add(int w, int h, uint32_t info)
{
    uint32_t *texels = (uint32_t *)malloc((size_t)w * (size_t)h * 4u);
    if (npictures == room) {
        room = room ? room * 2 : 64;
        pictures = (KhdaysTextureReplacement *)realloc(pictures, (size_t)room * sizeof(*pictures));
    }
    for (int i = 0; i < w * h; ++i) {
        texels[i] = colour_of(npictures);
    }
    pictures[npictures].width = w;
    pictures[npictures].height = h;
    pictures[npictures].rgba = texels;
    pictures[npictures].info = info;
    return npictures++;
}

static void forget_all(void)
{
    for (int i = 0; i < npictures; ++i) {
        free((void *)pictures[i].rgba);
    }
    npictures = 0;
}

/* `count` words of the card's buffer from word `at`. */
static uint32_t *read_words(uint32_t at, uint32_t count)
{
    SDL_GPUTransferBufferCreateInfo info;
    SDL_GPUTransferBuffer *transfer;
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUCopyPass *copy;
    SDL_GPUBufferRegion from;
    SDL_GPUTransferBufferLocation to;
    SDL_GPUFence *fence;
    uint32_t *out = (uint32_t *)malloc(count * 4u);
    SDL_zero(info);
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = count * 4u;
    transfer = SDL_CreateGPUTransferBuffer(device, &info);
    cmd = SDL_AcquireGPUCommandBuffer(device);
    copy = SDL_BeginGPUCopyPass(cmd);
    from.buffer = khdays_gpu_hd_buffer();
    from.offset = at * 4u;
    from.size = count * 4u;
    to.transfer_buffer = transfer;
    to.offset = 0;
    SDL_DownloadFromGPUBuffer(copy, &from, &to);
    SDL_EndGPUCopyPass(copy);
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    memcpy(out, SDL_MapGPUTransferBuffer(device, transfer, false), count * 4u);
    SDL_UnmapGPUTransferBuffer(device, transfer);
    SDL_ReleaseGPUTransferBuffer(device, transfer);
    return out;
}

/* The words picture `id` takes on the card (gpu_hd.c words_of: a still picture's smaller copies follow). */
static uint32_t words_of(int id)
{
    uint32_t w = (uint32_t)pictures[id].width, h = (uint32_t)pictures[id].height, words = w * h;
    while (w > 1 || h > 1) {
        w = w > 1 ? w / 2 : 1;
        h = h > 1 ? h / 2 : 1;
        words += w * h;
    }
    return words;
}

/* Every picture checked: on the card with its own texels whole (its smaller copies too, one colour) as
 * khdays_gpu_hd_on_card says, or its entry the white texel. The pictures on the card. */
static int check_all(const char *when)
{
    int on = 0;
    for (int id = 0; id < npictures; ++id) {
        uint32_t *entry = read_words((uint32_t)id * 4u, 4);
        const int card = khdays_gpu_hd_on_card((uint32_t)id);
        if (card) {
            const uint32_t n = words_of(id);
            uint32_t *t = read_words(entry[0], n), wrong = 0;
            for (uint32_t i = 0; i < n; ++i) {
                wrong += t[i] != colour_of(id);
            }
            if (wrong != 0 || entry[1] != (uint32_t)pictures[id].width || entry[2] != (uint32_t)pictures[id].height) {
                fprintf(stderr, "%s: picture %d (%dx%d) at %u: %u of %u texels wrong, entry %ux%u\n", when, id,
                        pictures[id].width, pictures[id].height, entry[0], wrong, n, entry[1], entry[2]);
                ++failures;
            }
            free(t);
            ++on;
        } else {
            uint32_t *t = read_words(entry[0], 1);
            if (entry[1] != 1 || entry[2] != 1 || t[0] != 0xffffffffu) {
                fprintf(stderr, "%s: picture %d not on the card: entry %ux%u at %u, texel %08x (not white)\n", when, id,
                        entry[1], entry[2], entry[0], t[0]);
                ++failures;
            }
            free(t);
        }
        free(entry);
    }
    return on;
}

static int sync_drawn(const int *ids, int n)
{
    KhdaysG3dPolygon *polys = (KhdaysG3dPolygon *)calloc((size_t)(n > 0 ? n : 1), sizeof(KhdaysG3dPolygon));
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUFence *fence;
    int ok;
    for (int i = 0; i < n; ++i) {
        polys[i].replacement = ids[i];
    }
    khdays_gpu_hd_next_frame();
    ok = khdays_gpu_hd_sync_drawn(cmd, polys, n);
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    free(polys);
    return ok;
}

static int on_card(const int *ids, int n)
{
    int on = 0;
    for (int i = 0; i < n; ++i) {
        on += khdays_gpu_hd_on_card((uint32_t)ids[i]);
    }
    return on;
}

/* A larger buffer keeps what the card had: texels alone (the table as it was), then the table too. */
static void growth_keeps(void)
{
    khdays_gpu_hd_set_most(0);
    CHECK(khdays_gpu_hd_open(device));
    for (int i = 0; i < 10; ++i) {
        add(16, 16, 0);
    }
    CHECK(sync_drawn(NULL, 0));
    CHECK(check_all("ten") == 10);
    add(256, 256, 0); /* past the first buffer's texels, not its table */
    CHECK(sync_drawn(NULL, 0));
    CHECK(check_all("texels grown") == 11);
    for (int i = 0; i < 60; ++i) {
        add(8, 8, 0);
    }
    CHECK(sync_drawn(NULL, 0));
    CHECK(check_all("table grown") == 71);
    khdays_gpu_hd_close();
    forget_all();
}

/* Past the most: the 3D's pictures drawn now on the card, the others let go as room is needed. */
static void come_and_go(void)
{
    int p[7], all[6];
    /* the table's 64 entries, the white texel, two kept pictures (341 words each) and three 3D pictures (1365) */
    khdays_gpu_hd_set_most(4u * (64u * 4u + 1u + 2u * 341u + 3u * 1365u));
    CHECK(khdays_gpu_hd_open(device));
    add(16, 16, 0);
    add(16, 16, 0);
    for (int i = 0; i < 6; ++i) {
        p[i] = all[i] = add(32, 32, KHDAYS_REPLACEMENT_ON_DEMAND);
    }
    CHECK(sync_drawn(p, 3));
    CHECK(on_card(p, 3) == 3 && on_card(p + 3, 3) == 0);
    CHECK(check_all("three drawn") == 5);
    CHECK(sync_drawn(p + 3, 2));
    CHECK(on_card(p + 3, 2) == 2 && on_card(p, 3) == 1);
    CHECK(check_all("two others") == 5);
    {
        const int some[3] = {p[0], p[5], p[3]};
        CHECK(sync_drawn(some, 3));
        CHECK(on_card(some, 3) == 3);
        CHECK(check_all("one kept, two back") == 5);
    }
    CHECK(sync_drawn(all, 6)); /* more than fits at once: three drawn, three white */
    CHECK(on_card(all, 6) == 3);
    CHECK(check_all("all six") == 5);
    p[6] = add(64, 64, KHDAYS_REPLACEMENT_ON_DEMAND); /* larger than all the room: never on the card */
    CHECK(sync_drawn(p + 6, 1));
    CHECK(!khdays_gpu_hd_on_card((uint32_t)p[6]));
    check_all("too large");
    khdays_gpu_hd_close();
    forget_all();
}

/* A larger table at the most: the texels' top let go for it, the pictures drawn placed the next time. */
static void table_at_the_most(void)
{
    int first[60], more[10];
    khdays_gpu_hd_set_most(4u * (64u * 4u + 6000u));
    CHECK(khdays_gpu_hd_open(device));
    for (int i = 0; i < 60; ++i) {
        first[i] = add(8, 8, KHDAYS_REPLACEMENT_ON_DEMAND); /* 85 words each */
    }
    CHECK(sync_drawn(first, 60));
    CHECK(on_card(first, 60) == 60);
    for (int i = 0; i < 10; ++i) {
        more[i] = add(8, 8, KHDAYS_REPLACEMENT_ON_DEMAND);
    }
    CHECK(sync_drawn(more, 10)); /* the table grows: room taken from the top's pictures */
    check_all("table grown at the most");
    CHECK(sync_drawn(more, 10));
    CHECK(on_card(more, 10) == 10);
    check_all("drawn again");
    khdays_gpu_hd_close();
    khdays_gpu_hd_set_most(0);
    forget_all();
}

/* An atlas picture (KHDAYS_REPLACEMENT_ATLAS): `levels` levels of w x h in `format`, its own blocks or `share`'s
 * (a variant of the same page), `key` its alpha test's. */
static KhdaysTextureBlocks *kept_blocks[16];
static int nkept;

static int add_atlas(uint32_t format, int w, int h, int levels, uint32_t key, const KhdaysTextureBlocks *share)
{
    const KhdaysTextureBlocks *b = share;
    if (b == NULL) {
        KhdaysTextureBlocks *made = (KhdaysTextureBlocks *)calloc(1, sizeof(*made));
        uint32_t *offsets = (uint32_t *)calloc((size_t)levels + 1u, sizeof(uint32_t));
        uint32_t at = 0;
        for (int l = 0; l < levels; ++l) {
            const uint32_t lw = (uint32_t)(w >> l > 0 ? w >> l : 1), lh = (uint32_t)(h >> l > 0 ? h >> l : 1);
            offsets[l] = at;
            at += format == KHDAYS_BLOCKS_BC3 ? (lw + 3u) / 4u * ((lh + 3u) / 4u) * 16u : lw * lh * 4u;
        }
        offsets[levels] = at;
        made->format = format;
        made->width = w;
        made->height = h;
        made->levels = levels;
        made->data = (const uint8_t *)calloc(at, 1);
        made->offsets = offsets;
        kept_blocks[nkept++] = made;
        b = made;
    }
    if (npictures == room) {
        room = room ? room * 2 : 64;
        pictures = (KhdaysTextureReplacement *)realloc(pictures, (size_t)room * sizeof(*pictures));
    }
    memset(&pictures[npictures], 0, sizeof(pictures[npictures]));
    pictures[npictures].width = w;
    pictures[npictures].height = h;
    pictures[npictures].info = KHDAYS_REPLACEMENT_ATLAS | KHDAYS_REPLACEMENT_ON_DEMAND | KHDAYS_REPLACEMENT_KH2;
    pictures[npictures].blocks = b;
    pictures[npictures].key = key;
    return npictures++;
}

/* The atlas knows a page by its pictures' address for the whole run, as the game's are never freed
 * (textures.c): so the pictures are kept to the end, never one at a freed one's address (its old page) */
static KhdaysTextureBlocks *retired_blocks[64];
static int nretired;

static void forget_atlas(void)
{
    for (int i = 0; i < nkept && nretired < (int)(sizeof(retired_blocks) / sizeof(*retired_blocks)); ++i)
        retired_blocks[nretired++] = kept_blocks[i];
    nkept = 0;
    forget_all();
}

static uint32_t side_of(int v)
{
    uint32_t s = 16;
    while (s < (uint32_t)v)
        s *= 2;
    return s;
}

/* Level `level` of `layer` of BC3 array's first 16-byte block, read back from the card. */
static int first_block(SDL_GPUTexture *t, uint32_t layer, uint32_t level, uint8_t out[16])
{
    SDL_GPUTransferBufferCreateInfo info;
    SDL_GPUTransferBuffer *back;
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUCopyPass *copy;
    SDL_GPUTextureRegion from;
    SDL_GPUTextureTransferInfo to;
    SDL_GPUFence *fence;
    const uint8_t *mapped;
    SDL_zero(info);
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = 256;
    back = SDL_CreateGPUTransferBuffer(device, &info);
    cmd = SDL_AcquireGPUCommandBuffer(device);
    if (back == NULL || cmd == NULL)
        return 0;
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_zero(from);
    from.texture = t;
    from.mip_level = level;
    from.layer = layer;
    from.w = 4;
    from.h = 4;
    from.d = 1;
    SDL_zero(to);
    to.transfer_buffer = back;
    SDL_DownloadFromGPUTexture(copy, &from, &to);
    SDL_EndGPUCopyPass(copy);
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (fence == NULL)
        return 0;
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    mapped = (const uint8_t *)SDL_MapGPUTransferBuffer(device, back, false);
    if (mapped != NULL)
        memcpy(out, mapped, 16);
    SDL_UnmapGPUTransferBuffer(device, back);
    SDL_ReleaseGPUTransferBuffer(device, back);
    return mapped != NULL;
}

/* The BC3 array grown past its first layers (a room's pictures loaded after another's): the pictures already on
 * the card copied over, the new ones in the new layers, every level of both. */
static void atlas_grown(void)
{
    enum { PAGES = 5 };
    int ids[PAGES];
    CHECK(khdays_gpu_hd_open(device));
    for (int i = 0; i < PAGES; ++i) {
        ids[i] = add_atlas(KHDAYS_BLOCKS_BC3, 2048, 2048, 10, 0, NULL);
        memset((void *)kept_blocks[nkept - 1]->data, 0x11 * (i + 1), kept_blocks[nkept - 1]->offsets[10]);
    }
    CHECK(sync_drawn(ids, 4));
    CHECK(sync_drawn(&ids[4], 1));
    CHECK(on_card(ids, PAGES) == PAGES);
    if (khdays_gpu_atlas_array(0) != NULL) {
        for (int i = 0; i < PAGES; ++i) {
            uint32_t *e = read_words((uint32_t)ids[i] * 4u, 4);
            const uint32_t layer = e[0] & 0xfffu;
            free(e);
            for (uint32_t level = 0; level < 10; level += 9) {
                uint8_t got[16] = {0};
                CHECK(first_block(khdays_gpu_atlas_array(0), layer, level, got));
                CHECK(got[0] == 0x11 * (i + 1) && got[15] == 0x11 * (i + 1));
            }
        }
    }
    khdays_gpu_hd_close();
    forget_atlas();
}

static void atlas_tall(void);

/* KH2's pictures in the atlas: placed when drawn, the variants of one page in the same place with their own keys,
 * its levels its file's (a BC3 one's while whole blocks), no two blocks over each other, and a full atlas keeping
 * the pictures drawn now, the others' entries the white texel. */
static void atlas_pages(void)
{
    int ids[5];
    uint32_t entries[5][4];
    CHECK(khdays_gpu_hd_open(device));
    ids[0] = add_atlas(KHDAYS_BLOCKS_BC3, 256, 128, 6, 128, NULL);
    ids[1] = add_atlas(KHDAYS_BLOCKS_BC3, 256, 128, 6, 64, pictures[ids[0]].blocks);
    ids[2] = add_atlas(KHDAYS_BLOCKS_RGBA8, 384, 1536, 1, 0, NULL);
    ids[3] = add_atlas(KHDAYS_BLOCKS_RGBA8, 16, 16, 1, 0, NULL);
    ids[4] = add_atlas(KHDAYS_BLOCKS_BC3, 12, 12, 3, 0, NULL); /* (12, then 6: one level of whole blocks) */
    CHECK(sync_drawn(ids, 5));
    CHECK(on_card(ids, 5) == 5);
    for (int i = 0; i < 5; ++i) {
        uint32_t *e = read_words((uint32_t)ids[i] * 4u, 4);
        memcpy(entries[i], e, sizeof(entries[i]));
        free(e);
        CHECK((entries[i][3] & 0x100u) != 0 && entries[i][1] == (uint32_t)pictures[ids[i]].width &&
              entries[i][2] == (uint32_t)pictures[ids[i]].height &&
              (entries[i][3] >> 16 & 0x1ffu) == pictures[ids[i]].key);
    }
    CHECK(entries[0][0] == entries[1][0]);
    CHECK((entries[0][3] >> 9 & 15u) == 5 && (entries[2][3] >> 9 & 15u) == 0 && (entries[4][3] >> 9 & 15u) == 0);
    CHECK(entries[0][0] >> 26 == 0 && entries[2][0] >> 26 == 1 && entries[3][0] >> 26 == 1);
    for (int i = 0; i < 5; ++i) {
        for (int j = i + 1; j < 5; ++j) {
            const uint32_t a = entries[i][0], b = entries[j][0];
            const uint32_t ax = (a >> 12 & 127u) * 16u, ay = (a >> 19 & 127u) * 16u;
            const uint32_t bx = (b >> 12 & 127u) * 16u, by = (b >> 19 & 127u) * 16u;
            const int apart =
                (a >> 26) != (b >> 26) || (a & 0xfffu) != (b & 0xfffu) || ax + side_of(pictures[ids[i]].width) <= bx ||
                bx + side_of(pictures[ids[j]].width) <= ax || ay + side_of(pictures[ids[i]].height) <= by ||
                by + side_of(pictures[ids[j]].height) <= ay;
            CHECK(a == b ? i == 0 && j == 1 : apart);
            CHECK(ax % side_of(pictures[ids[i]].width) == 0 && ay % side_of(pictures[ids[i]].height) == 0);
        }
    }
    CHECK(sync_drawn(NULL, 0));
    CHECK(on_card(ids, 5) == 5); /* (kept while there is room) */
    khdays_gpu_hd_close();
    forget_atlas();

    /* full: one RGBA layer, two pictures of a whole layer each */
    khdays_gpu_atlas_set_most_layers(1);
    CHECK(khdays_gpu_hd_open(device));
    ids[0] = add_atlas(KHDAYS_BLOCKS_RGBA8, 2048, 2048, 1, 0, NULL);
    ids[1] = add_atlas(KHDAYS_BLOCKS_RGBA8, 2048, 2048, 1, 0, NULL);
    {
        const uint32_t moves = khdays_gpu_atlas_moves();
        CHECK(sync_drawn(&ids[0], 1));
        CHECK(khdays_gpu_hd_on_card((uint32_t)ids[0]) && !khdays_gpu_hd_on_card((uint32_t)ids[1]));
        CHECK(sync_drawn(&ids[1], 1));
        CHECK(!khdays_gpu_hd_on_card((uint32_t)ids[0]) && khdays_gpu_hd_on_card((uint32_t)ids[1]));
        CHECK(khdays_gpu_atlas_moves() == moves + 1);
        {
            uint32_t *e = read_words((uint32_t)ids[0] * 4u, 4);
            CHECK(e[1] == 1 && e[2] == 1 && (e[3] & 0x100u) == 0); /* the white texel */
            free(e);
        }
    }
    khdays_gpu_hd_close();
    khdays_gpu_atlas_set_most_layers(0);
    forget_atlas();
    atlas_grown();
    atlas_tall();
}

/* A tall narrow picture whose free block is wider than it at its own height: the block halved across only, so a
 * picture placed after it is not over its lower half (tt04's door, 64 x 256, drawn as another's) */
static void atlas_tall(void)
{
    int ids[2];
    uint32_t at[2];
    CHECK(khdays_gpu_hd_open(device));
    ids[0] = add_atlas(KHDAYS_BLOCKS_RGBA8, 128, 2048, 1, 0, NULL);
    ids[1] = add_atlas(KHDAYS_BLOCKS_RGBA8, 1024, 1024, 1, 0, NULL);
    CHECK(sync_drawn(ids, 2));
    CHECK(on_card(ids, 2) == 2);
    for (int i = 0; i < 2; ++i) {
        uint32_t *e = read_words((uint32_t)ids[i] * 4u, 4);
        at[i] = e[0];
        free(e);
    }
    {
        const uint32_t ax = (at[0] >> 12 & 127u) * 16u, ay = (at[0] >> 19 & 127u) * 16u;
        const uint32_t bx = (at[1] >> 12 & 127u) * 16u, by = (at[1] >> 19 & 127u) * 16u;
        CHECK((at[0] & 0xfffu) != (at[1] & 0xfffu) || ax + 128u <= bx || bx + 1024u <= ax || ay + 2048u <= by ||
              by + 1024u <= ay);
    }
    khdays_gpu_hd_close();
    forget_atlas();
}

int main(void)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return 77;
    }
    device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL,
                                 true, NULL);
    if (device == NULL) {
        fprintf(stderr, "no graphics card: %s\n", SDL_GetError());
        SDL_Quit();
        return 77;
    }
    growth_keeps();
    come_and_go();
    table_at_the_most();
    atlas_pages();
    SDL_DestroyGPUDevice(device);
    SDL_Quit();
    free(pictures);
    if (failures != 0) {
        fprintf(stderr, "%d checks failed\n", failures);
        return 1;
    }
    printf("HD pictures on the card: all checks passed\n");
    return 0;
}
