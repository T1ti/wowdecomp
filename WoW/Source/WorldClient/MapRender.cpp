#include "FVBBList.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxPool.h"
#include <cfloat>
#include "CWorldSceneRender.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/World.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/GxuScene.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/UIUtil/Cursor.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/ShadowQuery.h"
#include "WoW/Source/WorldClient/SortTable.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Common/MapDefs.h"
#include "Engine/Source/Tempest/Color.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#ifdef WOWDECOMP_TOOL_FEATURES
#include "Engine/Source/Gxu/Gxu.h"
#endif

// VERIFY: 894a0529 manual
// OFFSET: 0x007D5150
void CMap::BuildLowDetailGridVertices(CMapAreaLow* area, CGxBuf* buf) {
    CGxVertexPC* vertex = reinterpret_cast<CGxVertexPC*>(g_theGxDevicePtr->BufLock(buf));
    uint32_t index = 0;
    float x = area->topLeft.x;

    for (int32_t row = 0; row < LOW_DETAIL_OUTER_VERTICES_PER_AXIS; row++) {
        float y = area->topLeft.y;

        for (int32_t col = 0; col < LOW_DETAIL_OUTER_VERTICES_PER_AXIS; col++) {
            vertex->p.x = x;
            vertex->p.y = y;
            vertex->p.z = area->heights[index++];
            vertex->c = CImVector(COLOR_WHITE_BGRA);
            vertex++;
            y -= 33.333332f;
        }

        x -= 33.333332f;
    }

    x = area->topLeft.x - 16.666666f;

    for (int32_t row = 0; row < LOW_DETAIL_CELLS_PER_AXIS; row++) {
        float y = area->topLeft.y - 16.666666f;

        for (int32_t col = 0; col < LOW_DETAIL_CELLS_PER_AXIS; col++) {
            vertex->p.x = x;
            vertex->p.y = y;
            vertex->p.z = area->heights[index++];
            vertex->c = CImVector(COLOR_WHITE_BGRA);
            vertex++;
            y -= 33.333332f;
        }

        x -= 33.333332f;
    }

    g_theGxDevicePtr->BufUnlock(buf, 0);
    buf->m_hasData = 1;
}

// VERIFY: 7d2e0b07 manual
// OFFSET: 0x007D5240
void CMap::BuildLowDetailGridIndices(const uint16_t* holes, int32_t pass, CGxBuf* buf) {
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(buf));
    uint32_t outer = 0;
    uint32_t inner = LOW_DETAIL_OUTER_VERTEX_COUNT;

    for (uint32_t row = 0; row < LOW_DETAIL_CELLS_PER_AXIS; row++) {
        for (int32_t col = 0; col < LOW_DETAIL_CELLS_PER_AXIS; col++) {
            if (!holes || (pass ? (holes[row] & (1 << col)) != 0 : (holes[row] & (1 << col)) == 0)) {
                *indices++ = inner;
                *indices++ = outer + 1;
                *indices++ = outer;
                *indices++ = inner;
                *indices++ = outer + LOW_DETAIL_OUTER_VERTICES_PER_AXIS + 1;
                *indices++ = outer + 1;
                *indices++ = inner;
                *indices++ = outer + LOW_DETAIL_OUTER_VERTICES_PER_AXIS;
                *indices++ = outer + LOW_DETAIL_OUTER_VERTICES_PER_AXIS + 1;
                *indices++ = inner;
                *indices++ = outer;
                *indices++ = outer + LOW_DETAIL_OUTER_VERTICES_PER_AXIS;
            }

            outer++;
            inner++;
        }

        outer++;
    }

    g_theGxDevicePtr->BufUnlock(buf, 0);
    buf->m_hasData = 1;
}

// VERIFY: 931e6f81 manual
// OFFSET: 0x007D55B0
void FVBBList::Release(Block* block) {
    if (!block) {
        return;
    }

    *block->m_owner = nullptr;
    block->m_owner = nullptr;
    block->m_link.Unlink();
    this->m_blocks.LinkToTail(block);
}

