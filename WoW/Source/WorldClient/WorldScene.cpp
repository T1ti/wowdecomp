#include "WorldScene.h"
#include <new>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Gxu/GxuScene.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/WorldClient/Barrier.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/WorldClient/LiquidWaveManager.h"
#include "WoW/Source/WorldClient/LiquidGeomFactories.h"
#include "WoW/Source/WorldClient/LiquidEnvironment.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldView.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "World.h"
#include "WoW/Common/MapDefs.h"
#include <cfloat>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Streaming/Streaming.h"
#include "Engine/Source/Base/RCString.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Model2/M2Cache.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/ShaderEffect/ShaderEffectManager.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/c4vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CBoundingBox.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Tempest/CRect.h"
#include "WoW/Common/AaBsp.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/LoadingScreen.h"
#include "WoW/Source/Object/ObjectClient/Movement_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/ClipInfo.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/Particulate.h"
#include "WoW/Source/WorldClient/ShadowQuery.h"
#include "WoW/Source/WorldClient/SortTable.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "WoW/Source/WorldClient/Zones.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include <malloc.h>
#include <cstdio>
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Barrier.h"
#include "MapObjDef.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Services/ParticleSystem2.h"
#include "Engine/Source/ShaderEffect/Types.h"
#ifdef WOWDECOMP_DEBUG_FEATURES
#include "WoW/Source/DebugFeatures.h"
#endif
#include <cstring>
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "CWorldSceneRender.h"
#include "WoW/Source/UIUtil/Cursor.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "Barrier.h"
#include "MapObjDef.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Services/ParticleSystem2.h"
#include "Engine/Source/ShaderEffect/Types.h"
#include "WorldView.h"

#ifdef WOWDECOMP_TOOL_FEATURES
// Tool features: the editor sets how far the sort buckets reach (WorldEditHooks.h); the game's constant otherwise.
#define CBDIVISOR WorldEditSortDivisor()

#include <bitset>
#include <unordered_set>
#include <vector>
#include "WoW/Common/MapDefs.h"

// Tool features: the editor's texture limit (WorldEditView::m_terrainChunkBudget), worked out once a frame by
// EditorComputeTerrainBudget for CullChunks. The doodads, WMOs and water go with the terrain they stand on: none past
// the terrain the limit leaves out.
static uint32_t s_editorRenderChunkLimit;
// The render chunks drawn this frame.
static std::unordered_set<const CMapRenderChunk*> s_editorDrawn;
// The limit stopped a chunk this frame: what the sort buckets hold from here on is left out.
static bool s_editorLimitReached;
// With whole terrain tiles past the limit: the tiles that draw. A tile drawn in the last frame stays while it fits, a
// new one needs this much room to spare, so that the farthest tiles do not come and go from frame to frame.
static bool s_editorTilesLimited;
static std::bitset<MAP_AREA_COUNT> s_editorTiles;
static const uint32_t EDITOR_NEW_TILE_ROOM = 128;

static uint32_t EditorTileOf(const CMapChunk* chunk) {
    const uint32_t x = static_cast<uint32_t>(chunk->cOffset.x) / MAP_CHUNKS_PER_AREA_AXIS;
    const uint32_t y = static_cast<uint32_t>(chunk->cOffset.y) / MAP_CHUNKS_PER_AREA_AXIS;
    return (x & MAP_AREA_INDEX_MASK) * MAP_AREAS_PER_AXIS + (y & MAP_AREA_INDEX_MASK);
}

// The tile under a world position: the chunks' x runs down the world's y, their y down its x (CMap::AllocArea).
static uint32_t EditorTileAt(const C3Vector& position) {
    const int32_t x = static_cast<int32_t>((HALF_WORLD_SIZE - position.y) / MD_AREA_POLY_SIZE);
    const int32_t y = static_cast<int32_t>((HALF_WORLD_SIZE - position.x) / MD_AREA_POLY_SIZE);
    return (x & MAP_AREA_INDEX_MASK) * MAP_AREAS_PER_AXIS + (y & MAP_AREA_INDEX_MASK);
}

// From CullSortTable, once the frustum is set. With whole terrain tiles, the tiles in the order of their nearest
// chunk in view, each with its render chunks in view (a chunk, or a pair of chunks sharing one, and its blend
// texture), taken whole while they fit. The sort buckets are no use for this: they run along the horizontal view
// direction, so from above they would fill whole rows across the view first.
static void EditorComputeTerrainBudget() {
    const bool wasLimited = s_editorTilesLimited;
    s_editorTilesLimited = false;
    s_editorLimitReached = false;
    s_editorDrawn.clear();
    s_editorRenderChunkLimit = 0;

    const WorldEditView* view = WorldEditGetView();

    if (!view || !view->m_terrainChunkBudget || !(CWorld::enables & Enables::Enable_Chunks)) {
        return;
    }

    const uint32_t limit = view->m_terrainChunkBudget;
    s_editorRenderChunkLimit = limit;

    if (!view->m_useTerrainTiles) {
        return;
    }

    struct Entry {
        float distanceSq;
        const CMapRenderChunk* renderChunk;
        uint32_t tile;
    };

    static std::vector<Entry> entries;
    entries.clear();

    const C3Vector& eye = CWorldScene::s_activeWorldView;
    CWFrustum& frustum = CWorldScene::frustumStack[CWorldScene::frustumIndex];

    for (uint32_t i = 0; i < 64; i++) {
        CSortEntry& entry = CWorldScene::sortTable.table[i];

        for (CMapChunk* chunk = entry.chunkList.Head(); chunk; chunk = entry.chunkList.Next(chunk)) {
            if (chunk->header->holes == 0xFFFF || !frustum.Cull(chunk->bbox2)) {
                continue;
            }

            const C3Vector d = chunk->sphere.c - eye;
            entries.push_back({ d.x * d.x + d.y * d.y + d.z * d.z, chunk->m_renderChunk, EditorTileOf(chunk) });
        }
    }

    // No more chunks than the limit: no more render chunks either.
    if (entries.size() <= limit) {
        return;
    }

    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.distanceSq < b.distanceSq; });

    // A chunk not batched yet gets a render chunk of its own when it draws; a pair is within one tile.
    static std::unordered_set<const CMapRenderChunk*> counted;
    static uint32_t tileCounts[MAP_AREA_COUNT];
    static std::bitset<MAP_AREA_COUNT> tileSeen;
    static std::vector<uint32_t> tileOrder;
    counted.clear();
    tileSeen.reset();
    tileOrder.clear();

    for (const Entry& entry : entries) {
        if (entry.renderChunk && !counted.insert(entry.renderChunk).second) {
            continue;
        }

        if (!tileSeen.test(entry.tile)) {
            tileSeen.set(entry.tile);
            tileOrder.push_back(entry.tile);
            tileCounts[entry.tile] = 0;
        }

        tileCounts[entry.tile]++;
    }

    const std::bitset<MAP_AREA_COUNT> lastTiles = s_editorTiles;
    s_editorTiles.reset();
    uint32_t count = 0;

    for (uint32_t tile : tileOrder) {
        const uint32_t room = wasLimited && !lastTiles.test(tile) ? EDITOR_NEW_TILE_ROOM : 0;

        if (count + tileCounts[tile] + room > limit) {
            break;
        }

        count += tileCounts[tile];
        s_editorTiles.set(tile);
    }

    s_editorTilesLimited = true;
}

static bool EditorTileLeftOut(const CMapChunk* chunk) {
    return s_editorTilesLimited && chunk && !s_editorTiles.test(EditorTileOf(chunk));
}

// The limit itself, in the sort buckets' order: past the tiles' when the camera turns faster than they follow, and
// all of it without whole terrain tiles.
static bool EditorAtTextureLimit(const CMapChunk* chunk) {
    if (!s_editorRenderChunkLimit || s_editorDrawn.size() < s_editorRenderChunkLimit) {
        return false;
    }

    // The other chunk of a pair already drawn.
    return !(chunk->m_renderChunk && s_editorDrawn.count(chunk->m_renderChunk));
}

// A chunk's water: not with its chunk left out, nor past the limit unless its chunk drew.
static bool EditorLiquidLeftOut(const CMapChunk* owner) {
    if (!owner) {
        return false;
    }

    return EditorTileLeftOut(owner) || (s_editorLimitReached && !(owner->m_renderChunk && s_editorDrawn.count(owner->m_renderChunk)));
}

// A WMO group: by the tile under its middle, and none in the sort buckets past the limit.
static bool EditorMapObjGroupLeftOut(const CMapObjDefGroup* group) {
    return s_editorLimitReached || (s_editorTilesLimited && !s_editorTiles.test(EditorTileAt(group->sphere.c)));
}
#endif

// STATIC: 0x00ADF350
float CWorldScene::s_fadeSizeDefault[5] = { 1.0f, 4.0f, 15.0f, 100.0f, 100000.0f };

// STATIC: 0x00ADF364
float CWorldScene::s_fadeDistDefault[5] = { 30.0f, 100.0f, 200.0f, 750.0f, 1250.0f };

// STATIC: 0x00ADF38C
float CWorldScene::s_fadeRangeDefault[5] = { 5.0f, 10.0f, 15.0f, 20.0f, 50.0f };

// STATIC: 0x00ADF3A0
float CWorldScene::s_fadeDist[5] = { 30.0f, 100.0f, 200.0f, 750.0f, 1250.0f };

// STATIC: 0x00ADF3C8
float CWorldScene::s_fadeDistMin[5] = { 25.0f, 90.0f, 185.0f, 730.0f, 1200.0f };

// STATIC: 0x00ADF3DC
float CWorldScene::s_fadeDistMinSqr[5] = { 625.0f, 8100.0f, 34225.0f, 532900.0f, 1440000.0f };

// STATIC: 0x00CDD200
static CWFrustum unk_CDD200;

// STATIC: 0x00CD8F40
static int32_t unk_CD8F40;

// STATIC: 0x00CD8628
static char s_debugMapName[260];

// STATIC: 0x00CD8730
static char s_debugMapChunk[64];

// STATIC: 0x00CDD380
static C3Vector* s_clipInVerts[32];

// STATIC: 0x00CDD300
static C3Vector* s_clipOutVerts[32];

// STATIC: 0x00ADEEE8
static float s_horizonMinZ = 0.998046875f;

// STATIC: 0x00ADEEEC
static float s_horizonMaxZ = 0.9990234375f;


// STATIC: 0x00ADF6A8
TSExplicitList<CWFrustum, offsetof(CWFrustum, link)> CWorldScene::frustumFreeList;

// STATIC: 0x00B2EB68
GxuScene CWorldScene::s_unk_B2EB68;

// STATIC: 0x00CD8610
Liquid::CRenderer* CWorldScene::s_liquidRenderer;

// STATIC: 0x00CD8614
HTEXTURE CWorldScene::s_defaultBlendTexture;

// STATIC: 0x00CD8618
HTEXTURE CWorldScene::s_defaultTexture;

// STATIC: 0x00CD877C
float CWorldScene::s_fogFovPadding;

// STATIC: 0x00CD8794
uint32_t s_liquidTypeId;

// STATIC: 0x00CD87A8
CMapEntity* CWorldScene::camTargetEntity;

// STATIC: 0x00CD87B0
int32_t CWorldScene::s_cullPassStamp;

// STATIC: 0x00CD8F5C
C3Vector CWorldScene::s_activeWorldView;

// STATIC: 0x00CD8F68
C3Vector CWorldScene::camTarget;

// STATIC: 0x00D1C420
CMapObjDef* CWorldScene::s_curMapObjDef;

// VERIFY: f64c99f7 auto
// OFFSET: 0x0078FAE0
void CWorldScene::GetFrustumCorners(C3Vector* corners) {
    memcpy(corners, CWorldScene::s_frustumCorners, sizeof(CWorldScene::s_frustumCorners));
}

// VERIFY: 9d92b389 auto
// OFFSET: 0x0078FB00
void CWorldScene::FrustumXform(C44Matrix& mat) {
    CWorldScene::frustumStack[CWorldScene::frustumIndex].Transform(mat);
}

// VERIFY: ad5c1827 auto
// OFFSET: 0x0078FB20
int32_t CWorldScene::FrustumCull(CAaBox* box) {
    return CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(*box) == WorldCull_outside;
}

// VERIFY: 7ebc59b0 auto
// OFFSET: 0x0078FB50
void CWorldScene::FrustumPop() {
    STORM_ASSERT(frustumIndex > 0);
    CWorldScene::frustumIndex--;
}

// VERIFY: d93d3390 auto
// OFFSET: 0x00790620
float CWorldScene::DistanceToCamPlaneXY(const C3Vector* pos) {
    return pos->y * CWorldScene::camPlaneXY.n.y + pos->z * CWorldScene::camPlaneXY.n.z + pos->x * CWorldScene::camPlaneXY.n.x + CWorldScene::camPlaneXY.d;
}

// VERIFY: a1ada3aa manual
// OFFSET: 0x00790650
void CWorldScene::GetNearestCornerToCamera(CAaBox* box, C3Vector* outCorner) {
    outCorner->x = (CWorldScene::camTarget.x >= CWorldScene::s_activeWorldView.x)
                       ? box->b.x
                       : box->t.x;

    outCorner->y = (CWorldScene::camTarget.y >= CWorldScene::s_activeWorldView.y)
                       ? box->b.y
                       : box->t.y;

    outCorner->z = (CWorldScene::camTarget.z >= CWorldScene::s_activeWorldView.z)
                       ? box->b.z
                       : box->t.z;
}

// VERIFY: 827ec2fa manual
// OFFSET: 0x007906C0
void CSortTable::BuildPlanes(const C3Vector& dir, const C3Vector& origin) {
    float dist = 0.0f;

    for (uint32_t i = 0; i < 64; i++) {
        C3Vector point(dir.x * dist + origin.x, dist * dir.y + origin.y, dist * dir.z + origin.z);
        this->bucketPlanes[i].x = dir.x;
        this->bucketPlanes[i].y = dir.y;
        this->bucketPlanes[i].z = dir.z;
        this->bucketPlanes[i].w = -(point.x * dir.x + point.z * dir.z + point.y * dir.y);
#ifdef WOWDECOMP_TOOL_FEATURES
        dist += 1.0f / CBDIVISOR;
#else
        dist += 33.333332f;
#endif
    }
}

// VERIFY: 96c18245 manual
// OFFSET: 0x00790920
void CWorldScene::UpdateViewerLiquid() {
    s_viewerLiquidDepth = 0.0f;
    int32_t liquidType = 0;
    float level;

    if (!CWorldScene::s_viewerMapObjDef) {
        int32_t flags = 0;

        if (CMap::QueryLiquidStatus(&CWorldScene::s_activeWorldView, &liquidType, &level, &flags, 1)) {
            s_viewerLiquidDepth = level - CWorldScene::s_activeWorldView.z;
        }
    } else {
        C3Vector local = CWorldScene::s_activeWorldView * CWorldScene::s_viewerMapObjDef->invMat;
        CMapObjGroup* group = CWorldScene::s_viewerMapObjDef->mapObj->GetGroup(CWorldScene::s_viewerMapObjGroups.m_data[0], 0);

        if (group && group->QueryLiquid(local, &liquidType, &level)) {
            s_viewerLiquidDepth = level - local.z;
        }
    }

    int32_t leftLiquid = 0;

    if (liquidType) {
        if (liquidType != static_cast<int32_t>(s_liquidTypeId) && (CWorld::enables & Enables::Enable_Particulates)) {
            const LiquidTypeRec* rec = g_liquidTypeDB.GetRecord(liquidType);
            bool particles = (rec->m_flags & LIQUID_TYPE_FLAG_PARTICLES) != 0;
            CWorld::particulate->enabled = particles;

            if (particles) {
                CWorld::particulate->InitParticles(liquidType);
                CWorld::particulate->SetScale(rec->m_particleScale * 0.027777778f);
            }
        }
    } else if (s_liquidTypeId) {
        leftLiquid = 1;
    }

    s_liquidTypeId = liquidType;

    if (leftLiquid) {
        DayNight::ResetFogAccumulators(true);
    }

    Liquid::InvalidateProceduralTextures();
}

// VERIFY: a0789a2d auto
// OFFSET: 0x00790A80
void CWorldScene::RenderLiquidPass() {
    CWorldScene::ApplyFogState();

    if ((CWorld::enables & Enables::Enable_Water) && CWorldScene::s_liquidRenderer) {
        CWorldScene::s_liquidRenderer->Flush(CWorldScene::s_activeWorldView, 1);
    }

    CMap::RenderWaterRipples();
}

// VERIFY: 58728bc0 auto
// OFFSET: 0x00790AB0
void CWorldScene::MergeIntoWorldRect(CPortalView* portalView) {
    CWorldScene::s_worldPortalView.Merge(*portalView);
}

// VERIFY: f4c2895d auto
// OFFSET: 0x00790AD0
void CWorldScene::MergeIntoFrustumRect(CPortalView* portalView) {
    CWorldScene::frustumPortalView.Merge(*portalView);
}

// VERIFY: d2772b54 manual
// OFFSET: 0x00790AF0
void CWorldScene::FrustumSet(CRect* rect) {
    C3Vector corners[8];

    for (uint32_t i = 0; i < 8; i += 4) {
        C3Vector* src = &CWorldScene::s_frustumCorners[i];

        C3Vector edgeTop(src[2].x - src[1].x, src[2].y - src[1].y, src[2].z - src[1].z);
        C3Vector topLeft(edgeTop.x * rect->minX + src[1].x, edgeTop.y * rect->minX + src[1].y, edgeTop.z * rect->minX + src[1].z);
        C3Vector topRight(edgeTop.x * rect->maxX + src[1].x, edgeTop.y * rect->maxX + src[1].y, edgeTop.z * rect->maxX + src[1].z);

        C3Vector edgeBottom(src[3].x - src[0].x, src[3].y - src[0].y, src[3].z - src[0].z);
        C3Vector bottomLeft(edgeBottom.x * rect->minX + src[0].x, edgeBottom.y * rect->minX + src[0].y, edgeBottom.z * rect->minX + src[0].z);
        C3Vector bottomRight(edgeBottom.x * rect->maxX + src[0].x, edgeBottom.y * rect->maxX + src[0].y, edgeBottom.z * rect->maxX + src[0].z);

        C3Vector left(topLeft.x - bottomLeft.x, topLeft.y - bottomLeft.y, topLeft.z - bottomLeft.z);
        corners[i + 0] = C3Vector(left.x * rect->minY + bottomLeft.x, left.y * rect->minY + bottomLeft.y, left.z * rect->minY + bottomLeft.z);
        corners[i + 1] = C3Vector(left.x * rect->maxY + bottomLeft.x, left.y * rect->maxY + bottomLeft.y, left.z * rect->maxY + bottomLeft.z);

        C3Vector right(topRight.x - bottomRight.x, topRight.y - bottomRight.y, topRight.z - bottomRight.z);
        corners[i + 3] = C3Vector(right.x * rect->minY + bottomRight.x, right.y * rect->minY + bottomRight.y, right.z * rect->minY + bottomRight.z);
        corners[i + 2] = C3Vector(right.x * rect->maxY + bottomRight.x, right.y * rect->maxY + bottomRight.y, right.z * rect->maxY + bottomRight.z);
    }

#if defined(WOWDECOMP_ASSERTIONS)
    // Assertion builds only (12213).
    CMath::checkfloats(reinterpret_cast<const float*>(rect), 4, "CWorldScene::FrustumSet (sRect)", -9.9999996e24f, 9.9999996e24f);
    CMath::checkfloats(&CWorldScene::s_frustumCorners[0].x, 24, "CWorldScene::FrustumSet (camFrustumCorners)", -9.9999996e24f, 9.9999996e24f);
    CMath::checkfloats(&corners[0].x, 24, "CWorldScene::FrustumSet (newCorners)", -9.9999996e24f, 9.9999996e24f);
#endif

    CWorldScene::frustumStack[CWorldScene::frustumIndex].CalcPlanesFromCorners(corners);
}

