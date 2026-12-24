// What the terrain overlays share. They draw the terrain's chunks again, over the terrain: Vertex/WowEditTerrain_internal.hlsl
// with one of the pixel shaders.
//
// The names of the interpolators and constants are 8.1's, from the Metal builds of the same shaders, which keep them; 8.1
// has its constants in cb11, one float4 per register in the same order as here. The functions' names are ours.

struct VertexOutput {
    float4 position : POSITION;
    float3 vpos : TEXCOORD0;    // world position (8.1: view space, brought back by viewInv)
    float2 tcBlend : TEXCOORD1; // world xy in chunks; the terrain's blend (alpha map) coordinates in 8.1, TEXCOORD4
};

struct PixelInput {
    float3 vpos : TEXCOORD0;
    float2 tcBlend : TEXCOORD1;
};

// The last digits are 8.1's: these are not the floats nearest to 0.24, 0.03 and 0.001875.
static const float CELLS_PER_YARD = 0.24000001;     // 8 cells to a chunk of 33.33 yards
static const float HOLES_PER_YARD = 0.120000005;    // 4 to a chunk
static const float CHUNKS_PER_YARD = 0.030000001;
static const float TILES_PER_YARD = 0.0018750001;   // 16 chunks to a map tile

// World xy. Only the first two rows of the inverse view are needed.
float2 WorldPosition(float4 viewInv[4], float3 vpos) {
    return float2(dot(viewInv[0], float4(vpos, 1)), dot(viewInv[1], float4(vpos, 1)));
}
