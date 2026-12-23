#pragma blis name Diffuse_Proj_Proj
#pragma blis stage vertex

#define TEXTURES 2
#include "../Include/Model2VS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
    o.color = LitColor(view, matDiffuse);
    o.texCoord0 = TexCoordProj(view, texMatrix0);
    o.texCoord1 = TexCoordProj(view, texMatrix1);
    return o;
}
