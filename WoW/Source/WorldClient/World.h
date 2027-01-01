#ifndef WOW_SOURCE_WORLDCLIENT_WORLD_H
#define WOW_SOURCE_WORLDCLIENT_WORLD_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Tempest/CBoundingBox.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/C2iVector.h"
#include "Engine/Source/Event/Types.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "Engine/Source/Tempest/CRect.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/c4vector.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "WoW/Source/Object/WGUID.h"
#include "Engine/Source/Services/Types.h"

class CAaSphere;
class CFrustum;
class CM2Lighting;
class CM2Model;
class CMapBaseObjLink;
class CMapObj;
class CMapObjDef;
class CMapObjDefGroup;
class CPortalView;
struct SMOPortal;
struct SMOPortalRef;

class CAaBox;
class C44Matrix;
class CiRect;
class GxuScene;

namespace Liquid {
    class CRenderer;
}
class CImVector;
class CM2Scene;
struct CMapEntity;
struct MINIMAPQUADINFO;
class Particulate;
class Weather;

// Query flags taken by World::Intersect, World::GetFacets, World::GetTris and
// World::GetIntersectingDoodadModels. Names are inferred from the 3.3.5 readers;
// neither the 0.5.3 nor the 4.1.0 symbols name them.
enum WORLD_QUERY_FLAGS : uint32_t {
    WORLD_QUERY_NONE                    = 0x00000000u,
    // M2 doodads without a collision GUID. Each bit selects the CM2Model hit-test mode.
    WORLD_QUERY_M2_COLLISION            = 0x00000001u, // Collision mesh.
    WORLD_QUERY_M2_RENDER               = 0x00000002u, // Render batches.
    WORLD_QUERY_M2_UNKNOWN_0x4          = 0x00000004u, // Same reader behavior as M2_RENDER except in QueryIntersectingModels; set by CGWorldFrame::HitTest.
    WORLD_QUERY_M2_NON_OPAQUE           = 0x00000008u, // Render batches with a non-opaque blend mode only.
    // WMO groups, mapped to SMOPoly ignore flags by CMapObj::CreateWmoIgnoreFlags.
    WORLD_QUERY_WMO_COLLISION           = 0x00000010u,
    WORLD_QUERY_WMO_RENDER              = 0x00000020u,
    WORLD_QUERY_WMO_CAMERA              = 0x00000040u, // Skips SMOPoly::F_NOCAMCOLLIDE faces.
    WORLD_QUERY_WMO_NON_OPAQUE          = 0x00000080u, // Render faces with a blended material only.
    WORLD_QUERY_TERRAIN                 = 0x00000100u,
    // Adds the per-area flight ceiling (MFBO) facets to box facet queries; set for flying movers.
    WORLD_QUERY_FLIGHT_BOUNDS           = 0x00000200u,
    // Set by CMovement_C for movers this client does not control; no reader found in 3.3.5.
    WORLD_QUERY_UNKNOWN_0x2000          = 0x00002000u,
    // World::GetFacets keeps facets with normal z >= cos(50 deg); WMO faces with SMOPoly 0x40 are skipped.
    WORLD_QUERY_WALKABLE_ONLY           = 0x00004000u,
    // Ghost movement: CGGameObject_C::IsCollidable rejects doors (gameobject type 0).
    WORLD_QUERY_IGNORE_DOORS            = 0x00008000u,
    // Liquids are tested only when the type has LIQUID_TYPE_FLAG_WATER_WALKING, unless WORLD_QUERY_LIQUID is also set.
    WORLD_QUERY_WATER_WALK_LIQUID       = 0x00010000u,
    WORLD_QUERY_LIQUID                  = 0x00020000u,
    // Doodads with a collision GUID and collidable map entities (via World::s_objectCollisionCallback).
    WORLD_QUERY_OBJECT_COLLISION        = 0x00100000u,
    WORLD_QUERY_OBJECT_RENDER           = 0x00200000u,
    WORLD_QUERY_OBJECT_UNKNOWN_0x400000 = 0x00400000u, // Same reader behavior as OBJECT_RENDER; no producer found.
    WORLD_QUERY_OBJECT_UNKNOWN_0x800000 = 0x00800000u, // Only read as part of WORLD_QUERY_OBJECT_MASK.
    // Skips culled doodads and entities; M2 and WMO hits are limited to opaque surfaces.
    WORLD_QUERY_VISIBLE_OPAQUE          = 0x01000000u,
    // QueryIntersectingModels also matches WMO doodads flagged MAPOBJ_FLAG_PROJ_TEX.
    WORLD_QUERY_PROJ_TEX_DOODADS        = 0x02000000u,
    // Enables the model and entity passes; with VISIBLE_OPAQUE only plain render/detail WMO faces remain. No producer found.
    WORLD_QUERY_ALL_OBJS_ALL_GEO      = 0x40000000u,
    // Facet queries substitute bounding-box facets for unloaded terrain areas and WMO groups instead of failing.
    WORLD_QUERY_UNLOADED_AS_BOUNDS      = 0x80000000u,

