#pragma blis name Combiners_Opaque
#pragma blis stage pixel

#define TEXTURES 1
#define ALPHA diffuse.a
#define MODULATE texel0.rgb
#include "../Include/CombinersPS.hlsli"
