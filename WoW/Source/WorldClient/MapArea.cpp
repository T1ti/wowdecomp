#include "MapArea.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include <cstring>
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#endif
#include <cmath>
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"

void CMapArea::Destroy() {
}

// VERIFY: 2c619432 manual
// OFFSET: 0x005EEB70
void CMapArea::Initialize() {
}

// VERIFY: 28aeb8e8 auto
// OFFSET: 0x007C2FF0
void CMapArea::FreeAsyncObject(CAsyncObject* object) {
    void* buffer = object->buffer;
    uint32_t size = object->size;
    AsyncFileReadDestroyObject(object);
    CMapArea::FreeAsyncLoadBuffer(buffer, size);
}

// VERIFY: ed92c35f auto
// OFFSET: 0x007C35D0
void CMapArea::PurgeChunk(CMapChunk* chunk) {
    chunk->Purge();
    CMap::FreeChunk(chunk);
}

// VERIFY: 3489b6fa manual
// OFFSET: 0x007C35F0
void CMapArea::Purge() {
    if (this->asyncObject) {
        if (!AsyncFile::Cancel(this->asyncObject, CMapArea::FreeAsyncObject)) {
            this->rawAreaData = nullptr;
        }

        this->asyncObject = nullptr;
        this->adtFile = nullptr;
    }

    for (CMapBaseObjLink* link = this->chunkLinkList.Head(); link;) {
        CMapChunk* chunk = static_cast<CMapChunk*>(link->owner);
        CMapBaseObjLink* next = this->chunkLinkList.Next(link);
        this->chunkTable[MAP_CHUNKS_PER_AREA_AXIS * chunk->aIndex.y + chunk->aIndex.x] = nullptr;
        this->chunkInfo[MAP_CHUNKS_PER_AREA_AXIS * chunk->aIndex.y + chunk->aIndex.x].flags = 0;
        CMap::FreeBaseObjLink(link);
        chunk->Purge();
        CMap::FreeChunk(chunk);
        link = next;
    }

    for (uint32_t i = 0; i < this->m_textures.m_count; i++) {
        if (this->m_textures.m_data[i].m_texture) {
            HandleClose(reinterpret_cast<HOBJECT>(this->m_textures.m_data[i].m_texture));
        }
    }

    this->m_textures.m_count = 0;

    for (CMapBaseObjLink* link = this->m_parentLinkList.Head(); link;) {
        CMapBaseObjLink* next = this->m_parentLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }
}

// VERIFY: bafcd5df auto
// OFFSET: 0x007D6690
bool CWorldScene::InsideFrustumRect(CiRect* rect) {
    return rect->minX <= CWorldScene::s_frustumChunkRect.maxX && rect->minY <= CWorldScene::s_frustumChunkRect.maxY && rect->maxX >= CWorldScene::s_frustumChunkRect.minX && rect->maxY >= CWorldScene::s_frustumChunkRect.minY;
}

