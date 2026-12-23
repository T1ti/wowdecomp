// Shadow map positions, written by every vertex shader that receives shadows and read back by PixelShadows.hlsli.
// The including shader declares shadowMatrix[4] (its register differs) and the outputs shadowPos0 to shadowPos2.
float3 ShadowPosition(float4 position, int band) {
    return float3(dot(position, shadowMatrix[band][0]), dot(position, shadowMatrix[band][1]), dot(position, shadowMatrix[band][2]));
}

// Four positions in three interpolators: the last band's x, y and depth ride in the w components.
#define WRITE_SHADOW_POSITIONS(o, position)                \
    o.viewPos = position.xyz;                              \
    o.shadowPos0.xyz = ShadowPosition(position, 0);        \
    o.shadowPos1.xyz = ShadowPosition(position, 1);        \
    o.shadowPos2.xyz = ShadowPosition(position, 2);        \
    float3 shadowPos3 = ShadowPosition(position, 3);       \
    o.shadowPos0.w = shadowPos3.x;                         \
    o.shadowPos1.w = shadowPos3.y;                         \
    o.shadowPos2.w = shadowPos3.z;
