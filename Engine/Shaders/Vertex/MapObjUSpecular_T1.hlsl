#pragma blis name MapObjUSpecular_T1
#pragma blis stage vertex

#define TEXTURES 1
#define COLORS 2
#include "../Include/MapObjVS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
    o.color = MapObjUColor(view, v.color0);
    o.color1 = SunSpecular(view);
    o.texCoord0 = v.texCoord0;
    return o;
}