// VERIFY: 65468f88 manual
// OFFSET: 0x00790E20
void __fastcall CWorldScene::FrustumSet(const C3Vector* corners, const CRect& rect) {
    C3Vector frustumCorners[8];

    for (uint32_t i = 0; i < 2; i++) {
        const C3Vector* quad = &corners[4 * i];

        float leftX = (quad[2].x - quad[1].x) * rect.minX + quad[1].x;
        float leftY = (quad[2].y - quad[1].y) * rect.minX + quad[1].y;
        float leftZ = rect.minX * (quad[2].z - quad[1].z) + quad[1].z;
        float rightX = (quad[2].x - quad[1].x) * rect.maxX + quad[1].x;
        float rightY = (quad[2].y - quad[1].y) * rect.maxX + quad[1].y;
        float rightZ = (quad[2].z - quad[1].z) * rect.maxX + quad[1].z;

        float left0X = (quad[3].x - quad[0].x) * rect.minX + quad[0].x;
        float left0Y = (quad[3].y - quad[0].y) * rect.minX + quad[0].y;
        float left0Z = rect.minX * (quad[3].z - quad[0].z) + quad[0].z;
        float right0X = (quad[3].x - quad[0].x) * rect.maxX + quad[0].x;
        float right0Y = (quad[3].y - quad[0].y) * rect.maxX + quad[0].y;
        float right0Z = rect.maxX * (quad[3].z - quad[0].z) + quad[0].z;

        C3Vector* out = &frustumCorners[4 * i];
        out[0].x = (leftX - left0X) * rect.minY + left0X;
        out[0].y = (leftY - left0Y) * rect.minY + left0Y;
        out[0].z = rect.minY * (leftZ - left0Z) + left0Z;
        out[1].x = left0X + (leftX - left0X) * rect.maxY;
        out[1].y = left0Y + (leftY - left0Y) * rect.maxY;
        out[1].z = left0Z + rect.maxY * (leftZ - left0Z);
        out[3].x = (rightX - right0X) * rect.minY + right0X;
        out[3].y = (rightY - right0Y) * rect.minY + right0Y;
        out[3].z = rect.minY * (rightZ - right0Z) + right0Z;
        out[2].x = right0X + (rightX - right0X) * rect.maxY;
        out[2].y = right0Y + (rightY - right0Y) * rect.maxY;
        out[2].z = (rightZ - right0Z) * rect.maxY + right0Z;
    }

    CWorldScene::frustumStack[CWorldScene::frustumIndex].CalcPlanesFromCorners(frustumCorners);
}

// VERIFY: d9802889 auto
// OFFSET: 0x00791100
void CWorldScene::FrustumSet(CFrustum* frustum) {
    static_cast<CFrustum&>(CWorldScene::frustumStack[CWorldScene::frustumIndex]) = *frustum;
}

// VERIFY: 939d636d auto
// OFFSET: 0x00791120
int32_t CWorldScene::FrustumCull(const C3Vector& center, float radius) {
    CAaSphere sphere;
    sphere.c = center;
    sphere.r = radius;

    return CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(sphere) == WorldCull_outside;
}

// VERIFY: e94a022f auto
// OFFSET: 0x00791170
void CWorldScene::BuildHorizonProjection(C44Matrix* projection) {
#ifdef WOWDECOMP_TOOL_FEATURES
    CSimpleCamera* camera = World::GetViewCamera();
#else
    CGCamera* camera = CGWorldFrame::GetActiveCamera();
#endif
    float farZ = camera->m_clipRange.h;
    float fov = camera->FOV();
#ifdef WOWDECOMP_TOOL_FEATURES
    if (const WorldEditView* editorView = WorldEditGetView(); editorView && editorView->OverridesGame()) {
        GxuXformCreateProjection_Exact(fov * 0.6f, camera->m_aspect, editorView->m_horizonNearClip, editorView->m_horizonFarClip, *projection);
        return;
    }
#endif
    GxuXformCreateProjection_Exact(fov * 0.6f, camera->m_aspect, farZ - 50.0f, World::s_horizonFarClipScale * World::farClip, *projection);
}

// VERIFY: 0fc0d93c manual
// OFFSET: 0x007911D0
void CWorldScene::CullModelRecursive(CM2Model* model) {
    CAaBox box = model->GetCurrentBoundingBox();
    model->m_runtimeFlags = (model->m_runtimeFlags & ~M2_FLAGS::M2_CULLED) | ((CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(box) == WorldCull_outside) << M2_BITS::M2_BIT_CULLED);

    for (CM2Model* attached = model->m_attachList; attached; attached = attached->m_attachNext) {
        CWorldScene::CullModelRecursive(attached);
    }
}

// VERIFY: c07aad22 manual
// OFFSET: 0x00791240
void CWorldScene::CullModelSplitBody(CM2Model* model, uint32_t boneId, int32_t skip) {
    if (skip) {
        model->m_runtimeFlags &= ~M2_FLAGS::M2_CULLED;
    } else {
        CAaBox box = model->GetSplitBodyBoundingBox(boneId);
        uint32_t culled = CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(box) == WorldCull_outside;
        model->m_runtimeFlags ^= (model->m_runtimeFlags ^ (culled << M2_BITS::M2_BIT_CULLED)) & M2_FLAGS::M2_CULLED;
    }

    for (CM2Model* attached = model->m_attachList; attached; attached = attached->m_attachNext) {
        CWorldScene::CullModelRecursive(attached);
    }
}

// VERIFY: 95a6852b manual
// OFFSET: 0x00791380
bool World::NDCClip(C3Vector* verts, uint32_t p_inCount, C3Vector*** outVerts, uint32_t* outCount) {
    static const uint32_t POOL_SIZE = 32;

    // STATIC: 0x00CDD400
    static C3Vector sPointPool[POOL_SIZE];

    ClipInfo infos[32];
    ClipInfo newInfos[32];
    ClipInfo* outInfos[32];
    ClipInfo* inInfos[32];
    C3Vector* pointPool = sPointPool;
    ClipInfo* newInfo = newInfos;
    uint32_t andCode = 0xFFFFFFFF;
    uint32_t orCode = 0;

    STORM_ASSERT(p_inCount < POOL_SIZE);

    if (!p_inCount) {
        return false;
    }

    for (uint32_t i = 0; i < p_inCount; i++) {
        infos[i].Set(verts[i]);
        inInfos[i] = &infos[i];
        andCode &= infos[i].mask;
        orCode |= infos[i].mask;
        s_clipInVerts[i] = &verts[i];
    }

    if (andCode) {
        return false;
    }

    if (!orCode) {
        *outVerts = s_clipInVerts;
        *outCount = p_inCount;
        return true;
    }

    ClipFrame polyA;
    polyA.points = s_clipInVerts;
    polyA.info = inInfos;
    polyA.count = p_inCount;
    ClipFrame polyB;
    polyB.points = s_clipOutVerts;
    polyB.info = outInfos;
    polyB.count = 0;
    ClipFrame* src = &polyA;
    ClipFrame* oframe = &polyB;
    uint32_t mask = 0x80000000;

    for (uint32_t plane = 0; plane < 6; plane++) {
        if (mask & orCode) {
            uint32_t prev = src->count - 1;
            uint32_t prevCode = mask & src->info[prev]->mask;
            oframe->count = 0;

            for (uint32_t i = 0; i < src->count; i++) {
                uint32_t code = mask & src->info[i]->mask;

                if (prevCode != code) {
                    float denom = src->info[prev]->bc[plane] - src->info[i]->bc[plane];

                    if (0.0f == denom) {
                        denom = 0.0001f;
                    }

                    float t = src->info[prev]->bc[plane] / denom;
                    const C3Vector* a = src->points[prev];
                    const C3Vector* b = src->points[i];
                    pointPool->x = (b->x - a->x) * t + a->x;
                    pointPool->y = (b->y - a->y) * t + a->y;
                    pointPool->z = t * (b->z - a->z) + a->z;
                    newInfo->Set(*pointPool);
                    oframe->points[oframe->count] = pointPool;
                    oframe->info[oframe->count] = newInfo;
                    pointPool++;
                    oframe->count++;
                    newInfo++;
                }

                if (!code) {
                    oframe->points[oframe->count] = src->points[i];
                    oframe->info[oframe->count] = src->info[i];
                    oframe->count++;
                }

                STORM_ASSERT(oframe->count < POOL_SIZE);
                STORM_ASSERT(pointPool - sPointPool < ARRSIZE(sPointPool));

                prev = i;
                prevCode = code;
            }

            if (!oframe->count) {
                return false;
            }

            ClipFrame* swap = src;
            src = oframe;
            oframe = swap;
        }

        mask >>= 1;
    }

    *outVerts = src->points;
    *outCount = src->count;
    return true;
}

// VERIFY: 6cb64bd1 manual
// OFFSET: 0x00791640
bool World::NDCXform(CFrustum* frustum, C44Matrix* out, bool includeTranslation) {
    C3Vector* corners = frustum->corners;

    float ax = corners[3].x - corners[0].x;
    float ay = corners[3].y - corners[0].y;
    float az = corners[3].z - corners[0].z;

    float bx = corners[1].x - corners[0].x;
    float by = corners[1].y - corners[0].y;
    float bz = corners[1].z - corners[0].z;

    float cx = corners[4].x - corners[0].x;
    float cy = corners[4].y - corners[0].y;
    float cz = corners[4].z - corners[0].z;

    *out = C44Matrix();

    out->a0 = ax;
    out->a1 = ay;
    out->a2 = az;
    out->b0 = bx;
    out->b1 = by;
    out->b2 = bz;
    out->c0 = cx;
    out->c1 = cy;
    out->c2 = cz;

    if (includeTranslation) {
        out->d0 = corners[0].x;
        out->d1 = corners[0].y;
        out->d2 = corners[0].z;
    }

    float det = out->Determinant();

    if (fabs(det) < 0.00000023841858f) {
        *out = C44Matrix();
        return false;
    }

    *out = out->Inverse(det);

    return true;
}

// VERIFY: 4c456906 auto
// OFFSET: 0x00791950
void CWorldScene::FrustumPush() {
    STORM_ASSERT(frustumIndex < (32 - 1));
    CWorldScene::frustumIndex++;
    static_cast<CFrustum&>(CWorldScene::frustumStack[CWorldScene::frustumIndex]) = CWorldScene::frustumStack[CWorldScene::frustumIndex - 1];
}

// VERIFY: 11ca4f8e manual
// OFFSET: 0x00791980
void CWorldScene::CullHorizon(CRect* rect) {
    if (!(CWorld::enables & Enables::Enable_LowDetail)) {
        return;
    }

    C44Matrix savedProjection;
    C44Matrix projection;
    CWorldScene::BuildHorizonProjection(&projection);
    savedProjection = g_theGxDevicePtr->m_projection;
    g_theGxDevicePtr->XformSetProjection(projection);

    C44Matrix view;
    CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    view = viewStack.m_mtx[viewStack.m_level];

    C3Vector corners[8];
    GxuXformCalcFrustumCorners(view, projection, corners);

    for (uint32_t i = 0; i < 8; i++) {
        corners[i].x = corners[i].x + CWorldScene::s_activeWorldView.x;
        corners[i].y = corners[i].y + CWorldScene::s_activeWorldView.y;
        corners[i].z = corners[i].z + CWorldScene::s_activeWorldView.z;
    }

    STORM_ASSERT(frustumIndex < (32 - 1));

    CWorldScene::frustumIndex++;
    CWorldScene::frustumStack[CWorldScene::frustumIndex] = CWorldScene::frustumStack[CWorldScene::frustumIndex - 1];
    CWorldScene::FrustumSet(corners, *rect);
    CMap::s_lowDetail.CullHorizonAreas(&CWorldScene::s_activeWorldView);
    STORM_ASSERT(frustumIndex > 0);
    CWorldScene::frustumIndex--;

    g_theGxDevicePtr->XformSetProjection(savedProjection);
}

// VERIFY: b484c5b7 manual
// OFFSET: 0x00791CB0
void CWorldScene::AddDoodadDefModelToModelScene(CMapDoodadDef* doodadDef) {
    STORM_ASSERT(doodadDef->model);

    doodadDef->doodadDefLink.Unlink();

    uint32_t flags = doodadDef->flags;

    if ((flags & MAPOBJ_FLAG_DISABLED) || !(CWorld::enables & Enables::Enable_Doodads)) {
        return;
    }

#ifdef WOWDECOMP_TOOL_FEATURES
    if (WorldEditHidesDoodad(doodadDef)) {
        return;
    }
#endif

    doodadDef->distanceToCamera = doodadDef->sphere.c.y * CWorldScene::camPlane.n.y + doodadDef->sphere.c.z * CWorldScene::camPlane.n.z + doodadDef->sphere.c.x * CWorldScene::camPlane.n.x + CWorldScene::camPlane.d - doodadDef->sphere.r;

    float alpha = 1.0f;

    if ((CWorld::enables & Enables::Enable_ObjectFade) && !(flags & MAPOBJ_FLAG_BIODOME)) {
        float dx = doodadDef->sphere.c.x - CWorldScene::s_activeWorldView.x;
        float dy = doodadDef->sphere.c.y - CWorldScene::s_activeWorldView.y;
        float dz = doodadDef->sphere.c.z - CWorldScene::s_activeWorldView.z;
        float distSq = dz * dz + dy * dy + dx * dx;

        if (distSq > CWorldView::s_fadeDistSqr[doodadDef->fadeLevel]) {
            return;
        }

        if (distSq > CWorldScene::s_fadeDistMinSqr[doodadDef->fadeLevel]) {
            float dist = CMap::s_useSSE ? CMath::sqrt_(distSq) : CMath::sqrt_(distSq);
            alpha = 1.0f - (dist - CWorldScene::s_fadeDistMin[doodadDef->fadeLevel]) / CWorldScene::s_fadeRangeDefault[doodadDef->fadeLevel];

            if (alpha > 0.99f) {
                alpha = 1.0f;
            } else if (alpha <= 0.01f) {
                return;
            }
        }
    }

    doodadDef->model->SetAnimating(1);

    CM2Model* model = doodadDef->model;

    if (model->m_attachParent) {
        model->m_runtimeFlags |= M2_FLAGS::M2_ATTACHED_DRAW_ENABLED;
    } else {
        model->m_runtimeFlags |= M2_FLAGS::M2_DRAW_ENABLED;
    }

    if (model->m_attachParent) {
        model->m_runtimeFlags |= M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED;
    } else {
        model->m_runtimeFlags |= M2_FLAGS::M2_PARTICLES_ENABLED;
    }

    doodadDef->model->SetFadeAlpha(alpha);
}

// VERIFY: a0dbf924 manual
// OFFSET: 0x00792360
void CBarrier::AddBarrierConvexPoly(C3Vector* verts, uint32_t count, float radius, C44Matrix* mat, int32_t flip, int32_t oneSided) {
    if (!this->m_mode || this->m_verts.Count() > 1000) {
        return;
    }

    constexpr uint32_t BARRIER_VERT_CACHE = 12;
    STORM_ASSERT(count >= 3 && count <= BARRIER_VERT_CACHE);

    static CGxVertexPCT0T1 s_polyVerts[BARRIER_VERT_CACHE];
    static C3Vector s_polyPoints[BARRIER_VERT_CACHE];

    C3Vector* points = verts;

    if (mat) {
        for (uint32_t i = 0; i < 3; i++) {
            s_polyPoints[i] = verts[i] * *mat;
        }

        points = s_polyPoints;
    }

    CBarrier::SContact contact;
    contact.m_plane.n = C3Vector(0.0f, 0.0f, 1.0f);
    contact.m_plane.d = 0.0f;
    contact.m_plane.From3Pos(points[0], points[1], points[2]);

    C3Vector up(0.0f, 0.0f, 1.0f);

    if (contact.m_plane.n.z > 0.99f || contact.m_plane.n.z < -0.99f) {
        up = C3Vector(0.0f, 1.0f, 0.0f);
    }

    float planeDist = contact.m_plane.n.z * this->m_viewerPos.z + this->m_viewerPos.y * contact.m_plane.n.y + this->m_viewerPos.x * contact.m_plane.n.x + contact.m_plane.d;

    if (flip) {
        planeDist *= -1.0f;
    }

    if (oneSided && planeDist < 0.0f) {
        return;
    }

    if (planeDist > radius) {
        return;
    }

    if (mat && count > 3) {
        for (uint32_t i = 3; i < count; i++) {
            s_polyPoints[i] = verts[i] * *mat;
        }
    }

    float polyDist = NTempest::DistanceFromPolygon(this->m_viewerPos, points, count, contact.m_plane);

    if (radius < polyDist) {
        return;
    }

    float range = radius - polyDist + radius - polyDist;

    if (range < 0.5f) {
        return;
    }

    float fade = polyDist / radius;
    float clamped = fade < 0.0f ? 0.0f : (fade >= 1.0f ? 1.0f : fade);
    contact.m_strength = 1.0f - clamped;

    C3Ray ray;
    ray.origin = this->m_viewerPos;
    ray.dir = -contact.m_plane.n;

    if (!NTempest::Intersect(ray, contact.m_plane, nullptr, &contact.m_point, 0.01f)) {
        return;
    }

    this->m_contacts.Add(1, &contact);

    C44Matrix lookAt;
    GxuXformCreateLookAtSgCompat(C3Vector(0.0f, 0.0f, 0.0f), contact.m_plane.n, up, lookAt);
    C44Matrix pattern = lookAt;
    lookAt.Translate(-this->m_viewerPos);

    if (radius < 12.0f) {
        pattern.Scale(4.0f);
    }

    float scale = 1.0f / range;

    for (uint32_t i = 0; i < count; i++) {
        CGxVertexPCT0T1& vert = s_polyVerts[i];
        vert.m_pos = points[i];
        float alpha = fade < 0.0f ? 0.0f : (fade >= 1.0f ? 1.0f : fade);
        vert.m_color.a = static_cast<uint8_t>((1.0f - alpha) * 255.0f);

        C3Vector maskPos = points[i] * lookAt;
        vert.m_t0x = maskPos.x * scale + 0.5f;
        vert.m_t0y = 0.5f - scale * maskPos.y;

        C3Vector patternPos = points[i] * pattern;
        vert.m_t1x = patternPos.x;
        vert.m_t1y = patternPos.y;
    }

    for (uint32_t i = 0; i < count - 2; i++) {
        this->m_verts.Add(1, &s_polyVerts[0]);
        this->m_verts.Add(2, &s_polyVerts[i + 1]);
    }
}

// VERIFY: ee050906 auto
// OFFSET: 0x007927E0
void CWorldView::AddOccluder(const C3Vector& a, const C3Vector& b) {
    if (CWorldScene::camVec.z < -0.9f || CWorldScene::camVec.z > 0.9f) {
        return;
    }

    const C4Plane& plane = CWorldScene::camPlaneXY;
    float distA = a.x * plane.n.x + a.z * plane.n.z + a.y * plane.n.y + plane.d;
    float distB = plane.d + plane.n.x * b.x + plane.n.z * b.z + plane.n.y * b.y;

    if (distA < 0.1f && distB < 0.1f) {
        return;
    }

    int32_t bucketA = CMath::fint_(distA * CBDIVISOR - 0.5f);
    int32_t bucketB = CMath::fint_(distB * CBDIVISOR - 0.5f);

    if (bucketA >= 64 && bucketB >= 64) {
        return;
    }

    CWorldOccluder* occluder = CWorldOccluder::Alloc();
    occluder->m_points[0] = a;
    occluder->m_points[1] = b;
    int32_t bucket = bucketA;

    if (bucketA != bucketB) {
        C3Vector nearPoint;
        C3Vector farPoint;
        int32_t first;
        int32_t last;

        if (bucketA <= bucketB) {
            nearPoint = occluder->m_points[0];
            farPoint = b;
            first = bucketA;
            last = bucketB;
        } else {
            nearPoint = b;
            farPoint = occluder->m_points[0];
            first = bucketB;
            last = bucketA;
        }

        if (first < 0) {
            first = 0;
        }

        if (last >= 64) {
            last = 63;
        }

        if (first < last) {
            for (int32_t i = first; i < last; i++) {
                const C4Vector& split = CWorldScene::sortTable.bucketPlanes[i + 1];
                float farDist = split.y * farPoint.y + split.z * farPoint.z + split.x * farPoint.x + split.w;
                float delta = farDist - (split.x * nearPoint.x + split.y * nearPoint.y + split.z * nearPoint.z + split.w);
                C3Vector point;

                if (delta <= 0.0000099999997f) {
                    point = farPoint;
                } else {
                    float t = farDist / delta;
                    point.x = farPoint.x + (nearPoint.x - farPoint.x) * t;
                    point.y = farPoint.y + (nearPoint.y - farPoint.y) * t;
                    point.z = farPoint.z + t * (nearPoint.z - farPoint.z);
                }

                CWorldOccluder* piece = CWorldOccluder::Alloc();
                piece->m_points[0] = nearPoint;
                piece->m_points[1] = point;
                CWorldScene::sortTable.table[i].occluderList.LinkToTail(piece);
                nearPoint = point;
            }

            first = last;
        }

        occluder->m_points[0] = nearPoint;
        occluder->m_points[1] = farPoint;
        bucket = first;
    }

    CWorldScene::sortTable.table[bucket].occluderList.LinkToTail(occluder);
}

