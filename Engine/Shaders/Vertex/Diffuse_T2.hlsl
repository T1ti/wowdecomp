#pragma blis name Diffuse_T2
#pragma blis stage vertex

#define TEXTURES 1
#include "../Include/Model2VS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
    o.color = LitColor(view, matDiffuse);
    o.texCoord0 = TexCoordT2(v);
    return o;
}
