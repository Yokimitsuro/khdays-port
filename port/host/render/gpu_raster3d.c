/* Engine A's screen at N x, drawn by the graphics card (gpu_raster3d.h): each frame uploads the
 * polygons, the composition records and the changed texture pages; the card's own rasterizer draws the
 * 3D (gpu_native3d.c), raster3d.hlsl the native sequences after it (or all of it, KHDAYS_3D=compute,
 * from a per-tile index of the polygons), compose.hlsl makes the screen. In widescreen the HUD's polygons
 * move to the sides as the 2D's pieces do (docs/RENDERING.md, "On the graphics card"). */
#include "gpu_raster3d.h"
#include "../../runtime/core/phases.h"
#include "gpu_hd.h"
#include "gpu_atlas.h"
#include "../../gfx/character_shadow.h"
#include "generated/shadow_mask_cs.h"
#include "generated/shadow_blur_cs.h"
#include "gpu_native3d.h"
#include "../../runtime/display/frame_package.h"
#include "../../runtime/mods/textures.h"
#include "../../ui/composition.h"
#include "generated/compose_cs.h"
#include "generated/fxaa3d_cs.h"
#include "generated/trail3d_cs.h"
#include "generated/glow3d_cs.h"
#include "generated/flare3d_cs.h"
#include "generated/previous3d_cs.h"
#include "generated/raster3d_cs.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define TILE 8                           /* a tile's side, in DS pixels */
#define MAX_COLUMNS (3 * KHDAYS_FRAME_W) /* the widest picture (see gpu_present.c) */
#define MAX_TILES_X (MAX_COLUMNS / TILE)
#define TILES_Y (KHDAYS_FRAME_H / TILE)
#define MAX_TILES (MAX_TILES_X * TILES_Y)
#define TEX_PAGES (KHDAYS_FRAME_TEX_BYTES / KHDAYS_FRAME_VRAM_PAGE)
#define TEXPAL_PAGES (KHDAYS_FRAME_TEXPAL_BYTES / KHDAYS_FRAME_VRAM_PAGE)
#define VRAM_PAGES (TEX_PAGES + TEXPAL_PAGES)
#define VRAM_BYTES (KHDAYS_FRAME_TEX_BYTES + KHDAYS_FRAME_TEXPAL_BYTES)
#define RECORD_BYTES (KHDAYS_GPU2D_MAX_COLUMNS * KHDAYS_FRAME_H * sizeof(KhdaysGpu2dComposition))

/* The shaders' constant buffers, register for register. */
typedef struct RasterParams {
    uint32_t scale, width, height, disp3dcnt, swap_params, tiles_x, tiles_y, alpha_ref;
    uint32_t clear_color, clear_depth, smooth;
    int32_t origin_x;
    uint32_t fine, npolys, nverts, entries; /* how much was uploaded: the shader stays within it */
    uint32_t resume;                        /* start from the targets (the native 3D drew before) */
    uint32_t kh2_far; /* a KH2 map drawn: its far depth by distance (shaders/g3d_polygon.hlsli polygon_depth) */
    uint32_t unused1, unused2;
    uint32_t toon[16];
    float kh2_fog[8];
    float kh2_spot[4];
} RasterParams;

typedef struct FxaaParams {
    uint32_t width, height, fine, unused;
} FxaaParams;

typedef struct GlowParams {
    uint32_t width, height, qwidth, qheight, mode, fine, axis, unused;
    float at, from, to, unused2;
} GlowParams;

typedef struct TrailParams {
    uint32_t width, height, fine, first;
    float alpha, size_x, size_y, angle;
} TrailParams;

typedef struct ComposeParams {
    uint32_t scale, width, height, disp3dcnt, swap_params, clear_color, clear_depth, fog_color;
    uint32_t fog_offset, eva, evb, evy, master_bright, bg0_hofs;
    int32_t origin_x;
    uint32_t backdrop;       /* the backdrop colour, with BLDCNT in the top 16 bits */
    int32_t record_origin;   /* the DS column where the records start */
    uint32_t record_columns; /* how many columns the records have */
    uint32_t unused0, unused1;
    uint32_t edge_colors[4];
    uint32_t fog_table[8];
} ComposeParams;

static SDL_GPUDevice *device;
static SDL_GPUComputePipeline *shadow_raster, *shadow_blur;
static SDL_GPUBuffer *shadow_raw, *shadow_soft, *shadow_tiles;
static SDL_GPUTransferBuffer *shadow_upload;
static uint32_t shadow_tile_capacity;
static uint32_t *shadow_index;
static uint32_t shadow_index_capacity;
static uint32_t shadow_masks;   /* the masks shadow_raw and shadow_soft hold, grown to the most a list has had */
static uint32_t *shadow_counts; /* prepare_shadows' entries per tile of each mask, then where each goes */
static uint32_t shadow_cells_capacity;
static int shadows_off;   /* their pipelines could not be made: the native shadows stay */
static int shadows_ready; /* this list's mask can be drawn; if not, its native shadows stay and no receiver is drawn */
static uint32_t shadow_groups, shadow_bytes, shadow_entries; /* prepare_shadows' for draw_shadows */

static SDL_GPUComputePipeline *raster, *compose;
static SDL_GPUComputePipeline *fxaa; /* the antialiasing's pass (fxaa3d.hlsl); NULL: the card could not make it */
static SDL_GPUTexture *fxaa_out;     /* its output, as large as the colour target */
static int fxaa_width, fxaa_height;
static int fxaa_on; /* khdays_raster3d_set_fxaa */
/* A KH2 enemy's screen trail (trail3d.hlsl; the package's `trail`): its pass, NULL when the card could not make it;
 * the trail so far and the one made from it, as large as the colour target; whether one was made last, and when */
static SDL_GPUComputePipeline *trail;
static SDL_GPUTexture *trail_tex[2];
static int trail_width, trail_height, trail_which, trail_had;
static Uint64 trail_ns;
/* KH2's glow (glow3d.hlsl; the package's `kh2_glow`): its pass, NULL when the card could not make it, and the two
 * targets a quarter of the colour's size its blur goes between */
static SDL_GPUComputePipeline *glow;
/* KH2's lens flare tests (flare3d.hlsl, gfx/g3d.h KhdaysG3dFlare): the pass (NULL: the card could not make it; the
 * flares then tested on the CPU), its counts, their downloads in flight (a fence each, collected when it has passed)
 * and the answers by key, the game's thread reading them (khdays_host_flare_seen) */
static SDL_GPUComputePipeline *flare;
static SDL_GPUBuffer *flare_counts;
typedef struct FlareDownload {
    SDL_GPUTransferBuffer *buffer;
    SDL_GPUFence *fence;
    int collected; /* read: its fence released at the next collect (see collect_flares) */
    int count;
    uint32_t keys[KHDAYS_G3D_FLARES];
} FlareDownload;
static FlareDownload flare_downloads[3];
static FlareDownload *flare_pending; /* recorded in the frame's commands, its fence not yet taken */
typedef struct FlareAnswer {
    uint32_t key;
    float seen;
    int used;
} FlareAnswer;
static FlareAnswer flare_answers[32];
static unsigned flare_answer_next;
static SDL_Mutex *flare_lock;
static int open_flares(void);
static void close_flares(void);
static SDL_GPUTexture *glow_tex[2];
static int glow_width, glow_height;
static SDL_GPUBuffer *polys, *verts, *tiles, *vram, *records, *sequences;
/* The 3D drawn the list before, for KH2's screen distortions (gfx/g3d.h KHDAYS_G3D_EFFECT_SCREEN): kept by
 * previous3d.hlsl, a texel a word, only after a list that has them; `previous_none` bound while there is none. It
 * is the list before's when `previous_list` is the count of lists drawn but one (the HUD's own pass not counted). */
static SDL_GPUComputePipeline *keep_previous; /* NULL: the card could not make it (no distortions drawn) */
static SDL_GPUBuffer *previous3d, *previous_none;
static int previous_w, previous_h;
static uint32_t lists_drawn, previous_list;
static uint32_t polys_capacity, verts_capacity; /* entries in `polys` and `verts`: the most any list has had */
static int fine;                                /* draw the 3D in 8 bits per channel (khdays_raster3d_set_fine) */
static int native;                              /* the card's rasterizer draws the 3D (gpu_native3d.c) */
static int native_ready;                        /* gpu_native3d.c is open */
static uint32_t tiles_capacity;                 /* entries in `tiles` */
static SDL_GPUTransferBuffer *upload;
static uint32_t upload_size;
static uint32_t vram_version[VRAM_PAGES]; /* the change counts of the card's copy */
static int vram_valid;
static SDL_GPUTexture *color3d, *attr3d, *screen;
static SDL_GPUTextureUsageFlags target_usage;
static int target_scale, target_columns;
static SDL_Texture *wrapped;
static SDL_Renderer *wrapped_for;
/* The HUD apart (khdays_raster3d_set_hud_apart): the other size's targets kept aside, which is drawing now, and
 * the HUD's picture of this frame (among the two sizes' targets while it is valid). */
static SDL_GPUTexture *spare_color3d, *spare_attr3d, *spare_screen;
static int spare_scale, spare_columns;
static SDL_Texture *spare_wrapped;
static SDL_Renderer *spare_wrapped_for;
static int hud_apart, drawing_hud;
/* KH2's glow with the HUD drawn after it, as KH2 draws its HUD (dk::Camera::createSingleCameraTask: dk::Glow::Task at
 * 65000, the HUD later): 1 the list's world drawn and the glow laid over it, 2 its HUD's polygons drawn over that; 0
 * the list drawn whole */
static int glow_phase;
static SDL_GPUTexture *hud_color3d, *hud_attr3d;
static int hud_columns;
static uint32_t *tile_list;
static uint32_t tile_list_capacity;
/* Work space that grows with the lists: the vertices with the HUD moved, the
 * boxes and groups of the HUD's polygons, and each polygon's tiles. */
static KhdaysG3dVertex *moved;
static int *hud_index, *hud_group;
static float *hud_x0, *hud_x1, *hud_y0, *hud_y1;
static uint8_t (*box)[4];
static int32_t scratch_polys, scratch_verts;

static int scratch_for(const KhdaysG3dList *list)
{
    if (list->npolys > scratch_polys) {
        const int32_t n = list->npolys * 2;
        int *a = (int *)SDL_realloc(hud_index, sizeof(int) * (size_t)n);
        int *b = a != NULL ? (int *)SDL_realloc(hud_group, sizeof(int) * (size_t)n) : NULL;
        float *c = b != NULL ? (float *)SDL_realloc(hud_x0, sizeof(float) * (size_t)n * 4) : NULL;
        uint8_t(*d)[4] = c != NULL ? (uint8_t(*)[4])SDL_realloc(box, sizeof(box[0]) * (size_t)n) : NULL;
        if (a != NULL)
            hud_index = a;
        if (b != NULL)
            hud_group = b;
        if (c != NULL)
            hud_x0 = c;
        if (d != NULL)
            box = d;
        if (d == NULL) {
            return 0;
        }
        hud_x1 = hud_x0 + n;
        hud_y0 = hud_x0 + 2 * n;
        hud_y1 = hud_x0 + 3 * n;
        scratch_polys = n;
    }
    if (list->nverts > scratch_verts) {
        const int32_t n = list->nverts * 2;
        KhdaysG3dVertex *v = (KhdaysG3dVertex *)SDL_realloc(moved, sizeof(KhdaysG3dVertex) * (size_t)n);
        if (v == NULL) {
            return 0;
        }
        moved = v;
        scratch_verts = n;
    }
    return 1;
}

static SDL_GPUComputePipeline *make_pipeline(const unsigned char *dxil, unsigned dxil_size, const unsigned char *spirv,
                                             unsigned spirv_size, const unsigned char *msl, unsigned msl_size,
                                             const char *entry, Uint32 ro_textures, Uint32 ro_buffers,
                                             Uint32 rw_textures, Uint32 rw_buffers, Uint32 samplers)
{
    SDL_GPUComputePipelineCreateInfo info;
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    SDL_zero(info);
    if (formats & SDL_GPU_SHADERFORMAT_DXIL) {
        info.code = dxil;
        info.code_size = dxil_size;
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
    } else if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.code = spirv;
        info.code_size = spirv_size;
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    } else if (formats & SDL_GPU_SHADERFORMAT_MSL) {
        info.code = msl;
        info.code_size = msl_size - 1; /* the text without its final zero */
        info.format = SDL_GPU_SHADERFORMAT_MSL;
    } else {
        SDL_SetError("the device takes none of the shader formats this build carries");
        return NULL;
    }
    info.entrypoint = entry;
    info.num_samplers = samplers;
    info.num_readonly_storage_textures = ro_textures;
    info.num_readonly_storage_buffers = ro_buffers;
    info.num_readwrite_storage_textures = rw_textures;
    info.num_uniform_buffers = 1;
    info.num_readwrite_storage_buffers = rw_buffers;
    info.threadcount_x = 8;
    info.threadcount_y = 8;
    info.threadcount_z = 1;
    return SDL_CreateGPUComputePipeline(device, &info);
}

static SDL_GPUBuffer *make_buffer(Uint32 size)
{
    SDL_GPUBufferCreateInfo info;
    SDL_zero(info);
    /* (written by native3d_finish.hlsl too: the polygons and vertices of a KH2 map's batches) */
    info.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ |
                 SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE;
    info.size = size;
    return SDL_CreateGPUBuffer(device, &info);
}

/* Whether the list has a KH2 map's polygon or sky (KHDAYS_G3D_KH2_MAP, KHDAYS_G3D_SKY_DISTANCE): then a pixel past
 * z / w 0.999 takes its depth by its distance (shaders/g3d_polygon.hlsli polygon_depth) */
static int has_kh2_map(const KhdaysG3dList *list)
{
    for (int i = 0; i < list->npolys; ++i) {
        if (KHDAYS_G3D_IS_KH2_MAP(list->polys[i].flags)) {
            return 1;
        }
    }
    return 0;
}