    WORLD_QUERY_M2_MASK                 = WORLD_QUERY_M2_COLLISION | WORLD_QUERY_M2_RENDER | WORLD_QUERY_M2_UNKNOWN_0x4 | WORLD_QUERY_M2_NON_OPAQUE,
    WORLD_QUERY_WMO_MASK                = WORLD_QUERY_WMO_COLLISION | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_WMO_CAMERA | WORLD_QUERY_WMO_NON_OPAQUE,
    WORLD_QUERY_LIQUID_MASK             = WORLD_QUERY_WATER_WALK_LIQUID | WORLD_QUERY_LIQUID,
    WORLD_QUERY_OBJECT_MASK             = WORLD_QUERY_OBJECT_COLLISION | WORLD_QUERY_OBJECT_RENDER | WORLD_QUERY_OBJECT_UNKNOWN_0x400000 | WORLD_QUERY_OBJECT_UNKNOWN_0x800000,
    WORLD_QUERY_DOODAD_MASK             = WORLD_QUERY_M2_MASK | WORLD_QUERY_OBJECT_MASK,
    WORLD_QUERY_ENTITY_MASK             = WORLD_QUERY_OBJECT_MASK | WORLD_QUERY_ALL_OBJS_ALL_GEO,
    WORLD_QUERY_MODEL_MASK              = WORLD_QUERY_DOODAD_MASK | WORLD_QUERY_ALL_OBJS_ALL_GEO,
    WORLD_QUERY_COLLISION_MASK          = WORLD_QUERY_M2_COLLISION | WORLD_QUERY_WMO_COLLISION | WORLD_QUERY_TERRAIN | WORLD_QUERY_OBJECT_COLLISION,
    // 0x200122 in 3.3.5: terrain is part of the render query (projected textures, footprints, render intersects).
    WORLD_QUERY_RENDER_MASK             = WORLD_QUERY_M2_RENDER | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_TERRAIN | WORLD_QUERY_OBJECT_RENDER,
    // Model hits resolved against render geometry (CM2Scene::EndHitTest) rather than the collision world.
    WORLD_QUERY_RENDER_HIT_TEST_MASK    = WORLD_QUERY_M2_RENDER | WORLD_QUERY_M2_UNKNOWN_0x4 | WORLD_QUERY_M2_NON_OPAQUE | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_WMO_NON_OPAQUE
                                        | WORLD_QUERY_OBJECT_RENDER | WORLD_QUERY_OBJECT_UNKNOWN_0x400000 | WORLD_QUERY_VISIBLE_OPAQUE,
};

typedef void (*CALLBACK_FUNC)(float, void*);

class CChunkLiquid;
class CDetailDoodadInst;
class CMapBaseObj;
class CMapChunk;
#ifdef WOWDECOMP_TOOL_FEATURES
class CSimpleCamera;
#endif
class CMapDoodadDef;
class CMapDoodadDefMapChunkLink;

class CMapDoodadDefMapChunkLink {
    public:
    /* 0000 */ uint32_t m_objectIndex;
    /* 0004 */ CMapDoodadDef* m_owner;
    /* 0008 */ CMapBaseObj* m_ref;
    /* 000C */ TSLink<CMapDoodadDefMapChunkLink> m_refLink;
    /* 0014 */ TSLink<CMapDoodadDefMapChunkLink> m_ownerLink;
};

class CDestructibleProxy;
class CWorldAntiOccluder;
class CWorldOccluder;
class CBarrier;
class CSortTable;
class CMapAreaLow;
struct SMOFog;

class CSortEntry {
    public:
    /* 0000 */ TSList<CMapChunk, TSGetExplicitLink<CMapChunk> > chunkList;
    /* 000C */ TSList<CMapObjDefGroup, TSGetExplicitLink<CMapObjDefGroup> > mapObjDefGroupList;
    /* 0018 */ TSList<CMapEntity, TSGetExplicitLink<CMapEntity> > entityList;
    /* 0024 */ TSList<CMapDoodadDef, TSGetExplicitLink<CMapDoodadDef> > doodadDefList;
    /* 0030 */ TSList<CChunkLiquid, TSGetExplicitLink<CChunkLiquid> > liquidList;
    /* 003C */ TSList<CWorldOccluder, TSGetExplicitLink<CWorldOccluder> > occluderList;
    /* 0048 */ TSList<CWorldAntiOccluder, TSGetExplicitLink<CWorldAntiOccluder> > antiOccluderList;
    /* 0054 */ TSList<CMapChunk, TSGetExplicitLink<CMapChunk> > chunkOcclusionList;
    /* 0060 */ TSList<void> portalList;

    CSortEntry();
};

struct OcclusionVolumeData {
    /* 0000 */ CAaBox m_bounds;
    /* 0018 */ C3Vector* m_positions;
    /* 001C */ uint32_t m_positionCount;
};

struct WorldOccluderData {
    /* 0000 */ int32_t m_mapId;
    /* 0004 */ CAaBox m_bounds;
    /* 001C */ C3Vector* m_verts;
    /* 0020 */ uint32_t m_count;

    WorldOccluderData(int32_t mapId, float depth, C3Vector* verts, uint32_t count);
};

struct OcclusionVolume {
    enum FLAGS : uint32_t {
        NONE = 0x0,
        // AddVolume is called with clipToView off.
        NO_VIEW_CLIP = 0x1,
        // Kept when CreateOcclusionVolumes runs with onlyFlagged.
        UNKNOWN_2 = 0x2,
    };

