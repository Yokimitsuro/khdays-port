/* KH2's pictures (runtime/mods/textures.h KHDAYS_REPLACEMENT_ATLAS) as textures of the card's own: each stored level
 * of each picture as its file holds it (BC3 or RGBA8) in a power-of-two block of a 2048 x 2048 layer of a texture
 * array, one array a format, read as KH2's HD build's card reads them -- its maps anisotropically, each tap
 * wrapped at the page's edges (g3d_atlas.hlsli; docs/RENDERING.md, "KH2's pictures on the card"). gpu_hd.c keeps
 * the pictures' table. */
#ifndef KHDAYS_GPU_ATLAS_H
#define KHDAYS_GPU_ATLAS_H

#include "../../runtime/mods/textures.h"

#include <SDL3/SDL.h>

/* The shaders' bindings: these first in each stage's sampled textures (g3d_atlas.hlsli). */
#define KHDAYS_ATLAS_BINDINGS 2u

int khdays_gpu_atlas_open(SDL_GPUDevice *device);
void khdays_gpu_atlas_close(void);

/* The page of `blocks` (made the first time, not on the card yet); -1 without memory. */
int khdays_gpu_atlas_page(const KhdaysTextureBlocks *blocks);
/* Page `page` drawn in picture `now` (the least lately drawn leave the card first). */
void khdays_gpu_atlas_drawn(int page, uint32_t now);
int khdays_gpu_atlas_placed(int page);

/* Page `page` placed on the card, its levels uploaded with the others placed since khdays_gpu_atlas_upload; the
 * least lately drawn let go to make room (all placings move then: khdays_gpu_atlas_moves counts it). 0: no room. */
int khdays_gpu_atlas_place(int page, uint32_t now);
/* The uploads (and an array grown) in `copy`. 0 if they failed (the pages placed are not on the card). */
int khdays_gpu_atlas_upload(SDL_GPUCopyPass *copy);
uint32_t khdays_gpu_atlas_moves(void);
/* The most layers each array grows to (0: the usual), for the tests; before the arrays are made. */
void khdays_gpu_atlas_set_most_layers(uint32_t layers);
/* (the tests) Array 0 BC3 or 1 RGBA, NULL before its first picture. */
SDL_GPUTexture *khdays_gpu_atlas_array(int which);

/* A placed page's entry words (gpu_hd.c's table, g3d_atlas.hlsli's reading): x its array, layer and block, w its
 * levels; `info` and `key` its picture's. */
void khdays_gpu_atlas_entry(int page, uint32_t info, uint32_t key, uint32_t entry[4]);

/* The arrays and their samplers at the stage's first sampled textures. */
void khdays_gpu_atlas_bind_fragment(SDL_GPURenderPass *pass);
void khdays_gpu_atlas_bind_compute(SDL_GPUComputePass *pass);

/* The maps' anisotropy, the shaders' taps (Video settings: 1 off, 2, 4, 6 KH2's, 16), from the next picture. */
void khdays_gpu_atlas_set_anisotropy(int samples);
int khdays_gpu_atlas_anisotropy(void);

#endif
