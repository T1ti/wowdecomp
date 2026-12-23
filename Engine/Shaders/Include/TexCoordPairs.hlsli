// Two texture coordinates in one interpolator, the second one swapped (a .wz swizzle).
float4 PackTexCoords(float2 first, float2 second) {
    return float4(first, second.yx);
}

float2 FirstTexCoord(float4 pair) {
    return pair.xy;
}

float2 SecondTexCoord(float4 pair) {
    return pair.wz;
}
