#pragma blis name Diffuse_Env_T2
#pragma blis stage vertex

#define TEXTURES 2
#include "../Include/Model2VS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
    o.color = LitColor(view, matDiffuse);
    o.texCoord0 = TexCoordEnv(view);
    // The client's shader takes the first coordinate set, against its name.
    o.texCoord1 = TexCoordT1(v);
    return o;
}
