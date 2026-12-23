#pragma blis name MapObjComposite
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a * texel0.a
#define BLEND
#include "../Include/MapObjPS.hlsli"
