#pragma blis name Diffuse_Env
#pragma blis stage vertex

#define TEXTURES 1
#include "../Include/Model2VS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
    o.color = LitColor(view, matDiffuse);
    o.texCoord0 = TexCoordEnv(view);
    return o;
}
