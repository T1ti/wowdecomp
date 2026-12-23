#pragma blis name Combiners_Fade
#pragma blis stage pixel

#define TEXTURES 1
#define ALPHA diffuse.a
#define COLOR texel0.rgb * diffuse.a + color * (1 - diffuse.a)
#include "../Include/CombinersPS.hlsli"
