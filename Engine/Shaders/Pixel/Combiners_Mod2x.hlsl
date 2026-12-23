#pragma blis name Combiners_Mod2x
#pragma blis stage pixel

#define TEXTURES 1
#define ALPHA diffuse.a * texel0.a * 2
#define MODULATE texel0.rgb * 2
#include "../Include/CombinersPS.hlsli"
