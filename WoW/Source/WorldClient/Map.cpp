#include "Map.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#if defined(_MSC_VER)
#include <cfloat>
#include <malloc.h>
#else
#include <alloca.h>
#endif
#include <cstring>
#include <cmath>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/Base/RCString.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxPool.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Os/Processor.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C34Matrix.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/WorldClient/Barrier.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/MapArea.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapChunkLiquid.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/MapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/WaterRipple.h"
#include "WoW/Source/WorldClient/World.h"
#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#endif
#include "WoW/Source/WorldClient/WorldView.h"
#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "WoW/Source/DB/Rec/TerrainTypeRec.h"

static const int32_t MAXALPHA = 127;
static const float FOOTPRINT_FADEOUT_RATE = 0.00016666666f;

static const float MD_RIVER_DEPTH_SCALE = 0.11111111f;

// STATIC: 0x00CF4938
TSGrowableArray<CGxVertexPC> CMap::debugVertexArray;

// STATIC: 0x00CF4948
TSGrowableArray<uint16_t> CMap::debugIndexArray;

// STATIC: 0x00CE04A8
CMapLight* CMap::s_mapLight;

// STATIC: 0x00ADF800
float CMap::s_liquidAlphaScale = 0.58333333f;

// STATIC: 0x00ADFBC4
int32_t s_mapId = -1;

// STATIC: 0x00ADFBCC
FVBBList CMap::s_vbbList;

// STATIC: 0x00AEED74
TSExplicitList<CMapRenderChunk, offsetof(CMapRenderChunk, m_renderChunkLink)> CMap::s_mapRenderChunkFreeList;

// STATIC: 0x00AEED80
TSExplicitList<CMapChunkBuf, offsetof(CMapChunkBuf, m_link)> CMap::s_chunkBufFreeList;

// STATIC: 0x00AEED8C
TSList<CMapArea, TSGetExplicitLink<CMapArea> > CMap::areaList = TSExplicitList<CMapArea, offsetof(CMapArea, lameAssLink)>();

// STATIC: 0x00AEEDA4
TSList<CMapChunk, TSGetExplicitLink<CMapChunk> > CMap::chunkList = TSExplicitList<CMapChunk, offsetof(CMapChunk, lameAssLink)>();

// STATIC: 0x00AEEDBC
TSList<CMapObjDefGroup, TSGetExplicitLink<CMapObjDefGroup> > CMap::mapObjDefGroupList = TSExplicitList<CMapObjDefGroup, offsetof(CMapObjDefGroup, lameAssLink)>();

// STATIC: 0x00AEEDC8
TSList<CMapEntity, TSGetExplicitLink<CMapEntity> > CMap::entityList = TSExplicitList<CMapEntity, offsetof(CMapEntity, lameAssLink)>();

// STATIC: 0x00AEEDD4
TSList<CMapLight, TSGetExplicitLink<CMapLight> > CMap::lightList = TSExplicitList<CMapLight, offsetof(CMapLight, lameAssLink)>();

// STATIC: 0x00ADFBEC
TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > CMap::areaLinkList = TSExplicitList<CMapBaseObjLink, offsetof(CMapBaseObjLink, refLink)>();

// STATIC: 0x00ADFC28
TSExplicitList<CMapRenderChunk, offsetof(CMapRenderChunk, m_renderChunkLink)> CMap::mapRenderChunkUpdateList;

// STATIC: 0x00CE049D
bool CMap::enableSpecularTerrain;

// STATIC: 0x00CE05D0
char CMap::wdtFilename[256];

// STATIC: 0x00CE06D0
char CMap::mapName[256];

// STATIC: 0x00CE07D0
char CMap::mapPath[256];

// STATIC: 0x00CDF7D0
float CMap::s_depthCoordTable0[256];

// STATIC: 0x00CDFBD0
float CMap::s_depthCoordTable1[256];

// STATIC: 0x00CDFFF8
CGxBuf* CMap::lowDetailIndexBuf;

// STATIC: 0x00CDFFFC
CGxPool* CMap::lowDetailIndexPool;

// STATIC: 0x00CE0000
CGxShader* CMap::pixelShader_TerrainSM;

// STATIC: 0x00CE0004
CGxShader* CMap::pixelShader_Terrain0_env;

// STATIC: 0x00CE0008
CGxShader* CMap::vertexShader_Terrain[128];

// STATIC: 0x00CE0208
CGxShader* CMap::pixelShader_Terrain3[96];

// STATIC: 0x00CE0388
CGxShader* CMap::pixelShader_Terrain2[32];

// STATIC: 0x00CE0408
CGxShader* CMap::pixelShader_Terrain1[32];

// STATIC: 0x00CE0488
CGxShader* CMap::pixelShader_Terrain0[3];

// STATIC: 0x00CE04A4
int32_t CMap::uniqueId;

// STATIC: 0x00CE04AC
int32_t CMap::oldSelectLightParm;

// STATIC: 0x00CE04C4
uint32_t CMap::s_queryTag;

// STATIC: 0x00CE04C8
uint32_t CMap::cCount;

// STATIC: 0x00CE08D0
CMapAreaMed* CMap::areaMedArray[MAP_AREA_COUNT];

// STATIC: 0x00CE48D0
CMapArea* CMap::m_areaTable[MAP_AREA_COUNT];

// STATIC: 0x00CE88D0
SMAreaInfo CMap::m_areaInfo[MAP_AREA_COUNT];

// STATIC: 0x00CF08F0
int32_t CMap::bActive;

// STATIC: 0x00CF08F4
int32_t CMap::bDungeon;

// STATIC: 0x00CF08F8
BOOL CMap::s_useSSE;

// STATIC: 0x00CF4928
TSGrowableArray<uint32_t> CMap::scCollideList;

// STATIC: 0x00D253A4
int32_t CMap::freeCounts[11];

// STATIC: 0x00D253D0
int32_t CMap::counts[11];

// STATIC: 0x00D253FC
uint32_t* CMap::lightHeap;

// STATIC: 0x00D25400
uint32_t* CMap::cacheLightHeap;

// STATIC: 0x00D25404
uint32_t* CMap::mapObjGroupHeap;

// STATIC: 0x00D25408
uint32_t* CMap::mapObjHeap;

// STATIC: 0x00D2540C
uint32_t* CMap::baseObjLinkHeap;

// STATIC: 0x00D25410
uint32_t* CMap::areaHeap;

// STATIC: 0x00D25414
uint32_t* CMap::areaMedHeap;

// STATIC: 0x00D25418
CMapAreaLowHeap* CMap::areaLowHeap;

// STATIC: 0x00D2541C
uint32_t* CMap::chunkHeap;

// STATIC: 0x00D25420
uint32_t* CMap::doodadDefHeap;

// STATIC: 0x00D25424
uint32_t* CMap::entityHeap;

// STATIC: 0x00CF4958
static uint32_t s_nextPlayerFootprint;

// STATIC: 0x00CF495C
static uint32_t s_nextFootprint;

// STATIC: 0x00ADFD04
static World::FacetData s_footprintFacets;

// STATIC: 0x00CF4960
static CMapFootprint s_footprints[144][4];

// STATIC: 0x00CFBE60
static TSGrowableArray<CMapFootprintTexture> s_footprintTextures;

// STATIC: 0x00D25428
uint32_t* CMap::mapObjDefGroupHeap;

// STATIC: 0x00D2542C
uint32_t* CMap::mapObjDefHeap;

// STATIC: 0x00D25430
uint32_t* CMap::chunkLiquidHeap;

// STATIC: 0x00ADFC10
TSList<CMapDoodadDef, TSGetExplicitLink<CMapDoodadDef> > CMap::doodadDefList = TSExplicitList<CMapDoodadDef, offsetof(CMapDoodadDef, doodadDefLink)>();

// STATIC: 0x00ADFC64
C3Vector CMap::s_subchunkCoords[5] = { C3Vector(0.0f, 0.0f, 0.0f), C3Vector(0.0f, -SMOLTILE_SIZE, 0.0f), C3Vector(-SMOLTILE_SIZE, -SMOLTILE_SIZE, 0.0f), C3Vector(-SMOLTILE_SIZE, 0.0f, 0.0f), C3Vector(-HALF_SMOLTILE_SIZE, -HALF_SMOLTILE_SIZE, 0.0f) };

// STATIC: 0x00A3FAF0
uint32_t CMap::s_holeMask[16] = { 0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000 };

// STATIC: 0x00A3FB30
int32_t CMap::s_fanIndices[8] = { 17, 0, 0, 1, 18, 17, 1, 18 };

// STATIC: 0x00A3FB50
int32_t CMap::s_subchunkIndices[8] = { 3, 0, 0, 1, 2, 3, 1, 2 };

// STATIC: 0x00A3FB88
uint16_t CMap::s_2bitSplatMask[8] = { 0x3, 0xC, 0x30, 0xC0, 0x300, 0xC00, 0x3000, 0xC000 };

// STATIC: 0x00A3FB98
uint32_t CMap::s_2bitSplatShft[8] = { 0, 2, 4, 6, 8, 10, 12, 14 };

// STATIC: 0x00D25434
TSHashTable<CMapObjDef, HASHKEY_NONE> CMap::mapObjDefHash;

// STATIC: 0x00CE0498
int32_t CMap::enableChunkBatching;

// STATIC: 0x00ADFBB4
const DepthCoordTable* const CMap::s_depthCoordTables[DEPTH_TABLE_CNT] = { &CMap::s_depthCoordTable0, &CMap::s_depthCoordTable1 };

// STATIC: 0x00AEEDB0
TSList<CChunkLiquid, TSGetExplicitLink<CChunkLiquid> > CMap::chunkLiquidList = TSExplicitList<CChunkLiquid, offsetof(CChunkLiquid, link)>();

// STATIC: 0x00ADFC34
TSList<CChunkLiquid, TSGetExplicitLink<CChunkLiquid> > CMap::mapChunkLiquidUpdateList = TSExplicitList<CChunkLiquid, offsetof(CChunkLiquid, updateLink)>();

// STATIC: 0x00CF0900
CMapLowDetail CMap::s_lowDetail;

// STATIC: 0x00CF08D0
SMMapHeader CMap::header;

// STATIC: 0x00CE04CC
uint32_t CMap::version;

// STATIC: 0x00ADFBC8
int32_t CMap::bPreload = 1;

// STATIC: 0x00CE0494
BOOL CMap::s_isStreamingMode;

// STATIC: 0x00CE049C
bool CMap::s_enableTriangleStrips;

// STATIC: 0x00CE04A0
bool CMap::enableSpecular;

// STATIC: 0x00CE04A1
bool CMap::enablePixelShaders;

// STATIC: 0x00CE04A2
bool CMap::enableVertexShaders;

// STATIC: 0x00CE049E
bool CMap::gTerrainPixelShadersValid;

// STATIC: 0x00CE049F
bool CMap::enableTerrainShaderVertex;

// STATIC: 0x00CE04A3
HASHKEY_NONE CMap::s_mapObjDefHashKey;

// STATIC: 0x00ADFBF8
TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > CMap::doodadDefLinkList = TSExplicitList<CMapBaseObjLink, offsetof(CMapBaseObjLink, refLink)>();

// STATIC: 0x00ADFC04
TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > CMap::mapObjDefLinkList = TSExplicitList<CMapBaseObjLink, offsetof(CMapBaseObjLink, refLink)>();

// STATIC: 0x00AF16CC
TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > CMap::s_globalLightList = TSExplicitList<CMapBaseObjLink, offsetof(CMapBaseObjLink, refLink)>();

// STATIC: 0x00ADFC1C
TSList<CMapChunk, TSGetExplicitLink<CMapChunk> > CMap::mapChunkUpdateList = TSExplicitList<CMapChunk, offsetof(CMapChunk, sortListLink)>();

// STATIC: 0x00D2545C
TSHashTable<CMapDoodadDef, HASHKEY_DWORD> CMap::doodadDefHash;

// STATIC: 0x00AEEDE0
TSExplicitList<CDestructibleProxy, offsetof(CDestructibleProxy, m_link)> CMap::destructibleProxies;

// STATIC: 0x00CE04BC
int32_t CMap::mapGetFacetsCount;

// STATIC: 0x00CE04C0
int32_t CMap::bspRecurseCount;

// STATIC: 0x00ADFC40
TSList<CDetailDoodadInst, TSGetExplicitLink<CDetailDoodadInst> > CMap::mapDetailDoodadUpdateList = TSExplicitList<CDetailDoodadInst, offsetof(CDetailDoodadInst, link)>();

// STATIC: 0x00CD7768
WOWGUID s_lastCollisionGUID;

// VERIFY: 738eb1a4 manual
// OFFSET: 0x0079B440
CMapArea* CMap::GetLoadedArea(int32_t areaX, int32_t areaY) {
    CMapArea* area = CMap::GetArea(areaX, areaY);

    if (area && area->asyncObject) {
        return nullptr;
    }

    return area;
}

// VERIFY: ef54a4a5 auto
// OFFSET: 0x0079B870
const DepthCoordTable* CMap::GetDepthCoordTable(uint32_t liquidType) {
    if (!liquidType) {
        return nullptr;
    }

    LiquidTypeRec* liquidTypeRec = g_liquidTypeDB.GetRecord(liquidType);

    if (!liquidTypeRec) {
        return nullptr;
    }

    LiquidMaterialRec* materialRec = g_liquidMaterialDB.GetRecord(liquidTypeRec->m_materialID);

    if (!materialRec || (materialRec->m_lvf != LIQUID_VERTEX_HEIGHT_DEPTH && materialRec->m_lvf != LIQUID_VERTEX_DEPTH_ONLY)) {
        return nullptr;
    }

    STORM_ASSERT(liquidTypeRec->m_int[0]<DEPTH_TABLE_CNT);
    return CMap::s_depthCoordTables[liquidTypeRec->m_int[0]];
}

// VERIFY: e651a57d manual
// OFFSET: 0x0079E5C0
CGxShader* CMap::GetTerrainPixelShader(int32_t bigAlpha, int32_t layers, int32_t shadowMode, int32_t specular, int32_t unlitLayers) {
    const int32_t layerIndex = layers - 1;
    STORM_ASSERT(static_cast<uint32_t>(layerIndex) < 4); // 12213: "layers < 4"

    switch (shadowMode) {
        case 0:
            return CMap::pixelShader_Terrain1[16 * unlitLayers + 8 * bigAlpha + 2 * layerIndex + specular];

        case 1:
            if (g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Pixel] == GxShPS_ps_2_0 || g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Pixel] == GxShPS_arbfp1) {
                return CMap::pixelShader_Terrain2[16 * unlitLayers + 8 * bigAlpha + 2 * layerIndex + specular];
            }

            return CMap::pixelShader_Terrain3[48 * unlitLayers + 24 * bigAlpha + 2 * layerIndex + specular];

        case 2:
        case 3:
            return CMap::pixelShader_Terrain3[48 * unlitLayers - 8 + 24 * bigAlpha + 8 * shadowMode + 2 * layerIndex + specular];

        default:
            return nullptr;
    }
}

// VERIFY: 2fffff6e manual
// OFFSET: 0x0079E730
void CMap::ClearChunkDetailDoodads() {
    for (CMapChunk* chunk = CMap::chunkList.Head(); chunk; chunk = CMap::chunkList.Next(chunk)) {
        if (chunk->detailDoodadInst) {
            CDetailDoodad::FreeInst(chunk->detailDoodadInst);
            chunk->detailDoodadInst = nullptr;
        }
    }
}

// VERIFY: 77579752 manual
// OFFSET: 0x0079E780
void CMap::ClearAllRenderChunks() {
    for (CMapChunk* chunk = CMap::chunkList.Head(); chunk; chunk = CMap::chunkList.Next(chunk)) {
        if (chunk->m_renderChunk) {
            chunk->m_renderChunk->FreeBuf();
        }
    }
}

// VERIFY: 9b396a3d manual
// OFFSET: 0x0079EFF0
void CDestructibleProxy::FindOrCreate(CDestructibleProxy* proxy) {
    if (!proxy->m_uniqueId) {
        CMap::destructibleProxies.LinkToHead(proxy);
        return;
    }

    for (CDestructibleProxy* node = CMap::destructibleProxies.Head(); !CMap::destructibleProxies.IsEnd(node); node = CMap::destructibleProxies.RawNext(node)) {
        if (node->m_uniqueId == proxy->m_uniqueId) {
            return;
        }
    }

    CDestructibleProxy* created = CMap::destructibleProxies.NewNode(TSLIST_LINK_BEFORE, 0, 0);
    created->unused_0000 = proxy->unused_0000;
    created->m_sphere = proxy->m_sphere;
    created->m_uniqueId = proxy->m_uniqueId;
    CMap::destructibleProxies.LinkToHead(created);
}

// VERIFY: ee012d34 manual
// OFFSET: 0x0079F210
void CDestructibleProxy::FreeMatching(CDestructibleProxy* proxy) {
    CDestructibleProxy* next;

    for (CDestructibleProxy* node = CMap::destructibleProxies.Head(); node; node = next) {
        next = CMap::destructibleProxies.Next(node);

        if (proxy == node || (proxy->m_uniqueId && node->m_uniqueId == proxy->m_uniqueId)) {
            CMap::destructibleProxies.UnlinkNode(node);

            if (proxy != node) {
                CMap::destructibleProxies.DeleteNode(node);
            }
        }
    }
}

