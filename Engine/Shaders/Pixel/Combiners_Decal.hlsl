#pragma blis name Combiners_Decal
#pragma blis stage pixel

#define TEXTURES 1
#define ALPHA diffuse.a
#define COLOR color * diffuse.a + texel0.rgb * (1 - diffuse.a)
#include "../Include/CombinersPS.hlsli"
