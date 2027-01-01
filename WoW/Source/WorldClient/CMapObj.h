#ifndef WOW_SOURCE_WORLDCLIENT_CMAPOBJ_H
#define WOW_SOURCE_WORLDCLIENT_CMAPOBJ_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/C4Quaternion.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "Engine/Source/Services/Types.h"

struct MINIMAPQUADINFO;
class C2Vector;
class C44Matrix;
class CFrustum;
class CWFrustum;
class CMapObjDefGroup;
struct C3Segment;

class C3Vector;
class C4Plane;
class CAsyncObject;
class CMapObj;
class CMapObjDef;
class CMapObjGroup;
class CShaderEffect;
struct SMODoodadDef;
struct SMODoodadSet;
struct SMOFog;
struct SMOGroupInfo;
class CAaSphere;
struct SMOHeader;
struct SMOLight;
struct SMOMaterial;
struct SMOPortal;
struct SMOBatch;
class CRect;
struct SPortalExt;
class CPortalView;
struct SMOPortalRef;
struct SMOVisibleBlock;
namespace World { struct LiquidQueryResult; }

class CMapObjIndex {
    public:
    /* 0000 */ int32_t m_objectIndex;
};

typedef void (*RENDER_CALLBACK)(uint32_t, void*);

class CMapObj : public CMapObjIndex, public TSHashObject<CMapObj, HASHKEY_NONE> {
    friend class CMapObjGroup; // (inferred) uses CreateMaterial
    public:
    enum SHADER_TYPE : uint32_t {
        DIFFUSE = 0,
        SPECULAR = 1,
        METAL = 2,
        ENVIRONMENT = 3,
        OPAQUE_EFFECT = 4,
        ENVIRONMENT_METAL = 5,
        COMPOSITE = 6,
        SHADER_COUNT = 7,
    };

    enum SHADER_FOG_MODE : int32_t {
        CACHE_RESET = -1,
        DISABLED = 0,
        INTERIOR_COLOR = 1,
        EXTERIOR_COLOR = 2,
        BLACK_COLOR = 4,
        INTERIOR_BLACK = 5,
        EXTERIOR_BLACK = 6,
    };

    enum SHADOW_CONTEXT : int32_t {
        INVALID = -1,
        EXTERIOR = 0,
        INTERIOR = 1,
    };

    enum LIGHTING_MODE : int32_t {
        CACHE_INVALID = -1,
        UNLIT = 0,
        DAY_NIGHT = 1,
        DAY_NIGHT_MID = 2,
        PARENT_COLOR = 3,
    };

    enum RENDER_MODE : int32_t {
        COLLISION_FACES = 0,
        DETAIL_FACES = 1,
        RENDER_FACES = 2,
        TRANSPARENT_FACES = 3,
        COLLIDABLE = 4,
        DEFAULT_RENDER = 5,
#ifdef WOWDECOMP_DEBUG_FEATURES
        // Debug feature: two modes of 4.1's CMapObj::RenderGroupDebug (there 5 and 6, before its DEFAULT_RENDER),
        // after the 3.3.5 ones here.
        NO_CAM_COLLIDE_FACES = 6, // RenderGroupNoCamCollide
        TEXTURE = 7, // RenderGroupTexture
#endif
    };

    static void RenderMapObjGroupsShadowMap(CMapObjGroup** groups, uint32_t count, C44Matrix** groupMatrices, const C44Matrix& translation, CFrustum& frustum);
    bool QueryLighting(uint32_t groupNum, const C3Vector& point, uint16_t face, CImVector* color, uint8_t* flag);
    bool QueryLighting(uint32_t groupNum, const C3Segment& seg, CImVector* color, uint8_t* flag);
    static TSList<CMapObj, TSGetExplicitLink<CMapObj> > s_asyncLoadQueue;
    static TSList<CMapObjGroup, TSGetExplicitLink<CMapObjGroup> > s_loadedGroups;
    static int32_t bPoolsDirty;
    static RENDER_MODE s_renderMode;
    static void (CMapObj::*s_renderGroupExterior)(CMapObjGroup* group, uint32_t index);
    static void (CMapObj::*s_renderGroupInterior)(CMapObjGroup* group, uint32_t index);
    static CShaderEffect* s_classicShaders[SHADER_TYPE::SHADER_COUNT];
    static CShaderEffect* s_unifiedShaders[SHADER_TYPE::SHADER_COUNT];
    static LIGHTING_MODE s_lightingMode;
    static uint32_t s_maxLiquidQueryDepth;

