#pragma blis name WowEditHoleGrid_internal
#pragma blis stage pixel

// The lines of the terrain's holes (2 x 2 cells), for the Holes tool. Ours: 8.1 has no such shader. Its constants are
// WowEditGrid_internal's.
#include "../Include/GridLines.hlsli"

float4 viewInv[4] : register(c0);
float4 blendScale : register(c4);
float4 wireframeLineColor : register(c7);

float4 main(PixelInput i) : COLOR0 {
    float2 width = PixelSize(i.tcBlend.yx * blendScale.xy) * 4;
    float fade = LineFade(WorldPosition(viewInv, i.vpos) * HOLES_PER_YARD, width);
    return lerp(wireframeLineColor, 0, fade);
}
