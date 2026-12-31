/* The 3D list drawn by the graphics card's own rasterizer (gpu_native3d.c, shaders/native3d*.hlsl,
 * docs/RENDERING.md "The native 3D"), into raster3d's two targets: the polygons up to the first native
 * sequence (those from it on are raster3d.hlsl's, which resumes from the targets). Window's thread only. */
#ifndef KHDAYS_GPU_NATIVE3D_H
#define KHDAYS_GPU_NATIVE3D_H

#include <SDL3/SDL.h>

struct KhdaysG3dList;
struct KhdaysSequenceImage;

/* Makes the shaders on `device`. Returns 0 (with the reason in SDL_GetError) when it cannot: then
 * raster3d.hlsl draws everything. */
int khdays_native3d_open(SDL_GPUDevice *device);
void khdays_native3d_close(void);

/* What a picture is drawn with (gpu_raster3d.c fills it from the frame package). */
typedef struct KhdaysNative3dFrame {
    int scale, width, height; /* N, the targets' size in pixels */
    int origin_x;             /* the DS column of the targets' first */
    uint32_t disp3dcnt, swap_params, alpha_ref, clear_color, clear_depth;
    uint32_t smooth; /* raster3d's: bit 0 texture smoothing, bit 1 screen space stretched */
    uint32_t fine;   /* colours in 8 bits a channel */
    uint32_t toon[16];
    float kh2_fog[8];   /* KH2's fog (runtime/display/frame_package.h kh2_fog) */
    uint32_t kh2_far;   /* a KH2 map drawn: its far depth by distance (shaders/g3d_polygon.hlsli polygon_depth) */
    float kh2_spot[4];  /* KH2's spot (runtime/display/frame_package.h kh2_spot) */
    float kh2_depth[4]; /* KH2's depth (runtime/display/frame_package.h kh2_depth), 0: none */
    uint32_t kh2_depth_rasterized; /* (frame_package.h kh2_depth_rasterized) */
} KhdaysNative3dFrame;

/* Keeps the targets of a second size aside (1) while the 3D is drawn at two sizes a frame (the HUD apart,
 * gpu_raster3d.h), or lets them go (0, the default). */
void khdays_native3d_keep_two(int on);

/* How many of `list`'s polygons it draws: those before the first it cannot, a native sequence of the HUD's or one
 * whose blends the card's cannot give (`programs`: the list's sequences, KSI_3D_PROGRAMS; none is drawn here over a
 * rear plane not opaque, `disp3dcnt`, `clear_color`; raster3d.hlsl draws it and what follows), or none when the list
 * has such a sequence and a mod's clip volume (raster3d.hlsl could not leave
 * out what the volume hides after it). Polygons with one of the `hidden` flags are drawn by no one. */
int khdays_native3d_count(const struct KhdaysG3dList *list, const struct KhdaysSequenceImage *programs, int32_t hidden,
                          uint32_t disp3dcnt, uint32_t clear_color);
/* A test's (gpu_present.c compare_3d): with `on`, khdays_native3d_count stops at the first clip volume or
 * receiver too, raster3d.hlsl drawing them and what follows, as before the native renderer drew them. */
void khdays_native3d_set_old_count(int on);
/* How many slots the list's batches take (g3d.h KhdaysG3dBatch): the polygon buffer drawn needs that many more
 * polygons after the list's, the vertex buffer eight times as many more vertices */
uint32_t khdays_native3d_batch_slots(const struct KhdaysG3dList *list);

/* Gets the first `count` polygons of `list` ready to draw for `frame`, those with a `hidden` flag left out:
 * the triangles' corners (their bytes in *corner_bytes, to upload with khdays_native3d_upload), the
 * pipelines and targets they need. Returns 0 (with the reason in SDL_GetError) when it cannot. */
int khdays_native3d_prepare(const struct KhdaysG3dList *list, int count, int32_t hidden,
                            const KhdaysNative3dFrame *frame, uint32_t *corner_bytes);

/* The corners (khdays_native3d_prepare's bytes), to copy into the caller's transfer buffer. */
const void *khdays_native3d_corners(void);

/* Uploads the corners from `upload` at `offset`, in the caller's copy pass. */
void khdays_native3d_upload(SDL_GPUCopyPass *copy, SDL_GPUTransferBuffer *upload, uint32_t offset, uint32_t bytes);

/* Records the drawing of the prepared polygons into `cmd`, from the list's buffers (raster3d's: its `nverts`
 * vertices, the enhanced shadows' masks), into `color3d` and `attr3d`. */
void khdays_native3d_draw(SDL_GPUCommandBuffer *cmd, const KhdaysNative3dFrame *frame, SDL_GPUBuffer *polys,
                          SDL_GPUBuffer *verts, SDL_GPUBuffer *vram, SDL_GPUBuffer *hd, SDL_GPUBuffer *previous3d,
                          SDL_GPUBuffer *shadow_masks, SDL_GPUBuffer *sequences, uint32_t nverts,
                          SDL_GPUTexture *color3d, SDL_GPUTexture *attr3d);

#endif
