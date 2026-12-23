#pragma blis name Combiners_Add_Add
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a + texel0.a + texel1.a
#define ADD texel0.rgb + texel1.rgb
#include "../Include/CombinersPS.hlsli"
