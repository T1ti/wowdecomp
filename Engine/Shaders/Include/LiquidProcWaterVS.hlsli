// vsLiquidProcWater and vsLiquidProcWater_Editor: the editor's world has y up (Z_UP 0).

// Liquid::CMaterialProcWater::Render picks the shader by the number of point lights, which no permutation uses.
#pragma blis permute POINT_LIGHTS 0 1 2 3

#include "LiquidVS.hlsli"

#define MAX_RAD_WAVES 3
#define MAX_DIR_WAVES 3

// VSWaveConstants (LiquidMaterials.cpp). The client's struct calls the first kind directional and the second one
// circular, but this is how the shader reads them.
float3 radialPhase : register(c46);
float3 directionalPhase : register(c47);
float4 radialWaves[MAX_RAD_WAVES] : register(c48);           // xy: center, z: frequency, w: amplitude
float3 radialFalloff : register(c51);                        // 1 / radius
float3 directionalFalloff : register(c52);                   // 1 / radius
float4 directionalWaves[MAX_DIR_WAVES] : register(c53);      // xy: center, zw: direction
float3 directionalFrequency : register(c56);
float3 directionalAmplitude : register(c57);

struct VertexInput {
    float4 position : POSITION;
    float2 texCoord0 : TEXCOORD0;
    float2 texCoord1 : TEXCOORD1;
};

// The texture coordinates go in pairs, the second one swapped (read it as .wz).
struct VertexOutput {
    float4 position : POSITION;
    float4 texCoord01 : TEXCOORD0;
    float4 texCoord23 : TEXCOORD1;
    float4 texCoord45 : TEXCOORD2;
    float3 worldPos : TEXCOORD3;
    float3 tangent : TEXCOORD4;
    float3 binormal : TEXCOORD5;
    float3 normal : TEXCOORD6;
    float fog : FOG;
};

float RadialWave(float2 position, float2 offset, int i) {
    float distance = length(position + offset - radialWaves[i].xy);
    float amplitude = saturate(1 - distance * radialFalloff[i]) * radialWaves[i].w;
    return sin(distance * radialWaves[i].z - radialPhase[i]) * amplitude;
}

// The original adds the offset after the frequency, so it is not half a yard there.
float DirectionalWave(float2 position, float2 offset, int i) {
    float distance = length(position + offset - directionalWaves[i].xy);
    float amplitude = directionalAmplitude[i] * saturate(1 - distance * directionalFalloff[i]);
    return sin(dot(position * directionalFrequency[i] + offset, directionalWaves[i].zw) - directionalPhase[i]) * amplitude;
}

VertexOutput main(VertexInput v) {
    VertexOutput o;

    // The surface stays flat: the waves only tilt its normal, from their height here and half a yard further on x and y.
    float2 position = v.position.xy;
    float height = 0;
    float heightX = 0;
    float heightY = 0;
    int i;
    for (i = 0; i < MAX_RAD_WAVES; i++) {
        height += RadialWave(position, 0, i);
        heightX += RadialWave(position, float2(0.5, 0), i);
        heightY += RadialWave(position, float2(0, 0.5), i);
    }
    for (i = 0; i < MAX_DIR_WAVES; i++) {
        height += DirectionalWave(position, 0, i);
        heightX += DirectionalWave(position, float2(0.5, 0), i);
        heightY += DirectionalWave(position, float2(0, 0.5), i);
    }

#if Z_UP
    float3 tangent = normalize(float3(1, 0, heightX - height));
    float3 binormal = normalize(float3(0, 1, heightY - height));
#else
    float3 tangent = normalize(float3(1, heightX - height, 0));
    float3 binormal = normalize(float3(0, heightY - height, 1));
#endif
    float3 normal = cross(tangent, binormal);

    float4 viewPos = mul(float4(v.position.xyz, 1), modelView);
    o.position = mul(viewPos, projection);
    o.texCoord01.xy = LiquidTexCoord(v.texCoord0, 0);
    o.texCoord01.wz = LiquidTexCoord(v.texCoord0, 1);
    o.texCoord23.xy = LiquidTexCoord(v.texCoord0, 2);
    o.texCoord23.wz = LiquidTexCoord(v.texCoord0, 3);
    o.texCoord45.xy = LiquidTexCoord(v.texCoord1, 4);
    o.texCoord45.wz = LiquidTexCoord(v.texCoord0, 5);
    o.fog = ComputeFog(viewPos.z, fogParams);
    o.worldPos = v.position.xyz;
    o.tangent = tangent;
    o.binormal = binormal;
    o.normal = normal;

    return o;
}