/* Whether the list has a screen distortion's polygon (KHDAYS_G3D_EFFECT_SCREEN) */
static int has_screen_effect(const KhdaysG3dList *list)
{
    const int32_t both = KHDAYS_G3D_EFFECT | KHDAYS_G3D_EFFECT_SCREEN;
    for (int i = 0; i < list->npolys; ++i) {
        if ((list->polys[i].flags & both) == both) {
            return 1;
        }
    }
    return 0;
}

/* The 3D just drawn (color3d, finished: before the antialiasing) kept for the next list's distortions. The buffer is
 * cycled, so what this list's distortions read earlier in the command buffer stays the list before's. */
static void keep_picture(SDL_GPUCommandBuffer *cmd, int w, int h)
{
    struct {
        uint32_t width, height, unused0, unused1;
    } kp = {(uint32_t)w, (uint32_t)h, 0u, 0u};
    SDL_GPUStorageTextureReadWriteBinding in;
    SDL_GPUStorageBufferReadWriteBinding out;
    SDL_GPUComputePass *pass;
    if (keep_previous == NULL) {
        return;
    }
    if (previous3d == NULL || previous_w != w || previous_h != h) {
        if (previous3d != NULL) {
            SDL_ReleaseGPUBuffer(device, previous3d);
        }
        previous3d = make_buffer((Uint32)w * (Uint32)h * 4u);
        previous_w = previous3d != NULL ? w : 0;
        previous_h = previous3d != NULL ? h : 0;
        if (previous3d == NULL) {
            fprintf(stderr, "host: no room for the 3D's copy at %dx%d (%s): KH2's screen distortions not drawn\n", w, h,
                    SDL_GetError());
            return;
        }
    }
    SDL_zero(in);
    in.texture = color3d; /* read only here */
    SDL_zero(out);
    out.buffer = previous3d;
    out.cycle = true;
    pass = SDL_BeginGPUComputePass(cmd, &in, 1, &out, 1);
    SDL_BindGPUComputePipeline(pass, keep_previous);
    SDL_PushGPUComputeUniformData(cmd, 0, &kp, sizeof(kp));
    SDL_DispatchGPUCompute(pass, (Uint32)(w + 7) / 8, (Uint32)(h + 7) / 8, 1);
    SDL_EndGPUComputePass(pass);
    previous_list = lists_drawn;
}

/* Room for `n` shadow masks (KHDAYS_SHADOW_MASK squared, 4 bytes a texel) in shadow_raw and shadow_soft, grown as a
 * list has more casters: the new ones made before the old go, so the raster always has a mask to bind. 0: no memory
 * for them (this list's casters keep their native shadows). */
static int shadow_masks_for(uint32_t n)
{
    if (n <= shadow_masks && shadow_soft != NULL)
        return 1;
    uint32_t want = shadow_masks ? shadow_masks : 1;
    while (want < n)
        want *= 2;
    const uint64_t bytes = (uint64_t)want * KHDAYS_SHADOW_MASK * KHDAYS_SHADOW_MASK * 4u;
    if (bytes > UINT32_MAX) {
        SDL_SetError("%u character shadows' masks do not fit one buffer", n);
        return 0;
    }
    SDL_GPUBufferCreateInfo info = {0};
    /* (the native 3D's pixel shaders read them too: khdays_native3d_draw) */
    info.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE |
                 SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
    info.size = (Uint32)bytes;
    SDL_GPUBuffer *raw = SDL_CreateGPUBuffer(device, &info);
    SDL_GPUBuffer *soft = raw != NULL ? SDL_CreateGPUBuffer(device, &info) : NULL;
    if (raw == NULL || soft == NULL) {
        if (raw != NULL)
            SDL_ReleaseGPUBuffer(device, raw);
        return 0;
    }
    if (shadow_raw != NULL)
        SDL_ReleaseGPUBuffer(device, shadow_raw);
    if (shadow_soft != NULL)
        SDL_ReleaseGPUBuffer(device, shadow_soft);
    shadow_raw = raw;
    shadow_soft = soft;
    shadow_masks = want;
    return 1;
}

int khdays_raster3d_open(SDL_GPUDevice *d)
{
    device = d;
    raster = make_pipeline(raster3d_cs_dxil, raster3d_cs_dxil_size, raster3d_cs_spirv, raster3d_cs_spirv_size,
                           raster3d_cs_msl, raster3d_cs_msl_size, RASTER3D_CS_ENTRY, 0, 8, 2, 0, KHDAYS_ATLAS_BINDINGS);
    compose = make_pipeline(compose_cs_dxil, compose_cs_dxil_size, compose_cs_spirv, compose_cs_spirv_size,
                            compose_cs_msl, compose_cs_msl_size, COMPOSE_CS_ENTRY, 0, 1, 3, 0, 0);
    /* the character shadows' (an enhancement): without them the 3D still draws, with the native shadows */
    shadow_raster =
        make_pipeline(shadow_mask_cs_dxil, shadow_mask_cs_dxil_size, shadow_mask_cs_spirv, shadow_mask_cs_spirv_size,
                      shadow_mask_cs_msl, shadow_mask_cs_msl_size, SHADOW_MASK_CS_ENTRY, 0, 5, 0, 1, 0);
    shadow_blur =
        make_pipeline(shadow_blur_cs_dxil, shadow_blur_cs_dxil_size, shadow_blur_cs_spirv, shadow_blur_cs_spirv_size,
                      shadow_blur_cs_msl, shadow_blur_cs_msl_size, SHADOW_BLUR_CS_ENTRY, 0, 2, 0, 1, 0);
    shadows_off = shadow_raster == NULL || shadow_blur == NULL || !shadow_masks_for(1);
    if (shadows_off) {
        fprintf(stderr, "host: the enhanced character shadows cannot be drawn on this graphics card (%s)\n",
                SDL_GetError());
    }
    polys_capacity = KHDAYS_G3D_DS_POLYS;
    verts_capacity = KHDAYS_G3D_DS_VERTS;
    polys = make_buffer(polys_capacity * (Uint32)sizeof(KhdaysG3dPolygon));
    verts = make_buffer(verts_capacity * (Uint32)sizeof(KhdaysG3dVertex));
    vram = make_buffer(VRAM_BYTES);
    records = make_buffer((Uint32)RECORD_BYTES);
    sequences = make_buffer((Uint32)sizeof(((KhdaysFramePackage *)0)->sequence3d_images));
    tiles_capacity = 1u << 18;
    tiles = make_buffer(tiles_capacity * 4u);
    previous_none = make_buffer(16u);
    vram_valid = 0;
    target_usage = SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE;
    /* The following compose pass reads the raster color and attributes. */
    if (SDL_strcmp(SDL_GetGPUDeviceDriver(device), "metal") == 0)
        target_usage |= SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ;
    if (SDL_GPUTextureSupportsFormat(device, SDL_GPU_TEXTUREFORMAT_R32_UINT, SDL_GPU_TEXTURETYPE_2D,
                                     SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE)) {
        target_usage |= SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE;
    }
    if (raster == NULL || compose == NULL || polys == NULL || verts == NULL || vram == NULL || records == NULL ||
        tiles == NULL || sequences == NULL || previous_none == NULL || (shadow_soft == NULL && !shadow_masks_for(1)) ||
        !khdays_gpu_hd_open(device)) {
        char why[256];
        SDL_strlcpy(why, SDL_GetError(), sizeof(why));
        khdays_raster3d_close();
        SDL_SetError("%s", why);
        return 0;
    }
    /* KH2's screen distortions' copy of the 3D: without it they are not drawn */
    keep_previous =
        make_pipeline(previous3d_cs_dxil, previous3d_cs_dxil_size, previous3d_cs_spirv, previous3d_cs_spirv_size,
                      previous3d_cs_msl, previous3d_cs_msl_size, PREVIOUS3D_CS_ENTRY, 0, 0, 1, 1, 0);
    if (keep_previous == NULL) {
        fprintf(stderr, "host: the 3D's copy cannot be made (%s): KH2's screen distortions not drawn\n",
                SDL_GetError());
    }
    fxaa = make_pipeline(fxaa3d_cs_dxil, fxaa3d_cs_dxil_size, fxaa3d_cs_spirv, fxaa3d_cs_spirv_size, fxaa3d_cs_msl,
                         fxaa3d_cs_msl_size, FXAA3D_CS_ENTRY, 0, 0, 2, 0, 0);
    if (fxaa == NULL) {
        fprintf(stderr, "host: the antialiasing's pass cannot be made (%s): drawn without it\n", SDL_GetError());
    }
    trail = make_pipeline(trail3d_cs_dxil, trail3d_cs_dxil_size, trail3d_cs_spirv, trail3d_cs_spirv_size,
                          trail3d_cs_msl, trail3d_cs_msl_size, TRAIL3D_CS_ENTRY, 0, 0, 3, 0, 0);
    if (trail == NULL) {
        fprintf(stderr, "host: the screen trail's pass cannot be made (%s): drawn without it\n", SDL_GetError());
    }
    glow = make_pipeline(glow3d_cs_dxil, glow3d_cs_dxil_size, glow3d_cs_spirv, glow3d_cs_spirv_size, glow3d_cs_msl,
                         glow3d_cs_msl_size, GLOW3D_CS_ENTRY, 0, 0, 3, 0, 0);
    if (glow == NULL) {
        fprintf(stderr, "host: KH2's glow's pass cannot be made (%s): drawn without it\n", SDL_GetError());
    }
    if (!open_flares()) {
        fprintf(stderr, "host: KH2's lens flare test cannot be made on the card (%s): tested on the CPU\n",
                SDL_GetError());
        close_flares();
    }
    native_ready = khdays_native3d_open(device);
    if (!native_ready) {
        fprintf(stderr, "host: the card's rasterizer cannot draw the 3D (%s): raster3d.hlsl draws it\n",
                SDL_GetError());
    }
    /* KHDAYS_3D=compute: raster3d.hlsl draws all the 3D, as before the native renderer */
    native = native_ready && (SDL_getenv("KHDAYS_3D") == NULL || SDL_strcmp(SDL_getenv("KHDAYS_3D"), "compute") != 0);
    return 1;
}

static void drop_targets(void)
{
    if (hud_color3d != NULL && hud_color3d == color3d) {
        hud_color3d = hud_attr3d = NULL;
    }
    if (wrapped != NULL) {
        SDL_DestroyTexture(wrapped);
        wrapped = NULL;
    }
    wrapped_for = NULL;
    if (color3d != NULL)
        SDL_ReleaseGPUTexture(device, color3d);
    if (attr3d != NULL)
        SDL_ReleaseGPUTexture(device, attr3d);
    if (screen != NULL)
        SDL_ReleaseGPUTexture(device, screen);
    color3d = attr3d = screen = NULL;
    target_scale = target_columns = 0;
}

#define SWAP(type, a, b)                                                                                               \
    do {                                                                                                               \
        type swapped_ = (a);                                                                                           \
        (a) = (b);                                                                                                     \
        (b) = swapped_;                                                                                                \
    } while (0)

static void swap_spare(void)
{
    SWAP(SDL_GPUTexture *, color3d, spare_color3d);
    SWAP(SDL_GPUTexture *, attr3d, spare_attr3d);
    SWAP(SDL_GPUTexture *, screen, spare_screen);
    SWAP(int, target_scale, spare_scale);
    SWAP(int, target_columns, spare_columns);
    SWAP(SDL_Texture *, wrapped, spare_wrapped);
    SWAP(SDL_Renderer *, wrapped_for, spare_wrapped_for);
}

static void drop_spare(void)
{
    swap_spare();
    drop_targets();
    swap_spare();
}

void khdays_raster3d_close(void)
{
    if (device == NULL) {
        return;
    }
    drop_targets();
    if (shadow_raster)
        SDL_ReleaseGPUComputePipeline(device, shadow_raster);
    if (shadow_blur)
        SDL_ReleaseGPUComputePipeline(device, shadow_blur);
    if (shadow_raw)
        SDL_ReleaseGPUBuffer(device, shadow_raw);
    if (shadow_soft)
        SDL_ReleaseGPUBuffer(device, shadow_soft);
    if (shadow_tiles)
        SDL_ReleaseGPUBuffer(device, shadow_tiles);
    if (shadow_upload)
        SDL_ReleaseGPUTransferBuffer(device, shadow_upload);
    shadow_raster = shadow_blur = NULL;
    shadow_raw = shadow_soft = shadow_tiles = NULL;
    shadow_upload = NULL;
    shadow_tile_capacity = 0;
    shadow_masks = 0;
    SDL_free(shadow_index);
    shadow_index = NULL;
    shadow_index_capacity = 0;
    SDL_free(shadow_counts);
    shadow_counts = NULL;
    shadow_cells_capacity = 0;
    drop_spare();
    khdays_native3d_close();
    native = native_ready = 0;
    if (raster != NULL)
        SDL_ReleaseGPUComputePipeline(device, raster);
    if (compose != NULL)
        SDL_ReleaseGPUComputePipeline(device, compose);
    if (fxaa != NULL)
        SDL_ReleaseGPUComputePipeline(device, fxaa);
    if (keep_previous != NULL)
        SDL_ReleaseGPUComputePipeline(device, keep_previous);
    if (previous3d != NULL)
        SDL_ReleaseGPUBuffer(device, previous3d);
    if (previous_none != NULL)
        SDL_ReleaseGPUBuffer(device, previous_none);
    keep_previous = NULL;
    previous3d = previous_none = NULL;
    previous_w = previous_h = 0;
    if (fxaa_out != NULL)
        SDL_ReleaseGPUTexture(device, fxaa_out);
    fxaa = NULL;
    fxaa_out = NULL;
    fxaa_width = fxaa_height = 0;
    if (trail != NULL)
        SDL_ReleaseGPUComputePipeline(device, trail);
    if (glow != NULL)
        SDL_ReleaseGPUComputePipeline(device, glow);
    glow = NULL;
    close_flares();
    for (int k = 0; k < 2; ++k) {
        if (glow_tex[k] != NULL)
            SDL_ReleaseGPUTexture(device, glow_tex[k]);
        glow_tex[k] = NULL;
    }
    glow_width = glow_height = 0;
    for (int k = 0; k < 2; ++k) {
        if (trail_tex[k] != NULL)
            SDL_ReleaseGPUTexture(device, trail_tex[k]);
        trail_tex[k] = NULL;
    }
    trail = NULL;
    trail_width = trail_height = trail_had = 0;
    if (polys != NULL)
        SDL_ReleaseGPUBuffer(device, polys);
    if (verts != NULL)
        SDL_ReleaseGPUBuffer(device, verts);
    khdays_gpu_hd_close();
    if (tiles != NULL)
        SDL_ReleaseGPUBuffer(device, tiles);
    if (vram != NULL)
        SDL_ReleaseGPUBuffer(device, vram);
    if (records != NULL)
        SDL_ReleaseGPUBuffer(device, records);
    if (sequences != NULL)
        SDL_ReleaseGPUBuffer(device, sequences);
    if (upload != NULL)
        SDL_ReleaseGPUTransferBuffer(device, upload);
    raster = compose = NULL;
    polys = verts = tiles = vram = records = sequences = NULL;
    upload = NULL;
    upload_size = 0;
    SDL_free(tile_list);
    tile_list = NULL;
    tile_list_capacity = 0;
    SDL_free(moved);
    SDL_free(hud_index);
    SDL_free(hud_group);
    SDL_free(hud_x0);
    SDL_free(box);
    moved = NULL;
    hud_index = hud_group = NULL;
    hud_x0 = hud_x1 = hud_y0 = hud_y1 = NULL;
    box = NULL;
    scratch_polys = scratch_verts = 0;
    polys_capacity = verts_capacity = 0;
    device = NULL;
}

