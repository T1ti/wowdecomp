#pragma blis name Combiners_Mod_Opaque
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a * texel0.a
#define MODULATE texel0.rgb * texel1.rgb
#include "../Include/CombinersPS.hlsli"
