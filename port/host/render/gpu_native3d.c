/* The 3D list drawn by the graphics card's own rasterizer (gpu_native3d.h): each polygon a fan of
 * triangles, drawn in the list's order. The pipelines carry the DS's per-pixel rules a fragment shader
 * cannot: the depth test, the polygon IDs and shadow masks in the stencil, the blending into
 * native3d.hlsl's seven targets, of which a picture writes only those its finishing reads; consecutive
 * polygons drawn alike are one draw. native3d_pack.hlsl then makes raster3d's two targets from them. */
#include "gpu_native3d.h"
#include "gpu_atlas.h"
#include "../../runtime/core/session_log.h"
#include "../../gfx/character_shadow.h"
#include "../../gfx/g3d.h"
#include "../../runtime/display/frame_package.h"
#include "generated/clip3d_cs.h"
#include "generated/clip3d_surface_cs.h"
#include "generated/native3d_batch_vs.h"
#include "generated/native3d_finish_cs.h"
#include "generated/native3d_inside_ps.h"
#include "generated/native3d_pack_cs.h"
#include "generated/native3d_effect_ps.h"
#include "generated/native3d_effect_z_ps.h"
#include "generated/native3d_ps.h"
#include "generated/native3d_receiver_ps.h"
#include "generated/native3d_sequence_ps.h"
#include "generated/native3d_rear_ps.h"
#include "generated/native3d_rear_vs.h"
#include "generated/native3d_vs.h"
#include "generated/native3d_z_ps.h"

#include <stdio.h>
#include <string.h>

#define TARGETS 7
#define TARGET_OWNER 6 /* the clip volumes' owners' (native3d.hlsl), the last */

/* The shaders' constant buffer (shaders/native3d_params.hlsli), register for register. */
typedef struct Params {
    uint32_t scale, width, height, disp3dcnt, swap_params, alpha_ref, clear_color, clear_depth, smooth;
    int32_t origin_x;
    uint32_t fine, outputs;
    float to_clip[4];
    uint32_t toon[16];
    float kh2_fog[8];
    uint32_t kh2_far, clip_count, nverts, unused_clip;
    float kh2_spot[4];
    float kh2_depth[4]; /* KH2's depth (frame_package.h kh2_depth); 0: the DS's */
} Params;

/* A polygon pipeline's key: its depth test (DEPTH_EQUAL: the DS's "equal", less or equal 0x200 nearer, its depth the
 * shader's; DEPTH_LEQUAL: less or equal, a KH2 map's, KHDAYS_G3D_KH2_MAP), whether it writes the depth, its stencil
 * rules, whether the DS blends. */
enum { DEPTH_LESS, DEPTH_EQUAL, DEPTH_ALWAYS, DEPTH_LEQUAL };
enum {
    STENCIL_OPAQUE,     /* the polygon ID, not translucent */
    STENCIL_SAME_ID,    /* translucent: not over a translucent pixel of the same ID, which it becomes */
    STENCIL_ANY_ID,     /* translucent, a mod's: over any */
    STENCIL_MASK,       /* a shadow mask: where its depth test fails, the mask's bit */
    STENCIL_SHADOW_PRE, /* before a shadow: the mask's bit cleared on its own polygon ID */
    STENCIL_SHADOW,     /* a shadow: where the mask's bit is, translucent */
    STENCIL_EFFECT,     /* a KH2 effect's: the stencil neither tested nor written */
    STENCIL_RECEIVER    /* an enhanced shadow's receiver: on its receiver's opaque ID alone, the mask's bit set */
};
/* A KH2 effect's blend (its GS ALPHA byte, gfx/g3d.h KHDAYS_G3D_EFFECT) as the colour target's, the shader's colour
 * premultiplied: (A - B) * As + D for the byte's five the effects use, and its depth alone. 0: not an effect. */
enum {
    EFFECT_NONE,
    EFFECT_ALPHA,
    EFFECT_ADD,
    EFFECT_SUBTRACT,
    EFFECT_DARKEN,
    EFFECT_REPLACE,
    EFFECT_DEPTH_ONLY,
    EFFECT_SEQUENCE /* not an effect: a native sequence's (native3d_sequence.hlsl), blended as a polygon's */
};
/* The targets a picture writes besides the colour (0) and the flags (4) (native3d.hlsl says what each
 * holds): the first translucent colour on an empty pixel (1) when the rear plane may be empty, the fog bit
 * (2) with fog on, the opaque polygons' IDs and edges (3) with edge marking on or raster3d.hlsl drawing
 * after, the depth (5) for any of them, the clip volumes' owners (6) with clip volumes and the depth. */
#define OUT_FIRST 1
#define OUT_FOG 2
#define OUT_IDS 4
#define OUT_DEPTH 8
#define OUT_OWNER 16
#define OUTPUTS 32
/* ... and with `z`, the depth the rasterizer interpolates (native3d_z.hlsl): the Z buffer's, not "equal" */
#define KEY(depth, write, stencil, blending, outputs, z)                                                               \
    ((depth) | (write) << 2 | (stencil) << 3 | (blending) << 6 | (outputs) << 7 | (z) << 12)
#define Z_BIT (1 << 12)
/* ... and a KH2 effect's blend (EFFECT_*) above */
#define EFFECT_KEY(key, effect) ((key) | (effect) << 13)
#define SEQUENCE_KEY(depth, write) EFFECT_KEY(KEY(depth, write, STENCIL_ANY_ID, 1, 0, 0), EFFECT_SEQUENCE)
#define KEYS (128 * OUTPUTS * 2 * 8)
/* Draws over the whole target: the shadow masks' bit cleared (a run of masks starts), or the
 * translucent bit (the first selection marker blends over the world's pixels whatever their ID). */
#define CLEAR_MASKS (-1)
#define CLEAR_TRANSLUCENT (-2)
/* ... and the clip volumes' inside over the rear plane (native3d_inside.hlsl), before the list's polygons */
#define LAY_INSIDE (-3)

/* the depth (a whole number of 24 bits, exact in a float) in a float target: a render pass clears a target with
 * float values, which Direct3D 12 converts for an integer format and Vulkan gives as their bits -- an R32_UINT
 * cleared to the rear plane's depth held another (about half way) on Vulkan, and raster3d.hlsl resuming from it
 * left out all that lay behind that */
static const SDL_GPUTextureFormat formats[TARGETS] = {
    SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
    SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREFORMAT_R32_FLOAT,
    SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM};
/* the targets each output needs written */
static const int target_output[TARGETS] = {0, OUT_FIRST, OUT_FOG, OUT_IDS, 0, OUT_DEPTH, OUT_OWNER};
static SDL_GPUDevice *device;

static SDL_GPUTextureUsageFlags target_usage(void)
{
    SDL_GPUTextureUsageFlags flags = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE;
    /* The pack shader reads the color targets through storage bindings. */
    if (SDL_strcmp(SDL_GetGPUDeviceDriver(device), "metal") == 0)
        flags |= SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ;
    return flags;
}

static SDL_GPUShader *polygon_vs, *polygon_ps, *polygon_ps_z, *rear_vs, *rear_ps, *inside_ps;
static SDL_GPUShader *effect_ps, *effect_ps_z, *receiver_ps, *sequence_ps; /* (native3d.hlsl's small shaders) */
static SDL_GPUComputePipeline *pack, *clip_pass, *clip_surface;
static SDL_GPUGraphicsPipeline *polygon_pipelines[KEYS], *rears[OUTPUTS], *insides[OUTPUTS], *clear_masks,
    *clear_translucent;
/* The clip volumes each pixel shows (clip3d.hlsl: two words a pixel), and the prepared picture's: its first
 * `clip_count` polygons (0 none) */
static SDL_GPUBuffer *clip_buffer;
static uint32_t clip_buffer_size;
static int clip_count;
static SDL_GPUTextureFormat depth_format;
static SDL_GPUTexture *target[TARGETS], *depth;
static int target_w, target_h;
/* A second size's targets kept aside while the 3D is drawn at two sizes a frame (khdays_native3d_keep_two:
 * the HUD apart at the 2D's scale), so that neither is made again each frame. */
static SDL_GPUTexture *spare_target[TARGETS], *spare_depth;
static int spare_w, spare_h, keep_two;
static int outputs; /* the prepared picture's OUT_* */
static SDL_GPUBuffer *corner_buffer;
static uint32_t corner_buffer_size;

/* The prepared picture: the triangles' corners (a vertex, its polygon: two words each, the polygon
 * pipelines' vertex buffer) and the draws. */
typedef struct Draw {
    uint32_t first, count; /* corners (a batch run's: slots) */
    int key;               /* the polygon pipeline's, or CLEAR_* */
    uint8_t reference;     /* the stencil's */
    uint8_t alone;         /* no other polygon joins it */
    uint8_t batch;         /* batch slots (native3d_batch.hlsl): 1 those without far corners, 2 with, 3 all */
    uint8_t pixels;        /* (a batch run's: PIXELS_*) */
} Draw;

/* The list's batches (g3d.h KhdaysG3dBatch) finished by native3d_finish.hlsl into slots after its own polygons
 * and vertices: each batch's first slot and its first triangle in mesh_buffer (`bases`), the meshes uploaded */
static SDL_GPUShader *batch_vs;
static SDL_GPUComputePipeline *finish;
static SDL_GPUGraphicsPipeline *batch_pipelines[KEYS];
static SDL_GPUBuffer *mesh_buffer, *batch_buffer, *base_buffer, *posed_buffer; /* (posed: the list's, g3d.h) */
static uint32_t mesh_buffer_size, batch_buffer_size, base_buffer_size, posed_buffer_size;
static uint32_t meshes_uploaded, mesh_base[66];
static SDL_GPUTransferBuffer *batch_upload;
static uint32_t batch_upload_size;
static const KhdaysG3dList *batch_list;
static uint32_t batch_slots, batch_poly_base, batch_vert_base;
static uint32_t *bases;
static int bases_room;
static uint32_t *corners;
static uint32_t corner_count, corner_room;
static Draw *draws;
static int draw_count, draw_room;
/* A run of polygons that may make both opaque and translucent pixels (a texture's alpha, a replacement's, a
 * mod's vertex alpha), drawn alike: their opaque pixels first, which write the depth as the DS's do, then their
 * translucent ones, which write it when the polygon says (flush_run); a KH2 map's batch slots among them. */
typedef struct Member {
    int index;             /* the polygon's, or -1: batch slots */
    uint32_t first, slots; /* (batch slots) */
    int far;               /* (a polygon's) its depth the shader's: far_pixels */
    int solid;             /* (batch slots) none of its pixels translucent: solid_batch */
} Member;
static Member *run;
static int run_count, run_room;
static int run_opaque_key, run_translucent_key; /* (their z bit clear: each member's its own) */
static int run_near_z;                          /* a member without far pixels takes the rasterizer's depth */
static uint8_t run_opaque_reference, run_translucent_reference;
/* A KH2 map is drawn (khdays_native3d_prepare's frame): a pixel past z / w 0.999 takes its depth by its distance in
 * the shader (g3d_polygon.hlsli polygon_depth), so such a polygon's depth is the shader's, not the rasterizer's. */
static uint32_t far_depth;

static SDL_GPUShader *make_shader(const unsigned char *dxil, unsigned dxil_size, const unsigned char *spirv,
                                  unsigned spirv_size, const unsigned char *msl, unsigned msl_size, const char *entry,
                                  SDL_GPUShaderStage stage, Uint32 samplers, Uint32 buffers, Uint32 uniforms)
{
    SDL_GPUShaderCreateInfo info;
    const SDL_GPUShaderFormat have = SDL_GetGPUShaderFormats(device);
    SDL_zero(info);
    if (have & SDL_GPU_SHADERFORMAT_DXIL) {
        info.code = dxil;
        info.code_size = dxil_size;
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
    } else if (have & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.code = spirv;
        info.code_size = spirv_size;
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    } else if (have & SDL_GPU_SHADERFORMAT_MSL) {
        info.code = msl;
        info.code_size = msl_size - 1; /* the text without its final zero */
        info.format = SDL_GPU_SHADERFORMAT_MSL;
    } else {
        SDL_SetError("the device takes none of the shader formats this build carries");
        return NULL;
    }
    info.entrypoint = entry;
    info.stage = stage;
    info.num_samplers = samplers;
    info.num_storage_buffers = buffers;
    info.num_uniform_buffers = uniforms;
    return SDL_CreateGPUShader(device, &info);
}