static SDL_GPUTexture *make_target(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int w, int h)
{
    SDL_GPUTextureCreateInfo info;
    SDL_zero(info);
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = usage;
    info.width = (Uint32)w;
    info.height = (Uint32)h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    return SDL_CreateGPUTexture(device, &info);
}

/* Makes sure the targets exist for `scale`, `columns` DS pixels wide. */
static int targets(int scale, int columns)
{
    const int w = columns * scale, h = KHDAYS_FRAME_H * scale;
    if (scale != target_scale || columns != target_columns) {
        if (hud_apart && spare_color3d != NULL && scale == spare_scale && columns == spare_columns) {
            swap_spare(); /* the other size drawn this frame */
            return 1;
        }
        if (hud_apart && color3d != NULL) {
            drop_spare(); /* the size drawn last kept aside, the one before it let go */
            swap_spare();
        }
        drop_targets();
        color3d = make_target(SDL_GPU_TEXTUREFORMAT_R32_UINT, target_usage, w, h);
        attr3d = make_target(SDL_GPU_TEXTUREFORMAT_R32_UINT, target_usage, w, h);
        screen = make_target(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                             SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE, w, h);
        if (color3d == NULL || attr3d == NULL || screen == NULL) {
            char why[256];
            SDL_strlcpy(why, SDL_GetError(), sizeof(why));
            drop_targets();
            SDL_SetError("%s", why);
            return 0;
        }
        target_scale = scale;
        target_columns = columns;
    }
    return 1;
}

SDL_Texture *khdays_raster3d_texture(SDL_Renderer *renderer)
{
    const int w = target_columns * target_scale, h = KHDAYS_FRAME_H * target_scale;
    if (screen == NULL) {
        return NULL;
    }
    if (wrapped == NULL || wrapped_for != renderer) {
        const SDL_PropertiesID props = SDL_CreateProperties();
        if (wrapped != NULL) {
            SDL_DestroyTexture(wrapped);
        }
        SDL_SetPointerProperty(props, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, screen);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_ABGR8888);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, w);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, h);
        wrapped = SDL_CreateTextureWithProperties(renderer, props);
        SDL_DestroyProperties(props);
        if (wrapped == NULL) {
            return NULL;
        }
        SDL_SetTextureBlendMode(wrapped, SDL_BLENDMODE_NONE);
        wrapped_for = renderer;
    }
    return wrapped;
}

/* Finds the HUD's pieces. Each HUD polygon gets its list index in hud_index
 * and its box in hud_x0..hud_y1; polygons whose boxes touch (within a pixel)
 * share a group in hud_group -- the digits of a number, a gauge and its
 * frame. With `over_2d`, the polygons shown over the 2D count too. Returns
 * how many polygons. */
static const KhdaysSequenceImage *hud_programs;

static int hud_pieces(const KhdaysG3dList *list, int over_2d)
{
    int *const hud = hud_index, *const group = hud_group;
    float *const x0 = hud_x0, *const x1 = hud_x1, *const y0 = hud_y0, *const y1 = hud_y1;
    int n = 0;
    for (int i = 0; i < list->npolys; ++i) {
        const KhdaysG3dPolygon *p = &list->polys[i];
        if (!(p->flags & KHDAYS_G3D_HUD) || (!over_2d && (p->flags & KHDAYS_G3D_OVER_2D)) || p->count <= 0 ||
            p->first < 0 || p->first + p->count > list->nverts) {
            continue;
        }
        x0[n] = 1e9f;
        x1[n] = -1e9f;
        for (int k = 0; k < p->count; ++k) {
            const float x = list->verts[p->first + k].x;
            x0[n] = x < x0[n] ? x : x0[n];
            x1[n] = x > x1[n] ? x : x1[n];
        }
        y0[n] = p->ymin;
        y1[n] = p->ymax;
        if ((p->flags & KHDAYS_G3D_SEQUENCE) && hud_programs != NULL && p->pltt / 4u < KSI_3D_PROGRAMS) {
            const unsigned *words = hud_programs[p->pltt / 4u].words;
            if (words[KSI_OUTPUT] == p->pltt && words[KSI_ANCHORED]) {
                memcpy(&x0[n], words + KSI_ANCHOR_X, 4);
                memcpy(&y0[n], words + KSI_ANCHOR_Y, 4);
                x1[n] = x0[n];
                y1[n] = y0[n];
            }
        }
        hud[n] = i;
        group[n] = n;
        ++n;
    }
    /* join the groups of polygons whose boxes touch (within a pixel), until
     * no two groups touch any more */
    for (int changed = 1; changed;) {
        changed = 0;
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                if (group[j] != group[i] && x0[i] <= x1[j] + 1 && x0[j] <= x1[i] + 1 && y0[i] <= y1[j] + 1 &&
                    y0[j] <= y1[i] + 1) {
                    const int from = group[j] > group[i] ? group[j] : group[i];
                    const int to = group[j] < group[i] ? group[j] : group[i];
                    for (int k = 0; k < n; ++k) {
                        group[k] = group[k] == from ? to : group[k];
                    }
                    changed = 1;
                }
            }
        }
    }
    return n;
}

/* Moves the HUD's polygons to the sides of a picture `margin` DS columns
 * wider on each side, writing the moved vertices into `moved`. Returns
 * `moved`, or the list's own vertices when nothing moves. (A polygon shown
 * over the 2D stays in place, like a piece across the middle.) */
static const KhdaysG3dVertex *move_hud(const KhdaysG3dList *list, int margin)
{
    int *const hud = hud_index, *const group = hud_group;
    float *const x0 = hud_x0, *const x1 = hud_x1;
    int n;
    if (margin <= 0) {
        return list->verts;
    }
    n = hud_pieces(list, 0);
    if (n == 0) {
        return list->verts;
    }
    memcpy(moved, list->verts, sizeof(KhdaysG3dVertex) * (size_t)list->nverts);
    for (int g = 0; g < n; ++g) {
        /* one group: find its box and its side, then move its polygons */
        float gx0 = 1e9f, gx1 = -1e9f, shift;
        int members = 0;
        for (int i = 0; i < n; ++i) {
            if (group[i] == g) {
                gx0 = x0[i] < gx0 ? x0[i] : gx0;
                gx1 = x1[i] > gx1 ? x1[i] : gx1;
                ++members;
            }
        }
        if (members == 0) {
            continue;
        }
        shift = gx1 < KHDAYS_FRAME_W / 2 ? (float)-margin : gx0 >= KHDAYS_FRAME_W / 2 ? (float)margin : 0.0f;
        for (int i = 0; i < n; ++i) {
            const KhdaysG3dPolygon *p = &list->polys[hud[i]];
            if (group[i] != g || shift == 0.0f) {
                continue;
            }
            for (int k = 0; k < p->count; ++k) {
                moved[p->first + k].x += shift;
            }
        }
    }
    return moved;
}

/* Whether a polygon is drawn in screen space (an orthographic projection:
 * every w is 1) and is not the HUD's. */
static int overlay_polygon(const KhdaysG3dPolygon *p, const KhdaysG3dVertex *v)
{
    if (p->flags & (KHDAYS_G3D_SHADOW_SOURCE | KHDAYS_G3D_SHADOW_RECEIVER))
        return 0;
    if ((p->flags & KHDAYS_G3D_HUD) || p->count <= 0) {
        return 0;
    }
    for (int k = 0; k < p->count; ++k) {
        if (v[p->first + k].w != 4096.0f) {
            return 0;
        }
    }
    return 1;
}

/* Stretches a picture drawn over the whole DS view to the target's width: screen-space polygons (not
 * the HUD's) that together cover the view (Sora's memories, a fade drawn as a quad) have nothing
 * beside it, so they are stretched from 256 columns to `columns`; smaller ones keep their shape.
 * Returns `moved`, or `in` when nothing moves. */
static int stretched; /* stretch_overlay stretched this list's screen-space polygons */

static const KhdaysG3dVertex *stretch_overlay(const KhdaysG3dList *list, const KhdaysG3dVertex *in, int columns)
{
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    const float k = (float)columns / (float)KHDAYS_FRAME_W, mid = (float)KHDAYS_FRAME_W / 2.0f;
    int any = 0;
    stretched = 0;
    if (columns <= KHDAYS_FRAME_W) {
        return in;
    }
    for (int i = 0; i < list->npolys; ++i) {
        const KhdaysG3dPolygon *p = &list->polys[i];
        if (!overlay_polygon(p, in)) {
            continue;
        }
        for (int j = 0; j < p->count; ++j) {
            const float x = in[p->first + j].x;
            x0 = x < x0 ? x : x0;
            x1 = x > x1 ? x : x1;
        }
        y0 = p->ymin < y0 ? p->ymin : y0;
        y1 = p->ymax > y1 ? p->ymax : y1;
        any = 1;
    }
    if (!any || x0 > 0.5f || x1 < (float)KHDAYS_FRAME_W - 0.5f || y0 > 0.5f || y1 < (float)KHDAYS_FRAME_H - 0.5f) {
        return in;
    }
    if (in != moved) {
        memcpy(moved, in, sizeof(KhdaysG3dVertex) * (size_t)list->nverts);
    }
    for (int i = 0; i < list->npolys; ++i) {
        const KhdaysG3dPolygon *p = &list->polys[i];
        if (!overlay_polygon(p, in)) {
            continue;
        }
        for (int j = 0; j < p->count; ++j) {
            moved[p->first + j].x = mid + (in[p->first + j].x - mid) * k;
        }
    }
    stretched = 1;
    return moved;
}

/* Builds the index of which polygons from `first` on may cover each tile, in drawing order, for a target
 * `tiles_x` tiles wide whose first column is DS column `origin_x`: tiles_x * TILES_Y + 1 start offsets, then the
 * polygon indices. A box is one DS pixel wider each side than its vertices (at N x a polygon covers
 * pixels within half a target pixel of its edges). Returns the number of entries. */
/* What the last draws sent to the graphics card, for a report when it stops
 * answering (khdays_raster3d_recent). A ring: the oldest is overwritten. */
typedef struct Recent {
    uint32_t frame;
    int scale, width, height, npolys, nverts, between;
    uint32_t entries, busiest; /* tile index entries, and the most polygons in one tile */
} Recent;
static Recent recent[8];
static unsigned recent_next;
static uint32_t busiest_tile;

/* Whether a polygon is unsafe for the shader: its vertices point outside the
 * list's. (Reported once; such a polygon is left out of every tile.) */
static int unusable(const KhdaysG3dList *list, const KhdaysG3dPolygon *p)
{
    static int said;
    if (p->count >= 1 && p->first >= 0 && p->first <= list->nverts - p->count) {
        return 0;
    }
    if (!said) {
        said = 1;
        fprintf(stderr, "host: a 3D polygon with vertices %d..%d of a list of %d left out (said once)\n", p->first,
                p->first + p->count - 1, list->nverts);
    }
    return 1;
}

/* The polygons no renderer draws on the screen: the shadow masks' sources, and the native shadows the enhanced
 * ones replace (or, when their masks cannot be made, the enhanced ones' receivers). */
/* KHDAYS_HIDE_3D=FLAGS (hex): a diagnostic, the polygons with any of those KHDAYS_G3D_* flags not drawn (what
 * each kind costs the card) */
static int32_t hidden_flags(void)
{
    static int32_t asked = -1;
    if (asked < 0) {
        const char *v = SDL_getenv("KHDAYS_HIDE_3D");
        asked = v != NULL ? (int32_t)(SDL_strtoul(v, NULL, 16) & 0x7fffffffu) : 0;
    }
    return asked | KHDAYS_G3D_SHADOW_SOURCE | (shadows_ready ? KHDAYS_G3D_SHADOW_REPLACED : KHDAYS_G3D_SHADOW_RECEIVER);
}