    static void ClearCache(int32_t unused1);
    static void DestroyPools();

    BOOL IsAllLoaded();
    BOOL IsAllDrawable();
    bool TestConvexVolume(const C3Vector& point);
    static void Destroy();
    static void Initialize();
    static void RenderMapObjGroupsColor(CMapObjGroup** groups, uint32_t count, C44Matrix** matrices, const C44Matrix* world, const int32_t* color);
    static uint32_t CreateWmoIgnoreFlags(uint32_t flags);
    static void PrepareUpdate();
    static CMapObj* Create(const char* fileName);
    static void PostloadCallback(void* arg);
    static void __stdcall RenderGroupCollidableFaces(CMapObjGroup* mapObjGroup);
    static void AsyncFailedCallback(CAsyncObject* object);
    static void ProcessAsyncLoadQueue();
    static CMapObjOccluder* AllocOccluder();
    static CMapObjOccluder* AllocOccluderNode(uint32_t* heap);
    static void CreateRefs(CMapObj* mapObj, CMapObjGroup* mapObjGroup, CMapObjDef* mapObjDef, CMapObjDefGroup* mapObjDefGroup);
    static void InitDefGroup(CMapObj* mapObj, CMapObjGroup* mapObjGroup, CMapObjDef* mapObjDef, CMapObjDefGroup* mapObjDefGroup);
    static void SetEmissiveAmbient(CImVector color);
    static void __stdcall RenderNormals(CMapObjGroup* group);
    static void InvokeGroupRenderCallback(CMapObj* mapObj, uint32_t groupNum);
    static void SetGroupRenderCallback(RENDER_CALLBACK callback, void* param);
    static void SetRenderModeLight();
    static void UpdatePools();
    static void Delete(CMapObj* mapObj);
    static void FreeOccluderEntry(uint32_t* heap, CMapObjOccluder* occluder);
    static void FreeOccluder(CMapObjOccluder* occluder);
    static void SetEmissiveColor(CImVector color);
    static void SelectWorldShaders();

    /* 001C */ char wmoName [260];
    /* 0120 */ SMOHeader* header;
    /* 0124 */ char* textureNameList;
    /* 0128 */ char* groupNameList;
    /* 012C */ char* skybox;
    /* 0130 */ SMOGroupInfo* groupInfo;
    /* 0134 */ C3Vector* portalVertexList;
    /* 0138 */ SMOPortal* portalList;
    /* 013C */ SMOPortalRef* portalRefList;
    /* 0140 */ C3Vector* visBlockVertList;
    /* 0144 */ SMOVisibleBlock* visBlockList;
    /* 0148 */ SMOLight* lightList;
    /* 014C */ SMODoodadSet* doodadSetList;
    /* 0150 */ char* doodadNameList;
    /* 0154 */ SMODoodadDef* doodadDefList;
    /* 0158 */ SMOFog* fogList;
    /* 015C */ C4Plane* convexVolumePlanes;
    /* 0160 */ SMOMaterial* materialList;
    /* 0164 */ int32_t texturesSize;
    /* 0168 */ int32_t groupNameSize;
    /* 016C */ int32_t groupInfoCount;
    /* 0170 */ int32_t planeVertCount;
    /* 0174 */ int32_t portalsCount;
    /* 0178 */ int32_t portalRefCount;
    /* 017C */ int32_t visBlockVertCount;
    /* 0180 */ int32_t visBlockCount;
    /* 0184 */ int32_t ligtsCount;
    /* 0188 */ uint32_t doodadSetCount;
    /* 018C */ int32_t doodadNameSize;
    /* 0190 */ int32_t doodadDefCount;
    /* 0194 */ int32_t fogCount;
    /* 0198 */ int32_t convexVolumePlaneCount;
    /* 019C */ int32_t materialCount;
    /* 01A0 */ CImVector argbColor;
    /* 01A4 */ int32_t unused_01A4;
    /* 01A8 */ CAaBox bbox;
    /* 01C0 */ float distToCamera;
    /* 01C4 */ TSLink<CMapObj> asyncLoadLink;
    /* 01CC */ void* pWmoData;
    /* 01D0 */ int32_t wmoFileSize;
    /* 01D4 */ int32_t refCount;
    /* 01D8 */ float flushTimer;
    /* 01DC */ CAsyncObject* asyncObject;
    /* 01E0 */ BOOL isGroupLoaded;
    /* 01E4 */ uint16_t interiorGroupCount;
    /* 01E6 */ uint8_t unused_01E6[2];
    /* 01E8 */ TSExplicitList<CMapObjGroup, offsetof(CMapObjGroup, asyncLoadLink)> m_mapObjGroupList;
    /* 01F4 */ int32_t mapObjGroupCount;
    /* 01F8 */ CMapObjGroup* groupPtrList [512];

