// Bone matrix of a vertex, by the BONES permutation (ShaderEffectVS.hlsli).
#if BONES == 0
#define BONE_INPUTS
#elif BONES == 1
#define BONE_INPUTS                      \
    int4 blendIndices : BLENDINDICES;
#else
#define BONE_INPUTS                      \
    float4 blendWeights : BLENDWEIGHT;   \
    int4 blendIndices : BLENDINDICES;
#endif

float3x4 BlendBones(float4 weights, int4 indices) {
    return boneMatrix[indices.x] * weights.x +
           boneMatrix[indices.y] * weights.y +
           boneMatrix[indices.z] * weights.z +
           boneMatrix[indices.w] * weights.w;
}

#if BONES == 0
#define BONE_MATRIX(v) boneMatrix[0]
#elif BONES == 1
#define BONE_MATRIX(v) boneMatrix[v.blendIndices.x]
#else
#define BONE_MATRIX(v) BlendBones(v.blendWeights, v.blendIndices)
#endif
