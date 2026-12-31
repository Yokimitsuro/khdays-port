// The 3D drawn this frame (raster3d.hlsl's colour target, finished) kept for the next: KH2's screen distortions show
// it (gfx/g3d.h KHDAYS_G3D_EFFECT_SCREEN, g3d_polygon.hlsli screen_color). A texel a word, row by row, as it is.

[[vk::image_format("r32ui")]] RWTexture2D<uint> color3d : register(u0, space1); // read only here
RWByteAddressBuffer previous3d : register(u1, space1);

cbuffer Params : register(b0, space2) {
    uint width; // the target, pixels
    uint height;
    uint unused0, unused1;
};

[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= width || id.y >= height) {
        return;
    }
    previous3d.Store((id.y * width + id.x) * 4u, color3d[id.xy]);
}