// VERIFY: e85ab889 manual
// OFFSET: 0x0079F320
void CMap::Destroy() {
    if (CMap::bActive) {
        CMap::Unload();
    }

    STORM_ASSERT(areaList.Head() == nullptr); // 12213: "areaList.Head() == __null"
#if defined(WOWDECOMP_ASSERTIONS)
    for (const CMapAreaMed* areaMed : areaMedArray) {
        STORM_ASSERT(areaMed == nullptr); // 12213: "areaMedList.Head() == __null"
    }
#endif
    STORM_ASSERT(chunkList.Head() == nullptr); // 12213: "chunkList.Head() == __null"
    STORM_ASSERT(entityList.Head() == nullptr); // 12213: "entityList.Head() == __null"
    STORM_ASSERT(mapObjDefHash.Head() == nullptr); // 12213: "mapObjDefHash.Head() == __null"
    STORM_ASSERT(mapObjDefGroupList.Head() == nullptr); // 12213: "mapObjDefGroupList.Head() == __null"
    STORM_ASSERT(doodadDefHash.Head() == nullptr); // 12213: "doodadDefHash.Head() == __null"
    STORM_ASSERT(chunkLiquidList.Head() == nullptr); // 12213: "chunkLiquidList.Head() == __null"
    STORM_ASSERT(areaLinkList.Head() == nullptr); // 12213: "areaLinkList.Head() == __null"
    STORM_ASSERT(doodadDefLinkList.Head() == nullptr); // 12213: "doodadDefLinkList.Head() == __null"
    STORM_ASSERT(mapObjDefLinkList.Head() == nullptr); // 12213: "mapObjDefLinkList.Head() == __null"
    STORM_ASSERT(destructibleProxies.Head() == nullptr); // 12213: "destructibleProxies.Head() == __null"

    WaterRipple::Destroy();
    CMapObj::Destroy();
    CMapChunk::Destroy();
    CMapArea::Destroy();
    CDetailDoodad::Destroy();
    CMap::FootprintDestroy();

    for (uint32_t i = 0; i < sizeof(CMap::vertexShader_Terrain) / sizeof(CMap::vertexShader_Terrain[0]); i++) {
        if (CMap::vertexShader_Terrain[i]) {
            g_theGxDevicePtr->ShaderDestroy(CMap::vertexShader_Terrain[i]);
        }
    }

    for (uint32_t i = 0; i < sizeof(CMap::pixelShader_Terrain0) / sizeof(CMap::pixelShader_Terrain0[0]); i++) {
        if (CMap::pixelShader_Terrain0[i]) {
            g_theGxDevicePtr->ShaderDestroy(CMap::pixelShader_Terrain0[i]);
        }
    }

    if (CMap::pixelShader_Terrain0_env) {
        g_theGxDevicePtr->ShaderDestroy(CMap::pixelShader_Terrain0_env);
    }

    for (uint32_t i = 0; i < sizeof(CMap::pixelShader_Terrain1) / sizeof(CMap::pixelShader_Terrain1[0]); i++) {
        if (CMap::pixelShader_Terrain1[i]) {
            g_theGxDevicePtr->ShaderDestroy(CMap::pixelShader_Terrain1[i]);
        }
    }

    for (uint32_t i = 0; i < sizeof(CMap::pixelShader_Terrain2) / sizeof(CMap::pixelShader_Terrain2[0]); i++) {
        if (CMap::pixelShader_Terrain2[i]) {
            g_theGxDevicePtr->ShaderDestroy(CMap::pixelShader_Terrain2[i]);
        }
    }

    for (uint32_t i = 0; i < sizeof(CMap::pixelShader_Terrain3) / sizeof(CMap::pixelShader_Terrain3[0]); i++) {
        if (CMap::pixelShader_Terrain3[i]) {
            g_theGxDevicePtr->ShaderDestroy(CMap::pixelShader_Terrain3[i]);
        }
    }

    if (CMap::pixelShader_TerrainSM) {
        g_theGxDevicePtr->ShaderDestroy(CMap::pixelShader_TerrainSM);
    }

    CMap::pixelShader_TerrainSM = nullptr;

    CGxBuf* indexBuf = CMap::lowDetailIndexBuf;

    if (indexBuf && indexBuf != g_theGxDevicePtr->BufStream(indexBuf->m_pool->m_target, 0, 0)) {
        g_theGxDevicePtr->BufDestroy(indexBuf);
    }

    if (CMap::lowDetailIndexPool) {
        g_theGxDevicePtr->PoolDestroy(CMap::lowDetailIndexPool);
    }

    CMap::s_vbbList.Destroy();

    if (CMap::lightHeap) {
        SMemFree(CMap::lightHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::cacheLightHeap) {
        SMemFree(CMap::cacheLightHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::mapObjGroupHeap) {
        SMemFree(CMap::mapObjGroupHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::mapObjHeap) {
        SMemFree(CMap::mapObjHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::baseObjLinkHeap) {
        SMemFree(CMap::baseObjLinkHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::areaHeap) {
        SMemFree(CMap::areaHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::areaMedHeap) {
        SMemFree(CMap::areaMedHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::areaLowHeap) {
        SMemFree(CMap::areaLowHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::chunkHeap) {
        SMemFree(CMap::chunkHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::doodadDefHeap) {
        SMemFree(CMap::doodadDefHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::entityHeap) {
        SMemFree(CMap::entityHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::mapObjDefGroupHeap) {
        SMemFree(CMap::mapObjDefGroupHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::mapObjDefHeap) {
        SMemFree(CMap::mapObjDefHeap, "delete", SLOG_FUNCTION, 0);
    }

    if (CMap::chunkLiquidHeap) {
        SMemFree(CMap::chunkLiquidHeap, "delete", SLOG_FUNCTION, 0);
    }

    CMap::s_mapRenderChunkFreeList.Clear();
    CMap::s_chunkBufFreeList.Clear();
}

// VERIFY: f42871fd manual
// OFFSET: 0x0079E3C0
void CMap::InitializeLiquidTables() {
    float scale = 1.0f / (255.0f * CMap::s_liquidAlphaScale);

    for (uint32_t i = 0; i < sizeof(CMap::s_depthCoordTable1) / sizeof(CMap::s_depthCoordTable1[0]); i++) {
        float alpha = static_cast<float>(i) * CMap::s_liquidAlphaScale * scale;
        CMap::s_depthCoordTable1[i] = alpha >= 1.0f ? 1.0f : alpha;

        float depth = static_cast<float>(i) * MD_RIVER_DEPTH_SCALE;
        CMap::s_depthCoordTable0[i] = depth <= 4.6666665f ? depth * 0.21428572f : 1.0f;
    }

    WaterRipple::Initialize();
    Liquid::CreateProceduralTextures();
}

// VERIFY: cd6270d0 manual
// OFFSET: 0x0079E4F0
void CMap::InitializePCFShaders() {
    for (uint32_t i = 0; i < sizeof(CMap::pixelShader_Terrain2) / sizeof(CMap::pixelShader_Terrain2[0]); i++) {
        if (CMap::pixelShader_Terrain2[i]) {
            g_theGxDevicePtr->ShaderDestroy(CMap::pixelShader_Terrain2[i]);
        }
    }

    for (uint32_t i = 0; i < sizeof(CMap::pixelShader_Terrain3) / sizeof(CMap::pixelShader_Terrain3[0]); i++) {
        if (CMap::pixelShader_Terrain3[i]) {
            g_theGxDevicePtr->ShaderDestroy(CMap::pixelShader_Terrain3[i]);
        }
    }

    g_theGxDevicePtr->ShaderCreate(CMap::pixelShader_Terrain2, GxSh_Pixel, "Shaders\\Pixel", CShaderEffect::s_usePcfFiltering ? "Terrain2_pcf" : "Terrain2", sizeof(CMap::pixelShader_Terrain2) / sizeof(CMap::pixelShader_Terrain2[0]));
    g_theGxDevicePtr->ShaderCreate(CMap::pixelShader_Terrain3, GxSh_Pixel, "Shaders\\Pixel", CShaderEffect::s_usePcfFiltering ? "Terrain3_pcf" : "Terrain3", sizeof(CMap::pixelShader_Terrain3) / sizeof(CMap::pixelShader_Terrain3[0]));
}

// VERIFY: 98a7e674 manual
// OFFSET: 0x0079E7C0
void CMap::Initialize() {
    CMapArea::Initialize();
    CMapChunk::Initialize();
    CMapObj::Initialize();
    CMapObjGroup::Initialize();
    CDetailDoodad::Initialize();
    CMap::FootprintInitialize();

    memset(CMap::counts, 0, sizeof(CMap::counts));
    memset(CMap::freeCounts, 0, sizeof(CMap::freeCounts));
    memset(CMap::areaMedArray, 0, sizeof(CMap::areaMedArray));
    memset(CMap::m_areaTable, 0, sizeof(CMap::m_areaTable));

    for (uint32_t i = 0; i < sizeof(CMap::m_areaInfo) / sizeof(CMap::m_areaInfo[0]); i++) {
        CMap::m_areaInfo[i].flags = 0;
    }

    CMap::scCollideList.SetCount(CMap::COLLIDE_LIST_SIZE);

    CMap::cCount = 0;
    CMap::s_queryTag = 0;
    CMap::uniqueId = -2;
    s_mapId = -1;
    CMap::bDungeon = 0;
    CMap::bActive = 0;
    CMap::oldSelectLightParm = 0;

    CMap::InitializeLiquidTables();

    memset(CMap::vertexShader_Terrain, 0, sizeof(CMap::vertexShader_Terrain));

    for (uint32_t i = 0; i < sizeof(CMap::pixelShader_Terrain0) / sizeof(CMap::pixelShader_Terrain0[0]); i++) {
        CMap::pixelShader_Terrain0[i] = nullptr;
    }

    CMap::pixelShader_Terrain0_env = nullptr;

    for (uint32_t i = 0; i < sizeof(CMap::pixelShader_Terrain1) / sizeof(CMap::pixelShader_Terrain1[0]); i++) {
        CMap::pixelShader_Terrain1[i] = nullptr;
    }

    CMap::InitializePCFShaders();
    CMap::pixelShader_TerrainSM = nullptr;

    g_theGxDevicePtr->ShaderCreate(CMap::vertexShader_Terrain, GxSh_Vertex, "Shaders\\Vertex", "Terrain", 128);
    g_theGxDevicePtr->ShaderCreate(CMap::pixelShader_Terrain0, GxSh_Pixel, "Shaders\\Pixel", "Terrain0", 3);
    g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain0_env, GxSh_Pixel, "Shaders\\Pixel", "Terrain0_env", 1);

    switch (g_theGxDevicePtr->Caps().m_shaderTargets[GxSh_Pixel]) {
        case GxShPS_ps_1_1: {
            g_theGxDevicePtr->ShaderCreate(CMap::pixelShader_Terrain1, GxSh_Pixel, "Shaders\\Pixel", "Terrain1", 6);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[8], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w", 6);
            break;
        }

        case GxShPS_ps_1_4: {
            g_theGxDevicePtr->ShaderCreate(CMap::pixelShader_Terrain1, GxSh_Pixel, "Shaders\\Pixel", "Terrain1", 8);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[8], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w_1", 1);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[9], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w_1", 1);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[10], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w_2", 1);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[11], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w_2", 1);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[12], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w_3", 1);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[13], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w_3", 1);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[14], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w_4", 1);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[15], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w_4", 1);
            break;
        }

        case GxShPS_nvts:
        case GxShPS_nvts2:
        case GxShPS_nvts3: {
            g_theGxDevicePtr->ShaderCreate(CMap::pixelShader_Terrain1, GxSh_Pixel, "Shaders\\Pixel", "Terrain1", 4);
            g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_Terrain1[8], GxSh_Pixel, "Shaders\\Pixel", "Terrain1w", 4);
            break;
        }

        default: {
            g_theGxDevicePtr->ShaderCreate(CMap::pixelShader_Terrain1, GxSh_Pixel, "Shaders\\Pixel", "Terrain1", 32);
            break;
        }
    }

    g_theGxDevicePtr->ShaderCreate(&CMap::pixelShader_TerrainSM, GxSh_Pixel, "Shaders\\Pixel", "TerrainSM", 1);

    CMap::lowDetailIndexPool = g_theGxDevicePtr->PoolCreate(GxPoolTarget_Index, GxPoolUsage_Dynamic, 0x1800, static_cast<EGxPoolHintBits>(0), "CMap::lowDetailIndexPool");
    CMap::lowDetailIndexBuf = GxBufCreate(CMap::lowDetailIndexPool, sizeof(uint16_t), 0xC00, 0);
    CMap::s_vbbList.Initialize(GxPoolTarget_Vertex, GxPoolUsage_Dynamic, 16, 0x221, 24);

    CMap::lightHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapLight), 128, "WLIGHT", true));
    CMap::cacheLightHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapCacheLight), 256, "WCACHELIGHT", true));
    CMap::mapObjGroupHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapObjGroup), 128, "WMAPOBJGROUP", true));
    CMap::mapObjHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapObj), 32, "WMAPOBJ", true));
    CMap::baseObjLinkHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapBaseObjLink), 10000, "WBASEOBJLINK", true));
    CMap::areaHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapArea), 16, "WAREA", true));
    CMap::areaMedHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapAreaMed), 16, "WAREAMED", true));
    CMap::areaLowHeap = new (__FILE__, __LINE__) CMapAreaLowHeap{ ObjectAllocAddHeap(sizeof(CMapAreaLow), 16, "WAREALOW", true) };
    CMap::chunkHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapChunk), 256, "WCHUNK", true));
    CMap::doodadDefHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapDoodadDef), 5000, "WDOODADDEF", true));
    CMap::entityHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapEntity), 128, "WENTITY", true));
    CMap::mapObjDefGroupHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapObjDefGroup), 128, "WMAPOBJDEFGROUP", true));
    CMap::mapObjDefHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapObjDef), 64, "WMAPOBJDEF", true));
    CMap::chunkLiquidHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CChunkLiquid), 64, "WCHUNKLIQUID", true));

    int32_t vendor;

    if (OsGetProcessorFeaturesEx(vendor) & OS_PROCESSOR_FEATURE_SSE) {
        CMap::s_useSSE = 1;
    }
}

// INLINED
CMapFootprintTexture::CMapFootprintTexture() {
    this->m_texture = nullptr;
    this->m_vertexCount = 0;
}

// VERIFY: fa585208 manual
// OFFSET: 0x0079F860
void CMap::FootprintDestroy() {
    for (uint32_t i = 0; i < 144; i++) {
        for (uint32_t j = 0; j < 4; j++) {
            s_footprints[i][j].m_link.Unlink();
        }
    }

    for (uint32_t i = 0; i < s_footprintTextures.Count(); i++) {
        if (s_footprintTextures[i].m_texture) {
            HandleClose(reinterpret_cast<HOBJECT>(s_footprintTextures[i].m_texture));
        }
    }
}

// VERIFY: 3f19b093 manual
// OFFSET: 0x0079FA10
void CMap::ClearAllFootprints() {
    for (uint32_t i = 0; i < 144; i++) {
        for (uint32_t j = 0; j < 4; j++) {
            s_footprints[i][j].m_vertices.SetCount(0);
            s_footprints[i][j].m_link.Unlink();
        }
    }
}

// VERIFY: bc21f929 manual
// OFFSET: 0x007A03C0
void CMap::FootprintInitialize() {
    CStatus status;

    s_nextFootprint = 64;
    s_nextPlayerFootprint = 0;
    s_footprintTextures.SetCount(g_footprintTexturesDB.GetMaxID() + 1);

    int32_t index = g_footprintTexturesDB.GetNumRecords();

    while (index) {
        index--;

        FootprintTexturesRec* record = (index < 0 || index >= g_footprintTexturesDB.GetNumRecords()) ? nullptr : &g_footprintTexturesDB.m_records[index];
        CMapFootprintTexture* footprint = &s_footprintTextures[record->m_id];

        if (!footprint->m_texture) {
            footprint->m_texture = TextureCreate(record->m_footstepFilename, CGxTexFlags(), &status, 1);
        }
    }
}


// VERIFY: 7ce5c762 manual
// OFFSET: 0x0079E4B0
CGxShader* CMap::GetPixelShader(bool bigAlpha, bool baseLayer, bool specular) {
    if (!bigAlpha) {
        return CMap::pixelShader_Terrain0[0];
    }

    if (!baseLayer) {
        return CMap::pixelShader_Terrain0[2];
    }

    if (specular) {
        return CMap::pixelShader_Terrain0_env;
    }

    return CMap::pixelShader_Terrain0[1];
}

// VERIFY: 70d4ac15 manual
// OFFSET: 0x007A06A0
bool CMap::QueryShadow(C3Vector* pos) {
    float y = -(pos->y - HALF_WORLD_SIZE);
    float x = -(pos->x - HALF_WORLD_SIZE);

    if (y < 0.0f || x < 0.0f || y >= 34133.332f || x >= 34133.332f) {
        return false;
    }

    int32_t cellX = CMath::fint_(y * OO_COORD_TO_CHUNK - 0.5f);
    int32_t cellY = CMath::fint_(x * OO_COORD_TO_CHUNK - 0.5f);
    CMapArea* area = CMap::GetLoadedArea((cellX >> 4) & MAP_AREA_INDEX_MASK, (cellY >> 4) & MAP_AREA_INDEX_MASK);

    if (!area) {
        return false;
    }

    CMapChunk* chunk = area->GetChunk(cellX, cellY);

    if (!chunk || !chunk->shadowMap) {
        return false;
    }

    int32_t shadowX = CMath::fint_(y * OO_COORD_TO_SHADOW - 0.5f) & 0x3F;
    int32_t shadowY = CMath::fint_(x * OO_COORD_TO_SHADOW - 0.5f) & 0x3F;
    uint8_t mamp = area->header->mampValue;
    int32_t bitX = shadowX >> mamp;

    return (chunk->shadowMap[(bitX >> 3) + (shadowY >> mamp) * (8 >> mamp)] & (1 << (bitX & 7))) != 0;
}

