#include "MapRenderChunk.h"
#include "Engine/Source/Tempest/Color.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include <cmath>
#include <cstring>
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxPool.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Gx/CGxDevice/CGxShader.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapArea.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#endif
#if defined(_MSC_VER)
#include <malloc.h>
#else
#include <alloca.h>
#endif

// STATIC: 0x00AEEBF8
static uint32_t s_maxVertexCount = TERRAIN_CHUNK_VERTEX_COUNT;

// STATIC: 0x00AEEC18
static uint16_t s_chunkBatchIndexCount = TERRAIN_INDEX_COUNT_PER_CHUNK;

// STATIC: 0x00A3FFF4
static const uint32_t s_nibbleMask[2] = { 0x0F, 0xF0 };

// STATIC: 0x00A3FFFC
static const uint32_t s_nibbleShift[2] = { 4, 0 };

// STATIC: 0x00A40004
static const uint32_t s_nibbleUnshift[2] = { 0, 4 };

// STATIC: 0x00A4000C
static const uint32_t s_bitMask[8] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80 };

// STATIC: 0x00A4002C
static const uint32_t s_bitShift[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };

// STATIC: 0x00A4004C
static const uint8_t s_shadowAlpha[2] = { 0xFF, 0x00 };

// STATIC: 0x00AEE214
static uint16_t s_shadowTexel[2] = { 0x0000, 0xFFFF };

// STATIC: 0x00D1CED8
static uint8_t s_alphaRowBuf[4][64];

// STATIC: 0x00D1CFD8
static uint8_t s_defaultShadowRow[64];

// STATIC: 0x00D1D018
static uint8_t s_defaultAlphaRow[64];

// STATIC: 0x00AEEC70
TSExplicitList<CMapChunkBufBlock, offsetof(CMapChunkBufBlock, m_link)> CMapRenderChunk::s_chunkBufBlockFreeList;

// STATIC: 0x00AEEC7C
TSExplicitList<CMapChunkBufBlock, offsetof(CMapChunkBufBlock, m_bufLink)> CMapRenderChunk::s_bufList;

// STATIC: 0x00AEEC88
TSExplicitList<CMapChunkBuf, offsetof(CMapChunkBuf, m_link)> CMapRenderChunk::s_renderChunkBufFreeList;

// STATIC: 0x00AEEC60
CGxBatch CMapRenderChunk::s_chunkBatch;

// STATIC: 0x00D1D058
int32_t CMapRenderChunk::s_bPoolsDirty;

// STATIC: 0x00D1D05C
uint32_t CMapRenderChunk::s_pnEstimateIndex;

// STATIC: 0x00D1D060
uint32_t CMapRenderChunk::s_pnEstimateVertex;

// STATIC: 0x00D1D064
CGxPool* CMapRenderChunk::s_gxIndexPool;

// STATIC: 0x00D1D068
CGxPool* CMapRenderChunk::s_gxVertexPool;

// STATIC: 0x00D1D06C
EGxVertexBufferFormat CMapRenderChunk::s_gxBufVertexFormat;

// STATIC: 0x00D1D070
CGxShader* CMapRenderChunk::s_currentShader[4];

// STATIC: 0x00D1D080
CGxShader* CMapRenderChunk::s_currentShaderX[4];

// STATIC: 0x00D1D090
CGxShader* CMapRenderChunk::s_pixelShader[2];

// STATIC: 0x00D1D098
uint32_t CMapRenderChunk::s_defaultTex[8192];

// STATIC: 0x00D25098
CMapRenderChunk::RenderLayersFunc CMapRenderChunk::s_renderLayersFunc;

// STATIC: 0x00D2509C
CImVector CMapRenderChunk::s_fogColor;

// STATIC: 0x00D250A0
CMapRenderChunk::SVertexShaderConstants CMapRenderChunk::s_vertexShaderConsts;

// STATIC: 0x00D252F0
TSGrowableArray<CMapChunkBufBlock> CMapRenderChunk::s_chunkBlockArray;

// VERIFY: b7c2a1ad auto
// OFFSET: 0x007B7320
void CMapRenderChunk::SetDirty() {
    CMapRenderChunk::s_bPoolsDirty = 1;
}

// VERIFY: b36ae9fd auto
// OFFSET: 0x007BA340
void CMapRenderChunk::Initialize() {
    CMapRenderChunk::s_bPoolsDirty = 1;
    CMapRenderChunk::s_gxBufVertexFormat = GxVBF_PN;
    CMapRenderChunk::s_chunkBatch.m_maxIndex = s_maxVertexCount - 1;
    CMapRenderChunk::s_pnEstimateVertex = 0;
    CMapRenderChunk::s_pnEstimateIndex = 0;
    CMapRenderChunk::s_chunkBatch.m_primType = GxPrim_Triangles;
    CMapRenderChunk::s_chunkBatch.m_count = s_chunkBatchIndexCount;
    CMapRenderChunk::s_chunkBatch.m_start = 0;
    CMapRenderChunk::s_chunkBatch.m_minIndex = 0;
    CMapRenderChunk::s_gxVertexPool = nullptr;
    CMapRenderChunk::s_gxIndexPool = nullptr;
    CMapRenderChunk::s_chunkBlockArray.SetCount(0);
    memset(s_defaultAlphaRow, 0, sizeof(s_defaultAlphaRow));
    memset(s_defaultShadowRow, 0, sizeof(s_defaultShadowRow));
}

// VERIFY: 73f06b5c manual
// OFFSET: 0x007BA5A0
void CMapRenderChunk::Destroy() {
    CMapRenderChunk::DestroyBufs();
    CMapRenderChunk::s_pnEstimateVertex = 0;
    CMapRenderChunk::s_pnEstimateIndex = 0;
    CMapRenderChunk::s_bPoolsDirty = 1;

    if (CMapRenderChunk::s_gxVertexPool) {
        g_theGxDevicePtr->PoolDestroy(CMapRenderChunk::s_gxVertexPool);
        CMapRenderChunk::s_gxVertexPool = nullptr;
    }

    if (CMapRenderChunk::s_gxIndexPool) {
        g_theGxDevicePtr->PoolDestroy(CMapRenderChunk::s_gxIndexPool);
        CMapRenderChunk::s_gxIndexPool = nullptr;
    }
}

// VERIFY: 61c7e992 manual
// OFFSET: 0x007BA3D0
void CMapRenderChunk::DestroyBufs() {
    CMapChunkBuf* buf = CMapRenderChunk::s_renderChunkBufFreeList.Head();

    while (buf) {
        CMapChunkBuf* next = CMapRenderChunk::s_renderChunkBufFreeList.Next(buf);
        buf->m_link.Unlink();
        buf = next;
    }

    CMapChunkBufBlock* block = CMapRenderChunk::s_chunkBufBlockFreeList.Head();

    while (block) {
        CMapChunkBufBlock* next = CMapRenderChunk::s_chunkBufBlockFreeList.Next(block);
        block->m_link.Unlink();
        block->m_bufLink.Unlink();
        block = next;
    }

    for (uint32_t i = 0; i < CMapRenderChunk::s_chunkBlockArray.Count(); i++) {
        CMapChunkBufBlock& block = CMapRenderChunk::s_chunkBlockArray[i];
        STORM_ASSERT(block.m_link.Next() == NULL);

        for (uint32_t j = 0; j < 2; j++) {
            CMapChunkBuf* buf = &block.m_bufs[j];
            STORM_ASSERT(buf->m_link.Next() == NULL);

            if (buf->m_vertexBuf) {
                CGxBuf* vertexBuf = buf->m_vertexBuf;

                if (vertexBuf != g_theGxDevicePtr->BufStream(vertexBuf->m_pool->m_target, 0, 0)) {
                    g_theGxDevicePtr->BufDestroy(vertexBuf);
                }

                buf->m_vertexBuf = nullptr;
            }

            if (buf->m_indexBuf) {
                CGxBuf* indexBuf = buf->m_indexBuf;

                if (indexBuf != g_theGxDevicePtr->BufStream(indexBuf->m_pool->m_target, 0, 0)) {
                    g_theGxDevicePtr->BufDestroy(indexBuf);
                }

                buf->m_indexBuf = nullptr;
            }
        }
    }

    CMapRenderChunk::s_chunkBlockArray.SetCount(0);
}

// INLINED
CMapChunkBuf::CMapChunkBuf() {
    this->m_vertexBuf = nullptr;
    this->m_indexBuf = nullptr;
    this->m_renderChunk = nullptr;
    this->m_block = nullptr;
    this->m_batchFlags = 0;
}

// INLINED
CMapChunkBufBlock::CMapChunkBufBlock() {
    this->m_vertexCount = 0;
}

// VERIFY: 1baa8ad1 auto
// OFFSET: 0x007B7330
void CMapRenderChunk::SetVertexFormat(EGxVertexBufferFormat format) {
    CMapRenderChunk::s_gxBufVertexFormat = format;
    CMapRenderChunk::s_bPoolsDirty = 1;
}

// VERIFY: 75114f19 auto
// OFFSET: 0x007B7350
void CMapRenderChunk::FreeLayers() {
    for (uint32_t i = 0; i < this->m_nLayers; i++) {
        CMapRenderChunkLayer& layer = this->m_layers[i];
        layer.diffuseTexture = nullptr;
        layer.textureId = -1;
        layer.flags = SMLayer::LAYER_FLAGS::NONE;

        if (layer.blendTexture) {
            HandleClose(reinterpret_cast<HOBJECT>(layer.blendTexture));
            layer.blendTexture = nullptr;
        }
    }

    this->m_nLayers = 0;
    STORM_ASSERT((m_layerFlags & LayerFlags_ShouldMip) == 0);

    if (this->m_shadowTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(this->m_shadowTexture));
        this->m_shadowTexture = nullptr;
    }

    if (this->m_shaderTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(this->m_shaderTexture));
        this->m_shaderTexture = nullptr;
    }
}

