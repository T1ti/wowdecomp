#pragma blis name Combiners_Opaque_Mod2xNA_Alpha
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a
#define MODULATE lerp(texel0.rgb * texel1.rgb * 2, texel0.rgb, texel0.a)
#include "../Include/CombinersPS.hlsli"