static SDL_GPUComputePipeline *make_compute(const unsigned char *dxil, unsigned dxil_size, const unsigned char *spirv,
                                            unsigned spirv_size, const unsigned char *msl, unsigned msl_size,
                                            const char *entry, Uint32 buffers, Uint32 rw_buffers, Uint32 rw_textures)
{
    SDL_GPUComputePipelineCreateInfo info;
    const SDL_GPUShaderFormat have = SDL_GetGPUShaderFormats(device);
    SDL_zero(info);
    if (have & SDL_GPU_SHADERFORMAT_DXIL) {
        info.code = dxil;
        info.code_size = dxil_size;
        info.format = SDL_GPU_SHADERFORMAT_DXIL;
    } else if (have & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.code = spirv;
        info.code_size = spirv_size;
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    } else if (have & SDL_GPU_SHADERFORMAT_MSL) {
        info.code = msl;
        info.code_size = msl_size - 1; /* the text without its final zero */
        info.format = SDL_GPU_SHADERFORMAT_MSL;
    } else {
        SDL_SetError("the device takes none of the shader formats this build carries");
        return NULL;
    }
    info.entrypoint = entry;
    info.num_readonly_storage_buffers = buffers;
    info.num_readwrite_storage_buffers = rw_buffers;
    info.num_readwrite_storage_textures = rw_textures;
    info.num_uniform_buffers = 1;
    info.threadcount_x = 8;
    info.threadcount_y = 8;
    info.threadcount_z = 1;
    return SDL_CreateGPUComputePipeline(device, &info);
}

static void blend(SDL_GPUColorTargetDescription *t, SDL_GPUBlendFactor src, SDL_GPUBlendFactor dst,
                  SDL_GPUBlendFactor src_alpha, SDL_GPUBlendFactor dst_alpha, SDL_GPUBlendOp alpha_op)
{
    t->blend_state.enable_blend = true;
    t->blend_state.src_color_blendfactor = src;
    t->blend_state.dst_color_blendfactor = dst;
    t->blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    t->blend_state.src_alpha_blendfactor = src_alpha;
    t->blend_state.dst_alpha_blendfactor = dst_alpha;
    t->blend_state.alpha_blend_op = alpha_op;
}

/* The targets as a polygon draws them (native3d.hlsl says what each holds): those of `out` (OUT_*); with
 * `colours` off only the depth and stencil. */
static void polygon_targets(SDL_GPUColorTargetDescription *t, int colours, int depth_written, int blending, int out)
{
    const SDL_GPUColorComponentFlags all =
        SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    memset(t, 0, sizeof(*t) * TARGETS);
    for (int i = 0; i < TARGETS; ++i) {
        t[i].format = formats[i];
        t[i].blend_state.enable_color_write_mask = true;
        t[i].blend_state.color_write_mask = colours && (target_output[i] & ~out) == 0 ? all : 0;
    }
    /* the colour over what was there by the shader's share; how much of the first colour shows, less */
    blend(&t[0], SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ZERO,
          SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDOP_ADD);
    /* the first colour on an empty pixel, kept once there */
    blend(&t[1], SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA, SDL_GPU_BLENDFACTOR_ONE,
          SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD);
    /* the fog bit, the opaque polygon's ID, edge and a clip volume owner's: written where the shader's alpha is 1 */
    for (int i = 2; i <= 6; i += i == 3 ? 3 : 1) {
        blend(&t[i], SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE,
              SDL_GPU_BLENDFACTOR_ZERO, SDL_GPU_BLENDOP_ADD);
    }
    /* translucent and over the 2D replaced; the alpha the largest, replaced without the DS's blending */
    blend(&t[4], SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ZERO, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ZERO,
          blending ? SDL_GPU_BLENDOP_MAX : SDL_GPU_BLENDOP_ADD);
    t[5].blend_state.color_write_mask = colours && depth_written && (out & OUT_DEPTH) ? SDL_GPU_COLORCOMPONENT_R : 0;
}

/* A KH2 effect's targets: its colour blended into the colour target alone as its GS byte says (the shader's colour
 * premultiplied by its alpha), what the colour target's alpha holds kept; the depth target written with the
 * depth; nothing else -- its pixels keep the world's IDs, fog and flags. */
static void effect_targets(SDL_GPUColorTargetDescription *t, int effect, int depth_written, int out)
{
    const SDL_GPUColorComponentFlags all =
        SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    SDL_GPUBlendFactor src = SDL_GPU_BLENDFACTOR_ONE, dst = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    SDL_GPUBlendOp op = SDL_GPU_BLENDOP_ADD;
    memset(t, 0, sizeof(*t) * TARGETS);
    for (int i = 0; i < TARGETS; ++i) {
        t[i].format = formats[i];
        t[i].blend_state.enable_color_write_mask = true;
        t[i].blend_state.color_write_mask = 0;
    }
    switch (effect) {
    case EFFECT_ADD: /* Cs As + Cd */ dst = SDL_GPU_BLENDFACTOR_ONE; break;
    case EFFECT_SUBTRACT: /* Cd - Cs As */
        dst = SDL_GPU_BLENDFACTOR_ONE;
        op = SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
        break;
    case EFFECT_DARKEN: /* Cd (1 - As) */ src = SDL_GPU_BLENDFACTOR_ZERO; break;
    case EFFECT_REPLACE: /* Cs As */ dst = SDL_GPU_BLENDFACTOR_ZERO; break;
    default: /* Cs As + Cd (1 - As) */ break;
    }
    if (effect != EFFECT_DEPTH_ONLY) {
        t[0].blend_state.color_write_mask = all;
        t[0].blend_state.enable_blend = true;
        t[0].blend_state.src_color_blendfactor = src;
        t[0].blend_state.dst_color_blendfactor = dst;
        t[0].blend_state.color_blend_op = op;
        t[0].blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        t[0].blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        t[0].blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    }
    t[5].blend_state.color_write_mask = depth_written && (out & OUT_DEPTH) ? SDL_GPU_COLORCOMPONENT_R : 0;
}

/* An enhanced shadow's receiver's targets (raster3d.hlsl plot): the colour there mixed towards the shader's by its
 * share (the shader's premultiplied), the colour target's alpha and every other target kept, as no translucent pixel
 * is made. */
static void receiver_targets(SDL_GPUColorTargetDescription *t)
{
    memset(t, 0, sizeof(*t) * TARGETS);
    for (int i = 0; i < TARGETS; ++i) {
        t[i].format = formats[i];
        t[i].blend_state.enable_color_write_mask = true;
        t[i].blend_state.color_write_mask = 0;
    }
    t[0].blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B;
    blend(&t[0], SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ZERO,
          SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD);
}

/* A KH2 effect polygon's EFFECT_*: its GS ALPHA byte (in `pltt`) as the five the effects use; another byte drawn as
 * the plain blend, said once. */
static int effect_blend(const KhdaysG3dPolygon *p)
{
    static int said;
    if (p->flags & KHDAYS_G3D_EFFECT_DEPTH_ONLY) {
        return EFFECT_DEPTH_ONLY;
    }
    switch (p->pltt & 0xffu) {
    case 0x44: return EFFECT_ALPHA;
    case 0x48: return EFFECT_ADD;
    case 0x42: return EFFECT_SUBTRACT;
    case 0x41: /* a ribbon's AlphaMode 3: KH2 HD's applyALPHA (0x6e041c) gives it 0x42's op and factors */
        return EFFECT_SUBTRACT;
    case 0x46: return EFFECT_DARKEN;
    case 0x88: return EFFECT_REPLACE;
    default:
        if (!said) {
            said = 1;
            fprintf(stderr, "native 3D: a KH2 effect's GS blend %02x drawn as 44 (said once)\n",
                    (unsigned)(p->pltt & 0xffu));
        }
        return EFFECT_ALPHA;
    }
}

static SDL_GPUStencilOpState stencil_ops(SDL_GPUCompareOp compare, SDL_GPUStencilOp pass, SDL_GPUStencilOp depth_fail)
{
    SDL_GPUStencilOpState s;
    s.fail_op = SDL_GPU_STENCILOP_KEEP;
    s.pass_op = pass;
    s.depth_fail_op = depth_fail;
    s.compare_op = compare;
    return s;
}

static SDL_GPUGraphicsPipeline *make_graphics(SDL_GPUShader *vs, SDL_GPUShader *ps,
                                              const SDL_GPUColorTargetDescription *targets,
                                              SDL_GPUCompareOp depth_compare, int depth_write,
                                              SDL_GPUStencilOpState stencil, Uint8 compare_mask, Uint8 write_mask)
{
    SDL_GPUGraphicsPipelineCreateInfo info;
    SDL_GPUVertexBufferDescription buffer;
    SDL_GPUVertexAttribute corner;
    SDL_zero(info);
    if (vs == polygon_vs) {
        /* each corner: its vertex and its polygon */
        SDL_zero(buffer);
        SDL_zero(corner);
        buffer.slot = 0;
        buffer.pitch = 2 * sizeof(uint32_t);
        buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        corner.location = 0;
        corner.buffer_slot = 0;
        corner.format = SDL_GPU_VERTEXELEMENTFORMAT_UINT2;
        corner.offset = 0;
        info.vertex_input_state.vertex_buffer_descriptions = &buffer;
        info.vertex_input_state.num_vertex_buffers = 1;
        info.vertex_input_state.vertex_attributes = &corner;
        info.vertex_input_state.num_vertex_attributes = 1;
    }
    info.vertex_shader = vs;
    info.fragment_shader = ps;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.depth_stencil_state.compare_op = depth_compare;
    info.depth_stencil_state.enable_depth_test = true;
    info.depth_stencil_state.enable_depth_write = depth_write != 0;
    info.depth_stencil_state.enable_stencil_test = true;
    info.depth_stencil_state.front_stencil_state = stencil;
    info.depth_stencil_state.back_stencil_state = stencil;
    info.depth_stencil_state.compare_mask = compare_mask;
    info.depth_stencil_state.write_mask = write_mask;
    info.target_info.color_target_descriptions = targets;
    info.target_info.num_color_targets = TARGETS;
    info.target_info.depth_stencil_format = depth_format;
    info.target_info.has_depth_stencil_target = true;
    return SDL_CreateGPUGraphicsPipeline(device, &info);
}

/* The pipeline of `key` made (not kept): its targets, depth and stencil by the key's bits. */
static SDL_GPUGraphicsPipeline *make_pipeline(int key, int batch)
{
    static const SDL_GPUCompareOp depth_ops[4] = {SDL_GPU_COMPAREOP_LESS, SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
                                                  SDL_GPU_COMPAREOP_ALWAYS,
                                                  SDL_GPU_COMPAREOP_LESS_OR_EQUAL}; /* the key's 2 bits */
    {
        const int compare = key & 3, write = (key >> 2) & 1, rules = (key >> 3) & 7, blending = (key >> 6) & 1;
        const int out = (key >> 7) & (OUTPUTS - 1), z = (key >> 12) & 1, effect = key >> 13;
        SDL_GPUColorTargetDescription t[TARGETS];
        SDL_GPUStencilOpState s;
        Uint8 compare_mask = 0xff, write_mask = 0x7f;
        switch (rules) {
        case STENCIL_SAME_ID:
            s = stencil_ops(SDL_GPU_COMPAREOP_NOT_EQUAL, SDL_GPU_STENCILOP_REPLACE, SDL_GPU_STENCILOP_KEEP);
            compare_mask = 0x7f;
            break;
        case STENCIL_MASK:
            s = stencil_ops(SDL_GPU_COMPAREOP_ALWAYS, SDL_GPU_STENCILOP_KEEP, SDL_GPU_STENCILOP_REPLACE);
            write_mask = 0x80;
            break;
        case STENCIL_SHADOW_PRE:
            s = stencil_ops(SDL_GPU_COMPAREOP_EQUAL, SDL_GPU_STENCILOP_ZERO, SDL_GPU_STENCILOP_KEEP);
            compare_mask = 0xbf;
            write_mask = 0x80;
            break;
        case STENCIL_SHADOW:
            s = stencil_ops(SDL_GPU_COMPAREOP_EQUAL, SDL_GPU_STENCILOP_REPLACE, SDL_GPU_STENCILOP_KEEP);
            compare_mask = 0x80;
            break;
        case STENCIL_EFFECT:
            s = stencil_ops(SDL_GPU_COMPAREOP_ALWAYS, SDL_GPU_STENCILOP_KEEP, SDL_GPU_STENCILOP_KEEP);
            write_mask = 0;
            break;
        case STENCIL_RECEIVER:
            /* its receiver's opaque ID with neither the translucent bit nor a receiver's there (raster3d.hlsl: a
             * receiver's trans_id 63); the mask's bit marks it, cleared once the receivers are drawn (build) */
            s = stencil_ops(SDL_GPU_COMPAREOP_EQUAL, SDL_GPU_STENCILOP_INVERT, SDL_GPU_STENCILOP_KEEP);
            write_mask = 0x80;
            break;
        default: /* STENCIL_OPAQUE, STENCIL_ANY_ID */
            s = stencil_ops(SDL_GPU_COMPAREOP_ALWAYS, SDL_GPU_STENCILOP_REPLACE, SDL_GPU_STENCILOP_KEEP);
            break;
        }
        /* (an enhanced shadow's receiver: on its receiver's ID, or over a KH2 map's alpha pass, STENCIL_EFFECT's) */
        const int receiving = effect == EFFECT_NONE && (rules == STENCIL_RECEIVER || rules == STENCIL_EFFECT);
        if (effect == EFFECT_SEQUENCE) {
            polygon_targets(t, 1, write, 1, out);
            /* (KH2's glare mark there kept, as raster3d.hlsl plot_sequence) */
            t[4].blend_state.color_write_mask &= (SDL_GPUColorComponentFlags)~SDL_GPU_COLORCOMPONENT_B;
        } else if (effect != EFFECT_NONE) {
            effect_targets(t, effect, write, out);
        } else if (receiving) {
            receiver_targets(t);
        } else {
            polygon_targets(t, rules != STENCIL_MASK && rules != STENCIL_SHADOW_PRE, write, blending, out);
        }
        SDL_GPUShader *ps = effect == EFFECT_SEQUENCE ? sequence_ps
                            : effect != EFFECT_NONE   ? (z ? effect_ps_z : effect_ps)
                            : receiving               ? receiver_ps
                            : z                       ? polygon_ps_z
                                                      : polygon_ps;
        return make_graphics(batch ? batch_vs : polygon_vs, ps, t, depth_ops[compare], write, s, compare_mask,
                             write_mask);
    }
}

