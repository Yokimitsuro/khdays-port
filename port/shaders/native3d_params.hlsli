// The native 3D renderer's constant buffer (host/render/gpu_raster3d.c NativeParams): the same for every
// stage of native3d.hlsl, native3d_rear.hlsl and native3d_pack.hlsl, at each stage's register.

#if defined(STAGE_VS)
#define PARAMS_REGISTER register(b0, space1)
#elif defined(STAGE_PS)
#define PARAMS_REGISTER register(b0, space3)
#else
#define PARAMS_REGISTER register(b0, space2)
#endif

cbuffer Params : PARAMS_REGISTER {
    uint scale;       // N
    uint width;       // the target, pixels
    uint height;
    uint disp3dcnt;
    uint swap_params;
    uint alpha_ref;   // ALPHA_TEST_REF
    uint clear_color; // CLEAR_COLOR
    uint clear_depth; // CLEAR_DEPTH, CLRIMAGE_OFFSET << 16
    uint smooth;      // bit 0: texture smoothing (not the DS's); bit 1: screen space stretched to the target;
                      // bit 2: previous3d holds the 3D drawn the frame before (g3d_polygon.hlsli screen_color)
    int origin_x;     // the DS column of the target's first column (0 at 4:3)
    uint fine;        // 1: colours in 8 bits a channel (HD textures drawn), not the DS's 6
    uint outputs;     // the targets written besides 0 and 4 (gpu_native3d.c OUT_*): 1 first, 2 fog, 4 IDs, 8 depth,
                      // 16 the clip volumes' owners
    float4 to_clip;   // a vertex's x to the clip space's: x * to_clip.x + to_clip.y; its y: y * to_clip.z + to_clip.w
    uint4 toon[4];    // TOON_TABLE, two entries per uint
    float4 kh2_fog0;  // KH2's fog (frame_package.h kh2_fog): on, near, far, min
    float4 kh2_fog1;  // its max, its colour
    uint kh2_far;     // 1: a KH2 map drawn, its far depth by distance (g3d_polygon.hlsli polygon_depth)
    uint clip_count;  // the clip volumes' polygons first in the list (KHDAYS_G3D_CLIP; clip3d.hlsl counts them), or 0
    uint nverts;      // the list's vertices (g3d_cover.hlsli reads none past them)
    uint unused_clip;
    float4 kh2_spot;  // KH2's spot (frame_package.h kh2_spot): its middle, its half width and height, DS pixels
    float4 kh2_depth; // KH2's depth (native3d.hlsl kh2_depth_at): F N / (F - N) in w's units, F / (F - N), then
                      // c0, c1: c0 + c1 z / w (frame_package.h kh2_depth); all 0: the DS's depth
};