// VERIFY: 6909fb20 auto
// OFFSET: 0x007B73E0
void CMapRenderChunk::UpdateLoaded() {
    for (int32_t i = 0; i < this->m_nLayers; i++) {
        if (!TextureGetGxTex(this->m_layers[i].diffuseTexture, 0, nullptr)) {
            return;
        }
    }

    this->m_batchFlags |= BATCH_FLAGS::BATCH_LAYER_TEXTURES_LOADED;
}

// VERIFY: ef5458ef auto
// OFFSET: 0x007B7A70
CTexture* CMapRenderChunk::AllocTexture(uint32_t width, uint32_t height, void* userArg, GxTexUserFunc userFunc, EGxTexFormat format, EGxTexFormat dataFormat) {
    EGxTexFormat texFormat;

    if (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) {
        texFormat = static_cast<EGxTexFormat>((CWorld::terrainAlphaBitDepth != 8) + 2);
    } else {
        texFormat = format;
    }

    CGxTexFlags flags(GxTex_Linear, 0, 0, 0, 0, 0, 1);
    flags.m_filter = GxTex_Linear;

    return TextureCreate(GxTex_2d, width, height, 0, texFormat, dataFormat, flags, userArg, userFunc, "TerrainBlend", 0);
}

// VERIFY: 686076da auto
// OFFSET: 0x007B7AF0
void CMapRenderChunk::AddBatch(CMapChunk* chunk1, CMapChunk* chunk2, C3Vector* position, uint8_t flags) {
    this->m_chunks[0] = chunk1;
    this->m_chunks[1] = chunk2;
    this->m_vec1 = *position;
    this->m_batchFlags = flags;

    CAaBox box = chunk1->bbox;

    if (chunk2) {
        box |= chunk2->bbox;
    }

    C3Vector diagonal = box.t - box.b;
    this->m_sphere.r = sqrtf(diagonal.SquaredMag()) * 0.5f;
    C3Vector center = box.t + box.b;
    center *= 0.5f;
    this->m_sphere.c = center;
}

// VERIFY: c9761f91 auto
// OFFSET: 0x007B7BD0
void CMapRenderChunk::SelectLights(CM2Lighting* lighting) {
    lighting->AddLight(&CMap::s_mapLight->light);

    DayNight::DNInfo* info = DayNight::GetInfo();
    C3Vector fogColor(info->fog.color);

    lighting->SetFog(fogColor, info->fog.start, info->fog.end, info->fog.density);
}

// VERIFY: bc2de872 manual
// OFFSET: 0x007B9250
void CMapRenderChunk::CreateLayer(CMapArea* area, SMLayer* layer, int32_t checkDuplicate) {
    STORM_ASSERT(area);
    STORM_ASSERT(layer);

    if (checkDuplicate) {
        for (int32_t i = 0; i < this->m_nLayers; i++) {
            if (this->m_layers[i].textureId == layer->textureId) {
                return;
            }
        }
    }

    STORM_ASSERT(m_nLayers <= 3);

    CMapRenderChunkLayer* renderLayer = &this->m_layers[this->m_nLayers];
    renderLayer->flags = layer->flags;
    renderLayer->layerIndex = this->m_nLayers;

    CMapAreaTexture* areaTexture = &area->m_textures[layer->textureId];

    if (!areaTexture->m_texture) {
        area->LoadTerrainTexture(*areaTexture, layer->textureId);
    }

    renderLayer->diffuseTexture = areaTexture->m_texture;
    renderLayer->textureId = layer->textureId;
    renderLayer->blendTexture = nullptr;
    renderLayer->owner = this;

    if (renderLayer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
        this->m_layerFlags |= RENDER_FLAGS::FLAG_UNLIT_LAYERS;
    }

    if (g_theGxDevicePtr->Caps().m_texTarget[1] && g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Vertex] && g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Pixel] && (renderLayer->flags & SMLayer::LAYER_FLAGS::USE_CUBE_MAP_REFLECTION)) {
        this->m_layerFlags |= RENDER_FLAGS::FLAG_SPECULAR;
    }

    this->m_nLayers++;
}

// VERIFY: 6c5dc3eb manual
// OFFSET: 0x007B9340
CMapChunkBuf* CMapRenderChunk::AllocBuf(int32_t flags, CMapRenderChunk* renderChunk) {
    if (flags & BATCH_FLAGS::BATCH_PAIR_MASK) {
        CMapChunkBufBlock* block = CMapRenderChunk::s_chunkBufBlockFreeList.Head();

        if (!block) {
            return nullptr;
        }

        block->m_link.Unlink();
        STORM_ASSERT(block->m_bufs[1].m_vertexBuf == NULL);

        CMapChunkBuf* buf = &block->m_bufs[0];
        buf->m_renderChunk = renderChunk;
        buf->m_batchFlags = flags;

        if (buf->m_vertexBuf) {
            buf->m_vertexBuf->m_hasData = 0;
            buf->m_indexBuf->m_hasData = 0;
            return buf;
        }

        uint32_t stride = CMapRenderChunk::s_gxBufVertexFormat == GxVBF_PNC ? sizeof(CGxVertexPNC) : sizeof(CGxVertexPN);
        buf->m_vertexBuf = g_theGxDevicePtr->BufCreate(CMapRenderChunk::s_gxVertexPool, stride, TERRAIN_RENDER_BATCH_VERTEX_COUNT, TERRAIN_CHUNK_VERTEX_COUNT * stride * block->m_vertexCount);
        buf->m_indexBuf = g_theGxDevicePtr->BufCreate(CMapRenderChunk::s_gxIndexPool, 2, TERRAIN_RENDER_BATCH_INDEX_COUNT, TERRAIN_RENDER_BATCH_INDEX_COUNT * block->m_vertexCount);
        return buf;
    }

    if (CMapChunkBuf* buf = CMapRenderChunk::s_renderChunkBufFreeList.Tail()) {
        buf->m_link.Unlink();
        buf->m_renderChunk = renderChunk;
        buf->m_batchFlags = flags;
        STORM_ASSERT(buf->m_vertexBuf);
        STORM_ASSERT(buf->m_indexBuf);
        buf->m_vertexBuf->m_hasData = 0;
        buf->m_indexBuf->m_hasData = 0;
        return buf;
    }

    CMapChunkBufBlock* block = CMapRenderChunk::s_chunkBufBlockFreeList.Tail();

    if (!block) {
        return nullptr;
    }

    block->m_link.Unlink();

    if (block->m_bufs[0].m_vertexBuf) {
        GxBufDestroy(block->m_bufs[0].m_vertexBuf);
        GxBufDestroy(block->m_bufs[0].m_indexBuf);
        block->m_bufs[0].m_vertexBuf = nullptr;
        block->m_bufs[0].m_indexBuf = nullptr;
    }

    uint32_t stride = CMapRenderChunk::s_gxBufVertexFormat == GxVBF_PNC ? sizeof(CGxVertexPNC) : sizeof(CGxVertexPN);
    CMapChunkBuf* buf;

    for (int32_t i = 0; i < 2; i++) {
        buf = &block->m_bufs[i];
        buf->m_vertexBuf = g_theGxDevicePtr->BufCreate(CMapRenderChunk::s_gxVertexPool, stride, TERRAIN_CHUNK_VERTEX_COUNT, TERRAIN_CHUNK_VERTEX_COUNT * stride * (block->m_vertexCount + i));
        buf->m_indexBuf = g_theGxDevicePtr->BufCreate(CMapRenderChunk::s_gxIndexPool, 2, TERRAIN_INDEX_COUNT_PER_CHUNK, TERRAIN_RENDER_BATCH_INDEX_COUNT * (block->m_vertexCount + i));
        buf->m_batchFlags = 0;
        buf->m_renderChunk = nullptr;

        if (i == 0) {
            CMapRenderChunk::s_renderChunkBufFreeList.LinkToTail(buf);
        }
    }

    buf->m_renderChunk = renderChunk;
    buf->m_batchFlags = flags;
    return buf;
}

// VERIFY: e18a2023 manual
// OFFSET: 0x007B9560
void CMapRenderChunk::PurgeChunkBufBlocks() {
    for (uint32_t i = 0; i < CMapRenderChunk::s_chunkBlockArray.Count(); i++) {
        CMapChunkBufBlock* block = &CMapRenderChunk::s_chunkBlockArray[i];

        if (block->m_link.IsLinked() || !block->m_bufs[0].m_link.IsLinked() || !block->m_bufs[1].m_link.IsLinked()) {
#if defined(WOWDECOMP_ASSERTIONS)
            if (block->m_link.IsLinked()) {
                STORM_ASSERT(block->m_bufs[0].m_link.IsLinked() == 0);
                STORM_ASSERT(block->m_bufs[1].m_link.IsLinked() == 0);
            }
#endif
            continue;
        }

        for (uint32_t j = 0; j < 2; j++) {
            CMapChunkBuf* buf = &block->m_bufs[j];
            STORM_ASSERT(buf->m_vertexBuf);
            STORM_ASSERT(buf->m_indexBuf);
            STORM_ASSERT(buf->m_renderChunk == NULL);
            CGxBuf* vertexBuf = buf->m_vertexBuf;

            if (vertexBuf && vertexBuf != g_theGxDevicePtr->BufStream(vertexBuf->m_pool->m_target, 0, 0)) {
                g_theGxDevicePtr->BufDestroy(vertexBuf);
            }

            CGxBuf* indexBuf = buf->m_indexBuf;

            if (indexBuf && indexBuf != g_theGxDevicePtr->BufStream(indexBuf->m_pool->m_target, 0, 0)) {
                g_theGxDevicePtr->BufDestroy(indexBuf);
            }

            buf->m_vertexBuf = nullptr;
            buf->m_indexBuf = nullptr;
            buf->m_batchFlags = 0;
            buf->m_link.Unlink();
        }

        CMapRenderChunk::s_chunkBufBlockFreeList.LinkToHead(block);
    }
}

