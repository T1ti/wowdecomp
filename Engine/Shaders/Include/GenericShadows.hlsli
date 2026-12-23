// Shadow of the M2, WMO and detail doodad pixel shaders (CShadowCache::SetShadowMapGenericGlobal).
//
// The including shader declares cutoffPlane, sunDir, and what PixelShadows.hlsli asks for, and defines
// SHADOW_TEXCOORDn, the interpolators after its texture coordinates.
// Per component on purpose: the original compiles that way, the terrain does not.
#define SHADOW_MAP_UV(position) float2((position).x * 0.5 + 0.5, (position).y * 0.5 + 0.5)
#include "PixelShadows.hlsli"

#if SHADOWS == 0
#define SHADOW_INPUTS
#elif SHADOWS == 1
#define SHADOW_INPUTS                        \
    float3 viewPos : SHADOW_TEXCOORD0;       \
    float3 viewNormal : SHADOW_TEXCOORD1;    \
    float3 shadowPos0 : SHADOW_TEXCOORD2;
#else
#define SHADOW_INPUTS                        \
    float3 viewPos : SHADOW_TEXCOORD0;       \
    float3 viewNormal : SHADOW_TEXCOORD1;    \
    float4 shadowPos0 : SHADOW_TEXCOORD2;    \
    float4 shadowPos1 : SHADOW_TEXCOORD3;    \
    float4 shadowPos2 : SHADOW_TEXCOORD4;
#endif

#if SHADOWS
// The first map: nine taps up close, five further than 10 yards.
float FirstShadowMap(float3 position, float distance, float baked) {
    float edge = EdgeFade(MapDistance(position.xy), 0.7);
#if SHADOWS == 1
    float shadow = baked;
    if (edge > 0.01) {
        if (distance > 10) {
            shadow = min(shadow, lerp(1, ShadowTaps5(shadowMap0, position.xy, position.z) * 0.2, edge));
        } else {
            shadow = min(shadow, lerp(1, ShadowTaps9(shadowMap0, position.xy, position.z) * (1.0 / 9.0), edge));
        }
    }
#elif SHADOWS == 2
    float shadow = 1;
    if (edge > 0.01) {
        if (distance > 10) {
            shadow = lerp(1, ShadowTaps5(shadowMap0, position.xy, position.z) * 0.2, edge);
        } else {
            shadow = lerp(1, ShadowTaps9(shadowMap0, position.xy, position.z) * (1.0 / 9.0), edge);
        }
    }
#else
    float shadow = 1;
    if (edge > 0) {
        if (distance > 10) {
            shadow = ShadowTaps5(shadowMap0, position.xy, position.z) * 0.2;
        } else {
            shadow = ShadowTaps5(shadowMap0, position.xy, position.z) * 0.2;
        }
    }
#endif
    return shadow;
}

float GenericShadow(float3 viewPos, float3 viewNormal, float4 shadowPos0, float4 shadowPos1, float4 shadowPos2, float baked) {
    float shadow = FirstShadowMap(shadowPos0.xyz, viewPos.z, baked);
    shadow = lerp(shadow, 1, saturate(dot(viewPos, cutoffPlane.xyz) + cutoffPlane.w));
#if SHADOWS > 1
    shadow = min(shadow, OuterShadowMaps(shadowPos0, shadowPos1, shadowPos2));
#endif
    // Surfaces edge on to the sun keep the baked shadow: the maps are too coarse there.
    float grazing = 1.2 - abs(dot(sunDir, viewNormal));
    grazing *= grazing;
#if SHADOWS > 1
    baked = 1;
#endif
    return lerp(shadow, baked, saturate(grazing * grazing));
}
#endif

// How much of the light a pixel keeps. baked is the shadow it has without shadow maps, 1 if none.
#if SHADOWS == 0
#define SHADOW_FACTOR(i, baked) ((baked) * 0.3 + 0.7)
#elif SHADOWS == 1
#define SHADOW_FACTOR(i, baked) \
    (GenericShadow(i.viewPos, i.viewNormal, float4(i.shadowPos0, 0), 0, 0, baked) * 0.3 + 0.7)
#else
#define SHADOW_FACTOR(i, baked) \
    (GenericShadow(i.viewPos, i.viewNormal, i.shadowPos0, i.shadowPos1, i.shadowPos2, baked) * 0.3 + 0.7)
#endif
