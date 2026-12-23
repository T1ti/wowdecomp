// Pixel side of CShaderEffect (Engine/Source/ShaderEffect/ShaderEffect.cpp), shared by the M2 and WMO shaders.
//
// SelectShadowShader and CShaderEffect::SetShaders pick the permutation as
//   SHADOWS + 4 * (HW_PCF + 2 * ALPHA_TEST)
// which is these three pragmas in this order (the last one varies fastest), 16 = PIX_SHADER_PERM_CNT in all.
#pragma blis permute ALPHA_TEST 0 1  // the shader does the alpha test
#pragma blis permute HW_PCF 0 1      // the shadow maps are depth textures the sampler compares and filters
#pragma blis permute SHADOWS 0 1 2 3 // CShadowCache::GetShadowValue

float4 fogColor : register(c2);      // w is the alpha test's reference
float4 cutoffPlane : register(c3);   // SetShadowMapGenericInterior; past it the first map fades out
float3 sunDir : register(c4);        // CShadowCache::s_sunDirViewSpace
float2 pcfOffsets[8] : register(c5); // CShadowCache::s_pcfOffsets

sampler2D texture0 : register(s0);
sampler2D texture1 : register(s1);
sampler2D shadowMap0 : register(s4);
sampler2D shadowMap1 : register(s5);
sampler2D shadowMap2 : register(s6);
sampler2D shadowMap3 : register(s7);

float3 ApplyFog(float3 color, float fog) {
    return lerp(fogColor.rgb, color, fog);
}

void AlphaTest(float alpha) {
#if ALPHA_TEST
    clip(alpha - fogColor.a);
#endif
}