static uint32_t build_tiles(const KhdaysG3dList *list, const KhdaysG3dVertex *vertices, int tiles_x, int origin_x,
                            int first)
{
    static uint32_t count[MAX_TILES], cursor[MAX_TILES];
    const int tile_count = tiles_x * TILES_Y;
    uint32_t total = 0, need;
    memset(count, 0, sizeof(count));
    busiest_tile = 0;
    for (int i = 0; i < list->npolys; ++i) {
        const KhdaysG3dPolygon *p = &list->polys[i];
        float xmin = 1e9f, xmax = -1e9f;
        int tx0, tx1, ty0, ty1;
        if (i < first || (p->flags & hidden_flags()) || unusable(list, p)) {
            box[i][0] = 1;
            box[i][1] = 0; /* empty: drawn before (the native 3D's) or unusable */
            continue;
        }
        for (int k = 0; k < p->count; ++k) {
            const float x = vertices[p->first + k].x - (float)origin_x;
            xmin = x < xmin ? x : xmin;
            xmax = x > xmax ? x : xmax;
        }
        tx0 = (int)floorf((xmin - 1.0f) / TILE);
        tx1 = (int)floorf((xmax + 1.0f) / TILE);
        ty0 = (int)floorf((p->ymin - 1.0f) / TILE);
        ty1 = (int)floorf((p->ymax + 1.0f) / TILE);
        tx0 = tx0 < 0 ? 0 : tx0;
        ty0 = ty0 < 0 ? 0 : ty0;
        tx1 = tx1 > tiles_x - 1 ? tiles_x - 1 : tx1;
        ty1 = ty1 > TILES_Y - 1 ? TILES_Y - 1 : ty1;
        if (p->count <= 0 || tx1 < tx0 || ty1 < ty0) {
            box[i][0] = 1;
            box[i][1] = 0; /* empty */
            continue;
        }
        box[i][0] = (uint8_t)tx0;
        box[i][1] = (uint8_t)tx1;
        box[i][2] = (uint8_t)ty0;
        box[i][3] = (uint8_t)ty1;
        for (int ty = ty0; ty <= ty1; ++ty) {
            for (int tx = tx0; tx <= tx1; ++tx) {
                ++count[ty * tiles_x + tx];
            }
        }
    }
    for (int t = 0; t < tile_count; ++t) {
        total += count[t];
        busiest_tile = count[t] > busiest_tile ? count[t] : busiest_tile;
    }
    need = (uint32_t)tile_count + 1 + total;
    if (need > tile_list_capacity) {
        uint32_t *grown = (uint32_t *)SDL_realloc(tile_list, need * sizeof(uint32_t) * 2);
        if (grown == NULL) {
            return 0;
        }
        tile_list = grown;
        tile_list_capacity = need * 2;
    }
    {
        uint32_t at = (uint32_t)tile_count + 1;
        for (int t = 0; t < tile_count; ++t) {
            tile_list[t] = at;
            cursor[t] = at;
            at += count[t];
        }
        tile_list[tile_count] = at;
    }
    for (int i = 0; i < list->npolys; ++i) {
        if (box[i][0] > box[i][1]) {
            continue;
        }
        for (int ty = box[i][2]; ty <= box[i][3]; ++ty) {
            for (int tx = box[i][0]; tx <= box[i][1]; ++tx) {
                tile_list[cursor[ty * tiles_x + tx]++] = (uint32_t)i;
            }
        }
    }
    return need;
}

/* The mask has its own overhead tile index; it never uses the camera's screen tiles. Before build_tiles, which
 * reuses `box` and hides what depends on this. 0: no buffers for it this frame. */
static int prepare_shadows(const KhdaysG3dList *list)
{
    uint32_t groups = 0, total = 0;
    shadow_groups = 0;
    for (int i = 0; i < list->npolys; ++i) {
        const KhdaysG3dPolygon *p = &list->polys[i];
        if ((p->flags & KHDAYS_G3D_SHADOW_SOURCE) && !unusable(list, p) &&
            groups <= (uint32_t)KHDAYS_SHADOW_OF(p->shadow))
            groups = (uint32_t)KHDAYS_SHADOW_OF(p->shadow) + 1;
    }
    if (!groups)
        return 1;
    /* each mask's 16 x 16 tiles: how many polygons each tile has, then (cursor) where the next goes */
    if (shadows_off) {
        SDL_SetError("this graphics card cannot make their masks");
        return 0;
    }
    if (groups > UINT32_MAX / 256u || !shadow_masks_for(groups))
        return 0;
    const uint32_t cells = groups * 256u;
    if (cells > shadow_cells_capacity) {
        uint32_t *grown = SDL_realloc(shadow_counts, (size_t)cells * sizeof(*grown));
        if (!grown)
            return 0;
        shadow_counts = grown;
        shadow_cells_capacity = cells;
    }
    uint32_t *counts = shadow_counts, *cursor = shadow_counts;
    memset(counts, 0, (size_t)cells * sizeof(*counts));
    for (int i = 0; i < list->npolys; ++i) {
        const KhdaysG3dPolygon *p = &list->polys[i];
        if (!(p->flags & KHDAYS_G3D_SHADOW_SOURCE) || unusable(list, p))
            continue;
        const uint32_t group = (uint32_t)KHDAYS_SHADOW_OF(p->shadow);
        float x0 = 128, x1 = 0;
        for (int k = 0; k < p->count; ++k) {
            const float x = list->verts[p->first + k].x;
            x0 = fminf(x0, x);
            x1 = fmaxf(x1, x);
        }
        const int a = SDL_clamp((int)floorf(x0 / 8), 0, 15), b = SDL_clamp((int)floorf(x1 / 8), 0, 15);
        const int c = SDL_clamp((int)floorf(p->ymin / 8), 0, 15), d = SDL_clamp((int)floorf(p->ymax / 8), 0, 15);
        box[i][0] = (uint8_t)a;
        box[i][1] = (uint8_t)b;
        box[i][2] = (uint8_t)c;
        box[i][3] = (uint8_t)d;
        for (int y = c; y <= d; ++y)
            for (int x = a; x <= b; ++x)
                ++counts[group * 256u + (unsigned)y * 16u + (unsigned)x];
    }
    for (uint32_t i = 0; i < cells; ++i)
        total += counts[i];
    if (total > UINT32_MAX / 4u - cells - 1u - groups)
        return 0;
    /* (after the entries each mask's texels: KH2's size of its caster's texture, character_shadow.h) */
    const uint32_t entries = cells + 1 + total, bytes = (entries + groups) * 4u;
    if (entries + groups > shadow_index_capacity) {
        uint32_t *grown = SDL_realloc(shadow_index, (size_t)bytes);
        if (!grown)
            return 0;
        shadow_index = grown;
        shadow_index_capacity = entries + groups;
    }
    uint32_t at = cells + 1;
    for (uint32_t i = 0; i < cells; ++i) {
        const uint32_t here = counts[i];
        shadow_index[i] = cursor[i] = at; /* (cursor and counts share their memory: each count read first) */
        at += here;
    }
    shadow_index[cells] = at;
    for (int i = 0; i < list->npolys; ++i) {
        const KhdaysG3dPolygon *p = &list->polys[i];
        if (!(p->flags & KHDAYS_G3D_SHADOW_SOURCE) || unusable(list, p))
            continue;
        const uint32_t group = (uint32_t)KHDAYS_SHADOW_OF(p->shadow);
        shadow_index[entries + group] = (uint32_t)KHDAYS_SHADOW_TEXELS(p->shadow);
        for (int y = box[i][2]; y <= box[i][3]; ++y)
            for (int x = box[i][0]; x <= box[i][1]; ++x)
                shadow_index[cursor[group * 256u + (unsigned)y * 16u + (unsigned)x]++] = (uint32_t)i;
    }
    if (bytes > shadow_tile_capacity) {
        if (shadow_tiles)
            SDL_ReleaseGPUBuffer(device, shadow_tiles);
        if (shadow_upload)
            SDL_ReleaseGPUTransferBuffer(device, shadow_upload);
        shadow_tile_capacity = 0;
        shadow_tiles = make_buffer(bytes);
        SDL_GPUTransferBufferCreateInfo ti = {0};
        ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        ti.size = bytes;
        shadow_upload = SDL_CreateGPUTransferBuffer(device, &ti);
        if (!shadow_tiles || !shadow_upload)
            return 0;
        shadow_tile_capacity = bytes;
    }
    void *mapped = SDL_MapGPUTransferBuffer(device, shadow_upload, true);
    if (!mapped)
        return 0;
    memcpy(mapped, shadow_index, bytes);
    SDL_UnmapGPUTransferBuffer(device, shadow_upload);
    shadow_groups = groups;
    shadow_bytes = bytes;
    shadow_entries = entries;
    return 1;
}

static void draw_shadows(SDL_GPUCommandBuffer *cmd, const KhdaysG3dList *list)
{
    if (!shadows_ready || !shadow_groups)
        return;
    const uint32_t groups = shadow_groups;
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTransferBufferLocation src = {shadow_upload, 0};
    SDL_GPUBufferRegion dst = {shadow_tiles, 0, shadow_bytes};
    SDL_UploadToGPUBuffer(copy, &src, &dst, true);
    SDL_EndGPUCopyPass(copy);
    /* KH2's soft pass left out while more than 20 shadows are drawn, till fewer than 10 are (g_ShadowLight:
     * kn::VU1Draw::flush_Shadow 0x117fb8) */
    static int light;
    light = groups > 20u ? 1 : groups < 10u ? 0 : light;
    const uint32_t params[4] = {groups, (uint32_t)list->npolys, (uint32_t)list->nverts, shadow_entries};
    const uint32_t soft[4] = {groups, (uint32_t)light, 0, shadow_entries};
    SDL_GPUStorageBufferReadWriteBinding out = {0};
    out.buffer = shadow_raw;
    out.cycle = true;
    SDL_GPUBuffer *in[5] = {polys, verts, shadow_tiles, vram, khdays_gpu_hd_buffer()};
    SDL_GPUComputePass *pass = SDL_BeginGPUComputePass(cmd, NULL, 0, &out, 1);
    SDL_BindGPUComputePipeline(pass, shadow_raster);
    SDL_BindGPUComputeStorageBuffers(pass, 0, in, 5);
    SDL_PushGPUComputeUniformData(cmd, 0, params, sizeof(params));
    SDL_DispatchGPUCompute(pass, KHDAYS_SHADOW_MASK / 8, KHDAYS_SHADOW_MASK / 8, groups);
    SDL_EndGPUComputePass(pass);
    out.buffer = shadow_soft;
    SDL_GPUBuffer *raw[2] = {shadow_raw, shadow_tiles};
    pass = SDL_BeginGPUComputePass(cmd, NULL, 0, &out, 1);
    SDL_BindGPUComputePipeline(pass, shadow_blur);
    SDL_BindGPUComputeStorageBuffers(pass, 0, raw, 2);
    SDL_PushGPUComputeUniformData(cmd, 0, soft, sizeof(soft));
    SDL_DispatchGPUCompute(pass, KHDAYS_SHADOW_MASK / 8, KHDAYS_SHADOW_MASK / 8, groups);
    SDL_EndGPUComputePass(pass);
}

static uint32_t io32(const uint8_t *io3d, unsigned offset)
{
    return (uint32_t)io3d[offset] | (uint32_t)io3d[offset + 1] << 8 | (uint32_t)io3d[offset + 2] << 16 |
           (uint32_t)io3d[offset + 3] << 24;
}

/* The antialiasing over the colour just drawn, `w` x `h`: FXAA into a texture of that size, copied back over
 * the colour so whatever reads the 3D gets it smoothed. Returns 0 when the texture cannot be made. */
static int smooth_edges(SDL_GPUCommandBuffer *cmd, int w, int h)
{
    FxaaParams fp;
    SDL_GPUStorageTextureReadWriteBinding io[2];
    SDL_GPUComputePass *pass;
    SDL_GPUCopyPass *copy;
    SDL_GPUTextureLocation from, to;
    if (fxaa_out == NULL || fxaa_width != w || fxaa_height != h) {
        if (fxaa_out != NULL) {
            SDL_ReleaseGPUTexture(device, fxaa_out);
        }
        fxaa_out = make_target(SDL_GPU_TEXTUREFORMAT_R32_UINT, SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE, w, h);
        fxaa_width = fxaa_out != NULL ? w : 0;
        fxaa_height = fxaa_out != NULL ? h : 0;
        if (fxaa_out == NULL) {
            return 0;
        }
    }
    SDL_zero(fp);
    fp.width = (uint32_t)w;
    fp.height = (uint32_t)h;
    fp.fine = (uint32_t)fine;
    SDL_zeroa(io);
    io[0].texture = color3d; /* read only here */
    io[1].texture = fxaa_out;
    io[1].cycle = true;
    pass = SDL_BeginGPUComputePass(cmd, io, 2, NULL, 0);
    SDL_BindGPUComputePipeline(pass, fxaa);
    SDL_PushGPUComputeUniformData(cmd, 0, &fp, sizeof(fp));
    SDL_DispatchGPUCompute(pass, (Uint32)(w + 7) / 8, (Uint32)(h + 7) / 8, 1);
    SDL_EndGPUComputePass(pass);
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_zero(from);
    SDL_zero(to);
    from.texture = fxaa_out;
    to.texture = color3d;
    SDL_CopyGPUTextureToTexture(copy, &from, &to, (Uint32)w, (Uint32)h, 1, false);
    SDL_EndGPUCopyPass(copy);
    return 1;
}

/* A KH2 enemy's screen trail over the colour just drawn, `w` x `h` (`t`: the package's trail): the trail so far laid
 * over it (trail3d.hlsl) into the other texture, which becomes the trail and is copied back over the colour. KH2 lays
 * it once a frame at 60 a second: a picture drawn after `dt` of those frames takes the trail at its share to the power
 * of `dt`, its quad's size so too and its turn `dt` times. Returns 0 when the textures cannot be made. */
