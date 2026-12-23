#pragma blis name Terrain1
#pragma blis stage pixel

// CMap::GetPixelShader: no shadow maps.
#pragma blis permute UNLIT_LAYERS 0 1
#pragma blis permute BIG_ALPHA 0 1
#pragma blis permute NUM_LAYERS 1 2 3 4
#pragma blis permute ENV_MAP 0 1        // the first layer is a cube map, looked up with the reflection vector

#define SHADOWS 0
#include "../Include/TerrainPS.hlsli"