    /* 0000 */ int32_t m_mapID;
    /* 0004 */ uint32_t m_flags; // FLAGS
    /* 0008 */ OcclusionVolumeData m_data;
};

struct SPortalExt {
    enum FLAGS : uint16_t {
        F_SCREEN_CULLED = 0x1,
        F_INTERSECT_NEAR = 0x2,
        F_EXTERIOR_VIEW_HANDLED = 0x4, // Guards repeated exterior portal-view processing.
        F_INTERIOR_VIEW_HANDLED = 0x8, // Set after interior portal-view processing.
        F_NO_OCCLUSION = 0x10, // Forwarded to TransformAndClipVerts.
    };

    /* 0000 */ uint16_t flags;
    /* 0002 */ uint16_t unused_0002;
    /* 0004 */ CRect rect;
    /* 0014 */ uint32_t stamp;
    /* 0018 */ uint32_t pad;
};

struct WorldStatus {
    /* 0000 */ uint32_t m_prepareAll;
    /* 0004 */ uint32_t m_chunksChanged;
};

struct SWModelFadeout {
    /* 0000 */ CMapEntity* m_entity;
    /* 0004 */ uint32_t m_startTime;
    /* 0008 */ float m_alpha;
    /* 000C */ uint32_t unused_000C;
    /* 0010 */ WOWGUID m_transportGuid;
    /* 0018 */ C44Matrix m_localTransform;
    /* 0058 */ TSLink<SWModelFadeout> m_link;
};

extern TSExplicitList<SWModelFadeout, offsetof(SWModelFadeout, m_link)> s_fadeoutList;
extern TSExplicitList<SWModelFadeout, offsetof(SWModelFadeout, m_link)> s_fadeoutDataPool;

class CWorldScene {
    public:
    enum CLIP_SIDE : int32_t {
        SIDE_ON = 0,
        SIDE_POS = 1,
        SIDE_NEG = 2,
    };

    static bool IsBeyondFadeDistance(const C3Vector& position, uint32_t fadeLevel);
    static Liquid::CRenderer* s_liquidRenderer;
    static TSExplicitList<CWFrustum, offsetof(CWFrustum, link)> frustumFreeList;
    static int32_t frustumIndex;
    static C3Vector s_frustumCorners[8];

    static void GetFrustumCorners(C3Vector* corners);
    static CWFrustum frustumStack[32];

    // INLINED: the top of the frustum stack.
    static CWFrustum& FrustumGet() {
        return frustumStack[frustumIndex];
    }

    static GxuScene s_unk_B2EB68;
    static HTEXTURE s_defaultBlendTexture;
    static HTEXTURE s_defaultTexture;
    static BOOL s_hasPendingExteriorGroups;
    static int32_t s_fogPermute;
    static float s_fogFovPadding;
    static CMapEntity* camTargetEntity;
    static C3Vector s_activeWorldView;
    static C3Vector camTarget;
    static C4Plane camPlaneXY;
    static C4Plane camPlane;
    static C44Matrix viewMatrix;
    static C44Matrix camTransportView;
    static C44Matrix camTransportMtx;
    static WOWGUID camTransportGUID;
    static C44Matrix s_viewProjMatrix;
    static C4Vector s_viewProjW;
    static CBoundingBox viewPort;
    static CFrustum s_clipFrustum;
    static CAaBox boundingBox;
    static CiRect s_frustumChunkRect;
    static CPortalView frustumPortalView;
    // Screen area through which the exterior world is visible, grown by MergeIntoWorldRect;
    // m_maxViewDepth < 0 means none of it is (name inferred).
    static CPortalView s_worldPortalView;
    static char* s_interiorSkybox;
    // Set by CMapObj::RenderInterior when a viewer group is not exterior-classified (name inferred).
    static int32_t s_interiorGroupRendered;
    static float s_lodFarClip;
    static C3Vector camVec;
    static C44Matrix projMatrix;
    static C44Matrix s_clipBufferMatrix;
    static const int32_t CLIP_BUFFER_WIDTH = 384; // Screen columns of the occlusion clip buffer (name inferred).
    static float s_clipBuffer[CLIP_BUFFER_WIDTH];
    static uint8_t s_clipBufferMask[CLIP_BUFFER_WIDTH];
    static uint32_t s_chunksRendered;
    static float s_occlusionNearDepth;
    static float s_occlusionFarDepth;
    static uint32_t nDoodadsRendered;
    static CBarrier s_barrier;
    static CSortTable sortTable;
    static TSGrowableArray<CPortalView> s_exteriorPortalViews;
    static TSGrowableArray<CPortalView> s_portalViews;
    static CMapObjDef* s_curMapObjDef;
    static CMapObjDef* s_viewerMapObjDef;
    static CMapObjDef* s_viewerMovedMapObjDef;
    static TSList<void, TSGetExplicitLink<void> > s_unkList9FreeList;
    static TSGrowableArray<uint32_t> s_viewerMovedMapObjGroups;
    static TSGrowableArray<uint32_t> s_viewerMapObjGroups;
    static float s_fadeDist[5];
    static float s_fadeDistDefault[5];
    static float s_fadeDistMin[5];
    static float s_fadeDistMinSqr[5];
    static float s_fadeRangeDefault[5];
    static float s_fadeSizeDefault[5];
    static int32_t s_cullPassStamp;

