#pragma blis name Diffuse_T1_Env
#pragma blis stage vertex

#define TEXTURES 2
#include "../Include/Model2VS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
    o.color = LitColor(view, matDiffuse);
    o.texCoord0 = TexCoordT1(v);
    o.texCoord1 = TexCoordEnv(view);
    return o;
}
