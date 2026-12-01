#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/Types.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/Types.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C44Matrix.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

// Debug feature: late drawing of the world debug overlays.
// The 3.3.5 release client draws the portal planes (CMapObj::RenderPortals, per WMO group) and the collision query
// facets (CWorldScene::RenderCollisionDebug, end of CWorldScene::Render) in the middle of the frame without writing
// depth, so the WMO groups, M2 models, liquids and particles drawn afterwards paint over them. With debug features
// both are held back and drawn by WorldDebugRenderLate at the end of CGWorldFrame::OnWorldRender, next to the
// collision info display. The release build keeps the original draw points.

struct DeferredPortalDraw {
    CMapObj* m_mapObj;
    CMapObjGroup* m_group;
    C44Matrix m_world;
};

static TSGrowableArray<DeferredPortalDraw> s_deferredPortals;
static TSGrowableArray<uint16_t> s_queryDrawIndices;

// Query facet colors set by CMapChunk / CMapObjGroup query code (Enable_CollisionDebug): tested faces red, hit faces
// green. Hit faces draw last and opaque so overlapping tested faces cannot tint them.
static const uint32_t s_queryHitColor = 0x00FF00;
static const uint32_t s_colorMask = 0x00FFFFFF;

// Debug feature: the WMO BSP display (showMapObjBSP).
// 0.5.3 and 0.9.1 reference: CMapObj::RenderGroupBsp (0.9.1 0x00292028, MapObjRender.cpp), which CMapObj::PrepareUpdate
// picks for every group while Enable_MapObjBSP is set (see there). For the first frustum only (index 0), it draws the
// group's faces by their SMOPoly flags in three passes, lit, in the material color:
//   - render faces that are not detail faces, opaque green (0xFF00FF00);
//   - detail faces, opaque blue (0xFF807FFF);
//   - collision faces, alpha blended red at 50% (0x80FF0000) over the first two.
// 3.3.5 split it into one renderer per face kind (RenderGroupRenderFaces, RenderGroupDetailFaces,
// RenderGroupCollisionFaces, ...: same colors, chosen by CMapObj::s_renderMode, which nothing in the release build
// sets). This follows them for the 3.3.5 group layout, whose faces are indexed (three m_indices per SMOPoly) where
// 0.9.1 had three vertices of its own per face.
static const uint32_t BSP_INDEX_BATCH = 3000; // indices per draw, as the 3.3.5 face renderers (FACE_DEBUG_INDEX_BATCH)
static const uint32_t BSP_RENDER_COLOR = 0xFF00FF00;
static const uint32_t BSP_DETAIL_COLOR = 0xFF807FFF;
static const uint32_t BSP_COLLISION_COLOR = 0x80FF0000;
// Port: depth bias of the detail and collision passes (GxRs_PolygonOffset units, see GxuDebugDrawShapes.cpp). Detail
// faces often lie on render faces (decals, trims) and collision faces on both, or on faces of another group, which
// z-fight at equal depths; each later pass is drawn slightly nearer so that it wins.
static const float BSP_DETAIL_DEPTH_BIAS = 1.0f / 65536.0f;
static const float BSP_COLLISION_DEPTH_BIAS = 2.0f / 65536.0f;

static void DrawBspBatch(CGxBuf* indexBuf, uint32_t count, uint32_t vertexCount) {
    GxBufUnlock(indexBuf, 0);

    if (!count) {
        return;
    }

    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = count;
    batch.m_minIndex = 0;
    batch.m_maxIndex = static_cast<uint16_t>(vertexCount - 1);
    g_theGxDevicePtr->Draw(&batch, 1);
}

