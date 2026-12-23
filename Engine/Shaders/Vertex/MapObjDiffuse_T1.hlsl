#pragma blis name MapObjDiffuse_T1
#pragma blis stage vertex

#define TEXTURES 1
#include "../Include/MapObjVS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
    o.color = MapObjColor(view, v.color0);
    o.texCoord0 = v.texCoord0;
    return o;
}