/* --- Pipelines made at startup -----------------------------------------------------------------------------
 * KH2 draws with a fixed set of small shaders loaded once (Axa::GX::GXDevice::RSXDeviceImpl::createShaders 0x69b8b8,
 * one picked a draw by setShader 0x696240) and compiles nothing while playing. So here: a small pixel shader for each
 * kind of polygon (native3d.hlsl), and every pipeline the draws can ask for made by a thread as the port starts,
 * from a fixed set (fixed_keys); a draw takes it from there, or makes its own if the thread has not come to it. */
static SDL_Thread *ahead_thread;
static SDL_AtomicInt ahead_stop;

/* The key whose pipeline draws `key`: the targets an effect writes are the colour's and the depth's alone
 * (effect_targets), a receiver's the colour's (receiver_targets), so neither has outputs nor the DS's blending;
 * a polygon writes every target (those a picture leaves out are neither loaded nor stored: khdays_native3d_draw) */
static int canonical(int key)
{
    const int effect = key >> 13, rules = (key >> 3) & 7;
    key &= ~((OUTPUTS - 1) << 7);
    if (effect == EFFECT_SEQUENCE)
        return key | (OUTPUTS - 1) << 7;
    if (effect != EFFECT_NONE)
        return (key & ~(1 << 6)) | OUT_DEPTH << 7;
    if (rules == STENCIL_RECEIVER || rules == STENCIL_EFFECT) /* (a receiver: STENCIL_EFFECT's over an alpha pass) */
        return key & ~(1 << 6) & ~Z_BIT;
    return key | (OUTPUTS - 1) << 7;
}

/* Every key build() can ask for (key * 2 + batch, canonical), into `keys`; their count */
#define FIXED_MOST 512
static int fixed_keys(int *keys)
{
    int n = 0;
    for (int blending = 0; blending < 2; ++blending) {
        for (int test = DEPTH_LESS; test <= DEPTH_LEQUAL; ++test) {
            const int marker = test == DEPTH_ALWAYS; /* (a selection marker's: no test written) */
            for (int z = 0; z < (test == DEPTH_EQUAL ? 1 : 2); ++z) {
                for (int batch = 0; batch < 2; ++batch) {
                    keys[n++] = KEY(test, !marker, STENCIL_OPAQUE, blending, 0, z) * 2 + batch;
                    for (int write = 0; write <= !marker; ++write)
                        keys[n++] = KEY(test, write, STENCIL_ANY_ID, blending, 0, z) * 2 + batch;
                }
                for (int write = 0; write <= !marker; ++write) {
                    keys[n++] = KEY(test, write, STENCIL_SAME_ID, blending, 0, z) * 2;
                    keys[n++] = KEY(test, write, STENCIL_SHADOW, blending, 0, z) * 2;
                }
                keys[n++] = KEY(test, 0, STENCIL_MASK, blending, 0, z) * 2;
            }
        }
        for (int z = 0; z < 2; ++z)
            keys[n++] = KEY(DEPTH_ALWAYS, 0, STENCIL_SHADOW_PRE, blending, 0, z) * 2;
    }
    for (int effect = EFFECT_ALPHA; effect <= EFFECT_DEPTH_ONLY; ++effect)
        for (int test = DEPTH_LESS; test <= DEPTH_LEQUAL; ++test)
            for (int write = 0; write < 2; ++write)
                for (int z = 0; z < (test == DEPTH_EQUAL ? 1 : 2); ++z)
                    for (int batch = 0; batch < (test == DEPTH_EQUAL ? 1 : 2); ++batch)
                        keys[n++] = EFFECT_KEY(KEY(test, write, STENCIL_EFFECT, 0, 0, z), effect) * 2 + batch;
    keys[n++] = SEQUENCE_KEY(DEPTH_LESS, 0) * 2;
    keys[n++] = SEQUENCE_KEY(DEPTH_LESS, 1) * 2;
    keys[n++] = SEQUENCE_KEY(DEPTH_ALWAYS, 0) * 2;
    keys[n++] = KEY(DEPTH_EQUAL, 0, STENCIL_RECEIVER, 0, 0, 0) * 2;
    keys[n++] = KEY(DEPTH_LEQUAL, 0, STENCIL_EFFECT, 0, 0, 0) * 2;
    for (int i = 0; i < n; ++i)
        keys[i] = canonical(keys[i] >> 1) * 2 + (keys[i] & 1);
    return n;
}

/* The key's pipeline, kept: the one made at startup, or made now (by either thread: the first kept). */
static SDL_GPUGraphicsPipeline *keep_pipeline(int key, int batch, int *made)
{
    void **slot = (void **)(batch ? &batch_pipelines[key] : &polygon_pipelines[key]);
    SDL_GPUGraphicsPipeline *p = (SDL_GPUGraphicsPipeline *)SDL_GetAtomicPointer(slot);
    *made = 0;
    if (p != NULL)
        return p;
    p = make_pipeline(key, batch);
    if (p == NULL)
        return NULL;
    if (!SDL_CompareAndSwapAtomicPointer(slot, NULL, p)) {
        SDL_ReleaseGPUGraphicsPipeline(device, p);
        return (SDL_GPUGraphicsPipeline *)SDL_GetAtomicPointer(slot);
    }
    *made = 1;
    return p;
}

static int SDLCALL make_ahead(void *unused)
{
    static int keys[FIXED_MOST];
    const Uint64 start = SDL_GetTicksNS();
    const int n = fixed_keys(keys);
    int made = 0;
    (void)unused;
    for (int i = 0; i < n && !SDL_GetAtomicInt(&ahead_stop); ++i) {
        int now;
        keep_pipeline(keys[i] >> 1, keys[i] & 1, &now);
        made += now;
    }
    const double took = (double)(SDL_GetTicksNS() - start) / 1e6;
    khdays_log("gpu3d: the 3D's %d pipelines made at startup (%d by this thread) in %.0f ms, %.1f ms each", n, made,
               took, made > 0 ? took / made : 0.0);
    return 0;
}

static void start_ahead(void)
{
    SDL_SetAtomicInt(&ahead_stop, 0);
    ahead_thread = SDL_CreateThread(make_ahead, "3D pipelines", NULL);
}

static void stop_ahead(void)
{
    if (ahead_thread == NULL)
        return;
    SDL_SetAtomicInt(&ahead_stop, 1);
    SDL_WaitThread(ahead_thread, NULL);
    ahead_thread = NULL;
}

static SDL_GPUGraphicsPipeline *pipeline_for(int key, int batch)
{
    int made;
    const Uint64 start = SDL_GetTicksNS();
    key = canonical(key);
    SDL_GPUGraphicsPipeline *p = keep_pipeline(key, batch, &made);
    if (made) {
        static int said;
        const Uint64 took = SDL_GetTicksNS() - start;
        if (took > 20000000u || said++ < 8)
            khdays_log("gpu3d: 3D pipeline %d (%s) made while drawing in %.1f ms", key, batch ? "batch" : "polygon",
                       (double)took / 1e6);
    }
    return p;
}

static SDL_GPUGraphicsPipeline *polygon_pipeline(int key)
{
    return pipeline_for(key, 0);
}

/* The rear plane's triangle over the whole target (the clear image's: writing the targets of `out`), and the
 * same clearing a stencil bit. */
static SDL_GPUGraphicsPipeline *make_full(int clear_bit, int out)
{
    SDL_GPUColorTargetDescription t[TARGETS];
    memset(t, 0, sizeof(t));
    for (int i = 0; i < TARGETS; ++i) {
        t[i].format = formats[i];
        t[i].blend_state.enable_color_write_mask = clear_bit != 0 || (target_output[i] & ~out) != 0;
    }
    if (clear_bit != 0) {
        return make_graphics(rear_vs, rear_ps, t, SDL_GPU_COMPAREOP_ALWAYS, 0,
                             stencil_ops(SDL_GPU_COMPAREOP_ALWAYS, SDL_GPU_STENCILOP_ZERO, SDL_GPU_STENCILOP_ZERO),
                             0xff, (Uint8)clear_bit);
    }
    return make_graphics(rear_vs, rear_ps, t, SDL_GPU_COMPAREOP_ALWAYS, 1,
                         stencil_ops(SDL_GPU_COMPAREOP_ALWAYS, SDL_GPU_STENCILOP_REPLACE, SDL_GPU_STENCILOP_REPLACE),
                         0xff, 0xff);
}

/* The clip volumes' inside (native3d_inside.hlsl) over the whole target, replacing what the targets of `out` hold as
 * an opaque pixel would, but for the polygon ID, the edge, the depth and the stencil (the rear plane's). */
static SDL_GPUGraphicsPipeline *make_inside(int out)
{
    SDL_GPUColorTargetDescription t[TARGETS];
    memset(t, 0, sizeof(t));
    for (int i = 0; i < TARGETS; ++i) {
        t[i].format = formats[i];
        t[i].blend_state.enable_color_write_mask = true;
        t[i].blend_state.color_write_mask = i != 3 && i < 5 && (target_output[i] & ~out) == 0
                                                ? SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G |
                                                      SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A
                                                : 0;
    }
    return make_graphics(rear_vs, inside_ps, t, SDL_GPU_COMPAREOP_ALWAYS, 0,
                         stencil_ops(SDL_GPU_COMPAREOP_ALWAYS, SDL_GPU_STENCILOP_KEEP, SDL_GPU_STENCILOP_KEEP), 0xff,
                         0);
}

static SDL_GPUTexture *make_texture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int w, int h)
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

static void drop_targets(void)
{
    for (int i = 0; i < TARGETS; ++i) {
        if (target[i] != NULL) {
            SDL_ReleaseGPUTexture(device, target[i]);
            target[i] = NULL;
        }
    }
    if (depth != NULL) {
        SDL_ReleaseGPUTexture(device, depth);
        depth = NULL;
    }
    target_w = target_h = 0;
}

static void swap_spare(void)
{
    SDL_GPUTexture *t;
    int n;
    for (int i = 0; i < TARGETS; ++i) {
        t = target[i];
        target[i] = spare_target[i];
        spare_target[i] = t;
    }
    t = depth;
    depth = spare_depth;
    spare_depth = t;
    n = target_w;
    target_w = spare_w;
    spare_w = n;
    n = target_h;
    target_h = spare_h;
    spare_h = n;
}

static void drop_spare(void)
{
    swap_spare();
    drop_targets();
    swap_spare();
}

void khdays_native3d_keep_two(int on)
{
    keep_two = on != 0;
    if (!keep_two && device != NULL) {
        drop_spare();
    }
}

static int make_targets(int w, int h)
{
    if (w == target_w && h == target_h && depth != NULL) {
        return 1;
    }
    if (keep_two && w == spare_w && h == spare_h && spare_depth != NULL) {
        swap_spare();
        return 1;
    }
    if (keep_two && depth != NULL) {
        drop_spare(); /* the size drawn last kept aside, the one before it let go */
        swap_spare();
    }
    drop_targets();
    for (int i = 0; i < TARGETS; ++i) {
        target[i] = make_texture(formats[i], target_usage(), w, h);
        if (target[i] == NULL) {
            drop_targets();
            return 0;
        }
    }
    depth = make_texture(depth_format, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, w, h);
    if (depth == NULL) {
        drop_targets();
        return 0;
    }
    target_w = w;
    target_h = h;
    return 1;
}

/* The clip volumes' words (clip3d.hlsl writes them, the polygons' and the pack's shaders read them) */
static SDL_GPUBuffer *make_clip_buffer(Uint32 size)
{
    SDL_GPUBufferCreateInfo info;
    SDL_zero(info);
    info.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ |
                 SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE;
    info.size = size;
    return SDL_CreateGPUBuffer(device, &info);
}

static SDL_GPUBuffer *make_corner_buffer(Uint32 size)
{
    SDL_GPUBufferCreateInfo info;
    SDL_zero(info);
    info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    info.size = size;
    return SDL_CreateGPUBuffer(device, &info);
}

