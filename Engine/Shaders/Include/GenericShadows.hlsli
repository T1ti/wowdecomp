// Shadow of the models, map objects and detail doodads (CShadowCache::SetShadowMapGenericGlobal).
//
// The including shader declares cutoffPlane and sunDir, and what ShadowsPS.hlsli asks for.
#include "ShadowsPS.hlsli"

#if SHADOWS
// The first map: nine taps up close, five further than 10 yards.
float FirstShadowMap(float3 position, float distance) {
    float edge = EdgeFade(position.xy, FIRST_MAP_FADE_START);
    float shadow = 1;
#if SHADOWS == SHADOWS_ALL_MAPS_NO_FADE
    if (edge > 0) {
        shadow = ShadowTaps5(shadowMap0, position);
    }
#else
    if (edge > 0.01) {
        if (distance > 10) {
            shadow = ShadowTaps5(shadowMap0, position);
        } else {
            shadow = ShadowTaps9(shadowMap0, position);
        }
        shadow = lerp(1, shadow, edge);
    }
#endif
    return shadow;
}

// baked is the shadow the pixel has without shadow maps, 1 if none.
float GenericShadow(ShadowCoords coords, float baked) {
    float shadow = FirstShadowMap(coords.positions.map0.xyz, coords.viewPos.z);
#if SHADOWS == SHADOWS_ONE_MAP
    shadow = min(shadow, baked);
#else
    baked = 1; // the wider maps have it
#endif
    shadow = lerp(shadow, 1, saturate(dot(float4(coords.viewPos, 1), cutoffPlane)));
#if SHADOWS != SHADOWS_ONE_MAP
    shadow = min(shadow, OuterShadowMaps(coords.positions));
#endif

    // Surfaces edge on to the sun keep the baked shadow: the maps are too coarse there.
    float grazing = 1.2 - abs(dot(sunDir, coords.viewNormal));
    return lerp(shadow, baked, saturate(pow(grazing, 4)));
}
#endif
