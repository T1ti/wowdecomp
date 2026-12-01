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
#ifdef WOWDECOMP_TOOL_FEATURES
#include "Engine/Source/Gxu/Gxu.h"
#endif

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