    static void ClearObjectFadeoutList();
    static uint32_t s_unused_CD8624;
    static uint32_t s_unused_CD8774;

    static void BuildViewMatrices(const C3Vector& position);
    static void UpdateSortedModels();
    static void RenderEntitys();
    static void CullModelSplitBody(CM2Model* model, uint32_t boneId, int32_t skip);
    static void CullModelRecursive(CM2Model* model);
    static void RequestModelStreaming(CM2Model* model, const CAaBox* box);
    static void RenderStreamingRequestDecal(CM2Model* model, const CAaBox* box, float scale);
    static void RenderBarriers(float elapsedSec);
    static void RenderParticulate();
    static void RenderWeather();
    static void Destroy();
    static void Initialize();
    static void ScaleFadeDist(float scale);
    static void Update(C3Vector* camPos, C3Vector* camTarget);
    static void GetNearestCornerToCamera(CAaBox* box, C3Vector* outCorner);
    static void __fastcall AddMapChunk(CMapChunk* mapChunk);
    static void AddMapObjDefGroup(CMapObjDef* mapObjDef, CMapObjDefGroup* mapObjDefGroup);
    static void ComputeExteriorSortDistances();
    static void AddMapChunkToRenderList(CMapChunk* chunk, C3Vector* pos);
    static void AddMapObjDefGroupToSortTable(uint32_t groupNum, void* param);
    static void MergeIntoWorldRect(CPortalView* portalView);
    static void MergeIntoFrustumRect(CPortalView* portalView);
    static void AddEntityToSortTable(CMapEntity* entity);
    static CWFrustum* AllocFrustum();
    static int32_t FrustumCull(CAaBox* box);
    static int32_t FrustumCull(const C3Vector& center, float radius);
    static void __fastcall FrustumSet(const C3Vector* corners, const CRect& rect);
    static void FrustumSet(CRect* rect);
    static void FrustumSet(CFrustum* frustum);
    static void FrustumPush();
    static void FrustumPop();
    static void FrustumXform(const C44Matrix& mat);
    static bool InsideFrustumRect(CiRect* rect);
    static C3Vector* GetCamTarget();
    static void ApplyFogState();
    static void RenderLiquidPass();
    static void CullLiquid(CSortEntry* entry);
    static void UpdateOcclusion(CSortEntry* entry);
    static void BuildHorizonProjection(C44Matrix* projection);
    static void AddHorizonChunk(CMapAreaLow* area);
    static void AddHorizonMapObjDef(CMapObjDef* def);
    static void AddWorldOccluders();
    static void CreateOcclusionVolumes(const C3Vector* eye, const C3Vector* corners, int32_t onlyFlagged);
    static void PrepareLiquidInstances();
    static void AddChunkToSortList(CDetailDoodadInst* inst);
    static void AddToDistanceBucket(CChunkLiquid* liquid, const C3Vector& pos);
    static void AddDoodadDefModelToModelScene(CMapDoodadDef* doodadDef);
    static void AddDoodadDefs(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* linkList, uint32_t index);
    static void CullDoodadsExterior(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* linkList, uint8_t fadeLevel);
    static void CullMapObjDefGroups(CSortEntry* sortEntry, CRect* rect, uint32_t index);
    static void CullThroughPortal(CRect* rect);
    static void CreateInversePortalList();
    static void RenderPortalList(TSGrowableArray<CPortalView>* views, int32_t interior);
    static void UpdateViewerLiquid();
    static void CullDoodadsInterior(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* linkList, CWFrustum* frustum, uint16_t fadeLevel, int32_t interior);
    static void CullEntitysInterior(TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> >* linkList, CWFrustum* frustum, BOOL force, int32_t interior);
    static void Render(const C3Vector& cameraPos, float time);
    static void RenderDetailDoodads();
    static void RenderOccluders();
    static void RenderDebugFrustum();
    static void RenderClipVolumes();
    static void SetWorldProjection(C44Matrix& mat);
    static void RenderChunksSolid();
    static void RenderChunksZoneDebug();
    static void RenderChunksSinglePass();
    static void PushExteriorPortalView(CPortalView* portalView);
    static void PushPortalView(CPortalView* portalView);
    static float DistanceToCamPlaneXY(const C3Vector* pos);
    static void __stdcall ClipVerts(C3Vector* verts, uint32_t count, C3Vector** outVerts, uint32_t* outCount);
    static void __stdcall CalcScreenRectFromVerts(CRect& rect, C3Vector* clippedVerts, uint32_t clippedCount);
    static void LocateViewer3();
    static void RenderCollisionDebug();
    static uint32_t AddViewerGroup(TSGrowableArray<uint32_t>* groups, uint32_t group);
    static void SetupLighting(CM2Lighting* lighting, C3Vector* view);
    static void SetCameraTarget(CMapEntity* entity, WOWGUID transportGuid);