// VERIFY: 92303a74 manual
// OFFSET: 0x007B9690
CMapRenderChunk::CMapRenderChunk() {
    this->m_sphere.c = C3Vector();
    this->m_sphere.r = 0.0f;
    this->m_batch.m_primType = GxPrims_Last;
    this->m_batch.m_start = 0;
    this->m_batch.m_count = 0;
    this->m_batch.m_minIndex = 0;
    this->m_batch.m_maxIndex = 0;
    this->m_lastUpdateTime = 0.0f;
    this->m_batchFlags = BATCH_FLAGS::BATCH_NONE;
    this->m_chunks[0] = nullptr;
    this->m_chunks[1] = nullptr;
    this->m_nLayers = 0;
    this->m_layerFlags = RENDER_FLAGS::FLAG_NONE;
    this->m_shaderTexture = nullptr;
    this->m_shadowTexture = nullptr;
    this->m_buf = nullptr;
}

// VERIFY: fad72c2f manual
// OFFSET: 0x007B9770
void CMapRenderChunk::CreateLayers() {
    int32_t chunkCount = 1;

    if (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) {
        chunkCount = 2;
    }

    for (int32_t i = 0; i < chunkCount; i++) {
        CMapChunk* chunk = this->m_chunks[i];

        if (!chunk) {
            continue;
        }

        CMapArea* area = static_cast<CMapArea*>(chunk->m_parentLinkList.Head()->ref);
        SMChunk* header = chunk->header;

        if (!header->nLayers) {
            continue;
        }

        SMLayer* layer = chunk->layers;

        for (uint32_t j = 0; j < header->nLayers; j++) {
            this->CreateLayer(area, layer, i != 0);
            layer++;
        }
    }

    this->m_layerFlags |= RENDER_FLAGS::FLAG_LAYER_TEXTURES_DIRTY;
}

// INLINED
// FreeChunkBuf (inferred).
static inline void FreeChunkBuf(CMapChunkBuf* buf) {
    STORM_ASSERT(buf);

    if (buf->m_batchFlags & CMapRenderChunk::BATCH_FLAGS::BATCH_PAIR_MASK) {
        CMapRenderChunk::s_chunkBufBlockFreeList.LinkToHead(buf->m_block);
        STORM_ASSERT(buf->m_block->m_bufs[0].m_link.IsLinked() == 0);
        STORM_ASSERT(buf->m_block->m_bufs[1].m_link.IsLinked() == 0);
    } else {
        CMapRenderChunk::s_renderChunkBufFreeList.LinkToHead(buf);
        STORM_ASSERT(buf->m_block->m_link.IsLinked() == 0);
    }

    buf->m_renderChunk = nullptr;
}

// VERIFY: eb3e1413 auto
// OFFSET: 0x007B9830
void CMapRenderChunk::FreeBuf() {
    CMapChunkBuf* chunkBuf = this->m_buf;

    if (!chunkBuf) {
        return;
    }

    FreeChunkBuf(chunkBuf);
    this->m_buf = nullptr;
}

// VERIFY: c324fde5 manual
// OFFSET: 0x007B9CB0
CMapChunkBufBlock::~CMapChunkBufBlock() {
}

// VERIFY: a8d77235 manual
// OFFSET: 0x007B9D60
CMapRenderChunk::~CMapRenderChunk() {
    this->FreeBuf();
    this->FreeLayers();

    if (this->m_chunks[0]) {
        this->m_chunks[0]->m_renderChunk = nullptr;
        this->m_chunks[0]->bLoaded = 0;
        this->m_chunks[0] = nullptr;
    }

    if (this->m_chunks[1]) {
        this->m_chunks[1]->m_renderChunk = nullptr;
        this->m_chunks[1]->bLoaded = 0;
        this->m_chunks[1] = nullptr;
    }

    STORM_ASSERT(m_shaderTexture == NULL);
    STORM_ASSERT(m_shadowTexture == NULL);
    STORM_ASSERT(m_buf == NULL);
}
// VERIFY: 2d552482 manual
// OFFSET: 0x007BA600
void CMapRenderChunk::UpdatePools() {
    if (!CMapRenderChunk::s_bPoolsDirty) {
        return;
    }

    CMap::ClearAllRenderChunks();
    CMapRenderChunk::Destroy();

    int32_t radius = 1 - static_cast<int32_t>(World::farClip * -OO_COORD_TO_CHUNK);
    uint32_t count = (2 * radius * radius + 1) & ~1u;
#ifdef WOWDECOMP_TOOL_FEATURES
    if (const WorldEditView* editorView = WorldEditGetView()) {
        count = editorView->m_terrainBufferCount;
    }
#endif

    CMapRenderChunk::s_pnEstimateVertex = TERRAIN_CHUNK_VERTEX_COUNT * count;
    CMapRenderChunk::s_pnEstimateIndex = TERRAIN_INDEX_COUNT_PER_CHUNK * count;

    uint32_t stride = CMapRenderChunk::s_gxBufVertexFormat == GxVBF_PNC ? sizeof(CGxVertexPNC) : sizeof(CGxVertexPN);
    CMapRenderChunk::s_gxVertexPool = g_theGxDevicePtr->PoolCreate(GxPoolTarget_Vertex, GxPoolUsage_Dynamic, CMapRenderChunk::s_pnEstimateVertex * stride, GxPoolHintBit_Unk3, "CMapRenderChunk_vtx");
    CMapRenderChunk::s_gxIndexPool = g_theGxDevicePtr->PoolCreate(GxPoolTarget_Index, GxPoolUsage_Dynamic, CMapRenderChunk::s_pnEstimateIndex * 2, GxPoolHintBit_Unk3, "CMapRenderChunk_idx");

    CMapRenderChunk::s_chunkBlockArray.SetCount(count / 2);

    for (uint32_t i = 0; i < CMapRenderChunk::s_chunkBlockArray.Count(); i++) {
        CMapChunkBufBlock* block = &CMapRenderChunk::s_chunkBlockArray[i];
        block->m_vertexCount = 2 * i;
        block->m_bufs[0].m_block = block;
        block->m_bufs[1].m_block = block;
        CMapRenderChunk::s_chunkBufBlockFreeList.LinkToTail(block);
        CMapRenderChunk::s_bufList.LinkToTail(block);
    }

    CMapRenderChunk::s_bPoolsDirty = 0;
}

// INLINED
CMapRenderChunkLayer::CMapRenderChunkLayer() {
    this->flags = SMLayer::LAYER_FLAGS::NONE;
    this->layerIndex = 0;
    this->diffuseTexture = nullptr;
    this->textureId = -1;
    this->blendTexture = nullptr;
    this->owner = nullptr;
}

#if defined(WOWDECOMP_ASSERTIONS)
// INLINED
CMapRenderChunkLayer::~CMapRenderChunkLayer() {
    STORM_ASSERT(blendTexture == 0);
    STORM_ASSERT(diffuseTexture == 0);
    STORM_ASSERT(textureId == 0xffffffff);
}
#endif

// VERIFY: d15abdb3 auto
// OFFSET: 0x007B7420
uint8_t* CMapRenderChunk::DecodeAlphaRLE(uint8_t* src, uint8_t* dst, int32_t count) {
    int32_t srcIndex = 0;
    int32_t dstIndex = 0;

    while (dstIndex < count) {
        int8_t header = static_cast<int8_t>(src[srcIndex]);
        srcIndex++;

        if (header < 0) {
            uint32_t runLength = header & 0x7F;
            uint8_t value = src[srcIndex];
            srcIndex++;

            if (runLength) {
                memset(&dst[dstIndex], value, runLength);
                dstIndex += runLength;
            }
        } else {
            for (uint32_t i = static_cast<uint8_t>(header); i; i--) {
                dst[dstIndex] = src[srcIndex];
                srcIndex++;
                dstIndex++;
            }
        }
    }

    return &src[srcIndex];
}

// VERIFY: 425713a6 auto
// OFFSET: 0x007B74A0
void CMapRenderChunk::SetupAlphaRows(uint8_t** shadowCursor, uint8_t** shadowRow, SLayerAlpha* layers, uint32_t size, uint8_t** alphaRows) {
    if (*shadowCursor) {
        *shadowRow = *shadowCursor;
        *shadowCursor += size >> 3;
    } else {
        *shadowRow = s_defaultShadowRow;
    }

    for (int32_t i = 0; i < 4; i++) {
        if (!layers[i].m_alpha) {
            alphaRows[i] = s_defaultAlphaRow;
        } else if (layers[i].m_flags & SMLayer::LAYER_FLAGS::ALPHA_MAP_COMPRESSED) {
            alphaRows[i] = s_alphaRowBuf[i];
            layers[i].m_alpha = CMapRenderChunk::DecodeAlphaRLE(layers[i].m_alpha, s_alphaRowBuf[i], size);
        } else {
            alphaRows[i] = layers[i].m_alpha;
            layers[i].m_alpha += size;
        }
    }
}