void khdays_native3d_close(void)
{
    if (device == NULL) {
        return;
    }
    stop_ahead();
    drop_targets();
    drop_spare();
    for (int i = 0; i < KEYS; ++i) {
        if (polygon_pipelines[i] != NULL) {
            SDL_ReleaseGPUGraphicsPipeline(device, polygon_pipelines[i]);
            polygon_pipelines[i] = NULL;
        }
        if (batch_pipelines[i] != NULL) {
            SDL_ReleaseGPUGraphicsPipeline(device, batch_pipelines[i]);
            batch_pipelines[i] = NULL;
        }
    }
    if (finish != NULL)
        SDL_ReleaseGPUComputePipeline(device, finish);
    if (batch_vs != NULL)
        SDL_ReleaseGPUShader(device, batch_vs);
    SDL_ReleaseGPUBuffer(device, mesh_buffer);
    SDL_ReleaseGPUBuffer(device, batch_buffer);
    SDL_ReleaseGPUBuffer(device, base_buffer);
    SDL_ReleaseGPUBuffer(device, posed_buffer);
    SDL_ReleaseGPUTransferBuffer(device, batch_upload);
    finish = NULL;
    batch_vs = NULL;
    mesh_buffer = batch_buffer = base_buffer = posed_buffer = NULL;
    batch_upload = NULL;
    mesh_buffer_size = batch_buffer_size = base_buffer_size = posed_buffer_size = batch_upload_size = 0;
    meshes_uploaded = 0;
    SDL_free(bases);
    bases = NULL;
    bases_room = 0;
    for (int i = 0; i < OUTPUTS; ++i) {
        if (rears[i] != NULL) {
            SDL_ReleaseGPUGraphicsPipeline(device, rears[i]);
            rears[i] = NULL;
        }
        if (insides[i] != NULL) {
            SDL_ReleaseGPUGraphicsPipeline(device, insides[i]);
            insides[i] = NULL;
        }
    }
    if (clear_masks != NULL)
        SDL_ReleaseGPUGraphicsPipeline(device, clear_masks);
    if (clear_translucent != NULL)
        SDL_ReleaseGPUGraphicsPipeline(device, clear_translucent);
    if (pack != NULL)
        SDL_ReleaseGPUComputePipeline(device, pack);
    if (clip_pass != NULL)
        SDL_ReleaseGPUComputePipeline(device, clip_pass);
    if (clip_surface != NULL)
        SDL_ReleaseGPUComputePipeline(device, clip_surface);
    if (inside_ps != NULL)
        SDL_ReleaseGPUShader(device, inside_ps);
    if (clip_buffer != NULL)
        SDL_ReleaseGPUBuffer(device, clip_buffer);
    if (polygon_vs != NULL)
        SDL_ReleaseGPUShader(device, polygon_vs);
    if (polygon_ps != NULL)
        SDL_ReleaseGPUShader(device, polygon_ps);
    if (polygon_ps_z != NULL)
        SDL_ReleaseGPUShader(device, polygon_ps_z);
    if (effect_ps != NULL)
        SDL_ReleaseGPUShader(device, effect_ps);
    if (effect_ps_z != NULL)
        SDL_ReleaseGPUShader(device, effect_ps_z);
    if (receiver_ps != NULL)
        SDL_ReleaseGPUShader(device, receiver_ps);
    if (sequence_ps != NULL)
        SDL_ReleaseGPUShader(device, sequence_ps);
    if (rear_vs != NULL)
        SDL_ReleaseGPUShader(device, rear_vs);
    if (rear_ps != NULL)
        SDL_ReleaseGPUShader(device, rear_ps);
    if (corner_buffer != NULL)
        SDL_ReleaseGPUBuffer(device, corner_buffer);
    clear_masks = clear_translucent = NULL;
    pack = clip_pass = clip_surface = NULL;
    polygon_vs = polygon_ps = polygon_ps_z = rear_vs = rear_ps = inside_ps = NULL;
    effect_ps = effect_ps_z = receiver_ps = sequence_ps = NULL;
    clip_buffer = NULL;
    clip_buffer_size = 0;
    corner_buffer = NULL;
    corner_buffer_size = 0;
    SDL_free(corners);
    SDL_free(draws);
    SDL_free(run);
    corners = NULL;
    draws = NULL;
    run = NULL;
    run_count = run_room = 0;
    corner_room = corner_count = 0;
    draw_room = draw_count = 0;
    device = NULL;
}

int khdays_native3d_open(SDL_GPUDevice *d)
{
    device = d;
    polygon_vs =
        make_shader(native3d_vs_dxil, native3d_vs_dxil_size, native3d_vs_spirv, native3d_vs_spirv_size, native3d_vs_msl,
                    native3d_vs_msl_size, NATIVE3D_VS_ENTRY, SDL_GPU_SHADERSTAGE_VERTEX, 0, 4, 1);
    polygon_ps =
        make_shader(native3d_ps_dxil, native3d_ps_dxil_size, native3d_ps_spirv, native3d_ps_spirv_size, native3d_ps_msl,
                    native3d_ps_msl_size, NATIVE3D_PS_ENTRY, SDL_GPU_SHADERSTAGE_FRAGMENT, KHDAYS_ATLAS_BINDINGS, 7, 1);
    polygon_ps_z = make_shader(native3d_z_ps_dxil, native3d_z_ps_dxil_size, native3d_z_ps_spirv,
                               native3d_z_ps_spirv_size, native3d_z_ps_msl, native3d_z_ps_msl_size, NATIVE3D_Z_PS_ENTRY,
                               SDL_GPU_SHADERSTAGE_FRAGMENT, KHDAYS_ATLAS_BINDINGS, 7, 1);
    effect_ps = make_shader(native3d_effect_ps_dxil, native3d_effect_ps_dxil_size, native3d_effect_ps_spirv,
                            native3d_effect_ps_spirv_size, native3d_effect_ps_msl, native3d_effect_ps_msl_size,
                            NATIVE3D_EFFECT_PS_ENTRY, SDL_GPU_SHADERSTAGE_FRAGMENT, KHDAYS_ATLAS_BINDINGS, 7, 1);
    effect_ps_z = make_shader(native3d_effect_z_ps_dxil, native3d_effect_z_ps_dxil_size, native3d_effect_z_ps_spirv,
                              native3d_effect_z_ps_spirv_size, native3d_effect_z_ps_msl, native3d_effect_z_ps_msl_size,
                              NATIVE3D_EFFECT_Z_PS_ENTRY, SDL_GPU_SHADERSTAGE_FRAGMENT, KHDAYS_ATLAS_BINDINGS, 7, 1);
    receiver_ps = make_shader(native3d_receiver_ps_dxil, native3d_receiver_ps_dxil_size, native3d_receiver_ps_spirv,
                              native3d_receiver_ps_spirv_size, native3d_receiver_ps_msl, native3d_receiver_ps_msl_size,
                              NATIVE3D_RECEIVER_PS_ENTRY, SDL_GPU_SHADERSTAGE_FRAGMENT, KHDAYS_ATLAS_BINDINGS, 7, 1);
    sequence_ps = make_shader(native3d_sequence_ps_dxil, native3d_sequence_ps_dxil_size, native3d_sequence_ps_spirv,
                              native3d_sequence_ps_spirv_size, native3d_sequence_ps_msl, native3d_sequence_ps_msl_size,
                              NATIVE3D_SEQUENCE_PS_ENTRY, SDL_GPU_SHADERSTAGE_FRAGMENT, KHDAYS_ATLAS_BINDINGS, 8, 1);
    rear_vs = make_shader(native3d_rear_vs_dxil, native3d_rear_vs_dxil_size, native3d_rear_vs_spirv,
                          native3d_rear_vs_spirv_size, native3d_rear_vs_msl, native3d_rear_vs_msl_size,
                          NATIVE3D_REAR_VS_ENTRY, SDL_GPU_SHADERSTAGE_VERTEX, 0, 0, 0);
    rear_ps = make_shader(native3d_rear_ps_dxil, native3d_rear_ps_dxil_size, native3d_rear_ps_spirv,
                          native3d_rear_ps_spirv_size, native3d_rear_ps_msl, native3d_rear_ps_msl_size,
                          NATIVE3D_REAR_PS_ENTRY, SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 4, 1);
    inside_ps = make_shader(native3d_inside_ps_dxil, native3d_inside_ps_dxil_size, native3d_inside_ps_spirv,
                            native3d_inside_ps_spirv_size, native3d_inside_ps_msl, native3d_inside_ps_msl_size,
                            NATIVE3D_INSIDE_PS_ENTRY, SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 7, 1);
    pack = make_compute(native3d_pack_cs_dxil, native3d_pack_cs_dxil_size, native3d_pack_cs_spirv,
                        native3d_pack_cs_spirv_size, native3d_pack_cs_msl, native3d_pack_cs_msl_size,
                        NATIVE3D_PACK_CS_ENTRY, 1, 0, TARGETS + 1); /* (all the targets but the owners') */
    clip_pass = make_compute(clip3d_cs_dxil, clip3d_cs_dxil_size, clip3d_cs_spirv, clip3d_cs_spirv_size, clip3d_cs_msl,
                             clip3d_cs_msl_size, CLIP3D_CS_ENTRY, 4, 1, 0);
    clip_surface = make_compute(clip3d_surface_cs_dxil, clip3d_surface_cs_dxil_size, clip3d_surface_cs_spirv,
                                clip3d_surface_cs_spirv_size, clip3d_surface_cs_msl, clip3d_surface_cs_msl_size,
                                CLIP3D_SURFACE_CS_ENTRY, 2, 0, 2);
    batch_vs = make_shader(native3d_batch_vs_dxil, native3d_batch_vs_dxil_size, native3d_batch_vs_spirv,
                           native3d_batch_vs_spirv_size, native3d_batch_vs_msl, native3d_batch_vs_msl_size,
                           NATIVE3D_BATCH_VS_ENTRY, SDL_GPU_SHADERSTAGE_VERTEX, 0, 4, 2);
    finish = make_compute(native3d_finish_cs_dxil, native3d_finish_cs_dxil_size, native3d_finish_cs_spirv,
                          native3d_finish_cs_spirv_size, native3d_finish_cs_msl, native3d_finish_cs_msl_size,
                          NATIVE3D_FINISH_CS_ENTRY, 4, 2, 0);
    depth_format = SDL_GPUTextureSupportsFormat(device, SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT, SDL_GPU_TEXTURETYPE_2D,
                                                SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)
                       ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT
                       : SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT;
    for (int i = 0; i < TARGETS; ++i) {
        if (!SDL_GPUTextureSupportsFormat(device, formats[i], SDL_GPU_TEXTURETYPE_2D, target_usage())) {
            khdays_native3d_close();
            return SDL_SetError("the card cannot draw into and read target %d's format", i);
        }
    }
    if (polygon_vs != NULL && polygon_ps != NULL && polygon_ps_z != NULL && rear_vs != NULL && rear_ps != NULL) {
        clear_masks = make_full(0x80, 0);
        clear_translucent = make_full(0x40, 0);
    }
    corner_buffer_size = 1u << 16;
    corner_buffer = make_corner_buffer(corner_buffer_size);
    clip_buffer_size = 16u;
    clip_buffer = make_clip_buffer(clip_buffer_size);
    if (polygon_vs == NULL || polygon_ps == NULL || polygon_ps_z == NULL || effect_ps == NULL || effect_ps_z == NULL ||
        receiver_ps == NULL || sequence_ps == NULL || rear_vs == NULL || rear_ps == NULL || inside_ps == NULL ||
        pack == NULL || clip_pass == NULL || clip_surface == NULL || batch_vs == NULL || finish == NULL ||
        clear_masks == NULL || clear_translucent == NULL || corner_buffer == NULL || clip_buffer == NULL) {
        char why[256];
        SDL_strlcpy(why, SDL_GetError(), sizeof(why));
        khdays_native3d_close();
        return SDL_SetError("%s", why);
    }
    start_ahead();
    return 1;
}

/* 1: khdays_native3d_count as before the clip volumes and receivers were drawn here (gpu_present.c compare_3d) */
static int old_count;

void khdays_native3d_set_old_count(int on)
{
    old_count = on;
}

/* Whether `p` is a native sequence's polygon that draws something: one hidden, or above or below the picture (where
 * the world's pass puts the HUD's, gpu_raster3d.c layer_of), is drawn by neither rasterizer and need not stop this */
static int drawn_sequence(const KhdaysG3dPolygon *p, int32_t hidden)
{
    return (p->flags & KHDAYS_G3D_SEQUENCE) && !(p->flags & hidden) && p->ymax >= 0.0f &&
           p->ymin < (float)KHDAYS_FRAME_H;
}

/* Whether native3d_sequence.hlsl draws `p`, a native sequence's polygon, as raster3d.hlsl does: its program one of the
 * list's, no quad taken from the scene, none over one added before it (the scene's colour, held to 255 between the two,
 * is the card's to know). The HUD's are left to raster3d.hlsl, in a pass of their own (gpu_raster3d.c glow_splits). */