// VERIFY: 300a631e auto
// OFFSET: 0x00792AD0
void CWorldScene::AddMapObjDefGroup(CMapObjDef* mapObjDef, CMapObjDefGroup* mapObjDefGroup) {
    STORM_ASSERT(mapObjDef);
    STORM_ASSERT(mapObjDefGroup);

#if defined(WOWDECOMP_DEBUG_FEATURES) || defined(WOWDECOMP_TOOL_FEATURES)
    // Debug and tool features: portal culling off (CWorld::NoPortalCulling): the interior groups are sorted with the
    // exterior ones.
    if (CWorld::NoPortalCulling()) {
#ifdef WOWDECOMP_TOOL_FEATURES
        // Tool features: the editor's See-Through WMOs also leave out the shells around them (WorldEditHooks.h).
        if (WorldEditHidesMapObjGroup(mapObjDef->mapObj, mapObjDefGroup->groupNum)) {
            return;
        }
#endif
    } else
#endif
    if (!(mapObjDef->mapObj->GetGroupFlags(mapObjDefGroup->groupNum) & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR))) {
        return;
    }

    STORM_ASSERT(mapObjDefGroup->visLink.IsLinked() == 0);
    STORM_ASSERT(mapObjDefGroup->tableLink.IsLinked() == 0);

    if (mapObjDef->flags & MAPOBJ_FLAG_NO_DEPTH_SORT) {
        CWorldScene::sortTable.moveableMapObjDefGroupList.LinkToTail(mapObjDefGroup);
        return;
    }

    C3Vector nearest(0.0f, 0.0f, 0.0f);
    CWorldScene::GetNearestCornerToCamera(&mapObjDefGroup->aaBox, &nearest);
    mapObjDefGroup->distanceToCamera = CWorldScene::camPlane.n.x * nearest.x + CWorldScene::camPlane.n.y * nearest.y + CWorldScene::camPlane.n.z * nearest.z + CWorldScene::camPlane.d;

    float dist = nearest.y * CWorldScene::camPlaneXY.n.y + nearest.z * CWorldScene::camPlaneXY.n.z + nearest.x * CWorldScene::camPlaneXY.n.x + CWorldScene::camPlaneXY.d;
    int32_t bucket = 0;

    if (dist > 0.0f) {
        bucket = CMath::fint_(dist * CBDIVISOR - 0.5f);

        if (bucket >= 64) {
            return;
        }
    }

    CWorldScene::sortTable.table[bucket].mapObjDefGroupList.LinkToTail(mapObjDefGroup);
}

// VERIFY: 0086281a manual
// OFFSET: 0x00792BD0
void CWorldScene::ComputeExteriorSortDistances() {
    CMapObjDefGroup* group = CWorldScene::sortTable.moveableMapObjDefGroupList.Head();

    while (group) {
        CMapObjDefGroup* next = CWorldScene::sortTable.moveableMapObjDefGroupList.Next(group);
        group->tableLink.Unlink();

        float x = CWorldScene::camTarget.x >= CWorldScene::s_activeWorldView.x ? group->aaBox.b.x : group->aaBox.t.x;
        float y = CWorldScene::camTarget.y >= CWorldScene::s_activeWorldView.y ? group->aaBox.b.y : group->aaBox.t.y;
        float z = CWorldScene::camTarget.z >= CWorldScene::s_activeWorldView.z ? group->aaBox.b.z : group->aaBox.t.z;
        int32_t bucket = 0;
        group->distanceToCamera = CWorldScene::camPlane.n.z * z + CWorldScene::camPlane.n.y * y + CWorldScene::camPlane.n.x * x + CWorldScene::camPlane.d;

        float dist = x * CWorldScene::camPlaneXY.n.x + y * CWorldScene::camPlaneXY.n.y + z * CWorldScene::camPlaneXY.n.z + CWorldScene::camPlaneXY.d;

        if (dist > 0.0f) {
            bucket = CMath::fint_(dist * CBDIVISOR - 0.5f);

            if (bucket >= 64) {
                return;
            }
        }

        CWorldScene::sortTable.table[bucket].mapObjDefGroupList.LinkToTail(group);
        group = next;
    }
}

// VERIFY: 7ea57828 manual
// OFFSET: 0x00792D80
void CWorldScene::AddMapChunkToRenderList(CMapChunk* chunk, C3Vector* pos) {
    STORM_ASSERT(chunk);

    int32_t bucket = 0;
    float distance = pos->y * CWorldScene::camPlaneXY.n.y + pos->z * CWorldScene::camPlaneXY.n.z + pos->x * CWorldScene::camPlaneXY.n.x + CWorldScene::camPlaneXY.d;

    if (distance <= 0.0f || (bucket = CMath::fint_(distance * CBDIVISOR - 0.5f)) < 64) {
        CWorldScene::sortTable.table[bucket].chunkList.LinkToTail(chunk);
    }
}

// VERIFY: b58d1116 manual
// OFFSET: 0x00792DF0
void CWorldScene::AddToDistanceBucket(CChunkLiquid* liquid, const C3Vector& pos) {
    STORM_ASSERT(liquid);

    int32_t bucket = 0;
    float distance = pos.y * CWorldScene::camPlaneXY.n.y + pos.z * CWorldScene::camPlaneXY.n.z + pos.x * CWorldScene::camPlaneXY.n.x + CWorldScene::camPlaneXY.d;

    if (distance > 0.0f) {
        float scaled = distance * CBDIVISOR;
        bucket = CMath::fint_(scaled - 0.5f);

        if (bucket >= 64) {
            return;
        }
    }

    CWorldScene::sortTable.table[bucket].liquidList.LinkToTail(liquid);
}

// VERIFY: e6c442dd manual
// OFFSET: 0x00792E60
void CWorldScene::AddEntityToSortTable(CMapEntity* entity) {
    uint32_t flags = entity->staticFlags;

    if ((flags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INVISIBLE_STALKER) && !entity->model->m_attachList) {
        CWorldScene::sortTable.nonVisEntityList.LinkToTail(entity);
        return;
    }

    C3Vector corner = C3Vector(0.0f, 0.0f, 0.0f);
    CWorldScene::GetNearestCornerToCamera(&entity->bbox, &corner);
    entity->culled = CMapStaticEntity::CULL_UNTESTED;
    entity->distanceToCamera = CWorldScene::camPlane.n.x * corner.x + CWorldScene::camPlane.n.y * corner.y + CWorldScene::camPlane.n.z * corner.z + CWorldScene::camPlane.d;

    if (flags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INSIDE) {
        CWorldScene::sortTable.nonVisEntityList.LinkToTail(entity);
        return;
    }

    int32_t bucket = 0;
    float distance = corner.y * CWorldScene::camPlaneXY.n.y + corner.z * CWorldScene::camPlaneXY.n.z + corner.x * CWorldScene::camPlaneXY.n.x + CWorldScene::camPlaneXY.d;

    if (distance > 0.0f) {
        bucket = static_cast<int32_t>(distance * CBDIVISOR);

        if (bucket >= 64) {
            return;
        }
    }

    CWorldScene::sortTable.table[bucket].entityList.LinkToHead(entity);
}

// VERIFY: 82a2066d auto
// OFFSET: 0x00792F60
void CWorldScene::AddHorizonChunk(CMapAreaLow* area) {
    CWorldScene::sortTable.visLowDetailAreaList.LinkToTail(area);
}

// VERIFY: d71b0b88 auto
// OFFSET: 0x00792F80
void CWorldScene::AddHorizonMapObjDef(CMapObjDef* def) {
    CWorldScene::sortTable.visLowDetailMapObjDefList.LinkToTail(def);
}

// VERIFY: 140835b8 auto
// OFFSET: 0x00792FA0
void CWorldScene::AddChunkToSortList(CDetailDoodadInst* inst) {
    CWorldScene::sortTable.visDetailDoodadList.LinkToTail(inst);
}

// VERIFY: 648c17d7 manual
// OFFSET: 0x00792FC0
uint32_t CWorldScene::AddViewerGroup(TSGrowableArray<uint32_t>* groups, uint32_t group) {
    uint32_t count = groups->Count();

    for (uint32_t i = 0; i < count; i++) {
        if (groups->m_data[i] == group) {
            return i;
        }
    }

    groups->Add(1, &group);
    return groups->Count();
}

// VERIFY: 3118c690 manual
// OFFSET: 0x00793060
void CWorldScene::CullEntitys(CSortEntry* sortEntry) {
    STORM_ASSERT(sortEntry);

    s_entityCanLink = 0;

    CMapEntity* entity = static_cast<CMapEntity*>(sortEntry->entityList.Head());

    while (entity) {
        CMapEntity* next = static_cast<CMapEntity*>(sortEntry->entityList.Next(entity));
        entity->sortEntryLink.Unlink();
        entity->culled = CMapStaticEntity::CULL_CULLED;

        CAaSphere sphere = entity->sphere;

        if (!CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(sphere) || CWorldOcclusion::QueryVolumes(&entity->sphere) || CWorldOcclusion::QueryBuffer(entity->sphere.c, entity->sphere.r, CWorldOcclusion::QUERY_FLAG_NONE)) {
            CWorldScene::sortTable.nonVisEntityList.LinkToTail(entity);
            entity = next;
            continue;
        }

        entity->culled = CMapStaticEntity::CULL_VISIBLE;
        CM2Model* model = entity->model;

        if (model) {
            model->SetAnimating(1);

            uint32_t modelVisible = !(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN);
            uint32_t runtimeFlags = model->m_runtimeFlags;

            if (model->m_attachParent) {
                runtimeFlags = (runtimeFlags & ~M2_FLAGS::M2_ATTACHED_DRAW_ENABLED) | (modelVisible << M2_BITS::M2_BIT_ATTACHED_DRAW_ENABLED);
            } else {
                runtimeFlags = (runtimeFlags & ~M2_FLAGS::M2_DRAW_ENABLED) | (modelVisible << M2_BITS::M2_BIT_DRAW_ENABLED);
            }

            model->m_runtimeFlags = runtimeFlags;

            if (model->m_attachParent) {
                runtimeFlags = (runtimeFlags & ~M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED) | (modelVisible << M2_BITS::M2_BIT_ATTACHED_PARTICLES_ENABLED);
            } else {
                runtimeFlags = (runtimeFlags & ~M2_FLAGS::M2_PARTICLES_ENABLED) | (modelVisible << M2_BITS::M2_BIT_PARTICLES_ENABLED);
            }

            model->m_runtimeFlags = runtimeFlags;
            model->m_lightingCallback = CMapStaticEntity::ModelLightingCallback;
            model->m_lightingArg = entity;
        }

        if (!entity->m_func || entity->m_func(entity->funcParam, MAP_OBJECT_FUNC_VISIBLE | MAP_OBJECT_FUNC_IN_SCENE, entity->funcParam64, entity->funcParam32)) {
            CWorldScene::sortTable.visEntityList.LinkToTail(entity);
        }

        entity = next;
    }

    s_entityCanLink = 1;
}

// VERIFY: 91948de5 manual
// OFFSET: 0x00793270
void CWorldScene::CullEntitysInterior(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* linkList, CWFrustum* frustum, BOOL force, int32_t interior) {
    s_entityCanLink = 0;

    CMapBaseObjLink* link = linkList->Head();

    while (link) {
        CMapEntity* entity = static_cast<CMapEntity*>(link->owner);
        CMapBaseObjLink* next = linkList->Next(link);
        uint32_t entityFlags = entity->staticFlags;

        if (!(force | (entityFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INSIDE)) || entity->culled == CMapStaticEntity::CULL_VISIBLE || (entityFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN)) {
            link = next;
            continue;
        }

        entity->culled = CMapStaticEntity::CULL_CULLED;

        for (CWFrustum* test = frustum; test; test = test->link.Next()) {
            if (!test->Cull(entity->sphere.c, entity->sphere.r)) {
                continue;
            }

            entity->sortEntryLink.Unlink();
            entity->culled = CMapStaticEntity::CULL_VISIBLE;

            if (interior) {
                entity->flags = static_cast<MapObjFlag>(entity->flags | MAPOBJ_FLAG_INT_FOG);
            } else {
                entity->flags = static_cast<MapObjFlag>(entity->flags & ~MAPOBJ_FLAG_INT_FOG);
            }

            CM2Model* model = entity->model;

            if (model) {
                model->SetAnimating(1);

                uint32_t modelVisible = !(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN);
                uint32_t runtimeFlags = model->m_runtimeFlags;

                if (model->m_attachParent) {
                    runtimeFlags = (runtimeFlags & ~M2_FLAGS::M2_ATTACHED_DRAW_ENABLED) | (modelVisible << M2_BITS::M2_BIT_ATTACHED_DRAW_ENABLED);
                } else {
                    runtimeFlags = (runtimeFlags & ~M2_FLAGS::M2_DRAW_ENABLED) | (modelVisible << M2_BITS::M2_BIT_DRAW_ENABLED);
                }

                model->m_runtimeFlags = runtimeFlags;

                if (model->m_attachParent) {
                    runtimeFlags = (runtimeFlags & ~M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED) | (modelVisible << M2_BITS::M2_BIT_ATTACHED_PARTICLES_ENABLED);
                } else {
                    runtimeFlags = (runtimeFlags & ~M2_FLAGS::M2_PARTICLES_ENABLED) | (modelVisible << M2_BITS::M2_BIT_PARTICLES_ENABLED);
                }

                model->m_runtimeFlags = runtimeFlags;
                model->m_lightingCallback = CMapStaticEntity::ModelLightingCallback;
                model->m_lightingArg = entity;
            }

            if (!entity->m_func || entity->m_func(entity->funcParam, MAP_OBJECT_FUNC_VISIBLE | MAP_OBJECT_FUNC_IN_SCENE, entity->funcParam64, entity->funcParam32)) {
                CWorldScene::sortTable.visEntityList.LinkToTail(entity);
            }

            break;
        }

        link = next;
    }

    s_entityCanLink = 1;
}

// VERIFY: e5eeddd6 manual
// OFFSET: 0x00793450
void CWorldScene::UpdateSortedModels() {
    CMapEntity* entity = static_cast<CMapEntity*>(CWorldScene::sortTable.nonVisEntityList.Head());

    while (entity) {
        CMapEntity* next = static_cast<CMapEntity*>(CWorldScene::sortTable.nonVisEntityList.Next(entity));
        uint32_t nearFlags = MAP_OBJECT_FUNC_NONE;
        entity->sortEntryLink.Unlink();

        CM2Model* model = entity->model;

        if (model) {
            int32_t animating = 0;

            if (!(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INVISIBLE_STALKER)) {
                if (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_ALWAYS_ANIMATE) {
                    animating = 1;
                }

                C3Vector delta = C3Vector(entity->sphere.c.x - CWorldScene::s_activeWorldView.x, entity->sphere.c.y - CWorldScene::s_activeWorldView.y, entity->sphere.c.z - CWorldScene::s_activeWorldView.z);

                if (delta.x * delta.x + delta.z * delta.z + delta.y * delta.y < 1111.1111f) {
                    animating = 1;
                    nearFlags = MAP_OBJECT_FUNC_NEAR_CAMERA;
                }

                if (model->m_attachParent) {
                    model->m_runtimeFlags &= ~M2_FLAGS::M2_ATTACHED_DRAW_ENABLED;
                } else {
                    model->m_runtimeFlags &= ~M2_FLAGS::M2_DRAW_ENABLED;
                }

                if (model->m_attachParent) {
                    model->m_runtimeFlags &= ~M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED;
                } else {
                    model->m_runtimeFlags &= ~M2_FLAGS::M2_PARTICLES_ENABLED;
                }
            }

            entity->model->SetAnimating(animating);
        }

        if (entity->m_func) {
            uint32_t fadeFlags = entity->culled < CMapStaticEntity::CULL_UNTESTED ? MAP_OBJECT_FUNC_IN_SCENE : MAP_OBJECT_FUNC_NONE;
            entity->m_func(entity->funcParam, nearFlags | fadeFlags, entity->funcParam64, entity->funcParam32);
        }

        entity = next;
    }
}

// VERIFY: b0cc1bd0 auto
// OFFSET: 0x007935A0
void CWorldScene::CullLiquid(CSortEntry* entry) {
    if (!(CWorld::enables & Enables::Enable_Water)) {
        CChunkLiquid* liquid = entry->liquidList.Head();

        while (liquid) {
            CChunkLiquid* next = entry->liquidList.Next(liquid);
            CMap::mapChunkLiquidUpdateList.LinkToTail(liquid);
            liquid = next;
        }
    } else {
        CChunkLiquid* liquid = entry->liquidList.Head();

        while (liquid) {
            CChunkLiquid* next = entry->liquidList.Next(liquid);
            CMap::mapChunkLiquidUpdateList.LinkToTail(liquid);

            CAaBox box;
            liquid->GetAaBox(box);

#ifdef WOWDECOMP_TOOL_FEATURES
            // Tool features: the editor's texture limit: no water past the terrain it leaves out.
            if (EditorLiquidLeftOut(liquid->owner)) {
                liquid = next;
                continue;
            }
#endif

            if (CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(box) && !CWorldOcclusion::QueryBuffer(&box, CWorldOcclusion::QUERY_FLAG_NONE) && !CWorldOcclusion::QueryVolumes(liquid->GetSphere())) {
                liquid->RenderPrep();

                if (CWorldScene::s_liquidRenderer && liquid->GetInstance()) {
                    CWorldScene::s_liquidRenderer->Draw(liquid->GetInstance());
                }
            }

            liquid = next;
        }
    }
}

// VERIFY: 672d50fa manual
// OFFSET: 0x00793760
void CWorldScene::UpdateOcclusion(CSortEntry* entry) {
    if (!(CWorld::enables & Enables::Enable_Culling)) {
        entry->chunkOcclusionList.UnlinkAll();

        CWorldOccluder* occluder = entry->occluderList.Head();

        while (occluder) {
            CWorldOccluder* next = entry->occluderList.Next(occluder);
            occluder->Recycle();
            occluder = next;
        }

        return;
    }

    CMapChunk* chunk = entry->chunkOcclusionList.Head();

    while (chunk) {
        CMapChunk* next = entry->chunkOcclusionList.Next(chunk);

        if (!chunk->header->holes) {
            chunk->sortListLink.Unlink();

            if (CWorldScene::s_occlusionFarDepth > chunk->distToCamera && CWorldScene::s_occlusionNearDepth < chunk->distToCamera) {
                chunk->ClipBufferUpdate();
            }
        }

        chunk = next;
    }

    chunk = entry->chunkOcclusionList.Head();

    while (chunk) {
        CMapChunk* next = entry->chunkOcclusionList.Next(chunk);
        chunk->sortListLink.Unlink();
        chunk->ClipBufferUpdate();
        chunk = next;
    }

    CWorldOccluder* occluder = entry->occluderList.Head();

    while (occluder) {
        CWorldOccluder* next = entry->occluderList.Next(occluder);
        occluder->ClipBufferUpdate();

        // The occluder display (Enable_ShowOccluders, never set in 3.3.5): CWorldScene::RenderOccluders draws the
        // occluders kept here.
        if (CWorld::enables & Enables::Enable_ShowOccluders) {
            CWorldScene::sortTable.visOccluderList.LinkToTail(occluder);
        } else {
            occluder->Recycle();
        }

        occluder = next;
    }
}

// VERIFY: a400f932 manual
// OFFSET: 0x00793980
void CWorldScene::RenderEntitys() {
    int32_t streaming = SFile::IsStreamingMode();
    CMapEntity* entity = CWorldScene::sortTable.visEntityList.Head();

    while (entity) {
        CMapEntity* next = CWorldScene::sortTable.visEntityList.Next(entity);
        entity->sortEntryLink.Unlink();

        if (entity->model) {
            if (entity->model->IsLoaded(0, 1)) {
                CWorldScene::CullModelSplitBody(entity->model, entity->splitBodyBone, (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_INVISIBLE_STALKER) != 0);
            } else if (streaming) {
                entity->model->LinkToAsyncHead(0);
            }
        }

        CM2Model* model = entity->model;

        if (model && model->IsLoaded(0, 0) && !(entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_HIDDEN)) {
            CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(WOWGUID{ entity->funcParam64 }, TYPE_UNIT, __FILE__, __LINE__));

            if (!unit) {
                if (entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_CAST_BLOB_SHADOW) {
                    M2SequenceInfo info;
                    info.Clear();
                    model->GetSequenceInfo(ANIM_STAND, 0, info);
                    CWorldScene::RequestModelStreaming(model, &info.m_bounds);
                }
            } else {
                if ((entity->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_CAST_BLOB_SHADOW) && unit->m_unit->standState != UNIT_SUBMERGED) {
                    CAaBox standBox = unit->GetStandBox();
                    CWorldScene::RequestModelStreaming(model, &standBox);
                }

                unit->Render();
            }
        }

        entity = next;
    }
}

// VERIFY: edc7b1e9 manual
// OFFSET: 0x00793B10
void CWorldScene::RenderChunksSolid() {
    CMapRenderChunk::SetShaders(0, 0);

    if (CMapRenderChunk::s_currentShaderX[0]) {
        g_theGxDevicePtr->RsSet(GxRs_PixelShader, CMapRenderChunk::s_currentShaderX[0]);
    }

    TSExplicitList<CMapRenderChunk, offsetof(CMapRenderChunk, m_renderChunkLink)>& list = CWorldScene::sortTable.visRenderChunkList[0][0];
    CMapRenderChunk* renderChunk = list.Head();

    while (!list.IsEnd(renderChunk)) {
        CMapRenderChunk* next = list.RawNext(renderChunk);
        renderChunk->RenderSetup(1);

        if (CWorld::enables & Enables::Enable_Chunks) {
            if (CMapRenderChunk::s_currentShaderX[0]) {
                if (CMap::enableTerrainShaderVertex) {
                    renderChunk->RenderSolidVertexPixelShader();
                } else {
                    renderChunk->RenderSolidPixelShader();
                }
            } else {
                renderChunk->RenderSolid();
            }
        }

#ifdef WOWDECOMP_TOOL_FEATURES
        WorldEditCollectTerrainChunk(renderChunk);
#endif

        renderChunk->m_renderChunkLink.Unlink();
        CMap::mapRenderChunkUpdateList.LinkToTail(renderChunk);
        renderChunk = next;
    }
}

