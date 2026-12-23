#pragma blis name snowpoint
#pragma blis stage vertex
#pragma blis require dx_2_0

float3 cameraPos : register(c1);
float4x4 viewProj : register(c2);
float age : register(c6);
float4 sizeParams : register(c7);  // scale and bias of the distance, size in pixels
float4 color : register(c8);

#include "../Include/Weather.hlsli"

struct VertexInput {
    float3 position : POSITION;
    float3 velocity : NORMAL;
    float2 life : TEXCOORD0;       // birth, death
};

struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float size : PSIZE;
};

VertexOutput main(VertexInput v) {
    VertexOutput o;

    float time = min(v.life.y, age) - v.life.x;
    float3 position = v.position + v.velocity * time - cameraPos;
    o.position = mul(viewProj, float4(position, 1));
    o.size = max(1, PointSize(length(position), sizeParams));

    // A flake appears within its first second, and lies a quarter of one before it is gone.
    float fade = FadeOut(max(0, age - v.life.y), 0, 0.25);
    o.color.rgb = color.rgb;
    o.color.a = fade < 1 ? fade : time;

    return o;
}
