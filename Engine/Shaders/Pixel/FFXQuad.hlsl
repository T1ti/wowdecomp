#pragma blis name FFXQuad
#pragma blis stage pixel
#pragma blis require dx_2_0

// Not used by the client: a plain copy.
#include "../Include/FFX.hlsli"

float4 main(float2 texCoord : TEXCOORD0, float4 color : COLOR0) : COLOR0 {
    return float4(tex2D(texture0, texCoord).rgb, color.a);
}
