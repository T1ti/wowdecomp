#pragma blis name TerrainSM
#pragma blis stage pixel

float4 depthScale : register(c1); // w, 1 / range

// Distance to the light and its square.
float4 main(float3 position : TEXCOORD5) : COLOR0 {
    position *= depthScale.w;
    float distanceSquared = dot(position, position);
    return float4(sqrt(distanceSquared), distanceSquared, 1, 1);
}
