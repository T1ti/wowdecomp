#pragma blis name Combiners_Add_Mod
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA (diffuse.a + texel0.a) * texel1.a
#define MODULATE texel1.rgb
#define ADD texel0.rgb * texel1.rgb
#include "../Include/CombinersPS.hlsli"
