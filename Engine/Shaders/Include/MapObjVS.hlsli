// Vertex shader of WMO (map object) groups. The including file sets, after the parts of its name:
//
//   UNIFIED       1 for MapObjU*: the vertex color is added to the light (scaled by the material diffuse).
//                 0 for MapObj*: it is multiplied with the light.
//   SPECULAR      sun specular in COLOR1 (Specular)
//   REFLECTION    view space reflection vector in TEXCOORD1 (Refl)
//   COMPOSITE     second vertex color and texture coordinate, passed through (Comp)
//
// WMOs have no bones; the BONES permutations are there because CShaderEffect loads the same 90 for every effect.
#ifndef SPECULAR
#define SPECULAR 0
#endif
#ifndef REFLECTION
#define REFLECTION 0
#endif
#ifndef COMPOSITE
#define COMPOSITE 0
#endif

#define MAPOBJ 1
#include "ShaderEffectVS.hlsli"
#include "VertexCommon.hlsli"
#include "VertexLighting.hlsli"

#if REFLECTION || COMPOSITE
#define SHADOW_TEXCOORD0 TEXCOORD2
#define SHADOW_TEXCOORD1 TEXCOORD3
#define SHADOW_TEXCOORD2 TEXCOORD4
#define SHADOW_TEXCOORD3 TEXCOORD5
#define SHADOW_TEXCOORD4 TEXCOORD6
#else
#define SHADOW_TEXCOORD0 TEXCOORD1
#define SHADOW_TEXCOORD1 TEXCOORD2
#define SHADOW_TEXCOORD2 TEXCOORD3
#define SHADOW_TEXCOORD3 TEXCOORD4
#define SHADOW_TEXCOORD4 TEXCOORD5
#endif

#include "VertexShadows.hlsli"

#define NEEDS_NORMAL (LIGHTING || SHADOWS || REFLECTION)

struct VertexInput {
    float4 position : POSITION;
#if NEEDS_NORMAL
    float3 normal : NORMAL;
#endif
    float4 color0 : COLOR0;
#if COMPOSITE
    float4 color1 : COLOR1;
#endif
    float2 texCoord0 : TEXCOORD0;
#if COMPOSITE
    float2 texCoord1 : TEXCOORD1;
#endif
};

struct VertexOutput {
    float4 position : POSITION;
    float4 color0 : COLOR0;
#if SPECULAR || COMPOSITE
    float4 color1 : COLOR1;
#endif
    float2 texCoord0 : TEXCOORD0;
#if REFLECTION || COMPOSITE
    float2 texCoord1 : TEXCOORD1;
#endif
    SHADOW_OUTPUTS
    float fog : FOG;
};

VertexOutput main(VertexInput v) {
    VertexOutput o;

    float4 viewPos = float4(mul(boneMatrix[0], v.position), 1);
#if NEEDS_NORMAL
    float3 viewNormal = normalize(mul((float3x3)boneMatrix[0], v.normal));
#endif

    o.position = mul(projMatrix, viewPos);

#if LIGHTING
    float3 light = saturate(dot(-sunDir, viewNormal)) * sunDiffuse + sunAmbient;
    light = saturate(PointLights(light, viewPos.xyz, viewNormal));
#if UNIFIED
    o.color0.rgb = saturate(matDiffuse.rgb * light + v.color0.rgb + matEmissive.rgb);
#else
    o.color0.rgb = saturate(v.color0.rgb * light + matEmissive.rgb);
#endif
    o.color0.a = saturate(v.color0.a);
#else
    o.color0 = v.color0;
#endif

#if SPECULAR
#if LIGHTING
    float3 halfVector = normalize(normalize(viewPos.xyz) + sunDir);
    o.color1 = float4(pow(saturate(dot(viewNormal, -halfVector)), sunSpec.w) * sunSpec.rgb, 1);
#else
    o.color1 = 0;
#endif
#endif
#if COMPOSITE
    o.color1 = v.color1;
#endif

    o.fog = ComputeFog(viewPos.z, fogParams);
    o.texCoord0 = v.texCoord0;
#if REFLECTION
    float3 eye = normalize(viewPos.xyz);
    o.texCoord1 = (eye - viewNormal * (2 * dot(eye, viewNormal))).xy;
#endif
#if COMPOSITE
    o.texCoord1 = v.texCoord1;
#endif
#if SHADOWS
    WRITE_SHADOW_OUTPUTS(o, viewPos, viewNormal)
#endif

    return o;
}
