// vsLiquidWater and vsLiquidWaterNoSpec, which differ by SPECULAR only.

// Liquid::CMaterialWater::Render picks the shader by the number of point lights.
#pragma blis permute POINT_LIGHTS 0 1 2 3

#include "LiquidVS.hlsli"

struct VertexInput {
    float4 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR0;
    float2 texCoord0 : TEXCOORD0;
    float2 texCoord1 : TEXCOORD1;
};

struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
#if SPECULAR
    float4 specular : COLOR1;
#endif
    float2 texCoord0 : TEXCOORD0;
    float2 texCoord1 : TEXCOORD1;
    float fog : FOG;
};

VertexOutput main(VertexInput v) {
    VertexOutput o;

    float4 viewPos = mul(float4(v.position.xyz, 1), modelView);
    float3 viewNormal = mul(v.normal, (float3x3)modelView);

    o.position = mul(viewPos, projection);
    o.texCoord1 = LiquidTexCoord(v.texCoord0, 0);
    o.texCoord0 = LiquidTexCoord(v.texCoord1, 1);
    o.fog = ComputeFog(viewPos.z, fogParams);

    float3 light = sunDiffuse * saturate(dot(-sunDir, viewNormal)) + sunAmbient;
#if POINT_LIGHTS
    for (int i = 0; i < POINT_LIGHTS; i++) {
        light += ComputePointLight(pointLights[i], pointLights[i].position, viewPos.xyz, viewNormal);
    }
#endif
    o.color = float4(light, 1) * v.color;

#if SPECULAR
    float3 halfVector = normalize(normalize(viewPos.xyz) + sunDir);
    o.specular = float4(pow(max(dot(-halfVector, viewNormal), 0), sunSpecular.w) * sunSpecular.rgb, 1);
#endif

    return o;
}
