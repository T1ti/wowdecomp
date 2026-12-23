// Model to view matrix of a vertex, by the BONES permutation.
float3x4 BlendBones(float4 weights, int4 indices) {
#if BONES == 0
    return boneMatrix[0];
#elif BONES == 1
    return boneMatrix[indices.x];
#else
    return boneMatrix[indices.x] * weights.x +
           boneMatrix[indices.y] * weights.y +
           boneMatrix[indices.z] * weights.z +
           boneMatrix[indices.w] * weights.w;
#endif
}
