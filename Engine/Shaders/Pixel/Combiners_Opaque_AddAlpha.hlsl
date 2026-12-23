#pragma blis name Combiners_Opaque_AddAlpha
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a
#define MODULATE texel0.rgb
#define ADD texel1.rgb * texel1.a
#include "../Include/CombinersPS.hlsli"