// Draws the faces whose flags include one of require and none of exclude, with the group's vertices bound.
static void DrawBspFaces(CMapObjGroup* group, uint8_t require, uint8_t exclude) {
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), BSP_INDEX_BATCH);
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    uint32_t count = 0;
    const SMOPoly* poly = group->polyList;

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->polyListSize); i++, poly++) {
        if (!(poly->flags & require) || (poly->flags & exclude)) {
            continue;
        }

        indices[count] = group->indices[i * 3];
        indices[count + 1] = group->indices[i * 3 + 1];
        indices[count + 2] = group->indices[i * 3 + 2];
        count += 3;

        if (count == BSP_INDEX_BATCH) {
            DrawBspBatch(indexBuf, count, group->vertexListCount);
            indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), BSP_INDEX_BATCH);
            indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
            count = 0;
        }
    }

    DrawBspBatch(indexBuf, count, group->vertexListCount);
}

void CMapObj::RenderGroupBsp(CMapObjGroup* group, uint32_t index) {
    if (index || !group->vertexListCount || !group->polyList || !group->indices) {
        return;
    }

    // Port: the group counts as drawn, as in the normal renderers (ExteriorRender, InteriorRender), so that
    // CMapObj::PrepareUpdate does not free its vertex and index buffers after 5 seconds.
    group->timer = 0.0f;

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Fog, 0);
    CMapObj::SetRenderModeLight();
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, static_cast<void*>(nullptr));

    // The group's positions and normals, once for the three passes (as RenderGroupCollisionFaces streams them).
    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPN), group->vertexListCount);
    CGxVertexPN* vertices = reinterpret_cast<CGxVertexPN*>(g_theGxDevicePtr->BufLock(vertexBuf));

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->vertexListCount); i++) {
        vertices[i].p = group->vertexList[i];
        vertices[i].n = group->normalList[i];
    }

    GxBufUnlock(vertexBuf, 0);
    GxPrimVertexPtr(vertexBuf, GxVBF_PN);

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(BSP_RENDER_COLOR));
    DrawBspFaces(group, SMOPoly::F_RENDER, SMOPoly::F_DETAIL);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(BSP_DETAIL_COLOR));
    g_theGxDevicePtr->RsSet(GxRs_PolygonOffset, BSP_DETAIL_DEPTH_BIAS);
    DrawBspFaces(group, SMOPoly::F_DETAIL, 0);

    // The translucent collision faces lie over the others: no depth write, so they do not hide one another.
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    g_theGxDevicePtr->RsSet(GxRs_PolygonOffset, BSP_COLLISION_DEPTH_BIAS);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(BSP_COLLISION_COLOR));
    DrawBspFaces(group, SMOPoly::F_COLLISION, 0);

    g_theGxDevicePtr->RsPop();
}

// Debug feature: the 4.1 face mode NO_CAM_COLLIDE_FACES (showMapObjBSP nocamcollide).
// TOOL: 4.1 0x00CD0030 CMapObj::RenderGroupNoCamCollide(const CMapObjGroup*), chosen by CMapObj::RenderGroupDebug for
// its render mode 5. The 3.3.5 face renderers' shape (RenderGroupCollisionFaces): the group's positions and normals,
// lit in the material color, opaque yellow (0xFFFFFF00), and the faces flagged SMOPoly::F_NOCAMCOLLIDE, the ones the
// camera passes through. Drawn as an overlay over the normal rendering here (see RenderGroupFaceOverlay).
static const uint32_t NO_CAM_COLLIDE_COLOR = 0xFFFFFF00;

void CMapObj::RenderGroupNoCamCollide(CMapObjGroup* group, uint32_t index) {
    if (index || !group->vertexListCount || !group->polyList || !group->indices) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(NO_CAM_COLLIDE_COLOR));
    GxRsSet(GxRs_Fog, 0);
    CMapObj::SetRenderModeLight();
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, static_cast<void*>(nullptr));

    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPN), group->vertexListCount);
    CGxVertexPN* vertices = reinterpret_cast<CGxVertexPN*>(g_theGxDevicePtr->BufLock(vertexBuf));

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->vertexListCount); i++) {
        vertices[i].p = group->vertexList[i];
        vertices[i].n = group->normalList[i];
    }

    GxBufUnlock(vertexBuf, 0);
    GxPrimVertexPtr(vertexBuf, GxVBF_PN);
    DrawBspFaces(group, SMOPoly::F_NOCAMCOLLIDE, 0);

    g_theGxDevicePtr->RsPop();
}

