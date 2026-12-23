#pragma blis name vsLiquidMagma
#pragma blis stage vertex

#include "../Include/LiquidVS.hlsli"

struct VertexInput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float2 texCoord : TEXCOORD0;
};

struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float2 texCoord : TEXCOORD0;
    float fog : FOG;
};

VertexOutput main(VertexInput v) {
    VertexOutput o;

    float4 viewPos = mul(float4(v.position.xyz, 1), modelView);

    o.position = mul(viewPos, projection);
    o.fog = ComputeFog(viewPos.z, fogParams);
    o.texCoord = LiquidTexCoord(v.texCoord, 0);
    o.color = v.color;

    return o;
}