    /* 0000 */ uint8_t unused_0000[16];
    /* 0010 */ uint32_t unused_0010;
    /* 0014 */ uint8_t unused_0014[24];
    /* 002C */ uint32_t unused_002C;
    /* 0030 */ uint8_t unused_0030[28];
    /* 004C */ uint32_t unused_004C;
    /* 0050 */ uint8_t unused_0050[32];
    /* 0070 */ uint32_t unused_0070;
    /* 0074 */ uint8_t unused_0074[4];
    /* 0078 */ uint32_t unused_0078;
    /* 007C */ uint32_t unused_007C;
    /* 0080 */ uint8_t unused_0080[8];
    /* 0088 */ uint32_t unused_0088;
    /* 008C */ uint8_t unused_008C[36];
    /* 00B0 */ uint32_t unused_00B0;
    /* 00B4 */ uint8_t unused_00B4[64];
    /* 00F4 */ uint32_t unused_00F4;
    /* 00F8 */ uint8_t unused_00F8[36];
    /* 011C */ uint32_t unused_011C;
    /* 0120 */ uint8_t unused_0120[16];
    /* 0130 */ uint32_t unused_0130;
    /* 0134 */ uint32_t unused_0134;
    /* 0138 */ uint8_t unused_0138[52];
    /* 016C */ uint32_t unused_016C;
    /* 0170 */ uint8_t unused_0170[84];
    /* 01C4 */ uint32_t unused_01C4;
    /* 01C8 */ uint8_t unused_01C8[28];
    /* 01E4 */ uint32_t unused_01E4;

    private:
    static void RenderHorizon();
    static void CullDoodads(CSortEntry* sortEntry, uint16_t fadeLevel);
    static void CullChunks(CSortEntry* sortEntry, uint32_t index);
    static void CullSortTable(CRect* rect);
    static void CullHorizon(CRect* rect);
    static void CullMapObjDefGroup();
    static void CullEntitys(CSortEntry* sortEntry);
    static void CullChunks(CSortEntry* entry, int32_t index);
    static void RenderChunks();
    static void RenderMapObjDefGroups();
};

extern C3Vector s_camPosLocal;
extern C3Vector s_camTargetLocal;
extern C4Plane s_camPlaneLocal;
extern C44Matrix s_modelViewProj;
extern C44Matrix s_viewProj;
extern C44Matrix s_modelView;
extern C44Matrix s_mapObjToWorld;
extern SPortalExt s_portalExt[2048];
extern int32_t s_curGroupIsInterior;
extern int32_t s_cullStateValid;
extern int32_t s_interiorPass;
extern uint32_t s_maxPortalDepth;
extern WOWGUID s_highlightedObjectGuid;

class WMOAreaTableRec;

namespace World {
#ifdef WOWDECOMP_TOOL_FEATURES
    CSimpleCamera* GetViewCamera();
#endif
    class TriData;
    class HitTestDebug {
        public:
        // m_type: the kind of map object that was hit (set by CMap::SetHitTestDebug).
        enum TYPE : int32_t {
            TYPE_NONE = 0,
            TYPE_DOODAD = 1, // CMapBaseObj::Type_DoodadDef
            TYPE_ENTITY = 2, // CMapBaseObj::Type_Entity
            TYPE_UNKNOWN_3 = 3, // Never set.
            TYPE_MAP_OBJ_GROUP = 4, // CMapBaseObj::Type_MapObjDefGroup
        };

        struct Model {
            /* 0000 */ const char* m_name;
            /* 0004 */ int32_t m_depth;
            /* 0008 */ CAaBox m_bbox;
            /* 0020 */ CAaSphere m_sphere;
            /* 0030 */ uint32_t m_numGeometryBatches;
            /* 0034 */ uint32_t m_numPrimitives;
            /* 0038 */ uint32_t m_numOtherBatches;
            /* 003C */ uint32_t m_numBones;
            /* 0040 */ uint32_t m_numLights;
            /* 0044 */ uint32_t m_numCurrentLights;
            /* 0048 */ uint32_t m_attachmentId;
            /* 004C */ float m_attachmentScale;
            /* 0050 */ CM2Model* m_model;
            /* 0054 */ uint32_t m_numCombinableBatches;
            /* 0058 */ uint32_t m_instanceCountMax;
            /* 005C */ const char* m_groupName;
            /* 0060 */ uint32_t m_groupNum;
            /* 0064 */ uint32_t m_groupFlags;
            /* 0068 */ int32_t m_doodadSet;
        };

        struct Parent {
            /* 0000 */ const char* m_name;
            /* 0004 */ const char* m_groupName;
            /* 0008 */ C2iVector m_chunkOffset;
        };

        /* 0000 */ int32_t m_type; // TYPE
        /* 0004 */ uint32_t m_numModels;
        /* 0008 */ uint32_t m_numParents;
        /* 000C */ Model m_models[16];
        /* 06CC */ Parent m_parents[8];
        /* 074C */ CAaBox m_bbox;
        /* 0764 */ CAaSphere m_sphere;
        /* 0774 */ C3Vector m_labelPos;
    };

    struct LiquidQueryResult {
        /* 0000 */ int32_t m_liquidType;
        /* 0004 */ C3Vector m_offset;
    };

    extern CALLBACK_FUNC s_loadProgressCallback;
    extern void* s_loadProgressParam;
    extern C3Vector s_currentWorldPos;