static int lay_trail(SDL_GPUCommandBuffer *cmd, int w, int h, const float t[4])
{
    TrailParams tp;
    SDL_GPUStorageTextureReadWriteBinding io[3];
    SDL_GPUComputePass *pass;
    SDL_GPUCopyPass *copy;
    SDL_GPUTextureLocation from, to;
    const Uint64 now = SDL_GetTicksNS();
    float dt;
    if (trail_tex[0] == NULL || trail_width != w || trail_height != h) {
        for (int k = 0; k < 2; ++k) {
            if (trail_tex[k] != NULL)
                SDL_ReleaseGPUTexture(device, trail_tex[k]);
            trail_tex[k] = make_target(SDL_GPU_TEXTUREFORMAT_R32_UINT, target_usage, w, h);
        }
        trail_width = trail_tex[0] != NULL && trail_tex[1] != NULL ? w : 0;
        trail_height = trail_width != 0 ? h : 0;
        trail_had = 0;
        if (trail_width == 0) {
            return 0;
        }
    }
    dt = trail_had ? (float)(now - trail_ns) * 60.0f / 1e9f : 1.0f;
    dt = dt < 0.05f ? 0.05f : dt > 4.0f ? 4.0f : dt;
    SDL_zero(tp);
    tp.width = (uint32_t)w;
    tp.height = (uint32_t)h;
    tp.fine = (uint32_t)fine;
    tp.first = trail_had ? 0u : 1u;
    tp.alpha = SDL_powf(t[0] < 1.0f ? t[0] : 1.0f, dt);
    tp.size_x = SDL_powf(t[1] > 0.0f ? t[1] : 1.0f, dt);
    tp.size_y = SDL_powf(t[2] > 0.0f ? t[2] : 1.0f, dt);
    tp.angle = t[3] * dt;
    SDL_zeroa(io);
    io[0].texture = color3d; /* read only here */
    io[1].texture = trail_tex[trail_which];
    io[2].texture = trail_tex[1 - trail_which];
    io[2].cycle = true;
    pass = SDL_BeginGPUComputePass(cmd, io, 3, NULL, 0);
    SDL_BindGPUComputePipeline(pass, trail);
    SDL_PushGPUComputeUniformData(cmd, 0, &tp, sizeof(tp));
    SDL_DispatchGPUCompute(pass, (Uint32)(w + 7) / 8, (Uint32)(h + 7) / 8, 1);
    SDL_EndGPUComputePass(pass);
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_zero(from);
    SDL_zero(to);
    from.texture = trail_tex[1 - trail_which];
    to.texture = color3d;
    SDL_CopyGPUTextureToTexture(copy, &from, &to, (Uint32)w, (Uint32)h, 1, false);
    SDL_EndGPUCopyPass(copy);
    trail_which = 1 - trail_which;
    trail_had = 1;
    trail_ns = now;
    return 1;
}

/* One step of KH2's glow (glow3d.hlsl `mode`): `from` read, `to` written, the colour read and (mode 2) written. */
static void glow_step(SDL_GPUCommandBuffer *cmd, GlowParams *gp, Uint32 mode, int from, int to)
{
    SDL_GPUStorageTextureReadWriteBinding io[3];
    SDL_GPUComputePass *pass;
    const Uint32 w = mode == 2u ? gp->width : gp->qwidth, h = mode == 2u ? gp->height : gp->qheight;
    gp->mode = mode;
    SDL_zeroa(io);
    io[0].texture = color3d;
    io[1].texture = glow_tex[from];
    io[2].texture = glow_tex[to];
    pass = SDL_BeginGPUComputePass(cmd, io, 3, NULL, 0);
    SDL_BindGPUComputePipeline(pass, glow);
    SDL_PushGPUComputeUniformData(cmd, 0, gp, sizeof(*gp));
    SDL_DispatchGPUCompute(pass, (w + 7u) / 8u, (h + 7u) / 8u, 1);
    SDL_EndGPUComputePass(pass);
}

/* KH2's glow over the colour (dk::Glow::update; glow3d.hlsl): its marked pixels taken into a picture a quarter of the
 * colour's size (DRAW_WIDTH_3D / 4 by DRAW_HEIGHT_3D / 4, the render buffer's: Axa::MyApp::onResize), blurred by six
 * rounds across and down and added back. Each round's sprite moved by KH2's table (`moves`: x, the UV's start and end)
 * times half its MagicScale (Axa::GX::GXDevice::setSafeScale, the GS's 512 x 416 fitted to the height), cut to 1/16.
 * docs/KH2_MAPS.md. 0 when its targets cannot be made. */
static int lay_glow(SDL_GPUCommandBuffer *cmd, int w, int h)
{
    static const float moves[6][3] = {{1, 0, -1}, {-1, 1, 0}, {2, 0, -2}, {-2, 2, 0}, {0, 0, -3}, {0, 3, 0}};
    /* SAFE_SCALE (0.93) times EVENT_ZOOM (1) in the PS3 build's data; KH2's x scale is the 4:3 width over 512 */
    const float safe = 0.93f, half_x = 0.5f * safe * (float)h / 384.0f, half_y = 0.5f * safe * (float)h / 416.0f;
    const int qw = w / 4 > 0 ? w / 4 : 1, qh = h / 4 > 0 ? h / 4 : 1;
    GlowParams gp;
    if (glow_tex[0] == NULL || glow_width != qw || glow_height != qh) {
        for (int k = 0; k < 2; ++k) {
            if (glow_tex[k] != NULL)
                SDL_ReleaseGPUTexture(device, glow_tex[k]);
            glow_tex[k] = make_target(SDL_GPU_TEXTUREFORMAT_R32_UINT, target_usage, qw, qh);
        }
        glow_width = glow_tex[0] != NULL && glow_tex[1] != NULL ? qw : 0;
        glow_height = glow_width != 0 ? qh : 0;
        if (glow_width == 0) {
            return 0;
        }
    }
    SDL_zero(gp);
    gp.width = (uint32_t)w;
    gp.height = (uint32_t)h;
    gp.qwidth = (uint32_t)qw;
    gp.qheight = (uint32_t)qh;
    gp.fine = (uint32_t)fine;
    glow_step(cmd, &gp, 0u, 1, 0);
    for (int r = 0; r < 6; ++r) {
        /* KH2 moves the sprite by x's offset down as well as across, both scaled by its x scale (as it does) */
        gp.at = truncf(16.0f * moves[r][0] * half_x) / 16.0f;
        gp.from = truncf(16.0f * moves[r][1] * half_y) / 16.0f;
        gp.to = truncf(16.0f * moves[r][2] * half_y) / 16.0f;
        gp.axis = 0u;
        glow_step(cmd, &gp, 1u, 0, 1);
        gp.axis = 1u;
        glow_step(cmd, &gp, 1u, 1, 0);
    }
    glow_step(cmd, &gp, 2u, 0, 1);
    return 1;
}

static const KhdaysG3dList *list_instead; /* a list to draw instead of the package's (khdays_raster3d_use_list) */
static const KhdaysSequenceImage *programs_instead; /* that list's native sequences, not the package's */
static int one_screen; /* khdays_raster3d_set_one_screen: do not move the HUD's polygons to the sides */
static const KhdaysShape3d *hud_shapes; /* where the one-screen layout puts the HUD (khdays_raster3d_set_hud_shapes) */
static int hud_shape_count;
static KhdaysG3dPolygon *placed_polys; /* the list's polygons with the HUD's placed (grows as needed) */
static int32_t placed_capacity;

void khdays_raster3d_set_one_screen(int on)
{
    one_screen = on;
}

void khdays_raster3d_set_hud_shapes(const KhdaysShape3d *shapes, int count)
{
    hud_shapes = shapes;
    hud_shape_count = count;
}

/* The shapes of group "all": every polygon whose box's middle is in a shape's rectangle is placed as
 * the shape says (a model in a menu's frame, drawn larger; each vertex moved once), every other one
 * hidden; a `whole` shape places them all, and a `world` one leaves the HUD's where place_hud put them.
 * Works on placed_polys and moved, which place_hud filled; whether anything moved. */
static uint8_t *vertex_moved; /* a flag per vertex (grows as needed) */
static int32_t vertex_moved_room;

static int place_all(const KhdaysG3dList *list, int origin_x)
{
    int any = 0;
    if (list->nverts > vertex_moved_room) {
        uint8_t *grown = (uint8_t *)SDL_realloc(vertex_moved, (size_t)list->nverts * 2);
        if (grown == NULL) {
            return 0;
        }
        vertex_moved = grown;
        vertex_moved_room = list->nverts * 2;
    }
    for (int s = 0; s < hud_shape_count; ++s) {
        const KhdaysShape3d *h = &hud_shapes[s];
        if (h->group != KHDAYS_SHAPE3D_ALL) {
            continue;
        }
        memset(vertex_moved, 0, (size_t)list->nverts);
        for (int i = 0; i < list->npolys; ++i) {
            KhdaysG3dPolygon *p = &placed_polys[i];
            float x0 = 1e9f, x1 = -1e9f, mx, my;
            if ((p->flags & KHDAYS_G3D_SHADOW_SOURCE) || p->count <= 0 || p->first < 0 ||
                p->first + p->count > list->nverts || (h->world && (p->flags & KHDAYS_G3D_HUD))) {
                continue;
            }
            for (int k = 0; k < p->count; ++k) {
                const float x = list->verts[p->first + k].x;
                x0 = x < x0 ? x : x0;
                x1 = x > x1 ? x : x1;
            }
            mx = (x0 + x1) / 2.0f;
            my = (list->polys[i].ymin + list->polys[i].ymax) / 2.0f;
            if (!h->whole && (mx < h->src_x || mx > h->src_x + h->src_w || my < h->src_y || my > h->src_y + h->src_h)) {
                p->ymin = p->ymax = -100000.0f;
                any = 1;
                continue;
            }
            for (int k = 0; k < p->count; ++k) {
                const int v = p->first + k;
#pragma warning(                                                                                                       \
    suppress : 6385) /* v is below list->nverts (checked above) and the flags are as many: grown at the top */
                if (!vertex_moved[v]) {
                    moved[v].x = (list->verts[v].x - h->src_x) * h->scale + h->x + (float)origin_x;
                    moved[v].y = (list->verts[v].y - h->src_y) * h->scale + h->y;
                    vertex_moved[v] = 1;
                }
            }
            p->ymin = (list->polys[i].ymin - h->src_y) * h->scale + h->y;
            p->ymax = (list->polys[i].ymax - h->src_y) * h->scale + h->y;
            any = 1;
        }
    }
    return any;
}

/* Places the HUD on the one-screen picture: each piece of the HUD lying wholly inside a 3D shape's
 * rectangle (the first that holds it) is placed as the shape says, or hidden; `placed` gets the list.
 * By pieces, not polygons, so a number crossing a shape's edge stays whole where the game draws it (the
 * portal countdown's hundreds digit was lost to the hearts counter's shape). Returns 0 when no shape
 * moves anything. */
static int place_hud(const KhdaysG3dList *list, int origin_x, KhdaysG3dList *placed)
{
    int *const hud = hud_index, *const group = hud_group;
    float *const x0 = hud_x0, *const x1 = hud_x1, *const y0 = hud_y0, *const y1 = hud_y1;
    int any = 0, n;
    if (hud_shape_count == 0 || list->npolys <= 0) {
        return 0;
    }
    if (list->npolys > placed_capacity) {
        const int32_t grown_to = list->npolys * 2;
        KhdaysG3dPolygon *grown =
            (KhdaysG3dPolygon *)SDL_realloc(placed_polys, sizeof(KhdaysG3dPolygon) * (size_t)grown_to);
        if (grown == NULL) {
            return 0;
        }
        placed_polys = grown;
        placed_capacity = grown_to;
    }
    memcpy(placed_polys, list->polys, sizeof(KhdaysG3dPolygon) * (size_t)list->npolys);
    memcpy(moved, list->verts, sizeof(KhdaysG3dVertex) * (size_t)list->nverts);
    n = hud_pieces(list, 1);
    for (int g = 0; g < n; ++g) {
        /* one piece: find its box and the first shape that holds it whole, then place its polygons */
        float gx0 = 1e9f, gx1 = -1e9f, gy0 = 1e9f, gy1 = -1e9f;
        int members = 0;
        const KhdaysShape3d *h = NULL;
        for (int i = 0; i < n; ++i) {
            if (group[i] == g) {
                gx0 = x0[i] < gx0 ? x0[i] : gx0;
                gx1 = x1[i] > gx1 ? x1[i] : gx1;
                gy0 = y0[i] < gy0 ? y0[i] : gy0;
                gy1 = y1[i] > gy1 ? y1[i] : gy1;
                ++members;
            }
        }
        if (members == 0) {
            continue;
        }
        for (int s = 0; s < hud_shape_count && h == NULL; ++s) {
            const KhdaysShape3d *c = &hud_shapes[s];
            if (c->group == KHDAYS_SHAPE3D_HUD && gx0 >= c->src_x && gx1 <= c->src_x + c->src_w && gy0 >= c->src_y &&
                gy1 <= c->src_y + c->src_h) {
                h = c;
            }
        }
        if (h == NULL) {
            continue;
        }
        for (int i = 0; i < n; ++i) {
            KhdaysG3dPolygon *p = &placed_polys[hud[i]];
            if (group[i] != g) {
                continue;
            }
            for (int k = 0; k < p->count; ++k) {
                KhdaysG3dVertex *v = &moved[p->first + k];
                if (h->hide) {
                    v->x = v->y = -100000.0f;
                } else {
                    /* the picture's columns are the 3D target's: the vertex's own column is that minus origin_x */
                    v->x = (v->x - h->src_x) * h->scale + h->x + (float)origin_x;
                    v->y = (v->y - h->src_y) * h->scale + h->y;
                }
            }
            if (h->hide) {
                p->ymin = p->ymax = -100000.0f;
            } else {
                p->ymin = (p->ymin - h->src_y) * h->scale + h->y;
                p->ymax = (p->ymax - h->src_y) * h->scale + h->y;
            }
        }
        any = 1;
    }
    any |= place_all(list, origin_x);
    *placed = *list;
    placed->polys = placed_polys;
    placed->verts = moved;
    return any;
}

void khdays_raster3d_use_list(const KhdaysG3dList *list, const KhdaysSequenceImage *programs)
{
    list_instead = list;
    programs_instead = list != NULL ? programs : NULL;
}

/* KHDAYS_PROFILE_GPU: the 3D's time on the card, said every 300 pictures in the log. */
static int gpu_profile(void)
{
    static int on = -1;
    if (on < 0) {
        on = SDL_getenv("KHDAYS_PROFILE_GPU") != NULL;
    }
    return on;
}

