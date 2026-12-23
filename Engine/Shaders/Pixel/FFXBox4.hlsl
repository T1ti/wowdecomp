#pragma blis name FFXBox4
#pragma blis stage pixel
#pragma blis require dx_2_0

// PassBox4: a quarter size copy of the screen.
#include "../Include/FFX.hlsli"

float4 main(FourTaps i, float4 color : COLOR0) : COLOR0 {
    return float4(SampleFourTaps(i, 0.25, 0.25).rgb, color.a);
}
