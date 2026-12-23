// Vertex shaders of M2 models and particles. A shader's name says what it writes: the color, then a texture coordinate
// per texture. Each part has its function here.
//
//   Diffuse    LitColor with the material's color    T1, T2   TexCoordT1, TexCoordT2: the vertex's own
//   CDiffuse   LitColor with the vertex color        Env      TexCoordEnv: a sphere map
//   Color      VertexColor, not lit                  Proj     TexCoordProj: projected from the view
#include "ShaderEffectVS.hlsli"
#include "Skinning.hlsli"

// The compiler leaves out what a permutation does not use.
struct VertexInput {
    float4 position : POSITION;
    float4 blendWeights : BLENDWEIGHT;
    int4 blendIndices : BLENDINDICES;
    float3 normal : NORMAL;
    float4 color : COLOR0;
    float2 texCoord0 : TEXCOORD0;
    float2 texCoord1 : TEXCOORD1;
};

ViewVertex TransformVertex(VertexInput v) {
    return TransformVertex(BlendBones(v.blendWeights, v.blendIndices), v.position, v.normal);
}

float4 LitColor(ViewVertex view, float4 diffuse) {
#if LIGHTING
    diffuse.rgb *= ComputeLight(view);
#endif
    return saturate(diffuse + matEmissive);
}

// The matrix goes with the coordinate set, not with the stage.
float2 TexCoordT1(VertexInput v) {
    return mul(texMatrix0, TexCoord(v.texCoord0));
}

float2 TexCoordT2(VertexInput v) {
    return mul(texMatrix1, TexCoord(v.texCoord1));
}

float2 TexCoordEnv(ViewVertex view) {
    float3 r = reflect(-normalize(view.position.xyz), view.normal);
    r.z += 1;
    return r.xy / length(r) * 0.5 + 0.5;
}

float2 TexCoordProj(ViewVertex view, float2x4 stageMatrix) {
    return mul(stageMatrix, view.position);
}