static void gpu_profile_add(double ms, int w, int h, int32_t npolys, int phase)
{
    static double total[3], most[3];
    static int64_t polygons[3];
    static int n[3];
    static const char *const passes[3] = {"", " (the world, the HUD after it)", " (the HUD over the world)"};
    phase = phase >= 0 && phase < 3 ? phase : 0;
    total[phase] += ms;
    most[phase] = ms > most[phase] ? ms : most[phase];
    polygons[phase] += npolys;
    if (++n[phase] == 300) {
        fprintf(stderr,
                "raster3d: 300 pictures%s of %d x %d drawn on the card in %.2f ms on average, %.2f at most "
                "(%lld polygons a picture)\n",
                passes[phase], w, h, total[phase] / n[phase], most[phase], (long long)(polygons[phase] / n[phase]));
        total[phase] = most[phase] = 0.0;
        polygons[phase] = 0;
        n[phase] = 0;
    }
}

/* With the HUD apart: `list` with the other part's polygons hidden (as place_all hides them) -- the HUD's
 * drawn alone, or everything but the HUD. */
static KhdaysG3dPolygon *layer_polys;
static int32_t layer_capacity;

static int layer_of(const KhdaysG3dList *list, int hud, KhdaysG3dList *out)
{
    if (list->npolys > layer_capacity) {
        KhdaysG3dPolygon *grown =
            (KhdaysG3dPolygon *)SDL_realloc(layer_polys, (size_t)list->npolys * 2 * sizeof(KhdaysG3dPolygon));
        if (grown == NULL) {
            return 0;
        }
        layer_polys = grown;
        layer_capacity = list->npolys * 2;
    }
    int32_t kept = 0;
    for (int32_t i = 0; i < list->npolys && i < layer_capacity; ++i) {
        KhdaysG3dPolygon q = list->polys[i];
        if (((q.flags & KHDAYS_G3D_HUD) != 0) != (hud != 0)) {
            if (hud) {
                continue; /* the HUD's pass: its own polygons alone, the world's not uploaded or walked */
            }
            q.ymin = q.ymax = -100000.0f;
        }
        layer_polys[kept++] = q;
    }
    *out = *list;
    out->polys = layer_polys;
    out->npolys = kept;
    if (hud) {
        out->nbatches = 0; /* (none is the HUD's) */
        out->nposed = 0;
    }
    return 1;
}

/* KHDAYS_PROFILE (runtime/core/phases.h): this draw's start, and when its upload began (0: not yet) */
static unsigned long long draw_started, draw_submit_at;

/* Whether the lists are made with batches (g3d.h KhdaysG3dBatch): with the native 3D, not while frames are
 * recorded (a package's list is written as it is) nor with KHDAYS_NO_BATCHES */
static void choose_batches(void)
{
    static int allowed = -1;
    if (allowed < 0) {
        allowed = SDL_getenv("KHDAYS_RECORD_FRAMES") == NULL && SDL_getenv("KHDAYS_NO_BATCHES") == NULL;
    }
    khdays_g3d_set_batches(allowed && native);
}

/* 1: a KH2 map's batches always finished on the CPU (gpu_present.c compare_3d, KHDAYS_COMPARE_3D_BATCHES) */
static int expand_batches;

void khdays_raster3d_set_expand(int on)
{
    expand_batches = on != 0;
}

/* How many of the list's polygons, from its first, come before any batch the card cannot finish and draw itself (all of
 * them: none is left to the CPU). The native 3D draws every one this pass keeps (layer_of: the HUD's pass none, no
 * batch being the HUD's; the world's with the HUD moved off) up to a sequence it leaves to raster3d.hlsl
 * (khdays_native3d_count): KH2's effects, drawn after that, are finished on the CPU, the map before it still on the
 * card */
static int batches_native(const KhdaysG3dList *list, const KhdaysSequenceImage *programs, uint32_t disp3dcnt,
                          uint32_t clear_color)
{
    const int layered = hud_apart || glow_phase != 0, hud_pass = drawing_hud || glow_phase == 2;
    if (list->nbatches == 0 || (layered && hud_pass && native && !expand_batches)) {
        return list->npolys;
    }
    if (!native || expand_batches) {
        return 0;
    }
    for (int s = 0; one_screen && s < hud_shape_count; ++s) {
        if (hud_shapes[s].group == KHDAYS_SHAPE3D_ALL) {
            return 0; /* (place_all moves the polygons' vertices into a menu's frame: a slot's on the CPU too) */
        }
    }
    const int count = khdays_native3d_count(list, programs, hidden_flags() | (layered ? KHDAYS_G3D_HUD : 0), disp3dcnt,
                                            clear_color);
    for (int i = count; i < list->npolys; ++i) {
        if (list->polys[i].count == 0 && (list->polys[i].flags & KHDAYS_G3D_MOD)) {
            return count; /* (raster3d.hlsl would draw it) */
        }
    }
    return list->npolys;
}

static int open_flares(void)
{
    SDL_GPUBufferCreateInfo info;
    flare = make_pipeline(flare3d_cs_dxil, flare3d_cs_dxil_size, flare3d_cs_spirv, flare3d_cs_spirv_size,
                          flare3d_cs_msl, flare3d_cs_msl_size, FLARE3D_CS_ENTRY, 0, 0, 1, 1, 0);
    if (flare == NULL)
        return 0;
    SDL_zero(info);
    info.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE;
    info.size = 2u * sizeof(uint32_t) * KHDAYS_G3D_FLARES;
    flare_counts = SDL_CreateGPUBuffer(device, &info);
    if (flare_counts == NULL)
        return 0;
    for (size_t i = 0; i < SDL_arraysize(flare_downloads); ++i) {
        SDL_GPUTransferBufferCreateInfo ti;
        SDL_zero(ti);
        ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        ti.size = info.size;
        flare_downloads[i].buffer = SDL_CreateGPUTransferBuffer(device, &ti);
        if (flare_downloads[i].buffer == NULL)
            return 0;
    }
    if (flare_lock == NULL)
        flare_lock = SDL_CreateMutex();
    return flare_lock != NULL;
}

static void close_flares(void)
{
    for (size_t i = 0; i < SDL_arraysize(flare_downloads); ++i) {
        FlareDownload *d = &flare_downloads[i];
        if (d->fence != NULL) {
            SDL_WaitForGPUFences(device, true, &d->fence, 1);
            SDL_ReleaseGPUFence(device, d->fence);
        }
        if (d->buffer != NULL)
            SDL_ReleaseGPUTransferBuffer(device, d->buffer);
        SDL_zerop(d);
    }
    flare_pending = NULL;
    if (flare_counts != NULL)
        SDL_ReleaseGPUBuffer(device, flare_counts);
    flare_counts = NULL;
    if (flare != NULL)
        SDL_ReleaseGPUComputePipeline(device, flare);
    flare = NULL;
    if (flare_lock != NULL) {
        SDL_LockMutex(flare_lock);
        SDL_zeroa(flare_answers);
        SDL_UnlockMutex(flare_lock);
    }
}

/* The answers of the flare tests whose commands the card has finished, kept by key (the oldest replaced). A fence
 * is released a collect after it passed: SDL cleans a finished command buffer at the next submission, after taking
 * that submission's fence from its pool, and one released sooner was reset there, its command buffer and every
 * buffer it used then kept for good (VRAM filled, the game slowed down). */
static void collect_flares(void)
{
    for (size_t i = 0; i < SDL_arraysize(flare_downloads); ++i) {
        FlareDownload *d = &flare_downloads[i];
        if (d->collected) {
            SDL_ReleaseGPUFence(device, d->fence);
            d->fence = NULL;
            d->collected = 0;
        }
    }
    for (size_t i = 0; i < SDL_arraysize(flare_downloads); ++i) {
        FlareDownload *d = &flare_downloads[i];
        const uint32_t *counts;
        if (d->fence == NULL || !SDL_QueryGPUFence(device, d->fence))
            continue;
        d->collected = 1;
        counts = (const uint32_t *)SDL_MapGPUTransferBuffer(device, d->buffer, false);
        if (counts == NULL)
            continue;
        SDL_LockMutex(flare_lock);
        for (int t = 0; t < d->count; ++t) {
            /* (none of it on the picture: not seen, as KH2's test of a rectangle wholly past the scissor) */
            const float seen = counts[2 * t + 1] > 0u ? (float)counts[2 * t] / (float)counts[2 * t + 1] : 0.0f;
            FlareAnswer *a = NULL;
            for (size_t k = 0; k < SDL_arraysize(flare_answers) && a == NULL; ++k)
                if (flare_answers[k].used && flare_answers[k].key == d->keys[t])
                    a = &flare_answers[k];
            if (a == NULL)
                a = &flare_answers[flare_answer_next++ % SDL_arraysize(flare_answers)];
            a->key = d->keys[t];
            a->seen = seen;
            a->used = 1;
        }
        SDL_UnlockMutex(flare_lock);
        SDL_UnmapGPUTransferBuffer(device, d->buffer);
    }
}

int khdays_host_flare_seen(uint32_t key, float *seen)
{
    int found = 0;
    if (flare_lock == NULL)
        return 0;
    SDL_LockMutex(flare_lock);
    for (size_t k = 0; k < SDL_arraysize(flare_answers) && !found; ++k)
        if (flare_answers[k].used && flare_answers[k].key == key) {
            *seen = flare_answers[k].seen;
            found = 1;
        }
    SDL_UnlockMutex(flare_lock);
    return found;
}

/* The list's flare tests against the depth the 3D drew (attr3d's), their counts downloaded: `flare_pending` then
 * waits for the fence the commands' submission gives. Not when every download is still in flight. */
static void test_flares(SDL_GPUCommandBuffer *cmd, const KhdaysG3dList *list, int w, int h, int scale, int origin_x,
                        uint32_t kh2_far)
{
    struct {
        float rect[KHDAYS_G3D_FLARES][4];
        float depth[KHDAYS_G3D_FLARES][4];
        uint32_t width, height, wbuffer, kh2_far;
    } fp;
    FlareDownload *d = NULL;
    SDL_GPUStorageTextureReadWriteBinding tex;
    SDL_GPUStorageBufferReadWriteBinding buf;
    SDL_GPUComputePass *pass;
    SDL_GPUCopyPass *copy;
    collect_flares();
    flare_pending = NULL;
    if (flare == NULL || list->nflares <= 0)
        return;
    for (size_t i = 0; i < SDL_arraysize(flare_downloads) && d == NULL; ++i)
        if (flare_downloads[i].fence == NULL)
            d = &flare_downloads[i];
    if (d == NULL)
        return;
    SDL_zero(fp);
    d->count = list->nflares < KHDAYS_G3D_FLARES ? list->nflares : KHDAYS_G3D_FLARES;
    for (int t = 0; t < d->count; ++t) {
        const KhdaysG3dFlare *f = &list->flares[t];
        d->keys[t] = f->key;
        fp.rect[t][0] = (f->x0 - (float)origin_x) * (float)scale;
        fp.rect[t][1] = f->y0 * (float)scale;
        fp.rect[t][2] = (f->x1 - (float)origin_x) * (float)scale;
        fp.rect[t][3] = f->y1 * (float)scale;
        fp.depth[t][0] = f->z;
        fp.depth[t][1] = f->w;
    }
    fp.width = (uint32_t)w;
    fp.height = (uint32_t)h;
    fp.wbuffer = (list->swap_params & 2u) != 0 ? 1u : 0u;
    fp.kh2_far = kh2_far;
    SDL_zero(tex);
    tex.texture = attr3d; /* read only: the 3D's depth */
    SDL_zero(buf);
    buf.buffer = flare_counts;
    buf.cycle = true;
    pass = SDL_BeginGPUComputePass(cmd, &tex, 1, &buf, 1);
    SDL_BindGPUComputePipeline(pass, flare);
    SDL_PushGPUComputeUniformData(cmd, 0, &fp, sizeof(fp));
    SDL_DispatchGPUCompute(pass, (Uint32)d->count, 1, 1);
    SDL_EndGPUComputePass(pass);
    copy = SDL_BeginGPUCopyPass(cmd);
    {
        SDL_GPUBufferRegion from;
        SDL_GPUTransferBufferLocation to;
        SDL_zero(from);
        SDL_zero(to);
        from.buffer = flare_counts;
        from.size = 2u * sizeof(uint32_t) * (Uint32)d->count;
        to.transfer_buffer = d->buffer;
        SDL_DownloadFromGPUBuffer(copy, &from, &to);
    }
    SDL_EndGPUCopyPass(copy);
    flare_pending = d;
}

/* The frame's commands submitted, a flare test's download given the fence that says when it can be read */
static int submit_commands(SDL_GPUCommandBuffer *cmd)
{
    SDL_GPUFence *fence;
    if (flare_pending == NULL) {
        return SDL_SubmitGPUCommandBuffer(cmd);
    }
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    flare_pending->fence = fence;
    flare_pending = NULL;
    return fence != NULL;
}