// VERIFY: 900e0dee auto
// OFFSET: 0x007B7530
void CMapRenderChunk::SetupAlphaRows4444(uint32_t size, uint8_t** shadowRow, uint8_t** alphaRows, SLayerAlpha* layers, uint8_t** shadowCursor) {
    if (*shadowCursor) {
        *shadowRow = *shadowCursor;
        *shadowCursor += size >> 3;
    } else {
        *shadowRow = s_defaultShadowRow;
    }

    for (int32_t i = 0; i < 4; i++) {
        if (layers[i].m_alpha) {
            alphaRows[i] = layers[i].m_alpha;
            layers[i].m_alpha += size >> 1;
        } else {
            alphaRows[i] = s_defaultAlphaRow;
        }
    }
}

// VERIFY: 25ebba41 manual
// OFFSET: 0x007B75B0
void __stdcall CMapRenderChunk::UnpackAlphaBitsFixed4444Mip0(uint16_t* dst, uint32_t size, SLayerAlpha* layer) {
    uint8_t* alphaData = layer->m_alpha;
    uint32_t i = 0;

    for (uint32_t y = 0; y < size; y++) {
        for (uint32_t x = 0; x < size; x++) {
            *dst = static_cast<uint16_t>((((alphaData[i >> 1] & s_nibbleMask[i & 1]) >> s_nibbleUnshift[i & 1]) << 12) | 0xFFF);
            dst++;
            i++;
        }
    }
}

// VERIFY: ede6e802 manual
// OFFSET: 0x007B7620
void __stdcall CMapRenderChunk::UnpackAlphaBitsFixed4444Mip1(uint16_t* dst, uint32_t size, SLayerAlpha* layer) {
    uint8_t* alphaData = layer->m_alpha;
    uint32_t i = 0;

    for (uint32_t y = 0; y < size; y += 2) {
        for (uint32_t x = 0; x < size - 2; x += 2) {
            *dst = static_cast<uint16_t>((((alphaData[i >> 1] & s_nibbleMask[i & 1]) >> s_nibbleUnshift[i & 1]) << 12) | 0xFFF);
            dst++;
            i += 2;
        }

        i++;
        *dst = static_cast<uint16_t>((((alphaData[i >> 1] & s_nibbleMask[i & 1]) >> s_nibbleUnshift[i & 1]) << 12) | 0xFFF);
        dst++;
        i++;

        if (y == size - 4) {
            i += 64;
        }

        i += size;
    }
}

// VERIFY: 152a7dd5 manual
// OFFSET: 0x007B76F0
void __stdcall CMapRenderChunk::UnpackAlphaBitsUnfixed4444Mip0(uint16_t* dst, uint32_t size, SLayerAlpha* layer) {
    uint8_t* alphaData = layer->m_alpha;
    uint32_t i = 0;
    uint16_t texel = 0xFFF;

    for (uint32_t y = 0; y < size - 1; y++) {
        for (uint32_t x = 0; x < size - 1; x++) {
            texel = static_cast<uint16_t>((((alphaData[i >> 1] & s_nibbleMask[i & 1]) >> s_nibbleUnshift[i & 1]) << 12) | 0xFFF);
            i++;
            *dst = texel;
            dst++;
        }

        *dst = texel;
        dst++;
        i++;
    }

    i -= size;

    for (uint32_t x = 0; x < size - 1; x++) {
        texel = static_cast<uint16_t>((((alphaData[i >> 1] & s_nibbleMask[i & 1]) >> s_nibbleUnshift[i & 1]) << 12) | 0xFFF);
        i++;
        *dst = texel;
        dst++;
    }

    *dst = texel;
}

// VERIFY: 8998a684 manual
// OFFSET: 0x007B77D0
void __stdcall CMapRenderChunk::UnpackAlphaBitsUnfixed4444Mip1(uint16_t* dst, uint32_t size, SLayerAlpha* layer) {
    uint8_t* alphaData = layer->m_alpha;
    uint32_t i = 0;

    for (uint32_t y = 0; y < size - 1; y += 2) {
        for (uint32_t x = 0; x < size - 1; x += 2) {
            *dst = static_cast<uint16_t>((((alphaData[i >> 1] & s_nibbleMask[i & 1]) >> s_nibbleUnshift[i & 1]) << 12) | 0xFFF);
            dst++;
            i += 2;
        }

        i += size;
    }
}

// VERIFY: 3a09a0ac manual
// OFFSET: 0x007B7860
void CMapRenderChunk::CollectLayerAlphaPtrs(CMapChunk* chunk, SLayerAlpha* layers) {
    for (uint32_t i = 0; i < 4; i++) {
        layers[i].m_alpha = nullptr;

        if (this->m_nLayers > i) {
            SMLayer* layer = &chunk->layers[i];

            if (layer->flags & SMLayer::LAYER_FLAGS::USE_ALPHA_MAP) {
                layers[i].m_alpha = &chunk->additionalShadowmap[layer->offsetInMCAL];
            }

            layers[i].m_flags = layer->flags;
        }
    }
}

// VERIFY: c03f753e manual
// OFFSET: 0x007B7930
void __stdcall CMapRenderChunk::ExpandShadowBitsToTexels(uint16_t* dst, uint32_t size, uint8_t* shadowMap) {
    uint32_t i = 0;

    for (uint32_t y = 0; y < size; y++) {
        for (uint32_t x = 0; x < size; x++) {
            *dst = s_shadowTexel[(shadowMap[i >> 3] & s_bitMask[i & 7]) >> s_bitShift[i & 7]];
            dst++;
            i++;
        }
    }
}

// VERIFY: e6e2d775 manual
// OFFSET: 0x007B79A0
void __stdcall CMapRenderChunk::ExpandShadowBitsToTexelsMip(uint16_t* dst, uint32_t size, uint8_t* shadowMap) {
    uint32_t i = 0;

    for (uint32_t y = 0; y < size; y += 2) {
        for (uint32_t x = 0; x < size - 2; x += 2) {
            *dst = s_shadowTexel[(shadowMap[i >> 3] & s_bitMask[i & 7]) >> s_bitShift[i & 7]];
            dst++;
            i += 2;
        }

        i++;
        *dst = s_shadowTexel[(shadowMap[i >> 3] & s_bitMask[i & 7]) >> s_bitShift[i & 7]];
        dst++;
        i++;

        if (y == size - 4) {
            i += size;
        }

        i += size;
    }
}

// VERIFY: 3cd77f91 manual
// OFFSET: 0x007B7C60
void __stdcall CMapRenderChunk::UnpackAlphaShadowBitsFixed8888Mip0(CImVector* dstBase, int32_t dstOffset, int32_t dstPitch, uint32_t size, SLayerAlpha* cursors, int32_t alphaSlot, uint8_t* shadowMap) {
    CImVector* dst = dstBase + dstOffset;

    for (uint32_t y = 0; y < size; y++) {
        uint8_t* shadowRow;
        uint8_t* alphaRows[4];
        CMapRenderChunk::SetupAlphaRows(&shadowMap, &shadowRow, cursors, size, alphaRows);

        for (uint32_t x = 0; x < size; x++) {
            CImVector color;

            if (alphaSlot) {
                int32_t alpha[4];
                alpha[1] = alphaRows[1][x];
                alpha[2] = alphaRows[2][x];
                alpha[3] = alphaRows[3][x];
                alpha[alphaSlot] = 255 - alpha[3] - alpha[2] - alpha[1] - alphaRows[0][x];
                color.b = alpha[3];
                color.g = alpha[2];
                color.r = alpha[1];
            } else {
                color.b = alphaRows[3][x];
                color.g = alphaRows[2][x];
                color.r = alphaRows[1][x];
            }

            color.a = s_shadowAlpha[(shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]];
            dst[x] = color;
        }

        dst += dstPitch;
    }
}

// VERIFY: 57dc0019 manual
// OFFSET: 0x007B7DC0
void __stdcall CMapRenderChunk::UnpackAlphaShadowBitsFixed8888Mip1(CImVector* dstBase, int32_t dstOffset, int32_t dstPitch, uint32_t size, SLayerAlpha* cursors, int32_t alphaSlot, uint8_t* shadowMap) {
    CImVector* dst = dstBase + dstOffset;

    for (uint32_t y = 0; y < size; y += 2) {
        uint8_t* shadowRow;
        uint8_t* alphaRows[4];
        CMapRenderChunk::SetupAlphaRows(&shadowMap, &shadowRow, cursors, size, alphaRows);

        uint32_t x = 0;
        uint32_t n = 0;

        for (; x < size - 2; x += 2) {
            CImVector color;

            if (alphaSlot) {
                int32_t alpha[4];
                alpha[1] = alphaRows[1][x];
                alpha[2] = alphaRows[2][x];
                alpha[3] = alphaRows[3][x];
                alpha[alphaSlot] = 255 - alpha[3] - alpha[2] - alpha[1] - alphaRows[0][x];
                color.b = alpha[3];
                color.g = alpha[2];
                color.r = alpha[1];
            } else {
                color.b = alphaRows[3][x];
                color.g = alphaRows[2][x];
                color.r = alphaRows[1][x];
            }

            color.a = s_shadowAlpha[(shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]];
            dst[n] = color;
            n++;
        }

        x++;

        CImVector color;

        if (alphaSlot) {
            int32_t alpha[4];
            alpha[1] = alphaRows[1][x];
            alpha[2] = alphaRows[2][x];
            alpha[3] = alphaRows[3][x];
            alpha[alphaSlot] = 255 - alpha[3] - alpha[2] - alpha[1] - alphaRows[0][x];
            color.b = alpha[3];
            color.g = alpha[2];
            color.r = alpha[1];
        } else {
            color.b = alphaRows[3][x];
            color.g = alphaRows[2][x];
            color.r = alphaRows[1][x];
        }

        color.a = s_shadowAlpha[(shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]];
        dst[n] = color;

        if (y < size - 2) {
            CMapRenderChunk::SetupAlphaRows(&shadowMap, &shadowRow, cursors, size, alphaRows);
        }

        if (y == size - 4) {
            CMapRenderChunk::SetupAlphaRows(&shadowMap, &shadowRow, cursors, size, alphaRows);
        }

        dst += dstPitch;
    }
}

