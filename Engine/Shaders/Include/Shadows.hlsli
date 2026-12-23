// What the vertex and the pixel shaders of everything that receives shadows agree on.

// Values of the SHADOWS permutation (CShadowCache::GetShadowValue; the names are inferred). The vertex shaders stop at
// SHADOWS_ALL_MAPS: the last one only joins the maps in another way.
#define SHADOWS_OFF 0
#define SHADOWS_ONE_MAP 1           // the map around the player, over the shadow that is baked in
#define SHADOWS_ALL_MAPS 2          // that one and three wider ones
#define SHADOWS_ALL_MAPS_NO_FADE 3  // the same, the first one ending abruptly

// Where a point is in the shadow maps: from -1 to 1 over a map in x and y, the depth in z. The four positions take three
// interpolators: the last map's is in the w components.
struct ShadowPositions {
#if SHADOWS == SHADOWS_ONE_MAP
    float3 map0;
#else
    float4 map0;
    float4 map1;
    float4 map2;
#endif
};

// Interpolators of the models, map objects and detail doodads. The terrain only has the positions.
struct ShadowCoords {
    float3 viewPos;
    float3 viewNormal;
    ShadowPositions positions;
};

// They follow the texture coordinates, of which the including shader has TEXTURES.
#if TEXTURES == 2
#define SHADOW_COORDS TEXCOORD2
#else
#define SHADOW_COORDS TEXCOORD1
#endif

// How much of the light is left: a full shadow (0) takes 30% of it.
float ShadowedLight(float shadow) {
    return shadow * 0.3 + 0.7;
}