static int sequence_drawable(const KhdaysG3dPolygon *p, const KhdaysSequenceImage *programs)
{
    const uint32_t program = p->pltt / 4u;
    int added = 0;
    if ((p->flags & KHDAYS_G3D_HUD) || programs == NULL || program >= KSI_3D_PROGRAMS || p->count < 3 ||
        programs[program].words[KSI_OUTPUT] != p->pltt || programs[program].words[KSI_COUNT] > KSI_MAX_QUADS) {
        return 0;
    }
    for (uint32_t q = 0; q < programs[program].words[KSI_COUNT]; ++q) {
        const unsigned *quad = programs[program].words + KSI_HEADER + q * KSI_QUAD_WORDS;
        if (!(quad[KSI_FLAGS] & 4u)) {
            continue; /* its colour not drawn: a mask */
        }
        if (quad[KSI_BLEND] > 1u || (quad[KSI_BLEND] == 0u && added)) {
            return 0;
        }
        added |= quad[KSI_BLEND] == 1u;
    }
    return 1;
}

int khdays_native3d_count(const KhdaysG3dList *list, const KhdaysSequenceImage *programs, int32_t hidden,
                          uint32_t disp3dcnt, uint32_t clear_color)
{
    /* over an empty pixel the sequences' alphas add up, and each one's colour takes its share of that: the targets
     * keep the largest alpha and the first colour alone (native3d.hlsl), so only over an opaque rear plane */
    const int rear_opaque = (disp3dcnt & 0x4000u) == 0u && ((clear_color >> 16) & 31u) == 31u;
    int first_sequence = -1, clips = 0;
    if (old_count) {
        const int32_t stop = KHDAYS_G3D_SEQUENCE | KHDAYS_G3D_CLIP | (KHDAYS_G3D_SHADOW_RECEIVER & ~hidden);
        for (int i = 0; i < list->npolys; ++i) {
            if (list->polys[i].flags & stop) {
                return i;
            }
        }
        return list->npolys;
    }
    for (int i = 0; i < list->npolys; ++i) {
        clips |= (list->polys[i].flags & KHDAYS_G3D_CLIP) != 0;
        if (first_sequence < 0 && drawn_sequence(&list->polys[i], hidden) &&
            !(rear_opaque && sequence_drawable(&list->polys[i], programs))) {
            first_sequence = i;
        }
    }
    /* raster3d.hlsl resuming after a sequence could not leave out what a clip volume hides (the volumes counted here,
     * the polygons after it drawn there): such a list is all its */
    return first_sequence < 0 ? list->npolys : clips ? 0 : first_sequence;
}

static int corners_for(uint32_t more)
{
    if (corner_count + more > corner_room) {
        const uint32_t room = (corner_count + more) * 2u;
        uint32_t *grown = (uint32_t *)SDL_realloc(corners, (size_t)room * 2u * sizeof(uint32_t));
        if (grown == NULL) {
            return 0;
        }
        corners = grown;
        corner_room = room;
    }
    return 1;
}

static Draw *new_draw(int key, uint8_t reference, int alone)
{
    Draw *d;
    if (draw_count == draw_room) {
        const int room = draw_room > 0 ? draw_room * 2 : 256;
        Draw *grown = (Draw *)SDL_realloc(draws, (size_t)room * sizeof(Draw));
        if (grown == NULL) {
            return NULL;
        }
        draws = grown;
        draw_room = room;
    }
    d = &draws[draw_count++];
    d->first = corner_count;
    d->count = 0;
    d->key = key;
    d->reference = reference;
    d->alone = (uint8_t)alone;
    d->batch = 0;
    d->pixels = 0;
    return d;
}

/* Which of a polygon's pixels a draw takes (the corners' polygon word, bits 30-31; native3d.hlsl). */
enum { PIXELS_ALL, PIXELS_OPAQUE, PIXELS_TRANSLUCENT };

/* Polygon `index` of the list, a fan of triangles, into the last draw if it is drawn alike. */
static int add_polygon(const KhdaysG3dPolygon *p, int index, int pixels, int key, uint8_t reference, int alone)
{
    const uint32_t n = 3u * (uint32_t)(p->count - 2), word = (uint32_t)index | (uint32_t)pixels << 30;
    Draw *d = draw_count > 0 ? &draws[draw_count - 1] : NULL;
    if (!corners_for(n)) {
        return 0;
    }
    if (d == NULL || d->key != key || d->reference != reference || d->alone || alone) {
        d = new_draw(key, reference, alone);
        if (d == NULL) {
            return 0;
        }
    }
    for (int k = 1; k + 1 < p->count; ++k) {
        uint32_t *c = corners + 2u * corner_count;
        c[0] = (uint32_t)p->first;
        c[1] = word;
        c[2] = (uint32_t)(p->first + k);
        c[3] = word;
        c[4] = (uint32_t)(p->first + k + 1);
        c[5] = word;
        corner_count += 3u;
    }
    d->count += n;
    return 1;
}

static int batch_draw(int key, uint8_t reference, int which, int pixels, uint32_t first, uint32_t slots)
{
    Draw *d = new_draw(key, reference, 1);
    if (d == NULL) {
        return 0;
    }
    d->first = first;
    d->count = slots;
    d->batch = (uint8_t)which;
    d->pixels = (uint8_t)pixels;
    return 1;
}

/* The run: its opaque pixels, then its translucent ones; each first of the members with the rasterizer's depth,
 * then of those with the shader's (far_pixels: each depth its own pipeline's), every one in the list's order. A
 * member's depth decides only that, not the run (the card finds a batch slot's: native3d_batch.hlsl). */
static int flush_run(const KhdaysG3dList *list)
{
    const int split = run_near_z && far_depth != 0u; /* (else no member has far pixels) */
    for (int pass = 0; pass < 2; ++pass) {
        const int pixels = pass ? PIXELS_TRANSLUCENT : PIXELS_OPAQUE;
        const uint8_t reference = pass ? run_translucent_reference : run_opaque_reference;
        for (int far = 0; far < 1 + split; ++far) {
            const int key = (pass ? run_translucent_key : run_opaque_key) | (run_near_z && !far ? Z_BIT : 0);
            for (int k = 0; k < run_count; ++k) {
                const Member *m = &run[k];
                if (m->index < 0) {
                    if (pass && m->solid) {
                        continue;
                    }
                    if (!batch_draw(key, reference, split ? 1 + far : 3, pixels, m->first, m->slots)) {
                        return 0;
                    }
                } else if (!split || m->far == far) {
                    if (!add_polygon(&list->polys[m->index], m->index, pixels, key, reference, 0)) {
                        return 0;
                    }
                }
            }
        }
    }
    run_count = 0;
    return 1;
}

/* Polygon `index` (or, -1, `slots` batch slots from `first`) into the run, drawn alike (keys without their z bit)
 * or after it */
static int add_to_run(const KhdaysG3dList *list, int index, uint32_t first, uint32_t slots, int solid, int far,
                      int near_z, int opaque_key, uint8_t opaque_reference, int translucent_key,
                      uint8_t translucent_reference)
{
    if (run_count > 0 && (opaque_key != run_opaque_key || opaque_reference != run_opaque_reference ||
                          translucent_key != run_translucent_key ||
                          translucent_reference != run_translucent_reference || near_z != run_near_z)) {
        if (!flush_run(list)) {
            return 0;
        }
    }
    if (index < 0 && run_count > 0 && run[run_count - 1].index < 0 && run[run_count - 1].solid == solid &&
        run[run_count - 1].first + run[run_count - 1].slots == first) {
        run[run_count - 1].slots += slots; /* (the next batch's slots follow on) */
        return 1;
    }
    if (run_count == run_room) {
        const int room = run_room > 0 ? run_room * 2 : 64;
        Member *grown = (Member *)SDL_realloc(run, (size_t)room * sizeof(Member));
        if (grown == NULL) {
            return 0;
        }
        run = grown;
        run_room = room;
    }
    run[run_count].index = index;
    run[run_count].first = first;
    run[run_count].slots = slots;
    run[run_count].far = far;
    run[run_count].solid = solid;
    ++run_count;
    run_opaque_key = opaque_key;
    run_opaque_reference = opaque_reference;
    run_translucent_key = translucent_key;
    run_translucent_reference = translucent_reference;
    run_near_z = near_z;
    return 1;
}

static int kh2_depth; /* the world's depth KH2's (Params kh2_depth) */
/* ... a KH1 room's: the rasterizer's interpolation of it, as KH1's card's (frame_package.h kh2_depth_rasterized) */
static int kh2_rasterized;

/* Polygon `p` may have pixels past z / w 0.999 whose depth the shader gives by their distance (far_depth): not the
 * screen layer's (the HUD's, a marker's, an orthographic one's), a corner past it. */
static int far_pixels(const KhdaysG3dList *list, const KhdaysG3dPolygon *p)
{
    /* (a mod's sky keeps its layer's depth, behind all: bits 8-15 its layer, not the orthographic bit) */
    if (!far_depth || (p->flags & KHDAYS_G3D_SKY) ||
        (p->flags & (KHDAYS_G3D_HUD | KHDAYS_G3D_MARKER | KHDAYS_G3D_ORTHOGRAPHIC))) {
        return 0;
    }
    for (int k = 0; k < p->count; ++k) {
        if (list->verts[p->first + k].z > 0.999f) {
            return 1;
        }
    }
    return 0;
}

/* An effect batch's triangle `t` (khdays_g3d_effect_batch: its corners in clip space, w in nx) has a corner in front
 * of the camera past z / w 0.999: far_pixels of its polygon (one behind the camera is clipped off it) */
static int far_corners(const KhdaysG3dMeshTriangle *t)
{
    for (int k = 0; far_depth && k < 3; ++k) {
        if (t->corners[k].nx > 0.0f && t->corners[k].z / t->corners[k].nx > 0.999f) {
            return 1;
        }
    }
    return 0;
}

/* Whether batch polygon `p` makes no translucent pixel: a KH2 map's opaque pass (g3d_polygon.hlsli hd_texel draws what
 * its alpha test passes solid; its corners' alpha 1: khdays_g3d_batch_place), nothing of it faded. A spot's is no
 * batch. Its second draw would shade every pixel of the room again to discard it. */
static int solid_batch(const KhdaysG3dList *list, const KhdaysG3dPolygon *p)
{
    return KHDAYS_G3D_IS_KH2_MAP(p->flags) && list->batches[p->first].kind == 0 && ((p->attr >> 16) & 31u) == 31u &&
           ((p->attr >> 4) & 3u) != 3u;
}

/* The draws of the first `count` polygons, by gpu3d.c plot's rules: which pixels a polygon may make
 * translucent (texture formats with alpha, its own alpha, a mod's vertex alpha, a replacement), its depth
 * test and writes, its stencil rules. */
