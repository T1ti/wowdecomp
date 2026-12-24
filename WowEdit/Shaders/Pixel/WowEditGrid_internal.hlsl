#pragma blis name WowEditGrid_internal
#pragma blis stage pixel

// WOWEDITSHADER_GRID0 to 3. 8.1 has the same four permutations; how they are split in two options is ours.
#pragma blis permute CHUNK_LINES 0 1 // chunk and map tile lines
#pragma blis permute WIREFRAME 0 1   // cell lines, with both diagonals

#include "../Include/GridLines.hlsli"

float4 viewInv[4] : register(c0);
float4 blendScale : register(c4);
float4 chunkLineColor : register(c5);
float4 areaLineColor : register(c6); // map tiles
float4 wireframeLineColor : register(c7);

float4 main(PixelInput i) : COLOR0 {
    float2 chunkCoord = i.tcBlend.yx * blendScale.xy;
    float4 color = 0;

#if !WIREFRAME
    // Nothing to draw but near a chunk's border.
    float2 inChunk = frac(chunkCoord);
    if (all(inChunk > 0.05 && inChunk < 0.95)) {
        discard;
    }
#endif

#if WIREFRAME || CHUNK_LINES
    float2 world = WorldPosition(viewInv, i.vpos);
    float2 pixel = PixelSize(chunkCoord);
#endif

#if WIREFRAME
    float2 cell = world * CELLS_PER_YARD;
    float2 width = pixel * 8;
    float fade = LineFade(cell, width);
    fade = min(fade, LineFade((world.x + world.y) * CELLS_PER_YARD, width));
    fade = min(fade, LineFade(float2(world.x - world.y, world.y - world.x) * CELLS_PER_YARD, width));
    color = lerp(wireframeLineColor, color, fade);
#endif

#if CHUNK_LINES
    color = lerp(chunkLineColor, color, LineFade(world * CHUNKS_PER_YARD, pixel * 2));
    color = lerp(areaLineColor, color, LineFade(world * TILES_PER_YARD, pixel / 8));
#endif

    return color;
}