// Debug feature: the 4.1 render mode TEXTURE (showMapObjBSP texture).
// TOOL: 4.1 0x00CCA180 CMapObj::RenderGroupTexture(const CMapObjGroup*), chosen by CMapObj::RenderGroupDebug for its
// render mode 6. Every batch of the group with its material's diffuse texture alone: unlit, no vertex colors, no
// lightmap, the positions and texture coordinates streamed (GxPrimVertexPtr), the strip indices when the map uses them,
// the material's clamp flags for the wrap. 4.1 sets its texture-only shader pair (DefaultShaders 13); here the
// fixed-function texture stage, the diffuse white with lighting off. It replaces the group renderer, as in 4.1, and
// draws for the first frustum only (index 0), without the batch culling of the normal renderers.
void CMapObj::RenderGroupTexture(CMapObjGroup* group, uint32_t index) {
    if (index || !group->vertexListCount || !group->textureVertexList) {
        return;
    }

    // Port: the group counts as drawn (see RenderGroupBsp).
    group->timer = 0.0f;

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    g_theGxDevicePtr->RsSet(GxRs_ColorOp0, GxTexOp_Mod);
    g_theGxDevicePtr->RsSet(GxRs_AlphaOp0, GxTexOp_Mod);
    GxPrimVertexPtr(group->vertexListCount, group->vertexList, sizeof(C3Vector), nullptr, 0, nullptr, 0, group->textureVertexList, sizeof(C2Vector), nullptr, 0);

    if (group->stripIndices && CMap::s_enableTriangleStrips) {
        GxPrimIndexPtr(group->stripIndexCount, group->stripIndices);
    } else {
        GxPrimIndexPtr(group->indicesCount, group->indices);
    }

    const SMOBatch* batch = group->batchList;

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->batchListCount); i++, batch++) {
        SMOMaterial& material = this->materialList[batch->texture];
        CGxTex* gxTex = TextureGetGxTex(material.Textures()[SMOMaterial::MAPID_DIFFUSE], 1, nullptr);
        GxTexSetWrap(gxTex, static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_S) == 0), static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_T) == 0));
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        CGxBatch draw;
        draw.m_primType = GxPrim_Triangles;
        draw.m_start = batch->indexStart;
        draw.m_count = batch->count;
        draw.m_minIndex = batch->vertexStart;
        draw.m_maxIndex = batch->vertexEnd;
        g_theGxDevicePtr->Draw(&draw, 1);
    }

    g_theGxDevicePtr->RsPop();
}

// Debug feature: the showMapObjBSP face modes, as an overlay.
// The 3.3.5 face renderers (RenderGroupCollisionFaces, RenderGroupDetailFaces, RenderGroupRenderFaces,
// RenderGroupTransFaces, RenderGroupCollidable; CMapObj::s_renderMode, never set in the release build) draw only the
// faces they select, in place of the group. Port: the group is drawn by its normal renderer first (as the default
// branch of CMapObj::PrepareUpdate chooses it), then the selected faces over it, slightly nearer so that they do not
// z-fight with the textured faces they cover (the face renderers go through the fixed-function pipeline, the normal
// ones through the WMO shaders, so the depths differ in the last bits).
static const float FACE_OVERLAY_DEPTH_BIAS = 2.0f / 65536.0f;

void (CMapObj::*CMapObj::s_debugFaceRenderer)(CMapObjGroup* group, uint32_t index);

void CMapObj::RenderGroupFaceOverlayExterior(CMapObjGroup* group, uint32_t index) {
    this->RenderGroupFaceOverlay(group, index, &CMapObj::ExteriorRender);
}