// VERIFY: 18ef6719 manual
// OFFSET: 0x00793C30
void CWorldScene::RenderChunksZoneDebug() {
    CMapRenderChunk::SetShaders(0, 0);

    TSExplicitList<CMapRenderChunk, offsetof(CMapRenderChunk, m_renderChunkLink)>& list = CWorldScene::sortTable.visRenderChunkList[ZONE_DEBUG_RENDER_LIST][0];
    CMapRenderChunk* renderChunk = list.Head();

    while (!list.IsEnd(renderChunk)) {
        CMapRenderChunk* next = list.RawNext(renderChunk);
        renderChunk->RenderSetup(0);

        if (CWorld::enables & Enables::Enable_Chunks) {
            renderChunk->RenderZoneDebug();
        }

        renderChunk->m_renderChunkLink.Unlink();
        CMap::mapRenderChunkUpdateList.LinkToTail(renderChunk);
        renderChunk = next;
    }
}

// VERIFY: 8ead38ba manual
// OFFSET: 0x00793D20
void CWorldScene::PrepareLiquidInstances() {
    CMapObjDefGroup* mapObjDefGroup = CWorldScene::sortTable.visMapObjDefGroupLiquidList.Head();

    while (mapObjDefGroup) {
        CMapObjDefGroup* next = CWorldScene::sortTable.visMapObjDefGroupLiquidList.Next(mapObjDefGroup);
        mapObjDefGroup->liquidLink.Unlink();

        if ((CWorld::enables & Enables::Enable_MapObjs) && CWorldScene::s_liquidRenderer) {
            if (!mapObjDefGroup->liquidInstance) {
                CMapBaseObjLink* parentLink = mapObjDefGroup->m_parentLinkList.Head();
                STORM_ASSERT(parentLink);
                CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(parentLink->ref);
                STORM_ASSERT(mapObjDef);
                CMapObj* mapObj = mapObjDef->mapObj;
                STORM_ASSERT(mapObj);
                CMapObjGroup* group = mapObj->GetGroup(mapObjDefGroup->groupNum, 0);
                STORM_ASSERT(group);
                uint32_t liquidType = group->GetLiquidType();
                const LiquidTypeRec* typeRec = g_liquidTypeDB.GetRecord(liquidType);

                if (!typeRec) {
                    SysMsgPrintf(SYSMSG_ERROR, SYSMSG_FILTER_WORLD, "WMO: Liquid type [%d] not found, defaulting to water!", liquidType);
                    STORM_ASSERT(liquidType != 1);
                    liquidType = 1;
                    typeRec = g_liquidTypeDB.GetRecord(liquidType);
                }

                int32_t exterior;

                if (((group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK) && !(mapObjDefGroup->flags & MAPOBJ_FLAG_INTERIOR)) || (typeRec->m_flags & LIQUID_TYPE_FLAG_FORCE_EXTERIOR_LIGHTING)) {
                    exterior = 1;
                } else {
                    exterior = 0;

                    if (liquidType < NUM_BASIC_LIQUID_TYPES && liquidType && ((liquidType - 1) & 3) == LIQUID_BASIC_TYPE_WATER) {
                        liquidType = LIQUID_TYPE_WMO_WATER_INTERIOR;
                        typeRec = g_liquidTypeDB.GetRecord(liquidType);
                    }
                }

                Liquid::CClientEnvironment* environment = Liquid::CClientEnvironment::Create(exterior == 0);
                Liquid::CMeshGeomFactory* geomFactory = Liquid::CMeshGeomFactory::Create(mapObj, group);
                const LiquidMaterialRec* materialRec = g_liquidMaterialDB.GetRecord(typeRec->m_materialID);
                geomFactory->SetMagma(materialRec->m_lvf == LIQUID_VERTEX_HEIGHT_TEXCOORD);

                float texCoord1ValueX = 0.0f;
                CImVector color;
                *reinterpret_cast<int32_t*>(&color) = -1;

                if (!exterior) {
                    SMOMaterial* smoMat = mapObj->GetLiquidMaterial(mapObjDefGroup->groupNum);
                    STORM_ASSERT(smoMat);

                    if (smoMat) {
                        color = smoMat->diffColor;
                    }

                    texCoord1ValueX = 1.0f;
                }

                geomFactory->SetDiffuseColor(color);
                geomFactory->SetTexCoord1ValueX(texCoord1ValueX);

                mapObjDefGroup->liquidInstance = Liquid::CInstance::Create();
                mapObjDefGroup->liquidInstance->m_material = Liquid::CMaterialBank::GetMaterial(liquidType);
                mapObjDefGroup->liquidInstance->m_settings = Liquid::CSettingsBank::GetSettings(liquidType);
                mapObjDefGroup->liquidInstance->m_environment = environment;
                mapObjDefGroup->liquidInstance->m_geomFactory = geomFactory;
                mapObjDefGroup->liquidInstance->m_transform = mapObjDef->mat;
                mapObjDefGroup->liquidInstance->m_bounds = mapObjDefGroup->sphere;
            }

            CWorldScene::s_liquidRenderer->Draw(mapObjDefGroup->liquidInstance);
        }

        mapObjDefGroup = next;
    }
}

// VERIFY: 065faca9 manual
// OFFSET: 0x00794250
void CSortTable::Clear() {
    for (uint32_t i = 0; i < 64; i++) {
        CSortEntry& sortEntry = this->table[i];
        sortEntry.chunkList.UnlinkAll();

        CChunkLiquid* liquid = sortEntry.liquidList.Head();

        while (liquid) {
            CChunkLiquid* next = sortEntry.liquidList.Next(liquid);
            CMap::mapChunkLiquidUpdateList.LinkToTail(liquid);
            liquid = next;
        }

        sortEntry.mapObjDefGroupList.UnlinkAll();
        STORM_ASSERT(sortEntry.doodadDefList.Head() == NULL);
        this->nonVisEntityList.Combine(&sortEntry.entityList, 2, nullptr);
        STORM_ASSERT(sortEntry.chunkOcclusionList.Head() == NULL);

        CWorldOccluder* occluder = sortEntry.occluderList.Head();

        while (occluder) {
            CWorldOccluder* next = sortEntry.occluderList.Next(occluder);
            occluder->Recycle();
            occluder = next;
        }

        STORM_ASSERT(sortEntry.antiOccluderList.Head() == NULL);

        void* item = sortEntry.portalList.Head();

        while (item) {
            void* next = sortEntry.portalList.Next(item);
            sortEntry.portalList.UnlinkNode(item);
            CWorldScene::s_unkList9FreeList.LinkToTail(item);
            item = next;
        }
    }

    this->visLowDetailAreaList.UnlinkAll();
    this->visLowDetailMapObjDefList.UnlinkAll();
}

// VERIFY: fbff50c3 auto
// OFFSET: 0x00795400
void CWorldScene::Update(C3Vector* camPos, C3Vector* camTarget) {
#if defined(WOWDECOMP_ASSERTIONS)
    CMath::checkfloats(&camPos->x, 3, "CWorldScene::Update: position", -9.9999996e24f, 9.9999996e24f); // 12213
    CMath::checkfloats(&camTarget->x, 3, "CWorldScene::Update: target", -9.9999996e24f, 9.9999996e24f);
    CWorldScene::sortTable.AssertEmpty();
#endif

    if (CWorldScene::s_liquidRenderer) {
        CWorldScene::s_liquidRenderer->Validate();
    }

    CWorldScene::s_interiorGroupRendered = 0;
    CWorldScene::s_interiorSkybox = 0;
    CWorldScene::s_worldPortalView = CPortalView();
    CWorldScene::frustumPortalView = CPortalView();
    CWorldScene::s_exteriorPortalViews.SetCount(0);
    CWorldScene::s_portalViews.SetCount(0);

    CWorldScene::s_activeWorldView = *camPos;
    CWorldScene::camTarget = *camTarget;

    C3Vector dir(camTarget->x - camPos->x, camTarget->y - camPos->y, camTarget->z - camPos->z);
    float invLen = 1.0f / CMath::sqrt_(dir.y * dir.y + dir.z * dir.z + dir.x * dir.x);
    CWorldScene::camVec.x = dir.x * invLen;
    CWorldScene::camVec.y = dir.y * invLen;
    CWorldScene::camVec.z = invLen * dir.z;
    CWorldScene::camPlane.n = CWorldScene::camVec;
    CWorldScene::camPlane.d = -(camPos->x * CWorldScene::camVec.x + camPos->y * CWorldScene::camVec.y + CWorldScene::camVec.z * camPos->z);

    CWorldScene::s_lodFarClip = World::farClip - 100.0f;

    if (CWorldScene::s_lodFarClip < 400.0f) {
        CWorldScene::s_lodFarClip = 400.0f;
    }

    C3Vector dirXY(CWorldScene::camVec.x, CWorldScene::camVec.y, 0.0f);
    float lenSqXY = dirXY.y * dirXY.y + dirXY.x * dirXY.x;

    if (lenSqXY > 0.0001f) {
        float invXY = 1.0f / CMath::sqrt_(lenSqXY);
        dirXY.x *= invXY;
        dirXY.y *= invXY;
        dirXY.z *= invXY;
    } else {
        dirXY.z = 0.0f;
    }

    CWorldScene::camPlaneXY.n = dirXY;
    CWorldScene::camPlaneXY.d = -(dirXY.x * camPos->x + dirXY.y * camPos->y + dirXY.z * camPos->z);
    CWorldScene::sortTable.BuildPlanes(dirXY, *camPos);

    CGxMatrixStack& view = g_theGxDevicePtr->m_xforms[GxXform_View];
    CWorldScene::viewMatrix = view.m_mtx[view.m_level];
    CWorldScene::projMatrix = g_theGxDevicePtr->m_projection;
    CWorldScene::viewPort = g_theGxDevicePtr->m_viewport;

#if defined(WOWDECOMP_ASSERTIONS)
    CMath::checkfloats(reinterpret_cast<const float*>(&CWorldScene::viewMatrix), 16, "CWorldScene::Update: mv", -9.9999996e24f, 9.9999996e24f); // 12213
    CMath::checkfloats(reinterpret_cast<const float*>(&CWorldScene::projMatrix), 16, "CWorldScene::Update: mp", -9.9999996e24f, 9.9999996e24f);
#endif

    GxuXformCalcFrustumCorners(CWorldScene::viewMatrix, CWorldScene::projMatrix, CWorldScene::s_frustumCorners);

    for (uint32_t i = 0; i < 8; i++) {
        CWorldScene::s_frustumCorners[i].x = CWorldScene::s_frustumCorners[i].x + CWorldScene::s_activeWorldView.x;
        CWorldScene::s_frustumCorners[i].y = CWorldScene::s_frustumCorners[i].y + CWorldScene::s_activeWorldView.y;
        CWorldScene::s_frustumCorners[i].z = CWorldScene::s_frustumCorners[i].z + CWorldScene::s_activeWorldView.z;
    }

    CWorldScene::s_clipFrustum.CalcPlanesFromCorners(CWorldScene::s_frustumCorners);
    CWorldScene::viewMatrix.Translate(-CWorldScene::s_activeWorldView);
    CWorldScene::s_viewProjMatrix = CWorldScene::viewMatrix * CWorldScene::projMatrix;
    CWorldScene::s_viewProjW.x = CWorldScene::s_viewProjMatrix.a3;
    CWorldScene::s_viewProjW.y = CWorldScene::s_viewProjMatrix.b3;
    CWorldScene::s_viewProjW.z = CWorldScene::s_viewProjMatrix.c3;
    CWorldScene::s_viewProjW.w = CWorldScene::s_viewProjMatrix.d3;

    CWorldScene::boundingBox = CAaBox::Bounding(CWorldScene::s_frustumCorners, 8);
    CWorldScene::s_frustumChunkRect.minX = CMath::fint_(-(CWorldScene::boundingBox.t.y - HALF_WORLD_SIZE) * OO_COORD_TO_CHUNK - 0.5f);
    CWorldScene::s_frustumChunkRect.minY = CMath::fint_(-(CWorldScene::boundingBox.t.x - HALF_WORLD_SIZE) * OO_COORD_TO_CHUNK - 0.5f);
    CWorldScene::s_frustumChunkRect.maxX = CMath::fint_(-(CWorldScene::boundingBox.b.y - HALF_WORLD_SIZE) * OO_COORD_TO_CHUNK - 0.5f);
    CWorldScene::s_frustumChunkRect.maxY = CMath::fint_(-(CWorldScene::boundingBox.b.x - HALF_WORLD_SIZE) * OO_COORD_TO_CHUNK - 0.5f);

    CWorldScene::frustumIndex = 0;
    CWorldScene::frustumStack[0].CalcPlanesFromCorners(CWorldScene::s_frustumCorners);

    CMapChunk::farCornerIndex = 0;

    if (CWorldScene::camTarget.x > CWorldScene::s_activeWorldView.x) {
        CMapChunk::farCornerIndex = 2;
    }

    if (CWorldScene::camTarget.y > CWorldScene::s_activeWorldView.y) {
        CMapChunk::farCornerIndex++;
    }

    CMapChunk::nearCornerIndex = 0;

    if (CWorldScene::camTarget.x < CWorldScene::s_activeWorldView.x) {
        CMapChunk::nearCornerIndex = 2;
    }

    if (CWorldScene::camTarget.y < CWorldScene::s_activeWorldView.y) {
        CMapChunk::nearCornerIndex++;
    }

    CWorldScene::camPlane.n = CWorldScene::camVec;
    CWorldScene::camPlane.d = -(camPos->x * CWorldScene::camVec.x + camPos->y * CWorldScene::camVec.y + CWorldScene::camVec.z * camPos->z);

    if (lenSqXY > 0.0001f) {
        C44Matrix lookAt;
        GxuXformCreateLookAtSgCompat(C3Vector(0.0f, 0.0f, 0.0f), dirXY, C3Vector(0.0f, 0.0f, 1.0f), lookAt);
        lookAt.Translate(-CWorldScene::s_activeWorldView);
        CWorldScene::s_clipBufferMatrix = lookAt * CWorldScene::projMatrix;
    } else {
        CWorldScene::s_clipBufferMatrix = C44Matrix();
    }

    CWorldScene::s_unk_B2EB68.Update(OsGetAsyncTimeMs());
}

// VERIFY: a6801f6f auto
// OFFSET: 0x00795D00
void CWorldScene::PushExteriorPortalView(CPortalView* portalView) {
    CWorldScene::s_exteriorPortalViews.Add(1, portalView);
}

// VERIFY: 7373a38b auto
// OFFSET: 0x00795D20
void CWorldScene::PushPortalView(CPortalView* portalView) {
    CWorldScene::s_portalViews.Add(1, portalView);
}

// VERIFY: 7852eb0b auto
// OFFSET: 0x00795D40
void CWorldScene::LocateViewer3() {
    CWorldScene::s_viewerMapObjDef = nullptr;
    CWorldScene::s_viewerMovedMapObjDef = nullptr;
    CWorldScene::s_viewerMapObjGroups.m_count = 0;
    CWorldScene::s_viewerMovedMapObjGroups.m_count = 0;
    s_debugMapName[0] = 0;
    s_debugMapChunk[0] = 0;

    if (!(CWorld::enables & Enables::Enable_MapObjs)) {
        return;
    }

#if defined(WOWDECOMP_DEBUG_FEATURES) || defined(WOWDECOMP_TOOL_FEATURES)
    // Debug and tool features: with portal culling off (CWorld::NoPortalCulling) the camera is always outside.
    if (CWorld::NoPortalCulling()) {
        return;
    }
#endif

    C3Vector start = CWorldScene::s_activeWorldView;
    C3Vector end(CWorldScene::s_activeWorldView.x, CWorldScene::s_activeWorldView.y, CWorldScene::s_activeWorldView.z - 1760.0f);
    float dist = 1.0f;
    CMapChunk* chunk = nullptr;
    bool hitTerrain = CMap::VectorIntersectTerrain(&start, &end, &dist, WORLD_QUERY_TERRAIN, &chunk);

    CMapObjDef* mapObjDef[2];
    uint32_t groups[4];

    if (!CMap::LocateViewerMapObjs(start, end, dist, mapObjDef, groups)) {
        if (hitTerrain) {
            SStrCopy(s_debugMapName, CMap::mapName, sizeof(s_debugMapName));
            SStrPrintf(s_debugMapChunk, sizeof(s_debugMapChunk), "%i, %i", chunk->cOffset.x / 16, chunk->cOffset.y / 16);
        }

        return;
    }

    CWorldScene::s_viewerMapObjDef = mapObjDef[0];

    if (mapObjDef[0]) {
        CMapObj* mapObj = mapObjDef[0]->mapObj;
        const char* wmoName = mapObj->wmoName;
        const char* groupName = mapObj->GetGroupName(groups[0]);

        if (wmoName) {
            SStrCopy(s_debugMapName, wmoName, sizeof(s_debugMapName));
        }

        if (groupName) {
            SStrCopy(s_debugMapChunk, groupName, sizeof(s_debugMapChunk));
        }

        CWorldScene::AddViewerGroup(&CWorldScene::s_viewerMapObjGroups, groups[0]);

        if (groups[1] != 0xFFFF) {
            CWorldScene::AddViewerGroup(&CWorldScene::s_viewerMapObjGroups, groups[1]);
        }

        uint32_t groupFlags = 0;

        if (groups[0] != 0xFFFF) {
            groupFlags = CWorldScene::s_viewerMapObjDef->mapObj->GetGroupFlags(groups[0]);
        }

        if (groups[1] != 0xFFFF) {
            groupFlags |= CWorldScene::s_viewerMapObjDef->mapObj->GetGroupFlags(groups[1]);
        }

        if (groupFlags & (CMapObjGroup::MOGP_FLAGS::F_USE_SKYBOX | CMapObjGroup::MOGP_FLAGS::F_SHOW_EXTERIOR_SKY | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_LIT)) {
            CRect rect;
            rect.minY = 0.0f;
            rect.minX = 0.0f;
            rect.maxY = 1.0f;
            rect.maxX = 1.0f;
            CPortalView view(rect, 0.0f);
            CWorldScene::s_worldPortalView.Merge(view);
            CWorldScene::PushPortalView(&view);
        }
    }

    CWorldScene::s_viewerMovedMapObjDef = mapObjDef[1];

    if (mapObjDef[1]) {
        CWorldScene::AddViewerGroup(&CWorldScene::s_viewerMovedMapObjGroups, groups[2]);

        if (groups[3] != 0xFFFF) {
            CWorldScene::AddViewerGroup(&CWorldScene::s_viewerMovedMapObjGroups, groups[3]);
        }
    }
}

// VERIFY: 545e3065 manual
// OFFSET: 0x00795F80
void CWorldScene::RenderHorizon() {
    C44Matrix savedProjection;
    C44Matrix projection;
    CWorldScene::BuildHorizonProjection(&projection);
    savedProjection = g_theGxDevicePtr->m_projection;
    g_theGxDevicePtr->XformSetProjection(projection);
    float minX = g_theGxDevicePtr->m_viewport.x.l;
    float maxX = g_theGxDevicePtr->m_viewport.x.h;
    float minY = g_theGxDevicePtr->m_viewport.y.l;
    float maxY = g_theGxDevicePtr->m_viewport.y.h;
    float minZ = g_theGxDevicePtr->m_viewport.z.l;
    float maxZ = g_theGxDevicePtr->m_viewport.z.h;
    GxXformSetViewport(minX, maxX, minY, maxY, s_horizonMinZ, s_horizonMaxZ);
    g_theGxDevicePtr->RsPush();
    C44Matrix world;
    world.Translate(C3Vector(-CWorldScene::s_activeWorldView.x, -CWorldScene::s_activeWorldView.y, -CWorldScene::s_activeWorldView.z));
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, world);

    CMapAreaLow* nextArea;

    for (CMapAreaLow* area = CWorldScene::sortTable.visLowDetailAreaList.Head(); area; area = nextArea) {
        nextArea = CWorldScene::sortTable.visLowDetailAreaList.Next(area);
        CMap::RenderLowDetail(area);
        area->horizonLink.Unlink();
    }

    uint32_t groupListCount = 0;
    CMapObjGroup** groups = static_cast<CMapObjGroup**>(alloca(256 * sizeof(CMapObjGroup*)));
    C44Matrix** matrices = static_cast<C44Matrix**>(alloca(256 * sizeof(C44Matrix*)));
    CMapObjDef* nextDef;

    for (CMapObjDef* def = CWorldScene::sortTable.visLowDetailMapObjDefList.Head(); def; def = nextDef) {
        CMapObj* mapObj = def->mapObj;
        nextDef = CWorldScene::sortTable.visLowDetailMapObjDefList.Next(def);

        for (int32_t i = 0; i < mapObj->groupInfoCount; i++) {
            if (mapObj->IsGroupLoaded(i)) {
                CMapObjGroup* group = mapObj->GetGroup(i, 0);

                if (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) {
                    groups[groupListCount] = group;
                    matrices[groupListCount] = &def->mat;
                    groupListCount++;
                    STORM_ASSERT(groupListCount < 256);
                }
            } else if (!mapObj->IsGroupLoading(i)) {
                mapObj->ReadGroup(i);
            }
        }

        def->m_visLink.Unlink();
    }

    if (groupListCount) {
        DayNight::DNInfo* info = DayNight::GetInfo();
        GxRsSet(GxRs_FogStart, 0.0f);
        GxRsSet(GxRs_FogEnd, 1.0f);
        GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&info->fog.color));
        GxRsSet(GxRs_Fog, 1);
        GxRsSet(GxRs_Lighting, 0);
        int32_t white = -1;
        CMapObj::RenderMapObjGroupsColor(groups, groupListCount, matrices, &world, &white);
    }

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
    GxXformSetViewport(minX, maxX, minY, maxY, minZ, maxZ);
    g_theGxDevicePtr->XformSetProjection(savedProjection);
}

