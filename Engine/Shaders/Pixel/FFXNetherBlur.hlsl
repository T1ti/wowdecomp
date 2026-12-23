#pragma blis name FFXNetherBlur
#pragma blis stage pixel
#pragma blis require dx_2_0

// PassNetherBlur: a blur along the direction the vertex shader of the same name gives it.
#include "../Include/FFX.hlsli"

float4 main(FourTaps i) : COLOR0 {
    return SampleFourTaps(i, 0.25, 0.25);
}
