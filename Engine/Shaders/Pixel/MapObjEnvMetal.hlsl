#pragma blis name MapObjEnvMetal
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a
#define ENVIRONMENT texel0.rgb * texel0.a * texel1.rgb
#include "../Include/MapObjPS.hlsli"
