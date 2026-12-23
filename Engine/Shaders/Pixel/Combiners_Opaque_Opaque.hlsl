#pragma blis name Combiners_Opaque_Opaque
#pragma blis stage pixel

#define TEXTURES 2
#define ALPHA diffuse.a
#define MODULATE texel0.rgb * texel1.rgb
#include "../Include/CombinersPS.hlsli"
