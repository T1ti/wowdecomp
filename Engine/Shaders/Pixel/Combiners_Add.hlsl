#pragma blis name Combiners_Add
#pragma blis stage pixel

#define TEXTURES 1
#define ALPHA diffuse.a + texel0.a
#define ADD texel0.rgb
#include "../Include/CombinersPS.hlsli"
