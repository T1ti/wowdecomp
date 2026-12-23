#pragma blis name UI
#pragma blis stage vertex

// The interface, the font and the loading screen. The second permutation is for the stereo devices
// (CGxDevice::StereoEnabled); name inferred.
#pragma blis permute STEREO 0 1

float4x4 viewProj : register(c0);

struct VertexData {
    float4 position : POSITION;
    float4 color : COLOR0;
    float2 texCoord : TEXCOORD0;
};

VertexData main(float4 position : POSITION, float4 color : COLOR0, float2 texCoord : TEXCOORD0) {
    VertexData o;

    o.position = mul(viewProj, position);
#if STEREO
    // Undone by the perspective divide, so only w changes: it sets the depth the image is seen at.
    o.position.xy *= o.position.w;
#endif
    o.color = color;
    o.texCoord = texCoord;

    return o;
}