    CMapObj();
    ~CMapObj();
    void Clear();
    float DistFromClosestExtPortal(CMapObjGroup* group, const C3Vector& pos, int32_t exteriorLit);
    void DistFromClosestExtPortal(uint32_t depth, uint32_t flags, CMapObjGroup* group, CMapObjGroup* fromGroup, const C3Vector& pos, float* dist);
    void ExteriorRender(CMapObjGroup* group, uint32_t index);
    void InteriorRender(CMapObjGroup* group, uint32_t index);
    void RenderGroupCollisionFaces(CMapObjGroup* group, uint32_t index);
    void RenderGroupDetailFaces(CMapObjGroup* group, uint32_t index);
    void RenderGroupRenderFaces(CMapObjGroup* group, uint32_t index);
    void RenderGroupTransFaces(CMapObjGroup* group, uint32_t index);
    void RenderGroupCollidable(CMapObjGroup* group, uint32_t index);
    void Init();
    void InitPtrs();
    void ReadGroup(uint32_t index);
    void ReadGroup(uint32_t index, bool preLoad);
    void Load();
    void WaitLoad();
    void WaitLoadGroup(uint32_t index);
    void GetBounds(CAaBox* box);
    void GetBounds(CAaSphere& aaSphere);
    void GetGroupBounds(CAaSphere* sphere, int32_t index);
    void GetGroupBounds(CAaBox* box, int32_t index);
    int32_t GetDoodadSet(uint32_t doodadIndex);
    uint32_t GetGroupFlags(int32_t index);
    static uint32_t sMinimapTag;
    bool QueryMapObjMinimap(int32_t groupNum, CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint8_t indoorArea);
    void GetMinimapQuads(CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads);
    SMOGroupInfo* GetGroupInfo(int32_t index);
    BOOL IsGroupLoaded(int32_t index) const;
    char* GetGroupName(int32_t index);
    CMapObjGroup* GetGroup(int32_t index, BOOL force);
    SMOMaterial* GetMaterial(uint32_t mtlId) const;
    const SMOFog& GetFog(uint32_t index) const;