// VERIFY: cdb37c44 manual
// OFFSET: 0x007A0820
bool CMap::QueryLiquidTerrain(const C3Vector* pos, int32_t* liquidType, float* height, int32_t checkGround) {
    float cellYf = -(pos->y - HALF_WORLD_SIZE) * OO_COORD_TO_SUBCHUNK;
    float cellXf = OO_COORD_TO_SUBCHUNK * -(pos->x - HALF_WORLD_SIZE);
    int32_t cellX = CMath::fint_(cellYf - 0.5f);
    int32_t cellY = CMath::fint_(cellXf - 0.5f);

    CMapArea* area = CMap::GetAreaForCell(cellX, cellY);

    if (!area || area->asyncObject) {
        return false;
    }

    CMapChunk* chunk = area->GetChunkForCell(cellX, cellY);

    if (!chunk) {
        return false;
    }

    C2iVector tile;
    tile.x = cellX & MAP_CELL_INDEX_MASK;
    tile.y = cellY & MAP_CELL_INDEX_MASK;

    C2Vector frac(cellYf - cellX, cellXf - cellY);

    for (CChunkLiquid* liquid = chunk->liquidsList.Head(); liquid; liquid = chunk->liquidsList.Next(liquid)) {
        if (liquid->TileExists(tile.x, tile.y) && liquid->GetHeight(frac, tile, *height) && *height + 0.01f > pos->z) {
            if (!checkGround) {
                *liquidType = liquid->type;
                return true;
            }

            float ground = -10000.0f;
            CMap::GetHeightTerrain(chunk, *const_cast<C3Vector*>(pos), cellX, cellY, &ground);

            if (pos->z + 0.01f > ground) {
                *liquidType = liquid->type;
                return true;
            }
        }
    }

    return false;
}

// VERIFY: c7588881 manual
// OFFSET: 0x007A09D0
bool CMap::QueryLiquidStatusMapObjsExt(C3Vector* pos, int32_t* liquidType, float* height) {
    for (CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head(); mapObjDef; mapObjDef = CMap::mapObjDefHash.m_fulllist.Next(mapObjDef)) {
        if (mapObjDef->flags & MAPOBJ_FLAG_NO_HITTEST) {
            continue;
        }

        const CAaBox& box = mapObjDef->bbox;

        if (box.b.x > pos->x || box.b.y > pos->y || box.b.z > pos->z || box.t.x < pos->x || box.t.y < pos->y || box.t.z < pos->z) {
            continue;
        }

        C3Vector local = *pos * mapObjDef->invMat;
        CMapObj* mapObj = mapObjDef->mapObj;

        if (mapObj->ContainsPointInBounds(local) && mapObj->QueryLiquidStatus(CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x2000, local, liquidType, height)) {
            C3Vector level(local.x, local.y, *height);
            level *= mapObjDef->mat;
            *height = level.z;
            return true;
        }
    }

    return false;
}

// VERIFY: 7c5ab3e1 auto
// OFFSET: 0x007A0B00
bool CMap::QueryLiquidStatus(C3Vector* pos, int32_t* liquidType, float* height, int32_t* unknown4, int32_t checkGround) {
    *unknown4 = 0;

    if (CMap::QueryLiquidStatusMapObjsExt(pos, liquidType, height)) {
        return true;
    }

    return CMap::QueryLiquidTerrain(pos, liquidType, height, checkGround);
}




// VERIFY: de8ab0e3 manual
// OFFSET: 0x007AD3B0
bool CMap::GetHeightTerrain(CMapChunk* chunk, C3Vector& pos, int32_t cellX, int32_t cellY, float* outHeight) {
    int32_t col = cellX & MAP_CELL_INDEX_MASK;
    int32_t row = cellY & MAP_CELL_INDEX_MASK;

    if (chunk->header->holes & CMap::s_holeMask[4 * (row >> 1) + (col >> 1)]) {
        return false;
    }

    float originX = row * -SMOLTILE_SIZE;
    float originY = -SMOLTILE_SIZE * col;

    float dx = pos.x - chunk->topLeftCoords.x;
    float dy = pos.y - chunk->topLeftCoords.y;

    int32_t fan = 0;

    if (((originX + CMap::s_subchunkCoords[2].x) - (originX + CMap::s_subchunkCoords[0].x)) * ((originY + CMap::s_subchunkCoords[2].y) - dy) - ((originY + CMap::s_subchunkCoords[2].y) - (originY + CMap::s_subchunkCoords[0].y)) * ((originX + CMap::s_subchunkCoords[2].x) - dx) <= 0.0f) {
        fan = 1;
    }

    if (((originX + CMap::s_subchunkCoords[3].x) - (originX + CMap::s_subchunkCoords[1].x)) * ((originY + CMap::s_subchunkCoords[3].y) - dy) - ((originY + CMap::s_subchunkCoords[3].y) - (originY + CMap::s_subchunkCoords[1].y)) * ((originX + CMap::s_subchunkCoords[3].x) - dx) <= 0.0f) {
        fan += 2;
    }

    float* height = &chunk->height[TERRAIN_CHUNK_VERTEX_ROW_STRIDE * row + col];

    C3Vector a(originX + CMap::s_subchunkCoords[CMap::s_subchunkIndices[2 * fan]].x, originY + CMap::s_subchunkCoords[CMap::s_subchunkIndices[2 * fan]].y, height[CMap::s_fanIndices[2 * fan]]);
    C3Vector b(originX + CMap::s_subchunkCoords[CMap::s_subchunkIndices[2 * fan + 1]].x, originY + CMap::s_subchunkCoords[CMap::s_subchunkIndices[2 * fan + 1]].y, height[CMap::s_fanIndices[2 * fan + 1]]);
    C3Vector c(originX + CMap::s_subchunkCoords[4].x, originY + CMap::s_subchunkCoords[4].y, height[9]);

    if (CMap::s_useSSE) {
        float ax = a.x - c.x;
        float ay = a.y - c.y;
        float az = a.z - c.z;
        float bx = b.x - c.x;
        float by = b.y - c.y;
        float bz = b.z - c.z;

        float nx = bz * ay - az * by;
        float ny = az * bx - bz * ax;
        float nz = ax * by - ay * bx;

        float scale = 1.0f / sqrtf(ny * ny + nz * nz + 0.0f * 0.0f + nx * nx);

        *outHeight = chunk->topLeftCoords.z - (ny * scale * dy + nx * scale * dx - (c.z * (nz * scale) + c.y * (ny * scale) + c.x * (nx * scale))) / (nz * scale);

        return true;
    }

    C4Plane plane;
    plane.From3Pos(c, a, b);

    *outHeight = chunk->topLeftCoords.z - (plane.n.y * dy + plane.n.x * dx + plane.d) / plane.n.z;

    return true;
}

// VERIFY: 468f4c9b manual
// OFFSET: 0x007B4090
void CMapObjDefGroup::UpdateLights() {
    for (CMapBaseObjLink* link = this->doodadDefLinkList.Head(); link; link = this->doodadDefLinkList.Next(link)) {
        link->owner->flags = static_cast<MapObjFlag>(link->owner->flags | MAPOBJ_FLAG_UNPLACED);
    }

    for (CMapBaseObjLink* link = this->entityLinkList.Head(); link; link = this->entityLinkList.Next(link)) {
        link->owner->flags = static_cast<MapObjFlag>(link->owner->flags | MAPOBJ_FLAG_UNPLACED);
    }
}

// VERIFY: 7a5c5c66 manual
// OFFSET: 0x007B47F0
static int32_t CompareAreaEntries(const void* a, const void* b) {
    const CMapAreaEntry* entryA = static_cast<const CMapAreaEntry*>(a);
    const CMapAreaEntry* entryB = static_cast<const CMapAreaEntry*>(b);

    if (entryB->m_dist > entryA->m_dist) {
        return -1;
    }

    return entryB->m_dist < entryA->m_dist;
}

// VERIFY: 9faa97d5 manual
// OFFSET: 0x007B4960
CMapArea* CMap::GetAreaAtPosition(const C2Vector* pos) {
    float tx = -(pos->y - HALF_WORLD_SIZE);
    float ty = -(pos->x - HALF_WORLD_SIZE);
    // 12213: "tx > 0.0f && tx < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(tx > 0.0f && tx < 2.0f * HALF_WORLD_SIZE);
    // 12213: "ty > 0.0f && ty < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(ty > 0.0f && ty < 2.0f * HALF_WORLD_SIZE);

    return CMap::GetArea(CMath::fint_(tx * 0.001875f - 0.5f), CMath::fint_(ty * 0.001875f - 0.5f));
}

// VERIFY: 8231832c manual
// OFFSET: 0x007B49C0
CMapChunk* CMap::GetChunkAtPosition(const C2Vector* pos) {
    float tx = -(pos->y - HALF_WORLD_SIZE);
    float ty = -(pos->x - HALF_WORLD_SIZE);
    // 12213: "tx > 0.0f && tx < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(tx > 0.0f && tx < 2.0f * HALF_WORLD_SIZE);
    // 12213: "ty > 0.0f && ty < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(ty > 0.0f && ty < 2.0f * HALF_WORLD_SIZE);

    int32_t chunkY = CMath::fint_(ty * OO_COORD_TO_CHUNK - 0.5f);
    int32_t chunkX = CMath::fint_(tx * OO_COORD_TO_CHUNK - 0.5f);
    CMapArea* area = CMap::GetAreaForChunk(chunkX, chunkY);

    if (!area) {
        return nullptr;
    }

    return area->GetChunk(chunkX, chunkY);
}

// VERIFY: f1ab17a0 manual
// OFFSET: 0x007B4BC0
void CMap::UpdateBarriers() {
    int32_t mode = CWorldScene::s_barrier.m_mode;
    int32_t minX = CWorld::gbChunkRect.minX >> 4;
    int32_t maxX = CWorld::gbChunkRect.maxX >> 4;
    int32_t minY = CWorld::gbChunkRect.minY >> 4;
    int32_t maxY = CWorld::gbChunkRect.maxY >> 4;

    if (!mode) {
        return;
    }

    for (int32_t y = minY; y <= maxY; y++) {
        for (int32_t x = minX; x <= maxX; x++) {
            int32_t index = CMap::GetAreaIndex(x, y);

            if (!(CMap::m_areaInfo[index].flags & SMAreaInfo::FLAG_EXISTS)) {
                continue;
            }

            CMapArea* area = CMap::m_areaTable[index];

            if (!area || area->asyncObject) {
                continue;
            }

            CMapArea* neighbor = CMap::m_areaTable[index - 1];

            if (!neighbor || neighbor->asyncObject || mode == 2) {
                C2Vector start(area->bounds.b.x, area->bounds.t.y);
                C2Vector end(area->bounds.t.x, area->bounds.t.y);
                CWorldScene::s_barrier.AddAxisAlignedWall(start, end, 40.0f);
                mode = CWorldScene::s_barrier.m_mode;
            }

            neighbor = CMap::m_areaTable[index - MAP_AREAS_PER_AXIS];

            if (!neighbor || neighbor->asyncObject || mode == 2) {
                C2Vector start(area->bounds.t.x, area->bounds.t.y);
                C2Vector end(area->bounds.t.x, area->bounds.b.y);
                CWorldScene::s_barrier.AddAxisAlignedWall(start, end, 40.0f);
                mode = CWorldScene::s_barrier.m_mode;
            }

            neighbor = CMap::m_areaTable[index + 1];

            if (!neighbor || neighbor->asyncObject || mode == 2) {
                C2Vector start(area->bounds.t.x, area->bounds.b.y);
                C2Vector end(area->bounds.b.x, area->bounds.b.y);
                CWorldScene::s_barrier.AddAxisAlignedWall(start, end, 40.0f);
                mode = CWorldScene::s_barrier.m_mode;
            }

            neighbor = CMap::m_areaTable[index + MAP_AREAS_PER_AXIS];

            if (!neighbor || neighbor->asyncObject || mode == 2) {
                C2Vector start(area->bounds.b.x, area->bounds.b.y);
                C2Vector end(area->bounds.b.x, area->bounds.t.y);
                CWorldScene::s_barrier.AddAxisAlignedWall(start, end, 40.0f);
                mode = CWorldScene::s_barrier.m_mode;
            }
        }
    }
}

// VERIFY: 9eee5402 auto
// OFFSET: 0x007B4DF0
void CMap::UpdateArea(int32_t addToScene, CMapArea* area, CiRect* chunkRect, int32_t depth) {
    if (chunkRect->minX > CWorld::gbChunkRect.maxX || chunkRect->minY > CWorld::gbChunkRect.maxY || chunkRect->maxX < CWorld::gbChunkRect.minX || chunkRect->maxY < CWorld::gbChunkRect.minY) {
        area->PurgeChunks(chunkRect);
    } else if (depth == 2) {
        area->Update(addToScene, chunkRect);
    } else {
        CiRect rect;
        rect.minY = chunkRect->minY;
        rect.minX = chunkRect->minX;
        rect.maxY = chunkRect->minY + ((chunkRect->maxY - chunkRect->minY) >> 1);
        rect.maxX = chunkRect->minX + ((chunkRect->maxX - chunkRect->minX) >> 1);
        CMap::UpdateArea(addToScene, area, &rect, depth + 1);

        rect.minX = ((chunkRect->maxX - chunkRect->minX) >> 1) + chunkRect->minX + 1;
        rect.maxX = chunkRect->maxX;
        CMap::UpdateArea(addToScene, area, &rect, depth + 1);

        rect.minY = ((chunkRect->maxY - chunkRect->minY) >> 1) + chunkRect->minY + 1;
        rect.maxY = chunkRect->maxY;
        CMap::UpdateArea(addToScene, area, &rect, depth + 1);

        rect.minX = chunkRect->minX;
        rect.maxX = chunkRect->minX + ((chunkRect->maxX - chunkRect->minX) >> 1);
        CMap::UpdateArea(addToScene, area, &rect, depth + 1);
    }
}

// VERIFY: a9b440d7 manual
// OFFSET: 0x007B50B0
uint32_t CMap::ComputeMapObjLoadProgress(CMapChunk* chunk, float* progress, uint32_t total) {
    CAaBox box;
    box.b.x = 0.0f;
    box.b.y = 0.0f;
    box.b.z = 0.0f;
    box.t.x = 0.0f;
    box.t.y = 0.0f;
    box.t.z = 0.0f;
    *progress = 0.0f;
    float scale = 0.0f;

    if (total) {
        scale = 1.0f / static_cast<float>(total);
    }

    TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* list;

    if (CMap::bDungeon) {
        box.b.x = World::s_currentWorldPos.x - 16.666666f;
        box.b.y = World::s_currentWorldPos.y - 16.666666f;
        box.b.z = World::s_currentWorldPos.z - 16.666666f;
        box.t.x = World::s_currentWorldPos.x + 16.666666f;
        box.t.y = World::s_currentWorldPos.y + 16.666666f;
        box.t.z = World::s_currentWorldPos.z + 16.666666f;
        list = &CMap::mapObjDefLinkList;
    } else {
        if (!chunk) {
            return 0;
        }

        box = chunk->bbox;
        box.b.z = World::s_currentWorldPos.z - 16.666666f;
        box.t.z = World::s_currentWorldPos.z + 16.666666f;
        list = &chunk->mapObjDefLinkList;
    }

    uint32_t remaining = 0;

    for (CMapBaseObjLink* link = list->Head(); link; link = list->Next(link)) {
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(link->owner);

        if (!(mapObjDef->flags & MAPOBJ_FLAG_PREPARED) || !box.Intersects(mapObjDef->bbox)) {
            continue;
        }

        for (CMapBaseObjLink* groupLink = mapObjDef->groupLinkList.Head(); groupLink; groupLink = mapObjDef->groupLinkList.Next(groupLink)) {
            CMapObjDefGroup* defGroup = static_cast<CMapObjDefGroup*>(groupLink->owner);

            if (box.t.x < defGroup->aaBox.b.x || box.t.y < defGroup->aaBox.b.y || box.t.z < defGroup->aaBox.b.z || box.b.x > defGroup->aaBox.t.x || box.b.y > defGroup->aaBox.t.y || box.b.z > defGroup->aaBox.t.z) {
                continue;
            }

            if (!(defGroup->flags & MAPOBJ_FLAG_PREPARED)) {
                if (!mapObjDef->mapObj->IsGroupLoading(defGroup->groupNum)) {
                    continue;
                }

                CMapObjGroup* group = mapObjDef->mapObj->GetGroup(defGroup->groupNum, 0);

                if (group && group->distToCamera > 0.0f) {
                    group->distToCamera = 0.0f;
                }

                remaining++;
                continue;
            }

            int32_t pending = 0;

            for (CMapBaseObjLink* doodadLink = defGroup->doodadDefLinkList.Head(); doodadLink; doodadLink = defGroup->doodadDefLinkList.Next(doodadLink)) {
                CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(doodadLink->owner);

                if ((!doodadDef->model || !(doodadDef->flags & MAPOBJ_FLAG_PREPARED)) && !(doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING)) {
                    doodadDef->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING;

                    if (!pending) {
                        pending = 1;
                    }
                }
            }

            if (pending) {
                remaining++;
            }
        }
    }

    *progress += static_cast<float>(total - remaining) * scale;
    return remaining;
}

