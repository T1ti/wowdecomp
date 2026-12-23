#pragma blis name WaterRipples
#pragma blis stage vertex

float4x4 worldViewProj : register(c0);

struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float2 texCoord : TEXCOORD0;
};

VertexOutput main(float4 position : POSITION, float4 color : COLOR0, float2 texCoord : TEXCOORD0) {
    VertexOutput o;

    o.position = mul(float4(position.xyz, 1), worldViewProj);
    o.color = color;
    o.texCoord = texCoord;

    return o;
}
