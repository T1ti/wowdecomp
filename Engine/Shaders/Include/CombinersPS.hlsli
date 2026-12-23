// The pixel shaders of the M2 and WMO effects. Each one only defines Combine: how its textures change the color. The
// shadow before it, and the alpha test and the fog after it, are the same for all and are here.
//
// The including shader defines TEXTURES, 1 or 2, before this file, and Combine after it. With BLEND_TEXTURES the second
// vertex color blends the two textures into one first.
//
// The names of the M2 combiners say what each texture does:
//   Opaque     multiplies the color, not the alpha
//   Mod        multiplies both                          Mod2x      and doubles them
//   Add        is added to both                         AddAlpha   is added to the color, by its own alpha
//   Decal      covers the texture, by the color's alpha Fade       is covered by it
//   ...NA      leaves the alpha alone                   ..._Alpha  the second texture only shows where the first one's
//                                                                  alpha is low
#ifndef BLEND_TEXTURES
#define BLEND_TEXTURES 0
#endif

#include "ShaderEffectPS.hlsli"
#include "GenericShadows.hlsli"

struct Input {
    float4 color : COLOR0;
    float4 blend : COLOR1; // BLEND_TEXTURES
    float2 texCoord0 : TEXCOORD0;
#if TEXTURES == 2
    float2 texCoord1 : TEXCOORD1;
#endif
#if SHADOWS
    ShadowCoords shadow : SHADOW_COORDS;
#endif
    float fog : FOG;
};

#if TEXTURES == 2 && !BLEND_TEXTURES
float4 Combine(float4 color, float4 texel0, float4 texel1);
#else
float4 Combine(float4 color, float4 texel);
#endif

float4 main(Input i) : COLOR0 {
    float4 color = i.color;
#if SHADOWS
    color.rgb *= ShadowedLight(GenericShadow(i.shadow, 1));
#endif

    float4 texel0 = tex2D(texture0, i.texCoord0);
#if TEXTURES == 1
    float4 result = Combine(color, texel0);
#else
    float4 texel1 = tex2D(texture1, i.texCoord1);
#if BLEND_TEXTURES
    float4 result = Combine(color, lerp(texel1, texel0, i.blend.a));
#else
    float4 result = Combine(color, texel0, texel1);
#endif
#endif

    AlphaTest(result.a);
    result.rgb = ApplyFog(result.rgb, i.fog);
    return result;
}
