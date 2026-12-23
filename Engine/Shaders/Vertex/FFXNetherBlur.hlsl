#pragma blis name FFXNetherBlur
#pragma blis stage vertex
#pragma blis require dx_2_0

// PassNetherBlur::Execute. Every vertex has its own direction, which the engine animates with noise.
float angle : register(c0);
float2 blurScale : register(c1);   // distance between two taps
float convergence : register(c2);  // CGxDevice::StereoGetConvergence; the perspective divide takes it out again

struct VertexOutput {
    float4 position : POSITION;
    float2 texCoord0 : TEXCOORD0;
    float2 texCoord1 : TEXCOORD1;
    float2 texCoord2 : TEXCOORD2;
    float2 texCoord3 : TEXCOORD3;
};

VertexOutput main(float4 position : POSITION, float4 noise : COLOR0, float2 texCoord : TEXCOORD0) {
    VertexOutput o;

    o.position.xy = position.xy * convergence;

    float2 direction;
    sincos(fmod((noise.x * 2 - 1) * 3 + angle, 6.28318530718), direction.y, direction.x);

    // Half a texel of the 256x192 target.
    float2 uv = texCoord + float2(-0.5 / 256, -0.5 / 192);
    o.texCoord0 = uv;
    uv += direction * blurScale.x;
    o.texCoord1 = uv;
    uv += direction * blurScale.x;
    o.texCoord2 = uv;
    uv += direction * blurScale.x;
    o.texCoord3 = uv;

    o.position.zw = float2(0, 1) * convergence;

    return o;
}
