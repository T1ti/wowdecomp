#pragma blis name MapObjUDiffuse_Comp
#pragma blis stage vertex

#define TEXTURES 2
#define COLORS 2
#include "../Include/MapObjVS.hlsli"

VertexOutput main(VertexInput v) {
    ViewVertex view = TransformVertex(v);
    VertexOutput o = BeginOutput(view);
    o.color = MapObjUColor(view, v.color0);
    o.color1 = v.color1; // blends the two textures
    o.texCoord0 = v.texCoord0;
    o.texCoord1 = v.texCoord1;
    return o;
}
