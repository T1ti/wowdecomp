// Point lights of CShaderEffect::SetLocalLighting. Everything is in view space.
float3 PointLights(float3 color, float3 position, float3 normal) {
#if LIGHTS
    float4 distanceSquared = 0;
    float4 nDotL = 0;

    for (int i = 0; i < LIGHTS; i++) {
        float3 toLight = lightPosition[i].xyz - position;
        nDotL[i] = dot(toLight, normal);
        distanceSquared[i] = dot(toLight, toLight);
    }

    float4 invDistance = rsqrt(distanceSquared);
    float4 attenuation = 1 / (distanceSquared * lightQuadraticAttenuation + distanceSquared * invDistance * lightLinearAttenuation + lightConstantAttenuation);
    float4 intensity = max(nDotL * invDistance, 0) * attenuation;

    for (int j = 0; j < LIGHTS; j++) {
        color += lightColor[j].rgb * intensity[j];
    }
#endif
    return color;
}