    uint32_t GetWmoID();
    const char* GetFileName();
    CImVector GetAmbientColor();
    uint32_t GetLightCount();
    SMOLight* GetLight(uint32_t index);
    BOOL IsGroupLoading(int32_t index) const;
    void RenderGroup(int32_t groupIndex, C44Matrix& matrix, TSExplicitList<CWFrustum, offsetof(CWFrustum, link)>* frustumList);
    bool TestBounds(const CAaBox& box);
    bool TestBounds(C3Vector& v0, C3Vector& v1);
    bool VectorIntersect(C3Vector& start, C3Vector& end, uint32_t flags, uint32_t groupIgnoreFlags, float* t, uint16_t* hitFace, CMapObjDef* mapObjDef, float* normalDot, uint32_t* hitGroup);
    bool ContainsPointInBounds(C3Vector& point);
    bool TestGroupBounds(const C3Vector& v0, const C3Vector& v1, uint32_t index);
    bool TestGroupBounds(const C3Vector& point, uint32_t index);
    bool TestGroupBounds(CAaBox& box, uint32_t groupNum, BOOL requireLoaded);
    bool GroupBoundingBoxIntersectsSphere(C3Vector& pos, uint32_t groupNum, float radius);
    bool GetTris(const CWFrustum& frustum, uint32_t flags, World::TriData* triData, CMapObjDef* mapObjDef);
    bool GetTris(const CAaBox& box, uint32_t flags, World::TriData* triData, CMapObjDef* mapObjDef);
    bool GetLiquidFacets(const CAaBox& box, uint32_t flags, World::FacetData* facets, CMapObjDef* mapObjDef);
    bool VectorIntersectPortal(C3Segment& seg, float* t, int* outGroups, int useSphereTest);
    bool VectorIntersectPortals(uint32_t groupNum, C3Segment& seg, float* t, int32_t* outGroups);
    float CalcPortalFarthestDistance(SMOPortal* portal);
    void InvokeRenderCallback(uint32_t groupNum);
    void UnifiedRender(CMapObjGroup* group, uint32_t index);
    void RenderPortals(const CMapObjGroup* group);
#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature (WorldRender_Debug.cpp): holds the portal planes back until WorldDebugRenderLate.
    void DebugDeferPortals(CMapObjGroup* group);
    // Debug feature (WorldRender_Debug.cpp): the 0.5.3 / 0.9.1 BSP display (showMapObjBSP), a group renderer.
    void RenderGroupBsp(CMapObjGroup* group, uint32_t index);
    // Debug feature (WorldRender_Debug.cpp): the showMapObjBSP face modes as an overlay on the normal rendering.
    void RenderGroupFaceOverlayExterior(CMapObjGroup* group, uint32_t index);
    void RenderGroupFaceOverlayInterior(CMapObjGroup* group, uint32_t index);
    void RenderGroupFaceOverlay(CMapObjGroup* group, uint32_t index, void (CMapObj::*normalRender)(CMapObjGroup*, uint32_t));
    static void (CMapObj::*s_debugFaceRenderer)(CMapObjGroup* group, uint32_t index);
    // Debug feature (WorldRender_Debug.cpp): 4.1's NO_CAM_COLLIDE_FACES and TEXTURE renderers.
    void RenderGroupNoCamCollide(CMapObjGroup* group, uint32_t index);
    void RenderGroupTexture(CMapObjGroup* group, uint32_t index);
#endif
    CMapObjGroup* AttenTransVerts(CMapObjGroup* group);
    void SetupMapObjDefCull(C44Matrix& mat, C44Matrix& invMat, C3Vector& worldPos, C3Vector& camTarget);
    uint32_t TransformAndClipVerts(uint32_t noOcclusion, C3Vector* verts, uint32_t vertCount, C3Vector& offset, C3Vector*& clippedVerts, uint32_t& clippedCount);
    void AddExteriorPortalView(SMOPortal* portal, SMOPortalRef* ref, SPortalExt* ext, uint32_t destIsExterior);
    void AddInteriorPortalView(SMOPortal* portal, SMOPortalRef* ref, SPortalExt* ext, TSGrowableArray<CPortalView>* views);
    void RenderThruPortals(uint32_t groupNum, uint32_t fromGroup, CRect& ndcRect, uint32_t depth, int32_t interior);
    void RenderInterior(C44Matrix& mat, C44Matrix& invMat, C3Vector& worldPos, C3Vector& camTarget, const TSGrowableArray<uint32_t>& inGroups);
    bool VectorIntersectPortal(const C3Segment& seg, float* t, uint32_t* groups, BOOL useSphere);
    void RenderThruPortalsExterior(C44Matrix& mat, C44Matrix& invMat, C3Vector& worldPos, C3Vector& camTarget, CRect& ndcRect, int32_t groupNum);
    bool Intersect(C3Vector& start, C3Vector& end, float* distance, uint32_t flags, uint32_t ignoreFlags, uint32_t groupNum, int32_t* hitIndex);
    SMOMaterial* GetLiquidMaterial(int32_t groupIndex);
    bool QueryLiquidStatus(uint32_t ignoreFlags, const C3Vector& pos, int32_t* liquidType, float* level);
    void QueryLiquidSounds(uint32_t groupIndex, uint32_t fromGroup, uint32_t depth, uint32_t* minDepth, const C3Vector& pos, TSGrowableArray<World::LiquidQueryResult>& results);
    uint16_t BuildLiquidVerts(CMapObjGroup* group, const C44Matrix& matrix, const CImVector* color, int32_t magma, float texCoord1U, const TSGrowableArray<uint8_t>* sharedVerts, uint32_t stride, C3Vector** position, C3Vector** normal, CImVector** vertexColor, C2Vector** texCoord0, C2Vector** texCoord1);
    void BuildLiquidIndices(CMapObjGroup* group, const TSGrowableArray<uint8_t>* sharedVerts, uint16_t** indices, uint16_t baseVertex);
    uint16_t ClipGroupGeometry(CMapObjGroup* group, const C44Matrix& matrix, const CImVector* color, int32_t magma, float texCoord1U, uint32_t stride, C3Vector** position, C3Vector** normal, CImVector** vertexColor, C2Vector** texCoord0, C2Vector** texCoord1, uint16_t** indices, uint16_t baseVertex);
    private:
    static uint32_t* occluderHeap;

