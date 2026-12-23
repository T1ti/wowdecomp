// psLiquidProcWater and psLiquidProcWater_Editor: the editor's world has y up (Z_UP 0), like the cube maps.

#include "TexCoordPairs.hlsli"

// Liquid::PSConstants
float4 fogColor : register(c4);
float3 cameraPos : register(c5);

// PSProcWaterConstants (LiquidMaterials.cpp)
float3 sunDir : register(c6);         // toward the sun
float3 sunAmbient : register(c7);     // unused
float3 sunDiffuse : register(c8);     // unused
float4 sunSpecular : register(c9);    // w is the exponent
float4 params0 : register(c10);       // Liquid::SetProcWaterParams
float4 params1 : register(c11);
#define DETAIL_DISTANCE params0.x     // 1 / distance
#define REFRACTION_INDEX params0.y
#define REFLECTION_BIAS params0.z
#define REFLECTION_SCALE params0.w
#define ALPHA_SCALE params1.x
#define SPECULAR_BIAS params1.y
#define SPECULAR_SCALE params1.z

samplerCUBE refractionMap : register(s0);
samplerCUBE reflectionMap : register(s1);
sampler2D colorMap : register(s2);
sampler2D glossMap : register(s3);
// Two normal maps in each, in xy and wz: [0] in the distance, [1] nearby. An array, because the client's samplerMask
// has s4 and not s5: blis sets one bit per sampler variable.
sampler2D normalMap[2] : register(s4);

struct Input {
    float4 farNormalCoords : TEXCOORD0;  // pairs (TexCoordPairs.hlsli)
    float4 nearNormalCoords : TEXCOORD1;
    float4 colorGlossCoords : TEXCOORD2;
    float3 worldPos : TEXCOORD3;
    float3 tangent : TEXCOORD4;
    float3 binormal : TEXCOORD5;
    float3 normal : TEXCOORD6;
    float fog : FOG;
};

#if Z_UP
#define GROUND xy
#define CUBE_COORD(v) (v).xzy
#else
#define GROUND xz
#define CUBE_COORD(v) (v)
#endif

float3 UnpackNormal(float2 packed) {
    float2 xy = packed * 2 - 1;
    return float3(xy, sqrt(1 - dot(xy, xy)));
}

// The sum of the two normal maps in one texture, each with its own coordinate.
float3 SampleNormals(sampler2D normals, float4 coords) {
    float3 first = UnpackNormal(tex2D(normals, FirstTexCoord(coords)).xy);
    float3 second = UnpackNormal(tex2D(normals, SecondTexCoord(coords)).wz);
    return normalize(first + second);
}

float4 main(Input i) : COLOR0 {
    float3 view = i.worldPos - cameraPos;
    float distance = length(view.GROUND);
    view /= distance;

    float3 farNormal = SampleNormals(normalMap[0], i.farNormalCoords);
    float3 nearNormal = SampleNormals(normalMap[1], i.nearNormalCoords);
    float3 normal = lerp(nearNormal, farNormal, saturate(distance * DETAIL_DISTANCE + 0.5));
    normal = mul(float3x3(i.tangent, i.binormal, i.normal), normal);

    float fresnel = 1 - saturate(dot(-view, normal));
    fresnel *= fresnel;

    // The water's color over what is refracted, then the reflection, then the sun.
    float4 texel = tex2D(colorMap, FirstTexCoord(i.colorGlossCoords));
    float3 color = texel.rgb;
    color += texCUBE(refractionMap, refract(CUBE_COORD(view), CUBE_COORD(normal), REFRACTION_INDEX)).rgb;

    float3 reflection = texCUBE(reflectionMap, reflect(CUBE_COORD(view), CUBE_COORD(normal))).rgb;
    color = lerp(color, reflection, REFLECTION_SCALE * fresnel + REFLECTION_BIAS);

    float3 halfVector = normalize(view + sunDir);
    float3 specular = pow(saturate(dot(halfVector, normal)), sunSpecular.w) * sunSpecular.rgb;
    float gloss = tex2D(glossMap, SecondTexCoord(i.colorGlossCoords)).a * 4;
    color += specular * gloss * (SPECULAR_SCALE * fresnel + SPECULAR_BIAS);

    return float4(lerp(fogColor.rgb, color, i.fog), ALPHA_SCALE * fresnel + texel.a);
}