static int draw_body(const KhdaysFramePackage *p, int scale, int texture_smoothing, int compose_too)
{
    const KhdaysG3dList *list = list_instead != NULL ? list_instead : &p->list3d;
    /* a KH2 map's batches finished by the card, or else (all, or those past what it draws) as their polygons on the
     * CPU */
    static KhdaysG3dList expanded;
    KhdaysG3dList some;
    /* a native sequence's polygon names the program made with its list (its token, the list's build slot): a
     * list drawn instead comes with its own, or its pieces are not drawn at all */
    const KhdaysSequenceImage *const programs = programs_instead != NULL ? programs_instead : p->sequence3d_images;
    choose_batches();
    const int card = batches_native(list, programs, p->disp3dcnt, io32(p->io3d, 0x50));
    if (card < list->npolys) {
        if (!khdays_g3d_expand_from(list, card, &expanded)) {
            SDL_SetError("out of memory for a KH2 map's polygons");
            return 0;
        }
        if (card > 0) { /* (its batches and their triangles still the list's) */
            some = *list;
            some.polys = expanded.polys;
            some.verts = expanded.verts;
            some.npolys = expanded.npolys;
            some.nverts = expanded.nverts;
            list = &some;
        } else {
            list = &expanded;
        }
    }
    const uint32_t slots = khdays_native3d_batch_slots(list);
    /* the DS's width, or the extra columns the list was made to cover */
    const int wide = (int)SDL_lroundf(list->widen * KHDAYS_FRAME_W);
    const int columns = wide < KHDAYS_FRAME_W ? KHDAYS_FRAME_W : wide > MAX_COLUMNS ? MAX_COLUMNS : wide;
    const int origin_x = -(columns - KHDAYS_FRAME_W) / 2;
    const int tiles_x = (columns + TILE - 1) / TILE;
    const int w = columns * scale, h = KHDAYS_FRAME_H * scale;
    const int scratch_ok = scratch_for(list);
    hud_programs = programs;
    KhdaysG3dList placed;
    /* In widescreen the HUD's polygons go to the sides; on one screen where the composition's 3D shapes
     * place them, or else where the game draws them. */
    if (scratch_ok && one_screen && place_hud(list, origin_x, &placed)) {
        list = &placed;
    }
    const KhdaysG3dVertex *vertices =
        scratch_ok ? stretch_overlay(list, one_screen ? list->verts : move_hud(list, -origin_x), columns) : NULL;
    const uint32_t poly_bytes = (uint32_t)(list->npolys * (int)sizeof(KhdaysG3dPolygon));
    const uint32_t vert_bytes = (uint32_t)(list->nverts * (int)sizeof(KhdaysG3dVertex));
    /* The 2D's records cover the wide picture when the package has them for
     * this width; otherwise only the DS's 256 columns (and the sides compose
     * the 3D over the backdrop). */
    const int record_columns = p->wide_columns == columns ? columns : KHDAYS_FRAME_W;
    const uint32_t record_bytes =
        compose_too ? (uint32_t)(record_columns * KHDAYS_FRAME_H) * (uint32_t)sizeof(KhdaysGpu2dComposition) : 0;
    const uint8_t *io3d = p->io3d;
    uint32_t entries = 0, tile_bytes, size, at, corner_bytes = 0;
    int changed[VRAM_PAGES], nchanged = 0, drawn_natively = 0, rest;
    KhdaysNative3dFrame frame;
    SDL_GPUCommandBuffer *cmd;
    uint8_t *mapped;
    if (device == NULL || !scratch_ok || !targets(scale, columns)) {
        return 0;
    }
    /* the HUD's pass (drawn apart, or over the world after KH2's glow) */
    const int hud_pass = drawing_hud || glow_phase == 2;
    /* the card's rasterizer not in the pass after the glow: raster3d.hlsl resumes from the targets as they are */
    const int use_native = native && glow_phase != 2;
    KhdaysG3dList layered;
    if (hud_apart || glow_phase != 0) {
        if (!layer_of(list, hud_pass, &layered)) {
            SDL_SetError("out of memory for the HUD's polygons");
            return 0;
        }
        list = &layered;
    }
    /* the polygon and vertex buffers grow with the lists: no limit but memory */
    if ((uint32_t)list->npolys + slots > polys_capacity) {
        SDL_ReleaseGPUBuffer(device, polys);
        polys_capacity = ((uint32_t)list->npolys + slots) * 2u;
        polys = make_buffer(polys_capacity * (Uint32)sizeof(KhdaysG3dPolygon));
        if (polys == NULL) {
            polys_capacity = 0;
            return 0;
        }
    }
    if ((uint32_t)list->nverts + 8u * slots > verts_capacity) {
        SDL_ReleaseGPUBuffer(device, verts);
        verts_capacity = ((uint32_t)list->nverts + 8u * slots) * 2u;
        verts = make_buffer(verts_capacity * (Uint32)sizeof(KhdaysG3dVertex));
        if (verts == NULL) {
            verts_capacity = 0;
            return 0;
        }
    }
    if ((hud_apart && drawing_hud) || glow_phase == 2) { /* the HUD's pass: no shadow falls on it */
        shadow_groups = 0;
        shadows_ready = 1;
    } else {
        shadows_ready = prepare_shadows(list);
    }
    if (!shadows_ready) {
        static int said;
        if (!said) {
            said = 1;
            fprintf(stderr,
                    "host: the enhanced character shadows are left out (%s); if this persists, turn them off in "
                    "Settings, Enhancements (said once)\n",
                    SDL_GetError());
        }
    }
    /* the card's rasterizer draws the polygons before the first it cannot (gpu_native3d.h), raster3d.hlsl the
     * rest (all of them without the native 3D) */
    SDL_zero(frame);
    frame.scale = scale;
    frame.width = w;
    frame.height = h;
    frame.origin_x = origin_x;
    frame.disp3dcnt = p->disp3dcnt;
    frame.swap_params = list->swap_params;
    frame.alpha_ref = io3d[0x40];
    frame.clear_color = io32(io3d, 0x50);
    frame.clear_depth = io32(io3d, 0x54);
    /* bits 8-12: KH2's maps' anisotropy, for the level the card reads (g3d_atlas.hlsli atlas_page) */
    frame.smooth = (uint32_t)(texture_smoothing != 0) | (stretched ? 2u : 0u) |
                   (uint32_t)(khdays_gpu_atlas_anisotropy() & 31) << 8;
    frame.fine = (uint32_t)fine;
    for (int i = 0; i < 16; ++i) {
        frame.toon[i] = io32(io3d, 0x80 + 4u * (unsigned)i);
    }
    memcpy(frame.kh2_fog, p->kh2_fog, sizeof(frame.kh2_fog));
    frame.kh2_far = (uint32_t)has_kh2_map(list);
    memcpy(frame.kh2_spot, p->kh2_spot, sizeof(frame.kh2_spot));
    memcpy(frame.kh2_depth, p->kh2_depth, sizeof(frame.kh2_depth));
    frame.kh2_depth_rasterized = p->kh2_depth_rasterized;
    /* KH2's screen distortions: they show the list before's 3D (kept after a list that has them); on a list whose
     * before had none, or another size, they are left out (the shaders' smooth bit 2 clear) */
    const int distorting = !hud_pass && has_screen_effect(list);
    if (!hud_pass) {
        ++lists_drawn;
    }
    const int previous_ready =
        previous3d != NULL && previous_w == w && previous_h == h && previous_list + 1u == lists_drawn;
    if (previous_ready) {
        frame.smooth |= 4u;
    }
    SDL_GPUBuffer *const previous = previous3d != NULL ? previous3d : previous_none;
    if (drawing_hud) {
        /* the HUD's polygons alone, over nothing: no clear colour's alpha or fog, no rear plane */
        frame.clear_color &= ~(0x1fu << 16 | 0x8000u);
        frame.disp3dcnt &= ~0x4000u;
    }
    const unsigned long long native_started = khdays_phase_start();
    if (use_native) {
        drawn_natively = khdays_native3d_count(list, programs, hidden_flags(), frame.disp3dcnt, frame.clear_color);
        if (!khdays_native3d_prepare(list, drawn_natively, hidden_flags(), &frame, &corner_bytes)) {
            fprintf(stderr, "host: the card's rasterizer cannot draw the 3D (%s): raster3d.hlsl draws it\n",
                    SDL_GetError());
            khdays_native3d_close();
            native = native_ready = 0;
            drawn_natively = 0;
            corner_bytes = 0;
        }
    }
    khdays_phase_end(KHDAYS_PHASE_RENDER_NATIVE, native_started);
    rest = !use_native || drawn_natively < list->npolys;
    if (rest) {
        const unsigned long long tiles_started = khdays_phase_start();
        entries = build_tiles(list, vertices, tiles_x, origin_x, drawn_natively);
        khdays_phase_end(KHDAYS_PHASE_RENDER_TILES, tiles_started);
        if (entries == 0) {
            SDL_SetError("out of memory for the tiles");
            return 0;
        }
    }
    tile_bytes = entries * 4u;
    if (entries > tiles_capacity) {
        SDL_ReleaseGPUBuffer(device, tiles);
        tiles_capacity = entries * 2u;
        tiles = make_buffer(tiles_capacity * 4u);
        if (tiles == NULL) {
            tiles_capacity = 0;
            return 0;
        }
    }
    khdays_phase_end(KHDAYS_PHASE_RENDER_PREP, draw_started);
    draw_submit_at = khdays_phase_start();
    for (int n = 0; n < VRAM_PAGES; ++n) {
        const uint32_t v = n < TEX_PAGES ? p->tex_version[n] : p->texpal_version[n - TEX_PAGES];
        if (!vram_valid || vram_version[n] != v) {
            changed[nchanged++] = n;
            vram_version[n] = v;
        }
    }
    vram_valid = 1;
    /* (KH2's sequences: read by raster3d.hlsl, or by the native 3D for the polygons it draws of them) */
    int sequenced = rest;
    for (int i = 0; i < drawn_natively && !sequenced; ++i) {
        sequenced = (list->polys[i].flags & KHDAYS_G3D_SEQUENCE) != 0;
    }
    const uint32_t sequence_bytes = sequenced ? (uint32_t)sizeof(p->sequence3d_images) : 0u;
    size = poly_bytes + vert_bytes + tile_bytes + record_bytes + sequence_bytes + corner_bytes +
           (uint32_t)nchanged * KHDAYS_FRAME_VRAM_PAGE;
    if (size > upload_size) {
        SDL_GPUTransferBufferCreateInfo info;
        if (upload != NULL) {
            SDL_ReleaseGPUTransferBuffer(device, upload);
        }
        SDL_zero(info);
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        info.size = size + size / 2;
        upload = SDL_CreateGPUTransferBuffer(device, &info);
        upload_size = upload != NULL ? info.size : 0;
        if (upload == NULL) {
            vram_valid = 0;
            return 0;
        }
    }
    mapped = (uint8_t *)SDL_MapGPUTransferBuffer(device, upload, true);
    if (mapped == NULL) {
        vram_valid = 0;
        return 0;
    }
    at = 0;
    memcpy(mapped + at, list->polys, poly_bytes);
    at += poly_bytes;
    memcpy(mapped + at, vertices, vert_bytes);
    at += vert_bytes;
    memcpy(mapped + at, tile_list, tile_bytes);
    at += tile_bytes;
    if (record_bytes != 0) {
        memcpy(mapped + at, record_columns > KHDAYS_FRAME_W ? (const void *)p->wide : (const void *)p->composition,
               record_bytes);
    }
    at += record_bytes;
    memcpy(mapped + at, programs, sequence_bytes);
    at += sequence_bytes;
    if (corner_bytes != 0) {
        memcpy(mapped + at, khdays_native3d_corners(), corner_bytes);
    }
    at += corner_bytes;
    for (int k = 0; k < nchanged; ++k) {
        const int n = changed[k];
        const uint8_t *page = n < TEX_PAGES ? p->tex + (size_t)n * KHDAYS_FRAME_VRAM_PAGE
                                            : p->texpal + (size_t)(n - TEX_PAGES) * KHDAYS_FRAME_VRAM_PAGE;
        memcpy(mapped + at + (uint32_t)k * KHDAYS_FRAME_VRAM_PAGE, page, KHDAYS_FRAME_VRAM_PAGE);
    }
    SDL_UnmapGPUTransferBuffer(device, upload);

    cmd = SDL_AcquireGPUCommandBuffer(device);
    if (cmd == NULL) {
        vram_valid = 0;
        return 0;
    }
    if (!khdays_gpu_hd_sync_drawn(cmd, list->polys, list->npolys)) { /* the HD replacements these polygons draw */
        SDL_CancelGPUCommandBuffer(cmd);
        vram_valid = 0;
        return 0;
    }
    {
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTransferBufferLocation src;
        SDL_GPUBufferRegion dst;
        src.transfer_buffer = upload;
        at = 0;
#define UPLOAD(target, bytes, cycle)                                                                                   \
    if ((bytes) > 0) {                                                                                                 \
        src.offset = at;                                                                                               \
        dst.buffer = (target);                                                                                         \
        dst.offset = 0;                                                                                                \
        dst.size = (bytes);                                                                                            \
        SDL_UploadToGPUBuffer(copy, &src, &dst, (cycle));                                                              \
        at += (bytes);                                                                                                 \
    }
        UPLOAD(polys, poly_bytes, true)
        UPLOAD(verts, vert_bytes, true)
        UPLOAD(tiles, tile_bytes, true)
        UPLOAD(records, record_bytes, true)
        UPLOAD(sequences, sequence_bytes, true)
#undef UPLOAD
        khdays_native3d_upload(copy, upload, at, corner_bytes);
        at += corner_bytes;
        for (int k = 0; k < nchanged; ++k) {
            /* the pages that changed, into the card's copy of the memory */
            src.offset = at + (uint32_t)k * KHDAYS_FRAME_VRAM_PAGE;
            dst.buffer = vram;
            dst.offset = (uint32_t)changed[k] * KHDAYS_FRAME_VRAM_PAGE;
            dst.size = KHDAYS_FRAME_VRAM_PAGE;
            SDL_UploadToGPUBuffer(copy, &src, &dst, false);
        }
        at += (uint32_t)nchanged * KHDAYS_FRAME_VRAM_PAGE;
        SDL_EndGPUCopyPass(copy);
    }
    draw_shadows(cmd, list);
    if (use_native) {
        khdays_native3d_draw(cmd, &frame, polys, verts, vram, khdays_gpu_hd_buffer(), previous, shadow_soft,
                             sequences, (uint32_t)list->nverts + 8u * slots, color3d, attr3d);
    }
    if (rest) {
        RasterParams rp;
        SDL_GPUStorageTextureReadWriteBinding out[2];
        SDL_GPUBuffer *in[8] = {polys, verts, tiles, vram, khdays_gpu_hd_buffer(), sequences, shadow_soft, previous};
        SDL_GPUComputePass *pass;
        SDL_zero(rp);
        rp.scale = (uint32_t)scale;
        rp.width = (uint32_t)w;
        rp.height = (uint32_t)h;
        rp.disp3dcnt = frame.disp3dcnt;
        rp.swap_params = list->swap_params;
        rp.tiles_x = (uint32_t)tiles_x;
        rp.tiles_y = TILES_Y;
        rp.alpha_ref = io3d[0x40];
        rp.clear_color = frame.clear_color;
        rp.clear_depth = io32(io3d, 0x54);
        rp.smooth = frame.smooth;
        rp.origin_x = origin_x;
        rp.fine = (uint32_t)fine;
        rp.npolys = (uint32_t)list->npolys;
        rp.nverts = (uint32_t)list->nverts;
        rp.entries = entries;
        rp.resume = (uint32_t)(use_native || glow_phase == 2);
        {
            Recent *r = &recent[recent_next++ % SDL_arraysize(recent)];
            r->frame = p->frame;
            r->scale = scale;
            r->width = w;
            r->height = h;
            r->npolys = list->npolys;
            r->nverts = list->nverts;
            r->between = list_instead != NULL;
            r->entries = entries;
            r->busiest = busiest_tile;
        }
        for (int i = 0; i < 16; ++i) {
            rp.toon[i] = io32(io3d, 0x80 + 4u * (unsigned)i);
        }
        memcpy(rp.kh2_fog, p->kh2_fog, sizeof(rp.kh2_fog));
        rp.kh2_far = frame.kh2_far;
        memcpy(rp.kh2_spot, p->kh2_spot, sizeof(rp.kh2_spot));
        SDL_zeroa(out);
        out[0].texture = color3d;
        out[0].cycle = !rp.resume; /* resumed: what the native 3D (or the world before the glow) drew stays */
        out[1].texture = attr3d;
        out[1].cycle = !rp.resume;
        pass = SDL_BeginGPUComputePass(cmd, out, 2, NULL, 0);
        SDL_BindGPUComputePipeline(pass, raster);
        SDL_BindGPUComputeStorageBuffers(pass, 0, in, 8);
        khdays_gpu_atlas_bind_compute(pass); /* KH2's pictures on the card (raster3d.hlsl's first) */
        SDL_PushGPUComputeUniformData(cmd, 0, &rp, sizeof(rp));
        SDL_DispatchGPUCompute(pass, (Uint32)(w + 7) / 8, (Uint32)(h + 7) / 8, 1);
        SDL_EndGPUComputePass(pass);
    }
    if (!hud_pass) { /* KH2's lens flares tested against the world's depth (the HUD's not in it, as in KH2) */
        test_flares(cmd, &p->list3d, w, h, scale, origin_x, frame.kh2_far);
    }
    if (distorting) {
        keep_picture(cmd, w, h);
    }
    /* the antialiasing: the 3D's edges smoothed before anything reads it (the HUD drawn apart left sharp) */
    if (fxaa_on && fxaa != NULL && !hud_pass && !smooth_edges(cmd, w, h)) {
        fprintf(stderr, "host: no texture for the antialiasing at %dx%d (%s): drawn without it\n", w, h,
                SDL_GetError());
        fxaa_on = 0;
    }
    /* a KH2 enemy's screen trail over the field's 3D (not the HUD drawn apart); none: the next one starts afresh */
    if (!hud_pass) {
        if (p->trail[0] > 0.0f && trail != NULL) {
            if (!lay_trail(cmd, w, h, p->trail)) {
                fprintf(stderr, "host: no texture for the screen trail at %dx%d (%s): drawn without it\n", w, h,
                        SDL_GetError());
            }
        } else {
            trail_had = 0;
        }
        /* KH2's glow over it (frame_package.h kh2_glow: a KH2 map drawn in an area that glows) */
        if (p->kh2_glow != 0 && glow != NULL && !lay_glow(cmd, w, h)) {
            fprintf(stderr, "host: no texture for KH2's glow at %dx%d (%s): drawn without it\n", w, h, SDL_GetError());
        }
    }
    if (compose_too) {
        ComposeParams cp;
        SDL_GPUStorageTextureReadWriteBinding io[3];
        SDL_GPUComputePass *pass;
        const KhdaysGpu2dInfo *info = &p->info[0];
        SDL_zero(cp);
        cp.scale = (uint32_t)scale;
        cp.width = (uint32_t)w;
        cp.height = (uint32_t)h;
        cp.disp3dcnt = p->disp3dcnt;
        cp.swap_params = list->swap_params;
        cp.clear_color = io32(io3d, 0x50);
        cp.clear_depth = io32(io3d, 0x54);
        cp.fog_color = io32(io3d, 0x58);
        cp.fog_offset = io32(io3d, 0x5c);
        cp.eva = info->eva;
        cp.evb = info->evb;
        cp.evy = info->evy;
        cp.master_bright = info->master_bright;
        cp.bg0_hofs = info->bg0_hofs;
        cp.origin_x = origin_x;
        cp.backdrop = info->backdrop | (uint32_t)info->bldcnt << 16;
        cp.record_origin = record_columns > KHDAYS_FRAME_W ? origin_x : 0;
        cp.record_columns = (uint32_t)record_columns;
        for (int i = 0; i < 4; ++i) {
            cp.edge_colors[i] = io32(io3d, 0x30 + 4u * (unsigned)i);
        }
        for (int i = 0; i < 8; ++i) {
            cp.fog_table[i] = io32(io3d, 0x60 + 4u * (unsigned)i);
        }
        SDL_zeroa(io);
        io[0].texture = color3d; /* read only: the 3D pass's output, not cycled */
        io[1].texture = attr3d;
        io[2].texture = screen;
        io[2].cycle = true;
        pass = SDL_BeginGPUComputePass(cmd, io, 3, NULL, 0);
        SDL_BindGPUComputePipeline(pass, compose);
        SDL_BindGPUComputeStorageBuffers(pass, 0, &records, 1);
        SDL_PushGPUComputeUniformData(cmd, 0, &cp, sizeof(cp));
        SDL_DispatchGPUCompute(pass, (Uint32)(w + 7) / 8, (Uint32)(h + 7) / 8, 1);
        SDL_EndGPUComputePass(pass);
    }
    if (gpu_profile()) {
        /* KHDAYS_PROFILE_GPU: the 3D's time on the card, waited for (it slows the frame it measures) */
        const Uint64 start = SDL_GetPerformanceCounter();
        SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
        if (fence == NULL) {
            flare_pending = NULL;
            vram_valid = 0;
            return 0;
        }
        SDL_WaitForGPUFences(device, true, &fence, 1);
        if (flare_pending != NULL) { /* (its flare test's fence: collected with the others) */
            flare_pending->fence = fence;
            flare_pending = NULL;
        } else {
            SDL_ReleaseGPUFence(device, fence);
        }
        gpu_profile_add((double)(SDL_GetPerformanceCounter() - start) * 1000.0 / (double)SDL_GetPerformanceFrequency(),
                        w, h, p->list3d.npolys, glow_phase);
        return 1;
    }
    if (!submit_commands(cmd)) {
        vram_valid = 0;
        return 0;
    }
    return 1;
}