void CMapObj::RenderGroupFaceOverlayInterior(CMapObjGroup* group, uint32_t index) {
    void (CMapObj::*normalRender)(CMapObjGroup*, uint32_t) = &CMapObj::InteriorRender;

    if (!(CWorld::enables & Enables::Enable_MapObjTex)) {
        normalRender = &CMapObj::RenderGroupLightmapTex;
    } else if (!(CWorld::enables & Enables::Enable_MapObjLight)) {
        normalRender = &CMapObj::RenderGroupColorTex;
    }

    this->RenderGroupFaceOverlay(group, index, normalRender);
}

void CMapObj::RenderGroupFaceOverlay(CMapObjGroup* group, uint32_t index, void (CMapObj::*normalRender)(CMapObjGroup*, uint32_t)) {
    (this->*normalRender)(group, index);

    if (!CMapObj::s_debugFaceRenderer) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->RsSet(GxRs_PolygonOffset, FACE_OVERLAY_DEPTH_BIAS);
    (this->*CMapObj::s_debugFaceRenderer)(group, index);
    g_theGxDevicePtr->RsPop();
}

// Records one WMO group's portal planes with the world transform RenderGroup set for it.
void CMapObj::DebugDeferPortals(CMapObjGroup* group) {
    const CGxMatrixStack& world = g_theGxDevicePtr->m_xforms[GxXform_World];
    DeferredPortalDraw* draw = s_deferredPortals.New();
    draw->m_mapObj = this;
    draw->m_group = group;
    draw->m_world = world.m_mtx[world.m_level];
}

static void RenderDeferredPortals() {
    for (uint32_t i = 0; i < s_deferredPortals.m_count; i++) {
        DeferredPortalDraw& draw = s_deferredPortals.m_data[i];
        g_theGxDevicePtr->XformPushAndSet(GxXform_World, draw.m_world);
        draw.m_mapObj->RenderPortals(draw.m_group);
        GxXformPop(GxXform_World);
    }

    s_deferredPortals.SetCount(0);
}

static void RenderQueryFacets() {
    uint32_t vertexCount = CMap::debugVertexArray.m_count;
    uint32_t indexCount = CMap::debugIndexArray.m_count;

    if (!vertexCount) {
        return;
    }

    // CMap::TestQueryAdd writes three vertices and three indices per facet, so facet i owns vertices 3i..3i+2.
    // Reorder the index list so tested faces draw first and hit faces last, and make hit faces opaque.
    s_queryDrawIndices.SetCount(0);

    for (uint32_t pass = 0; pass < 2; pass++) {
        for (uint32_t i = 0; i + 2 < indexCount; i += 3) {
            CGxVertexPC& first = CMap::debugVertexArray.m_data[CMap::debugIndexArray.m_data[i]];
            bool hit = (*reinterpret_cast<uint32_t*>(&first.c) & s_colorMask) == s_queryHitColor;

            if (hit != (pass == 1)) {
                continue;
            }

            for (uint32_t j = 0; j < 3; j++) {
                uint16_t index = CMap::debugIndexArray.m_data[i + j];

                if (hit) {
                    *reinterpret_cast<uint32_t*>(&CMap::debugVertexArray.m_data[index].c) |= 0xFF000000;
                }

                *s_queryDrawIndices.New() = index;
            }
        }
    }

    for (uint32_t i = 0; i < s_queryDrawIndices.m_count; i++) {
        CMap::debugIndexArray.m_data[i] = s_queryDrawIndices.m_data[i];
    }

    CWorldScene::RenderCollisionDebug();
    CMap::debugVertexArray.SetCount(0);
    CMap::debugIndexArray.m_count = 0;
}

void WorldDebugRenderLate() {
    RenderDeferredPortals();

    if (CWorld::enables & Enables::Enable_CollisionDebug) {
        RenderQueryFacets();
    }
}

#endif
