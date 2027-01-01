#ifndef WOW_SOURCE_WORLDCLIENT_CMAPCHUNK_H
#define WOW_SOURCE_WORLDCLIENT_CMAPCHUNK_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C2Vector.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "Engine/Source/Base/BitArray.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Common/MapDefs.h"
#include "Engine/Source/Tempest/C2iVector.h"
#include "Engine/Source/Tempest/CRange.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"

struct CFacet;
class CFrustum;
class CMapArea;
class CiRect;
namespace World { class FacetData; }
struct SIffChunk;

class C3Ray;
class CM2Lighting;
class CDetailDoodadInst;
class CChunkLiquid;
class CMapChunk;
class CMapChunkDoodadDefLink;
class CMapChunkMapObjDefLink;
class CMapObjDef;
class CMapRenderChunk;
class CWSoundEmitter;
class SI2SoundHandle;
struct SMChunk;
struct SMLayer;
struct SMLiquidChunk;

class CGxVertexPN { // GxVBF_PN: interleaved position and normal, 24 bytes per vertex.
    public:
    /* 0000 */ C3Vector p;
    /* 000C */ C3Vector n;
};

class CGxVertexPNC { // GxVBF_PNC: position/normal followed by packed BGRA color, 28 bytes per vertex.
    public:
    /* 0000 */ C3Vector m_position;
    /* 000C */ C3Vector m_normal;
    /* 0018 */ CImVector m_color;
};

class CMapChunkMapObjDefLink {
    public:
    /* 0000 */ uint32_t m_objectIndex;
    /* 0004 */ CMapObjDef* m_owner;
    /* 0008 */ CMapChunk* m_ref;
    /* 000C */ TSLink<CMapChunkMapObjDefLink> m_refLink;
    /* 0014 */ TSLink<CMapChunkMapObjDefLink> m_ownerLink;
};

class CMapChunk : public CMapBaseObj {
    friend class CMapRenderChunk; // (inferred) uses CreateVertices
    public:
    static float s_geoToTex;
    static C3Vector vertexList[TERRAIN_CHUNK_VERTEX_COUNT];
    static int32_t farCornerIndex;
    static int32_t nearCornerIndex;
    static const int32_t cornerVertexIndex[4];

    static void Destroy();
    static void Initialize();
    static void InitializeVertexGrid();
    static bool CanMergeChunkLayers(CMapChunk* chunkA, CMapChunk* chunkB);

    /* 0024 */ C2iVector aIndex;
    /* 002C */ C2iVector sOffset;
    /* 0034 */ C2iVector cOffset;
    /* 003C */ CAaSphere sphere;
    /* 004C */ CAaBox bbox;
    /* 0064 */ CAaBox liquidBounds;
    /* 007C */ C3Vector topLeftCoords;
    /* 0088 */ float distToCamera;
    /* 008C */ CAaBox bbox2;
    /* 00A4 */ CDetailDoodadInst* detailDoodadInst;
    /* 00A8 */ CMapRenderChunk* m_renderChunk;
    /* 00AC */ int32_t bLoaded;
    /* 00B0 */ int32_t areaId;
    /* 00B4 */ TSLink<CMapChunk> link;
    /* 00BC */ TSLink<CMapChunk> sortListLink;
    /* 00C4 */ TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > doodadDefLinkList;
    /* 00D0 */ TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > mapObjDefLinkList;
    /* 00DC */ TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > entityLinkList;
    /* 00E8 */ TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > lightLinkList;
    /* 00F4 */ TSList<SI2SoundHandle, TSGetExplicitLink<SI2SoundHandle> > soundHandleList;
    /* 0100 */ TSExplicitList<CChunkLiquid, offsetof(CChunkLiquid, chunkLink)> liquidsList;
    /* 010C */ uint8_t* chunkInfoBeginPtr;
    /* 0110 */ SMChunk* header;
    /* 0114 */ uint16_t* predTex;
    /* 0118 */ uint8_t* noEffectDoodad;
    /* 011C */ float* height;
    /* 0120 */ uint32_t* vertexShading;
    /* 0124 */ int8_t* normals;
    /* 0128 */ uint8_t* shadowMap;
    /* 012C */ SMLayer* layers;
    /* 0130 */ uint8_t* additionalShadowmap;
    /* 0134 */ uint8_t* mcrfPtr;
    /* 0138 */ SMLiquidChunk* liquid;
    /* 013C */ CWSoundEmitter* soundEmitters;
    /* 0140 */ CBitArray deepBits;
    /* 014C */ CBitArray fishableBits;

    virtual void SelectLights(CM2Lighting* lighting);

    CMapChunk();
    ~CMapChunk() override;
    void Create(SIffChunk* data, bool firstUse);
    void ProcessIffChunks(bool firstUse);
    bool IsHole(int32_t x, int32_t y) const;
    void CreateBounds();
    int32_t Intersect(int32_t subX, int32_t subY, const C3Ray& ray, float* t);
    void RenderPrep();
    void Batch();
    void AllocRenderChunkAndBatch();
    void CullAndBucketChunk();
    void Purge();
    void UpdateLights();
    void GetVertexPosition(int32_t index, C3Vector* pos);
    void ClipBufferUpdate();
    void CreateLiquids(bool firstUse);
    void CreateSoundEmitters(bool firstUse);
    void CreateDetailDoodads();
    int32_t LoadDetailDoodadModels();
    void GetLiquidBounds(CAaBox& box) const;
    bool GetLiquidHeight(const C2Vector& pos, float* height) const;
    int16_t CreateIndices(char* buf, int32_t offset);
    void CreateIndices(uint16_t* buf, CGxBatch* batch);
    void CreateVerticesLocal(CGxVertexPN* buf);
    void CreateVerticesLocal(CGxVertexPNC* buf);
    void CreateVerticesWorld(CGxVertexPN* buf, const C3Vector& offset);
    void CreateVerticesWorld(CGxVertexPNC* buf, const C3Vector& offset);
    void Intersect(CiRect* rect, CAaBox* box, TSGrowableArray<CFacet>* facets);
    void Intersect(CiRect* rect, const CFrustum* frustum, TSGrowableArray<CFacet>* facets);
    CMapArea* GetArea(); // (name inferred)