// VERIFY: 78b69e1a manual
// OFFSET: 0x007D5610
void CWorldScene::RenderCollisionDebug() {
    if (!CMap::debugVertexArray.Count()) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_PolygonOffset, 1.0f);

    C44Matrix matrix;
    matrix.Translate(C3Vector(-CWorldScene::s_activeWorldView.x, -CWorldScene::s_activeWorldView.y, -CWorldScene::s_activeWorldView.z));
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, matrix);

    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_DepthTest, 0);
    GxRsSet(GxRs_Culling, 0);

    CGxVertexPC* vertices = CMap::debugVertexArray.m_data;
    GxPrimVertexPtr(CMap::debugVertexArray.Count(), &vertices->p, sizeof(CGxVertexPC), nullptr, 0, &vertices->c, sizeof(CGxVertexPC), nullptr, 0, nullptr, 0);
    GxPrimIndexPtr(CMap::debugIndexArray.Count(), CMap::debugIndexArray.m_data);

    CGxBatch batch;
    batch.m_count = CMap::debugIndexArray.Count();
    batch.m_maxIndex = CMap::debugVertexArray.Count() - 1;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_minIndex = 0;
    g_theGxDevicePtr->Draw(&batch, 1);

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 59fe6fba manual
// OFFSET: 0x007D58B0
void FVBBList::Initialize(EGxPoolTarget target, EGxPoolUsage usage, uint32_t itemSize, uint32_t itemCount, uint32_t blockCount) {
    this->m_blockSize = itemSize * itemCount;
    this->m_pool = g_theGxDevicePtr->PoolCreate(target, usage, blockCount * this->m_blockSize, GxPoolHintBit_Unk2, target ? "FVBBList_idx" : "FVBBList_vtx");

    for (uint32_t i = 0; i < blockCount; i++) {
        Block* block = this->m_blocks.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        block->m_buf = g_theGxDevicePtr->BufCreate(this->m_pool, itemSize, itemCount, i * this->m_blockSize);
    }
}

// VERIFY: 7e85d0ed manual
// OFFSET: 0x007D59B0
bool CMap::LocateViewerMapObjs(C3Vector& start, C3Vector& end, float dist, CMapObjDef** outDefs, uint32_t* outGroups) {
    float dists[2] = { dist, dist };
    uint32_t slot = 0;

    outDefs[0] = nullptr;
    outDefs[1] = nullptr;
    outGroups[1] = 0xFFFF;
    outGroups[0] = 0xFFFF;
    outGroups[3] = 0xFFFF;
    outGroups[2] = 0xFFFF;

    for (CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head(); mapObjDef; mapObjDef = CMap::mapObjDefHash.m_fulllist.Next(mapObjDef)) {
        if (mapObjDef->flags & MAPOBJ_FLAG_DISABLED) {
            continue;
        }

        if (mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT) {
            slot = 1;
        }

        CMapObj* mapObj = mapObjDef->mapObj;

        if (!mapObjDef->TestAABox(start, end) || !mapObj) {
            slot = 0;
            continue;
        }

        C3Vector localStart = start * mapObjDef->invMat;
        C3Vector localEnd = end * mapObjDef->invMat;

        if (!mapObj->TestBounds(localStart, localEnd)) {
            slot = 0;
            continue;
        }

        uint32_t exterior = 0;

        for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
            CMapObjDefGroup* defGroup = static_cast<CMapObjDefGroup*>(link->owner);
            CMapObjGroup* group = mapObj->GetGroup(defGroup->groupNum, 0);

            if (!group || (group->flags & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x400000 | CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE)) || !mapObj->TestGroupBounds(localStart, localEnd, defGroup->groupNum)) {
                continue;
            }

            C3Segment seg;
            seg.start = localStart;
            seg.end = localEnd;
            World::TriData::ResetPools();

            World::TriData triData;

            if (group->GetTris(seg, &dists[slot], 0, 0, &triData, mapObjDef)) {
                exterior = (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) >> 3;
                outDefs[slot] = mapObjDef;
                outGroups[2 * slot] = defGroup->groupNum;
                outGroups[2 * slot + 1] = 0xFFFF;
            }
        }

        float portalT = 1.05f;
        C3Segment seg;
        seg.start = localStart;
        seg.end = localEnd;
        uint32_t portalGroups[2];

        if (mapObj->VectorIntersectPortal(seg, &portalT, portalGroups, 0) && portalT - dists[slot] < 0.0001f) {
            exterior = (mapObj->GetGroupInfo(portalGroups[0])->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) >> 3;
            dists[slot] = portalT;
            outDefs[slot] = mapObjDef;
            outGroups[2 * slot] = portalGroups[0];

            if (mapObj->GetGroupInfo(portalGroups[1])->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) {
                outGroups[2 * slot + 1] = 0xFFFF;
            } else {
                outGroups[2 * slot + 1] = portalGroups[1];
            }
        }

        if (exterior) {
            outDefs[slot] = nullptr;
        }

        slot = 0;
    }

    if (outDefs[0]) {
        return true;
    }

    if (!outDefs[1]) {
        return false;
    }

    outDefs[0] = outDefs[1];
    outGroups[0] = outGroups[2];
    outGroups[1] = outGroups[3];
    outDefs[1] = nullptr;
    outGroups[2] = 0;
    outGroups[3] = 0;

    return true;
}

