// native3d_effect.hlsl's ps_main() with the depth the card's rasterizer interpolates, as native3d_z.hlsl's
// (gpu_native3d.c: an effect with the Z buffer, not at a sky's distance).
#define NATIVE3D_EFFECT
#define NATIVE3D_RASTER_DEPTH
#include "native3d.hlsl"
