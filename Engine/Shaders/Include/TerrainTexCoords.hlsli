// The texture coordinates the terrain's vertex shader hands to the pixel shaders: of the first layer, of the NUM_LAYERS - 1
// others, and of the alpha map. The shadow maps need the interpolators, so with them all but the first go in pairs.
#include "TerrainFirstLayer.hlsli"
#include "TexCoordPairs.hlsli"

struct TerrainTexCoords {
    FirstLayerCoord firstLayer : TEXCOORD0;
#if SHADOWS
    float4 pairs[(NUM_LAYERS + 1) / 2] : TEXCOORD1;
#else
    float2 others[NUM_LAYERS] : TEXCOORD1;
#endif
};

// index is 1 to NUM_LAYERS, which is the alpha map.
float2 GetTexCoord(TerrainTexCoords texCoords, int index) {
#if SHADOWS
    float4 pair = texCoords.pairs[(index - 1) / 2];
    return index % 2 ? FirstTexCoord(pair) : SecondTexCoord(pair);
#else
    return texCoords.others[index - 1];
#endif
}

// texCoords has one for every index; the first one's is left to the caller.
TerrainTexCoords SetTexCoords(float2 texCoords[5]) {
    TerrainTexCoords result = (TerrainTexCoords)0;
#if SHADOWS
    [unroll] for (int i = 0; i < (NUM_LAYERS + 1) / 2; i++) {
        result.pairs[i] = PackTexCoords(texCoords[2 * i + 1], 2 * i + 2 <= NUM_LAYERS ? texCoords[2 * i + 2] : 0);
    }
#else
    [unroll] for (int i = 0; i < NUM_LAYERS; i++) {
        result.others[i] = texCoords[i + 1];
    }
#endif
    return result;
}
