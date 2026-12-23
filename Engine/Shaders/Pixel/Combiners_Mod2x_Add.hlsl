#pragma blis name Combiners_Mod2x_Add
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a * texel0.a * 2 + texel1.a
#define MODULATE texel0.rgb * 2
#define ADD texel1.rgb
#include "../Include/CombinersPS.hlsli"
