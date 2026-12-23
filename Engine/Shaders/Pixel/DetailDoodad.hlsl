#pragma blis name DetailDoodad
#pragma blis stage pixel

// CDetailDoodad::SetupPixelShader: SHADOWS + DETAILDOODAD_PS_SHADOWS * HW_PCF
#pragma blis permute HW_PCF 0 1
#pragma blis permute SHADOWS 0 1 2 3

// CShadowCache::SetShadowMapDetailDoodad
float4 fogColor : register(c2);
float4 cutoffPlane : register(c3);
float3 sunDir : register(c4);
float2 pcfOffsets[8] : register(c5);

sampler2D texture0 : register(s0);
sampler2D shadowMap0 : register(s4);
sampler2D shadowMap1 : register(s5);
sampler2D shadowMap2 : register(s6);
sampler2D shadowMap3 : register(s7);

#define SHADOW_TEXCOORD0 TEXCOORD1
#define SHADOW_TEXCOORD1 TEXCOORD2
#define SHADOW_TEXCOORD2 TEXCOORD3
#define SHADOW_TEXCOORD3 TEXCOORD4
#define SHADOW_TEXCOORD4 TEXCOORD5
#include "../Include/GenericShadows.hlsli"

struct Input {
    float4 color : COLOR0; // w is the shadow baked in the terrain below
    float4 fade : COLOR1;
    float2 texCoord : TEXCOORD0;
    SHADOW_INPUTS
    float fog : FOG;
};

float4 main(Input i) : COLOR0 {
    float4 texel = tex2D(texture0, i.texCoord);

    float4 result;
    result.a = texel.a * i.fade.x;
    float3 color = SHADOW_FACTOR(i, i.color.a) * i.color.rgb;
    result.rgb = lerp(fogColor.rgb, texel.rgb * color, i.fog);
    return result;
}
