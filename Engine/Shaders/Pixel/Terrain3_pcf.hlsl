#pragma blis name Terrain3_pcf
#pragma blis stage pixel

// CMap::GetPixelShader: SHADOWS is CShadowCache::GetShadowValue.
#pragma blis permute UNLIT_LAYERS 0 1
#pragma blis permute BIG_ALPHA 0 1
#pragma blis permute SHADOWS 1 2 3
#pragma blis permute NUM_LAYERS 1 2 3 4
#pragma blis permute ENV_MAP 0 1        // the first layer is a cube map, looked up with the reflection vector

#define BRANCH_SHADOWS 1
#define HW_PCF 1
#include "../Include/TerrainPS.hlsli"
