#pragma blis name Diffuse_Env_T2
#pragma blis stage vertex

#define VERTEX_COLOR COLOR_DIFFUSE
#define STAGE0 TEX_ENV
// The shipped shader reads the first coordinate set here, against its name.
#define STAGE1 TEX_T1
#include "../Include/Model2VS.hlsli"