static int build(const KhdaysG3dList *list, int count, int32_t hidden, uint32_t disp3dcnt, int out)
{
    const int zbuffer = (list->swap_params & 2u) == 0u;
    static int said;
    const int blending = (disp3dcnt & 8u) != 0;
    int shadows = 0, masks = 0, markers = 0, lines = 0, receivers = 0;
    draw_count = 0;
    corner_count = 0;
    run_count = 0;
    for (int i = 0; i < count; ++i) {
        const uint32_t attr = list->polys[i].attr;
        shadows |= ((attr >> 4) & 3u) == 3u && ((attr >> 24) & 63u) != 0u;
        /* (an enhanced shadow's receiver falls on its receiver's ID, which the stencil must then hold) */
        shadows |= (list->polys[i].flags & KHDAYS_G3D_SHADOW_RECEIVER & ~hidden) != 0;
    }
    if (clip_count > 0 && new_draw(LAY_INSIDE, 0, 1) == NULL) {
        return 0;
    }
    for (int i = 0; i < count; ++i) {
        const KhdaysG3dPolygon *p = &list->polys[i];
        const uint32_t attr = p->attr, mode = (attr >> 4) & 3u, id = (attr >> 24) & 63u, alpha = (attr >> 16) & 31u;
        const uint32_t format = (p->tex >> 26) & 7u;
        const int textured = format != 0u && (disp3dcnt & 1u) != 0u;
        const int marker = (p->flags & KHDAYS_G3D_MARKER) != 0;
        const int sequence = (p->flags & KHDAYS_G3D_SEQUENCE) != 0;
        /* a sky at its distance (KHDAYS_G3D_SKY_DISTANCE): less or equal, its depth the shader's, as "equal" */
        const int far_sky = KHDAYS_G3D_SKY_AT_DISTANCE(p->flags);
        const int kh2_map = KHDAYS_G3D_IS_KH2_MAP(p->flags);
        /* a KH2 map's (not a sky's) depth KH2's T at each pixel's own distance (native3d.hlsl kh2_depth_at), the
         * shader's: the card's interpolation of it from the corners rounds to about its last bit, as far out as two
         * surfaces a fraction of a KH2 unit apart. A KH1 room's the card's, as KH1's (its vertex shader's z / w) */
        const int kh2_exact = kh2_depth && kh2_map && !(p->flags & KHDAYS_G3D_SKY) && !kh2_rasterized;
        const int depth_test = marker                        ? DEPTH_ALWAYS
                               : (attr & 0x4000u) || far_sky ? DEPTH_EQUAL
                               : kh2_map                     ? DEPTH_LEQUAL
                                                             : DEPTH_LESS;
        /* the rasterizer's depth (native3d_z.hlsl) only where it is the shader's: not "equal", not past 0.999 */
        const int far = p->count >= 3 && p->first >= 0 && p->first <= list->nverts - p->count && far_pixels(list, p);
        const int near_z = zbuffer && depth_test != DEPTH_EQUAL && !kh2_exact, z = near_z && !far;
        /* an opaque pixel writes the depth, a translucent one when the polygon says */
        const int write_opaque = !marker, write_translucent = !marker && (attr & 0x800u) != 0;
        /* the opaque polygon's ID only matters to shadows (not on their own ID): without them all one */
        const uint8_t opaque_reference = (uint8_t)(shadows ? id : 0u);
        const int opaque_key = KEY(depth_test, write_opaque, STENCIL_OPAQUE, blending, out, z);
        const int translucent_key =
            KEY(depth_test, write_translucent, (p->flags & KHDAYS_G3D_MOD) ? STENCIL_ANY_ID : STENCIL_SAME_ID, blending,
                out, z);
        int ok;
        if (p->flags & hidden) {
            continue; /* drawn by no one (gpu_raster3d.c hidden_flags) */
        }
        const int batched = p->count == 0 && (p->flags & KHDAYS_G3D_MOD) && batch_list == list && p->first >= 0 &&
                            p->first < list->nbatches;
        if (batched && (p->flags & KHDAYS_G3D_EFFECT)) {
            /* a KH2 effect draw's batch: its triangles as its polygons (below), in order, a draw for each run of
             * those with far corners or without (each depth the shader's, else the rasterizer's) */
            if (receivers) {
                if ((run_count > 0 && !flush_run(list)) || new_draw(CLEAR_MASKS, 0, 1) == NULL) {
                    return 0;
                }
                receivers = 0;
            }
            const int effect_depth = (p->flags & KHDAYS_G3D_EFFECT_NO_DEPTH_TEST) ? DEPTH_ALWAYS
                                     : kh2_map                                    ? DEPTH_LEQUAL
                                                                                  : DEPTH_LESS;
            const int effect_write = (p->flags & KHDAYS_G3D_EFFECT_DEPTH_WRITE) != 0;
            const KhdaysG3dBatch *b = &list->batches[p->first];
            const int posed = b->mesh == KHDAYS_G3D_POSED && b->first <= (uint32_t)list->nposed &&
                              b->count <= (uint32_t)list->nposed - b->first;
            if (run_count > 0 && !flush_run(list)) {
                return 0;
            }
            for (uint32_t from = 0, to; from < b->count; from = to) {
                const int far_run = posed && far_corners(&list->posed[b->first + from]);
                for (to = from + 1; to < b->count && posed && far_corners(&list->posed[b->first + to]) == far_run;) {
                    ++to;
                }
                if (!batch_draw(EFFECT_KEY(KEY(effect_depth, effect_write, STENCIL_EFFECT, blending, out,
                                               zbuffer && posed && !far_run && !kh2_exact),
                                           effect_blend(p)),
                                0, 3, PIXELS_ALL, bases[2 * p->first] + from, to - from)) {
                    return 0;
                }
            }
            continue;
        }
        if (batched) {
            /* a batch's triangles: opaque mod polygons, in a run (whether a slot has far corners the card finds) */
            if (!add_to_run(list, -1, bases[2 * p->first], list->batches[p->first].count, solid_batch(list, p), 0,
                            near_z, KEY(depth_test, write_opaque, STENCIL_OPAQUE, blending, out, 0), opaque_reference,
                            KEY(depth_test, write_translucent, STENCIL_ANY_ID, blending, out, 0),
                            (uint8_t)(0x40u | id))) {
                return 0;
            }
            continue;
        }
        if (p->count < 1 || p->first < 0 || p->first > list->nverts - p->count || p->ymax < 0.0f ||
            p->ymin >= (float)KHDAYS_FRAME_H) {
            continue; /* outside the list's vertices (raster3d leaves it out too), or above or below the picture */
        }
        if (p->count < 3) {
            ++lines;
            continue;
        }
        if (p->flags & KHDAYS_G3D_CLIP) {
            continue; /* a clip volume's: counted by clip3d.hlsl, not drawn */
        }
        if (p->flags & KHDAYS_G3D_SHADOW_RECEIVER) {
            /* (sprite: its receiver's ID in bits 18-23; else in its pltt, character_shadow.c add_receivers) */
            const uint32_t receiver =
                (p->flags & KHDAYS_G3D_SHADOW_SPRITE) ? ((uint32_t)p->flags >> 18) & 63u : p->pltt & 63u;
            /* over a KH2 map's alpha pass (its attr's 0x4000 clear): where nothing nearer is, any ID (KH2's Z
             * GEQUAL), the stencil neither tested nor written */
            const int key = (attr & 0x4000u) ? KEY(DEPTH_EQUAL, 0, STENCIL_RECEIVER, blending, out, 0)
                                             : KEY(DEPTH_LEQUAL, 0, STENCIL_EFFECT, blending, out, 0);
            if ((run_count > 0 && !flush_run(list)) || !add_polygon(p, i, PIXELS_ALL, key, (uint8_t)receiver, 0)) {
                return 0;
            }
            receivers = 1;
            continue;
        }
        if (receivers) {
            /* the receivers' marks in the mask's bit cleared before anything reads it (the shadows' masks) */
            if ((run_count > 0 && !flush_run(list)) || new_draw(CLEAR_MASKS, 0, 1) == NULL) {
                return 0;
            }
            receivers = 0;
        }
        if (p->flags & KHDAYS_G3D_EFFECT) { /* a KH2 effect's: its own blend and depth rules, as sent */
            const int effect_depth = (p->flags & KHDAYS_G3D_EFFECT_NO_DEPTH_TEST) ? DEPTH_ALWAYS
                                     : far_sky                                    ? DEPTH_EQUAL
                                     : kh2_map                                    ? DEPTH_LEQUAL
                                                                                  : DEPTH_LESS;
            const int effect_write = (p->flags & KHDAYS_G3D_EFFECT_DEPTH_WRITE) != 0;
            if (run_count > 0 && !flush_run(list)) {
                return 0;
            }
            if (!add_polygon(p, i, PIXELS_ALL,
                             EFFECT_KEY(KEY(effect_depth, effect_write, STENCIL_EFFECT, blending, out,
                                            zbuffer && !far_sky && !far && !kh2_exact),
                                        effect_blend(p)),
                             0, 0)) {
                return 0;
            }
            continue;
        }
        if (!sequence && mode != 3u && alpha == 31u &&
            ((p->flags & KHDAYS_G3D_MOD) || (textured && (format == 1u || format == 6u || p->replacement >= 0)))) {
            if (!add_to_run(list, i, 0, 0, 0, far, near_z, opaque_key & ~Z_BIT, opaque_reference,
                            translucent_key & ~Z_BIT, (uint8_t)(0x40u | id))) {
                return 0;
            }
            continue;
        }
        if (run_count > 0 && !flush_run(list)) {
            return 0;
        }
        if (!sequence && mode == 3u && id == 0u) {
            if (!masks && new_draw(CLEAR_MASKS, 0, 1) == NULL) {
                return 0;
            }
            masks = 1;
            if (!add_polygon(p, i, PIXELS_ALL, KEY(depth_test, 0, STENCIL_MASK, blending, out, z), 0x80, 0)) {
                return 0;
            }
            continue;
        }
        masks = 0;
        if (marker && !markers) {
            if (new_draw(CLEAR_TRANSLUCENT, 0, 1) == NULL) {
                return 0;
            }
            markers = 1;
        }
        if (sequence) {
            ok = add_polygon(p, i, PIXELS_ALL,
                             SEQUENCE_KEY(marker ? DEPTH_ALWAYS : DEPTH_LESS, !marker && (attr & 0x800u) != 0),
                             (uint8_t)(0x40u | id), 0);
        } else if (mode == 3u) {
            ok = add_polygon(p, i, PIXELS_ALL, KEY(DEPTH_ALWAYS, 0, STENCIL_SHADOW_PRE, blending, out, z),
                             (uint8_t)(0x80u | id), 1) &&
                 add_polygon(p, i, PIXELS_ALL, KEY(depth_test, write_translucent, STENCIL_SHADOW, blending, out, z),
                             (uint8_t)(0xc0u | id), 1);
        } else if (alpha > 0u && alpha < 31u) {
            ok = add_polygon(p, i, PIXELS_ALL, translucent_key, (uint8_t)(0x40u | id), 0);
        } else {
            ok = add_polygon(p, i, PIXELS_ALL, opaque_key, opaque_reference, 0);
        }
        if (!ok) {
            return 0;
        }
    }
    if (run_count > 0 && !flush_run(list)) {
        return 0;
    }
    if (lines > 0 && !said) {
        said = 1;
        fprintf(stderr, "native 3D: %d polygons of fewer than three corners not drawn (said once)\n", lines);
    }
    return 1;
}

int khdays_native3d_prepare(const KhdaysG3dList *list, int count, int32_t hidden, const KhdaysNative3dFrame *frame,
                            uint32_t *corner_bytes)
{
    uint32_t bytes;
    if (device == NULL) {
        return SDL_SetError("the native 3D is not open");
    }
    /* the targets the finishing reads (finish3d.hlsli: edge marking, fog) or raster3d.hlsl resumes from */
    outputs = ((frame->clear_color >> 16) & 31u) == 0u || (frame->disp3dcnt & 0x4000u) ? OUT_FIRST : 0;
    outputs |= (frame->disp3dcnt & 0x80u) ? OUT_FOG : 0;
    /* raster3d.hlsl drawing after reads the opaque polygons' IDs too: its shadows fall on their receiver's */
    outputs |= (frame->disp3dcnt & 0x20u) || count < list->npolys ? OUT_IDS : 0;
    /* the depth too where KH2's lens flares are tested against it (gpu_raster3d.c test_flares) */
    outputs |= (outputs & (OUT_FOG | OUT_IDS)) || count < list->npolys || list->nflares > 0 ? OUT_DEPTH : 0;
    /* the clip volumes first in the list (khdays_g3d_finish's order) */
    clip_count = 0;
    while (clip_count < count && (list->polys[clip_count].flags & KHDAYS_G3D_CLIP)) {
        ++clip_count;
    }
    outputs |= clip_count > 0 && (outputs & OUT_DEPTH) ? OUT_OWNER : 0;
    /* KH2's depth for the world while a KH2 map is drawn (native3d.hlsl kh2_depth_at, kh2_map_fog.h
     * khdays_kh2_depth_line), a Z buffer frame's alone. Linear over the screen, so the rasterizer's everywhere: no
     * pixels past 0.999 the shader's */
    kh2_depth = frame->kh2_far && (frame->swap_params & 2u) == 0u && frame->kh2_depth[0] > 0.0f &&
                frame->kh2_depth[1] > 0.0f && frame->kh2_depth[3] > 0.0f;
    far_depth = frame->kh2_far && !kh2_depth;
    kh2_rasterized = kh2_depth && frame->kh2_depth_rasterized != 0u;
    /* the batches' slots: each batch's first, and its first triangle among the meshes (uploaded in order) */
    {
        const uint32_t meshes = khdays_g3d_mesh_count();
        uint32_t at = 0;
        for (uint32_t id = 1; id <= meshes && id <= 64u; ++id) {
            int32_t n = 0;
            mesh_base[id] = at;
            if (khdays_g3d_mesh(id, &n) != NULL)
                at += (uint32_t)n;
        }
    }
    batch_list = list;
    batch_slots = 0;
    batch_poly_base = (uint32_t)list->npolys;
    batch_vert_base = (uint32_t)list->nverts;
    if (list->nbatches > bases_room) {
        uint32_t *grown = (uint32_t *)SDL_realloc(bases, (size_t)list->nbatches * 2u * 2u * sizeof(uint32_t));
        if (grown == NULL) {
            return SDL_SetError("out of memory for the native 3D's batches");
        }
        bases = grown;
        bases_room = list->nbatches * 2;
    }
    for (int b = 0; b < list->nbatches; ++b) {
        const uint32_t mesh = list->batches[b].mesh;
        bases[2 * b] = batch_slots;
        bases[2 * b + 1] = (mesh >= 1u && mesh <= 64u ? mesh_base[mesh] : 0u) + list->batches[b].first;
        batch_slots += list->batches[b].count;
    }
    if (!build(list, count, hidden, frame->disp3dcnt, outputs)) {
        return SDL_SetError("out of memory for the native 3D's draws");
    }
    for (int i = 0; i < draw_count; ++i) {
        if (draws[i].key >= 0 && pipeline_for(draws[i].key, draws[i].batch != 0) == NULL) {
            return 0;
        }
    }
    if ((frame->disp3dcnt & 0x4000u) && rears[outputs] == NULL && (rears[outputs] = make_full(0, outputs)) == NULL) {
        return 0;
    }
    if (clip_count > 0 && insides[outputs] == NULL && (insides[outputs] = make_inside(outputs)) == NULL) {
        return 0;
    }
    if (clip_count > 0 && (uint32_t)frame->width * (uint32_t)frame->height * 8u > clip_buffer_size) {
        SDL_ReleaseGPUBuffer(device, clip_buffer);
        clip_buffer_size = (uint32_t)frame->width * (uint32_t)frame->height * 8u;
        clip_buffer = make_clip_buffer(clip_buffer_size);
        if (clip_buffer == NULL) {
            clip_buffer_size = 0;
            return 0;
        }
    }
    if (!make_targets(frame->width, frame->height)) {
        return 0;
    }
    bytes = corner_count * 2u * (uint32_t)sizeof(uint32_t);
    if (bytes > corner_buffer_size) {
        SDL_ReleaseGPUBuffer(device, corner_buffer);
        corner_buffer_size = bytes * 2u;
        corner_buffer = make_corner_buffer(corner_buffer_size);
        if (corner_buffer == NULL) {
            corner_buffer_size = 0;
            return 0;
        }
    }
    *corner_bytes = bytes;
    return 1;
}

