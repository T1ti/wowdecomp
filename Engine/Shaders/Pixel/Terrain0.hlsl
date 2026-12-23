#pragma blis name Terrain0
#pragma blis stage pixel

#define PASS_BLEND 0
#define PASS_BASE 1
#define PASS_LAYER 2
#pragma blis permute PASS 0 1 2

#define ENV_MAP 0
#include "../Include/Terrain0PS.hlsli"
