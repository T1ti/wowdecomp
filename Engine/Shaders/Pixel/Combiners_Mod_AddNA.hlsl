#pragma blis name Combiners_Mod_AddNA
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a * texel0.a
#define MODULATE texel0.rgb
#define ADD texel1.rgb
#include "../Include/CombinersPS.hlsli"