// VERIFY: f7ac6b15 manual
// OFFSET: 0x007B53B0
void CMap::ClearChunkSortList() {
    CMapChunk* chunk = CMap::mapChunkUpdateList.Head();

    while (chunk) {
        CMapChunk* next = CMap::mapChunkUpdateList.Next(chunk);
        chunk->sortListLink.Unlink();
        chunk = next;
    }
}

// VERIFY: fa65766b manual
// OFFSET: 0x007B5420
void CMap::ProcessChunkLiquidUpdateList() {
    CChunkLiquid* liquid = CMap::mapChunkLiquidUpdateList.Head();

    while (liquid) {
        CChunkLiquid* next = CMap::mapChunkLiquidUpdateList.Next(liquid);
        liquid->UpdateResourcePurging();

        if (liquid->resPurgeTimer < 0.0f) {
            liquid->updateLink.Unlink();
        }

        liquid = next;
    }
}

// VERIFY: cd78794a manual
// OFFSET: 0x007B54A0
void CMap::ProcessDetailDoodadUpdateList() {
    CDetailDoodadInst* inst = CMap::mapDetailDoodadUpdateList.Head();

    while (inst) {
        CDetailDoodadInst* next = CMap::mapDetailDoodadUpdateList.Next(inst);

        if (++inst->age > 10) {
            if (inst->HasBatches()) {
                inst->FreeBuffers();
            }

            if (inst->age > 20) {
                CDetailDoodad::FreeInst(inst);
            }
        }

        inst = next;
    }
}

// VERIFY: 21d0bf10 auto
// OFFSET: 0x007B5500
void CMap::ProcessRenderChunkUpdateList() {
    CMapRenderChunk* renderChunk = CMap::mapRenderChunkUpdateList.Head();
#ifdef WOWDECOMP_TOOL_FEATURES
    const WorldEditView* editorView = WorldEditGetView();
#endif

    while (renderChunk) {
        renderChunk->m_lastUpdateTime = FrameTime::s_tickTimeSec + renderChunk->m_lastUpdateTime;
        CMapRenderChunk* next = CMap::mapRenderChunkUpdateList.Next(renderChunk);

#ifdef WOWDECOMP_TOOL_FEATURES
        bool expired = renderChunk->m_lastUpdateTime > 2.0f;
        if (!expired && editorView) {
            const CMapChunk* first = renderChunk->m_chunks[0];
            const CMapChunk* second = renderChunk->m_chunks[1];
            expired = (!first || !editorView->IncludesTerrain(first->bbox2)) &&
                      (!second || !editorView->IncludesTerrain(second->bbox2));
        }
        if (expired) {
#else
        if (renderChunk->m_lastUpdateTime > 2.0f) {
#endif
            renderChunk->FreeBuf();
        }

        if (!renderChunk->m_buf) {
            renderChunk->m_renderChunkLink.Unlink();
        }

        renderChunk = next;
    }
}

// VERIFY: a5870e86 manual
// OFFSET: 0x007B5590
void CMap::PrepareEntitys(int32_t addToScene) {
    if (!addToScene) {
        return;
    }

    for (CMapEntity* entity = CMap::entityList.Head(); entity; entity = CMap::entityList.Next(entity)) {
        if (!(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN)) {
            CWorldScene::AddEntityToSortTable(entity);
        }
    }
}

// VERIFY: c3245130 manual
// OFFSET: 0x007B5630
void CMap::PrepareMapDoodadDefs() {
    int32_t streaming = SFile::IsStreamingMode();
    CMapDoodadDef* doodadDef = CMap::doodadDefList.Head();

    while (doodadDef) {
        CM2Model* model = doodadDef->model;
        CMapDoodadDef* next = CMap::doodadDefList.Next(doodadDef);

        if (!model || model->IsLoaded(0, 0)) {
            if (!(doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_EXTERNAL)) {
                doodadDef->UpdateBounds();

                if (!(doodadDef->flags & MAPOBJ_FLAG_INTERIOR) && CMap::QueryShadow(&doodadDef->position)) {
                    doodadDef->diffuseLightScale = 0.5f;
                }

                doodadDef->ExtendChunkBounds();
                doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_PREPARED | MAPOBJ_FLAG_UNPLACED);
            }

            doodadDef->doodadDefLink.Unlink();
        } else if (streaming && (doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING)) {
            doodadDef->model->LinkToAsyncHead(1);
            doodadDef->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING;
        }

        doodadDef = next;
    }
}

// INLINED (name inferred)
static void AddAreaToSortList(CMapAreaEntry* entries, int32_t& sortCount, int32_t maxCount, CMapArea* area) {
    STORM_ASSERT(area);
    const C2Vector pos(World::s_currentWorldPos.x, World::s_currentWorldPos.y);
    entries[sortCount].m_area = area;
    entries[sortCount].m_dist = NTempest::DistanceSquared(area->bounds, pos);
    ++sortCount;
    STORM_ASSERT(sortCount < maxCount);
}

// VERIFY: d6c4755a manual
// OFFSET: 0x007B5950
void CMap::PreUpdateAreas(bool addToScene) {
    int32_t maxY = CWorld::gbChunkRect.maxY >> 4;
    int32_t minX = CWorld::gbChunkRect.minX >> 4;
    int32_t minY = CWorld::gbChunkRect.minY >> 4;
    int32_t maxX = CWorld::gbChunkRect.maxX >> 4;
    int32_t sortCount = 0;
    constexpr int32_t maxCount = 1024;
    CMapAreaEntry* entries = static_cast<CMapAreaEntry*>(alloca(maxCount * sizeof(CMapAreaEntry)));

    CMap::ClearChunkSortList();
    CMap::ProcessChunkLiquidUpdateList();
    CMap::ProcessRenderChunkUpdateList();
    CMap::ProcessDetailDoodadUpdateList();

    int32_t waitForLoad = !(CMap::s_isStreamingMode || CMap::bPreload);
#ifdef WOWDECOMP_TOOL_FEATURES
    if (const WorldEditView* view = WorldEditGetView(); view && view->m_allowPendingMapAssets) {
        waitForLoad = 0;
    }
#endif
    CMapBaseObjLink* link = CMap::areaLinkList.Head();

    while (link) {
        CMapArea* area = static_cast<CMapArea*>(link->owner);
        CMapBaseObjLink* next = CMap::areaLinkList.Next(link);

        if (area->index.x >= minX && area->index.x <= maxX && area->index.y >= minY && area->index.y <= maxY) {
            AddAreaToSortList(entries, sortCount, maxCount, area);
        } else if (!area->asyncObject || !area->asyncObject->isCurrent) {
            CMap::FreeBaseObjLink(link);
            CMap::PurgeArea(area);
        }

        link = next;
    }

    for (int32_t y = minY; y <= maxY; y++) {
        for (int32_t x = minX; x <= maxX; x++) {
            int32_t index = CMap::GetAreaIndex(x, y);

            if ((CMap::m_areaInfo[index].flags & SMAreaInfo::FLAG_EXISTS) && !CMap::m_areaTable[index]) {
                CMapArea* area = CMap::PrepareArea(x, y);
                AddAreaToSortList(entries, sortCount, maxCount, area);
            }
        }
    }

    if (sortCount) {
        qsort(entries, sortCount, sizeof(CMapAreaEntry), CompareAreaEntries);
    }

    int32_t lastPending = -1;
    CiRect rect;
    memset(&rect, 0, sizeof(rect));

    for (int32_t i = 0; i < sortCount; i++) {
        CMapArea* area = entries[i].m_area;

        if (!area->rawAreaData) {
            CMap::LoadArea(area);
        }

        if (area->index.x < minX || area->index.x > maxX || area->index.y < minY || area->index.y > maxY) {
            continue;
        }

        rect.minX = MAP_CHUNKS_PER_AREA_AXIS * area->index.x;
        rect.minY = MAP_CHUNKS_PER_AREA_AXIS * area->index.y;
        rect.maxX = MAP_CHUNKS_PER_AREA_AXIS * area->index.x + MAP_CHUNKS_PER_AREA_AXIS - 1;
        rect.maxY = MAP_CHUNKS_PER_AREA_AXIS * area->index.y + MAP_CHUNKS_PER_AREA_AXIS - 1;

        if (rect.minX <= CWorld::chunkRect.maxX && rect.minY <= CWorld::chunkRect.maxY && rect.maxX >= CWorld::chunkRect.minX && rect.maxY >= CWorld::chunkRect.minY && waitForLoad && area->asyncObject) {
            AsyncFileReadWait(area->asyncObject);
        }

        if (area->asyncObject) {
            if (CMap::s_isStreamingMode && entries[i].m_dist < 71111.109f) {
                lastPending = i;
            }
        } else {
            rect.minX = area->tileChunkIndex.x;
            rect.minY = area->tileChunkIndex.y;
            rect.maxX = area->tileChunkIndex.x + 15;
            rect.maxY = area->tileChunkIndex.y + 15;
            CMap::UpdateArea(addToScene, area, &rect, 0);
        }
    }

    if (CMap::s_isStreamingMode) {
        AsyncFile::EnterQueueLock();

        for (int32_t i = lastPending; i >= 0; i--) {
            CMapArea* area = entries[i].m_area;

            if (area->asyncObject && (entries[i].m_dist < 1111.1111f || (entries[i].m_dist < 71111.109f && !CWorldScene::FrustumCull(&area->bounds)))) {
                AsyncFileReadLinkObject(area->asyncObject, 1);
            }
        }

        AsyncFile::LeaveQueueLock();
    }

    if (addToScene) {
        CMap::UpdateBarriers();
    }
}

// VERIFY: 11c34df4 manual
// OFFSET: 0x007B5D00
void CMap::PrepareMapObjDef(CMapObjDef* mapObjDef, CMapObj* mapObj) {
    CAaBox bounds;
    mapObjDef->flags = static_cast<MapObjFlag>(mapObjDef->flags | MAPOBJ_FLAG_PREPARED);
    mapObj->GetBounds(mapObjDef->sphere);
    mapObjDef->sphere.c *= mapObjDef->mat;
    mapObj->GetBounds(&bounds);
    CWorldMath::TransformAABox(mapObjDef->mat, bounds, mapObjDef->bbox);
    mapObjDef->argbColor = *reinterpret_cast<uint32_t*>(&mapObj->argbColor);
    mapObjDef->lightsArray.SetCount(mapObj->ligtsCount);

    for (uint32_t i = 0; i < mapObjDef->lightsArray.Count(); i++) {
        mapObjDef->lightsArray[i] = nullptr;
    }

    CMap::CreateMapObjDefGroups(mapObj, mapObjDef);
}

// VERIFY: 1db2d5f4 manual
// OFFSET: 0x007B5E80
uint32_t CMap::ComputeDoodadLoadProgress(CMapChunk* chunk, float* progress, uint32_t total) {
    *progress = 0.0f;
    float scale = 0.0f;

    if (total) {
        scale = 1.0f / static_cast<float>(total);
    }

    CAaBox box;
    TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* list;

    if (CMap::bDungeon) {
        box.b.x = World::s_currentWorldPos.x - 16.666666f;
        box.b.y = World::s_currentWorldPos.y - 16.666666f;
        box.b.z = World::s_currentWorldPos.z - 16.666666f;
        box.t.x = World::s_currentWorldPos.x + 16.666666f;
        box.t.y = World::s_currentWorldPos.y + 16.666666f;
        box.t.z = World::s_currentWorldPos.z + 16.666666f;
        list = &CMap::doodadDefLinkList;
    } else {
        if (!chunk) {
            return 0;
        }

        box = chunk->bbox;
        box.b.z = World::s_currentWorldPos.z - 16.666666f;
        box.t.z = World::s_currentWorldPos.z + 16.666666f;
        list = &chunk->doodadDefLinkList;
    }

    uint32_t remaining = 0;

    for (CMapBaseObjLink* link = list->Head(); link; link = list->Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if ((doodadDef->model && (doodadDef->flags & MAPOBJ_FLAG_PREPARED)) || (doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING)) {
            continue;
        }

        if (total) {
            int64_t loaded = 0;
            int64_t size = 0;
            doodadDef->model->ComputeLoadProgress(loaded, size);
            *progress += static_cast<float>(loaded) / static_cast<float>(size) * scale;
        }

        doodadDef->staticFlags |= MAP_STATIC_FLAGS::MAP_STATIC_FLAG_STREAMING_LOAD_PENDING;
        remaining++;
    }

    for (CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head(); mapObjDef; mapObjDef = CMap::mapObjDefHash.m_fulllist.Next(mapObjDef)) {
        if (mapObjDef->flags & MAPOBJ_FLAG_PREPARED) {
            continue;
        }

        CMapObj* mapObj = mapObjDef->mapObj;

        if (!mapObj->asyncObject) {
            continue;
        }

        if (box.Intersects(mapObjDef->bbox)) {
            remaining++;

            if (mapObj->distToCamera > 0.0f) {
                mapObj->distToCamera = 0.0f;
            }
        }
    }

    *progress += static_cast<float>(total - remaining) * scale;
    return remaining;
}

// VERIFY: 61aca6d6 manual
// OFFSET: 0x007B6110
void CMap::PrepareMapObjDefs(bool addToScene) {
    int32_t waitLoad = 1;

    if (CMap::s_isStreamingMode || CMap::bPreload) {
        waitLoad = 0;
    }

#ifdef WOWDECOMP_TOOL_FEATURES
    if (const WorldEditView* view = WorldEditGetView(); view && view->m_allowPendingMapAssets) {
        waitLoad = 0;
    }
#endif

    CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head();

    while (mapObjDef) {
        CMapObj* mapObj = mapObjDef->mapObj;
        CAaBox& defBox = mapObjDef->bbox;

        if (CWorld::s_objectAreaOfInterest.b.x <= defBox.t.x && CWorld::s_objectAreaOfInterest.b.y <= defBox.t.y && CWorld::s_objectAreaOfInterest.b.z <= defBox.t.z && CWorld::s_objectAreaOfInterest.t.x >= defBox.b.x && CWorld::s_objectAreaOfInterest.t.y >= defBox.b.y && CWorld::s_objectAreaOfInterest.t.z >= defBox.b.z) {
            if (waitLoad && !mapObj->isGroupLoaded) {
                mapObj->WaitLoad();
            }

            if (!(mapObjDef->flags & MAPOBJ_FLAG_PREPARED) && mapObj->isGroupLoaded) {
                CMap::PrepareMapObjDef(mapObjDef, mapObj);
            }
        }

        float dist = NTempest::DistanceSquared(defBox, World::s_currentWorldPos);

        if (dist < mapObj->distToCamera) {
            mapObj->distToCamera = dist;
        }

        for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
            CMapObjDefGroup* defGroup = static_cast<CMapObjDefGroup*>(link->owner);
            CMapObjGroup* group = mapObj->GetGroup(defGroup->groupNum, 1);
            CAaBox& box = defGroup->aaBox;

            if (CWorld::s_objectAreaOfInterest.b.x <= box.t.x && CWorld::s_objectAreaOfInterest.b.y <= box.t.y && CWorld::s_objectAreaOfInterest.b.z <= box.t.z && CWorld::s_objectAreaOfInterest.t.x >= box.b.x && CWorld::s_objectAreaOfInterest.t.y >= box.b.y && CWorld::s_objectAreaOfInterest.t.z >= box.b.z) {
                if (!(group->IsLoaded())) {
                    if (!group->asyncObject) {
                        mapObj->ReadGroup(defGroup->groupNum);
                    }

                    if (waitLoad && CWorld::s_groupAreaOfInterest.b.x <= box.t.x && CWorld::s_groupAreaOfInterest.b.y <= box.t.y && CWorld::s_groupAreaOfInterest.b.z <= box.t.z && CWorld::s_groupAreaOfInterest.t.x >= box.b.x && CWorld::s_groupAreaOfInterest.t.y >= box.b.y && CWorld::s_groupAreaOfInterest.t.z >= box.b.z) {
                        mapObj->WaitLoadGroup(defGroup->groupNum);
                    }
                }

                group->unused_0190 = 0.0f;

                if (group->IsLoaded()) {
                    if (!(defGroup->flags & MAPOBJ_FLAG_GROUP_INIT)) {
                        CMapObj::InitDefGroup(mapObj, group, mapObjDef, defGroup);
                    }

                    if (!(defGroup->flags & MAPOBJ_FLAG_REFS_CREATED)) {
                        CMapObj::CreateRefs(mapObj, group, mapObjDef, defGroup);
                        CMap::FreeBaseObjLinksInBounds(&box);
                    }
                }
            }

            float groupDist = NTempest::DistanceSquared(box, World::s_currentWorldPos);

            if (groupDist < group->distToCamera) {
                group->distToCamera = groupDist;
            }

            if (!addToScene || !(mapObjDef->flags & MAPOBJ_FLAG_PREPARED)) {
                continue;
            }

            if (!(group->IsLoaded())) {
                CWorldScene::s_barrier.AddBarrierMapObjDefGroup(defGroup, 50.0f);
                continue;
            }

            if (mapObjDef->flags & MAPOBJ_FLAG_DISABLED) {
                continue;
            }

            if (CWorldScene::boundingBox.Intersects(box)) {
                CWorldScene::AddMapObjDefGroup(mapObjDef, defGroup);
            }

            for (CMapObjOccluder* occluder = group->m_occluderList.Head(); occluder; occluder = group->m_occluderList.Next(occluder)) {
                C3Vector a = occluder->m_start * mapObjDef->mat;
                C3Vector b = occluder->m_end * mapObjDef->mat;
                CWorldView::AddOccluder(a, b);
            }
        }

        if (!(mapObjDef->flags & MAPOBJ_FLAG_PREPARED)) {
            CWorldScene::s_barrier.AddBarrier(defBox, 50.0f);
        }

        mapObjDef = CMap::mapObjDefHash.Next(mapObjDef);
    }
}