// VERIFY: a040cfec manual
// OFFSET: 0x007964A0
void CWorldScene::RenderMapObjDefGroups() {
    g_theGxDevicePtr->RsPush();
    STORM_ASSERT(frustumIndex < (32 - 1));
    CWorldScene::frustumIndex++;
    CWorldScene::frustumStack[CWorldScene::frustumIndex] = CWorldScene::frustumStack[CWorldScene::frustumIndex - 1];
    CShadowCache::SetShadowMapGenericGlobal();

    CMapObjDefGroup* group = CWorldScene::sortTable.visMapObjDefGroupList.Head();

    while (group) {
        CMapObjDefGroup* next = CWorldScene::sortTable.visMapObjDefGroupList.Next(group);
        group->visLink.Unlink();

        CMapBaseObjLink* parentLink = group->m_parentLinkList.Head();
        STORM_ASSERT(parentLink);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(parentLink->ref);
        STORM_ASSERT(mapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);

        if (CWorld::enables & Enables::Enable_MapObjs) {
            C44Matrix view;
            C3Vector move(-CWorldScene::s_activeWorldView.x, -CWorldScene::s_activeWorldView.y, -CWorldScene::s_activeWorldView.z);
            view.Translate(move);
            C44Matrix world = mapObjDef->mat * view;
            CWorldScene::SetWorldProjection(world);

            int32_t interior = (group->flags >> 15) & 1;

            if (group->liquidInstance && group->liquidInstance->m_environment) {
                group->liquidInstance->m_environment->SetInteriorFog(interior);
            }

            CM2Lighting lighting(group->sphere);
            World::s_m2Scene->SelectLights(&lighting);
            group->SelectLights(&lighting);
            DayNight::DNInfo* info = DayNight::GetInfo();
            CWorldScene::SetupLighting(&lighting, &CWorldScene::s_activeWorldView);

            if (mapObjDef->objectGuid.GetLow() && mapObjDef->objectGuid == s_highlightedObjectGuid) {
                CMapObj::SetEmissiveAmbient(info->light1.ambient);
            }

            s_curGroupIsInterior = interior;
            mapObj->RenderGroup(group->groupNum, mapObjDef->invMat, &group->frustumList);
        }

        CWFrustum* frustum = group->frustumList.Head();

        while (frustum) {
            CWFrustum* nextFrustum = group->frustumList.Next(frustum);
            frustum->link.Unlink();
            CWorldScene::frustumFreeList.LinkToTail(frustum);
            frustum = nextFrustum;
        }

        group = next;
    }

    STORM_ASSERT(frustumIndex > 0);

    CWorldScene::frustumIndex--;
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 4e07fb4f manual
// OFFSET: 0x007968D0
void CWorldScene::CreateInversePortalList() {
    CRect rects[2][64];
    uint32_t counts[2];

    for (uint32_t i = 0; i < 64; i++) {
        rects[0][i].minY = 0.0f;
        rects[0][i].minX = 0.0f;
        rects[0][i].maxY = 0.0f;
        rects[0][i].maxX = 0.0f;
        rects[1][i].minY = 0.0f;
        rects[1][i].minX = 0.0f;
        rects[1][i].maxY = 0.0f;
        rects[1][i].maxX = 0.0f;
    }

    rects[0][0].minY = 0.0f;
    rects[0][0].minX = 0.0f;
    rects[0][0].maxY = 1.0f;
    rects[0][0].maxX = 1.0f;
    counts[0] = 1;

    uint32_t index = 0;
    TSGrowableArray<CPortalView>& views = CWorldScene::s_exteriorPortalViews;

    for (; index < views.Count(); index++) {
        uint32_t cur = index & 1;
        uint32_t next = (index - 1) & 1;
        counts[next] = 0;

        if (counts[cur] > 60) {
            break;
        }

        const CPortalView& exteriorView = views.m_data[index];
        STORM_ASSERT(exteriorView.m_numVertices == 0);
        const CRect& portal = exteriorView.m_rect;

        for (uint32_t i = 0; i < counts[cur]; i++) {
            CRect r = rects[cur][i];

            if (r.maxX <= portal.minX || r.minX >= portal.maxX || r.maxY <= portal.minY || r.minY >= portal.maxY) {
                rects[next][counts[next]++] = r;
            } else {
                float maxY = r.maxY;
                float minX = r.minX;
                float maxX = r.maxX;

                if (r.minY < portal.minY) {
                    CRect& out = rects[next][counts[next]++];
                    out.minY = r.minY;
                    out.minX = r.minX;
                    out.maxY = portal.minY;
                    out.maxX = r.maxX;
                    r.minY = portal.minY;
                }

                if (maxY > portal.maxY) {
                    CRect& out = rects[next][counts[next]++];
                    out.minY = portal.maxY;
                    out.minX = r.minX;
                    out.maxY = r.maxY;
                    out.maxX = r.maxX;
                    r.maxY = portal.maxY;
                }

                if (minX < portal.minX) {
                    CRect& out = rects[next][counts[next]++];
                    out.minY = r.minY;
                    out.minX = r.minX;
                    out.maxY = r.maxY;
                    out.maxX = portal.minX;
                    r.minX = portal.minX;
                }

                if (maxX > portal.maxX) {
                    CRect& out = rects[next][counts[next]++];
                    out.minY = r.minY;
                    out.minX = portal.maxX;
                    out.maxY = r.maxY;
                    out.maxX = r.maxX;
                }
            }

            if (counts[next] > 60) {
                break;
            }
        }
    }

    uint32_t result = index & 1;
    uint32_t count = counts[result];
    views.SetCount(count);

    for (uint32_t i = 0; i < count; i++) {
        views.m_data[i].m_rect = rects[result][i];
        views.m_data[i].m_maxViewDepth = 0.0f;
    }
}

// VERIFY: 5846aa37 manual
// OFFSET: 0x00796C10
void CWorldScene::RenderPortalList(TSGrowableArray<CPortalView>* views, int32_t interior) {
    if (!views->Count()) {
        return;
    }

    C44Matrix projection;
    C44Matrix view;
    projection = g_theGxDevicePtr->m_projection;
    CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    view = viewStack.m_mtx[viewStack.m_level];

    C44Matrix identity;
    g_theGxDevicePtr->XformSetView(identity);
    g_theGxDevicePtr->XformSetProjection(identity);
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, identity);
    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_DepthWrite, 1);
    GxRsSet(GxRs_DepthTest, 1);

    DayNight::DNInfo* info = DayNight::GetInfo();
    CImVector color = interior ? info->fogInterior.color : info->fog.color;

    if (g_theGxDevicePtr->Caps().m_colorFormat == GxCF_rgba) {
        CImVector swapped = color;
        swapped.r = color.b;
        swapped.b = color.r;
        color = swapped;
    }

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsSet(GxRs_MatDiffuse, *reinterpret_cast<int32_t*>(&color));
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);

    uint32_t viewCount = views->Count();
    uint32_t vertexCount = 0;
    uint32_t indexCount = 0;

    for (uint32_t i = 0; i < viewCount; i++) {
        uint32_t n = views->m_data[i].m_numVertices;

        if (n) {
            vertexCount += n;
            indexCount += 3 * (n - 2);
        } else {
            vertexCount += 4;
            indexCount += 6;
        }
    }

    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPC), vertexCount);
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), indexCount);
    CGxVertexPC* vertices = reinterpret_cast<CGxVertexPC*>(g_theGxDevicePtr->BufLock(vertexBuf));
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));

    if (vertices && indices) {
        uint16_t base = 0;

        for (uint32_t i = 0; i < viewCount; i++) {
            CPortalView& portal = views->m_data[i];

            if (portal.m_numVertices) {
                for (uint32_t k = 0; k < portal.m_numVertices; k++) {
                    vertices->p = C3Vector(portal.m_verts[k].x, portal.m_verts[k].y, 1.0f);
                    vertices->c = color;
                    vertices++;
                }

                if (portal.m_numVertices != 2) {
                    for (uint32_t k = 0; k < portal.m_numVertices - 2; k++) {
                        indices[1] = base + k + 1;
                        indices[2] = base + k + 2;
                        indices[0] = base;
                        indices += 3;
                    }
                }

                base += portal.m_numVertices;
            } else {
                portal.m_rect.minX = portal.m_rect.minX * 2.0f - 1.0f;
                portal.m_rect.maxX = portal.m_rect.maxX * 2.0f - 1.0f;
                portal.m_rect.minY = portal.m_rect.minY * 2.0f - 1.0f;
                portal.m_rect.maxY = portal.m_rect.maxY * 2.0f - 1.0f;

                vertices[0].p = C3Vector(portal.m_rect.minX, portal.m_rect.minY, 1.0f);
                vertices[0].c = color;
                vertices[1].p = C3Vector(portal.m_rect.minX, portal.m_rect.maxY, 1.0f);
                vertices[1].c = color;
                vertices[2].p = C3Vector(portal.m_rect.maxX, portal.m_rect.maxY, 1.0f);
                vertices[2].c = color;
                vertices[3].p = C3Vector(portal.m_rect.maxX, portal.m_rect.minY, 1.0f);
                vertices[3].c = color;
                vertices += 4;

                indices[0] = base;
                indices[1] = base + 1;
                indices[2] = base + 2;
                indices[3] = base;
                indices[4] = base + 2;
                indices[5] = base + 3;
                indices += 6;
                base += 4;
            }
        }
    }

    g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
    vertexBuf->m_hasData = 1;
    g_theGxDevicePtr->BufUnlock(indexBuf, 0);
    indexBuf->m_hasData = 1;

    GxPrimVertexPtr(vertexBuf, GxVBF_PC);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);

    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = indexCount;
    batch.m_minIndex = 0;
    batch.m_maxIndex = vertexCount - 1;
    g_theGxDevicePtr->Draw(&batch, 1);

    g_theGxDevicePtr->RsPop();
    GxXformPop(GxXform_World);
    g_theGxDevicePtr->XformSetProjection(projection);
    g_theGxDevicePtr->XformSetView(view);
}

// VERIFY: 3633b96c manual
// OFFSET: 0x00797280
void CWorldScene::RenderOccluders() {
    CWorldOccluder* occluder = CWorldScene::sortTable.visOccluderList.Head();

    if (!occluder) {
        return;
    }

    int32_t count = 0;

    for (CWorldOccluder* it = occluder; it; it = CWorldScene::sortTable.visOccluderList.Next(it)) {
        count++;
    }

    C44Matrix world;
    world.Translate(C3Vector(-CWorldScene::s_activeWorldView.x, -CWorldScene::s_activeWorldView.y, -CWorldScene::s_activeWorldView.z));
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, world);

    CImVector color;
    color.b = 0x20;
    color.g = 0x80;
    color.r = 0xFF;
    color.a = 0x8F;

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_MatDiffuse, *reinterpret_cast<int32_t*>(&color));
    GxRsSet(GxRs_Culling, 0);

    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPN), 4 * count);
    CGxVertexPN* vertex = reinterpret_cast<CGxVertexPN*>(g_theGxDevicePtr->BufLock(vertexBuf));

    C3Vector normal0(1.0f, 0.0f, 0.0f);
    C3Vector normal1(1.0f, 0.0f, 0.0f);
    C3Vector normal2(1.0f, 0.0f, 0.0f);
    C3Vector normal3(1.0f, 0.0f, 0.0f);

    while (occluder) {
        CWorldOccluder* next = CWorldScene::sortTable.visOccluderList.Next(occluder);

        vertex[0].p = occluder->m_points[0];
        vertex[0].n = normal0;
        vertex[1].p = occluder->m_points[1];
        vertex[1].n = normal1;
        vertex[2].p = occluder->m_points[0];
        vertex[2].p.z = occluder->m_points[0].z - 100.0f;
        vertex[2].n = normal2;
        vertex[3].p = occluder->m_points[1];
        vertex[3].p.z = occluder->m_points[1].z - 100.0f;
        vertex[3].n = normal3;
        vertex += 4;

        occluder->Recycle();
        occluder = next;
    }

    g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
    vertexBuf->m_hasData = 1;
    GxPrimVertexPtr(vertexBuf, GxVBF_PN);

    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), 6 * count);
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));

    for (int32_t i = 0; i < count; i++) {
        indices[0] = static_cast<uint16_t>(4 * i);
        indices[1] = static_cast<uint16_t>(4 * i + 1);
        indices[2] = static_cast<uint16_t>(4 * i + 2);
        indices[3] = static_cast<uint16_t>(4 * i + 1);
        indices[4] = static_cast<uint16_t>(4 * i + 3);
        indices[5] = static_cast<uint16_t>(4 * i + 2);
        indices += 6;
    }

    g_theGxDevicePtr->BufUnlock(indexBuf, 0);
    indexBuf->m_hasData = 1;
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);

    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = 6 * count;
    batch.m_minIndex = 0;
    batch.m_maxIndex = static_cast<uint16_t>(4 * count);
    g_theGxDevicePtr->Draw(&batch, 1);

    g_theGxDevicePtr->RsPop();
    GxXformPop(GxXform_World);
}

// VERIFY: 5a09ddbc manual
// OFFSET: 0x007976A0
void CWorldScene::RenderDebugFrustum() {
    if (!unk_CD8F40) {
        return;
    }

    static const int16_t s_faces[6][4] = { { 1, 2, 5, 6 }, { 0, 3, 4, 7 }, { 0, 1, 4, 5 }, { 2, 3, 6, 7 }, { 5, 6, 4, 7 }, { 1, 2, 0, 3 } };

    C44Matrix world;

    CImVector colors[6];
    colors[0].b = 0x00;
    colors[0].g = 0x00;
    colors[0].r = 0xFF;
    colors[0].a = 0x7F;
    colors[1].b = 0x00;
    colors[1].g = 0xFF;
    colors[1].r = 0x00;
    colors[1].a = 0x7F;
    colors[2].b = 0xFF;
    colors[2].g = 0x00;
    colors[2].r = 0x00;
    colors[2].a = 0x7F;
    colors[3].b = 0xFF;
    colors[3].g = 0x00;
    colors[3].r = 0xFF;
    colors[3].a = 0x7F;
    colors[4].b = 0x00;
    colors[4].g = 0xFF;
    colors[4].r = 0xFF;
    colors[4].a = 0x7F;
    colors[5].b = 0xFF;
    colors[5].g = 0xFF;
    colors[5].r = 0x00;
    colors[5].a = 0x7F;

    world.Translate(C3Vector(-CWorldScene::s_activeWorldView.x, -CWorldScene::s_activeWorldView.y, -CWorldScene::s_activeWorldView.z));
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, world);

    CImVector diffuse;
    diffuse.b = 0x20;
    diffuse.g = 0x80;
    diffuse.r = 0xFF;
    diffuse.a = 0x8F;

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_MatDiffuse, *reinterpret_cast<int32_t*>(&diffuse));
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);

    const C3Vector* corners = unk_CDD200.corners;

    CGxBuf* faceBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPC), 24);
    CGxVertexPC* faceVertex = reinterpret_cast<CGxVertexPC*>(g_theGxDevicePtr->BufLock(faceBuf));

    for (int32_t i = 0; i < 6; i++) {
        for (int32_t j = 0; j < 4; j++) {
            faceVertex->p = corners[s_faces[i][j]];
            faceVertex->c = colors[i];
            faceVertex++;
        }
    }

    g_theGxDevicePtr->BufUnlock(faceBuf, 0);
    faceBuf->m_hasData = 1;
    GxPrimVertexPtr(faceBuf, GxVBF_PC);

    CGxBuf* faceIndexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), 36);
    uint16_t* faceIndices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(faceIndexBuf));

    for (int32_t i = 0; i < 6; i++) {
        faceIndices[0] = static_cast<uint16_t>(4 * i);
        faceIndices[1] = static_cast<uint16_t>(4 * i + 1);
        faceIndices[2] = static_cast<uint16_t>(4 * i + 2);
        faceIndices[3] = static_cast<uint16_t>(4 * i + 1);
        faceIndices[4] = static_cast<uint16_t>(4 * i + 2);
        faceIndices[5] = static_cast<uint16_t>(4 * i + 3);
        faceIndices += 6;
    }

    g_theGxDevicePtr->BufUnlock(faceIndexBuf, 0);
    faceIndexBuf->m_hasData = 1;
    g_theGxDevicePtr->PrimIndexPtr(faceIndexBuf);

    CGxBatch faceBatch;
    faceBatch.m_primType = GxPrim_Triangles;
    faceBatch.m_start = 0;
    faceBatch.m_count = 36;
    faceBatch.m_minIndex = 0;
    faceBatch.m_maxIndex = 24;
    g_theGxDevicePtr->Draw(&faceBatch, 1);

    CGxBuf* lineBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPC), 12);
    CGxVertexPC* lineVertex = reinterpret_cast<CGxVertexPC*>(g_theGxDevicePtr->BufLock(lineBuf));

    for (int32_t i = 0; i < 6; i++) {
        const C3Vector& a = corners[s_faces[i][0]];
        const C3Vector& b = corners[s_faces[i][1]];
        const C3Vector& c = corners[s_faces[i][2]];
        const C3Vector& d = corners[s_faces[i][3]];
        const C3Vector& normal = unk_CDD200.planes[i].n;

        C3Vector center((a.x + b.x + c.x + d.x) * 0.25f, (a.y + b.y + c.y + d.y) * 0.25f, (a.z + b.z + c.z + d.z) * 0.25f);

        lineVertex[0].p = center;
        *reinterpret_cast<uint32_t*>(&lineVertex[0].c) = 0xFFFFFFFF;
        lineVertex[1].p = C3Vector(center.x + normal.x * 10.0f, center.y + normal.y * 10.0f, center.z + normal.z * 10.0f);
        *reinterpret_cast<uint32_t*>(&lineVertex[1].c) = 0xFFFFFFFF;
        lineVertex += 2;
    }

    g_theGxDevicePtr->BufUnlock(lineBuf, 0);
    lineBuf->m_hasData = 1;
    GxPrimVertexPtr(lineBuf, GxVBF_PC);

    CGxBuf* lineIndexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), 12);
    uint16_t* lineIndices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(lineIndexBuf));

    for (int32_t i = 0; i < 6; i++) {
        lineIndices[0] = static_cast<uint16_t>(2 * i);
        lineIndices[1] = static_cast<uint16_t>(2 * i + 1);
        lineIndices += 2;
    }

    g_theGxDevicePtr->BufUnlock(lineIndexBuf, 0);
    lineIndexBuf->m_hasData = 1;
    g_theGxDevicePtr->PrimIndexPtr(lineIndexBuf);

    CGxBatch lineBatch;
    lineBatch.m_primType = GxPrim_Lines;
    lineBatch.m_start = 0;
    lineBatch.m_count = 12;
    lineBatch.m_minIndex = 0;
    lineBatch.m_maxIndex = 12;
    g_theGxDevicePtr->Draw(&lineBatch, 1);

    g_theGxDevicePtr->RsPop();
    GxXformPop(GxXform_World);
}

// VERIFY: bcfb85c1 auto
// OFFSET: 0x00798310
void CWorldScene::Destroy() {
    if (CWorldScene::s_defaultTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(CWorldScene::s_defaultTexture));
        CWorldScene::s_defaultTexture = nullptr;
    }

    if (CWorldScene::s_defaultBlendTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(CWorldScene::s_defaultBlendTexture));
        CWorldScene::s_defaultBlendTexture = nullptr;
    }

    if (CWorldScene::s_liquidRenderer) {
        Liquid::CRenderer* renderer = CWorldScene::s_liquidRenderer;
        renderer->~CRenderer();
        SMemFree(renderer, "delete", SLOG_FUNCTION, 0);
        CWorldScene::s_liquidRenderer = nullptr;
    }

    Liquid::ClearWaveManagers();
    Liquid::ClearGeomFactories();
    Liquid::ClearClientEnvironments();
    Liquid::Shutdown();
    CWorldScene::s_unk_B2EB68.Clear();
    CBarrier::Destroy();
    CWorldScene::frustumFreeList.Clear();
    s_occluderFreeList.Clear();
    s_antiOccluderFreeList.Clear();
}

// VERIFY: bccacfe8 manual
// OFFSET: 0x007983B0
CWFrustum* CWorldScene::AllocFrustum() {
    CWFrustum* frustum = CWorldScene::frustumFreeList.Head();

    if (!frustum) {
        void* mem = SMemAlloc(sizeof(CWFrustum), __FILE__, __LINE__, 0x8);
        frustum = mem ? new (mem) CWFrustum : nullptr;
        CWorldScene::frustumFreeList.LinkToTail(frustum);
        STORM_ASSERT(frustum);
    }

    frustum->link.Unlink();

    return frustum;
}

