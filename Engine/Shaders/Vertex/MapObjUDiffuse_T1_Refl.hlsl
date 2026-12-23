#pragma blis name MapObjUDiffuse_T1_Refl
#pragma blis stage vertex

#define TEXTURES 2
#include "../Include/MapObjVS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
    o.color = MapObjUColor(view, v.color0);
    o.texCoord0 = v.texCoord0;
    o.texCoord1 = TexCoordRefl(view);
    return o;
}