// VERIFY: 6908aa4f manual
// OFFSET: 0x007B6B00
void CMap::PrepareUpdate(bool addToScene) {
    if (CWorld::status.m_chunksChanged) {
        CMap::PurgeMaps();
    }

    CMap::bspRecurseCount = 0;
    CMap::mapGetFacetsCount = 0;
    CMap::oldSelectLightParm = 0;
    CMapChunkLiquidBuf::Update(FrameTime::s_tickTimeSec);
    CMapObj::PrepareUpdate();
    CMapRenderChunk::PurgeChunkBufBlocks();
    CMap::PreUpdateAreas(addToScene);
    CMap::PrepareMapObjDefs(addToScene);
    CMap::PrepareMapDoodadDefs();
    CMap::PrepareEntitys(addToScene);

    if (!CMap::bPreload) {
        return;
    }

    if (!CMap::s_isStreamingMode) {
        AsyncFileReadWaitAll();

        if (World::s_loadProgressCallback) {
            World::s_loadProgressCallback(0.25f, World::s_loadProgressParam);
        }

        CMap::PreUpdateAreas(addToScene);
        CMap::PrepareMapObjDefs(addToScene);
        CMapObj::PrepareUpdate();
        CMap::PrepareMapDoodadDefs();
        AsyncFileReadWaitAll();

        if (World::s_loadProgressCallback) {
            World::s_loadProgressCallback(0.5f, World::s_loadProgressParam);
        }

        CMap::PreUpdateAreas(addToScene);
        CMap::PrepareMapObjDefs(addToScene);
        CMapObj::PrepareUpdate();
        CMap::PrepareMapDoodadDefs();
        AsyncFileReadWaitAll();

        if (World::s_loadProgressCallback) {
            World::s_loadProgressCallback(0.66f, World::s_loadProgressParam);
        }

        CMap::PreUpdateAreas(addToScene);
        CMap::PrepareMapObjDefs(addToScene);
        CMapObj::PrepareUpdate();
        CMap::PrepareMapDoodadDefs();
        AsyncFileReadWaitAll();

        if (World::s_loadProgressCallback) {
            World::s_loadProgressCallback(0.75f, World::s_loadProgressParam);
        }

        return;
    }

    CMapArea* area = CMap::GetAreaAtPosition(reinterpret_cast<const C2Vector*>(&World::s_currentWorldPos));

    if (area && area->asyncObject) {
        char fileName[260];
        SFile::GetActualFileName(area->asyncObject->file, fileName, sizeof(fileName));
        AsyncFile::EnterQueueLock();
        AsyncFileReadLinkObject(area->asyncObject, 1);
        AsyncFile::LeaveQueueLock();

        while (area->asyncObject) {
            int64_t local = 0;
            int64_t total = 0;
            SFile::FileGetIsLocalAmount(fileName, local, total);
            AsyncFileReadPollHandler(nullptr, nullptr);

            if (World::s_loadProgressCallback) {
                World::s_loadProgressCallback(static_cast<float>(local) / static_cast<float>(total) * 0.2f, World::s_loadProgressParam);
            }

            OsSleep(10);
        }
    }

    if (World::s_loadProgressCallback) {
        World::s_loadProgressCallback(0.2f, World::s_loadProgressParam);
    }

    CMap::PreUpdateAreas(addToScene);
    CMap::PrepareMapObjDefs(addToScene);
    CMapObj::PrepareUpdate();
    CMap::PrepareMapDoodadDefs();
    AsyncFileReadPollHandler(nullptr, nullptr);

    CMapChunk* chunk = CMap::GetChunkAtPosition(reinterpret_cast<const C2Vector*>(&World::s_currentWorldPos));
    float progress = 0.0f;
    uint32_t doodadTotal = CMap::ComputeDoodadLoadProgress(chunk, &progress, 0);

    if (doodadTotal) {
        uint32_t remaining;

        do {
            OsSleep(10);
            AsyncFileReadPollHandler(nullptr, nullptr);
            CMap::PreUpdateAreas(addToScene);
            CMap::PrepareMapObjDefs(addToScene);
            CMapObj::PrepareUpdate();
            CMap::PrepareMapDoodadDefs();
            remaining = CMap::ComputeDoodadLoadProgress(chunk, &progress, doodadTotal);

            if (World::s_loadProgressCallback) {
                World::s_loadProgressCallback(progress * 0.25f + 0.2f, World::s_loadProgressParam);
            }
        } while (remaining);
    }

    CMap::PreUpdateAreas(addToScene);
    CMap::PrepareMapObjDefs(addToScene);
    CMapObj::PrepareUpdate();
    CMap::PrepareMapDoodadDefs();
    AsyncFileReadPollHandler(nullptr, nullptr);

    uint32_t mapObjTotal = CMap::ComputeMapObjLoadProgress(chunk, &progress, 0);
    CMapObj::PrepareUpdate();

    if (mapObjTotal) {
        uint32_t remaining;

        do {
            OsSleep(10);
            AsyncFileReadPollHandler(nullptr, nullptr);
            CMap::PreUpdateAreas(addToScene);
            CMap::PrepareMapObjDefs(addToScene);
            CMapObj::PrepareUpdate();
            CMap::PrepareMapDoodadDefs();
            remaining = CMap::ComputeMapObjLoadProgress(chunk, &progress, mapObjTotal);

            if (World::s_loadProgressCallback) {
                World::s_loadProgressCallback(static_cast<float>(mapObjTotal - remaining) * 0.3f / static_cast<float>(mapObjTotal) + 0.45f, World::s_loadProgressParam);
            }
        } while (remaining);
    }

    CMap::PreUpdateAreas(addToScene);
    CMap::PrepareMapObjDefs(addToScene);
    CMapObj::PrepareUpdate();
    CMap::PrepareMapDoodadDefs();
    AsyncFileReadPollHandler(nullptr, nullptr);
}

// VERIFY: 6cf7464a auto
// OFFSET: 0x007BD480
int32_t CMap::SafeOpen(const char* fileName, SFileImpl** file) {
    int32_t tries = 10;

    while (!SFileOpenFile(fileName, file)) {
        DebugLog("CMap::SafeOpen() failed %s\n", fileName);

        if (!--tries) {
            SErrDisplayAppFatal("CMap::SafeOpen() failed %s", fileName);
            return 0;
        }
    }

    return 1;
}

// VERIFY: 3ace6e8d manual
// OFFSET: 0x007BD4D0
int32_t CMap::SafeRead(const char* filename, SFileImpl* file, void* buffer, uint32_t size) {
    STORM_ASSERT(filename);

    int32_t tries = 10;

    while (!SFileReadFile(file, buffer, size, nullptr, nullptr, 0)) {
        DebugLog("CMap::SafeRead() failed %s\n", filename);

        if (!--tries) {
            DebugLog("CMap::SafeRead() failed %s", filename);
            return 0;
        }
    }

    return 1;
}


// VERIFY: 69b638d4 auto
// OFFSET: 0x007BD540
void CMap::LoadTex() {
    char fileName[256];
    SStrCopy(fileName, CMap::wdtFilename, STORM_MAX_STR);
    char* ext = strrchr(fileName, '.');
    STORM_ASSERT(ext);
    SStrCopy(ext, ".tex", STORM_MAX_STR);
    TextureLoadBlob(fileName);
}

// VERIFY: 4c68f31b manual
// OFFSET: 0x007BD8A0
void CMap::ValidateShaders() {
    CMap::enableVertexShaders = CWorld::enables2 & Enable_VertexShader;
    CMap::enablePixelShaders = (CWorld::enables & Enables::Enable_PixelShaders) != 0;
    CMap::enableSpecular = (CWorld::enables & Enables::Enable_Specular) && (CWorld::enables & Enables::Enable_PixelShaders);

    bool valid = false;
    bool bigAlpha = (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) != 0;
    CMap::gTerrainPixelShadersValid = false;
    CMap::enableSpecularTerrain = false;

    if (CWorld::enables & Enables::Enable_PixelShaders) {
        CGxShader* baseLayerShader = CMap::GetPixelShader(bigAlpha, true, false);
        CGxShader* layerShader = CMap::GetPixelShader(bigAlpha, false, false);
        valid = baseLayerShader && baseLayerShader->Valid() && layerShader && layerShader->Valid();
        CMap::gTerrainPixelShadersValid = valid;
    }

    if (CMap::enableSpecular && valid) {
        CGxShader* baseLayerShader = CMap::GetPixelShader(bigAlpha, true, false);
        CGxShader* layerShader = CMap::GetPixelShader(bigAlpha, false, false);
        CMap::enableSpecularTerrain = baseLayerShader && baseLayerShader->Valid() && layerShader && layerShader->Valid();
    }

    if (CMap::enableVertexShaders) {
        CMap::enableTerrainShaderVertex = CMap::gTerrainPixelShadersValid && CMap::vertexShader_Terrain[0] && CMap::vertexShader_Terrain[0]->Valid();
    }

    CMap::enableChunkBatching = 0;

    if (CMap::gTerrainPixelShadersValid) {
        CMap::enableChunkBatching = CMap::enableTerrainShaderVertex != 0;
    }
}

// VERIFY: a8f937fc auto
// OFFSET: 0x007BD9F0
void CMap::Preload() {
    CMap::PurgeMaps();
    CMapObj::ClearCache(0);
    CMap::ClearAllFootprints();
    TextureGxCacheFlush();
    CMap::bPreload = 1;
    CMap::PrepareUpdate(false);

    if (!CMap::s_isStreamingMode) {
        AsyncFileReadWaitAll();
    }

    if (World::s_loadProgressCallback) {
        World::s_loadProgressCallback(1.0f, World::s_loadProgressParam);
    }

    CMap::bPreload = 0;
    CWorld::status.m_prepareAll = 1;
    CShadowCache::s_needsRebuild = 1;
}

// VERIFY: 4426576e auto
// OFFSET: 0x007BDD70
void CMapObj::InitDefGroup(CMapObj* mapObj, CMapObjGroup* mapObjGroup, CMapObjDef* mapObjDef, CMapObjDefGroup* mapObjDefGroup) {
    mapObjDefGroup->flags = static_cast<MapObjFlag>(mapObjDefGroup->flags | MAPOBJ_FLAG_GROUP_INIT);
}

// VERIFY: 5b940caf manual
// OFFSET: 0x007BDE50
void CMap::CreateMapObjDefGroups(CMapObj* mapObj, CMapObjDef* mapObjDef) {
    STORM_ASSERT(mapObj);
    STORM_ASSERT(mapObjDef);

    mapObjDef->defGroups.SetCount(mapObj->groupInfoCount);

    for (int32_t i = 0; i < mapObj->groupInfoCount; i++) {
        CMapObjDefGroup* mapObjDefGroup = CMap::AllocMapObjDefGroup();
        CMapBaseObjLink* link = CMap::AllocBaseObjLink(mapObjDefGroup);
        link->ref = mapObjDef;
        mapObjDef->groupLinkList.LinkToTail(link);
        mapObjDef->defGroups[i] = mapObjDefGroup;

        CAaBox box;
        mapObj->GetGroupBounds(&mapObjDefGroup->sphere, i);
        mapObjDefGroup->sphere.c *= mapObjDef->mat;
        mapObj->GetGroupBounds(&box, i);
        CWorldMath::TransformAABox(mapObjDef->mat, box, mapObjDefGroup->aaBox);

        STORM_ASSERT(mapObjDefGroup->aaBox.b != mapObjDefGroup->aaBox.t);

        mapObjDefGroup->groupNum = i;
        mapObjDefGroup->ambientColor = mapObjDef->argbColor;
        mapObjDefGroup->flags = MAPOBJ_FLAG_NONE;
        mapObjDefGroup->flags = static_cast<MapObjFlag>(mapObjDefGroup->flags | ((mapObj->GetGroupFlags(i) & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK) ? MAPOBJ_FLAG_EXTERIOR : MAPOBJ_FLAG_INTERIOR));
    }
}

// VERIFY: 99e76495 manual
// OFFSET: 0x007BFCE0
void CMap::Load(const char* mapName, int32_t zoneID) {
    CMap::s_enableTriangleStrips = false;

    uint32_t length = SStrCopy(CMap::mapPath, "World\\Maps\\", STORM_MAX_STR);
    SStrCopy(&CMap::mapPath[length], mapName, STORM_MAX_STR);
    SStrCopy(CMap::mapName, mapName, STORM_MAX_STR);
    SStrPrintf(CMap::wdtFilename, sizeof(CMap::wdtFilename), "%s\\%s.wdt", CMap::mapPath, CMap::mapName);

    CMap::s_mapLight = CMap::CreateLight(1, 0);
    CMap::s_mapLight->light.SetLightType(M2LIGHT_DIRECT);
    CMap::EnableLight(CMap::s_mapLight);
    CMap::UpdateLight(CMap::s_mapLight);
    CMap::PurgeMaps();
    CMapObj::ClearCache(1);
    CMap::ClearAllFootprints();

    s_mapId = zoneID;
    CMap::bActive = 1;
    CMap::bDungeon = 0;
    CMap::bPreload = 1;

    int32_t streaming = SFile::IsStreamingMode();
    CMap::s_isStreamingMode = SFile::IsTrial() | streaming;
    bool wait = CMap::s_isStreamingMode == 0;

    CMap::s_lowDetail.Load(CMap::mapPath, CMap::mapName);
    CMap::LoadWdt();
    CMap::LoadTex();
    DayNight::LoadMap(zoneID);
    CMap::PrepareUpdate(false);

    if (wait) {
        AsyncFileReadWaitAll();
    }

    if (World::s_loadProgressCallback) {
        World::s_loadProgressCallback(1.0f, World::s_loadProgressParam);
    }

    CMap::bPreload = 0;
    World::s_loadProgressCallback = nullptr;
    CWorld::status.m_prepareAll = 1;
#if defined(WOWDECOMP_ASSERTIONS)
    CMapChunkLiquidBuf::AssertCacheEmpty();
#endif
}

// VERIFY: 512418e2 auto
// OFFSET: 0x007BFF20
CMapObj* CMap::AllocMapObj() {
    uint32_t memHandle;
    void* object = nullptr;

    if (!ObjectAlloc(*CMap::mapObjHeap, &memHandle, &object, false)) {
        return nullptr;
    }

    CMapObj* mapObj = new (object) CMapObj();
    mapObj->m_objectIndex = memHandle;

    return mapObj;
}

// VERIFY: a3468102 manual
// OFFSET: 0x007BFF70
void CMap::FreeMapObj(CMapObj* mapObj) {
    STORM_ASSERT(mapObj);

    mapObj->asyncLoadLink.Unlink();
    mapObj->~CMapObj();
    ObjectFree(*CMap::mapObjHeap, mapObj->m_objectIndex);
}

// VERIFY: 3e380871 auto
// OFFSET: 0x007BFFE0
CMapObjGroup* CMap::AllocMapObjGroup() {
    uint32_t memHandle;
    void* object = nullptr;

    if (!ObjectAlloc(*CMap::mapObjGroupHeap, &memHandle, &object, false)) {
        return nullptr;
    }

    CMapObjGroup* mapObjGroup = new (object) CMapObjGroup();
    mapObjGroup->objectIndex = memHandle;

    return mapObjGroup;
}

// VERIFY: 13962642 manual
// OFFSET: 0x007C0030
void CMap::FreeMapObjGroup(CMapObjGroup* group) {
    STORM_ASSERT(group);

    group->asyncLoadLink.Unlink();
    group->~CMapObjGroup();
    ObjectFree(*CMap::mapObjGroupHeap, group->objectIndex);
}

// VERIFY: f22f4d25 auto
// OFFSET: 0x007C0A90
CMapAreaLow* CMap::AllocAreaLow() {
    uint32_t memHandle;
    void* object = nullptr;

    if (!ObjectAlloc(CMap::areaLowHeap->m_heapId, &memHandle, &object, false)) {
        return nullptr;
    }

    CMapAreaLow* areaLow = new (object) CMapAreaLow();
    areaLow->objectIndex = memHandle;

    return areaLow;
}

// VERIFY: 41bd42d1 manual
// OFFSET: 0x007C0AE0
void CMapAreaLowHeap::Delete(CMapAreaLow* areaLow) {
    areaLow->horizonLink.Unlink();
    ObjectFree(this->m_heapId, areaLow->objectIndex);
}

// VERIFY: 51f512f8 auto
// OFFSET: 0x007C0C60
void CMap::FreeAreaLow(CMapAreaLow* areaLow) {
    STORM_ASSERT(areaLow);
    STORM_ASSERT(areaLow->block == NULL); // 12213: "vbb == __null"

    CMap::areaLowHeap->Delete(areaLow);
}

// VERIFY: 9da97e61 auto
// OFFSET: 0x007C15F0
void CMap::ClassifyStaticEntityLink(CMapStaticEntity* entity, CMapObjDef* mapObjDef, CMapObjDefGroup* mapObjDefGroup, uint32_t faceInfo, C3Vector* pos) {
    CMapObjGroup* group = mapObjDef->mapObj->GetGroup(mapObjDefGroup->groupNum, 0);

    if (!group) {
        entity->flags = static_cast<MapObjFlag>(entity->flags | MAPOBJ_FLAG_EXTERIOR);
    } else if (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) {
        entity->flags = static_cast<MapObjFlag>(entity->flags | MAPOBJ_FLAG_EXTERIOR);
    } else if (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_LIT) {
        entity->flags = static_cast<MapObjFlag>(entity->flags | MAPOBJ_FLAG_EXTERIOR);
    } else {
        entity->flags = static_cast<MapObjFlag>(entity->flags | MAPOBJ_FLAG_INTERIOR);
    }

    if (entity->flags & MAPOBJ_FLAG_INTERIOR) {
        entity->QueryInteriorLighting(mapObjDef, mapObjDefGroup->groupNum, reinterpret_cast<uint16_t*>(&faceInfo), pos);
    }
}

