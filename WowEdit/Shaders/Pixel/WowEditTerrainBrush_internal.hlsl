#pragma blis name WowEditTerrainBrush_internal
#pragma blis stage pixel

// The brush's picture, laid on the terrain from above around the cursor.
#include "../Include/WowEditTerrain.hlsli"

float4 viewMatInv[4] : register(c0);
float2 brushCenter : register(c4); // world xy
float4 brushColor : register(c5);
float brushRadius : register(c6);  // yards

sampler2D s_brushTex : register(s0);

float4 main(PixelInput i) : COLOR0 {
    float2 fromCenter = (WorldPosition(viewMatInv, i.vpos) - brushCenter) / brushRadius;
    return tex2D(s_brushTex, fromCenter * 0.5 + 0.5) * brushColor;
}