// VERIFY: 8d38ed01 manual
// OFFSET: 0x007D6810
void CMapArea::BatchChunks(const C2iVector& pos) {
    int32_t index = MAP_CHUNKS_PER_AREA_AXIS * pos.y + pos.x;

    CMapChunk* chunks[MAP_CHUNKS_PER_BATCH];
    chunks[0] = this->chunkTable[index];
    chunks[1] = this->chunkTable[index + MAP_CHUNKS_PER_AREA_AXIS];
    chunks[2] = this->chunkTable[index + 1];
    chunks[3] = this->chunkTable[index + MAP_CHUNKS_PER_AREA_AXIS + 1];

    for (int32_t i = 0; i < MAP_CHUNKS_PER_BATCH; i++) {
        if (!chunks[i]) {
            return;
        }
    }

    CMapChunk* topLeft = chunks[0];
    CMapChunk* bottomLeft = chunks[1];
    CMapChunk* topRight = chunks[2];
    CMapChunk* bottomRight = chunks[3];

    int32_t mergeLeft = CMapChunk::CanMergeChunkLayers(bottomLeft, topLeft);
    int32_t mergeRight = CMapChunk::CanMergeChunkLayers(bottomRight, topRight);
    int32_t mergeTop = CMapChunk::CanMergeChunkLayers(topRight, topLeft);
    int32_t mergeBottom = CMapChunk::CanMergeChunkLayers(bottomRight, bottomLeft);

    int32_t vertical = mergeRight + mergeLeft;
    int32_t horizontal = mergeBottom + mergeTop;

    if (vertical || horizontal) {
        int32_t firstPartner = 2;
        int32_t secondStart = 1;
        int32_t firstMerge = mergeTop;
        int32_t secondMerge = mergeBottom;
        uint8_t orientation = CMapRenderChunk::BATCH_FLAGS::BATCH_PAIR_HORIZONTAL;

        if (vertical > horizontal) {
            firstMerge = mergeLeft;
            firstPartner = 1;
            secondStart = 2;
            secondMerge = mergeRight;
            orientation = CMapRenderChunk::BATCH_FLAGS::BATCH_PAIR_VERTICAL;
        }

        if (firstMerge) {
            CMapRenderChunk* renderChunk = CMap::AllocRenderChunk();
            CMapChunk* partner = chunks[firstPartner];
            topLeft->m_renderChunk = renderChunk;
            renderChunk->AddBatch(topLeft, partner, &topLeft->topLeftCoords, orientation);
            partner->m_renderChunk = topLeft->m_renderChunk;
        }

        if (secondMerge) {
            CMapRenderChunk* renderChunk = CMap::AllocRenderChunk();
            CMapChunk* first = chunks[secondStart];
            first->m_renderChunk = renderChunk;
            renderChunk->AddBatch(first, bottomRight, &first->topLeftCoords, orientation);
            bottomRight->m_renderChunk = first->m_renderChunk;
        }
    }

    for (int32_t i = 0; i < 4; i++) {
        CMapChunk* chunk = chunks[i];

        if (!chunk->m_renderChunk) {
            chunk->AllocRenderChunkAndBatch();
        }
    }
}

// VERIFY: bb694f33 manual
// OFFSET: 0x007D6980
void CMapArea::LoadTerrainTexture(CMapAreaTexture& mapAreaTexture, int32_t textureId) {
    STORM_ASSERT(mapAreaTexture.m_texture == NULL);  // 12213: "mapAreaTexture.m_texture == __null"

    bool shaders = g_theGxDevicePtr->Caps().m_texTarget[1] && g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Vertex] && g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Pixel];

    uint8_t flags = 0;

    if (this->textureFlags) {
        flags = this->textureFlags[textureId];
    }

    if ((flags & TEXTURE_FLAG_NO_SPECULAR) || !CMap::enableSpecularTerrain) {
        if (!(flags & TEXTURE_FLAG_NO_SPECULAR) || shaders) {
            mapAreaTexture.m_texture = CMap::LoadTexture(mapAreaTexture.m_texName);
        } else {
            CImVector color;
            color.b = 0x00;
            color.g = 0x00;
            color.r = 0x00;
            color.a = 0xFF;
            mapAreaTexture.m_texture = TextureCreateSolid(color);
        }
    } else {
        char fileName[256];
        STORM_ASSERT((SStrLen(mapAreaTexture.m_texName) + 2) < sizeof(fileName)); // 12213: "(SStrLen(mapAreaTexture.m_texName) + 2) < 260"
        SStrCopy(fileName, mapAreaTexture.m_texName, STORM_MAX_STR);
        char* dot = SStrChrR(fileName, '.');
        STORM_ASSERT(dot);
        SStrCopy(dot, "_s.blp", STORM_MAX_STR);
        mapAreaTexture.m_texture = CMap::LoadTexture(fileName);
    }
}

// VERIFY: 3fc00f06 manual
// OFFSET: 0x007D6A90
void CMapArea::PurgeChunks(CiRect* chunkRect) {
    int32_t minY = chunkRect->minY - this->tileChunkIndex.y;
    int32_t minX = chunkRect->minX - this->tileChunkIndex.x;
    int32_t maxY = chunkRect->maxY - this->tileChunkIndex.y;
    int32_t maxX = chunkRect->maxX - this->tileChunkIndex.x;

    for (int32_t y = minY; y <= maxY; y++) {
        for (int32_t x = minX; x <= maxX; x++) {
            CMapChunk* chunk = this->chunkTable[MAP_CHUNKS_PER_AREA_AXIS * y + x];

            if (chunk) {
                this->chunkTable[MAP_CHUNKS_PER_AREA_AXIS * y + x] = nullptr;
                CMap::FreeBaseObjLink(chunk->m_parentLinkList.Head());
                CMapArea::PurgeChunk(chunk);
            }
        }
    }
}