    void GetFrustumCorners(C3Vector* corners);
    void PrepareAreaOfInterest(const C3Vector& position);
    void SetLoadProgressCallback(CALLBACK_FUNC callback, void* param);
    void UnloadMap();

    class ObjectCollisionData {
        public:
        /* 0000 */ CM2Model* m_model;
        /* 0004 */ CAaBox m_bounds;
        /* 001C */ float m_scale;
        /* 0020 */ C44Matrix m_mat;

        ObjectCollisionData();
    };

    extern int32_t (*s_objectCollisionCallback)(WOWGUID* guid, uintptr_t param, ObjectCollisionData* data, uint32_t flags);

    C3Vector* GetCamPos();
    void SetObjectCollisionCallback(int32_t (*callback)(WOWGUID* guid, uintptr_t param, ObjectCollisionData* data, uint32_t flags));
    void FindOrCreateDestructibleProxy(CDestructibleProxy* proxy);
    void CreateWaterRipple(const C3Vector& pos, float facing, float size, float life, float width, float growth, int32_t type, int32_t player);
    int32_t QueryLiquidSounds(CMapEntity* entity, float radius, TSGrowableArray<World::LiquidQueryResult>& results);
    int32_t QueryLiquidStatus(C3Vector* pos, int32_t* liquidType, float* height);
    int32_t ObjectIsDrawable(CMapBaseObj* object);
    int32_t QueryObjectInside(CMapEntity* entity);
    int32_t QueryAreaIdAtPosition(const C3Vector* position, int32_t* areaId);
    double GetFramerate();
    bool QueryMapObjIDs(CMapEntity* entity, int32_t* wmoId, int32_t* wmoHash, int32_t* groupNum);
    int32_t QueryMapObjZoneName(CMapEntity* entity, const char** zoneName);
    int32_t QueryMapObjSubzoneName(CMapEntity* entity, const char** subzoneName, int32_t* areaId);
    bool QueryMapObjAreaTable(CMapEntity* entity, WMOAreaTableRec** groupRec, WMOAreaTableRec** rootRec, int32_t* wmoGroupId);
    int32_t QueryMapObjFileName(CMapEntity* entity, const char** fileName);
    bool QueryMapObjMinimap(CMapEntity* entity, CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint8_t indoorArea);
    bool QueryMapObjMatrix(CMapEntity* entity, C44Matrix* matrix, C44Matrix* invMatrix);
    void Preload(const C3Vector& position, BOOL showLoading);
    int32_t QueryMapId();
    void UpdateObjectFadeouts();
    void Update(const C3Vector& position);
    int32_t QueryOutdoors(CMapEntity* entity);
    int32_t QueryObjectLiquid(CMapEntity* entity, int32_t* liquidType, float* height, int32_t* unknown4);
    void NewFootprint(int32_t textureId, const float* size, const C3Vector* position, float facing, int32_t left, int32_t terrainType, int32_t activePlayer);
    int32_t QueryGroundType(CMapEntity* entity, int32_t* groundType);
    int32_t QueryObjectLiquidFlags(CMapEntity* entity, int32_t* flag8, int32_t* flag9);
    int32_t SceneCamLiquidStatus(float* depth);
    int32_t QueryCameraFog(SMOFog* fog, CMapObjDef** mapObjDef, uint8_t* found, TSGrowableArray<uint32_t>** groups, float* distance);

    class FacetData {
        public:
        TSGrowableArray<CFacet> facets;
        TSGrowableArray<uint64_t> facetIds;

