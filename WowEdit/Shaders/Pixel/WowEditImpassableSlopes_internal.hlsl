#pragma blis name WowEditImpassableSlopes_internal
#pragma blis stage pixel

// Red where the ground is too steep to walk on: more than 50 degrees, as World::GetFacets (WORLD_QUERY_WALKABLE_ONLY).
#include "../Include/WowEditTerrain.hlsli"

float3 upVector : register(c0);

static const float COS_50_DEGREES = 0.6427876;

float4 main(PixelInput i) : COLOR0 {
    float3 normal = normalize(cross(ddx(i.vpos), ddy(i.vpos)));
    return dot(normal, upVector) < COS_50_DEGREES ? float4(1, 0, 0, 0.25) : 0;
}