    private:
    void CreateRefs(CMapArea* area, uint32_t* ref, uint32_t doodadCnt, uint32_t mapObjCnt);
    void CreateVertices(char* buf, int32_t vertexOffset, const C3Vector& offset);
};

// INLINED: asserted at CMapChunk.h:849 in 12213. A chunk's parent link is its map area's.
inline CMapArea* CMapChunk::GetArea() {
    CMapBaseObjLink* link = this->m_parentLinkList.Head();
    STORM_ASSERT(link);
    return static_cast<CMapArea*>(link->ref);
}

class CWSoundEmitter {
    public:
    /* 0000 */ uint32_t entryId;
    /* 0004 */ C3Vector position;
    /* 0010 */ C3Vector size;
};

struct SLTiles {
    /* 0000 */ uint8_t m_tiles [LIQUID_TILES_PER_CHUNK_AXIS][LIQUID_TILES_PER_CHUNK_AXIS];
};

struct SWVert {
    /* 0000 */ uint8_t depth;
    /* 0001 */ uint8_t flow0Pct;
    /* 0002 */ uint8_t flow1Pct;
    /* 0003 */ uint8_t filler;
    /* 0004 */ float height;
};

struct SOVert {
    /* 0000 */ uint8_t depth;
    /* 0001 */ uint8_t foam;
    /* 0002 */ uint8_t wet;
    /* 0003 */ uint8_t filler;
};

struct SMVert {
    /* 0000 */ uint16_t s;
    /* 0002 */ uint16_t t;
    /* 0004 */ float height;
};

// 0.5.3 symbols describe these overlapping legacy MCLQ vertex views.
// The 3.3.5 reader retains their eight-byte stride, including for ocean data.
struct SLVert {
    union {
        /* 0000 */ SWVert m_waterVert;
        /* 0000 */ SOVert m_oceanVert;
        /* 0000 */ SMVert m_magmaVert;
    };
};

struct SMChunk {
    // MCNK flags tested by the client.
    enum FLAGS : uint32_t {
        NONE = 0x0,
        HAS_SHADOW_MAP = 0x1,
        IMPASSABLE = 0x2,
        // Legacy MCLQ liquids, in LiquidType order 1..4.
        LIQUID_WATER = 0x4,
        LIQUID_OCEAN = 0x8,
        LIQUID_MAGMA = 0x10,
        LIQUID_SLIME = 0x20,
        DO_NOT_FIX_ALPHA_MAP = 0x8000,
    };

    /* 0000 */ uint32_t flags; // FLAGS
    /* 0004 */ uint32_t indexX;
    /* 0008 */ uint32_t indexY;
    /* 000C */ uint32_t nLayers;
    /* 0010 */ uint32_t nDoodadRefs;
    /* 0014 */ uint32_t ofsHeight;
    /* 0018 */ uint32_t ofsNormal;
    /* 001C */ uint32_t ofsLayer;
    /* 0020 */ uint32_t ofsRefs;
    /* 0024 */ uint32_t ofsAlpha;
    /* 0028 */ uint32_t sizeAlpha;
    /* 002C */ uint32_t ofsShadow;
    /* 0030 */ uint32_t sizeShadow;
    /* 0034 */ uint32_t areaid;
    /* 0038 */ uint32_t nMapObjRefs;
    /* 003C */ uint16_t holes;
    /* 003E */ uint16_t unused_003E;
    // 0.5.3 names; 3.3.5 reads eight WORD selector rows and eight BYTE suppression rows.
    /* 0040 */ uint16_t predTex [8];
    /* 0050 */ uint8_t noEffectDoodad [8];
    /* 0058 */ uint32_t ofsSndEmitters;
    /* 005C */ uint32_t nSndEmitters;
    /* 0060 */ uint32_t ofsLiquid;
    /* 0064 */ uint32_t sizeLiquid;
    /* 0068 */ C3Vector position;
    /* 0074 */ uint32_t ofsMCCV;
    /* 0078 */ uint32_t unused1;
    /* 007C */ uint32_t unused2;
};

struct SWFlowv {
    /* 0000 */ CAaSphere sphere;
    /* 0010 */ C3Vector dir;
    /* 001C */ float velocity;
    /* 0020 */ float amplitude;
    /* 0024 */ float frequency;
};

// Legacy MCLQ payload: the data prefix of 0.5.3 CChunkLiquid, without its runtime links.
struct SMLiquidChunk {
    /* 0000 */ CRange m_height;
    /* 0008 */ SLVert m_verts [LIQUID_VERTEX_COUNT_PER_CHUNK];
    /* 0290 */ SLTiles m_tiles;
    /* 02D0 */ uint32_t m_nFlowvs;
    /* 02D4 */ SWFlowv m_flowvs [2];
};

// INLINED (name inferred): whether the terrain tile lies in one of the chunk's holes.
inline bool CMapChunk::IsHole(int32_t x, int32_t y) const {
    return (this->header->holes & CMap::s_holeMask[TERRAIN_HOLES_PER_CHUNK_AXIS * (y / TERRAIN_TILES_PER_HOLE_AXIS) + x / TERRAIN_TILES_PER_HOLE_AXIS]) != 0;
}

#endif
