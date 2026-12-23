#pragma blis name patter
#pragma blis stage vertex
#pragma blis require dx_2_0

// The splash of a rain drop.
float4 fogParams : register(c0);     // scale, bias, density
float3 cameraPos : register(c1);
float4x4 viewProj : register(c2);
float age : register(c6);
float4 color : register(c7);
float3 cornerOffset[3] : register(c8); // left, top, right: view aligned
float2 cornerTexCoord[3] : register(c11);

#define FOGGED 1
#include "../Include/Weather.hlsli"

struct VertexInput {
    float3 position : POSITION;
    float4 color : COLOR0;           // a is the corner
    float2 life : TEXCOORD0;         // birth, death
};

struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float2 texCoord : TEXCOORD0;
    float fog : FOG;
};

VertexOutput main(VertexInput v) {
    VertexOutput o;

    int corner = D3DCOLORtoUBYTE4(v.color).a;
    float3 position = v.position + cornerOffset[corner] - cameraPos;

    // 0 seen from the side, 1 from above: sinks the splash into the ground and picks the texture's row.
    float above = max(-(position.z / length(position)), 0);
    position += (above * 0.5) * -cornerOffset[1];
    position.z += above / 12;

    o.position = mul(viewProj, float4(position, 1));
    o.fog = FogByHeight(position.z);

    // The texture has 4 by 4 frames.
    int2 frame;
    frame.x = (age - v.life.x) * 15.96;
    frame.y = (1 - above) * 3.99;
    o.texCoord = frame * 0.25 + cornerTexCoord[corner];
    o.color.rgb = color.rgb;
    o.color.a = (v.life.x < age) * (age < v.life.y);

    return o;
}