        FacetData() {
            this->facets.m_chunk = 256;
            this->facetIds.m_chunk = 256;
        }
    };

extern CM2Scene* s_m2Scene;
extern Weather* s_weather;
extern float groundEffectDistValueSqr;
extern C4Vector texVect[8];
extern int32_t lodMax;
void SetFrameCntCallback(void (*callback)());
extern int32_t lodMin;
extern C44Matrix idMat;
extern float farClip;
extern float s_horizonFarClipScale;
extern float s_horizonNearClipScale;
extern int32_t s_detailDoodadDensity;
extern float s_nearClip;
extern float s_prevFarClip;
extern int32_t s_texCacheDirty;
extern uint32_t s_texCacheOverride;
extern int32_t s_waterLOD;

int32_t FrustumCull(const CAaBox& box);
int32_t ProjectPositionCallback(const C3Vector& position, float& height, void* param);
void ProjectTextureCallback(const CAaBox& box, const CImVector& color, int32_t index, void* param, BOOL forceProjection);
bool MapIsDungeon();
void ObjectDestroy(CMapEntity* entity);
void ObjectSetUpdateCallback(CMapEntity* entity, int32_t (*func)(void*, uint32_t, uint64_t, uintptr_t), void* param);
void SetDetailDoodadDensity(int32_t density);
void SetDetailDoodadDist(float dist);
void SetFarClip(float farClip);
void SetHorizonFarClipScale(float scale);
void SetHorizonNearClipScale(float scale);
void SetNearClip(float nearClip);
void SetTexLodBias(float bias);
float ValidateFarClip(float farClip, int32_t mapID);
    bool NDCClip(C3Vector* verts, uint32_t p_inCount, C3Vector*** outVerts, uint32_t* outCount);
    bool GetFacets(CAaBox* queryBox, CAaBox* box, FacetData* facets, uint32_t flags, uint32_t* status);
    bool NDCXform(CFrustum* frustum, C44Matrix* out, bool includeTranslation);
    bool IsValidPosition(float x, float y, float z, float margin);
    bool IsValidPosition(const C3Vector& position, float margin);
    void AddAaBoxFacets(CAaBox* box, FacetData* facets);
    uint32_t TriDataToFacetData(void* unused, FacetData* facets, WOWGUID guid);
    bool GetFacets(CAaBox* box, FacetData* facets, uint32_t flags, uint32_t* status);
    bool GetFacets(CFrustum* frustum, FacetData* facets, uint32_t flags, uint32_t* status);
    int32_t GetFlightBoundsLower(const C3Vector& pos, float* height);
    int32_t Intersect(const C3Vector& start, const C3Vector& end, C3Vector* hit, float* dist, uint32_t flags, HitTestDebug* debug);
    void ObjectSetModel(CMapEntity* entity, CM2Model* model);
    void ObjectSetMoveable(CMapEntity* entity, int32_t moveable);
    int32_t ObjectIsLoaded(CMapBaseObj* object);
    int32_t ObjectIsWMO(CMapBaseObj* object);
    void ObjectSetHidden(CMapEntity* entity, BOOL hidden);
    void ObjectEnableCollision(CMapBaseObj* object, BOOL enable);
    void FreeDestructibleProxy(CDestructibleProxy* proxy);
    void ObjectUpdate(CMapBaseObj* object, const C3Vector* position, float facing, float pitch, float roll, BOOL snap);
    void ObjectSetAlwaysExterior(CMapBaseObj* object, BOOL enable);
    int32_t ObjectMoveDoodads(CMapBaseObj* source, uint16_t doodadSet, CMapBaseObj* target, uint16_t targetDoodadSet);
    void ObjectSetDoodadEmittersIgnoresDistance(CMapBaseObj* object, BOOL ignore, uint16_t doodadSet);
    void ObjectSetDoodadsEnabled(CMapBaseObj* object, BOOL enable, uint16_t doodadSet);
    void ObjectSetEventCallback(CMapBaseObj* object, void (*callback)(CM2Model* model, uint32_t boneId, uint32_t eventId, uint32_t data, const C3Vector* position, uint32_t time, uint64_t param), uint64_t param, uint16_t doodadSet);
    void ObjectGetExtents(CMapBaseObj* object, CAaBox* extents);
    uint64_t QueryObjectParentParam64(CMapBaseObj* object);
    void ObjectSetRenderEnabled(CMapBaseObj* object, BOOL enable);
    bool GetTris(const CAaBox& box, World::TriData* triData, uint32_t flags);
    uint32_t GetIntersectingDoodadModels(CM2Model** models, uint32_t maxModels, const CAaBox& box, uint32_t flags);
    void ObjectSetSequence(CMapEntity* entity, uint32_t sequence, int32_t unknown3, int32_t doodadSet);
    void ObjectSetShadow(CMapEntity* entity, uint32_t shadow, uint32_t mask); // shadow and mask use MAP_OBJECT_CREATE_FLAGS bits
    void ObjectSetSequenceFinishedCallback(CMapEntity* entity, void (*callback)(CM2Model* model, uint32_t boneId, uint32_t sequenceId, int32_t interrupted, uint32_t time, uint64_t param), uint64_t param, uint16_t doodad);
    bool ObjectTestConvexVolume(CMapEntity* entity, const C3Vector& point);
    void ObjectUpdate(CMapEntity* entity, const C44Matrix& matrix);
}

class CWorld {
    friend class CWorldScene; // (inferred) uses particulate
    friend class CWorldParam; // (inferred) uses maxLights
    friend class CMapChunk; // (inferred) uses detailDoodadTest, shadowMipLevel
    friend class CDetailDoodad; // (inferred) uses detailDoodadAlphaRef
    public:
    static float s_unk_ADEEE4;
    static float s_unk_CD7758;

    static void Render(const C3Vector& cameraPos, float time);
    static int32_t s_waterRipples;
    static int32_t s_worldPoolUsage;
    static int32_t terrainAlphaBitDepth;
    static float farFog;
    static WorldStatus status;
    static int32_t frameCnt;
    static int32_t s_elapsedTicks;
    static float s_elapsedTimeSec;
    static uint32_t enables;
    static uint32_t enables2;
#if defined(WOWDECOMP_DEBUG_FEATURES) || defined(WOWDECOMP_TOOL_FEATURES)
    // Port: the debug and tool builds' own switches (DebugEnables in Types.h), shared by the console commands and the
    // editor's view toggles.
    static uint32_t debugEnables;
    // DebugEnable_NoPortalCulling (the portalVis command; the editor's See-Through WMOs turns it on too): WMO groups draw
    // without being culled to portals. While on:
    // - every WMO group in view draws on its own, the interior ones too (CWorldScene::AddMapObjDefGroup puts them in the
    //   sort table, CMapObjDef::CullMapObjDefGroupFromExterior draws them directly), and the terrain and object
    //   occlusion leave the interior groups alone;
    // - the camera always counts as outside (CWorldScene::LocateViewer3 finds no viewer group), so nothing is culled to
    //   the portals of the group it is in.
    // The exterior shells still draw, so from outside a building looks as before and its interior draws behind its
    // walls. Only the editor's See-Through WMOs, built on this switch, also hides the shells that enclose interior
    // groups, to see inside (WorldEditHooks.h); portalVis alone never does. Off by default.
    static bool NoPortalCulling();
    static void SetNoPortalCulling(bool on);
#endif
    static uint32_t m_M2PassMask;
    static CAaBox s_groupAreaOfInterest;
    static CAaBox s_objectAreaOfInterest;
    static CiRect chunkRect;
    static CiRect gbChunkRect;
    static CiRect gbChunkRectOld;
    static float detailDoodadDist;
    static HTEXTURE shadowModTexture;

