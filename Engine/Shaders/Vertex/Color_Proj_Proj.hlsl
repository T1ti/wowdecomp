#pragma blis name Color_Proj_Proj
#pragma blis stage vertex

#define TEXTURES 2
#include "../Include/Model2VS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    view.normal = float3(0, 0, 1); // these vertices have none
    VertexOutput o = BeginOutput(view);
#if LIGHTING
    o.color = 1;
#else
    o.color = v.color;
#endif
    o.texCoord0 = TexCoordProj(view, texMatrix0);
    o.texCoord1 = TexCoordProj(view, texMatrix1);
    return o;
}
