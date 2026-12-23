// psLiquidProcWater and psLiquidProcWater_Editor: the editor's world has y up (Z_UP 0), like the cube maps.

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
// Two normal maps in one, in xy and wz: [0] in the distance, [1] nearby. An array, because the client's samplerMask
// has s4 and not s5: blis sets one bit per sampler variable.
sampler2D normalMap[2] : register(s4);

struct Input {
    float3 tangent : TEXCOORD4;
    float3 binormal : TEXCOORD5;
    float3 normal : TEXCOORD6;
    float4 texCoord01 : TEXCOORD0;
    float4 texCoord23 : TEXCOORD1;
    float4 texCoord45 : TEXCOORD2;
    float3 worldPos : TEXCOORD3;
    float fog : FOG;
};

float3 UnpackNormal(float2 packed) {
    float3 normal;
    normal.xy = packed * 2 - 1;
    normal.z = sqrt(1 - dot(normal.xy, normal.xy));
    return normal;
}

#if Z_UP
#define GROUND xy
#define CUBE_COORD(v) (v).xzy
#else
#define GROUND xz
#define CUBE_COORD(v) (v)
#endif

float4 main(Input i) : COLOR0 {
    float3 farNormal = normalize(UnpackNormal(tex2D(normalMap[0], i.texCoord01.xy).xy) + UnpackNormal(tex2D(normalMap[0], i.texCoord01.wz).wz));
    float3 nearNormal = normalize(UnpackNormal(tex2D(normalMap[1], i.texCoord23.xy).xy) + UnpackNormal(tex2D(normalMap[1], i.texCoord23.wz).wz));

    float3 view = i.worldPos - cameraPos;
    float distance = length(view.GROUND);
    float3 normal = lerp(nearNormal, farNormal, saturate(distance * DETAIL_DISTANCE + 0.5));
    normal = mul(float3x3(i.tangent, i.binormal, i.normal), normal);
    view /= distance;

    float3 halfVector = normalize(view + sunDir);
    float3 specular = pow(saturate(dot(halfVector, normal)), sunSpecular.w) * sunSpecular.rgb;

    float fresnel = 1 - saturate(dot(-view, normal));
    fresnel *= fresnel;

    float4 texel = tex2D(colorMap, i.texCoord45.xy);

    float4 result;
    result.a = ALPHA_SCALE * fresnel + texel.a;

    float3 refraction = texCUBE(refractionMap, refract(CUBE_COORD(view), CUBE_COORD(normal), REFRACTION_INDEX)).rgb;
    float3 color = texel.rgb + refraction;
    float3 reflection = texCUBE(reflectionMap, reflect(CUBE_COORD(view), CUBE_COORD(normal))).rgb;
    color = lerp(color, reflection, REFLECTION_SCALE * fresnel + REFLECTION_BIAS);
    color += specular * tex2D(glossMap, i.texCoord45.wz).a * 4 * (SPECULAR_SCALE * fresnel + SPECULAR_BIAS);
    result.rgb = lerp(fogColor.rgb, color, i.fog);
    return result;
}