// VERIFY: d84c44fe manual
// OFFSET: 0x007C1660
bool CMap::LinkStaticEntityGetChunk(C3Vector& pos, float* outHeight, CMapChunk** outChunk) {
    *outChunk = nullptr;

    float mx = -(pos.y - HALF_WORLD_SIZE);
    float my = -(pos.x - HALF_WORLD_SIZE);
    STORM_ASSERT(mx >= 0.0f && my >= 0.0f);
    // 12213: "mx < ((64*16)*((150.0f/36.0f)*8)) && my < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(mx < 2.0f * HALF_WORLD_SIZE && my < 2.0f * HALF_WORLD_SIZE);

    int32_t cellX = CMath::fint_(mx * OO_COORD_TO_SUBCHUNK - 0.5f);
    int32_t cellY = CMath::fint_(OO_COORD_TO_SUBCHUNK * my - 0.5f);

    CMapArea* area = CMap::GetAreaForCell(cellX, cellY);

    if (!area || area->asyncObject) {
        return false;
    }

    CMapChunk* chunk = area->GetChunkForCell(cellX, cellY);

    if (!chunk) {
        return false;
    }

    *outChunk = chunk;

    return CMap::GetHeightTerrain(chunk, pos, cellX, cellY, outHeight);
}

// VERIFY: abd054b1 manual
// OFFSET: 0x007C1DC0
void CMap::LinkIntersectMapObjDefGroup(CMapObjDef* mapObjDef, CMapObjDefGroup* mapObjDefGroup, C3Vector& start, C3Vector& end, MapObjIntersectData* interiorHit, MapObjIntersectData* groundHit) {
    CMapObj* mapObj = mapObjDef->mapObj;
    CMapObjGroup* group = mapObj->GetGroup(mapObjDefGroup->groupNum, 0);

    if (!group) {
        return;
    }

    int32_t interiorFace = -1;
    int32_t groundFace = -1;

    C3Segment seg;
    seg.start = start;
    seg.end = end;

    int16_t interior = !(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR);

    if (group->GetFacesForLinking(seg, &interiorHit->t, &interiorFace, &groundHit->t, &groundFace)) {
        if (interiorFace != -1) {
            interiorHit->mapObjDef = mapObjDef;
            interiorHit->group = mapObjDefGroup;
            interiorHit->faceIndex = interiorFace;
            interiorHit->interior = interior;
        }

        if (groundFace != -1) {
            groundHit->faceIndex = groundFace;
            groundHit->mapObjDef = mapObjDef;
            groundHit->group = mapObjDefGroup;
            groundHit->interior = interior;
        }
    }

    if (!interior) {
        return;
    }

    float t = 1.05f;
    int32_t groups[2];

    if (mapObj->VectorIntersectPortals(mapObjDefGroup->groupNum, seg, &t, groups) && t - interiorHit->t < 0.0001f) {
        interiorHit->mapObjDef = mapObjDef;
        CMapObjDefGroup* portalGroup = mapObjDef->defGroups[groups[0]];
        interiorHit->t = t;
        interiorHit->group = portalGroup;
        interiorHit->faceIndex = -1;
        interiorHit->interior = !(mapObj->GetGroup(portalGroup->groupNum, 0)->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR);
    }
}

// VERIFY: e5163286 manual
// OFFSET: 0x007C1F20
void CMap::FreeBaseObjLinksInBounds(CAaBox* box) {
    for (CMapEntity* entity = CMap::entityList.Head(); entity; entity = CMap::entityList.Next(entity)) {
        if (box->t.x >= entity->bbox.b.x && box->t.y >= entity->bbox.b.y && box->t.z >= entity->bbox.b.z && box->b.x <= entity->bbox.t.x && box->b.y <= entity->bbox.t.y && box->b.z <= entity->bbox.t.z) {
            CMapBaseObjLink* link = entity->m_parentLinkList.Head();

            while (link) {
                CMapBaseObjLink* next = entity->m_parentLinkList.Next(link);
                CMap::FreeBaseObjLink(link);
                link = next;
            }
        }
    }
}

// VERIFY: 86bfa752 auto
// OFFSET: 0x007C1FF0
void CMap::LinkObjectToMapObjDefGroup(CMapStaticEntity* object, CMapObjDefGroup* mapObjDefGroup) {
    CMapBaseObjLink* link = CMap::AllocBaseObjLink(object);
    link->ref = mapObjDefGroup;

    if (object->GetType() & CMapBaseObj::Type_Entity) {
        if (object->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_COLLIDABLE) {
            mapObjDefGroup->entityLinkList.LinkToHead(link);
            return;
        }

        mapObjDefGroup->entityLinkList.LinkToTail(link);
    } else if (object->GetType() & CMapBaseObj::Type_DoodadDef) {
        mapObjDefGroup->doodadDefLinkList.LinkToTail(link);
    } else {
        STORM_ASSERT(0);
    }
}

// VERIFY: d4db675a auto
// OFFSET: 0x007C2040
bool CMap::LinkObjectToMapExterior(CMapStaticEntity* object) {
    bool linked = false;

    if (CMap::bDungeon) {
        return false;
    }

    float maxX = -(object->bbox.t.x - HALF_WORLD_SIZE);
    float maxY = -(object->bbox.t.y - HALF_WORLD_SIZE);
    float minX = -(object->bbox.b.x - HALF_WORLD_SIZE);

    int32_t lastCol = CMath::fint_(-(object->bbox.b.y - HALF_WORLD_SIZE) * OO_COORD_TO_CHUNK - 0.5f);
    int32_t lastRow = CMath::fint_(minX * OO_COORD_TO_CHUNK - 0.5f);
    int32_t firstCol = CMath::fint_(maxY * OO_COORD_TO_CHUNK - 0.5f);
    int32_t firstRow = CMath::fint_(maxX * OO_COORD_TO_CHUNK - 0.5f);

    for (int32_t row = firstRow; row <= lastRow; row++) {
        for (int32_t col = firstCol; col <= lastCol; col++) {
            CMapArea* area = CMap::GetAreaForChunk(col, row);

            if (!area || area->asyncObject) {
                continue;
            }

            CMapChunk* chunk = area->GetChunk(col, row);

            if (!chunk || chunk->bbox.b.z > object->bbox.t.z) {
                continue;
            }

            CMapBaseObjLink* link = CMap::AllocBaseObjLink(object);
            link->ref = chunk;

            if (object->GetType() & CMapBaseObj::Type_Entity) {
                if (object->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_COLLIDABLE) {
                    chunk->entityLinkList.LinkToHead(link);
                } else {
                    chunk->entityLinkList.LinkToTail(link);
                }
            } else if (object->GetType() & CMapBaseObj::Type_DoodadDef) {
                chunk->doodadDefLinkList.LinkToTail(link);
            } else {
                STORM_ASSERT(0);
            }

            object->flags = static_cast<MapObjFlag>(object->flags | MAPOBJ_FLAG_EXTERIOR);
            linked = true;
        }
    }

    return linked;
}

// VERIFY: 4d233b7e manual
// OFFSET: 0x007C25D0
bool CMap::LinkIntersectMapObjDef(CMapObjDef* mapObjDef, C3Vector& start, C3Vector& end, C3Vector& mid, MapObjIntersectData* interiorHit, MapObjIntersectData* groundHit) {
    CMapObj* mapObj = mapObjDef->mapObj;

    if (!mapObj) {
        return false;
    }

    C3Vector localStart = start * mapObjDef->invMat;
    C3Vector localEnd = end * mapObjDef->invMat;
    C3Vector localMid = mid * mapObjDef->invMat;

    uint32_t noDepthSort = mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT;

    for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link; link = mapObjDef->groupLinkList.Next(link)) {
        CMapObjDefGroup* group = static_cast<CMapObjDefGroup*>(link->owner);
        uint32_t groupFlags = mapObj->GetGroupFlags(group->groupNum);

        if (!(groupFlags & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x400000 | CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE)) && mapObj->TestGroupBounds(localStart, localEnd, group->groupNum) && ((!noDepthSort && (groupFlags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) || mapObj->TestGroupBounds(localMid, group->groupNum))) {
            CMap::LinkIntersectMapObjDefGroup(mapObjDef, group, localStart, localEnd, &interiorHit[noDepthSort == 0], &groundHit[noDepthSort == 0]);
        }
    }

    return true;
}

// VERIFY: c04d5774 manual
// OFFSET: 0x007C2700
bool CMap::LinkIntersectMapObjDefs(C3Vector& start, C3Vector& end, C3Vector& mid, MapObjIntersectData* interiorHit, MapObjIntersectData* groundHit, CMapChunk* chunk) {
    groundHit[0].t = 1.05f;
    groundHit[0].mapObjDef = nullptr;
    groundHit[1].t = 1.05f;
    groundHit[1].mapObjDef = nullptr;
    interiorHit[0].t = 1.05f;
    interiorHit[0].mapObjDef = nullptr;
    interiorHit[1].t = 1.05f;
    interiorHit[1].mapObjDef = nullptr;

    if (chunk) {
        for (CMapBaseObjLink* link = chunk->mapObjDefLinkList.Head(); link; link = chunk->mapObjDefLinkList.Next(link)) {
            CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(link->owner);

            if (!(mapObjDef->flags & MAPOBJ_FLAG_DISABLED) && mapObjDef->TestAABox(start, end)) {
                CMap::LinkIntersectMapObjDef(mapObjDef, start, end, mid, interiorHit, groundHit);
            }
        }
    } else {
        for (CMapObjDef* mapObjDef = CMap::mapObjDefHash.m_fulllist.Head(); mapObjDef; mapObjDef = CMap::mapObjDefHash.Next(mapObjDef)) {
            if (!(mapObjDef->flags & MAPOBJ_FLAG_DISABLED) && mapObjDef->TestAABox(start, end)) {
                CMap::LinkIntersectMapObjDef(mapObjDef, start, end, mid, interiorHit, groundHit);
            }
        }
    }

    if (!interiorHit[0].mapObjDef && groundHit[0].mapObjDef) {
        interiorHit[0] = groundHit[0];
    }

    if (!interiorHit[1].mapObjDef && groundHit[1].mapObjDef) {
        interiorHit[1] = groundHit[1];
    }

    if (!interiorHit[0].mapObjDef) {
        if (!interiorHit[1].mapObjDef) {
            return false;
        }

        interiorHit[0] = interiorHit[1];
        groundHit[0] = groundHit[1];
        interiorHit[1].mapObjDef = nullptr;
        groundHit[1].mapObjDef = nullptr;
    }

    if (!groundHit[0].mapObjDef) {
        groundHit[0] = interiorHit[0];
        groundHit[0].faceIndex = -1;
    }

    if (!groundHit[1].mapObjDef) {
        groundHit[1] = interiorHit[1];
        groundHit[1].faceIndex = -1;
    }

    return true;
}

// VERIFY: fbe3b25a manual
// OFFSET: 0x007C28F0
void CMap::LinkStaticEntity(CMapStaticEntity* entity, C3Vector& top, C3Vector& bottom, C3Vector& mid, int32_t& outInterior, int32_t& outHit, MapObjIntersectData* interiorHit, MapObjIntersectData* groundHit) {
    float height = 100000.0f;
    float terrainT = 2.0f;

    interiorHit[0].mapObjDef = nullptr;
    groundHit[0].mapObjDef = nullptr;
    interiorHit[1].mapObjDef = nullptr;
    groundHit[1].mapObjDef = nullptr;

    CMapChunk* chunk = nullptr;
    bool terrain = false;

    if (!CMap::bDungeon) {
        terrain = CMap::LinkStaticEntityGetChunk(top, &height, &chunk);
        terrainT = (top.z - height) * 0.001f;

        if (terrainT < 0.0f) {
            terrain = false;
        }
    }

    bool hit;

    if (entity->flags & MAPOBJ_FLAG_NO_MAPOBJ_LINK) {
        hit = false;
    } else {
        hit = CMap::LinkIntersectMapObjDefs(top, bottom, mid, interiorHit, groundHit, nullptr);
    }

    if (!terrain && !hit) {
        top = entity->visCenter;
        bottom = entity->visCenter;
        bottom.z = bottom.z + 1000.0f;
        CMap::LinkIntersectMapObjDefs(top, bottom, mid, interiorHit, groundHit, nullptr);
    }

    if (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LINK_MULTIPLE_WMO_GROUPS) {
        interiorHit[1].mapObjDef = nullptr;
        groundHit[1].mapObjDef = nullptr;
    }

    if (terrain) {
        if (terrainT < interiorHit[0].t) {
            interiorHit[0].mapObjDef = nullptr;
            groundHit[0].mapObjDef = nullptr;
        }

        if (terrainT < interiorHit[1].t) {
            interiorHit[1].mapObjDef = nullptr;
            groundHit[1].mapObjDef = nullptr;
        }
    }

    outInterior = 0;
    outHit = 0;

    if (interiorHit[0].mapObjDef) {
        outHit = 1;
    }

    if (interiorHit[1].mapObjDef) {
        outHit = 1;
    }

    if (interiorHit[0].mapObjDef) {
        outInterior = interiorHit[0].interior;
    } else if (interiorHit[1].mapObjDef) {
        outInterior = interiorHit[1].interior;
    }
}

