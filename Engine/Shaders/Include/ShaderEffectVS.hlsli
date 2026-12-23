// Vertex side of CShaderEffect (Engine/Source/ShaderEffect/ShaderEffect.cpp), shared by the M2 and WMO shaders.
//
// CShaderEffect::SetDefaultShaders picks the permutation as
//   LIGHTING + 2 * (LIGHTS + 5 * (BONES + 3 * SHADOWS))
// which is these four pragmas in this order (the last one varies fastest), 90 = VTX_SHADER_PERM_CNT in all.
#pragma blis permute SHADOWS 0 1 2   // CShadowCache mode, capped at 2: off, one map, four maps
#pragma blis permute BONES 0 1 2     // bone influences: none, one, up to four
#pragma blis permute LIGHTS 0 1 2 3 4 // point lights
#pragma blis permute LIGHTING 0 1

float4x4 projMatrix : register(c2);             // UpdateProjMatrix
float2x4 texMatrix0 : register(c6);             // SetTexMtx, stage 0
float2x4 texMatrix1 : register(c8);             // SetTexMtx, stage 1
#if MAPOBJ
float3 sunAmbient : register(c10);              // MapObjRender uploads the two the other way round
float3 sunDiffuse : register(c11);
#else
float3 sunDiffuse : register(c10);              // SetLocalLighting
float3 sunAmbient : register(c11);              // SetLocalLighting
#endif
float3 sunDir : register(c12);                  // SetLocalLighting, SetGlobalLighting; view space
float4 sunSpec : register(c13);                 // SetGlobalLighting; w is the specular exponent
float4 lightColor[4] : register(c17);           // LocalLights::m_color
float4 lightPosition[4] : register(c21);        // LocalLights::m_position; view space
float4 lightConstantAttenuation : register(c25);
float4 lightLinearAttenuation : register(c26);
float4 lightQuadraticAttenuation : register(c27);
float4 matDiffuse : register(c28);              // SetDiffuse
float4 matEmissive : register(c29);             // SetEmissive
float4 fogParams : register(c30);               // SetFogParams: scale, bias, density
float3x4 boneMatrix[64] : register(c31);        // model to view; UpdateWorldViewMatrix writes the first one
float3x4 shadowMatrix[4] : register(c224);      // CShadowCache; view space to shadow map, one per band
