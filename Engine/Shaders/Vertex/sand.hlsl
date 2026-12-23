#pragma blis name sand
#pragma blis stage vertex
#pragma blis require dx_2_0

float4 fogColor : register(c0);
float3 cameraPos : register(c3);
float4x4 viewProj : register(c4);
float age : register(c8);
float4 sizeParams : register(c9);  // scale and bias of the distance, size in pixels

#include "../Include/Weather.hlsli"

#define FADE_TIME 0.2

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

    float duration = v.life.y - v.life.x;
    float time = min(max(age - v.life.x, 0), duration);
    float3 position = v.position + v.velocity * time - cameraPos;
    o.position = mul(viewProj, float4(position, 1));
    o.size = PointSize(length(position), sizeParams);

    float alpha = (1 - FadeOut(time, 0, FADE_TIME)) * FadeOut(time, duration - FADE_TIME, duration);
    o.color = float4(1, 1, 1, alpha) * fogColor;

    return o;
}
