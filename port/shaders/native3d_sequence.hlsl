// native3d.hlsl's ps_main() for a native sequence's polygons alone (gfx/g3d.h KHDAYS_G3D_SEQUENCE: a KH2 prize's
// picture, a selection marker): its quads blended together, then over the scene by the targets' blend
// (gpu_native3d.c sequence_drawable: those whose blends that gives).
#define NATIVE3D_SEQUENCE
#include "native3d.hlsl"
