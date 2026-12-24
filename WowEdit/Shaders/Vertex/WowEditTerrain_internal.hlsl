#pragma blis name WowEditTerrain_internal
#pragma blis stage vertex

// The terrain's vertices, for the overlays' pixel shaders. Ours: 8.1's pixel shaders take what the client's own terrain
// vertex shader writes, but 3.3.5's does not write a position they could use.
//
// The position must be computed as Engine/Shaders/Vertex/Terrain.hlsl does, or the overlay flickers through the terrain.
#include "../Include/WowEditTerrain.hlsli"

float4x4 worldView : register(c0);  // CMapRenderChunk::SVertexShaderConstants, as Terrain
float4x4 projection : register(c4);
float3 vertexOrigin : register(c8); // what the vertices are relative to (ChunkVertexOrigin in WowEditTerrain.cpp)

VertexOutput main(float4 position : POSITION) {
    VertexOutput o;
    float4 viewPos = mul(float4(position.xyz, 1), worldView);
    o.position = mul(viewPos, projection);
    o.vpos = position.xyz + vertexOrigin;
    o.tcBlend = o.vpos.xy * CHUNKS_PER_YARD;
    return o;
}
