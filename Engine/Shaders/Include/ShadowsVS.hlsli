// Vertex side of the shadow maps. The including shader declares shadowMatrix[4], whose register differs.
#include "Shadows.hlsli"

#if SHADOWS
ShadowPositions GetShadowPositions(float4 viewPos) {
    ShadowPositions positions;
#if SHADOWS == SHADOWS_ONE_MAP
    positions.map0 = mul(shadowMatrix[0], viewPos);
#else
    float3 map3 = mul(shadowMatrix[3], viewPos);
    positions.map0 = float4(mul(shadowMatrix[0], viewPos), map3.x);
    positions.map1 = float4(mul(shadowMatrix[1], viewPos), map3.y);
    positions.map2 = float4(mul(shadowMatrix[2], viewPos), map3.z);
#endif
    return positions;
}

ShadowCoords GetShadowCoords(float4 viewPos, float3 viewNormal) {
    ShadowCoords coords;
    coords.viewPos = viewPos.xyz;
    coords.viewNormal = viewNormal;
    coords.positions = GetShadowPositions(viewPos);
    return coords;
}
#endif
