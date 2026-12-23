#pragma blis name CDiffuse_T1
#pragma blis stage vertex

#define TEXTURES 1
#include "../Include/Model2VS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
#if LIGHTING
    o.color = LitColor(view, v.color);
#else
    o.color = v.color;
#endif
    o.texCoord0 = TexCoordT1(v);
    return o;
}
