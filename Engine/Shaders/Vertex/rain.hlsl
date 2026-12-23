#pragma blis name rain
#pragma blis stage vertex
#pragma blis require dx_2_0

float4 fogParams : register(c0);     // scale, bias, density
float3 cameraPos : register(c1);
float4x4 viewProj : register(c2);
float age : register(c6);
float4 color : register(c7);
float3x3 motionBlur : register(c8);  // Rain::GetMotionBlurMatrix
float windTilt : register(c11);      // Rain::GetWindTiltFactor
// Per corner of a drop, which is one triangle: 0 and 1 the bottom, 2 the top.
float2 cornerTexCoord[3] : register(c12);
float3 cornerWidth[3] : register(c15);
float3 cornerLength[3] : register(c18);

#define FOGGED 1
#include "../Include/Weather.hlsli"

struct VertexInput {
    float3 position : POSITION;
    float3 velocity : NORMAL;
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

    // The top reaches the ground later than the bottom.
    float topDeath = windTilt / -v.velocity.z + v.life.y;
    o.color.a = (v.life.x < age) * (age < topDeath);

    int corner = D3DCOLORtoUBYTE4(v.color).a;
    float bottomTime = min(v.life.y, age) - v.life.x;
    float topTime = min(topDeath, age) - v.life.x;
    float3 position = v.position + v.velocity * (corner >= 2 ? topTime : bottomTime);

    float3 view = normalize(cameraPos - position);
    float3 up = normalize(-v.velocity);
    float3 right = normalize(cross(view, up));
    float3 offset = right * cornerWidth[corner] + up * cornerLength[corner];
    position = position + mul(offset, motionBlur) - cameraPos;

    o.position = mul(viewProj, float4(position, 1));
    o.fog = FogByHeight(position.z);
    o.texCoord = cornerTexCoord[corner];
    o.color.rgb = color.rgb;

    return o;
}