// VERIFY: ddfa67aa manual
// OFFSET: 0x007B8070
void __stdcall CMapRenderChunk::UnpackAlphaShadowBitsFixed4444Mip0(uint16_t* dstBase, int32_t dstOffset, int32_t dstPitch, uint32_t size, SLayerAlpha* cursors, uint8_t* shadowMap) {
    uint16_t* dst = dstBase + dstOffset;

    for (uint32_t y = 0; y < size; y++) {
        uint8_t* shadowRow;
        uint8_t* alphaRows[4];
        CMapRenderChunk::SetupAlphaRows4444(size, &shadowRow, alphaRows, cursors, &shadowMap);

        for (uint32_t x = 0; x < size; x++) {
            uint32_t mask = s_nibbleMask[x & 1];
            uint32_t shift = s_nibbleShift[x & 1];
            uint8_t alpha1 = static_cast<uint8_t>((alphaRows[1][x >> 1] & mask) << shift);
            uint8_t alpha2 = static_cast<uint8_t>((alphaRows[2][x >> 1] & mask) << shift);
            uint8_t alpha3 = static_cast<uint8_t>((alphaRows[3][x >> 1] & mask) << shift);
            uint8_t shadow = s_shadowAlpha[(shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]];
            dst[x] = static_cast<uint16_t>(((shadow & 0xF0) << 8) | ((alpha1 & 0xF0) << 4) | (alpha2 & 0xF0) | (alpha3 >> 4));
        }

        dst += dstPitch;
    }
}

// VERIFY: 17932350 manual
// OFFSET: 0x007B8190
void __stdcall CMapRenderChunk::UnpackAlphaShadowBitsFixed4444Mip1(uint16_t* dstBase, int32_t dstOffset, int32_t dstPitch, uint32_t size, SLayerAlpha* cursors, uint8_t* shadowMap) {
    uint16_t* dst = dstBase + dstOffset;

    for (uint32_t y = 0; y < size; y += 2) {
        uint8_t* shadowRow;
        uint8_t* alphaRows[4];
        CMapRenderChunk::SetupAlphaRows4444(size, &shadowRow, alphaRows, cursors, &shadowMap);

        uint32_t x = 0;
        uint32_t n = 0;

        for (; x < size - 2; x += 2) {
            uint32_t mask = s_nibbleMask[x & 1];
            uint32_t shift = s_nibbleShift[x & 1];
            uint8_t alpha1 = static_cast<uint8_t>((alphaRows[1][x >> 1] & mask) << shift);
            uint8_t alpha2 = static_cast<uint8_t>((alphaRows[2][x >> 1] & mask) << shift);
            uint8_t alpha3 = static_cast<uint8_t>((alphaRows[3][x >> 1] & mask) << shift);
            uint8_t shadow = s_shadowAlpha[(shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]];
            dst[n] = static_cast<uint16_t>(((shadow & 0xF0) << 8) | ((alpha1 & 0xF0) << 4) | (alpha2 & 0xF0) | (alpha3 >> 4));
            n++;
        }

        x++;

        uint32_t mask = s_nibbleMask[x & 1];
        uint32_t shift = s_nibbleShift[x & 1];
        uint8_t alpha1 = static_cast<uint8_t>((alphaRows[1][x >> 1] & mask) << shift);
        uint8_t alpha2 = static_cast<uint8_t>((alphaRows[2][x >> 1] & mask) << shift);
        uint8_t alpha3 = static_cast<uint8_t>((alphaRows[3][x >> 1] & mask) << shift);
        uint8_t shadow = s_shadowAlpha[(shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]];
        dst[n] = static_cast<uint16_t>(((shadow & 0xF0) << 8) | ((alpha1 & 0xF0) << 4) | (alpha2 & 0xF0) | (alpha3 >> 4));

        CMapRenderChunk::SetupAlphaRows4444(size, &shadowRow, alphaRows, cursors, &shadowMap);

        if (y == size - 4) {
            CMapRenderChunk::SetupAlphaRows4444(size, &shadowRow, alphaRows, cursors, &shadowMap);
        }

        dst += dstPitch;
    }
}

// VERIFY: 3b181805 manual
// OFFSET: 0x007B84A0
void CMapRenderChunk::PackAlphaShadow4444(uint16_t* dst, uint8_t** alphaRows, uint8_t* shadowRow, uint32_t size) {
    uint16_t texel = 0;
    uint32_t x = 0;

    for (; x < size - 1; x++) {
        uint32_t mask = s_nibbleMask[x & 1];
        uint32_t shift = s_nibbleShift[x & 1];
        uint8_t shadow = s_shadowAlpha[(shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]];
        uint8_t alpha1 = static_cast<uint8_t>((alphaRows[1][x >> 1] & mask) << shift);
        uint8_t alpha2 = static_cast<uint8_t>((alphaRows[2][x >> 1] & mask) << shift);
        uint8_t alpha3 = static_cast<uint8_t>((alphaRows[3][x >> 1] & mask) << shift);
        texel = static_cast<uint16_t>(((shadow & 0xF0) << 8) | ((alpha1 & 0xF0) << 4) | (alpha2 & 0xF0) | (alpha3 >> 4));
        dst[x] = texel;
    }

    dst[x] = texel;
}

// VERIFY: d74fae7b manual
// OFFSET: 0x007B85A0
void __stdcall CMapRenderChunk::UnpackAlphaShadowBitsUnfixed4444Mip0(uint16_t* dstBase, int32_t dstOffset, int32_t dstPitch, uint32_t size, SLayerAlpha* cursors, uint8_t* shadowMap) {
    uint16_t* dst = dstBase + dstOffset;
    uint8_t* shadowRow = nullptr;
    uint8_t* alphaRows[4];

    for (uint32_t y = 0; y < size - 1; y++) {
        CMapRenderChunk::SetupAlphaRows4444(size, &shadowRow, alphaRows, cursors, &shadowMap);
        CMapRenderChunk::PackAlphaShadow4444(dst, alphaRows, shadowRow, size);
        dst += dstPitch;
    }

    CMapRenderChunk::PackAlphaShadow4444(dst, alphaRows, shadowRow, size);
}

// VERIFY: 81a839dc manual
// OFFSET: 0x007B8620
void __stdcall CMapRenderChunk::UnpackAlphaShadowBitsUnfixed4444Mip1(uint16_t* dstBase, int32_t dstOffset, int32_t dstPitch, uint32_t size, SLayerAlpha* cursors, uint8_t* shadowMap) {
    uint16_t* dst = dstBase + dstOffset;

    for (uint32_t y = 0; y < size - 1; y += 2) {
        uint8_t* shadowRow;
        uint8_t* alphaRows[4];
        CMapRenderChunk::SetupAlphaRows4444(size, &shadowRow, alphaRows, cursors, &shadowMap);

        uint16_t* texel = dst;

        for (uint32_t x = 0; x < size - 1; x += 2) {
            uint32_t mask = s_nibbleMask[x & 1];
            uint32_t shift = s_nibbleShift[x & 1];
            uint8_t alpha1 = static_cast<uint8_t>((alphaRows[1][x >> 1] & mask) << shift);
            uint8_t alpha2 = static_cast<uint8_t>((alphaRows[2][x >> 1] & mask) << shift);
            uint8_t alpha3 = static_cast<uint8_t>((alphaRows[3][x >> 1] & mask) << shift);
            uint8_t shadow = s_shadowAlpha[(shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]];
            *texel = static_cast<uint16_t>(((shadow & 0xF0) << 8) | ((alpha1 & 0xF0) << 4) | (alpha2 & 0xF0) | (alpha3 >> 4));
            texel++;
        }

        CMapRenderChunk::SetupAlphaRows4444(size, &shadowRow, alphaRows, cursors, &shadowMap);

        dst += dstPitch;
    }
}

