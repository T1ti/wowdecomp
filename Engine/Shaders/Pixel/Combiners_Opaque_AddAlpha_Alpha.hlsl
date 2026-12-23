#pragma blis name Combiners_Opaque_AddAlpha_Alpha
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a
#define MODULATE lerp(texel1.rgb * texel1.a + texel0.rgb, texel0.rgb, texel0.a)
#include "../Include/CombinersPS.hlsli"
