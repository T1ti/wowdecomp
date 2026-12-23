#pragma blis name FFXPropagateFog
#pragma blis stage pixel
#pragma blis require dx_2_0

// PassPropagateFog: the fog of the last frame, spread and thinned out.
#include "../Include/FFX.hlsli"

float decay : register(c0);

float4 main(FourTaps i) : COLOR0 {
    float4 color = SampleFourTaps(i, 0.25, 0.25);
    color.a -= decay;
    return color;
}