// VERIFY: 09b34ce3 manual
// OFFSET: 0x007984A0
void CWorldScene::RenderDetailDoodads() {
    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->XformPush(GxXform_World);
    g_theGxDevicePtr->XformPush(GxXform_Tex1);

    int32_t shaders = CDetailDoodad::InitializeRenderState();
    C44Matrix world;

    CDetailDoodadInst* next;

    for (CDetailDoodadInst* inst = CWorldScene::sortTable.visDetailDoodadList.Head(); inst; inst = next) {
        next = CWorldScene::sortTable.visDetailDoodadList.Next(inst);
        CMapChunk* chunk = inst->chunk;
        inst->age = 0;

        CM2Lighting lighting(chunk->sphere);
        World::s_m2Scene->SelectLights(&lighting);
        chunk->SelectLights(&lighting);

        world = C44Matrix();
        world.Translate(chunk->topLeftCoords - CWorldScene::s_activeWorldView);

        if (shaders) {
            CDetailDoodad::SetupVertexShader(world, 0);
        } else {
            lighting.SetupGxLights(&CWorldScene::s_activeWorldView);
            lighting.SetupGxFog();

            GxXformSet(GxXform_World, world);
        }

        inst->DrawBatches();
        inst->link.Unlink();
        CMap::mapDetailDoodadUpdateList.LinkToTail(inst);
    }

    GxXformPop(GxXform_Tex1);
    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();

    CWorldScene::RenderOccluders();
    CWorldScene::RenderClipVolumes();
    CWorldScene::RenderDebugFrustum();
}

// VERIFY: 4aaed5dd manual
// OFFSET: 0x007987A0
void CWorldScene::CullDoodads(CSortEntry* sortEntry, uint16_t fadeLevel) {
    STORM_ASSERT(sortEntry);

    CMapDoodadDef* doodadDef = sortEntry->doodadDefList.Head();

    while (doodadDef) {
        CMapDoodadDef* next = sortEntry->doodadDefList.Next(doodadDef);
        doodadDef->doodadDefLink.Unlink();

        if (doodadDef->fadeLevel < fadeLevel) {
            doodadDef = next;
            continue;
        }

        if (!doodadDef->model || !(doodadDef->flags & MAPOBJ_FLAG_PREPARED)) {
            CAaBox box;
            CAaBox bounds = doodadDef->model->m_shared->m_boundingBox;
            CWorldMath::TransformAABox(doodadDef->mat, bounds, box);
            CWorldScene::s_barrier.AddBarrier(box, 10.0f);
            doodadDef = next;
            continue;
        }

        doodadDef->cullPassStamp = CWorldScene::s_cullPassStamp;
        doodadDef->culled = CMapStaticEntity::CULL_CULLED;

        bool visible = CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(doodadDef->sphere) && !CWorldOcclusion::QueryVolumes(&doodadDef->sphere);

        if (visible) {
            doodadDef->culled = CMapStaticEntity::CULL_VISIBLE;
            visible = CWorldOcclusion::QueryBuffer(doodadDef->sphere.c, doodadDef->sphere.r, CWorldOcclusion::QUERY_FLAG_UNKNOWN_10) < 2;
        }

        if (visible) {
            CWorldScene::AddDoodadDefModelToModelScene(doodadDef);
            CWorldScene::nDoodadsRendered++;
        } else if ((doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_ALWAYS_ANIMATE) || (doodadDef->sphere.c.x - CWorldScene::s_activeWorldView.x) * (doodadDef->sphere.c.x - CWorldScene::s_activeWorldView.x) + ((doodadDef->sphere.c.y - CWorldScene::s_activeWorldView.y) * (doodadDef->sphere.c.y - CWorldScene::s_activeWorldView.y) + (doodadDef->sphere.c.z - CWorldScene::s_activeWorldView.z) * (doodadDef->sphere.c.z - CWorldScene::s_activeWorldView.z)) < 100.0f) {
            doodadDef->model->SetAnimating(1);
        } else {
            doodadDef->model->SetAnimating(0);
        }

        doodadDef = next;
    }
}

// VERIFY: 1d148ad8 manual
// OFFSET: 0x007989C0
void CWorldScene::RenderChunksSinglePass() {
    TSExplicitList<CMapRenderChunk, offsetof(CMapRenderChunk, m_renderChunkLink)> renderChunkNormalList;

    for (uint32_t pass = 0; pass < 4; pass++) {
        switch (pass) {
            case 0:
                CMapRenderChunk::SetShaders(0, 0);
                break;

            case 1:
                CMapRenderChunk::SetShaders(0, 1);
                break;

            case 2:
                CMapRenderChunk::SetShaders(1, 0);
                break;

            case 3:
                CMapRenderChunk::SetShaders(1, 1);
                break;

            default:
                STORM_ASSERT(0);
                break;
        }

        for (uint32_t layers = 1; layers <= 4; layers++) {
            if (CMapRenderChunk::s_currentShaderX[layers - 1]) {
                g_theGxDevicePtr->RsSet(GxRs_PixelShader, CMapRenderChunk::s_currentShaderX[layers - 1]);
            }

            TSExplicitList<CMapRenderChunk, offsetof(CMapRenderChunk, m_renderChunkLink)>& list = CWorldScene::sortTable.visRenderChunkList[layers][pass];
            CMapRenderChunk* renderChunk = list.Head();

            while (!list.IsEnd(renderChunk)) {
                CMapRenderChunk* next = list.RawNext(renderChunk);
                renderChunk->RenderSetup(1);

                if (CWorld::enables & Enables::Enable_Chunks) {
                    if (CMapRenderChunk::s_currentShaderX[layers - 1]) {
                        if (CMap::enableTerrainShaderVertex) {
                            renderChunk->RenderSinglePassVertexPixelShader();
                        } else {
                            renderChunk->RenderSinglePassPixelShader();
                        }
                    } else {
                        CMapRenderChunk::s_renderLayersFunc(renderChunk);
                    }
                }

#ifdef WOWDECOMP_TOOL_FEATURES
                WorldEditCollectTerrainChunk(renderChunk);
#endif

                renderChunk->m_renderChunkLink.Unlink();

                if (CWorld::enables & Enables::Enable_ShowNormals) {
                    renderChunkNormalList.LinkToTail(renderChunk);
                } else {
                    CMap::mapRenderChunkUpdateList.LinkToTail(renderChunk);
                }

                renderChunk = next;
            }
        }
    }

    g_theGxDevicePtr->RsSet(GxRs_VertexShader, static_cast<void*>(nullptr));
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, static_cast<void*>(nullptr));

    if (!renderChunkNormalList.IsEnd(renderChunkNormalList.Head())) {
        C44Matrix world;
        world.Translate(-CWorldScene::s_activeWorldView);
        GxXformSet(GxXform_World, world);

        CMapRenderChunk* renderChunk = renderChunkNormalList.Head();

        while (!renderChunkNormalList.IsEnd(renderChunk)) {
            CMapRenderChunk* next = renderChunkNormalList.RawNext(renderChunk);
            renderChunk->RenderSinglePass();
            CMap::mapRenderChunkUpdateList.LinkToTail(renderChunk);
            renderChunk = next;
        }
    }

    STORM_ASSERT(renderChunkNormalList.Head() == NULL);
}

// VERIFY: 981a5585 manual
// OFFSET: 0x00798DA0
void CWorldScene::RenderChunks() {
#ifdef WOWDECOMP_TOOL_FEATURES
    WorldEditClearTerrainChunks();
#endif
    g_theGxDevicePtr->RsPush();
    CMapRenderChunk::s_fogColor = *reinterpret_cast<CImVector*>(&g_theGxDevicePtr->m_appRenderStates[GxRs_FogColor].mValue.m_data.i[0]);

    if (CMap::enableTerrainShaderVertex) {
        C44Matrix world;
        world.Translate(-CWorldScene::s_activeWorldView);
        C44Matrix view;
        CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
        view = viewStack.m_mtx[viewStack.m_level];
        CMapRenderChunk::InitializeVertexShaderConstants(world, view);
    } else {
        DayNight::DNInfo* info = DayNight::GetInfo();
        GxRsSet(GxRs_FogStart, info->fog.start);
        GxRsSet(GxRs_FogEnd, info->fog.end);
        GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(0xFF7F7F7F));

#ifdef WOWDECOMP_TOOL_FEATURES
        // Tool features: the world editor's Specular view toggle (WorldEditHooks.h).
        if (WorldEditUseTerrainSpecular(CMap::enableSpecularTerrain)) {
#else
        if (CMap::enableSpecularTerrain) {
#endif
            GxRsSet(GxRs_MatSpecular, static_cast<int32_t>(0xFFFFFFFF));
            GxRsSet(GxRs_MatSpecularExp, TERRAIN_SPEC_EXP);
        }

        for (int32_t i = 0; i < 5; i++) {
            GxRsSet(static_cast<EGxRenderState>(GxRs_TextureCoord0 + i), i);
            GxRsSet(static_cast<EGxRenderState>(GxRs_TexGen0 + i), GxTexGen_World);
            GxRsSet(static_cast<EGxRenderState>(GxRs_TextureShader0 + i), 1);
        }
    }

    if (CMap::gTerrainPixelShadersValid) {
        DayNight::DNInfo* info = DayNight::GetInfo();

        if (g_theGxDevicePtr->Caps().unk_0134) {
            GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&info->fog.color));
        } else {
            C4Vector color(info->fog.color);
            g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 2, reinterpret_cast<const float*>(&color), 1);
        }

        if (g_theGxDevicePtr->Caps().unk_0138) {
            GxRsSet(GxRs_Fog, 1);
        }

        CShadowCache::SetShadowMapTerrain();
    } else {
        DayNight::DNInfo* info = DayNight::GetInfo();
        GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&info->fog.color));
        GxRsSet(GxRs_Fog, 1);
        GxRsSet(GxRs_ColorOp0, GxTexOp_Mod2x);
        GxRsSet(GxRs_AlphaOp0, GxTexOp_Mod);
        GxRsSet(GxRs_ColorOp1, GxTexOp_Mod);
        GxRsSet(GxRs_AlphaOp1, GxTexOp_Mod);
    }

    CWorldScene::RenderChunksSinglePass();
    CWorldScene::RenderChunksSolid();
    CWorldScene::RenderChunksZoneDebug();

#ifdef WOWDECOMP_TOOL_FEATURES
    // Tool features: the world editor's terrain pass (WorldEditHooks.h), over every chunk the passes above drew.
    WorldEditRenderTerrainPass();
#endif

    for (int32_t i = 0; i < 5; i++) {
        g_theGxDevicePtr->m_xforms[i].Identity();
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 8c4ec802 manual
// OFFSET: 0x00799310
void CWorldScene::AddMapObjDefGroupToSortTable(uint32_t groupNum, void* param) {
    CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(param);
    STORM_ASSERT(mapObjDef);

    CMapObjDefGroup* mapObjDefGroup = mapObjDef->defGroups[groupNum];
    STORM_ASSERT(mapObjDefGroup->groupNum == groupNum);
    CMapObjGroup* group = mapObjDef->mapObj->GetGroup(mapObjDefGroup->groupNum, 0);

    if (!mapObjDefGroup->visLink.m_next) {
        CWorldScene::sortTable.visMapObjDefGroupList.LinkToTail(mapObjDefGroup);

        if (group && (group->flags & CMapObjGroup::MOGP_FLAGS::F_HAS_LIQUID) && (CWorld::enables & Enables::Enable_Water)) {
            CWorldScene::sortTable.visMapObjDefGroupLiquidList.LinkToTail(mapObjDefGroup);
        }

        C3Vector nearest(0.0f, 0.0f, 0.0f);
        CWorldScene::GetNearestCornerToCamera(&mapObjDefGroup->aaBox, &nearest);
        mapObjDefGroup->distanceToCamera = CWorldScene::camPlane.n.z * nearest.z + CWorldScene::camPlane.n.y * nearest.y + CWorldScene::camPlane.n.x * nearest.x + CWorldScene::camPlane.d;

        if (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_LIT) {
            CWorldScene::s_hasPendingExteriorGroups = 1;
        }

        STORM_ASSERT(mapObjDefGroup->frustumList.Head() == NULL);
        mapObjDefGroup->flags = static_cast<MapObjFlag>(mapObjDefGroup->flags & ~MAPOBJ_FLAG_INT_FOG);
    }

    if (s_curGroupIsInterior) {
        mapObjDefGroup->flags = static_cast<MapObjFlag>(mapObjDefGroup->flags | MAPOBJ_FLAG_INT_FOG);
    }

    CWFrustum* frustum = CWorldScene::AllocFrustum();
    *static_cast<CFrustum*>(frustum) = CWorldScene::frustumStack[CWorldScene::frustumIndex];
    mapObjDefGroup->frustumList.LinkToTail(frustum);
}

// VERIFY: dfda4d02 manual
// OFFSET: 0x00799430
CSortEntry::CSortEntry() {
    this->chunkList.SetLinkOffset(offsetof(CMapChunk, sortListLink));
    this->mapObjDefGroupList.SetLinkOffset(offsetof(CMapObjDefGroup, tableLink));
    this->entityList.SetLinkOffset(offsetof(CMapEntity, sortEntryLink));
    this->doodadDefList.SetLinkOffset(offsetof(CMapDoodadDef, doodadDefLink));
    this->liquidList.SetLinkOffset(offsetof(CChunkLiquid, updateLink));
    this->occluderList.SetLinkOffset(offsetof(CWorldOccluder, m_link));
    this->antiOccluderList.SetLinkOffset(offsetof(CWorldAntiOccluder, m_link));
    this->chunkOcclusionList.SetLinkOffset(offsetof(CMapChunk, sortListLink));
    this->portalList.SetLinkOffset(8);
}

// VERIFY: 09edb72e manual
// OFFSET: 0x007997D0
void CWorldScene::Initialize() {
    CBarrier::Initialize();

    CWorldScene::s_fogFovPadding = 0.0f;
    CWorldScene::s_cullPassStamp = 0;
    CWorldScene::camTargetEntity = nullptr;
    s_liquidTypeId = 0;

    Liquid::Initialize(1, 1.0f, 0, "", &g_liquidTypeDB, &g_liquidMaterialDB);

    CWorldScene::s_liquidRenderer = new (SMemAlloc(sizeof(Liquid::CRenderer), __FILE__, __LINE__, 0)) Liquid::CRenderer();

    CWorldOccluder::Initialize();

    CImVector color;
    color.b = 0x80;
    color.g = 0x80;
    color.r = 0x80;
    color.a = 0xFF;
    CWorldScene::s_defaultTexture = TextureCreateSolid(color);

    color.b = 0x00;
    color.g = 0x00;
    color.r = 0x00;
    color.a = 0xFF;
    CWorldScene::s_defaultBlendTexture = TextureCreateSolid(color);

    STORM_ASSERT(s_defaultTexture);
    STORM_ASSERT(s_defaultBlendTexture);
}

// VERIFY: 45953486 auto
// OFFSET: 0x0078F570
void CWorldScene::ScaleFadeDist(float scale) {
    CWorldView::s_fadeSize[0] = CWorldScene::s_fadeSizeDefault[0];
    CWorldScene::s_fadeDist[0] = CWorldScene::s_fadeDistDefault[0];
    CWorldScene::s_fadeDistMin[0] = CWorldScene::s_fadeDist[0] - CWorldScene::s_fadeRangeDefault[0];
    CWorldView::s_fadeDistSqr[0] = CWorldScene::s_fadeDist[0] * CWorldScene::s_fadeDist[0];
    CWorldScene::s_fadeDistMinSqr[0] = CWorldScene::s_fadeDistMin[0] * CWorldScene::s_fadeDistMin[0];

    CWorldView::s_fadeSize[1] = CWorldScene::s_fadeSizeDefault[1];
    CWorldScene::s_fadeDist[1] = CWorldScene::s_fadeDistDefault[1] * scale;
    CWorldScene::s_fadeDistMin[1] = CWorldScene::s_fadeDist[1] - CWorldScene::s_fadeRangeDefault[1];
    CWorldView::s_fadeDistSqr[1] = CWorldScene::s_fadeDist[1] * CWorldScene::s_fadeDist[1];
    CWorldScene::s_fadeDistMinSqr[1] = CWorldScene::s_fadeDistMin[1] * CWorldScene::s_fadeDistMin[1];

    CWorldView::s_fadeSize[2] = CWorldScene::s_fadeSizeDefault[2];
    CWorldScene::s_fadeDist[2] = CWorldScene::s_fadeDistDefault[2] * scale;
    CWorldScene::s_fadeDistMin[2] = CWorldScene::s_fadeDist[2] - CWorldScene::s_fadeRangeDefault[2];
    CWorldView::s_fadeDistSqr[2] = CWorldScene::s_fadeDist[2] * CWorldScene::s_fadeDist[2];
    CWorldScene::s_fadeDistMinSqr[2] = CWorldScene::s_fadeDistMin[2] * CWorldScene::s_fadeDistMin[2];

    CWorldView::s_fadeSize[3] = CWorldScene::s_fadeSizeDefault[3];
    CWorldScene::s_fadeDist[3] = CWorldScene::s_fadeDistDefault[3] * scale;
    CWorldScene::s_fadeDistMin[3] = CWorldScene::s_fadeDist[3] - CWorldScene::s_fadeRangeDefault[3];
    CWorldView::s_fadeDistSqr[3] = CWorldScene::s_fadeDist[3] * CWorldScene::s_fadeDist[3];
    CWorldScene::s_fadeDistMinSqr[3] = CWorldScene::s_fadeDistMin[3] * CWorldScene::s_fadeDistMin[3];

    CWorldView::s_fadeSize[4] = CWorldScene::s_fadeSizeDefault[4];
    CWorldScene::s_fadeDist[4] = CWorldScene::s_fadeDistDefault[4];
    CWorldScene::s_fadeDistMin[4] = CWorldScene::s_fadeDist[4] - CWorldScene::s_fadeRangeDefault[4];
    CWorldView::s_fadeDistSqr[4] = CWorldScene::s_fadeDist[4] * CWorldScene::s_fadeDist[4];
    CWorldScene::s_fadeDistMinSqr[4] = CWorldScene::s_fadeDistMin[4] * CWorldScene::s_fadeDistMin[4];
}

// VERIFY: 8dcf7c04 manual
// OFFSET: 0x007998A0
void CWorldScene::AddDoodadDefs(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* linkList, uint32_t index) {
    if (!(CWorld::enables & Enables::Enable_Doodads)) {
        return;
    }

    for (CMapBaseObjLink* link = linkList->Head(); link; link = linkList->Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if (!(doodadDef->flags & MAPOBJ_FLAG_PREPARED) || doodadDef->doodadDefLink.m_next || !doodadDef->model) {
            continue;
        }

        uint32_t bucket = index;
        float dist = doodadDef->sphere.c.y * CWorldScene::camPlaneXY.n.y + doodadDef->sphere.c.z * CWorldScene::camPlaneXY.n.z + doodadDef->sphere.c.x * CWorldScene::camPlaneXY.n.x + CWorldScene::camPlaneXY.d;

        if (dist > 0.0f) {
            bucket = CMath::fint_(dist * CBDIVISOR - 0.5f);

            if (bucket >= 64) {
                continue;
            }

            if (bucket < index) {
                bucket = index;
            }
        }

        CWorldScene::sortTable.table[bucket].doodadDefList.LinkToTail(doodadDef);
    }
}

// VERIFY: 9f2071e4 manual
// OFFSET: 0x00799980
void CWorldScene::CullDoodadsExterior(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* linkList, uint8_t fadeLevel) {
    CMapBaseObjLink* link = linkList->Head();

    while (!linkList->IsEnd(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if (doodadDef->fadeLevel < fadeLevel) {
            if (CMap::header.flags & SMMapHeader::MAP_FLAGS::UNKNOWN_8) {
                return;
            }
        } else if (doodadDef->model && (doodadDef->flags & MAPOBJ_FLAG_PREPARED)) {
            if (doodadDef->cullPassStamp != CWorldScene::s_cullPassStamp) {
                doodadDef->cullPassStamp = CWorldScene::s_cullPassStamp;
                doodadDef->culled = CMapStaticEntity::CULL_CULLED;
                int32_t culled = CWorldScene::FrustumCull(doodadDef->sphere.c, doodadDef->sphere.r);

                if (!culled) {
                    doodadDef->culled = CMapStaticEntity::CULL_VISIBLE;
                }

                if (!culled && CWorldOcclusion::QueryBuffer(doodadDef->sphere.c, doodadDef->sphere.r, CWorldOcclusion::QUERY_FLAG_UNKNOWN_10) < 2) {
                    CWorldScene::AddDoodadDefModelToModelScene(doodadDef);
                    CWorldScene::nDoodadsRendered++;
                } else {
                    C3Vector delta = doodadDef->sphere.c - CWorldScene::s_activeWorldView;

                    if ((doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_ALWAYS_ANIMATE) || delta.x * delta.x + delta.z * delta.z + delta.y * delta.y < 100.0f) {
                        doodadDef->model->SetAnimating(1);
                    } else {
                        doodadDef->model->SetAnimating(0);
                    }
                }
            }
        } else {
            CAaBox box;
            CAaBox bounds = doodadDef->model->m_shared->m_boundingBox;
            CWorldMath::TransformAABox(doodadDef->mat, bounds, box);
            CWorldScene::s_barrier.AddBarrier(box, 10.0f);
        }

        link = linkList->RawNext(link);
    }
}

// VERIFY: c1e21c79 manual
// OFFSET: 0x00799B70
void CWorldScene::CullDoodadsInterior(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* linkList, CWFrustum* frustum, uint16_t fadeLevel, int32_t interior) {
    for (CMapBaseObjLink* link = linkList->Head(); link; link = linkList->Next(link)) {
        CMapDoodadDef* doodadDef = static_cast<CMapDoodadDef*>(link->owner);

        if (doodadDef->fadeLevel < fadeLevel) {
            continue;
        }

        if (!doodadDef->model || !(doodadDef->flags & MAPOBJ_FLAG_PREPARED)) {
            CAaBox box;
            CAaBox bounds = doodadDef->model->m_shared->m_boundingBox;
            CWorldMath::TransformAABox(doodadDef->mat, bounds, box);
            CWorldScene::s_barrier.AddBarrier(box, 10.0f);
            continue;
        }

        if (doodadDef->cullPassStamp != CWorldScene::s_cullPassStamp) {
            doodadDef->cullPassStamp = CWorldScene::s_cullPassStamp;
            doodadDef->culled = CMapStaticEntity::CULL_CULLED;
            int32_t animate = 1;

            if (!(doodadDef->staticFlags & MAP_STATIC_FLAGS::MAP_STATIC_FLAG_ALWAYS_ANIMATE)) {
                float dz = doodadDef->sphere.c.z - CWorldScene::s_activeWorldView.z;
                float dy = doodadDef->sphere.c.y - CWorldScene::s_activeWorldView.y;
                float dx = doodadDef->sphere.c.x - CWorldScene::s_activeWorldView.x;

                if (dx * dx + (dy * dy + dz * dz) >= 100.0f) {
                    animate = 0;
                }
            }

            doodadDef->model->SetAnimating(animate);
        }

        if (doodadDef->culled == CMapStaticEntity::CULL_VISIBLE) {
            continue;
        }

        for (CWFrustum* test = frustum; test; test = test->link.Next()) {
            if (test->Cull(doodadDef->sphere.c, doodadDef->sphere.r)) {
                doodadDef->culled = CMapStaticEntity::CULL_VISIBLE;

                if (interior) {
                    doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_INT_FOG);
                } else {
                    doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags & ~MAPOBJ_FLAG_INT_FOG);
                }

                CWorldScene::AddDoodadDefModelToModelScene(doodadDef);
                CWorldScene::nDoodadsRendered++;
                break;
            }
        }
    }
}

