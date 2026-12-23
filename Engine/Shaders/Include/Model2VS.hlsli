// Vertex shader of M2 models and particles. The including file sets, after the parts of its name:
//
//   VERTEX_COLOR   COLOR_DIFFUSE   material diffuse and emissive, lit (Diffuse_*)
//                  COLOR_CDIFFUSE  vertex color and material emissive, lit (CDiffuse_*)
//                  COLOR_VERTEX    vertex color as is (Color_*)
//   STAGE0/STAGE1  TEX_T1, TEX_T2  texture coordinate set 1 or 2, through the stage's matrix (T1, T2)
//                  TEX_ENV         sphere map (Env)
//                  TEX_PROJ        view space position through the stage's matrix (Proj)
#define COLOR_DIFFUSE 0
#define COLOR_CDIFFUSE 1
#define COLOR_VERTEX 2

#define TEX_NONE 0
#define TEX_T1 1
#define TEX_T2 2
#define TEX_ENV 3
#define TEX_PROJ 4

#ifndef STAGE1
#define STAGE1 TEX_NONE
#endif

#include "ShaderEffectVS.hlsli"
#include "VertexCommon.hlsli"
#include "VertexLighting.hlsli"
#include "Skinning.hlsli"

#if STAGE1 == TEX_NONE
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

#include "VertexShadows.hlsli"

// A Color_* shader has no normal to give; the lit permutations have no vertex color either and use white.
#define HAS_NORMAL (VERTEX_COLOR != COLOR_VERTEX && (LIGHTING || SHADOWS))
#define NEEDS_NORMAL (HAS_NORMAL || STAGE0 == TEX_ENV || STAGE1 == TEX_ENV)
#define HAS_COLOR (VERTEX_COLOR == COLOR_CDIFFUSE || (VERTEX_COLOR == COLOR_VERTEX && !LIGHTING))

struct VertexInput {
    float4 position : POSITION;
    BONE_INPUTS
#if NEEDS_NORMAL
    float3 normal : NORMAL;
#endif
#if HAS_COLOR
    float4 color : COLOR0;
#endif
#if STAGE0 == TEX_T1 || STAGE1 == TEX_T1
    float2 texCoord0 : TEXCOORD0;
#endif
#if STAGE0 == TEX_T2 || STAGE1 == TEX_T2
    float2 texCoord1 : TEXCOORD1;
#endif
};

struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float2 texCoord0 : TEXCOORD0;
#if STAGE1 != TEX_NONE
    float2 texCoord1 : TEXCOORD1;
#endif
    SHADOW_OUTPUTS
    float fog : FOG;
};

float2 SphereMap(float3 viewPos, float3 viewNormal) {
    float3 eye = -normalize(viewPos);
    float3 r = eye - 2 * dot(eye, viewNormal) * viewNormal;
    r.z += 1;
    return r.xy / sqrt(dot(r, r)) * 0.5 + 0.5;
}

// The matrix goes with the coordinate set, not with the stage: T2 always uses the second one. Only a projection
// takes the matrix of its stage.
float2 StageTexCoord(int source, float2x4 stageMatrix, VertexInput v, float4 viewPos, float3 viewNormal) {
    float2 result = 0;
#if STAGE0 == TEX_T1 || STAGE1 == TEX_T1
    if (source == TEX_T1) {
        result = mul(texMatrix0, TexCoord(v.texCoord0));
    }
#endif
#if STAGE0 == TEX_T2 || STAGE1 == TEX_T2
    if (source == TEX_T2) {
        result = mul(texMatrix1, TexCoord(v.texCoord1));
    }
#endif
    if (source == TEX_ENV) {
        result = SphereMap(viewPos.xyz, viewNormal);
    }
    if (source == TEX_PROJ) {
        result = mul(stageMatrix, viewPos);
    }
    return result;
}

VertexOutput main(VertexInput v) {
    VertexOutput o;

    float3x4 modelView = BONE_MATRIX(v);
    float4 viewPos = float4(mul(modelView, v.position), 1);
#if NEEDS_NORMAL
    float3 viewNormal = normalize(mul((float3x3)modelView, v.normal));
#else
    float3 viewNormal = float3(0, 0, 1);
#endif

    o.position = mul(projMatrix, viewPos);

#if VERTEX_COLOR == COLOR_VERTEX
#if HAS_COLOR
    o.color = v.color;
#else
    o.color = 1;
#endif
#else
#if VERTEX_COLOR == COLOR_CDIFFUSE
    float4 diffuse = v.color;
#else
    float4 diffuse = matDiffuse;
#endif
#if VERTEX_COLOR == COLOR_CDIFFUSE && !LIGHTING
    o.color = diffuse;
#else
#if LIGHTING
    float3 light = saturate(dot(-sunDir, viewNormal)) * sunDiffuse + sunAmbient;
    diffuse *= float4(saturate(PointLights(light, viewPos.xyz, viewNormal)), 1);
#endif
    o.color = saturate(diffuse + matEmissive);
#endif
#endif

    o.fog = ComputeFog(viewPos.z, fogParams);
    o.texCoord0 = StageTexCoord(STAGE0, texMatrix0, v, viewPos, viewNormal);
#if STAGE1 != TEX_NONE
    o.texCoord1 = StageTexCoord(STAGE1, texMatrix1, v, viewPos, viewNormal);
#endif
    WRITE_SHADOW_OUTPUTS(o, viewPos, viewNormal)

    return o;
}
