// Vertex side of CShaderEffect (Engine/Source/ShaderEffect/ShaderEffect.cpp), shared by the M2 and WMO shaders.
//
// The including shader defines TEXTURES, how many texture coordinates it writes, 1 or 2; and COLORS 2 if it writes a
// second color.
//
// CShaderEffect::SetDefaultShaders picks the permutation as
//   LIGHTING + 2 * (LIGHTS + 5 * (BONES + 3 * SHADOWS))
// which is these four pragmas in this order (the last one varies fastest), 90 = VTX_SHADER_PERM_CNT in all.
#pragma blis permute SHADOWS 0 1 2   // Shadows.hlsli
#pragma blis permute BONES 0 1 2     // bone influences: none, one, up to four
#pragma blis permute LIGHTS 0 1 2 3 4 // point lights
#pragma blis permute LIGHTING 0 1

float4x4 projMatrix : register(c2);             // UpdateProjMatrix
float2x4 texMatrix0 : register(c6);             // SetTexMtx, stage 0
float2x4 texMatrix1 : register(c8);             // SetTexMtx, stage 1
#if MAPOBJ
float3 sunAmbient : register(c10);              // MapObjRender uploads the two the other way round
float3 sunDiffuse : register(c11);
#else
float3 sunDiffuse : register(c10);              // SetLocalLighting
float3 sunAmbient : register(c11);              // SetLocalLighting
#endif
float3 sunDir : register(c12);                  // SetLocalLighting, SetGlobalLighting; view space
float4 sunSpec : register(c13);                 // SetGlobalLighting; w is the specular exponent
float4 lightColor[4] : register(c17);           // LocalLights::m_color
float4 lightPosition[4] : register(c21);        // LocalLights::m_position; view space
float4 lightConstantAttenuation : register(c25);
float4 lightLinearAttenuation : register(c26);
float4 lightQuadraticAttenuation : register(c27);
float4 matDiffuse : register(c28);              // SetDiffuse
float4 matEmissive : register(c29);             // SetEmissive
float4 fogParams : register(c30);               // SetFogParams: scale, bias, density
float3x4 boneMatrix[64] : register(c31);        // model to view; UpdateWorldViewMatrix writes the first one
float3x4 shadowMatrix[4] : register(c224);      // CShadowCache; view space to shadow map, one per band

#ifndef COLORS
#define COLORS 1
#endif

#include "VertexCommon.hlsli"
#include "ShadowsVS.hlsli"

struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
#if COLORS == 2
    float4 color1 : COLOR1;
#endif
    float2 texCoord0 : TEXCOORD0;
#if TEXTURES == 2
    float2 texCoord1 : TEXCOORD1;
#endif
#if SHADOWS
    ShadowCoords shadow : SHADOW_COORDS;
#endif
    float fog : FOG;
};

// A vertex in view space.
struct ViewVertex {
    float4 position;
    float3 normal;
};

ViewVertex TransformVertex(float3x4 modelView, float4 position, float3 normal) {
    ViewVertex view;
    view.position = float4(mul(modelView, position), 1);
    view.normal = normalize(mul((float3x3)modelView, normal));
    return view;
}

// What all of them write alike. The caller adds the colors and texture coordinates.
VertexOutput BeginOutput(ViewVertex view) {
    VertexOutput o = (VertexOutput)0;
    o.position = mul(projMatrix, view.position);
    o.fog = ComputeFog(view.position.z, fogParams);
#if SHADOWS
    o.shadow = GetShadowCoords(view.position, view.normal);
#endif
    return o;
}

// Up to four lights at once: the attenuation constants have a component per light.
float3 PointLights(ViewVertex view) {
    float3 color = 0;
#if LIGHTS
    float4 distanceSquared = 0;
    float4 nDotL = 0;
    int i;

    for (i = 0; i < LIGHTS; i++) {
        float3 toLight = lightPosition[i].xyz - view.position.xyz;
        nDotL[i] = dot(toLight, view.normal);
        distanceSquared[i] = dot(toLight, toLight);
    }

    float4 invDistance = rsqrt(distanceSquared);
    float4 attenuation = 1 / (lightConstantAttenuation + lightLinearAttenuation * distanceSquared * invDistance + lightQuadraticAttenuation * distanceSquared);
    float4 intensity = max(nDotL * invDistance, 0) * attenuation;

    for (i = 0; i < LIGHTS; i++) {
        color += lightColor[i].rgb * intensity[i];
    }
#endif
    return color;
}

// All the light a vertex gets (LIGHTING).
float3 ComputeLight(ViewVertex view) {
    return saturate(sunDiffuse * saturate(dot(-sunDir, view.normal)) + sunAmbient + PointLights(view));
}