// VERIFY: 4696cf2f manual
// OFFSET: 0x007D6B30
CMapChunk* CMapArea::PrepareChunk(int32_t x, int32_t y) {
    STORM_ASSERT(GetChunk(x, y) == NULL);

    int32_t index = x + MAP_CHUNKS_PER_AREA_AXIS * y;

    bool firstUse = true;

    if (this->chunkInfo[index].flags & SMChunkInfo::F_PREPARED) {
        firstUse = false;
    }

    this->chunkInfo[index].flags |= SMChunkInfo::F_PREPARED;

    CMapChunk* chunk = CMap::AllocMapChunk();
    CMapBaseObjLink* link = CMap::AllocBaseObjLink(chunk);
    link->ref = this;
    this->chunkLinkList.LinkToTail(link);

    chunk->aIndex.x = x;
    chunk->flags = MAPOBJ_FLAG_NONE;
    chunk->aIndex.y = y;
    chunk->cOffset.x = x + this->tileChunkIndex.x;
    chunk->cOffset.y = y + this->tileChunkIndex.y;
    chunk->sOffset.x = 8 * (x + this->tileChunkIndex.x);
    chunk->sOffset.y = 8 * (y + this->tileChunkIndex.y);
    chunk->Create(reinterpret_cast<SIffChunk*>(static_cast<uint8_t*>(this->rawAreaData) + this->chunkInfo[index].offset), firstUse);
#ifdef WOWDECOMP_TOOL_FEATURES
    WorldEditChunkCreated(chunk);
#endif

    return chunk;
}

// VERIFY: b5606f47 manual
// OFFSET: 0x007D6BF0
void CMapArea::Update(int32_t addToScene, CiRect* chunkRect) {
#ifdef WOWDECOMP_TOOL_FEATURES
    const WorldEditView* editorView = WorldEditGetView();
    if (editorView && !editorView->OverridesGame()) {
        editorView = nullptr;
    }
#endif

    for (int32_t chunkY = chunkRect->minY; chunkY <= chunkRect->maxY; chunkY++) {
        int32_t localY = chunkY & MAP_CHUNK_INDEX_MASK;

        for (int32_t chunkX = chunkRect->minX; chunkX <= chunkRect->maxX; chunkX++) {
            int32_t localX = chunkX & MAP_CHUNK_INDEX_MASK;

            if (chunkX >= CWorld::gbChunkRect.minX && chunkX <= CWorld::gbChunkRect.maxX && chunkY >= CWorld::gbChunkRect.minY && chunkY <= CWorld::gbChunkRect.maxY) {
                CMapChunk** slot = &this->chunkTable[localX + MAP_CHUNKS_PER_AREA_AXIS * localY];
                CMapChunk* chunk = *slot;

                if (!chunk) {
                    this->PrepareChunk(localX, localY);
                    chunk = *slot;
                }

                if (addToScene && CWorldScene::InsideFrustumRect(chunkRect)) {
#ifdef WOWDECOMP_TOOL_FEATURES
                    if (editorView && !editorView->IncludesTerrain(chunk->bbox2)) {
                        continue;
                    }
#endif
                    CWorldScene::AddMapChunk(chunk);
                    chunk->CullAndBucketChunk();
                }
            } else {
                CMapChunk* chunk = this->chunkTable[MAP_CHUNKS_PER_AREA_AXIS * localY + localX];

                if (chunk) {
                    this->chunkTable[MAP_CHUNKS_PER_AREA_AXIS * chunk->aIndex.y + chunk->aIndex.x] = nullptr;
                    CMap::FreeBaseObjLink(chunk->m_parentLinkList.Head());
                    CMapArea::PurgeChunk(chunk);
                }
            }
        }
    }
}