    void ClassifyPortalPlane(const SMOPortal* portal, SPortalExt* portalExt);
    void TransformPortal(const SMOPortal* portal, SPortalExt* portalExt);
    static bool CullBatch(SMOBatch* batch);
    void UpdateMaterials();
    void RenderGroupLightmapTex(CMapObjGroup* group, uint32_t frustumCount);
    void RenderGroupColorTex(CMapObjGroup* group, uint32_t frustumCount);
    bool Read(const char* fileName);
    void QueryMapObjMinimapGroup(int32_t groupNum, int32_t fromGroup, CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint32_t flagsMask, uint32_t depth);
    void CreateMaterials();
    static TSHashTable<CMapObj, HASHKEY_NONE> mapObjHash;
    static RENDER_CALLBACK gRenderCallback;
    static void* gRenderUserParam;
    void CreateMaterial(uint8_t texture);
};

struct SMOBatch {
    enum FLAGS : uint8_t {
        F_RENDERED = 0xF0,
    };

    /* 0000 */ int16_t bx;
    /* 0002 */ int16_t by;
    /* 0004 */ int16_t bz;
    /* 0006 */ int16_t tx;
    /* 0008 */ int16_t ty;
    /* 000A */ int16_t tz;
    /* 000C */ uint32_t indexStart;
    /* 0010 */ uint16_t count;
    /* 0012 */ uint16_t vertexStart;
    /* 0014 */ uint16_t vertexEnd;
    /* 0016 */ uint8_t flags;
    /* 0017 */ uint8_t texture;
};

struct SMODoodadSet {
    /* 0000 */ char name [20];
    /* 0014 */ uint32_t startIndex;
    /* 0018 */ uint32_t count;
    /* 001C */ uint32_t pad;
};

struct SMOGroupInfo {
    /* 0000 */ uint32_t flags;
    /* 0004 */ CAaBox boundingBox;
    /* 001C */ uint32_t nameoffset;
};

struct SMOHeader {
    // MOHD flags tested by the client.
    enum FLAGS : uint16_t {
        NONE = 0x0,
        // Vertex colors are not attenuated toward portals.
        NO_VERTEX_ATTENUATION = 0x1,
        // Groups render through UnifiedRender.
        UNIFIED_RENDER = 0x2,
        // Group liquid values are LiquidType IDs rather than legacy indexes.
        LIQUID_TYPE_IDS = 0x4,
        // FixColorVertexAlpha is skipped.
        NO_VERTEX_ALPHA_FIX = 0x8,
    };

    /* 0000 */ uint32_t nTextures;
    /* 0004 */ uint32_t nGroups;
    /* 0008 */ uint32_t nPortals;
    /* 000C */ uint32_t nLights;
    /* 0010 */ uint32_t nDoodadNames;
    /* 0014 */ uint32_t nDoodadDefs;
    /* 0018 */ uint32_t nDoodadSets;
    /* 001C */ CImVector ambColor;
    /* 0020 */ uint32_t wmoID;
    /* 0024 */ CAaBox boundingBox;
    /* 003C */ uint16_t flags; // FLAGS
    /* 003E */ uint16_t numLod;
};