// VERIFY: d35a4a66 manual
// OFFSET: 0x007C2F80
void CMap::LinkStaticEntity(CMapStaticEntity* entity) {
    CMapBaseObjLink* link = entity->m_parentLinkList.Head();

    while (link) {
        CMapBaseObjLink* next = entity->m_parentLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    if (entity->GetType() & CMapBaseObj::Type_Entity) {
        static_cast<CMapEntity*>(entity)->groundType = -1;
    }

    if (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_LINK_MULTIPLE_WMO_GROUPS) {
        CMap::LinkStaticEntityMultiple2(entity);
    } else {
        CMap::LinkStaticEntitySingle2(entity);
    }
}

// VERIFY: 04f6c26e manual
// OFFSET: 0x007C3150
void CMap::PurgeMapObjDefGroup(CMapObjDefGroup* mapObjDefGroup) {
    for (CMapBaseObjLink* link = mapObjDefGroup->doodadDefLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDefGroup->doodadDefLinkList.Next(link);
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);
        CMap::FreeBaseObjLink(link);

        if (!(doodadDef->flags & MAPOBJ_FLAG_IN_MAPOBJ)) {
            CMapDoodadDef::Purge(doodadDef);
        }

        link = next;
    }

    for (CMapBaseObjLink* link = mapObjDefGroup->entityLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDefGroup->entityLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    for (CMapBaseObjLink* link = mapObjDefGroup->lightLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDefGroup->lightLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    for (CMapBaseObjLink* link = mapObjDefGroup->unkLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDefGroup->unkLinkList.Next(link);
        CMap::FreeBaseObjLink(link);
        link = next;
    }

    CMap::FreeMapObjDefGroup(mapObjDefGroup);
}

// VERIFY: e0cd9ea4 manual
// OFFSET: 0x007C3250
void CMap::PurgeMapObjDef(CMapObjDef* mapObjDef) {
    if (mapObjDef->m_refCount) {
        return;
    }

    for (CMapBaseObjLink* link = mapObjDef->groupLinkList.Head(); link;) {
        CMapBaseObjLink* next = mapObjDef->groupLinkList.Next(link);
        CMapObjDefGroup* mapObjDefGroup = static_cast<CMapObjDefGroup*>(link->owner);
        CMap::FreeBaseObjLink(link);
        CMap::PurgeMapObjDefGroup(mapObjDefGroup);
        link = next;
    }

    if (mapObjDef->defGroups.m_count == 0xFFFFFFFF) {
        mapObjDef->defGroups.m_dynamic.m_count = 0;
    } else {
        mapObjDef->defGroups.m_count = 0;
    }

    for (uint32_t i = 0; i < mapObjDef->lightsArray.m_count; i++) {
        if (mapObjDef->lightsArray.m_data[i]) {
            CMap::DestroyLight(mapObjDef->lightsArray.m_data[i]);
        }
    }

    mapObjDef->lightsArray.m_count = 0;
    CMapObj::Delete(mapObjDef->mapObj);
    mapObjDef->mapObj = nullptr;
    CMap::FreeMapObjDef(mapObjDef);

    DayNight::DNInfo* info = DayNight::GetInfo();

    if (info->interiorMapObjDef == mapObjDef) {
        info->interiorMapObjDef = nullptr;
        info->interiorFogBlend = 0.0f;
        info->interiorGroups.m_count = 0;
    }
}

// INLINED
void CMap::RemoveAreaFromTable(const CMapArea* area) {
    int32_t index = CMap::GetAreaIndex(area->index.x, area->index.y);
    STORM_ASSERT(CMap::m_areaTable[index] == area);
    CMap::m_areaTable[index] = nullptr;
}

// VERIFY: ad81d8da auto
// OFFSET: 0x007C3700
void CMap::PurgeArea(CMapArea* area) {
    CMap::RemoveAreaFromTable(area);
    area->Purge();
    CMap::FreeArea(area);
}

// VERIFY: e2dae8ec manual
// OFFSET: 0x007C3730
void CMap::PurgeMaps() {
    CMapBaseObjLink* link = CMap::areaLinkList.Head();

    while (link) {
        CMapBaseObjLink* next = CMap::areaLinkList.Next(link);
        CMapArea* area = static_cast<CMapArea*>(link->owner);
        CMap::FreeBaseObjLink(link);
        CMap::RemoveAreaFromTable(area);
        area->Purge();
        CMap::FreeArea(area);
        link = next;
    }

    for (uint32_t i = 0; i < 4096; i++) {
        if (CMap::areaMedArray[i]) {
            CMap::FreeAreaMed(CMap::areaMedArray[i]);
            CMap::areaMedArray[i] = nullptr;
        }
    }

    CMap::s_lowDetail.Purge();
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

// VERIFY: 6db55b9e manual
// OFFSET: 0x007D9990
CTexture* CMap::LoadTexture(const char* fileName) {
    CStatus status;
    CTexture* texture = TextureCreate(fileName, CGxTexFlags(GxTex_LinearMipLinear, 1, 1, 0, 0, 0, 1), &status, 0);
    SysMsgAdd(&status);

    if (!texture) {
        DebugLog("Failed to load texture: %s\n", fileName);
    }

    return texture;
}

// VERIFY: fedf0bee auto
// OFFSET: 0x007D9A20
void CMap::LoadArea(CMapArea* area) {
    char fileName[256];
    SStrPrintf(fileName, sizeof(fileName), "%s\\%s_%d_%d.adt", CMap::mapPath, CMap::mapName, area->index.x, area->index.y);
    area->Load(fileName);
}

// VERIFY: a0b22da5 auto
// OFFSET: 0x007D9A70
CMapArea* CMap::PrepareArea(int32_t areaIndexX, int32_t areaIndexY) {
    STORM_ASSERT(CMap::m_areaInfo[areaIndexY * 64 + areaIndexX].flags & SMAreaInfo::FLAG_EXISTS); // 12213: "areaInfo[index].flags & SMAreaInfo::FLAG_EXISTS"

    CMapArea* area = CMap::AllocArea();
    CMapBaseObjLink* link = CMap::AllocBaseObjLink(area);
    CMap::areaLinkList.LinkToTail(link);

    area->tileChunkIndex.x = MAP_CHUNKS_PER_AREA_AXIS * areaIndexX;
    area->index.y = areaIndexY;
    area->flags = MAPOBJ_FLAG_NONE;
    area->index.x = areaIndexX;
    area->tileChunkIndex.y = MAP_CHUNKS_PER_AREA_AXIS * areaIndexY;

    area->topLeft2.x = HALF_WORLD_SIZE - area->tileChunkIndex.y * 33.333332f;
    area->bounds.t.x = area->topLeft2.x;
    area->topLeft2.y = area->tileChunkIndex.x * -33.333332f + HALF_WORLD_SIZE;
    area->bounds.t.y = area->topLeft2.y;
    area->bounds.b.x = area->topLeft2.x - MD_AREA_POLY_SIZE;
    area->bounds.b.y = area->topLeft2.y - MD_AREA_POLY_SIZE;

    int32_t index = CMap::GetAreaIndex(areaIndexX, areaIndexY);
    // 12213: "CMap::m_areaTable[index] == __null"
    STORM_ASSERT(CMap::m_areaTable[index] == nullptr);
    CMap::m_areaTable[index] = area;

    return area;
}

// VERIFY: 7a1bc3ec manual
// OFFSET: 0x007A0490
int32_t CMap::QueryAreaIdTerrain(const C3Vector* pos) {
    float x = -(pos->x - HALF_WORLD_SIZE);
    float y = -(pos->y - HALF_WORLD_SIZE) * OO_COORD_TO_CHUNK;
    int32_t cellY = CMath::fint_(y - 0.5f);
    x = x * OO_COORD_TO_CHUNK;
    int32_t cellX = CMath::fint_(x - 0.5f);
    CMapArea* area = CMap::GetAreaForChunk(cellY, cellX);

    if (!area || area->asyncObject) {
        return 0;
    }

    CMapChunk* chunk = area->GetChunk(cellY, cellX);

    if (!chunk) {
        return 0;
    }

    return chunk->areaId;
}

// VERIFY: 0728f3ec auto
// OFFSET: 0x009905C0
const LiquidTypeRec* GetLiquidTypeRecForArea(uint32_t areaId, uint16_t liquidType) {
    if (!liquidType) {
        return nullptr;
    }

    if (areaId && liquidType < NUM_BASIC_LIQUID_TYPES) {
        uint32_t index = (liquidType - 1) & 3;
        AreaTableRec* area = g_areaTableDB.GetRecord(areaId);

        if (area) {
            if (!area->m_liquidTypeID[index] && area->m_parentAreaID) {
                area = g_areaTableDB.GetRecord(area->m_parentAreaID);
            }

            if (area && area->m_liquidTypeID[index]) {
                return g_liquidTypeDB.GetRecord(area->m_liquidTypeID[index]);
            }
        }
    }

    return g_liquidTypeDB.GetRecord(liquidType);
}

// VERIFY: 44408b24 auto
// OFFSET: 0x00990530
static int32_t CompareWMOAreaRec(const void* a, const void* b) {
    const WMOAreaTableRec* ra = static_cast<const WMOAreaTableRec*>(a);
    const WMOAreaTableRec* rb = static_cast<const WMOAreaTableRec*>(b);
    int32_t result = ra->m_wmoid - rb->m_wmoid;

    if (!result) {
        result = ra->m_nameSetID - rb->m_nameSetID;

        if (!result) {
            return ra->m_wmogroupID - rb->m_wmogroupID;
        }
    }

    return result;
}

// VERIFY: 5bad450c auto
// OFFSET: 0x00990560
WMOAreaTableRec* GetWMOAreaRec(int32_t wmoId, int32_t nameSet, int32_t groupId) {
    WMOAreaTableRec key;
    key.m_nameSetID = nameSet;
    key.m_wmoid = wmoId;
    key.m_wmogroupID = groupId;
    return static_cast<WMOAreaTableRec*>(bsearch(&key, g_wmoAreaTableDB.GetNumRecords() <= 0 ? nullptr : g_wmoAreaTableDB.m_records, g_wmoAreaTableDB.GetNumRecords(), sizeof(WMOAreaTableRec), CompareWMOAreaRec));
}

// VERIFY: 10d86f1c auto
// OFFSET: 0x0077F8B0
int32_t CMap::QueryFlightBounds(const C3Vector& pos, float* height) {
    return CMap::GetFlightBounds(pos, height, 0);
}

// VERIFY: 680c26b6 manual
// OFFSET: 0x007A0530
bool CMap::QueryGroundTypeTerrain(C3Vector* pos, uint32_t* groundType) {
    float y = -(pos->y - HALF_WORLD_SIZE);
    float x = -(pos->x - HALF_WORLD_SIZE);

    if (y < 0.0f || x < 0.0f || y >= 34133.332f || x >= 34133.332f) {
        return false;
    }

    float cellYf = x * OO_COORD_TO_SUBCHUNK;
    float cellXf = y * OO_COORD_TO_SUBCHUNK;
    int32_t cellY = CMath::fint_(cellYf - 0.5f);
    int32_t cellX = CMath::fint_(cellXf - 0.5f);

    CMapArea* area = CMap::GetLoadedArea((cellX >> MAP_CELL_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK, (cellY >> MAP_CELL_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK);

    if (!area) {
        return false;
    }

    CMapChunk* chunk = area->GetChunkForCell(cellX, cellY);

    if (!chunk) {
        return false;
    }

    int32_t col = cellX & MAP_CELL_INDEX_MASK;
    int32_t row = cellY & MAP_CELL_INDEX_MASK;

    if (chunk->header->holes & CMap::s_holeMask[4 * (row >> 1) + (col >> 1)]) {
        return false;
    }

    uint32_t layer = (CMap::s_2bitSplatMask[col] & chunk->predTex[row]) >> CMap::s_2bitSplatShft[col];
    GroundEffectTextureRec* rec = g_groundEffectTextureDB.GetRecord(chunk->layers[layer].effectId);

    if (!rec) {
        return false;
    }

    *groundType = rec->m_sound;
    return true;
}

// VERIFY: ddd4e04d manual
// OFFSET: 0x0079D2B0
void CMap::QueryLiquidSounds(C3Vector* pos, float radius, TSGrowableArray<World::LiquidQueryResult>& results) {
    float mx = -(pos->y - HALF_WORLD_SIZE);
    float my = -(pos->x - HALF_WORLD_SIZE);
    STORM_ASSERT(mx >= 0.0f && my >= 0.0f);
    // 12213: "mx < ((64*16)*((150.0f/36.0f)*8)) && my < ((64*16)*((150.0f/36.0f)*8))"
    STORM_ASSERT(mx < 2.0f * HALF_WORLD_SIZE && my < 2.0f * HALF_WORLD_SIZE);

    int32_t cellY = CMath::fint_(mx * OO_COORD_TO_SUBCHUNK - 0.5f);
    int32_t cellX = CMath::fint_(my * OO_COORD_TO_SUBCHUNK - 0.5f);

    CAaSphere sphere;
    sphere.c.x = pos->x;
    sphere.c.y = pos->y;
    sphere.c.z = 0.0f;
    sphere.r = radius;

    int32_t areaRow = (cellX >> MAP_CELL_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK;
    int32_t areaCol = (cellY >> MAP_CELL_TO_AREA_SHIFT) & MAP_AREA_INDEX_MASK;
    int32_t minRow = areaRow - 1 > 0 ? areaRow - 1 : 0;
    int32_t maxRow = areaRow + 1 >= MAP_AREAS_PER_AXIS - 1 ? MAP_AREAS_PER_AXIS - 1 : areaRow + 1;
    int32_t minCol = areaCol - 1 > 0 ? areaCol - 1 : 0;
    int32_t maxCol = areaCol + 1 >= MAP_AREAS_PER_AXIS - 1 ? MAP_AREAS_PER_AXIS - 1 : areaCol + 1;

    for (int32_t row = minRow; row <= maxRow; row++) {
        for (int32_t col = minCol; col <= maxCol; col++) {
            CMapArea* area = CMap::GetArea(col, row);

            if (!area || area->asyncObject) {
                continue;
            }

            CAaBox box;
            box.b.x = area->topLeft2.x - MD_AREA_POLY_SIZE;
            box.b.y = area->topLeft2.y - MD_AREA_POLY_SIZE;
            box.b.z = 0.0f;
            box.t.x = area->topLeft2.x;
            box.t.y = area->topLeft2.y;
            box.t.z = 0.0f;

            if (NTempest::Intersect2d(box, sphere, NTempest::SOLID_BOTH)) {
                area->QueryLiquidSounds(pos, radius, results);
            }
        }
    }
}

// STATIC: 0x00AEDF58
static const uint32_t s_flightTriangles[8][3] = {
    { 3, 0, 4 },
    { 0, 1, 4 },
    { 1, 2, 4 },
    { 2, 5, 4 },
    { 5, 8, 4 },
    { 8, 7, 4 },
    { 7, 6, 4 },
    { 6, 3, 4 },
};

// STATIC: 0x00AEDFB8
static const float s_flightVertices[9][2] = {
    { 0.0f, 0.0f },
    { 0.0f, -266.66666f },
    { 0.0f, -MD_AREA_POLY_SIZE },
    { -266.66666f, 0.0f },
    { -266.66666f, -266.66666f },
    { -266.66666f, -MD_AREA_POLY_SIZE },
    { -MD_AREA_POLY_SIZE, 0.0f },
    { -MD_AREA_POLY_SIZE, -266.66666f },
    { -MD_AREA_POLY_SIZE, -MD_AREA_POLY_SIZE },
};

// VERIFY: b2919fa1 manual
// OFFSET: 0x007AD700
int32_t CMap::GetFlightBounds(const C3Vector& pos, float* height, int32_t which) {
    if (CMap::bDungeon) {
        return 0;
    }

    int32_t layer = which == 1 ? 9 : 0;
    float x = -(pos.x - HALF_WORLD_SIZE);
    float y = -(pos.y - HALF_WORLD_SIZE) * 0.00375f;
    int32_t cellY = CMath::fint_(y - 0.5f);
    x = x * 0.00375f;
    int32_t cellX = CMath::fint_(x - 0.5f);

    CMapArea* area = CMap::GetArea(cellY >> 1, cellX >> 1);

    if (!area || area->asyncObject || !area->flyingBbox) {
        return 0;
    }

    int16_t* bounds = area->flyingBbox;
    float dx = pos.x - area->topLeft2.x;
    float dy = pos.y - area->topLeft2.y;
    uint32_t triangle;

    if (cellY & 1) {
        if (cellX & 1) {
            triangle = dy < dx ? 4 : 5;
        } else {
            triangle = dy < -MD_AREA_POLY_SIZE - dx ? 3 : 2;
        }
    } else {
        if (cellX & 1) {
            triangle = dy < -MD_AREA_POLY_SIZE - dx ? 6 : 7;
        } else {
            triangle = dy < dx ? 1 : 0;
        }
    }

    uint32_t a = s_flightTriangles[triangle][0];
    uint32_t b = s_flightTriangles[triangle][1];
    uint32_t c = s_flightTriangles[triangle][2];

    float ax = s_flightVertices[a][0];
    float ay = s_flightVertices[a][1];
    float az = static_cast<float>(bounds[layer + a]);
    float bx = s_flightVertices[b][0];
    float by = s_flightVertices[b][1];
    float bz = static_cast<float>(bounds[layer + b]);
    float cx = s_flightVertices[c][0];
    float cy = s_flightVertices[c][1];
    float cz = static_cast<float>(bounds[layer + c]);

    float e1x = bx - ax;
    float e1y = by - ay;
    float e1z = bz - az;
    float e2x = cx - ax;
    float e2y = cy - ay;
    float e2z = cz - az;

    C3Vector normal(e1y * e2z - e1z * e2y, e1z * e2x - e2z * e1x, e1x * e2y - e1y * e2x);
    normal.Normalize();

    *height = (normal.y * dy - (ax * normal.x + ay * normal.y + az * normal.z) + normal.x * dx) * (-1.0f / normal.z);
    return 1;
}

// VERIFY: aa1eecbc auto
// OFFSET: 0x007AD940
void CMap::QueryDoodadDefHitTests(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* list, const C3Vector& start, const C3Vector& end) {
    for (CMapBaseObjLink* link = list->Head(); link; link = list->Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if (doodadDef->queryTag == CMap::s_queryTag || doodadDef->collisionGuid) {
            continue;
        }

        if ((doodadDef->flags & MAPOBJ_FLAG_NO_HITTEST) || !(doodadDef->flags & MAPOBJ_FLAG_PREPARED)) {
            continue;
        }

        CM2Model* model = doodadDef->model;

        if (!model) {
            continue;
        }

        if (start.x > doodadDef->bbox.t.x || start.x < doodadDef->bbox.b.x || start.y > doodadDef->bbox.t.y || start.y < doodadDef->bbox.b.y || end.z > doodadDef->bbox.t.z || start.z < doodadDef->bbox.b.z) {
            continue;
        }

        STORM_ASSERT(model->m_scene->IsHitTesting()); // 12213: "m_scene->IsHitTesting()"

        if (model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) {
            if (!model->m_hitTestPrev) {
                model->m_hitTestPrev = &model->m_scene->m_hitList;
                model->m_hitTestNext = model->m_scene->m_hitList;
                model->m_scene->m_hitList = model;

                if (model->m_hitTestNext) {
                    model->m_hitTestNext->m_hitTestPrev = &model->m_hitTestNext;
                }
            }

            model->m_hitTestMode = CM2Model::HIT_TEST_COLLISION;
            model->m_hitTestGroup = 0;
            model->m_hitTestOwner = doodadDef;
        }

        doodadDef->queryTag = CMap::s_queryTag;
    }
}

// VERIFY: 50db1a05 manual
// OFFSET: 0x007ADA80
void CMap::VectorIntersectMapObjs(CMapChunk* chunk, const C3Vector& start, const C3Vector& end, float* t) {
    float invHeight = 1.0f / (start.z - end.z);

    if (chunk) {
        float hitT = 1.0f;

        for (CMapBaseObjLink* link = chunk->mapObjDefLinkList.Head(); link; link = chunk->mapObjDefLinkList.Next(link)) {
            CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(link->owner);

            if (mapObjDef->flags & (MAPOBJ_FLAG_NO_HITTEST | MAPOBJ_FLAG_NO_DEPTH_SORT)) {
                continue;
            }

            CMapObj* mapObj = mapObjDef->mapObj;

            if (!mapObj) {
                continue;
            }

            C3Vector localStart = start * mapObjDef->invMat;
            C3Vector localEnd = end * mapObjDef->invMat;

            if (mapObj->TestBounds(localStart, localEnd)) {
                float normalDot = 0.0f;

                if (mapObj->VectorIntersect(localStart, localEnd, WORLD_QUERY_RENDER_MASK | WORLD_QUERY_LIQUID, 0, &hitT, nullptr, mapObjDef, &normalDot, nullptr) && hitT < *t) {
                    *t = hitT;

                    if (normalDot >= 0.0f) {
                        *t = hitT - ((1.0f - normalDot * invHeight) * invHeight + invHeight);

                        if (*t < 0.0f) {
                            *t = 0.0f;
                        }
                    }
                }
            }

            for (CMapBaseObjLink* groupLink = mapObjDef->groupLinkList.Head(); groupLink; groupLink = mapObjDef->groupLinkList.Next(groupLink)) {
                CMapObjDefGroup* group = static_cast<CMapObjDefGroup*>(groupLink->owner);

                if (start.x <= group->aaBox.t.x && start.x >= group->aaBox.b.x && start.y <= group->aaBox.t.y && start.y >= group->aaBox.b.y && end.z <= group->aaBox.t.z && start.z >= group->aaBox.b.z) {
                    CMap::QueryDoodadDefHitTests(&group->doodadDefLinkList, start, end);
                }
            }
        }

        return;
    }

    float hitT = 1.0f;

    for (CMapBaseObjLink* link = CMap::mapObjDefLinkList.Head(); link; link = CMap::mapObjDefLinkList.Next(link)) {
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(link->owner);

        if (mapObjDef->flags & MAPOBJ_FLAG_NO_HITTEST) {
            continue;
        }

        CMapObj* mapObj = mapObjDef->mapObj;

        if (!mapObj) {
            continue;
        }

        C3Vector localStart = start * mapObjDef->invMat;
        C3Vector localEnd = end * mapObjDef->invMat;

        if (mapObj->TestBounds(localStart, localEnd)) {
            float normalDot = 0.0f;

            if (mapObj->VectorIntersect(const_cast<C3Vector&>(start), const_cast<C3Vector&>(end), WORLD_QUERY_RENDER_MASK | WORLD_QUERY_LIQUID, 0, &hitT, nullptr, mapObjDef, &normalDot, nullptr) && hitT < *t) {
                *t = hitT;

                if (normalDot >= 0.0f) {
                    *t = hitT - ((1.0f - normalDot * invHeight) * invHeight + invHeight);

                    if (*t < 0.0f) {
                        *t = 0.0f;
                    }
                }
            }
        }

        for (CMapBaseObjLink* groupLink = mapObjDef->groupLinkList.Head(); groupLink; groupLink = mapObjDef->groupLinkList.Next(groupLink)) {
            CMapObjDefGroup* group = static_cast<CMapObjDefGroup*>(groupLink->owner);

            if (start.x <= group->aaBox.t.x && start.x >= group->aaBox.b.x && start.y <= group->aaBox.t.y && start.y >= group->aaBox.b.y && end.z <= group->aaBox.t.z && start.z >= group->aaBox.b.z) {
                CMap::QueryDoodadDefHitTests(&group->doodadDefLinkList, start, end);
            }
        }
    }
}

// VERIFY: c6ec57f9 manual
// OFFSET: 0x007ADE10
bool CMap::QueryHeight(const C3Vector& position, float range, float* height) {
    if (range < 0.01f) {
        return false;
    }

    CMap::s_queryTag++;
    float bestHeight = -100000.0f;
    bool found = false;
    CMapChunk* chunk = nullptr;

    if (!CMap::bDungeon) {
        float chunkY = -(position.y - HALF_WORLD_SIZE) * OO_COORD_TO_SUBCHUNK;
        float chunkX = OO_COORD_TO_SUBCHUNK * -(position.x - HALF_WORLD_SIZE);
        int32_t cellY = CMath::fint_(chunkY - 0.5f);
        int32_t cellX = CMath::fint_(chunkX - 0.5f);
        CMapArea* area = CMap::GetAreaForCell(cellY, cellX);

        if (!area || area->asyncObject) {
            return false;
        }

        chunk = area->GetChunkForCell(cellY, cellX);

        if (chunk) {
            float liquidHeight = 0.0f;
            C2Vector chunkPos(chunkY, chunkX);
            C3Vector pos = position;
            found = CMap::GetHeightTerrain(chunk, pos, cellY, cellX, &bestHeight);

            if (chunk->GetLiquidHeight(chunkPos, &liquidHeight) && liquidHeight > bestHeight) {
                bestHeight = liquidHeight;
            }
        }
    }

    C3Vector top(position.x, position.y, position.z + range);
    C3Vector bottom(position.x, position.y, position.z - range);
    World::s_m2Scene->BeginHitTest();
    float t = 1.0f;
    CMap::VectorIntersectMapObjs(chunk, top, bottom, &t);

    if (chunk) {
        CMap::QueryDoodadDefHitTests(&chunk->doodadDefLinkList, top, bottom);
    }

    World::s_m2Scene->EndHitTestCollisionWorld(top, bottom, t);

    if (t >= 1.0f) {
        if (found) {
            *height = bestHeight;
            return true;
        }

        return false;
    }

    *height = top.z - t * (range + range);

    if (bestHeight > *height) {
        *height = bestHeight;
    }

    return true;
}

// VERIFY: 5c4ccdae manual
// OFFSET: 0x0079FCC0
void CMap::RenderFootprints() {
    if (!(CWorld::enables & Enables::Enable_Footprints)) {
        return;
    }

    uint32_t now = FrameTime::s_curTimeMs;
    uint32_t index = 0;
    CMapFootprint* footprints = &s_footprints[0][0];

    for (uint32_t n = 576; n; n--) {
        CMapFootprint* footprint = &footprints[index];

        if (footprint->m_vertices.Count()) {
            uint32_t elapsed = now - footprint->m_startTime;
            float fade = 1.0f - static_cast<float>(elapsed) * FOOTPRINT_FADEOUT_RATE;

            if (fade >= 0.0f) {
                float alpha = fade * 255.0f;
                int32_t value = CMath::fint_(alpha - 0.5f);
                footprint->m_alpha = value < MAXALPHA ? CMath::fint_(alpha - 0.5f) : MAXALPHA;
                CMapFootprintTexture& texture = s_footprintTextures.m_data[footprint->m_textureIndex];
                texture.m_footprintIndices.Add(1, &index);
                texture.m_vertexCount += footprint->m_vertices.Count();
            } else {
                footprint->m_vertices.SetCount(0);
            }
        }

        if (++index >= 576) {
            index = 0;
        }
    }

    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->RsSet(GxRs_Texture1, ProjectTex2dGetModFadeTex());
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[2]));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_PolygonOffset, CWorldParam::cvar_footstepBias->m_floatValue * 0.0039063096f);

    C44Matrix world;
    world.d0 = -CWorldScene::s_activeWorldView.x;
    world.d1 = -CWorldScene::s_activeWorldView.y;
    world.d2 = -CWorldScene::s_activeWorldView.z;
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, world);

    for (uint32_t t = 0; t < s_footprintTextures.Count(); t++) {
        CMapFootprintTexture& texture = s_footprintTextures.m_data[t];

        if (texture.m_vertexCount) {
            CGxTex* gxTex = TextureGetGxTex(texture.m_texture, 0, nullptr);

            if (gxTex) {
                CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPNCT2), texture.m_vertexCount);
                CGxVertexPNCT2* vertices = reinterpret_cast<CGxVertexPNCT2*>(g_theGxDevicePtr->BufLock(vertexBuf));
                CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, texture.m_vertexCount);
                uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
                uint16_t next = 0;

                for (uint32_t k = 0; k < texture.m_footprintIndices.Count(); k++) {
                    CMapFootprint* footprint = &footprints[texture.m_footprintIndices.m_data[k]];
                    CImVector color;
                    color.b = 0xFF;
                    color.g = 0xFF;
                    color.r = 0xFF;
                    color.a = static_cast<uint8_t>(footprint->m_alpha);

                    for (uint32_t v = 0; v < footprint->m_vertices.Count(); v++) {
                        CGxVertexPT0T1& src = footprint->m_vertices.m_data[v];
                        vertices->p.x = src.m_position.x;
                        vertices->p.y = src.m_position.y;
                        vertices->p.z = src.m_position.z;
                        vertices->n.x = 0.0f;
                        vertices->n.y = 0.0f;
                        vertices->n.z = 1.0f;
                        vertices->c = color;
                        vertices->tc[0].x = src.m_texture0.x;
                        vertices->tc[0].y = src.m_texture0.y;
                        vertices->tc[1].x = src.m_texture1.x;
                        vertices->tc[1].y = src.m_texture1.y;
                        *indices = next++;
                        vertices++;
                        indices++;
                    }
                }

                g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
                vertexBuf->m_hasData = 1;
                g_theGxDevicePtr->BufUnlock(indexBuf, 0);
                indexBuf->m_hasData = 1;
                GxPrimVertexPtr(vertexBuf, GxVBF_PNCT2);
                g_theGxDevicePtr->PrimIndexPtr(indexBuf);
                g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);

                CGxBatch batch;
                batch.m_primType = GxPrim_Triangles;
                batch.m_start = 0;
                batch.m_count = texture.m_vertexCount;
                batch.m_minIndex = 0;
                batch.m_maxIndex = static_cast<uint16_t>(texture.m_vertexCount - 1);
                g_theGxDevicePtr->Draw(&batch, 1);
            }
        }

        texture.m_footprintIndices.m_count = 0;
        texture.m_vertexCount = 0;
    }

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 6b4c3b7f auto
// OFFSET: 0x0079D460
void CMap::CreateWaterRipple(const C3Vector& pos, float facing, float size, float duration, float width, float growth, int32_t type, int32_t player) {
    if (CWorld::s_waterRipples && !World::s_waterLOD) {
        float alpha = 1.0f;

        if (width < 0.16666667f) {
            alpha = width * 6.0f;
        }

        WaterRipple::Create(pos, facing, size, alpha, duration, growth, type, player);
    }
}

