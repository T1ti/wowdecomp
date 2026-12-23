// The full screen effects (Engine/Source/FFX, FFXEffects.cpp).
//
// They only exist for dx_2_0 and older: their passes draw without a vertex shader, which a ps_3_0 shader does not
// allow. The Shader Model 3 client loads these (CGxDevice::IShaderLoad falls back to the next lower target).

// FFX::SHADER_TEXCOORD: normalized coordinates, or texels (OpenGL's rectangle textures). The same code in Direct3D.
#pragma blis permute RECT 0 1

sampler2D texture0 : register(s0);
sampler2D texture1 : register(s1);
sampler2D texture2 : register(s2);
sampler2D texture3 : register(s3);

// Four taps, which the engine offsets (FFX::SetupVB_PCT4).
struct FourTaps {
    float2 texCoord0 : TEXCOORD0;
    float2 texCoord1 : TEXCOORD1;
    float2 texCoord2 : TEXCOORD2;
    float2 texCoord3 : TEXCOORD3;
};

float4 SampleFourTaps(FourTaps i, float outer, float inner) {
    float4 color = tex2D(texture0, i.texCoord0) * outer;
    color += tex2D(texture1, i.texCoord1) * inner;
    color += tex2D(texture2, i.texCoord2) * inner;
    color += tex2D(texture3, i.texCoord3) * outer;
    return color;
}

// The blurred screen over the sharp one. PassGlow::m_color: b is how much of the picture is blurred, a the strength of
// the glow.
float4 Glow(float3 screen, float3 blur, float4 color) {
    return float4(lerp(screen, blur, color.b) + blur * blur * color.a, 1);
}
