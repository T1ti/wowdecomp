// Helpers shared by the vertex shaders.

// Fog factor for a view space depth: 1 is no fog. params is scale, bias, density.
float ComputeFog(float depth, float4 params) {
    return min(pow(max(depth * params.x + params.y, 0), params.z), 1);
}

float4 TexCoord(float2 uv) {
    return float4(uv, 0, 1);
}

// Point light of the terrain, liquid and detail doodad shaders, which take three at once (SPointLight, VSLight).
struct PointLight {
    float3 position;
    float3 color;
    float3 attenuation; // constant, linear, quadratic
};

// Added light of one of them. lightPos is the light's position in view space.
float3 ComputePointLight(PointLight light, float3 lightPos, float3 position, float3 normal) {
    float3 toLight = lightPos - position;
    float distance = length(toLight);
    toLight = normalize(toLight);
    return saturate(dot(toLight, normal)) * light.color / (light.attenuation.x + light.attenuation.y * distance + distance * distance * light.attenuation.z);
}
