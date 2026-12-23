#pragma blis name Diffuse_T1_T2
#pragma blis stage vertex

#define VERTEX_COLOR COLOR_DIFFUSE
#define STAGE0 TEX_T1
#define STAGE1 TEX_T2
#include "../Include/Model2VS.hlsli"
