// The WMO pixel shaders. The including shader defines TEXTURES and, in terms of diffuse (the vertex color),
// color (its shadowed rgb), texel0 and texel1:
//   ALPHA   the alpha
//   COLOR   the color
#include "ShaderEffectPS.hlsli"

#if TEXTURES == 1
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
#ifdef BLEND
    float4 blend : COLOR1;
#endif
    float2 texCoord0 : TEXCOORD0;
#if TEXTURES > 1
    float2 texCoord1 : TEXCOORD1;
#endif
    SHADOW_INPUTS
    float fog : FOG;
};

float4 main(Input i) : COLOR0 {
    float4 texel0 = tex2D(texture0, i.texCoord0);
#if TEXTURES > 1
    float4 texel1 = tex2D(texture1, i.texCoord1);
#endif
#ifdef BLEND
    texel0 = lerp(texel1, texel0, i.blend.a);
#endif
#ifdef ENVIRONMENT
    float3 environment = ENVIRONMENT;
#endif
    float4 diffuse = i.color;

    float4 result;
    result.a = ALPHA;
    AlphaTest(result.a);

    float3 color = SHADOW_FACTOR(i, 1) * diffuse.rgb;
    result.rgb = texel0.rgb * color * 2;
#ifdef ENVIRONMENT
    result.rgb += environment;
#endif
    result.rgb = ApplyFog(result.rgb, i.fog);
    return result;
}
