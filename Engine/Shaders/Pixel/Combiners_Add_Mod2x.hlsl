#pragma blis name Combiners_Add_Mod2x
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA (diffuse.a + texel0.a) * texel1.a * 2
#define MODULATE texel1.rgb * 2
#define ADD texel0.rgb * texel1.rgb * 2
#include "../Include/CombinersPS.hlsli"