// VERIFY: 7f2e6e9c manual
// OFFSET: 0x007D5D50
void FVBBList::Destroy() {
    Block* block = this->m_blocks.Head();

    while (!this->m_blocks.IsEnd(block)) {
        Block* next = this->m_blocks.RawNext(block);
        CGxBuf* buf = block->m_buf;

        if (buf && buf != g_theGxDevicePtr->BufStream(buf->m_pool->m_target, 0, 0)) {
            g_theGxDevicePtr->BufDestroy(buf);
        }

        this->m_blocks.DeleteNode(block);
        block = next;
    }

    if (this->m_pool) {
        g_theGxDevicePtr->PoolDestroy(this->m_pool);
    }
}

// VERIFY: 8a1a34ab manual
// OFFSET: 0x007D5540
FVBBList::Block* FVBBList::AllocBlock(Block** owner) {
    Block* block = this->m_blocks.Head();
    block->m_link.Unlink();
    this->m_usedBlocks.LinkToTail(block);
    block->m_buf->m_hasData = 0;
    block->m_owner = owner;
    return block;
}

// VERIFY: c47a50ff manual
// OFFSET: 0x007D5DE0
void FVBBList::AcquireBlock(Block** owner) {
    if (!this->m_blocks.Head()) {
        Block* oldest = this->m_usedBlocks.Head();
        Block* newest = this->m_usedBlocks.Head();

        for (Block* block = this->m_usedBlocks.Head(); block; block = this->m_usedBlocks.Next(block)) {
            if (block->m_lastUsedFrame < oldest->m_lastUsedFrame) {
                oldest = block;
            }

            if (block->m_lastUsedFrame > newest->m_lastUsedFrame) {
                newest = block;
            }
        }

        if (newest->m_lastUsedFrame - oldest->m_lastUsedFrame <= 10) {
            return;
        }

        this->Release(oldest);
    }

    *owner = this->AllocBlock(owner);
}

// VERIFY: c20afbce manual
// OFFSET: 0x007D5E70
void CMap::RenderLowDetail(CMapAreaLow* area) {
    if (static_cast<int32_t>(area->indexCount) <= 0) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Fog, 1);
    GxRsSet(GxRs_DepthTest, 3);

    DayNight::DNInfo* info = DayNight::GetInfo();
    GxRsSet(GxRs_FogStart, 0.0f);
    GxRsSet(GxRs_FogEnd, 1.0f);
    CImVector color = info->fog.color;
    GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&color));
    GxRsSet(GxRs_Lighting, 0);

    if (!area->block) {
        CMap::s_vbbList.AcquireBlock(&area->block);
    }

    if (area->block) {
        CGxBuf* buf = area->block->m_buf;

        if (!buf->m_hasData || !buf->m_valid) {
            CMap::BuildLowDetailGridVertices(area, buf);
        }

        area->block->m_lastUsedFrame = CWorld::frameCnt;
        GxPrimVertexPtr(area->block->m_buf, GxVBF_PC);
    } else {
        CGxBuf* buf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, 16, LOW_DETAIL_VERTEX_COUNT);
        CMap::BuildLowDetailGridVertices(area, buf);
        GxPrimVertexPtr(buf, GxVBF_PC);
    }

    uint32_t count;

    if (!(area->flags & CMapAreaLow::FLAGS::UNKNOWN_1) && area->indexCount == LOW_DETAIL_INDEX_COUNT) {
        GxRsSet(GxRs_Culling, 0);
        CGxBuf* indexBuf = CMap::lowDetailIndexBuf;

        if (!indexBuf->m_hasData || !indexBuf->m_valid) {
            CMap::BuildLowDetailGridIndices(nullptr, 0, CMap::lowDetailIndexBuf);
            indexBuf = CMap::lowDetailIndexBuf;
        }

        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        count = LOW_DETAIL_INDEX_COUNT;
    } else {
        GxRsSet(GxRs_Culling, 0);
        CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, area->indexCount);
        CMap::BuildLowDetailGridIndices(area->holes, 0, indexBuf);
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);

        CGxBatch batch;
        batch.m_primType = GxPrim_Triangles;
        batch.m_start = 0;
        batch.m_count = area->indexCount;
        batch.m_minIndex = 0;
        batch.m_maxIndex = LOW_DETAIL_VERTEX_COUNT - 1;
        g_theGxDevicePtr->Draw(&batch, 1);

        GxRsSet(GxRs_Culling, 1);
        indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, LOW_DETAIL_INDEX_COUNT - area->indexCount);
        CMap::BuildLowDetailGridIndices(area->holes, 1, indexBuf);
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        count = LOW_DETAIL_INDEX_COUNT - area->indexCount;
    }

    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = count;
    batch.m_minIndex = 0;
    batch.m_maxIndex = LOW_DETAIL_VERTEX_COUNT - 1;
    g_theGxDevicePtr->Draw(&batch, 1);

    g_theGxDevicePtr->RsPop();
    g_theGxDevicePtr->m_xforms[GxXform_Tex0].Identity();
}