// VERIFY: 1e0fb652 manual
// OFFSET: 0x007D6D20
void CMapArea::LoadTextures(char* texNames, uint32_t size) {
    STORM_ASSERT(texNames);

    uint32_t offset = 0;
    int32_t streaming = SFile::IsStreamingMode();

    this->m_textures.m_chunk = 16;

    if (!size) {
        return;
    }

    do {
        CMapAreaTexture* areaTexture = this->m_textures.New();
        areaTexture->m_texName = &texNames[offset];
        areaTexture->m_texture = nullptr;

        if (!streaming) {
            this->LoadTerrainTexture(this->m_textures.m_data[this->m_textures.Count() - 1], this->m_textures.Count() - 1);
        }

        while (texNames[offset]) {
            offset++;
        }

        offset++;
    } while (offset < size);
}

// VERIFY: 2e3ea90a manual
// OFFSET: 0x007D6EF0
void CMapArea::ProcessIffChunks() {
    STORM_ASSERT(CMap::bActive);
    STORM_ASSERT(this->rawAreaData);  // 12213: "data"

    SIffChunk* mIffChunk = static_cast<SIffChunk*>(this->rawAreaData);
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MVER); // 12213: "mIffChunk->token == 'MVER'"
#if defined(WOWDECOMP_ASSERTIONS)
    const uint32_t adtVersion = *reinterpret_cast<const uint32_t*>(&mIffChunk->data);
    STORM_ASSERT(adtVersion == 0x0012);
#endif

    auto* headerChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&mIffChunk->data) + mIffChunk->size);
    mIffChunk = headerChunk;
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MHDR); // 12213: "mIffChunk->token == 'MHDR'"
    uint8_t* header = reinterpret_cast<uint8_t*>(&headerChunk->data);
    this->header = reinterpret_cast<SMAreaHeader*>(header);
    mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mcin);
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MCIN); // 12213: "mIffChunk->token == 'MCIN'"
    this->chunkInfo = reinterpret_cast<SMChunkInfo*>(&mIffChunk->data);
    mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mtex);
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MTEX); // 12213: "mIffChunk->token == 'MTEX'"
    char* textureNames = reinterpret_cast<char*>(&mIffChunk->data);
    mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mddf);
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MDDF); // 12213: "mIffChunk->token == 'MDDF'"
    this->doodadDef = reinterpret_cast<SMDoodadDef*>(&mIffChunk->data);
    mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->modf);
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MODF); // 12213: "mIffChunk->token == 'MODF'"
    this->mapObjDef = reinterpret_cast<SMMapObjDef*>(&mIffChunk->data);
    mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mmdx);
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MMDX); // 12213: "mIffChunk->token == 'MMDX'"
    this->m2FileNames = reinterpret_cast<char*>(&mIffChunk->data);
    mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mwmo);
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MWMO); // 12213: "mIffChunk->token == 'MWMO'"
    this->wmoFileNames = reinterpret_cast<char*>(&mIffChunk->data);
    mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mmid);
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MMID); // 12213: "mIffChunk->token == 'MMID'"
    this->modelFilenamesOffsets = reinterpret_cast<uint32_t*>(&mIffChunk->data);
    mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mwid);
    STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MWID); // 12213: "mIffChunk->token == 'MWID'"
    this->wmoFilenamesOffsets = reinterpret_cast<uint32_t*>(&mIffChunk->data);

    if (this->header->flags & SMAreaHeader::FLAGS::HAS_FLYING_BBOX) {
        mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mfbo);
        STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MFBO); // 12213: "mIffChunk->token == 'MFBO'"
        this->flyingBbox = reinterpret_cast<int16_t*>(&mIffChunk->data);
    }

    if (this->header->mh2o) {
        mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mh2o);
        STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MH2O); // 12213: "mIffChunk->token == 'MH2O'"
        if (mIffChunk->size) {
            void* mem = SMemAlloc(sizeof(Liquid::CAreaData), __FILE__, __LINE__, 0);
            Liquid::CAreaData* liquid = mem ? new (mem) Liquid::CAreaData(nullptr) : nullptr;
            this->liquid = liquid;
            liquid->SetData(&mIffChunk->data);
        }
    }

    if (this->header->mtxf) {
        mIffChunk = reinterpret_cast<SIffChunk*>(header + this->header->mtxf);
        STORM_ASSERT(mIffChunk->token == SIffChunk::TOKEN_MTXF); // 12213: "mIffChunk->token == 'MTXF'"
        this->textureFlags = reinterpret_cast<int32_t*>(&mIffChunk->data);
    }

    this->LoadTextures(textureNames, reinterpret_cast<SIffChunk*>(header + this->header->mtex)->size);

    this->doodadDefCount = reinterpret_cast<SIffChunk*>(header + this->header->mddf)->size / sizeof(SMDoodadDef);
    this->mapObjDefCount = reinterpret_cast<SIffChunk*>(header + this->header->modf)->size / sizeof(SMMapObjDef);
}