// VERIFY: 0b452c5b manual
// OFFSET: 0x007B87F0
void CMapRenderChunk::UnpackAlphaShadowBits(void* dstBase, int32_t dstOffset, int32_t dstPitch, uint32_t size, SLayerAlpha* cursors, int32_t alphaSlot, uint8_t* shadowMap, int32_t genFormat, int32_t doNotFixAlphaMap) {
    if (doNotFixAlphaMap) {
        if (genFormat == 3) {
            if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
                CMapRenderChunk::UnpackAlphaShadowBitsFixed4444Mip1(static_cast<uint16_t*>(dstBase), dstOffset, dstPitch, size, cursors, shadowMap);
            } else {
                CMapRenderChunk::UnpackAlphaShadowBitsFixed4444Mip0(static_cast<uint16_t*>(dstBase), dstOffset, dstPitch, size, cursors, shadowMap);
            }
        } else {
            if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
                CMapRenderChunk::UnpackAlphaShadowBitsFixed8888Mip1(static_cast<CImVector*>(dstBase), dstOffset, dstPitch, size, cursors, alphaSlot, shadowMap);
            } else {
                CMapRenderChunk::UnpackAlphaShadowBitsFixed8888Mip0(static_cast<CImVector*>(dstBase), dstOffset, dstPitch, size, cursors, alphaSlot, shadowMap);
            }
        }

        return;
    }

    if (genFormat != 3) {
        SErrDisplayAppFatal("CMapChunk::UnpackAlphaShadowBits(): Bad genformat.");
    }

    if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
        CMapRenderChunk::UnpackAlphaShadowBitsUnfixed4444Mip1(static_cast<uint16_t*>(dstBase), dstOffset, dstPitch, size, cursors, shadowMap);
    } else {
        CMapRenderChunk::UnpackAlphaShadowBitsUnfixed4444Mip0(static_cast<uint16_t*>(dstBase), dstOffset, dstPitch, size, cursors, shadowMap);
    }
}

// VERIFY: b610665e manual
// OFFSET: 0x007B88D0
void __stdcall CMapRenderChunk::RecreateAlphaBitsFixed8888Mip0(CImVector* dst, uint32_t size, SLayerAlpha* layer, uint8_t* shadowMap) {
    for (uint32_t y = 0; y < size; y++) {
        uint8_t* shadowRow;

        if (shadowMap) {
            shadowRow = shadowMap;
            shadowMap += size >> 3;
        } else {
            shadowRow = s_defaultShadowRow;
        }

        uint8_t* alphaRow;

        if (layer->m_flags & SMLayer::LAYER_FLAGS::ALPHA_MAP_COMPRESSED) {
            alphaRow = s_alphaRowBuf[0];
            layer->m_alpha = CMapRenderChunk::DecodeAlphaRLE(layer->m_alpha, s_alphaRowBuf[0], size);
        } else {
            alphaRow = layer->m_alpha;
            layer->m_alpha += size;
        }

        for (uint32_t x = 0; x < size; x++) {
            uint32_t alpha = alphaRow[x];

            if ((shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]) {
                alpha = (178 * alpha) >> 8;
            }

            CImVector color;
            color.b = alpha;
            color.g = alpha;
            color.r = alpha;
            color.a = alpha;
            *dst = color;
            dst++;
        }
    }
}

// VERIFY: 7b569ca8 manual
// OFFSET: 0x007B89C0
void __stdcall CMapRenderChunk::RecreateAlphaBitsFixed8888Mip1(CImVector* dst, uint32_t size, SLayerAlpha* layer, uint8_t* shadowMap) {
    for (uint32_t y = 0; y < size; y += 2) {
        uint8_t* shadowRow;

        if (shadowMap) {
            shadowRow = shadowMap;
            shadowMap += size >> 3;
        } else {
            shadowRow = s_defaultShadowRow;
        }

        uint8_t* alphaRow;

        if (layer->m_flags & SMLayer::LAYER_FLAGS::ALPHA_MAP_COMPRESSED) {
            alphaRow = s_alphaRowBuf[0];
            layer->m_alpha = CMapRenderChunk::DecodeAlphaRLE(layer->m_alpha, s_alphaRowBuf[0], size);
        } else {
            alphaRow = layer->m_alpha;
            layer->m_alpha += size;
        }

        uint32_t x = 0;

        for (; x < size - 2; x += 2) {
            uint32_t alpha = alphaRow[x];

            if ((shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]) {
                alpha = (178 * alpha) >> 8;
            }

            CImVector color;
            color.b = alpha;
            color.g = alpha;
            color.r = alpha;
            color.a = alpha;
            *dst = color;
            dst++;
        }

        x++;

        uint32_t alpha = alphaRow[x];

        if ((shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]) {
            alpha = (178 * alpha) >> 8;
        }

        CImVector color;
        color.b = alpha;
        color.g = alpha;
        color.r = alpha;
        color.a = alpha;
        *dst = color;
        dst++;

        if (y < size - 2) {
            if (shadowMap) {
                shadowMap += size >> 3;
            }

            if (layer->m_flags & SMLayer::LAYER_FLAGS::ALPHA_MAP_COMPRESSED) {
                layer->m_alpha = CMapRenderChunk::DecodeAlphaRLE(layer->m_alpha, s_alphaRowBuf[0], size);
            } else {
                layer->m_alpha += size;
            }
        }

        if (y == size - 4) {
            if (shadowMap) {
                shadowMap += size >> 3;
            }

            if (layer->m_flags & SMLayer::LAYER_FLAGS::ALPHA_MAP_COMPRESSED) {
                layer->m_alpha = CMapRenderChunk::DecodeAlphaRLE(layer->m_alpha, s_alphaRowBuf[0], size);
            } else {
                layer->m_alpha += size;
            }
        }
    }
}

// VERIFY: 24f3ebfc manual
// OFFSET: 0x007B8B80
void CMapRenderChunk::UnpackAlphaBitsFixed8888Mip0(CImVector* dst, uint32_t size, uint8_t* shadowMap) {
    SLayerAlpha layers[4];
    this->CollectLayerAlphaPtrs(this->m_chunks[0], layers);

    for (uint32_t y = 0; y < size; y++) {
        uint8_t* shadowRow;
        uint8_t* alphaRows[4];
        CMapRenderChunk::SetupAlphaRows(&shadowMap, &shadowRow, layers, size, alphaRows);

        for (uint32_t x = 0; x < size; x++) {
            uint32_t alpha = 255 - alphaRows[1][x] - alphaRows[3][x] - alphaRows[2][x];

            if ((shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]) {
                alpha = (178 * alpha) >> 8;
            }

            CImVector color;
            color.b = alpha;
            color.g = alpha;
            color.r = alpha;
            color.a = alpha;
            *dst = color;
            dst++;
        }
    }
}

// VERIFY: d75a2a5a manual
// OFFSET: 0x007B8C70
void CMapRenderChunk::UnpackAlphaBitsFixed8888Mip1(CImVector* dst, uint32_t size, uint8_t* shadowMap) {
    SLayerAlpha layers[4];
    this->CollectLayerAlphaPtrs(this->m_chunks[0], layers);

    for (uint32_t y = 0; y < size; y += 2) {
        uint8_t* shadowRow;
        uint8_t* alphaRows[4];
        CMapRenderChunk::SetupAlphaRows(&shadowMap, &shadowRow, layers, size, alphaRows);

        uint32_t x = 0;

        for (; x < size - 2; x += 2) {
            uint32_t alpha = 255 - alphaRows[1][x] - alphaRows[3][x] - alphaRows[2][x];

            if ((shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]) {
                alpha = (178 * alpha) >> 8;
            }

            CImVector color;
            color.b = alpha;
            color.g = alpha;
            color.r = alpha;
            color.a = alpha;
            *dst = color;
            dst++;
        }

        x++;

        uint32_t alpha = 255 - alphaRows[3][x] - alphaRows[2][x] - alphaRows[1][x];

        if ((shadowRow[x >> 3] & s_bitMask[x & 7]) >> s_bitShift[x & 7]) {
            alpha = (178 * alpha) >> 8;
        }

        CImVector color;
        color.b = alpha;
        color.g = alpha;
        color.r = alpha;
        color.a = alpha;
        *dst = color;
        dst++;

        if (y < size - 2) {
            CMapRenderChunk::SetupAlphaRows(&shadowMap, &shadowRow, layers, size, alphaRows);
        }

        if (y == size - 4) {
            CMapRenderChunk::SetupAlphaRows(&shadowMap, &shadowRow, layers, size, alphaRows);
        }
    }
}

// VERIFY: 4cab62df manual
// OFFSET: 0x007B8E20
void CMapRenderChunk::UnpackAlphaBits(void* pixels, uint32_t size, SLayerAlpha* layerAlpha, uint8_t* shadowMap, int32_t layerMode, int32_t bigAlpha) {
    STORM_ASSERT(pixels);

#if defined(WOWDECOMP_ASSERTIONS)
    if (!bigAlpha) {
        STORM_ASSERT(layerAlpha->m_alpha);
    }
#endif

    if (bigAlpha) {
        if (layerMode == 3) {
            STORM_ASSERT(layerAlpha->m_alpha);

            if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
                CMapRenderChunk::UnpackAlphaBitsFixed4444Mip1(static_cast<uint16_t*>(pixels), size, layerAlpha);
            } else {
                CMapRenderChunk::UnpackAlphaBitsFixed4444Mip0(static_cast<uint16_t*>(pixels), size, layerAlpha);
            }

            return;
        }

        if (layerMode == 2) {
            if (layerAlpha->m_alpha) {
                if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
                    CMapRenderChunk::RecreateAlphaBitsFixed8888Mip1(static_cast<CImVector*>(pixels), size, layerAlpha, shadowMap);
                } else {
                    CMapRenderChunk::RecreateAlphaBitsFixed8888Mip0(static_cast<CImVector*>(pixels), size, layerAlpha, shadowMap);
                }
            } else {
                if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
                    this->UnpackAlphaBitsFixed8888Mip1(static_cast<CImVector*>(pixels), size, shadowMap);
                } else {
                    this->UnpackAlphaBitsFixed8888Mip0(static_cast<CImVector*>(pixels), size, shadowMap);
                }
            }

            return;
        }
    } else if (layerMode == 3) {
        if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
            CMapRenderChunk::UnpackAlphaBitsUnfixed4444Mip1(static_cast<uint16_t*>(pixels), size, layerAlpha);
        } else {
            CMapRenderChunk::UnpackAlphaBitsUnfixed4444Mip0(static_cast<uint16_t*>(pixels), size, layerAlpha);
        }

        return;
    }

    SErrDisplayAppFatal("CMapChunk::UnpackAlphaBits(): Bad genformat.");
}

