// Vertex shaders of WMO (map object) groups. A shader's name says what it writes, and each part has its function here:
//
//   MapObj     MapObjColor                Specular   SunSpecular in the second color
//   MapObjU    MapObjUColor               Refl       TexCoordRefl in the second texture coordinate
//
// WMOs have no bones; the BONES permutations are there because CShaderEffect loads the same 90 for every effect.
#define MAPOBJ 1
#include "ShaderEffectVS.hlsli"

// The compiler leaves out what a permutation does not use.
struct VertexInput {
    float4 position : POSITION;
    float3 normal : NORMAL;
    float4 color0 : COLOR0;
    float4 color1 : COLOR1;
    float2 texCoord0 : TEXCOORD0;
    float2 texCoord1 : TEXCOORD1;
};

ViewVertex TransformVertex(VertexInput v) {
    return TransformVertex(boneMatrix[0], v.position, v.normal);
}

// The vertex color is multiplied with the light.
float4 MapObjColor(ViewVertex view, float4 vertexColor) {
#if LIGHTING
    return saturate(float4(vertexColor.rgb * ComputeLight(view) + matEmissive.rgb, vertexColor.a));
#else
    return vertexColor;
#endif
}

// The vertex color is light itself, and is added to it.
float4 MapObjUColor(ViewVertex view, float4 vertexColor) {
#if LIGHTING
    return saturate(float4(matDiffuse.rgb * ComputeLight(view) + vertexColor.rgb + matEmissive.rgb, vertexColor.a));
#else
    return vertexColor;
#endif
}

float4 SunSpecular(ViewVertex view) {
#if LIGHTING
    float3 halfVector = normalize(normalize(view.position.xyz) + sunDir);
    return float4(pow(saturate(dot(view.normal, -halfVector)), sunSpec.w) * sunSpec.rgb, 1);
#else
    return 0;
#endif
}

float2 TexCoordRefl(ViewVertex view) {
    return reflect(normalize(view.position.xyz), view.normal).xy;
}