const void *khdays_native3d_corners(void)
{
    return corners;
}

void khdays_native3d_upload(SDL_GPUCopyPass *copy, SDL_GPUTransferBuffer *upload, uint32_t offset, uint32_t bytes)
{
    SDL_GPUTransferBufferLocation src;
    SDL_GPUBufferRegion dst;
    if (bytes == 0) {
        return;
    }
    src.transfer_buffer = upload;
    src.offset = offset;
    dst.buffer = corner_buffer;
    dst.offset = 0;
    dst.size = bytes;
    SDL_UploadToGPUBuffer(copy, &src, &dst, true);
}

/* A buffer native3d_finish.hlsl reads, of at least `size` bytes (grown: `*have` its size) */
static int finish_buffer(SDL_GPUBuffer **buffer, uint32_t *have, uint32_t size)
{
    if (size <= *have && *buffer != NULL) {
        return 1;
    }
    SDL_GPUBufferCreateInfo info;
    SDL_zero(info);
    info.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ;
    info.size = size * 2u;
    SDL_ReleaseGPUBuffer(device, *buffer);
    *buffer = SDL_CreateGPUBuffer(device, &info);
    *have = *buffer != NULL ? info.size : 0u;
    return *buffer != NULL;
}

uint32_t khdays_native3d_batch_slots(const KhdaysG3dList *list)
{
    uint32_t slots = 0;
    for (int b = 0; b < list->nbatches; ++b) {
        slots += list->batches[b].count;
    }
    return slots;
}

/* The list's batches into their slots of `polys` and `verts` (native3d_finish.hlsl): the meshes not yet in the
 * card's memory, the batches and their slots uploaded first */
static int finish_batches(SDL_GPUCommandBuffer *cmd, SDL_GPUBuffer *polys, SDL_GPUBuffer *verts, uint32_t poly_base,
                          uint32_t vert_base)
{
    const uint32_t meshes = khdays_g3d_mesh_count() < 64u ? khdays_g3d_mesh_count() : 64u;
    const uint32_t nbatches = (uint32_t)batch_list->nbatches;
    const uint32_t batch_bytes = nbatches * (uint32_t)sizeof(KhdaysG3dBatch), base_bytes = nbatches * 8u;
    const uint32_t posed_bytes = (uint32_t)batch_list->nposed * (uint32_t)sizeof(KhdaysG3dMeshTriangle);
    uint32_t total = 0, mesh_bytes = 0;
    for (uint32_t id = 1; id <= meshes; ++id) {
        int32_t n = 0;
        if (khdays_g3d_mesh(id, &n) != NULL)
            total += (uint32_t)n;
    }
    if (meshes != meshes_uploaded) { /* (all of them again: a map's first draw) */
        mesh_bytes = total * (uint32_t)sizeof(KhdaysG3dMeshTriangle);
        if (!finish_buffer(&mesh_buffer, &mesh_buffer_size, mesh_bytes)) {
            return 0;
        }
    }
    if (mesh_buffer == NULL && !finish_buffer(&mesh_buffer, &mesh_buffer_size, 16u)) {
        return 0; /* (none: the models' posed batches alone, outside a KH2 map) */
    }
    if (!finish_buffer(&batch_buffer, &batch_buffer_size, batch_bytes) ||
        !finish_buffer(&base_buffer, &base_buffer_size, base_bytes) ||
        !finish_buffer(&posed_buffer, &posed_buffer_size, posed_bytes > 0 ? posed_bytes : 16u)) {
        return 0;
    }
    const uint32_t bytes = batch_bytes + base_bytes + mesh_bytes + posed_bytes;
    if (bytes > batch_upload_size) {
        SDL_GPUTransferBufferCreateInfo info;
        SDL_zero(info);
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        info.size = bytes * 2u;
        SDL_ReleaseGPUTransferBuffer(device, batch_upload);
        batch_upload = SDL_CreateGPUTransferBuffer(device, &info);
        batch_upload_size = batch_upload != NULL ? info.size : 0u;
        if (batch_upload == NULL) {
            return 0;
        }
    }
    uint8_t *mapped = (uint8_t *)SDL_MapGPUTransferBuffer(device, batch_upload, true);
    if (mapped == NULL) {
        return 0;
    }
    memcpy(mapped, batch_list->batches, batch_bytes);
    memcpy(mapped + batch_bytes, bases, base_bytes);
    if (posed_bytes > 0)
        memcpy(mapped + batch_bytes + base_bytes + mesh_bytes, batch_list->posed, posed_bytes);
    if (mesh_bytes > 0) {
        uint8_t *at = mapped + batch_bytes + base_bytes;
        for (uint32_t id = 1; id <= meshes; ++id) {
            int32_t n = 0;
            const KhdaysG3dMeshTriangle *t = khdays_g3d_mesh(id, &n);
            if (t != NULL) {
                memcpy(at, t, (size_t)n * sizeof(*t));
                at += (size_t)n * sizeof(*t);
            }
        }
    }
    SDL_UnmapGPUTransferBuffer(device, batch_upload);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTransferBufferLocation src;
    SDL_GPUBufferRegion dst;
    src.transfer_buffer = batch_upload;
    src.offset = 0;
    dst.buffer = batch_buffer;
    dst.offset = 0;
    dst.size = batch_bytes;
    SDL_UploadToGPUBuffer(copy, &src, &dst, true);
    src.offset = batch_bytes;
    dst.buffer = base_buffer;
    dst.size = base_bytes;
    SDL_UploadToGPUBuffer(copy, &src, &dst, true);
    if (mesh_bytes > 0) {
        src.offset = batch_bytes + base_bytes;
        dst.buffer = mesh_buffer;
        dst.size = mesh_bytes;
        SDL_UploadToGPUBuffer(copy, &src, &dst, false);
        meshes_uploaded = meshes;
    }
    if (posed_bytes > 0) {
        src.offset = batch_bytes + base_bytes + mesh_bytes;
        dst.buffer = posed_buffer;
        dst.size = posed_bytes;
        SDL_UploadToGPUBuffer(copy, &src, &dst, true);
    }
    SDL_EndGPUCopyPass(copy);
    /* the slots finished where the list's polygons and vertices were uploaded (no cycle: the same buffers) */
    SDL_GPUStorageBufferReadWriteBinding out[2];
    SDL_GPUBuffer *in[4] = {mesh_buffer, batch_buffer, base_buffer, posed_buffer};
    const uint32_t uniforms[4] = {nbatches, batch_slots, poly_base, vert_base};
    SDL_zeroa(out);
    out[0].buffer = polys;
    out[1].buffer = verts;
    SDL_GPUComputePass *compute = SDL_BeginGPUComputePass(cmd, NULL, 0, out, 2);
    if (compute == NULL) {
        return 0;
    }
    SDL_BindGPUComputePipeline(compute, finish);
    SDL_BindGPUComputeStorageBuffers(compute, 0, in, 4);
    SDL_PushGPUComputeUniformData(cmd, 0, uniforms, sizeof(uniforms));
    SDL_DispatchGPUCompute(compute, (batch_slots + 63u) / 64u, 1, 1);
    SDL_EndGPUComputePass(compute);
    return 1;
}

/* KHDAYS_CHECK_BATCH_FINISH: the card's finish of every slot (in a command buffer of its own, waited for)
 * compared bit for bit with the CPU's (khdays_g3d_batch_finished), the differences in the log */
static void check_finish(void)
{
    static SDL_GPUBuffer *check_polys, *check_verts;
    static uint32_t check_polys_size, check_verts_size;
    static SDL_GPUTransferBuffer *download;
    static uint32_t download_size;
    static unsigned long long lists, slots, differing, blended;
    const uint32_t poly_bytes = batch_slots * (uint32_t)sizeof(KhdaysG3dPolygon);
    const uint32_t vert_bytes = batch_slots * 8u * (uint32_t)sizeof(KhdaysG3dVertex);
    SDL_GPUBufferCreateInfo info;
    SDL_zero(info);
    info.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ;
    if (poly_bytes > check_polys_size) {
        SDL_ReleaseGPUBuffer(device, check_polys);
        info.size = check_polys_size = poly_bytes * 2u;
        check_polys = SDL_CreateGPUBuffer(device, &info);
    }
    if (vert_bytes > check_verts_size) {
        SDL_ReleaseGPUBuffer(device, check_verts);
        info.size = check_verts_size = vert_bytes * 2u;
        check_verts = SDL_CreateGPUBuffer(device, &info);
    }
    if (poly_bytes + vert_bytes > download_size) {
        SDL_GPUTransferBufferCreateInfo t;
        SDL_zero(t);
        t.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        t.size = download_size = (poly_bytes + vert_bytes) * 2u;
        SDL_ReleaseGPUTransferBuffer(device, download);
        download = SDL_CreateGPUTransferBuffer(device, &t);
    }
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device);
    if (check_polys == NULL || check_verts == NULL || download == NULL || cmd == NULL ||
        !finish_batches(cmd, check_polys, check_verts, 0u, 0u)) {
        fprintf(stderr, "native 3D: batch check: cannot run (%s)\n", SDL_GetError());
        if (cmd != NULL)
            SDL_CancelGPUCommandBuffer(cmd);
        return;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUBufferRegion from;
    SDL_GPUTransferBufferLocation to;
    from.buffer = check_polys;
    from.offset = 0;
    from.size = poly_bytes;
    to.transfer_buffer = download;
    to.offset = 0;
    SDL_DownloadFromGPUBuffer(copy, &from, &to);
    from.buffer = check_verts;
    from.size = vert_bytes;
    to.offset = poly_bytes;
    SDL_DownloadFromGPUBuffer(copy, &from, &to);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (fence == NULL || !SDL_WaitForGPUFences(device, true, &fence, 1)) {
        fprintf(stderr, "native 3D: batch check: not finished (%s)\n", SDL_GetError());
        return;
    }
    SDL_ReleaseGPUFence(device, fence);
    const uint8_t *mapped = (const uint8_t *)SDL_MapGPUTransferBuffer(device, download, false);
    if (mapped == NULL)
        return;
    const KhdaysG3dPolygon *got = (const KhdaysG3dPolygon *)mapped;
    const KhdaysG3dVertex *got_verts = (const KhdaysG3dVertex *)(mapped + poly_bytes);
    unsigned long long here = 0;
    for (int i = 0; i < batch_list->npolys; ++i) {
        const KhdaysG3dPolygon *q = &batch_list->polys[i];
        if (q->count != 0 || !(q->flags & KHDAYS_G3D_MOD) || q->first < 0 || q->first >= batch_list->nbatches)
            continue;
        const KhdaysG3dBatch *b = &batch_list->batches[q->first];
        blended += b->has_older ? b->count : 0u;
        for (uint32_t k = 0; k < b->count; ++k) {
            const uint32_t slot = bases[2 * q->first] + k;
            const KhdaysG3dPolygon *g = &got[slot];
            KhdaysG3dPolygon want;
            KhdaysG3dVertex wv[8];
            const int made = khdays_g3d_batch_finished(batch_list, q, k, &want, wv);
            const char *what = NULL;
            int corner = -1;
            if (!made || g->count == 0) {
                what = made != (g->count != 0) ? "made by one alone" : NULL;
            } else if (want.count != g->count) {
                what = "corner count";
            } else if (want.attr != g->attr || want.tex != g->tex || want.pltt != g->pltt || want.flags != g->flags ||
                       want.replacement != g->replacement || want.translucent != g->translucent ||
                       want.shadow != g->shadow) {
                what = "attributes";
            } else if (memcmp(&want.ymin, &g->ymin, 2 * sizeof(float)) != 0) {
                what = "y bounds";
            } else {
                for (int c = 0; c < want.count && corner < 0; ++c)
                    if (memcmp(&wv[c], &got_verts[(size_t)g->first + c], sizeof(KhdaysG3dVertex)) != 0)
                        corner = c;
                what = corner >= 0 ? "a corner" : NULL;
            }
            if (what != NULL) {
                if (differing < 20) {
                    fprintf(stderr, "native 3D: batch check: batch %d triangle %u: %s differ", q->first, k, what);
                    if (corner >= 0) {
                        const float *a = &wv[corner].x, *c = &got_verts[(size_t)g->first + corner].x;
                        for (int w = 0; w < 10; ++w)
                            if (memcmp(&a[w], &c[w], sizeof(float)) != 0)
                                fprintf(stderr, " [%d] %.9g/%.9g", w, a[w], c[w]);
                    }
                    fprintf(stderr, "\n");
                }
                ++differing;
                ++here;
            }
        }
    }
    SDL_UnmapGPUTransferBuffer(device, download);
    slots += batch_slots;
    if (++lists % 120 == 0 || (here > 0 && differing <= 20))
        fprintf(stderr,
                "native 3D: batch check: %llu lists, %llu slots (%llu blended with an older frame), %llu differ\n",
                lists, slots, blended, differing);
}

