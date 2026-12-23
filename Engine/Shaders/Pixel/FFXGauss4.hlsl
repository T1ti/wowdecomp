#pragma blis name FFXGauss4
#pragma blis stage pixel
#pragma blis require dx_2_0

// PassGauss4: one direction of the blur.
#include "../Include/FFX.hlsli"

float4 main(FourTaps i) : COLOR0 {
    return SampleFourTaps(i, 0.125, 0.375);
}