// VERIFY: 97b6c842 manual
// OFFSET: 0x007B9890
void CMapRenderChunk::CreateChunkLayerTex(CMapRenderChunkLayer* layer) {
    STORM_ASSERT(layer);

    int32_t genFormat = 3;

    if (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) {
        genFormat = 2;
    }

    CMapChunk* chunk = this->m_chunks[0];
    SMLayer* chunkLayer = &chunk->layers[static_cast<uint16_t>(layer->layerIndex)];
    uint32_t layerFlags = chunkLayer->flags;
    uint8_t* alphaData = nullptr;

    if (layerFlags & SMLayer::LAYER_FLAGS::USE_ALPHA_MAP) {
        alphaData = &chunk->additionalShadowmap[chunkLayer->offsetInMCAL];
    }

    uint32_t chunkFlags = chunk->header->flags;
    uint8_t* shadowMap = nullptr;

    if ((chunkFlags & SMChunk::FLAGS::HAS_SHADOW_MAP) && (CWorld::enables & Enables::Enable_Shadow)) {
        shadowMap = chunk->shadowMap;
    }

    SLayerAlpha layerAlpha;
    layerAlpha.m_flags = layerFlags;
    layerAlpha.m_alpha = alphaData;

    CMapArea* area = static_cast<CMapArea*>(chunk->m_parentLinkList.Head()->ref);
    this->UnpackAlphaBits(CMapRenderChunk::s_defaultTex, 64 >> area->header->mampValue, &layerAlpha, shadowMap, genFormat, chunkFlags & SMChunk::FLAGS::DO_NOT_FIX_ALPHA_MAP);
}

// INLINED
static inline void UnpackShadowBits(CMapRenderChunk* renderChunk, uint16_t* pixels, uint32_t size, uint8_t* shadow) {
    STORM_ASSERT(pixels);
    STORM_ASSERT(shadow);

    if (renderChunk->m_layerFlags & CMapRenderChunk::RENDER_FLAGS::FLAG_BLEND_MIP1) {
        CMapRenderChunk::ExpandShadowBitsToTexelsMip(pixels, size, shadow);
    } else {
        CMapRenderChunk::ExpandShadowBitsToTexels(pixels, size, shadow);
    }
}

// VERIFY: ffeb78ca manual
// OFFSET: 0x007B9950
void CMapRenderChunk::CreateShadowTex() {
    CMapChunk* chunk = this->m_chunks[0];
    uint8_t* shadowMap = nullptr;

    if (chunk->header->flags & SMChunk::FLAGS::HAS_SHADOW_MAP) {
        shadowMap = chunk->shadowMap;
    }

    CMapArea* area = static_cast<CMapArea*>(chunk->m_parentLinkList.Head()->ref);
    uint32_t size = 64 >> area->header->mampValue;

    UnpackShadowBits(this, reinterpret_cast<uint16_t*>(CMapRenderChunk::s_defaultTex), size, shadowMap);
}

// VERIFY: f4962761 manual
// OFFSET: 0x007B99B0
void CMapRenderChunk::CreateShaderTexture() {
    int32_t genFormat = 3;

    if (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) {
        genFormat = 2;
    }

    CMapChunk* chunk = this->m_chunks[0];
    uint32_t layerCount = chunk->header->nLayers;
    uint8_t* shadowMap = nullptr;
    SLayerAlpha layerAlphas[4];
    layerAlphas[0].m_alpha = nullptr;
    layerAlphas[1].m_alpha = nullptr;
    layerAlphas[2].m_alpha = nullptr;
    layerAlphas[3].m_alpha = nullptr;

    for (uint32_t i = 0; i < layerCount; i++) {
        uint32_t layerFlags = chunk->layers[i].flags;

        if (layerFlags & SMLayer::LAYER_FLAGS::USE_ALPHA_MAP) {
            layerAlphas[i].m_alpha = &chunk->additionalShadowmap[chunk->layers[i].offsetInMCAL];
        }

        layerAlphas[i].m_flags = layerFlags;
    }

    uint32_t chunkFlags = chunk->header->flags;

    if ((chunkFlags & SMChunk::FLAGS::HAS_SHADOW_MAP) && (CWorld::enables & Enables::Enable_Shadow)) {
        shadowMap = chunk->shadowMap;
    }

    CMapArea* area = static_cast<CMapArea*>(chunk->m_parentLinkList.Head()->ref);
    int32_t size = 64 >> area->header->mampValue;
    int32_t pitch = size;

    if (this->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_HORIZONTAL) {
        pitch = size * 2;
    }

    if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
        pitch >>= 1;
    }

    this->UnpackAlphaShadowBits(CMapRenderChunk::s_defaultTex, 0, pitch, size, layerAlphas, 0, shadowMap, genFormat, chunkFlags & SMChunk::FLAGS::DO_NOT_FIX_ALPHA_MAP);

    if (!this->m_chunks[1]) {
        return;
    }

    SMChunk* header = this->m_chunks[1]->header;
    int32_t alphaSlot = 0;
    layerAlphas[0].m_alpha = nullptr;
    layerAlphas[1].m_alpha = nullptr;
    layerAlphas[2].m_alpha = nullptr;
    layerAlphas[3].m_alpha = nullptr;
    uint32_t chunkLayerCount = header->nLayers;

    for (uint32_t chunkLayerIndex = 0; chunkLayerIndex < chunkLayerCount; chunkLayerIndex++) {
        SMLayer* chunkLayer = &this->m_chunks[1]->layers[chunkLayerIndex];

        for (uint32_t j = 0; j < this->m_nLayers; j++) {
            if (this->m_layers[j].textureId != chunkLayer->textureId) {
                continue;
            }

            uint32_t layerFlags = chunkLayer->flags;

            if (layerFlags & SMLayer::LAYER_FLAGS::USE_ALPHA_MAP) {
                layerAlphas[j].m_alpha = &this->m_chunks[1]->additionalShadowmap[chunkLayer->offsetInMCAL];
            }

            layerAlphas[j].m_flags = layerFlags;

            if (chunkLayerIndex == 0) {
                STORM_ASSERT(layerAlphas[j].m_alpha == NULL);
                alphaSlot = j;
            }

            break;
        }
    }

    uint32_t chunk2Flags = header->flags;
    uint8_t* shadowMap2 = nullptr;

    if ((chunk2Flags & SMChunk::FLAGS::HAS_SHADOW_MAP) && (CWorld::enables & Enables::Enable_Shadow)) {
        shadowMap2 = this->m_chunks[1]->shadowMap;
    }

    int32_t offset = 0;

    if (this->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_VERTICAL) {
        offset = size * size;

        if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
            offset >>= 2;
        }
    } else if (this->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_HORIZONTAL) {
        offset = size;

        if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
            offset = size >> 1;
        }
    }

    this->UnpackAlphaShadowBits(CMapRenderChunk::s_defaultTex, offset, pitch, size, layerAlphas, alphaSlot, shadowMap2, genFormat, chunk2Flags & SMChunk::FLAGS::DO_NOT_FIX_ALPHA_MAP);
}

// VERIFY: ee6e5438 manual
// OFFSET: 0x007B9BC0
void CMapRenderChunk::UpdateLayerGxTexture(EGxTexCommand cmd, uint32_t w, uint32_t h, uint32_t d, uint32_t mipLevel, void* userArg, uint32_t& texelStrideInBytes, const void*& texels) {
    CMapRenderChunkLayer* layer = static_cast<CMapRenderChunkLayer*>(userArg);
    STORM_ASSERT(layer);

    if (cmd != GxTex_Latch) {
        return;
    }

    CMapRenderChunk* renderChunk = layer->owner;
    STORM_ASSERT(renderChunk);
    renderChunk->CreateChunkLayerTex(layer);

    uint32_t stride = 4 * w;

    if (!(CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA)) {
        stride = 2 * w;
    }

    texelStrideInBytes = stride;
    texels = CMapRenderChunk::s_defaultTex;
}

// VERIFY: ea80bed7 manual
// OFFSET: 0x007B9C20
void CMapRenderChunk::UpdateShadowGxTexture(EGxTexCommand cmd, uint32_t w, uint32_t h, uint32_t d, uint32_t mipLevel, void* userArg, uint32_t& texelStrideInBytes, const void*& texels) {
    CMapRenderChunk* renderChunk = static_cast<CMapRenderChunk*>(userArg);
    STORM_ASSERT(renderChunk);

    if (cmd != GxTex_Latch) {
        return;
    }

    renderChunk->CreateShadowTex();
    texelStrideInBytes = 2 * w;
    texels = CMapRenderChunk::s_defaultTex;
}