void khdays_native3d_draw(SDL_GPUCommandBuffer *cmd, const KhdaysNative3dFrame *frame, SDL_GPUBuffer *polys,
                          SDL_GPUBuffer *verts, SDL_GPUBuffer *vram, SDL_GPUBuffer *hd, SDL_GPUBuffer *previous3d,
                          SDL_GPUBuffer *shadow_masks, SDL_GPUBuffer *sequences, uint32_t nverts,
                          SDL_GPUTexture *color3d, SDL_GPUTexture *attr3d)
{
    Params pr;
    static int check = -1;
    if (check < 0)
        check = SDL_getenv("KHDAYS_CHECK_BATCH_FINISH") != NULL;
    if (check && batch_slots > 0 && batch_list != NULL)
        check_finish();
    const int finished =
        batch_slots == 0 || batch_list == NULL || finish_batches(cmd, polys, verts, batch_poly_base, batch_vert_base);
    if (!finished) { /* (their slots hold whatever was there: left out below) */
        static int said;
        if (!said) {
            said = 1;
            fprintf(stderr, "native 3D: a KH2 map's batches cannot be finished by the card (%s): not drawn\n",
                    SDL_GetError());
        }
    }
    SDL_GPUColorTargetInfo colours[TARGETS];
    SDL_GPUDepthStencilTargetInfo ds;
    SDL_GPURenderPass *pass;
    SDL_zero(pr);
    pr.scale = (uint32_t)frame->scale;
    pr.width = (uint32_t)frame->width;
    pr.height = (uint32_t)frame->height;
    pr.disp3dcnt = frame->disp3dcnt;
    pr.swap_params = frame->swap_params;
    pr.alpha_ref = frame->alpha_ref;
    pr.clear_color = frame->clear_color;
    pr.clear_depth = frame->clear_depth;
    pr.smooth = frame->smooth;
    pr.origin_x = frame->origin_x;
    pr.fine = frame->fine;
    pr.outputs = (uint32_t)outputs;
    /* a DS pixel's column and row to the clip space's -1..1 (y up) */
    pr.to_clip[0] = 2.0f * (float)frame->scale / (float)frame->width;
    pr.to_clip[1] = -2.0f * (float)frame->origin_x * (float)frame->scale / (float)frame->width - 1.0f;
    pr.to_clip[2] = -2.0f * (float)frame->scale / (float)frame->height;
    pr.to_clip[3] = 1.0f;
    memcpy(pr.toon, frame->toon, sizeof(pr.toon));
    memcpy(pr.kh2_fog, frame->kh2_fog, sizeof(pr.kh2_fog));
    pr.kh2_far = frame->kh2_far;
    memcpy(pr.kh2_spot, frame->kh2_spot, sizeof(pr.kh2_spot));
    if (kh2_depth) {
        memcpy(pr.kh2_depth, frame->kh2_depth, sizeof(pr.kh2_depth));
    }
    pr.clip_count = (uint32_t)clip_count;
    pr.nverts = nverts;
    if (clip_count > 0) {
        /* the clip volumes each pixel shows, before the polygons read them */
        SDL_GPUBuffer *in[4] = {polys, verts, vram, hd};
        SDL_GPUStorageBufferReadWriteBinding out;
        SDL_GPUComputePass *compute;
        SDL_zero(out);
        out.buffer = clip_buffer;
        out.cycle = true;
        compute = SDL_BeginGPUComputePass(cmd, NULL, 0, &out, 1);
        SDL_BindGPUComputePipeline(compute, clip_pass);
        SDL_BindGPUComputeStorageBuffers(compute, 0, in, 4);
        SDL_PushGPUComputeUniformData(cmd, 0, &pr, sizeof(pr));
        SDL_DispatchGPUCompute(compute, (Uint32)(frame->width + 7) / 8, (Uint32)(frame->height + 7) / 8, 1);
        SDL_EndGPUComputePass(compute);
    }
    {
        /* the rear plane: the clear colour, depth and polygon ID as the targets' clear values (the clear image
         * drawn instead) */
        const uint32_t cc = frame->clear_color, cd = frame->clear_depth & 0x7fffu;
        const float cmax = frame->fine ? 255.0f : 63.0f;
        const uint32_t alpha = (cc >> 16) & 31u, fog = (cc >> 15) & 1u, id = (cc >> 24) & 63u;
        const uint32_t rear_depth = cd * 0x200u + ((cd + 1u) / 0x8000u) * 0x1ffu;
        float rgb[3];
        for (int c = 0; c < 3; ++c) {
            const uint32_t v = (cc >> (5 * c)) & 31u;
            rgb[c] = (float)(frame->fine ? (v << 3) | (v >> 2) : v != 0u ? v * 2u + 1u : 0u) / cmax;
        }
        SDL_zeroa(colours);
        for (int i = 0; i < TARGETS; ++i) {
            colours[i].texture = target[i];
            const int written = (target_output[i] & ~outputs) == 0;
            colours[i].load_op =
                written && !(frame->disp3dcnt & 0x4000u) ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_DONT_CARE;
            colours[i].store_op = written ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE;
            colours[i].cycle = true;
        }
        /* an empty pixel (alpha 0) takes the first translucent colour drawn on it whole; a shown one is the
         * colour later ones blend with, as if that first colour were black (native3d_rear.hlsl) */
        if (alpha > 0u) {
            colours[0].clear_color = (SDL_FColor){rgb[0], rgb[1], rgb[2], 0.0f};
            colours[1].clear_color = (SDL_FColor){0.0f, 0.0f, 0.0f, 1.0f};
        } else {
            colours[0].clear_color = (SDL_FColor){0.0f, 0.0f, 0.0f, 1.0f};
            colours[1].clear_color = (SDL_FColor){0.0f, 0.0f, 0.0f, 0.0f};
        }
        colours[2].clear_color = (SDL_FColor){(float)fog, 0.0f, 0.0f, 1.0f};
        colours[3].clear_color = (SDL_FColor){(float)id / 255.0f, 0.0f, 0.0f, 1.0f};
        colours[4].clear_color = (SDL_FColor){0.0f, 0.0f, 0.0f, (float)alpha / 31.0f};
        colours[5].clear_color = (SDL_FColor){(float)rear_depth, 0.0f, 0.0f, 0.0f};
        SDL_zero(ds);
        ds.texture = depth;
        ds.clear_depth = (float)rear_depth / 16777216.0f;
        ds.load_op = SDL_GPU_LOADOP_CLEAR;
        ds.store_op = SDL_GPU_STOREOP_DONT_CARE;
        ds.stencil_load_op = SDL_GPU_LOADOP_CLEAR;
        ds.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        ds.cycle = true;
        ds.clear_stencil = (Uint8)id;
    }
    SDL_PushGPUVertexUniformData(cmd, 0, &pr, sizeof(pr));
    SDL_PushGPUFragmentUniformData(cmd, 0, &pr, sizeof(pr));
    pass = SDL_BeginGPURenderPass(cmd, colours, TARGETS, &ds);
    if (pass != NULL) {
        /* the polygons' pixel shaders read four more: the 3D drawn the list before (KH2's screen distortions), the
         * enhanced shadows' masks (their receivers), the clip volumes (clip3d.hlsl) and the native sequences
         * (native3d_sequence.hlsl) */
        SDL_GPUBuffer *buffers[8] = {polys, verts, vram, hd, previous3d, shadow_masks, clip_buffer, sequences};
        SDL_GPUBufferBinding binding;
        SDL_GPUGraphicsPipeline *bound = NULL;
        int reference = -1; /* the stencil reference set, -1 none: set again only when it or the pipeline changes */
        binding.buffer = corner_buffer;
        binding.offset = 0;
        SDL_BindGPUVertexStorageBuffers(pass, 0, buffers, 4);
        SDL_BindGPUFragmentStorageBuffers(pass, 0, buffers, 8);
        khdays_gpu_atlas_bind_fragment(pass); /* KH2's pictures on the card (native3d.hlsl's first) */
        if (frame->disp3dcnt & 0x4000u) {
            bound = rears[outputs];
            SDL_BindGPUGraphicsPipeline(pass, bound);
            SDL_SetGPUStencilReference(pass, (Uint8)((frame->clear_color >> 24) & 63u));
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        }
        for (int i = 0; i < draw_count; ++i) {
            const Draw *d = &draws[i];
            if (d->batch && !finished) {
                continue;
            }
            SDL_GPUGraphicsPipeline *pipeline = d->batch                ? batch_pipelines[canonical(d->key)]
                                                : d->key >= 0           ? polygon_pipelines[canonical(d->key)]
                                                : d->key == CLEAR_MASKS ? clear_masks
                                                : d->key == LAY_INSIDE  ? insides[outputs]
                                                                        : clear_translucent;
            if (pipeline != bound) {
                SDL_BindGPUGraphicsPipeline(pass, pipeline);
                if (d->key >= 0 && !d->batch) {
                    /* after the pipeline: Direct3D 12's takes the corners' stride from the one bound */
                    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
                }
                bound = pipeline;
                reference = -1;
            }
            if (reference != (int)d->reference) {
                SDL_SetGPUStencilReference(pass, d->reference);
                reference = (int)d->reference;
            }
            if (d->key < 0) {
                SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
            } else if (d->batch) {
                /* (native3d_batch.hlsl's Run) */
                const uint32_t run_info[8] = {d->first,        d->pixels,       d->batch, far_depth != 0u,
                                              batch_poly_base, batch_vert_base, 0u,       0u};
                SDL_PushGPUVertexUniformData(cmd, 1, run_info, sizeof(run_info));
                SDL_DrawGPUPrimitives(pass, d->count * 18u, 1, 0, 0);
            } else {
                SDL_DrawGPUPrimitives(pass, d->count, 1, d->first, 0);
            }
        }
        SDL_EndGPURenderPass(pass);
    }
    {
        /* the targets into raster3d's two (SDL binds eight a pass: all but the owners', TARGET_OWNER, last) */
        SDL_GPUStorageTextureReadWriteBinding io[TARGETS + 1];
        SDL_GPUComputePass *compute;
        SDL_zeroa(io);
        for (int i = 0; i < TARGET_OWNER; ++i) {
            io[i].texture = target[i];
        }
        io[TARGET_OWNER].texture = color3d;
        io[TARGET_OWNER].cycle = true;
        io[TARGET_OWNER + 1].texture = attr3d;
        io[TARGET_OWNER + 1].cycle = true;
        compute = SDL_BeginGPUComputePass(cmd, io, TARGET_OWNER + 2, NULL, 0);
        SDL_BindGPUComputePipeline(compute, pack);
        SDL_BindGPUComputeStorageBuffers(compute, 0, &vram, 1);
        SDL_PushGPUComputeUniformData(cmd, 0, &pr, sizeof(pr));
        SDL_DispatchGPUCompute(compute, (Uint32)(frame->width + 7) / 8, (Uint32)(frame->height + 7) / 8, 1);
        SDL_EndGPUComputePass(compute);
    }
    if (clip_count > 0 && (outputs & OUT_OWNER)) {
        /* a clip volume's inside the surface where nothing wrote a depth (clip3d_surface.hlsl) */
        SDL_GPUStorageTextureReadWriteBinding io[2];
        SDL_GPUBuffer *in[2] = {vram, clip_buffer};
        SDL_GPUComputePass *compute;
        SDL_zeroa(io);
        io[0].texture = target[TARGET_OWNER];
        io[1].texture = attr3d;
        compute = SDL_BeginGPUComputePass(cmd, io, 2, NULL, 0);
        SDL_BindGPUComputePipeline(compute, clip_surface);
        SDL_BindGPUComputeStorageBuffers(compute, 0, in, 2);
        SDL_PushGPUComputeUniformData(cmd, 0, &pr, sizeof(pr));
        SDL_DispatchGPUCompute(compute, (Uint32)(frame->width + 7) / 8, (Uint32)(frame->height + 7) / 8, 1);
        SDL_EndGPUComputePass(compute);
    }
}