/* Whether the list is drawn in two (glow_phase), the world, then the HUD over it, the HUD not drawn apart already:
 * with KH2's glow on (its pass made) and HUD polygons, or a native sequence of the HUD's drawn before the world's
 * polygons (it stops the card's rasterizer, gpu_native3d.h: raster3d.hlsl drew a rain after it, slowly at 8x) */
static int glow_splits(const KhdaysFramePackage *p)
{
    const KhdaysG3dList *list = list_instead != NULL ? list_instead : &p->list3d;
    const int glowing = p->kh2_glow != 0 && glow != NULL;
    int stopped = 0;
    if (hud_apart) {
        return 0;
    }
    for (int i = 0; i < list->npolys; ++i) {
        const KhdaysG3dPolygon *q = &list->polys[i];
        if (!(q->flags & KHDAYS_G3D_HUD)) {
            if (stopped) {
                return 1;
            }
        } else if (glowing) {
            return 1;
        } else if (native && (q->flags & KHDAYS_G3D_SEQUENCE) && !(q->flags & hidden_flags()) && q->ymax >= 0.0f &&
                   q->ymin < (float)KHDAYS_FRAME_H) {
            stopped = 1;
        }
    }
    return 0;
}

static int draw(const KhdaysFramePackage *p, int scale, int texture_smoothing, int compose_too)
{
    int r;
    draw_started = khdays_phase_start();
    draw_submit_at = 0;
    if (glow_splits(p)) {
        glow_phase = 1; /* the world, KH2's glow over it if on, not composed yet */
        r = draw_body(p, scale, texture_smoothing, 0);
        glow_phase = 2; /* the HUD over it, then composed */
        if (r) {
            r = draw_body(p, scale, texture_smoothing, compose_too);
        }
        glow_phase = 0;
    } else {
        r = draw_body(p, scale, texture_smoothing, compose_too);
    }
    if (draw_submit_at != 0) {
        khdays_phase_end(KHDAYS_PHASE_RENDER_SUBMIT, draw_submit_at);
    } else {
        khdays_phase_end(KHDAYS_PHASE_RENDER_PREP, draw_started);
    }
    return r;
}

int khdays_raster3d_native(void)
{
    return native;
}

void khdays_raster3d_set_native(int on)
{
    native = on && native_ready;
}

void khdays_raster3d_set_fxaa(int on)
{
    fxaa_on = on != 0;
}

void khdays_raster3d_set_fine(int on)
{
    fine = on;
}

int khdays_raster3d_fine(void)
{
    return fine;
}

void khdays_raster3d_recent(char *out, size_t size)
{
    size_t at = 0;
    out[0] = '\0';
    for (unsigned i = 0; i < SDL_arraysize(recent); ++i) {
        const Recent *r = &recent[(recent_next + i) % SDL_arraysize(recent)];
        if (r->width == 0 || at >= size) {
            continue;
        }
        at += (size_t)SDL_snprintf(out + at, size - at,
                                   "  frame %u: %dx (%dx%d), %d polygons, %d vertices, %u tile entries, at most %u "
                                   "in a tile%s\n",
                                   r->frame, r->scale, r->width, r->height, r->npolys, r->nverts, r->entries,
                                   r->busiest, r->between ? ", a picture between two logic frames" : "");
    }
}

int khdays_raster3d_draw(const KhdaysFramePackage *p, int scale, int texture_smoothing)
{
    return draw(p, scale, texture_smoothing, 1);
}

int khdays_raster3d_rasterize(const KhdaysFramePackage *p, int scale, int texture_smoothing)
{
    return draw(p, scale, texture_smoothing, 0);
}

void khdays_raster3d_set_hud_apart(int on)
{
    if (!on && hud_apart) {
        drop_spare();
        hud_color3d = hud_attr3d = NULL;
    }
    hud_apart = on != 0;
    khdays_native3d_keep_two(hud_apart);
}

int khdays_raster3d_rasterize_hud(const KhdaysFramePackage *p, int scale, int texture_smoothing)
{
    int ok;
    hud_color3d = hud_attr3d = NULL;
    if (!hud_apart) {
        SDL_SetError("the HUD is not drawn apart");
        return 0;
    }
    drawing_hud = 1;
    ok = draw(p, scale, texture_smoothing, 0);
    drawing_hud = 0;
    if (ok) {
        hud_color3d = color3d;
        hud_attr3d = attr3d;
        hud_columns = target_columns;
    }
    return ok;
}

int khdays_raster3d_hud_targets(SDL_GPUTexture **color, SDL_GPUTexture **attr, int *columns)
{
    if (!hud_apart || hud_color3d == NULL || (hud_color3d != color3d && hud_color3d != spare_color3d)) {
        return 0;
    }
    *color = hud_color3d;
    *attr = hud_attr3d;
    *columns = hud_columns;
    return 1;
}

int khdays_raster3d_targets(SDL_GPUTexture **color, SDL_GPUTexture **attr, int *columns)
{
    if (color3d == NULL || attr3d == NULL) {
        return 0;
    }
    *color = color3d;
    *attr = attr3d;
    *columns = target_columns;
    return 1;
}

/* `texture`'s pixels, w x h of the last drawing's: an RGBA8 one's as 0xRRGGBB, an R32_UINT one's (`raw`) as they are */
static uint32_t *read_texture(SDL_GPUTexture *texture, int raw, int *width, int *height)
{
    const int w = target_columns * target_scale, h = KHDAYS_FRAME_H * target_scale;
    const Uint32 bytes = (Uint32)(w * h * 4);
    SDL_GPUTransferBufferCreateInfo info;
    SDL_GPUTransferBuffer *download;
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUFence *fence;
    uint32_t *pixels = NULL;
    if (texture == NULL) {
        SDL_SetError("nothing drawn yet");
        return NULL;
    }
    SDL_zero(info);
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = bytes;
    download = SDL_CreateGPUTransferBuffer(device, &info);
    cmd = download != NULL ? SDL_AcquireGPUCommandBuffer(device) : NULL;
    if (cmd == NULL) {
        if (download != NULL)
            SDL_ReleaseGPUTransferBuffer(device, download);
        return NULL;
    }
    {
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureRegion region;
        SDL_GPUTextureTransferInfo to;
        SDL_zero(region);
        SDL_zero(to);
        region.texture = texture;
        region.w = (Uint32)w;
        region.h = (Uint32)h;
        region.d = 1;
        to.transfer_buffer = download;
        SDL_DownloadFromGPUTexture(copy, &region, &to);
        SDL_EndGPUCopyPass(copy);
    }
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (fence != NULL && SDL_WaitForGPUFences(device, true, &fence, 1)) {
        const uint8_t *rgba = (const uint8_t *)SDL_MapGPUTransferBuffer(device, download, false);
        pixels = rgba != NULL ? (uint32_t *)SDL_malloc(bytes) : NULL;
        if (pixels != NULL) {
            for (int i = 0; i < w * h; ++i) {
                pixels[i] = raw ? ((const uint32_t *)rgba)[i]
                                : (uint32_t)rgba[4 * i] << 16 | (uint32_t)rgba[4 * i + 1] << 8 | rgba[4 * i + 2];
            }
        }
        if (rgba != NULL) {
            SDL_UnmapGPUTransferBuffer(device, download);
        }
    }
    if (fence != NULL) {
        SDL_ReleaseGPUFence(device, fence);
    }
    SDL_ReleaseGPUTransferBuffer(device, download);
    *width = w;
    *height = h;
    return pixels;
}

uint32_t *khdays_raster3d_read(int *width, int *height)
{
    return read_texture(screen, 0, width, height);
}

uint32_t *khdays_raster3d_read_target(int attr, int *width, int *height)
{
    return read_texture(attr ? attr3d : color3d, 1, width, height);
}