struct SMOLight {
    enum LightType : uint8_t {
        OMNI_LGT = 0x0,
        SPOT_LGT = 0x1,
        DIRECT_LGT = 0x2,
        AMBIENT_LGT = 0x3,
    };

    /* 0000 */ LightType type;
    /* 0001 */ uint8_t atten;
    /* 0002 */ uint8_t pad [2];
    /* 0004 */ CImVector color;
    /* 0008 */ C3Vector position;
    /* 0014 */ float intensity;
    /* 0018 */ C4Quaternion rotation;
    /* 0028 */ float attenStart;
    /* 002C */ float attenEnd;
};

struct SMOMaterial {
    enum FLAGS : uint32_t {
        F_UNLIT = 0x1,
        F_UNFOGGED = 0x2,
        F_UNCULLED = 0x4,
        UNKNOWN_0x08 = 0x8, // Called EXTLIGHT in 0.5.3; no 3.3.5 reader found.
        F_SIDN = 0x10,
        F_WINDOW = 0x20,
        F_CLAMP_S = 0x40,
        F_CLAMP_T = 0x80,
        UNKNOWN_0x100 = 0x100, // Guessed bitfield entry; no 3.3.5 reader found.
    };

    enum MAPID : uint32_t {
        MAPID_DIFFUSE = 0x0,
        MAPID_ENV = 0x1,
        MAPID_COUNT = 0x2,
    };

    /* 0000 */ uint32_t flags;
    /* 0004 */ uint32_t shader;
    /* 0008 */ uint32_t blendMode;
    /* 000C */ uint32_t texture1;
    /* 0010 */ CImVector sidnColor;
    /* 0014 */ CImVector frameSidnColor;
    /* 0018 */ uint32_t texture2;
    /* 001C */ CImVector diffColor;
    /* 0020 */ uint32_t groundType;
    /* 0024 */ uint32_t texture3;
    /* 0028 */ uint32_t color2;
    /* 002C */ uint32_t flags2;
    /* 0030 */ uint32_t runTimeData [4];

    HTEXTURE* Textures();
};

inline SMOMaterial* CMapObj::GetMaterial(uint32_t mtlId) const {
    STORM_ASSERT(mtlId < materialCount);
    STORM_ASSERT(materialList != nullptr); // 12213: "materialList != __null"
    return &this->materialList[mtlId];
}

inline const SMOFog& CMapObj::GetFog(uint32_t index) const {
    STORM_ASSERT(index < fogCount);
    return this->fogList[index];
}

// INLINED
inline uint32_t CMapObj::GetWmoID() {
    return this->header->wmoID;
}

// INLINED
inline const char* CMapObj::GetFileName() {
    return this->wmoName;
}

// INLINED
inline CImVector CMapObj::GetAmbientColor() {
    return this->argbColor;
}

// INLINED
inline uint32_t CMapObj::GetLightCount() {
    return this->ligtsCount;
}

// INLINED
inline SMOLight* CMapObj::GetLight(uint32_t index) {
    return &this->lightList[index];
}

inline HTEXTURE* SMOMaterial::Textures() {
    return reinterpret_cast<HTEXTURE*>(&this->runTimeData[4 - SMOMaterial::MAPID_COUNT * sizeof(HTEXTURE) / sizeof(uint32_t)]);
}

struct SMOPortal {
    /* 0000 */ uint16_t startVertex;
    /* 0002 */ uint16_t count;
    /* 0004 */ C4Plane plane;
};

struct SMOVisibleBlock {
    /* 0000 */ uint16_t m_firstVertex;
    /* 0002 */ uint16_t m_count;
};

extern uint32_t s_portalStamp;
extern CMapObjDef* s_stampedMapObjDef;
// Reserved by CMapObj::Initialize, filled by the MapObjRender.cpp portal passes (inferred).
extern TSGrowableArray<C3Vector> s_portalVerts;

#endif