// VERIFY: 1b6761ad manual
// OFFSET: 0x00799D40
void CWorldScene::CullChunks(CSortEntry* sortEntry, uint32_t index) {
    STORM_ASSERT(sortEntry);

    C3Vector corner(0.0f, 0.0f, 0.0f);
    int32_t occlude = (CWorld::enables & Enables::Enable_Culling) && index < 63;
#ifdef WOWDECOMP_TOOL_FEATURES
    if (const WorldEditView* editorView = WorldEditGetView(); editorView && editorView->OverridesGame()) {
        occlude = occlude && editorView->m_useTerrainOcclusion;
    }
#endif

    CMapChunk* chunk = sortEntry->chunkList.Head();

    while (chunk) {
        CMapChunk* next = sortEntry->chunkList.Next(chunk);
        chunk->sortListLink.Unlink();

        if (CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(chunk->bbox) && !CWorldOcclusion::QueryVolumes(&chunk->sphere) && !CWorldOcclusion::QueryBuffer(&chunk->bbox, CWorldOcclusion::QUERY_FLAG_NONE)) {
#ifdef WOWDECOMP_TOOL_FEATURES
            // Tool features: the editor's texture limit (EditorComputeTerrainBudget): the chunk and its doodads.
            const bool tileLeftOut = EditorTileLeftOut(chunk);
            const bool atLimit = !tileLeftOut && EditorAtTextureLimit(chunk);
            s_editorLimitReached = s_editorLimitReached || atLimit;

            if (!tileLeftOut && !atLimit)
#endif
            CWorldScene::CullDoodadsExterior(&chunk->doodadDefLinkList, CWorldView::GetFadeLevelForDistance(chunk->distToCamera));

            if (CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(chunk->bbox2) && !CWorldOcclusion::QueryBuffer(&chunk->bbox2, CWorldOcclusion::QUERY_FLAG_NONE)) {
#ifdef WOWDECOMP_TOOL_FEATURES
                if (chunk->header->holes != 0xFFFF && tileLeftOut) {
                    g_worldEditTerrainStats.chunksInTilesLeftOut++;
                } else if (chunk->header->holes != 0xFFFF && atLimit) {
                    g_worldEditTerrainStats.chunksAtLimit++;
                } else
#endif
                if (chunk->header->holes != 0xFFFF) {
                    CWorldScene::s_chunksRendered++;
                    chunk->RenderPrep();

                    CMapRenderChunk* renderChunk = chunk->m_renderChunk;

#ifdef WOWDECOMP_TOOL_FEATURES
                    if (renderChunk && s_editorDrawn.insert(renderChunk).second) {
                        g_worldEditTerrainStats.renderChunksDrawn++;
                    }
#endif

                    if (renderChunk) {
                        uint32_t layerCount = (renderChunk->m_batchFlags & CMapRenderChunk::BATCH_FLAGS::BATCH_LAYER_TEXTURES_LOADED) ? renderChunk->m_nLayers : 0;
                        uint32_t variant = 0;

                        if (layerCount) {
                            uint32_t flags = renderChunk->m_layerFlags;
                            variant = (flags & CMapRenderChunk::RENDER_FLAGS::FLAG_UNLIT_LAYERS) ? ((flags & CMapRenderChunk::RENDER_FLAGS::FLAG_ENV_MAP) | 2) >> 1 : (flags >> 1) & 2;
                        }

#ifdef WOWDECOMP_DEBUG_FEATURES
                        // Debug feature: the zone display (debugZones). With Enable_ZoneBounds, a chunk outside the
                        // player's zone goes to render list 20, which CWorldScene::RenderChunksZoneDebug draws with
                        // CMapRenderChunk::RenderZoneDebug; the release build keeps that pass but never fills the list.
                        // 0.9.1 made the same test per chunk in CMapChunk::RenderLayers.
                        if ((CWorld::enables & Enables::Enable_ZoneBounds) && !ZoneDebugIsInCurrentZone(chunk->sphere.c.x, chunk->sphere.c.y)) {
                            CWorldScene::sortTable.visRenderChunkList[ZONE_DEBUG_RENDER_LIST][0].LinkToTail(chunk->m_renderChunk);
                        } else
#endif
                        CWorldScene::sortTable.visRenderChunkList[layerCount][variant].LinkToTail(chunk->m_renderChunk);
                    }
                }

                if (occlude) {
                    if (chunk->header->holes) {
                        CWorldScene::sortTable.table[index].chunkOcclusionList.LinkToTail(chunk);
                    } else {
                        chunk->GetVertexPosition(CMapChunk::cornerVertexIndex[CMapChunk::nearCornerIndex], &corner);

                        int32_t bucket = 0;
                        float distance = CWorldScene::DistanceToCamPlaneXY(&corner);

                        if (distance <= 0.0f || (bucket = CMath::fint_(distance * CBDIVISOR - 0.5f)) < 64) {
                            CWorldScene::sortTable.table[bucket].chunkOcclusionList.LinkToTail(chunk);
                        }
                    }
                }
            }
        }

        chunk = next;
    }
}

// VERIFY: 19b0b167 manual
// OFFSET: 0x00799F80
void CWorldScene::CullThroughPortal(CRect* rect) {
    STORM_ASSERT(frustumIndex < (32 - 1));
    CWorldScene::frustumIndex++;
    CWorldScene::frustumStack[CWorldScene::frustumIndex] = CWorldScene::frustumStack[CWorldScene::frustumIndex - 1];
    CWorldScene::FrustumSet(rect);

    CMapObjDefGroup* group = CWorldScene::sortTable.moveableMapObjDefGroupList.Head();

    while (group) {
        CMapObjDefGroup* next = CWorldScene::sortTable.moveableMapObjDefGroupList.Next(group);
        group->tableLink.Unlink();

        CMapObjDef* def = static_cast<CMapObjDef*>(group->m_parentLinkList.Head()->ref);
        bool overlaps = false;

        for (CMapObjDefGroup* visible = CWorldScene::sortTable.visMapObjDefGroupList.Head(); visible; visible = CWorldScene::sortTable.visMapObjDefGroupList.Next(visible)) {
            const CAaBox& a = visible->aaBox;
            const CAaBox& b = group->aaBox;

            if (a.Intersects(b)) {
                overlaps = true;
                break;
            }
        }

        if ((overlaps || CWorldScene::frustumPortalView.m_maxViewDepth >= 0.0f) && CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(group->aaBox)) {
            def->CullMapObjDefGroupFromExterior(group, rect, 1);

            uint16_t fadeLevel = CWorldView::GetFadeLevelForDistance(group->distanceToCamera);
            int32_t interior = group->flags & MAPOBJ_FLAG_INT_FOG;
            CWorldScene::CullDoodadsInterior(&group->doodadDefLinkList, group->frustumList.Head(), fadeLevel, interior);
            CWorldScene::CullEntitysInterior(&group->entityLinkList, group->frustumList.Head(), 1, interior);
        }

        group = next;
    }

    STORM_ASSERT(frustumIndex > 0);

    CWorldScene::frustumIndex--;
}

// VERIFY: 520d6234 manual
// OFFSET: 0x0079A160
void CWorldScene::CullMapObjDefGroups(CSortEntry* sortEntry, CRect* rect, uint32_t index) {
    STORM_ASSERT(sortEntry);

    CMapObjDefGroup* group = sortEntry->mapObjDefGroupList.Head();

    while (group) {
        CMapObjDefGroup* next = sortEntry->mapObjDefGroupList.Next(group);
        group->tableLink.Unlink();

        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(group->m_parentLinkList.Head()->ref);

#ifdef WOWDECOMP_TOOL_FEATURES
        // Tool features: the editor's texture limit: no WMO past the terrain it leaves out.
        if (EditorMapObjGroupLeftOut(group)) {
            group = next;
            continue;
        }
#endif

#if defined(WOWDECOMP_DEBUG_FEATURES) || defined(WOWDECOMP_TOOL_FEATURES)
        // Debug and tool features: with portal culling off (CWorld::NoPortalCulling) the interior groups are sorted
        // here too. Neither occlusion hides them (a dungeon under the terrain is what it shows), and their doodads are
        // culled to the group's frustums as the game culls an interior group's (CullMapObjDefGroup).
        if (CWorld::NoPortalCulling() && !(mapObjDef->mapObj->GetGroupFlags(group->groupNum) & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR))) {
            if (CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(group->aaBox)) {
                mapObjDef->CullMapObjDefGroupFromExterior(group, rect, 1);
            }

            group = next;
            continue;
        }
#endif

        if (CWorldScene::frustumStack[CWorldScene::frustumIndex].Cull(group->aaBox) && !CWorldOcclusion::QueryVolumes(&group->sphere) && !CWorldOcclusion::QueryBuffer(&group->aaBox, CWorldOcclusion::QUERY_FLAG_NONE)) {
            mapObjDef->CullMapObjDefGroupFromExterior(group, rect, 0);
            CWorldScene::AddDoodadDefs(&group->doodadDefLinkList, index);
        }

        group = next;
    }
}

// VERIFY: da3cee1d manual
// OFFSET: 0x0079A260
void CWorldScene::CullMapObjDefGroup() {
    for (CMapObjDefGroup* group = CWorldScene::sortTable.visMapObjDefGroupList.Head(); group; group = CWorldScene::sortTable.visMapObjDefGroupList.Next(group)) {
        CMapBaseObjLink* parentLink = group->m_parentLinkList.Head();
        STORM_ASSERT(parentLink);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(parentLink->ref);
        STORM_ASSERT(mapObjDef);
        CMapObj* mapObj = mapObjDef->mapObj;
        STORM_ASSERT(mapObj);
        uint32_t groupFlags = mapObj->GetGroupFlags(group->groupNum);

        if (mapObjDef != CWorldScene::s_viewerMapObjDef && (groupFlags & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR))) {
            continue;
        }

        uint16_t fadeLevel = CWorldView::GetFadeLevelForDistance(group->distanceToCamera);
        int32_t interior = group->flags & MAPOBJ_FLAG_INT_FOG;
        CWorldScene::CullDoodadsInterior(&group->doodadDefLinkList, group->frustumList.Head(), fadeLevel, group->flags & MAPOBJ_FLAG_INT_FOG);
        CWorldScene::CullEntitysInterior(&group->entityLinkList, group->frustumList.Head(), 0, interior);
    }
}

// VERIFY: ce664a92 manual
// OFFSET: 0x0079A320
CSortTable::CSortTable() {
    for (uint32_t i = 0; i < 64; i++) {
        this->bucketPlanes[i].x = 0.0f;
        this->bucketPlanes[i].w = 0.0f;
        this->bucketPlanes[i].y = 0.0f;
        this->bucketPlanes[i].z = 1.0f;
    }

    this->moveableMapObjDefGroupList.SetLinkOffset(offsetof(CMapObjDefGroup, tableLink));
    this->visDetailDoodadList.SetLinkOffset(offsetof(CDetailDoodadInst, link));
    this->visMapObjDefGroupList.SetLinkOffset(offsetof(CMapObjDefGroup, visLink));
    this->visMapObjDefGroupLiquidList.SetLinkOffset(offsetof(CMapObjDefGroup, liquidLink));
    this->visEntityList.SetLinkOffset(offsetof(CMapEntity, sortEntryLink));
    this->nonVisEntityList.SetLinkOffset(offsetof(CMapEntity, sortEntryLink));
    this->visOccluderList.SetLinkOffset(offsetof(CWorldOccluder, m_link));
    this->visLowDetailAreaList.SetLinkOffset(offsetof(CMapAreaLow, horizonLink));
    this->visLowDetailMapObjDefList.SetLinkOffset(offsetof(CMapObjDef, m_visLink));
}

// VERIFY: 4e2f336e manual
// OFFSET: 0x0079A790
void CWorldScene::CullSortTable(CRect* rect) {
    CWorldScene::CreateOcclusionVolumes(&CWorldScene::s_activeWorldView, CWorldScene::s_frustumCorners, 0);
#ifdef WOWDECOMP_TOOL_FEATURES
    if (const WorldEditView* editorView = WorldEditGetView(); editorView && editorView->m_ignoreOcclusionVolumes) {
        CWorldOcclusion::ClearVolumes();
    }
#endif
    STORM_ASSERT(frustumIndex < (32 - 1));
    CWorldScene::frustumIndex++;
    CWorldScene::frustumStack[CWorldScene::frustumIndex] = CWorldScene::frustumStack[CWorldScene::frustumIndex - 1];
    CWorldScene::FrustumSet(rect);

#ifdef WOWDECOMP_TOOL_FEATURES
    EditorComputeTerrainBudget();
#endif

    CSortEntry* entry = CWorldScene::sortTable.table;

    for (uint32_t i = 0; i < 64; i++) {
        CWorldScene::CullChunks(entry, i);
        CWorldScene::CullMapObjDefGroups(entry, rect, i);
        CWorldScene::CullLiquid(entry);
        CWorldScene::CullEntitys(entry);
#ifdef WOWDECOMP_TOOL_FEATURES
        // Tool features: the bucket's own depth (the editor's buckets can be deeper than the game's 33.3 yards).
        CWorldScene::CullDoodads(entry, CWorldView::GetFadeLevelForDistance(i / CBDIVISOR));
#else
        CWorldScene::CullDoodads(entry, CWorldView::GetFadeLevelForDistance(i * 33.333332f));
#endif
        CWorldScene::UpdateOcclusion(entry);
        entry++;
    }

    CWorldScene::CullHorizon(rect);
    STORM_ASSERT(frustumIndex > 0);
    CWorldScene::frustumIndex--;
}

