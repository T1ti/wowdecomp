#pragma blis name Combiners_Mod
#pragma blis stage pixel

#define TEXTURES 1
#define ALPHA diffuse.a * texel0.a
#define MODULATE texel0.rgb
#include "../Include/CombinersPS.hlsli"
