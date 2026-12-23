#pragma blis name Combiners_Opaque_Add
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a + texel1.a
#define MODULATE texel0.rgb
#define ADD texel1.rgb
#include "../Include/CombinersPS.hlsli"
