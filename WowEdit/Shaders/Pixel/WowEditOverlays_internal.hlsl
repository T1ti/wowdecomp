#pragma blis name WowEditOverlays_internal
#pragma blis stage pixel

// Colors the terrain by chunk and by cell, a block of 2 x 2 chunks at a time.
//
// 8.1 has the cells' colors in 256 constants. Shader Model 3 has 224 and cannot index them in a pixel shader, so here
// they are a texture of 16 x 16, and the chunk's color is picked by comparing.
#include "../Include/WowEditTerrain.hlsli"

float4 viewInv[4] : register(c0);
float2 corner : register(c4);     // world xy the block's cells count from
float4 overlay[4] : register(c5); // per chunk, x + 2 * y

sampler2D subChunkColors : register(s0);

float4 main(PixelInput i) : COLOR0 {
    float2 cell = floor(abs(WorldPosition(viewInv, i.vpos).yx - corner.yx) * CELLS_PER_YARD);
    float2 chunk = floor(cell / 8);
    float index = chunk.x + 2 * chunk.y;
    float4 chunkColor = index < 0.5 ? overlay[0] : index < 1.5 ? overlay[1] : index < 2.5 ? overlay[2] : overlay[3];
    return chunkColor + tex2D(subChunkColors, (cell + 0.5) / 16);
}