// VERIFY: cd492c82 manual
// OFFSET: 0x0079A870
void CWorldScene::Render(const C3Vector& cameraPos, float time
#ifdef WOWDECOMP_TOOL_FEATURES
    , CSimpleCamera* toolCamera
#endif
) {
    if (!CWorldScene::s_viewerMapObjDef) {
        CWorldScene::ComputeExteriorSortDistances();
    }

    CWorldScene::UpdateViewerLiquid();
    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->XformPush(GxXform_World);

    CWorldScene::s_unused_CD8774 = 0;
    CWorldScene::s_chunksRendered = 0;
    CWorldScene::nDoodadsRendered = 0;
    CWorldScene::s_unused_CD8624 = 0;
    CWorldScene::frustumStack[CWorldScene::frustumIndex].CalcPlanesFromCorners(CWorldScene::s_frustumCorners);
    CWorldScene::s_occlusionFarDepth = World::farClip - 33.333332f;
    CWorldScene::s_hasPendingExteriorGroups = CWorldScene::sortTable.moveableMapObjDefGroupList.Head() != nullptr;

#ifdef WOWDECOMP_TOOL_FEATURES
    CSimpleCamera* camera = toolCamera ? toolCamera : World::GetViewCamera();
#else
    CGCamera* camera = CGWorldFrame::GetActiveCamera();
#endif
    CWorldScene::s_fogFovPadding = CWorld::farFog / cosf(camera->FOV() * 0.5f) - CWorld::farFog;

    World::UpdateObjectFadeouts();
    CMapRenderChunk::UpdatePools();
    CMapObj::UpdatePools();
    CDetailDoodad::UpdatePools();
    memset(CWorldScene::s_clipBufferMask, 0, sizeof(CWorldScene::s_clipBufferMask));

    for (uint32_t i = 0; i < sizeof(CWorldScene::s_clipBuffer) / sizeof(CWorldScene::s_clipBuffer[0]); i++) {
        CWorldScene::s_clipBuffer[i] = -1000000.0f;
    }

    CWorldOcclusion::ClearVolumes();
    CWorldScene::AddWorldOccluders();

    if (CWorldScene::s_viewerMapObjDef) {
        CWorldScene::s_cullPassStamp++;

        if (CWorldScene::s_viewerMovedMapObjDef) {
            CWorldScene::s_viewerMovedMapObjDef->RenderWithCallback(CWorldScene::s_viewerMovedMapObjGroups);
            CWorldScene::s_worldPortalView.m_rect.minX = FLT_MAX;
            CWorldScene::s_worldPortalView.m_rect.minY = FLT_MAX;
            CWorldScene::s_worldPortalView.m_verts = nullptr;
            CWorldScene::s_worldPortalView.m_rect.maxX = -FLT_MAX;
            CWorldScene::s_worldPortalView.m_numVertices = 0;
            CWorldScene::s_worldPortalView.m_rect.maxY = -FLT_MAX;
            CWorldScene::frustumPortalView.m_verts = nullptr;
            CWorldScene::frustumPortalView.m_numVertices = 0;
            CWorldScene::s_worldPortalView.m_maxViewDepth = -1.0f;
            CWorldScene::frustumPortalView.m_rect.minX = FLT_MAX;
            CWorldScene::frustumPortalView.m_rect.minY = FLT_MAX;
            CWorldScene::frustumPortalView.m_rect.maxX = -FLT_MAX;
            CWorldScene::frustumPortalView.m_rect.maxY = -FLT_MAX;
            CWorldScene::frustumPortalView.m_maxViewDepth = -1.0f;
            CWorldScene::s_exteriorPortalViews.SetCount(0);
            CWorldScene::s_portalViews.SetCount(0);
        }

        CWorldScene::s_viewerMapObjDef->RenderWithCallback(CWorldScene::s_viewerMapObjGroups);

        if (CWorldScene::frustumPortalView.m_maxViewDepth < 0.0f) {
            CWorldScene::sortTable.Clear();
        } else {
            CWorldScene::s_occlusionNearDepth = CWorldScene::frustumPortalView.m_maxViewDepth + 33.333332f;
            CWorldScene::CullSortTable(&CWorldScene::frustumPortalView.m_rect);
        }

        CRect fullRect = { 0.0f, 0.0f, 1.0f, 1.0f };
        CWorldScene::CullThroughPortal(&fullRect);
    } else {
        CWorldScene::s_cullPassStamp++;
        CRect fullRect = { 0.0f, 0.0f, 1.0f, 1.0f };
        CWorldScene::s_worldPortalView.m_rect = fullRect;
        CWorldScene::s_worldPortalView.m_maxViewDepth = 0.0f;
        CWorldScene::s_worldPortalView.m_numVertices = 0;
        CWorldScene::frustumPortalView.m_rect = fullRect;
        CWorldScene::frustumPortalView.m_maxViewDepth = 0.0f;
        CWorldScene::s_occlusionNearDepth = -10000.0f;
        CWorldScene::frustumPortalView.m_numVertices = 0;
        CWorldScene::CullSortTable(&CWorldScene::frustumPortalView.m_rect);
    }

    CWorldScene::CullMapObjDefGroup();
    CWorldScene::UpdateSortedModels();

#if defined(WOWDECOMP_ASSERTIONS)
    for (uint32_t i = 0; i < 64; i++) {
        CSortEntry& sortEntry = CWorldScene::sortTable.table[i];
        STORM_ASSERT(sortEntry.chunkList.Head() == NULL);
        STORM_ASSERT(sortEntry.liquidList.Head() == NULL);
        STORM_ASSERT(sortEntry.mapObjDefGroupList.Head() == NULL);
        STORM_ASSERT(sortEntry.doodadDefList.Head() == NULL);
        STORM_ASSERT(sortEntry.entityList.Head() == NULL);
        STORM_ASSERT(sortEntry.chunkOcclusionList.Head() == NULL);
        STORM_ASSERT(sortEntry.occluderList.Head() == NULL);
        STORM_ASSERT(sortEntry.antiOccluderList.Head() == NULL);
        STORM_ASSERT(sortEntry.portalList.Head() == NULL);
    }
#endif

    CWorldScene::sortTable.moveableMapObjDefGroupList.UnlinkAll();

    DayNight::DNInfo* info = DayNight::GetInfo();
    CImVector clearColor;

    if (!g_theGxDevicePtr->MasterEnable(GxMasterEnable_PolygonFill)) {
        clearColor.b = 0x00;
        clearColor.g = 0x00;
        clearColor.r = 0x00;
        clearColor.a = 0xFF;
    } else if (CWorldScene::s_worldPortalView.m_maxViewDepth < 0.0f) {
        clearColor = info->fogInterior.color;
    } else if (s_liquidTypeId || (!info->showSky && DayNight::GetFogOverride())) {
        clearColor = info->fog.color;
    } else {
        clearColor.b = 0x00;
        clearColor.g = 0x00;
        clearColor.r = 0x00;
        clearColor.a = 0x00;
#ifdef WOWDECOMP_TOOL_FEATURES
        // Tool features: the world editor's background color, seen when it hides the sky (WorldEditHooks.h).
        WorldEditGetBackgroundColor(clearColor);
#endif
    }

    GxSceneClear(GxBufferBit_Color | GxBufferBit_Depth, clearColor);
    CWorldScene::s_unk_B2EB68.Render();

    if (CWorldScene::camTargetEntity) {
        C3Vector position = C3Vector(CWorldScene::camTargetEntity->position.x, CWorldScene::camTargetEntity->position.y, CWorldScene::camTargetEntity->position.z + 2.0f);
        CWorldScene::BuildViewMatrices(position);
    } else {
        CWorldScene::BuildViewMatrices(CWorldScene::s_activeWorldView);
    }

    CM2Scene* scene = World::s_m2Scene;

    if (scene) {
        scene->m_flags |= CM2Scene::SCENE_FLAGS::WORLD_ANIMATION_ACTIVE;
        scene->AdvanceTime(static_cast<uint32_t>(CMath::fint_(time * 1000.0f)));
        scene->Animate(cameraPos);
        scene->m_flags &= ~CM2Scene::SCENE_FLAGS::WORLD_ANIMATION_ACTIVE;
    }

    CGUnit_C::UpdateMissileTrajectoryTargeting();
    CShadowQuery::Update();
    CShaderEffect::UpdateProjMatrix();
    CWorldScene::ApplyFogState();
    CWorldScene::RenderChunks();
    CWorldScene::RenderMapObjDefGroups();
    CWorldScene::RenderHorizon();

    if (CWorldScene::s_worldPortalView.m_maxViewDepth >= 0.0f) {
        if (CWorldScene::s_exteriorPortalViews.Count()) {
            CWorldScene::CreateInversePortalList();
            CWorldScene::RenderPortalList(&CWorldScene::s_exteriorPortalViews, 1);
        }

        if (CWorldScene::s_portalViews.Count()) {
            CWorldScene::RenderPortalList(&CWorldScene::s_portalViews, 0);
        }

        if (CWorldScene::s_interiorSkybox) {
            DayNight::SetBlendSky(0, CWorldScene::s_interiorSkybox, 0, info->interiorFogBlend);
            DayNight::SetBlendSky(1, nullptr, 0, 0.0f);
        }

        if (!s_liquidTypeId) {
#ifdef WOWDECOMP_TOOL_FEATURES
            const bool useSkyProjection = toolCamera && camera->m_clipRange.l > World::s_nearClip;
            C44Matrix worldProjection;
            if (useSkyProjection) {
                // The sky meshes are camera-relative and only a few yards across.
                worldProjection = g_theGxDevicePtr->m_projection;
                C44Matrix skyProjection;
                GxuXformCreateProjection_Exact(camera->FOV() * 0.6f, camera->m_aspect, World::s_nearClip,
                                               camera->m_clipRange.h, skyProjection);
                GxXformSetProjection(skyProjection);
                CShaderEffect::UpdateProjMatrix();
            }
#endif
            DayNight::RenderSky(&CWorldScene::s_worldPortalView);
#ifdef WOWDECOMP_TOOL_FEATURES
            if (useSkyProjection) {
                GxXformSetProjection(worldProjection);
                CShaderEffect::UpdateProjMatrix();
            }
#endif
        }
    }

    CWorldScene::RenderEntitys();
    Liquid::UpdateProceduralTextures();
    CWorldScene::PrepareLiquidInstances();

    if ((CWorld::enables & Enables::Enable_Water) && CWorldScene::s_liquidRenderer) {
        CWorldScene::s_liquidRenderer->Flush(CWorldScene::s_activeWorldView, 0);
    }

    CAaBox weatherBounds;
    weatherBounds.b = C3Vector(0.0f, 0.0f, 0.0f);
    weatherBounds.t = C3Vector(0.0f, 0.0f, 0.0f);

    if (World::s_weather && World::s_weather->GetActiveEffectBounds(&weatherBounds)) {
        weatherBounds.b.x = weatherBounds.b.x + CWorldScene::s_activeWorldView.x;
        weatherBounds.b.y = weatherBounds.b.y + CWorldScene::s_activeWorldView.y;
        weatherBounds.b.z = weatherBounds.b.z + CWorldScene::s_activeWorldView.z;
        weatherBounds.t.x = CWorldScene::s_activeWorldView.x + weatherBounds.t.x;
        weatherBounds.t.y = CWorldScene::s_activeWorldView.y + weatherBounds.t.y;
        weatherBounds.t.z = CWorldScene::s_activeWorldView.z + weatherBounds.t.z;
    }

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
    CursorReleaseItemMips();

    if (CWorld::enables & Enables::Enable_CollisionDebug) {
#ifdef WOWDECOMP_DEBUG_FEATURES
        // Debug feature: drawn at the end of the frame by WorldDebugRenderLate (WorldRender_Debug.cpp).
#else
        CWorldScene::RenderCollisionDebug();
        CMap::debugVertexArray.SetCount(0);
        CMap::debugIndexArray.m_count = 0;
#endif
    }
}

// STATIC: 0x00CD85F8
CM2Model* CBarrier::s_sparkles[4];

// STATIC: 0x00CD8608
HTEXTURE CBarrier::s_pattern;

// STATIC: 0x00CD860C
HTEXTURE CBarrier::s_mask;

// STATIC: 0x00CDD79C
static float s_patternPhase;

// VERIFY: 5b06e6d6 auto
// OFFSET: 0x00790900
CGxVertexPCT0T1::CGxVertexPCT0T1() {
    this->m_t0x = 0.0f;
    this->m_t0y = 0.0f;
    this->m_t1x = 0.0f;
    this->m_t1y = 0.0f;
}

// VERIFY: 758e6fc9 manual
// OFFSET: 0x007944C0
void CBarrier::AddAxisAlignedWall(const C2Vector& start, const C2Vector& end, float radius) {
    if (!this->m_mode) {
        return;
    }

    float t = FLT_MAX;
    C3Segment segment;
    segment.start = C3Vector(start.x, start.y, this->m_viewerPos.z);
    segment.end = C3Vector(end.x, end.y, this->m_viewerPos.z);
    float dist = CMath::sqrt_(NTempest::DistanceSquared(segment, this->m_viewerPos, &t));

    if (0.999f * radius < dist) {
        return;
    }

    float dx = segment.end.x - segment.start.x;
    float height = radius - dist;
    float dy = segment.end.y - segment.start.y;
    float dz = segment.end.z - segment.start.z;
    float halfWidth = height / CMath::sqrt_(dx * dx + dy * dy + dz * dz);

    float t0 = t - halfWidth;
    t0 = t0 < 0.0f ? 0.0f : (t0 >= 1.0f ? 1.0f : t0);
    float x0 = dx * t0 + segment.start.x;
    float y0 = dy * t0 + segment.start.y;
    float z0 = t0 * dz + segment.start.z;

    float t1 = halfWidth + t;
    t1 = t1 < 0.0f ? 0.0f : (t1 >= 1.0f ? 1.0f : t1);
    float z1 = dz * t1 + segment.start.z;

    C3Vector quad[4];
    quad[0] = C3Vector(x0, y0, height + z0);
    quad[1] = C3Vector(x0, y0, z0 - height);
    quad[2] = C3Vector(dx * t1 + segment.start.x, dy * t1 + segment.start.y, z1 - height);
    quad[3] = C3Vector(dx * t1 + segment.start.x, dy * t1 + segment.start.y, height + z1);
    this->AddBarrierConvexPoly(quad, 4, radius, nullptr, 0, 0);
}

// VERIFY: d2c5f0b9 manual
// OFFSET: 0x007946D0
void CBarrier::AddBarrier(const CAaBox& box, float radius) {
    if (!this->m_mode || !box.IsValid()) {
        return;
    }

    CAaBox grown;
    grown.b.x = box.b.x - 0.05f;
    grown.b.y = box.b.y - 0.05f;
    grown.b.z = box.b.z - 0.05f;
    grown.t.x = box.t.x + 0.05f;
    grown.t.y = box.t.y + 0.05f;
    grown.t.z = box.t.z + 0.05f;

    if (NTempest::Distance(grown, this->m_viewerPos) > radius) {
        return;
    }

    C3Vector quad[4];
    float bottom = grown.b.z - 1.0f;

    quad[0] = C3Vector(grown.b.x, grown.b.y, bottom);
    quad[1] = C3Vector(grown.b.x, grown.t.y, bottom);
    quad[2] = C3Vector(grown.b.x, grown.t.y, grown.t.z);
    quad[3] = C3Vector(grown.b.x, grown.b.y, grown.t.z);
    this->AddBarrierConvexPoly(quad, 4, radius, nullptr, 0, 0);

    quad[0] = C3Vector(grown.b.x, grown.t.y, bottom);
    quad[1] = C3Vector(grown.t.x, grown.t.y, bottom);
    quad[2] = C3Vector(grown.t.x, grown.t.y, grown.t.z);
    quad[3] = C3Vector(grown.b.x, grown.t.y, grown.t.z);
    this->AddBarrierConvexPoly(quad, 4, radius, nullptr, 0, 0);

    quad[0] = C3Vector(grown.t.x, grown.t.y, bottom);
    quad[1] = C3Vector(grown.t.x, grown.b.y, bottom);
    quad[2] = C3Vector(grown.t.x, grown.b.y, grown.t.z);
    quad[3] = C3Vector(grown.t.x, grown.t.y, grown.t.z);
    this->AddBarrierConvexPoly(quad, 4, radius, nullptr, 0, 0);

    quad[0] = C3Vector(grown.t.x, grown.b.y, bottom);
    quad[1] = C3Vector(grown.b.x, grown.b.y, bottom);
    quad[2] = C3Vector(grown.b.x, grown.b.y, grown.t.z);
    quad[3] = C3Vector(grown.t.x, grown.b.y, grown.t.z);
    this->AddBarrierConvexPoly(quad, 4, radius, nullptr, 0, 0);

    quad[0] = C3Vector(grown.b.x, grown.b.y, grown.t.z);
    quad[1] = C3Vector(grown.t.x, grown.b.y, grown.t.z);
    quad[2] = C3Vector(grown.t.x, grown.t.y, grown.t.z);
    quad[3] = C3Vector(grown.b.x, grown.t.y, grown.t.z);
    this->AddBarrierConvexPoly(quad, 4, radius, nullptr, 0, 0);
}

// VERIFY: dba1cd72 auto
// OFFSET: 0x00794AD0
void CBarrier::AddBarrierMapObjDefGroup(CMapObjDefGroup* mapObjDefGroup, float radius) {
    if (!this->m_mode) {
        return;
    }

    if (radius < NTempest::Distance(mapObjDefGroup->aaBox, this->m_viewerPos)) {
        return;
    }

    for (uint32_t i = 0; i < this->m_groups.Count(); i++) {
        if (this->m_groups.m_data[i] == mapObjDefGroup) {
            return;
        }
    }

    this->AddBarrier(mapObjDefGroup->aaBox, radius);
    this->m_groups.Add(1, &mapObjDefGroup);
}

// VERIFY: 6badcb93 manual
// OFFSET: 0x00799730
void CBarrier::Initialize() {
    CGxTexFlags flags;
    CStatus status;

    flags.m_filter = GxTex_Linear;
    flags.m_wrapU = 0;
    flags.m_wrapV = 0;
    CBarrier::s_mask = TextureCreate("XTextures\\FX\\LBTBarrierMask", flags, &status, 0);

    flags.m_wrapU = 1;
    flags.m_wrapV = 1;
    CBarrier::s_pattern = TextureCreate("XTextures\\FX\\LBTBarrier", flags, &status, 0);
}

// VERIFY: f774ccf6 manual
// OFFSET: 0x0078F510
void CBarrier::Destroy() {
    for (uint32_t i = 0; i < sizeof(CBarrier::s_sparkles) / sizeof(CBarrier::s_sparkles[0]); i++) {
        if (CBarrier::s_sparkles[i]) {
            CBarrier::s_sparkles[i]->Release();
            CBarrier::s_sparkles[i] = nullptr;
        }
    }

    if (CBarrier::s_mask) {
        HandleClose(reinterpret_cast<HOBJECT>(CBarrier::s_mask));
        CBarrier::s_mask = nullptr;
    }

    if (CBarrier::s_pattern) {
        HandleClose(reinterpret_cast<HOBJECT>(CBarrier::s_pattern));
        CBarrier::s_pattern = nullptr;
    }
}

// VERIFY: 52b19b7e manual
// OFFSET: 0x00794B50
void CBarrier::Render(const C3Vector& viewerPos, float elapsedSec) {
    if (!this->m_mode || !this->m_verts.Count()) {
        return;
    }

    int32_t contactCount = this->m_contacts.Count();

    if (contactCount > 4) {
        contactCount = 4;
    }

    for (int32_t i = 0; i < contactCount; i++) {
        CM2Model* sparkle = CBarrier::s_sparkles[i];

        if (!sparkle) {
            continue;
        }

        CBarrier::SContact& contact = this->m_contacts.m_data[i];
        const C3Vector& normal = contact.m_plane.n;
        C3Vector right;
        right.x = normal.y - normal.z * 0.0f;
        right.y = normal.z * 0.0f - normal.x;
        right.z = normal.x * 0.0f - 0.0f * normal.y;
        C3Vector up;
        up.x = right.y * normal.z - right.z * normal.y;
        up.y = right.z * normal.x - right.x * normal.z;
        up.z = right.x * normal.y - right.y * normal.x;
        C44Matrix transform(normal, right, up, contact.m_point);
        sparkle->SetAnimating(1);
        CM2Model* model = CBarrier::s_sparkles[i];

        if (model->m_attachParent) {
            model->m_runtimeFlags |= M2_FLAGS::M2_ATTACHED_DRAW_ENABLED;
        } else {
            model->m_runtimeFlags |= M2_FLAGS::M2_DRAW_ENABLED;
        }

        if (model->m_attachParent) {
            model->m_runtimeFlags |= M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED;
        } else {
            model->m_runtimeFlags |= M2_FLAGS::M2_PARTICLES_ENABLED;
        }

        CBarrier::s_sparkles[i]->SetWorldTransform(transform);
        CBarrier::s_sparkles[i]->SetFadeAlpha(this->m_contacts.m_data[i].m_strength);

        for (uint32_t j = 0; ; j++) {
            CM2Model* loaded = CBarrier::s_sparkles[i];

            loaded->EnsureInitialized();

            if (j >= loaded->m_shared->m_data->particles.count) {
                break;
            }

            CParticleEmitter2* emitter = CBarrier::s_sparkles[i]->GetParticleEmitter(j);
            emitter->SetWidth(100.0f);
            emitter->SetHeight(100.0f);
        }
    }

    C44Matrix world;
    world.Translate(-viewerPos);
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, world);
    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_DepthTest, 1);
    GxRsSet(GxRs_BlendingMode, GxBlend_Add);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    CGxTex* maskTex = TextureGetGxTex(CBarrier::s_mask, 1, nullptr);

    if (!maskTex) {
        return;
    }

    CGxTex* patternTex = TextureGetGxTex(CBarrier::s_pattern, 1, nullptr);

    if (!patternTex) {
        return;
    }

    g_theGxDevicePtr->RsSet(GxRs_Texture0, maskTex);
    GxRsSet(GxRs_TextureCoord0, 0);
    g_theGxDevicePtr->RsSet(GxRs_Texture1, patternTex);
    GxRsSet(GxRs_TextureCoord1, 1);
    C44Matrix identity;
    g_theGxDevicePtr->XformPushAndSet(GxXform_Tex0, identity);
    g_theGxDevicePtr->XformPushAndSet(GxXform_Tex1, identity);
    GxRsSet(GxRs_TextureShader0, 1);
    GxRsSet(GxRs_TextureShader1, 1);
    GxRsSet(GxRs_ColorOp1, GxTexOp_Mod);
    GxRsSet(GxRs_AlphaOp1, GxTexOp_Mod2x);
    uint32_t vertCount = this->m_verts.Count();
    uint32_t triangleCount = vertCount / 3;
    uint32_t bufferVertCount = 2 * vertCount;
    uint32_t indexCount = 6 * triangleCount;
    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPCT0T1), bufferVertCount);
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), indexCount);
    CGxVertexPCT0T1* vertices = reinterpret_cast<CGxVertexPCT0T1*>(g_theGxDevicePtr->BufLock(vertexBuf));
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    s_patternPhase = elapsedSec * 0.1f + s_patternPhase;

    if (s_patternPhase > PI) {
        s_patternPhase = s_patternPhase - PI;
    }

    if (vertices && indices) {
        int32_t passCount = 2 * triangleCount;

        for (int32_t t = 0; t < passCount; t++) {
            indices[0] = 3 * t;
            indices[2] = 3 * t + 2;
            indices[1] = 3 * t + 1;
            indices += 3;
            const CGxVertexPCT0T1* source = &this->m_verts.m_data[3 * (t / 2)];
            int32_t odd = t & 1;

            for (int32_t k = 0; k < 3; k++) {
                vertices->m_pos = source->m_pos;
                vertices->m_t0x = source->m_t0x;
                vertices->m_t0y = source->m_t0y;
                vertices->m_t1x = source->m_t1x;
                vertices->m_t1y = source->m_t1y;
                CImVector color;
                color.r = 0;
                color.b = 0xFF;
                color.a = source->m_color.a;
                color.g = odd ? 0xFF : 0;

                if (g_theGxDevicePtr->Caps().m_colorFormat == GxCF_rgba) {
                    CImVector swapped;
                    swapped.a = color.a;
                    swapped.r = 0xFF;
                    swapped.g = color.g;
                    swapped.b = 0;
                    color = swapped;
                }

                vertices->m_color = color;

                if (odd) {
                    vertices->m_t1x = source->m_t1x * 0.05f + 0.5f;
                    vertices->m_t1y = 0.05f * source->m_t1y - static_cast<float>(fmod(s_patternPhase, 3.1415927410125732)) * 1.5915494f;
                } else {
                    vertices->m_t1x = source->m_t1x * 0.1f;
                    vertices->m_t1y = 0.1f * source->m_t1y - static_cast<float>(fmod(s_patternPhase, 3.1415927410125732)) * 1.5915494f;
                }

                vertices++;
                source++;
            }
        }
    }

    g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
    vertexBuf->m_hasData = 1;
    g_theGxDevicePtr->BufUnlock(indexBuf, 0);
    indexBuf->m_hasData = 1;
    GxPrimVertexPtr(vertexBuf, GxVBF_PCT2);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = indexCount;
    batch.m_minIndex = 0;
    batch.m_maxIndex = bufferVertCount - 1;
    g_theGxDevicePtr->Draw(&batch, 1);
    GxXformPop(GxXform_Tex0);
    GxXformPop(GxXform_Tex1);
    g_theGxDevicePtr->RsPop();
    GxXformPop(GxXform_World);
    this->m_verts.SetCount(0);
    this->m_contacts.SetCount(0);
    this->m_chunks.m_count = 0;
    this->m_groups.m_count = 0;
}