    static void UpdateTextureCacheBudget();
    static void SetShadowColor(const CImVector& color);
    static int32_t ConsoleCommand_CharacterAmbient(const char* command, const char* arguments);
    static void Destroy();
    static void Initialize();
    static void LoadMap(const char* mapName, C3Vector* position, int32_t zoneID, int32_t unused4);
    static void ObjectDestroy(CMapBaseObj* object);
    static CMapBaseObj* ObjectCreate(const char* name, const C3Vector& position, float facing, BOOL waitLoad, int32_t snap, uint64_t guid, uint32_t doodadSetCount, const int16_t* doodadSets, float* radius, uint32_t id);
    static void Update(C3Vector* camPos, C3Vector* camTarget, C3Vector* position);

#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug features (World_Debug.cpp): 0.5.3 console commands and render modes, stripped from the 3.3.5 release build.
    static void DebugRegisterConsoleCommands();
    static int32_t ConsoleCommand_DebugBSP(const char* command, const char* arguments);
    static int32_t ConsoleCommand_DebugZones(const char* command, const char* arguments);
    static int32_t ConsoleCommand_DetailDoodadTest(const char* command, const char* arguments);
    static int32_t ConsoleCommand_EnumTextureGxCache(const char* command, const char* arguments);
    static int32_t ConsoleCommand_EnumTextures(const char* command, const char* arguments);
    static int32_t ConsoleCommand_GroupOnly(const char* command, const char* arguments);
    static int32_t ConsoleCommand_MapObjLightMode(const char* command, const char* arguments);
    static int32_t ConsoleCommand_PortalVis(const char* command, const char* arguments);
    static int32_t ConsoleCommand_Proj(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowAABoxes(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowCollision(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowCrappyBatches(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowDoodads(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowMapObjBSP(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowMapObjLight(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowMapObjTex(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowMapObjs(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowNormals(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowOccluders(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowPortals(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowQuery(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowTerrain(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowTris(const char* command, const char* arguments);
    static int32_t ConsoleCommand_WaterMaxLOD(const char* command, const char* arguments);
    static int32_t ConsoleCommand_WaterShow(const char* command, const char* arguments);
    static int32_t ConsoleCommand_WaterSpecular(const char* command, const char* arguments);
    static int32_t ConsoleCommand_WaterWaves(const char* command, const char* arguments);
    // The object types 0.5.3's CMap counted, in its order (names of ours).
    enum MAP_COUNT {
        MAP_COUNT_AREA = 0,
        MAP_COUNT_DOODAD_DEF = 1,
        MAP_COUNT_CHUNK = 2,
        MAP_COUNT_CHUNK_LAYER = 3,
        MAP_COUNT_CHUNK_TEXTURE = 4,
        MAP_COUNT_MAP_OBJ_DEF = 5,
        MAP_COUNT_MAP_OBJ_DEF_GROUP = 6,
        MAP_COUNT_ENTITY = 7,
        MAP_COUNT_LIGHT = 8,
        MAP_COUNT_BASE_OBJ_LINK = 9,
        MAP_COUNT_CACHE_LIGHT = 10,
        MAP_COUNT_TYPES = 11,
    };

    static void GetCounts(int32_t counts[MAP_COUNT_TYPES * 2]);
    static const char* QueryChunkName();
#endif

    private:
    static int32_t ConsoleCommand_DetailDoodadAlpha(const char* command, const char* arguments);
    static int32_t ConsoleCommand_MaxLOD(const char* command, const char* arguments);
    static int32_t ConsoleCommand_SetShadow(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowCull(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowDetailDoodads(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowLowDetail(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowShadow(const char* command, const char* arguments);
    static int32_t ConsoleCommand_ShowSimpleDoodads(const char* command, const char* arguments);
    static int32_t ConsoleCommand_WaterParticulates(const char* command, const char* arguments);
    static int32_t ConsoleCommand_WaterRipples(const char* command, const char* arguments);
    static int32_t bShowSimpleDoodads;
    static int32_t bLoadSimpleDoodads;
    static int32_t enableLayerCnt;
    static int32_t chunkCnt;
    static uint32_t shadowColor;
    static Particulate* particulate;
    static int32_t shadowMipLevel;
    static uint32_t maxLights;
    static int32_t detailDoodadAlphaRef;
    static int32_t detailDoodadTest;
};

extern float s_viewerLiquidDepth;
extern uint32_t s_liquidTypeId;

extern int32_t s_disableAreaAmbient;

#endif