// VERIFY: b6f5c768 auto
// OFFSET: 0x007B4A50
void CMap::SnapBaseObjToSubChunk(CMapBaseObj* baseObj, const C3Vector* position, float facing) {
    C44Matrix rotation = C44Matrix::RotationAroundZ(facing);
    CAaBox bounds(C3Vector(0.0f, 0.0f, 0.0f), C3Vector(0.0f, 0.0f, 0.0f));

    if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
        static_cast<CMapObjDef*>(baseObj)->mapObj->GetBounds(&bounds);
    } else {
        bounds = static_cast<CMapStaticEntity*>(baseObj)->model->GetBoundingBox();
    }

    float centerX = (bounds.t.x + bounds.b.x) * 0.5f;
    float centerY = (bounds.t.y + bounds.b.y) * 0.5f;
    float centerZ = (bounds.t.z + bounds.b.z) * 0.5f;
    bounds.t.x = bounds.t.x - centerX;
    bounds.t.y = bounds.t.y - centerY;
    bounds.t.z = bounds.t.z - centerZ;
    bounds.b.x = bounds.b.x - centerX;
    bounds.b.y = bounds.b.y - centerY;
    bounds.b.z = bounds.b.z - centerZ;
    CAaBox rotated(C3Vector(0.0f, 0.0f, 0.0f), C3Vector(0.0f, 0.0f, 0.0f));
    CWorldMath::TransformAABox(rotation, bounds, rotated);
    C3Vector* snapped = const_cast<C3Vector*>(position);
    float x = snapped->x + rotated.t.x;
    float y = snapped->y + rotated.t.y;
    int32_t cellX = CMath::fint_((x + SMOLTILE_SIZE) * OO_COORD_TO_SUBCHUNK - 0.5f);
    int32_t cellY = CMath::fint_((y + SMOLTILE_SIZE) * OO_COORD_TO_SUBCHUNK - 0.5f);
    snapped->x = snapped->x - (x - cellX * SMOLTILE_SIZE);
    snapped->y = snapped->y - (y - SMOLTILE_SIZE * cellY);
}

// VERIFY: 153db93c manual
// OFFSET: 0x007B58C0
void CMap::UpdateDoodadDef(CMapDoodadDef* doodadDef, const C3Vector* position, float facing) {
    doodadDef->position = *position;
    doodadDef->scale = 1.0f;
    doodadDef->mat = C44Matrix();
    doodadDef->mat.d0 = position->x;
    doodadDef->mat.d1 = position->y;
    doodadDef->mat.d2 = position->z;
    doodadDef->mat.RotateAroundZ(facing);
    CMap::UpdateDoodadDefBounds(doodadDef);
}

// VERIFY: 05946402 manual
// OFFSET: 0x007B5870
void CMap::UpdateDoodadDefTransform(CMapDoodadDef* doodadDef, const C44Matrix& matrix) {
    doodadDef->position.x = matrix.d0;
    doodadDef->position.y = matrix.d1;
    doodadDef->position.z = matrix.d2;
    doodadDef->scale = sqrtf(matrix.a2 * matrix.a2 + matrix.a1 * matrix.a1 + matrix.a0 * matrix.a0);
    doodadDef->mat = matrix;
    CMap::UpdateDoodadDefBounds(doodadDef);
}

// VERIFY: 7fce3415 manual
// OFFSET: 0x0079F760
void CMap::BuildFootprintMatrix(C44Matrix& matrix, const float* size, int32_t left, float facing) {
    if (left) {
        matrix.Scale(C3Vector(-1.0f, 1.0f, 1.0f));
    }

    if (size[1] <= size[0]) {
        if (size[0] > size[1]) {
            matrix.Scale(C3Vector(size[0] / size[1], 1.0f, 1.0f));
        }
    } else {
        matrix.Scale(C3Vector(1.0f, size[1] / size[0], 1.0f));
    }

    matrix.RotateAroundZ(-facing);
}

// VERIFY: a2657405 manual
// OFFSET: 0x0079FA70
void CMap::NewFootprint(int32_t textureId, const float* size, const C3Vector* position, float facing, int32_t left, int32_t terrainType, int32_t activePlayer) {
    if (static_cast<uint32_t>(textureId) >= s_footprintTextures.Count()) {
        return;
    }

    TerrainTypeRec* rec = g_terrainTypeDB.GetRecord(terrainType);

    if (!rec || !(rec->m_flags & TERRAIN_TYPE_FLAG_FOOTPRINTS)) {
        return;
    }

    CAaBox box;
    box.b = C3Vector(0.0f, 0.0f, 0.0f);
    box.t = C3Vector(0.0f, 0.0f, 0.0f);
    CWorldMath::MakeAaBox(box, *position, size);

    if (!World::GetFacets(&box, &s_footprintFacets, WORLD_QUERY_RENDER_MASK, nullptr)) {
        return;
    }

    CMapFootprint* footprint;

    if (activePlayer) {
        footprint = &s_footprints[0][0] + s_nextPlayerFootprint++;

        if (s_nextPlayerFootprint >= 64) {
            s_nextPlayerFootprint = 0;
        }
    } else {
        footprint = &s_footprints[0][0] + s_nextFootprint++;

        if (s_nextFootprint >= 576) {
            s_nextFootprint = 64;
        }
    }

    footprint->m_link.Unlink();
    footprint->m_position = *position;
    footprint->m_startTime = FrameTime::s_curTimeMs;
    footprint->m_textureIndex = textureId;
    C44Matrix texMatrix;
    C44Matrix fadeMatrix;
    C44Matrix rotation;
    CMap::BuildFootprintMatrix(rotation, size, left, facing);
    ProjectTex2dMakeMatrices(texMatrix, fadeMatrix, box, &rotation, 0.5f, 1);
    footprint->m_vertices.SetCount(3 * s_footprintFacets.facets.m_count);
    CGxVertexPT0T1* vertex = footprint->m_vertices.m_data;

    for (uint32_t i = 0; i < s_footprintFacets.facets.m_count; i++) {
        CFacet& facet = s_footprintFacets.facets.m_data[i];

        for (uint32_t j = 0; j < 3; j++) {
            vertex->m_position = facet.vertices[j];
            vertex->m_texture0 = C2Vector(facet.vertices[j] * texMatrix);
            vertex->m_texture1 = C2Vector(facet.vertices[j] * fadeMatrix);
            vertex++;
        }
    }
}

// VERIFY: d3ebe146 manual
// OFFSET: 0x007B5740
void CMap::UpdateDoodadDefBounds(CMapDoodadDef* doodadDef) {
    STORM_ASSERT(doodadDef);

    CM2Model* model = doodadDef->model;
    doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_UNPLACED);

    if (model) {
        if (model->IsLoaded(0, 0)) {
            doodadDef->UpdateBounds();
            doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_PREPARED);
        } else {
            doodadDef->bbox = doodadDef->model->m_shared->m_boundingBox;
            doodadDef->bbox.b.x = doodadDef->position.x + doodadDef->bbox.b.x;
            doodadDef->bbox.b.y = doodadDef->bbox.b.y + doodadDef->position.y;
            doodadDef->bbox.b.z = doodadDef->position.z + doodadDef->bbox.b.z;
            doodadDef->bbox.t.x = doodadDef->position.x + doodadDef->bbox.t.x;
            doodadDef->bbox.t.y = doodadDef->bbox.t.y + doodadDef->position.y;
            doodadDef->bbox.t.z = doodadDef->position.z + doodadDef->bbox.t.z;
            doodadDef->sphere.c = doodadDef->position;
            float dz = doodadDef->bbox.t.z - doodadDef->bbox.b.z;
            float dy = doodadDef->bbox.t.y - doodadDef->bbox.b.y;
            float dx = doodadDef->bbox.t.x - doodadDef->bbox.b.x;
            doodadDef->sphere.r = sqrtf(dx * dx + (dy * dy + dz * dz));
        }

        CM2Model* current = doodadDef->model;
        current->SetWorldTransform(doodadDef->mat);
    }

    doodadDef->staticFlags &= ~MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INSIDE;
    doodadDef->flags = static_cast<MapObjFlag>((doodadDef->flags & ~(MAPOBJ_FLAG_UNPLACED | MAPOBJ_FLAG_INTERIOR | MAPOBJ_FLAG_EXTERIOR)) | MAPOBJ_FLAG_UNPLACED);
    CMap::LinkStaticEntity(doodadDef);
    doodadDef->ExtendChunkBounds();
    // 12213: "doodadDef->flagExternal"
    STORM_ASSERT(doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_EXTERNAL);
    CMap::doodadDefList.LinkToTail(doodadDef);
}