// VERIFY: ff270d7a auto
// OFFSET: 0x007D7020
void CMapArea::AsyncCallback(void* param) {
    CMapArea* area = static_cast<CMapArea*>(param);

    area->ProcessIffChunks();
    AsyncFileReadDestroyObject(area->asyncObject);
    area->asyncObject = nullptr;
    area->adtFile = nullptr;
}

// VERIFY: e0ce6011 manual
// OFFSET: 0x007D7050
CMapArea::CMapArea() {
    this->index.x = 0;
    this->index.y = 0;
    this->tileChunkIndex.x = 0;
    this->tileChunkIndex.y = 0;
    this->chunkLinkList.SetLinkOffset(offsetof(CMapBaseObjLink, refLink));
    this->adtFile = nullptr;
    this->asyncObject = nullptr;
    memset(this->chunkTable, 0, sizeof(this->chunkTable));
    this->rawAreaData = nullptr;
    this->rawAreaDataSize = 0;
    this->unused_008C = 0;
    this->doodadDef = nullptr;
    this->mapObjDef = nullptr;
    this->chunkInfo = nullptr;
    this->doodadDefCount = 0;
    this->mapObjDefCount = 0;
    this->m2FileNames = nullptr;
    this->wmoFileNames = nullptr;
    this->modelFilenamesOffsets = nullptr;
    this->wmoFilenamesOffsets = nullptr;
    this->flyingBbox = nullptr;
    this->textureFlags = nullptr;
    this->liquid = nullptr;
}

// VERIFY: 09d8cf56 auto
// OFFSET: 0x007D7150
void CMapArea::Load(const char* fileName) {
    CMap::SafeOpen(fileName, &this->adtFile);
    this->rawAreaDataSize = SFileGetFileSize(this->adtFile, nullptr);
    STORM_ASSERT(rawAreaDataSize > 0);
    STORM_ASSERT(rawAreaData == NULL);
    this->rawAreaData = CMapArea::AllocAsyncLoadBuffer(this->rawAreaDataSize);
    STORM_ASSERT(rawAreaData != NULL);
    this->asyncObject = AsyncFileReadAllocObject();
    STORM_ASSERT(asyncObject);
    this->asyncObject->file = this->adtFile;
    this->asyncObject->buffer = this->rawAreaData;
    this->asyncObject->size = this->rawAreaDataSize;
    this->asyncObject->userArg = this;
    this->asyncObject->userPostloadCallback = &CMapArea::AsyncCallback;
    AsyncFileReadObject(this->asyncObject, 0);
}

namespace {

}

// VERIFY: e54d69d6 manual
// OFFSET: [0x007D6E10, 0x007D7120]
CMapArea::~CMapArea() {
    STORM_ASSERT(adtFile == NULL);
    STORM_ASSERT(asyncObject == NULL);

    if (this->liquid) {
        SMemFree(this->liquid, __FILE__, __LINE__, 0);
        this->liquid = nullptr;
    }

    if (this->rawAreaData) {
        CMapArea::FreeAsyncLoadBuffer(this->rawAreaData, this->rawAreaDataSize);
    }

    this->unused_008C = 0;
    this->doodadDef = nullptr;
    this->mapObjDef = nullptr;
    this->chunkInfo = nullptr;
    this->doodadDefCount = 0;
    this->mapObjDefCount = 0;
    this->m2FileNames = nullptr;
    this->wmoFileNames = nullptr;
    this->modelFilenamesOffsets = nullptr;
    this->wmoFilenamesOffsets = nullptr;
}