// VERIFY: 03ca5953 manual
// OFFSET: 0x007B9C60
void CMapRenderChunk::UpdateShaderGxTexture(EGxTexCommand cmd, uint32_t w, uint32_t h, uint32_t d, uint32_t mipLevel, void* userArg, uint32_t& texelStrideInBytes, const void*& texels) {
    CMapRenderChunk* renderChunk = static_cast<CMapRenderChunk*>(userArg);
    STORM_ASSERT(renderChunk);

    if (cmd != GxTex_Latch) {
        return;
    }

    renderChunk->CreateShaderTexture();
    texels = CMapRenderChunk::s_defaultTex;

    uint32_t stride = 4 * w;

    if (!(CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA)) {
        stride = 2 * w;
    }

    texelStrideInBytes = stride;
}

// VERIFY: db4ab7ce manual
// OFFSET: 0x007B9DE0
void CMapRenderChunk::AllocLayerTexture(CMapRenderChunkLayer* layer) {
    STORM_ASSERT(m_chunks[1] == NULL);

    if (layer->blendTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(layer->blendTexture));
    }

    layer->blendTexture = nullptr;

    uint32_t bigAlpha = (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) != 0;
    int32_t baseLayer = bigAlpha && layer->layerIndex == 0;

    if (!(layer->flags & SMLayer::LAYER_FLAGS::USE_ALPHA_MAP) && !baseLayer) {
        return;
    }

    CMapChunk* chunk = this->m_chunks[0];
    int32_t width = 64 >> static_cast<CMapArea*>(chunk->m_parentLinkList.Head()->ref)->header->mampValue;
    int32_t height = 64 >> static_cast<CMapArea*>(chunk->m_parentLinkList.Head()->ref)->header->mampValue;

    if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
        width /= 2;
        height /= 2;
    }

    CTexture* texture;

    if (bigAlpha) {
        texture = CMapRenderChunk::AllocTexture(width, height, layer, CMapRenderChunk::UpdateLayerGxTexture, GxTex_Argb8888, GxTex_Argb8888);
    } else {
        texture = CMapRenderChunk::AllocTexture(width, height, layer, CMapRenderChunk::UpdateLayerGxTexture, GxTex_Argb4444, GxTex_Argb4444);
    }

    layer->blendTexture = texture;
    GxTexUpdate(TextureGetGxTex(texture, 1, nullptr), 0, 0, width, height, 1);
}

// VERIFY: 20e9adae auto
// OFFSET: 0x007B9EE0
void CMapRenderChunk::AllocShadowTexture() {
    STORM_ASSERT(m_chunks[1] == NULL);

    if (this->m_shadowTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(this->m_shadowTexture));
    }

    this->m_shadowTexture = nullptr;

    if (!(CWorld::enables & Enables::Enable_Shadow)) {
        return;
    }

    CMapChunk* chunk = this->m_chunks[0];

    if (!(chunk->header->flags & SMChunk::FLAGS::HAS_SHADOW_MAP)) {
        return;
    }

    int32_t width = 64 >> static_cast<CMapArea*>(chunk->m_parentLinkList.Head()->ref)->header->mampValue;
    int32_t height = width;

    if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
        width /= 2;
        height = width;
    }

    CTexture* texture = CMapRenderChunk::AllocTexture(width, height, this, CMapRenderChunk::UpdateShadowGxTexture, GxTex_Argb4444, GxTex_Argb4444);
    this->m_shadowTexture = texture;
    GxTexUpdate(TextureGetGxTex(texture, 1, nullptr), 0, 0, width, height, 1);
}

// VERIFY: fad6a25c manual
// OFFSET: 0x007B9F90
void CMapRenderChunk::AllocShaderTexture() {
    if (this->m_shaderTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(this->m_shaderTexture));
    }

    this->m_shaderTexture = nullptr;

    int32_t width = 64 >> static_cast<CMapArea*>(this->m_chunks[0]->m_parentLinkList.Head()->ref)->header->mampValue;
    int32_t height = width;

    if (this->m_layerFlags & RENDER_FLAGS::FLAG_BLEND_MIP1) {
        width /= 2;
        height = width;
    }

    if (this->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_VERTICAL) {
        height *= 2;
    } else if (this->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_HORIZONTAL) {
        width *= 2;
    }

    CTexture* texture;

    if (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) {
        texture = CMapRenderChunk::AllocTexture(width, height, this, CMapRenderChunk::UpdateShaderGxTexture, GxTex_Argb8888, GxTex_Argb8888);
    } else {
        texture = CMapRenderChunk::AllocTexture(width, height, this, CMapRenderChunk::UpdateShaderGxTexture, GxTex_Argb4444, GxTex_Argb4444);
    }

    this->m_shaderTexture = texture;
    GxTexUpdate(TextureGetGxTex(texture, 1, nullptr), 0, 0, width, height, 1);
}

// VERIFY: 913e0d32 manual
// OFFSET: 0x007BA050
void CMapRenderChunk::AllocLayerTextures() {
    if (this->m_nLayers) {
        int16_t flags = this->m_layerFlags;
        int32_t wantMip = (flags & RENDER_FLAGS::LayerFlags_ShouldMip) != 0;
        int32_t haveMip = (flags & RENDER_FLAGS::FLAG_BLEND_MIP1) != 0;

        if ((flags & RENDER_FLAGS::FLAG_LAYER_TEXTURES_DIRTY) || wantMip != haveMip) {
            this->m_layerFlags = flags & ~RENDER_FLAGS::FLAG_BLEND_MIP1;

            if (this->m_layerFlags & RENDER_FLAGS::LayerFlags_ShouldMip) {
                this->m_layerFlags |= RENDER_FLAGS::FLAG_BLEND_MIP1;
            }

            if (CMap::gTerrainPixelShadersValid || CMap::enableSpecularTerrain) {
                this->AllocShaderTexture();
            } else {
                for (uint32_t i = 0; i < this->m_nLayers; i++) {
                    this->AllocLayerTexture(&this->m_layers[i]);
                }

                if (!(CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA)) {
                    this->AllocShadowTexture();
                }
            }
        }
    }

    this->m_layerFlags &= ~RENDER_FLAGS::FLAG_TEXTURE_UPDATE_REQUESTS;
}

// VERIFY: 7488cd14 manual
// OFFSET: 0x0079E470
CGxShader* CMapRenderChunk::GetVertexShader(int32_t pointLights, int32_t layers, int32_t specular, int32_t vertexColor, int32_t chunkSpecular, int32_t shadow) {
    constexpr uint32_t TERRAIN_VS_POINT_LIGHTS = 2;
    constexpr uint32_t TERRAIN_VS_NUM_LAYERS = 4;
    constexpr uint32_t TERRAIN_VS_SPECULAR_COLOR = 2;
    constexpr uint32_t TERRAIN_VS_VERTEX_COLOR = 2;
    constexpr uint32_t TERRAIN_VS_ENV_MAP = 2;
    constexpr uint32_t TERRAIN_VS_SHADOWS = 2;

    const int32_t layerIndex = layers - 1;
    STORM_ASSERT(static_cast<uint32_t>(layerIndex) < 4); // 12213: "layers < 4"
    const int32_t idx = 64 * pointLights + 16 * layerIndex + 8 * specular + 4 * vertexColor + 2 * chunkSpecular + (shadow != 0);
    STORM_ASSERT(idx < (TERRAIN_VS_POINT_LIGHTS * TERRAIN_VS_NUM_LAYERS * TERRAIN_VS_SPECULAR_COLOR * TERRAIN_VS_VERTEX_COLOR * TERRAIN_VS_ENV_MAP * TERRAIN_VS_SHADOWS));
    return CMap::vertexShader_Terrain[idx];
}

// VERIFY: dba386e8 manual
// OFFSET: 0x005EEB70
void CMapRenderChunk::RenderZoneDebug() {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: the zone display (debugZones). The release body is the shared empty stub; CWorldScene::
    // RenderChunksZoneDebug calls it, after RenderSetup(0), for the chunks CWorldScene::CullChunks put in
    // ZONE_DEBUG_RENDER_LIST (chunks outside the player's zone while Enable_ZoneBounds is set).
    // 0.9.1 reference: the head of CMapChunk::RenderLayers (0x002B3FEC) drew such a chunk in plain white, lit and
    // untextured (material diffuse 0xFFFFFFFF, no textures, no pixel shader). Same here, through the fixed-function
    // pipeline (RenderChunksZoneDebug has unbound the terrain shaders).
    g_theGxDevicePtr->RsPush();

    // RenderSetup(0) sets the world transform for vertices relative to m_vec1, but with the terrain vertex shaders
    // the chunk vertices are world positions (CMapRenderChunk::CreateVerticesWorld).
    if (CMap::enableTerrainShaderVertex) {
        C44Matrix world;
        world.d0 = -CWorldScene::s_activeWorldView.x;
        world.d1 = -CWorldScene::s_activeWorldView.y;
        world.d2 = -CWorldScene::s_activeWorldView.z;
        GxXformSet(GxXform_World, world);
    }

    GxRsSet(GxRs_Lighting, 1);
    // The terrain vertices may carry a color (GxVBF_PNC). With the default GxRs_ColorMaterial 0, the D3D device takes
    // the ambient and diffuse colors from it instead of the material, and the chunk comes out black. Any value other
    // than 0, 1 (specular from the vertex) and 2 (emissive from the vertex) leaves every color to the material.
    GxRsSet(GxRs_ColorMaterial, 3);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(0xFFFFFFFF));
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, static_cast<void*>(nullptr));
    g_theGxDevicePtr->RsSet(GxRs_Texture1, static_cast<void*>(nullptr));
    g_theGxDevicePtr->Draw(&this->m_batch, 1);

    g_theGxDevicePtr->RsPop();
#endif
}
