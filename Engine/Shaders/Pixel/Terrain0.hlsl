#pragma blis name Terrain0
#pragma blis stage pixel

#pragma blis permute PASS 0 1 2 // PASS_BLEND, PASS_BASE, PASS_LAYER

#define ENV_MAP 0
#include "../Include/Terrain0PS.hlsli"
