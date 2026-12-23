// The M2 texture combiners. The including shader defines TEXTURES and the combiner itself:
//   ALPHA     the alpha
//   MODULATE  what multiplies the vertex color
//   ADD       what is added to it, if anything
// in terms of diffuse (the vertex color), texel0 and texel1. A combiner that is not of that form defines COLOR
// instead, in terms of color, the shadowed vertex color.
#include "ShaderEffectPS.hlsli"

#if TEXTURES == 0
#define SHADOW_TEXCOORD0 TEXCOORD0
#define SHADOW_TEXCOORD1 TEXCOORD1
#define SHADOW_TEXCOORD2 TEXCOORD2
#define SHADOW_TEXCOORD3 TEXCOORD3
#define SHADOW_TEXCOORD4 TEXCOORD4
#elif TEXTURES == 1
#define SHADOW_TEXCOORD0 TEXCOORD1
#define SHADOW_TEXCOORD1 TEXCOORD2
#define SHADOW_TEXCOORD2 TEXCOORD3
#define SHADOW_TEXCOORD3 TEXCOORD4
#define SHADOW_TEXCOORD4 TEXCOORD5
#else
#define SHADOW_TEXCOORD0 TEXCOORD2
#define SHADOW_TEXCOORD1 TEXCOORD3
#define SHADOW_TEXCOORD2 TEXCOORD4
#define SHADOW_TEXCOORD3 TEXCOORD5
#define SHADOW_TEXCOORD4 TEXCOORD6
#endif
#include "GenericShadows.hlsli"

struct Input {
    float4 color : COLOR0;
#if TEXTURES > 0
    float2 texCoord0 : TEXCOORD0;
#endif
#if TEXTURES > 1
    float2 texCoord1 : TEXCOORD1;
#endif
    SHADOW_INPUTS
    float fog : FOG;
};

float4 main(Input i) : COLOR0 {
#if TEXTURES > 0
    float4 texel0 = tex2D(texture0, i.texCoord0);
#endif
#if TEXTURES > 1
    float4 texel1 = tex2D(texture1, i.texCoord1);
#endif
    float4 diffuse = i.color;

#ifdef MODULATE
    float3 modulate = MODULATE;
#endif
#ifdef ADD
    float3 add = ADD;
#endif
    float4 result;
    result.a = ALPHA;
    AlphaTest(result.a);

    float3 color = SHADOW_FACTOR(i, 1) * diffuse.rgb;
#if defined(COLOR)
    result.rgb = COLOR;
#elif !defined(ADD)
    result.rgb = modulate * color;
#elif !defined(MODULATE)
    result.rgb = add + color;
#else
    result.rgb = modulate * color + add;
#endif
    result.rgb = ApplyFog(result.rgb, i.fog);
    return result;
}
