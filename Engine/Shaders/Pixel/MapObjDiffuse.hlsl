#pragma blis name MapObjDiffuse
#pragma blis stage pixel

#define TEXTURES 1
#define ALPHA diffuse.a * texel0.a
#include "../Include/MapObjPS.hlsli"
