#ifndef WOW_SOURCE_WORLDCLIENT_MAPOBJGROUP_H
#define WOW_SOURCE_WORLDCLIENT_MAPOBJGROUP_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Common/AaBsp.h"
#include "WoW/Common/Types.h"
#include "Engine/Source/Tempest/C2iVector.h"
#include "WoW/Source/WorldClient/Types.h"

class CFrustum;
class CWFrustum;
struct SIffChunk;

class BspQuery_Segment;
class C2Vector;
class C3Vector;
class C44Matrix;
class CAaBsp;
class CAsyncObject;
struct CGxBuf;
struct CGxPool;
class CImVector;
class CMapObj;
class CMapObjDef;
class CMapObjGroup;
struct SMOBatch;
struct SMOLTile;
struct SMOLVert;
struct SMOMaterial;
struct SMOPoly;

namespace World {
    struct LiquidQueryResult;
    class FacetData;
    class TriData;
}

// Shared BSP/output-pool status: the BSP out-word is merged directly into TriData.
enum WORLD_TRI_QUERY_STATUS : int32_t {
    TRI_QUERY_STATUS_NONE = 0,
    TRI_QUERY_STATUS_OVERFLOW = 1,
};

// Distinct physical pools; equal counts do not make their capacities interchangeable.
enum WORLD_TRI_POOL_LIMITS : int32_t {
    TRI_QUERY_BATCH_CAPACITY = 32,
    TRI_QUERY_MATRIX_CAPACITY = 32,
    TRI_QUERY_INDEX_CAPACITY = 0xC000,
    TRI_QUERY_FACE_INDEX_CAPACITY = 0x4000,
};

class BspQuery {
    public:
    enum QueryLimits : int32_t {
        MAX_FACES = 8192,
    };

    static uint16_t testFaces[BspQuery::MAX_FACES];
    static uint16_t hitFaces[BspQuery::MAX_FACES];
    static uint32_t testFaceSub;
    static uint32_t hitFaceSub;

    /* 0000 */ int32_t* m_overflowFlags;
    /* 0004 */ SMOPoly* m_faces;
    /* 0008 */ const C3Vector* m_vertexList;
    /* 000C */ uint16_t* m_indices;

    ~BspQuery();
};

class BspQuery_Segment : public BspQuery {
    public:
    /* 0010 */ float* hitT; // Caller-owned hit parameter as a segment fraction.
    /* 0014 */ float origHitT; // Initial caller limit before conversion to ray distance.
    /* 0018 */ C3Segment seg;
    /* 0030 */ C3Ray ray;
    /* 0048 */ float oosegMag; // Reciprocal segment length; converts normalized-ray hit distance to a segment fraction.
    /* 004C */ float maxT; // Current hit limit in distance units along the normalized ray.
    /* 0050 */ SMOMaterial* materials;
    /* 0054 */ int32_t unused_0054;
    /* 0058 */ uint16_t faceIgnoreFlags;
    /* 005A */ uint8_t unused_005A[2];

    BspQuery_Segment(SMOPoly* faces, C3Vector* vertexList, uint16_t* indices, const C3Segment& seg, float* hitT, uint16_t faceIgnoreFlags, SMOMaterial* materials);
    void operator()(uint16_t face);
    bool GetFaceIndicesUsingCache(const CAaBsp& aaBsp, const CAaBspNode* node);
};

template <class T>
struct BspQuery_Volume : public BspQuery {
    /* 0010 */ const T* m_volume;
    /* 0014 */ uint16_t m_faceIgnoreFlags;
    /* 0016 */ uint8_t unused_0016[2];

    void operator()(uint16_t face);
    bool GetFaceIndicesUsingCache(const CAaBsp& aaBsp, const CAaBspNode* node);
};

template <class T>
class CAaBsp_Query {
    public:
    /* 0000 */ const CAaBsp* m_aaBsp;
    /* 0004 */ T* m_f;

    void GetFaceIndices(const CAaBspNode* node);
};

// How near a line has to come to a node, in yards: the client's numbers (names inferred). MakePathing walks the same
// trees with others, so the walk takes them as a parameter.
struct CAaBsp_ClientTolerance {
    static constexpr bool TEST_BOX = true; // leaves out a line that misses the node's box
    static constexpr float BOX_SLACK = 0.01f; // the line counts from this far under the box, and must get this far under its top
    static constexpr float ON_PLANE = 0.01f; // a line with an end this near to the node's plane goes to both children
};

template <class T, class Tolerance = CAaBsp_ClientTolerance>
class CAaBsp_Query_Segment : public CAaBsp_Query<T> {
    public:
    void GetFaceIndices(uint32_t nodeIndex, const C3Segment& seg, const CAaBox& box);
};

template <class T>
class CAaBsp_Query_AaBox : public CAaBsp_Query<T> {
    public:
    void GetFaceIndices(uint32_t nodeIndex, const CAaBox& query, const CAaBox& bounds);
};

class CGxVertexPNC2T2 {
    public:
    /* 0000 */ C3Vector m_position;
    /* 000C */ C3Vector m_normal;
    /* 0018 */ CImVector m_color [2];
    /* 0020 */ C2Vector m_texture [2];
};

class CGxVertexPNCT {
    public:
    /* 0000 */ C3Vector m_position;
    /* 000C */ C3Vector m_normal;
    /* 0018 */ CImVector m_color;
    /* 001C */ C2Vector m_texture;
};

class CMapObjOccluder {
    public:
    /* 0000 */ uint32_t m_memHandle;
    /* 0004 */ C3Vector m_start;
    /* 0010 */ C3Vector m_end;
    /* 001C */ TSLink<CMapObjOccluder> m_link;
};

class VBBList {
    public:
    class Block {
        public:
        /* 0000 */ TSLink<VBBList::Block> link;
        /* 0008 */ float unused_0008;
        /* 000C */ uint32_t offset;
        /* 0010 */ uint32_t capacity;
        /* 0014 */ CGxPool* bufPool;
        /* 0018 */ CGxBuf* buf;
        /* 001C */ VBBList::Block** clientPtr;

        void Set(uint32_t itemSize, uint32_t itemCount, uint32_t offset);

        uint32_t Base() const {
            return this->offset;
        }
    };

    /* 0000 */ int32_t singlePool;
    /* 0004 */ EGxPoolTarget target;
    /* 0008 */ EGxPoolUsage usage;
    /* 000C */ CGxPool* pool;
    /* 0010 */ TSExplicitList<VBBList::Block, offsetof(VBBList::Block, link)> freeBlocks; // recycled Block records (name inferred)
    /* 001C */ TSExplicitList<VBBList::Block, offsetof(VBBList::Block, link)> blocks; // blocks in use, in buffer order (name inferred)

    void Destroy();
    VBBList::Block* AllocBlock();
    void AllocVBB(VBBList::Block** slot, uint32_t itemSize, uint32_t itemCount);
    void FreeVBB(VBBList::Block* block);
    void AssignBlock(VBBList::Block* block, VBBList::Block** slot, uint32_t itemSize, uint32_t itemCount);
};

class CMapObjGroup {
    friend class CMapObj; // (inferred) uses AsyncPostloadCallback, Create, Destroy
    public:
    // Liquid vertex-cull scratch limit, separate from the BSP face-buffer count.
    enum LiquidQueryLimits : int32_t {
        LIQUID_CULL_VERTEX_LIMIT = 0x2000,
    };

    // Flags copied from the corresponding SMOGroupInfo / MOGP header.
    // Names are limited to meanings supported by the 3.3.5 group-loading and use sites.
    // Create() only clears F_USE_SKYBOX when the parent has no skybox; antiportal handling is group-name based.
    // This build does not test MOGP bit 0x4000000 to create antiportal occluders.
    enum MOGP_FLAGS : uint32_t {
        F_HAS_BSP_TREE = 0x1,
        F_HAS_VERTEX_COLORS = 0x4,
        F_EXTERIOR = 0x8,
        F_EXTERIOR_LIT = 0x40,
        F_UNREACHABLE = 0x80, // Groups with this bit are skipped by the group triangle and liquid facet queries.
        F_SHOW_EXTERIOR_SKY = 0x100, // Seen in 3.3.5 only within the combined 0x40140 viewer mask.
        F_HAS_LIGHT_REFS = 0x200,
        F_UNKNOWN_0x400 = 0x400, // Causes four chunk records to be skipped while parsing optional data.
        F_HAS_DOODAD_REFS = 0x800,
        F_HAS_LIQUID = 0x1000,
        F_UNKNOWN_0x2000 = 0x2000, // Only read to skip groups in CMap::QueryLiquidStatus.
        F_UNKNOWN_0x8000 = 0x8000, // Not read by the client; the server's pathing surfaces keep it. Most likely "counts as outdoors", what WMO_AREA_FLAG_FORCE_OUTDOORS says now (PATHSURFACE_MOUNTABLE).
        F_ALWAYS_DRAW = 0x10000, // Uses the direct exterior callback path; this build's Create() does not clear F_EXTERIOR.
        F_HAS_MORI_MORB = 0x20000,
        F_USE_SKYBOX = 0x40000,
        F_USE_ALTERNATE_LIQUID_TYPE = 0x80000, // Selects liquid type 14 instead of 13 in the legacy slot mapping.
        F_UNKNOWN_0x400000 = 0x400000,
        F_HAS_EXTRA_COLOR_VERTICES = 0x1000000,
        F_HAS_SECOND_TEXTURE_COORDS = 0x2000000,

        F_EXTERIOR_CLASSIFICATION_MASK = F_EXTERIOR | F_EXTERIOR_LIT,
    };

    // Runtime word at +0x198; separate from the WMO group file flags.
    // Init clears only the low state nibble; Clear removes only LOADED.
    enum RUNTIME_FLAGS : uint32_t {
        LOADED = 1,
        TRANS_VERTEX_ATTENUATION_HANDLED = 0x2,
        ALL_BATCHES_OPAQUE = 0x4,
        EXTENDED_VERTEX_FORMAT = 0x8,
        RUNTIME_STATE_MASK = 0xF,
    };

    bool IsLoaded() const {
        const bool loaded = (this->runtimeFlags & RUNTIME_FLAGS::LOADED) != 0;
        if (loaded) {
            STORM_ASSERT(rawData);
        }

        return loaded;
    }

    // INLINED
    uint32_t GetDoodadRefCount() {
        return this->doodadRefListCount;
    }

    // INLINED
    uint32_t GetDoodadRef(uint32_t index) {
        return this->doodadRefList[index];
    }

    // INLINED
    uint32_t GetLightRefCount() {
        return this->lightRefListCount;
    }

    // INLINED
    uint32_t GetLightRef(uint32_t index) {
        return this->lightRefList[index];
    }

    // INLINED
    SMOPoly* GetPoly(uint16_t index) {
        return &this->polyList[index];
    }

    // INLINED
    uint8_t GetFogId(uint32_t index) {
        return this->fogs[index];
    }

    bool QueryLighting(const C3Vector& point, uint16_t face, CImVector* color, uint8_t* flag);
    struct VertArray {
        /* 0000 */ TSLink<VertArray> m_link;
        /* 0008 */ TSFixedArray<C3Vector> m_verts;
    };

    static VBBList indexVBList;
    static VBBList vertexVBList;

    static void Initialize();

    /* 0000 */ int32_t objectIndex;
    /* 0004 */ VBBList::Block* vertsBlock;
    /* 0008 */ VBBList::Block* transparencyVertsBlock;
    /* 000C */ VBBList::Block* indicesBlock;
    /* 0010 */ VBBList::Block* liquidVertsBlock;
    /* 0014 */ VBBList::Block* liquidIndicesBlock;
    /* 0018 */ float timer;
    /* 001C */ CMapObjGroup::VertArray* liquidVertArray;
    /* 0020 */ CGxBatch liquidBatch;
    /* 0030 */ uint32_t flags;
    /* 0034 */ CAaBox bbox;
    /* 004C */ float distToCamera;
    /* 0050 */ int32_t portalStart;
    /* 0054 */ int32_t portalCount;
    /* 0058 */ uint8_t fogs [4];
    /* 005C */ uint16_t transBatchCount;
    /* 005E */ uint16_t intBatchCount;
    /* 0060 */ uint16_t extBatchCount;
    /* 0062 */ uint8_t unused_0062[2];
    /* 0064 */ CAaBsp aaBsp;
    /* 00CC */ int32_t unkFlags;
    /* 00D0 */ int32_t unused_00D0;
    /* 00D4 */ int32_t minimapTag;
    /* 00D8 */ char* groupName;
    /* 00DC */ SMOPoly* polyList;
    /* 00E0 */ uint16_t* indices;
    /* 00E4 */ uint16_t* stripIndices;
    /* 00E8 */ C3Vector* vertexList;
    /* 00EC */ C3Vector* normalList;
    /* 00F0 */ C2Vector* textureVertexList;
    /* 00F4 */ C2Vector* textureVertexList2;
    /* 00F8 */ SMOBatch* batchList;
    /* 00FC */ uint8_t* stripBatches;
    /* 0100 */ uint16_t* lightRefList;
    /* 0104 */ uint16_t* doodadRefList;
    /* 0108 */ CImVector* cvertexList;
    /* 010C */ CImVector* colorVertexListExtra;
    /* 0110 */ int32_t liquidVBRefCount;
    /* 0114 */ C2iVector liquidVerts;
    /* 011C */ C2iVector liquidTiles;
    /* 0124 */ C3Vector liquidCorner;
    /* 0130 */ uint16_t liquidMaterialId;
    /* 0132 */ uint8_t unused_0132[2];
    /* 0134 */ SMOLVert* liquidVertexList;
    /* 0138 */ SMOLTile* liquidTileList;
    /* 013C */ float liquidHeight;
    /* 0140 */ float liquidMaxHeight;

    private:
    /* 0144 */ int32_t liquidType;
    /* 0148 */ int32_t numSharedTiles;

    public:
    /* 014C */ int32_t unused_014C;
    /* 0150 */ int32_t polyListSize;
    /* 0154 */ int32_t indicesCount;
    /* 0158 */ int32_t stripIndexCount;
    /* 015C */ int32_t vertexListCount;
    /* 0160 */ int32_t normalListCount;
    /* 0164 */ int32_t textureVertexListCount;
    /* 0168 */ int32_t textureVertexList2Count;
    /* 016C */ int32_t batchListCount;
    /* 0170 */ int32_t lightRefListCount;
    /* 0174 */ int32_t doodadRefListCount;
    /* 0178 */ int32_t colorVertexListSize;
    /* 017C */ int32_t colorVertexListExtraSize;
    /* 0180 */ int32_t wmoGroupId;
    /* 0184 */ void* rawData;
    /* 0188 */ int32_t fileSize;
    /* 018C */ CMapObj* parent;
    /* 0190 */ float unused_0190;
    /* 0194 */ CAsyncObject* asyncObject;
    /* 0198 */ uint32_t runtimeFlags; // RUNTIME_FLAGS
    /* 019C */ uint32_t indexMin;
    /* 01A0 */ uint32_t indexMax;
    /* 01A4 */ uint16_t vertexMin;
    /* 01A6 */ uint16_t vertexMax;
    /* 01A8 */ TSExplicitList<CMapObjOccluder, offsetof(CMapObjOccluder, m_link)> m_occluderList;
    /* 01B4 */ TSLink<CMapObjGroup> asyncLoadLink;

    CMapObjGroup();
    ~CMapObjGroup();
    void Init();
    void Clear();
    void FreeVB();
    void AllocVB();
    void AllocLiquidVB(EGxVertexBufferFormat format, uint32_t vertexCount, uint32_t indexCount, CGxBatch** batch);
    void FreeLiquidVB();
    void SetIndexVB();
    void SetVertexVB();
    void SetTransparencyVB();
    bool GetTris(const CWFrustum& frustum, uint32_t flags, uint16_t faceIgnoreFlags, World::TriData* triData, CMapObjDef* mapObjDef);
    bool GetTris(const C3Segment& seg, float* dist, uint32_t flags, uint16_t faceIgnoreFlags, World::TriData* triData, CMapObjDef* mapObjDef);
    bool GetTris(const CAaBox& box, uint32_t flags, uint16_t faceIgnoreFlags, World::TriData* triData, CMapObjDef* mapObjDef);
    static void SetLighting(CMapObjGroup* group, uint32_t mode);
    bool Intersect(C3Segment& seg, float* dist, uint32_t flags, uint16_t faceIgnoreFlags, int32_t* hitIndex);
    bool GetFacesForLinking(C3Segment& seg, float* t0, int32_t* face0, float* t1, int32_t* face1);
    bool QueryLiquid(const C3Vector& pos, int32_t* liquidType, float* level);
    void QueryLiquidSounds(const C3Vector& pos, TSGrowableArray<World::LiquidQueryResult>& results);
    int32_t GetLiquidType() const;
    uint32_t GetNumSharedTiles();
    bool GetLiquidTris(const CAaBox& box, uint32_t flags, World::TriData* triData, CMapObjDef* mapObjDef);
    bool GetLiquidTris(const CFrustum& frustum, uint32_t flags, World::TriData* triData, CMapObjDef* mapObjDef);
    bool GetLiquidFacets(const CAaBox& box, uint32_t flags, World::FacetData* facets, CMapObjDef* mapObjDef);
    bool VectorIntersectLiquid(const C3Segment& seg, float* t, uint32_t flags, World::TriData* triData, CMapObjDef* mapObjDef);
    bool VectorIntersectLiquidTiles(const C3Segment& seg, float* t, uint32_t flags, uint32_t* tileCount, uint8_t* tiles, World::TriData* triData, CMapObjDef* mapObjDef);

    private:
    static TSExplicitList<VertArray, offsetof(VertArray, m_link)> s_freeVertArrays;
    static void AllocVertArray(CMapObjGroup::VertArray** vertArray, uint32_t count);
    static void AsyncFailedCallback(CAsyncObject* object);
    void CreateDataPointers(SIffChunk* dataChunk);
    void CreateOptionalDataPointers(SIffChunk* dataChunk);
    void UploadIndexBuffer(CGxBuf* buf);
    void FillVertexVB(CGxBuf* buf, EGxVertexBufferFormat format);
    void FillTransparencyVB(CGxBuf* buf);
    void FixColorVertexAlpha();
    void HandleAntiportal();
    int32_t FindLiquidType() const;
    int32_t GetLiquidType(uint32_t groupLiquid) const;
    void GenLiquidVerts();
    void GetTrisFromQuery(World::TriData* triData, BspQuery& q, CMapObjDef* mapObjDef, uint32_t statusFlags);
    void VectorIntersectLiquidSX(const C3Vector& startPoint, const C3Vector& endPoint, uint32_t& numTiles, uint8_t* tiles, uint32_t maxTiles);
    void VectorIntersectLiquidSY(const C3Vector& startPoint, const C3Vector& endPoint, uint32_t& numTiles, uint8_t* tiles, uint32_t maxTiles);
    void VectorIntersectLiquidDX(const C3Vector& startPoint, const C3Vector& endPoint, uint32_t& numTiles, uint8_t* tiles, uint32_t maxTiles);
    void VectorIntersectLiquidDY(const C3Vector& startPoint, const C3Vector& endPoint, uint32_t& numTiles, uint8_t* tiles, uint32_t maxTiles);

    public:
    void InitPtrs();

    private:
    static void Destroy();
    static void AsyncPostloadCallback(void* arg);
    void Create();
};

struct SMOGroupHeader {
    /* 0000 */ uint32_t groupName;
    /* 0004 */ uint32_t descriptiveGroupName;
    /* 0008 */ uint32_t flags;
    /* 000C */ CAaBox boundingBox;
    /* 0024 */ uint16_t portalStart;
    /* 0026 */ uint16_t portalCount;
    /* 0028 */ uint16_t transBatchCount;
    /* 002A */ uint16_t intBatchCount;
    /* 002C */ uint16_t extBatchCount;
    /* 002E */ uint16_t paddingOrBatchTypeD;
    /* 0030 */ uint8_t fogIds [4];
    /* 0034 */ uint32_t groupLiquid;
    /* 0038 */ uint32_t uniqueID;
    /* 003C */ uint32_t unused_003C;
    /* 0040 */ uint32_t unused_0040;
};

struct SMOLTile {
    enum FLAGS : uint8_t {
        LIQUID_TYPE_MASK = 0x0F,
        LIQUID_TYPE_NONE = 0x0F,
        // SHARED_SHIFT = 0x7, // 0.5.3
        FISHABLE_MASK = 0x40,
        SHARED_MASK = 0x80,
        // FISHABLE_SHIFT = 0x6, // 0.5.3
        // FATIGUE = 0x80, // server
    };

    /* 0000 */ uint8_t flags;

    // INLINED
    uint32_t GetLiquid() const {
        return this->flags & LIQUID_TYPE_MASK;
    }

    // INLINED
    int32_t GetShared() const {
        return this->flags & SHARED_MASK;
    }

    // INLINED
    int32_t IsLiquid() const {
        return this->GetLiquid() != LIQUID_TYPE_NONE;
    }
};

struct SMOMVert {
    /* 0000 */ int16_t s;
    /* 0002 */ int16_t t;
    /* 0004 */ float height;
};

struct SMOWVert {
    /* 0000 */ uint8_t flow1;
    /* 0001 */ uint8_t flow2;
    /* 0002 */ uint8_t flow1Pct;
    /* 0003 */ uint8_t filler;
    /* 0004 */ float height;
};

// 0.5.3 symbol name; the two eight-byte views also match the 3.3.5 WMO reader.
struct SMOLVert {
    union {
        /* 0000 */ SMOWVert m_waterVert;
        /* 0000 */ SMOMVert m_magmaVert;
    };
};

namespace World {
    class TriData {
        public:
        struct Batch {
            /* 0000 */ const C44Matrix* matrix;
            /* 0004 */ const C3Vector* vertices;
            /* 0008 */ C3Vector* normalList;
            /* 000C */ const float* heights;
            /* 0010 */ const uint16_t* vertexIndices;
            /* 0014 */ uint16_t* faceIndices;
            /* 0018 */ uint16_t indexCount;
            /* 001A */ uint16_t faceCount;
            /* 001C */ uint16_t minVertexIndex;
            /* 001E */ uint16_t maxVertexIndex;
            /* 0020 */ CMapObjDef* def;

            uint16_t GetVertexIndex(uint32_t i) const { // (inferred)
                STORM_ASSERT(vertexIndices);
                STORM_ASSERT(i < indexCount);
                return this->vertexIndices[i];
            }

            const C3Vector& GetVertex(uint16_t i) const { // (inferred)
                STORM_ASSERT(vertices);
                return this->vertices[i];
            }

            float GetHeight(uint16_t i) const { // (inferred)
                STORM_ASSERT(heights);
                return this->heights[i];
            }
        };

        static uint32_t statusFlags;
        static uint32_t nBatches;
        static uint32_t faceIndexCursor;
        static uint32_t indexCursor;
        static uint32_t matrixPoolCount;
        static uint16_t faceIndexPool[WORLD_TRI_POOL_LIMITS::TRI_QUERY_FACE_INDEX_CAPACITY];
        static uint16_t indexPool[WORLD_TRI_POOL_LIMITS::TRI_QUERY_INDEX_CAPACITY];
        static Batch batches[WORLD_TRI_POOL_LIMITS::TRI_QUERY_BATCH_CAPACITY];
        static C44Matrix matrixPool[WORLD_TRI_POOL_LIMITS::TRI_QUERY_MATRIX_CAPACITY];

        static const Batch& GetBatch(uint32_t b) { // (inferred)
            STORM_ASSERT(b < nBatches);
            return batches[b];
        }

        static Batch* AllocBatch();
        static Batch* __stdcall AllocBatch(uint32_t indexCount, uint32_t faceCount);
        static uint16_t* __stdcall AllocIndices(uint32_t count);

        // INLINED: empties the shared query pools before a new triangle query.
        static void ResetPools() {
            statusFlags = WORLD_TRI_QUERY_STATUS::TRI_QUERY_STATUS_NONE;
            nBatches = 0;
            faceIndexCursor = 0;
            indexCursor = 0;
            matrixPoolCount = 0;
        }
    };
}

class WMOGroup {
    public:
    /* 0000 */ uint8_t unused_0000[284];
    /* 011C */ uint32_t unused_011C;
    /* 0120 */ uint8_t unused_0120[24];
    /* 0138 */ uint32_t unused_0138;
};

// VERIFY: d3f8a7cc auto
// OFFSET: [0x007C9A00<BspQuery_Segment>, 0x007C9A60, 0x007C9AB0, 0x007CA8C0<BspQuery_Volume<CAaBox>>]
template <class T>
void CAaBsp_Query<T>::GetFaceIndices(const CAaBspNode* node) {
    if (this->m_f->GetFaceIndicesUsingCache(*this->m_aaBsp, node)) {
        return;
    }

    const uint16_t* faces = &this->m_aaBsp->nodeFaceIndices[node->faceStart];

    for (uint32_t i = 0; i < node->nFaces; i++) {
        (*this->m_f)(faces[i]);
    }
}

// VERIFY: b715a408 manual
// OFFSET: [0x007CA180<BspQuery_Segment>, 0x007CA600<BspQuery_SegmentLink>]
template <class T, class Tolerance>
void CAaBsp_Query_Segment<T, Tolerance>::GetFaceIndices(uint32_t nodeIndex, const C3Segment& seg, const CAaBox& box) {
    const CAaBspNode* node = &this->m_aaBsp->nodes[nodeIndex];

    if (!node) {
        return;
    }

    if (node->flags & CAaBspNode::Flag_Leaf) {
        this->CAaBsp_Query<T>::GetFaceIndices(node);
        return;
    }

    uint32_t axis = node->flags & CAaBspNode::Flag_AxisMask;
    const float* segB = &seg.start.x;
    const float* segT = &seg.end.x;

    if constexpr (Tolerance::TEST_BOX) {
        const float* boxB = &box.b.x;
        const float* boxT = &box.t.x;

        if (!(segB[axis] - boxB[axis] >= -Tolerance::BOX_SLACK || segT[axis] - boxB[axis] >= -Tolerance::BOX_SLACK)) {
            return;
        }

        if (!(boxT[axis] - segB[axis] >= Tolerance::BOX_SLACK || boxT[axis] - segT[axis] >= Tolerance::BOX_SLACK)) {
            return;
        }
    }

    CAaBox posBox = box;
    (&posBox.b.x)[axis] = node->planeDist;
    CAaBox negBox = box;
    (&negBox.t.x)[axis] = node->planeDist;

    float distB = segB[axis] - node->planeDist;
    float distT;

    if ((distB >= -Tolerance::ON_PLANE && distB <= Tolerance::ON_PLANE) || ((distT = segT[axis] - node->planeDist) >= -Tolerance::ON_PLANE && distT <= Tolerance::ON_PLANE)) {
        if (node->posChild != CAaBspNode::Flag_NoChild) {
            this->GetFaceIndices(node->posChild, seg, posBox);
        }

        if (node->negChild != CAaBspNode::Flag_NoChild) {
            this->GetFaceIndices(node->negChild, seg, negBox);
        }

        return;
    }

    if (distB > Tolerance::ON_PLANE && distT > Tolerance::ON_PLANE) {
        if (node->posChild != CAaBspNode::Flag_NoChild) {
            this->GetFaceIndices(node->posChild, seg, posBox);
        }

        return;
    }

    if (distB < -Tolerance::ON_PLANE && distT < -Tolerance::ON_PLANE) {
        if (node->negChild != CAaBspNode::Flag_NoChild) {
            this->GetFaceIndices(node->negChild, seg, negBox);
        }

        return;
    }

    C3Vector split = seg.Point(distB / (distB - distT));
    C3Segment part;

    if (distB <= 0.0f) {
        if (node->negChild != CAaBspNode::Flag_NoChild) {
            part.start = seg.start;
            part.end = split;
            this->GetFaceIndices(node->negChild, part, negBox);
        }

        if (node->posChild != CAaBspNode::Flag_NoChild) {
            part.start = split;
            part.end = seg.end;
            this->GetFaceIndices(node->posChild, part, posBox);
        }
    } else {
        if (node->posChild != CAaBspNode::Flag_NoChild) {
            part.start = seg.start;
            part.end = split;
            this->GetFaceIndices(node->posChild, part, posBox);
        }

        if (node->negChild != CAaBspNode::Flag_NoChild) {
            part.start = split;
            part.end = seg.end;
            this->GetFaceIndices(node->negChild, part, negBox);
        }
    }
}

// VERIFY: 1ae93370 auto
// OFFSET: [0x007CA440<BspQuery_Volume<CWFrustum>>, 0x007CA920<BspQuery_Volume<CAaBox>>]
template <class T>
void CAaBsp_Query_AaBox<T>::GetFaceIndices(uint32_t nodeIndex, const CAaBox& query, const CAaBox& bounds) {
    const CAaBspNode* node = &this->m_aaBsp->nodes[nodeIndex];

    if (node->flags & CAaBspNode::Flag_Leaf) {
        this->CAaBsp_Query<T>::GetFaceIndices(node);
        return;
    }

    uint32_t axis = node->flags & CAaBspNode::Flag_AxisMask;
    const float* queryB = &query.b.x;
    const float* queryT = &query.t.x;
    const float* boundsB = &bounds.b.x;
    const float* boundsT = &bounds.t.x;

    if (boundsB[axis] > queryT[axis] || boundsT[axis] < queryB[axis]) {
        return;
    }

    CAaBox posBounds = bounds;
    (&posBounds.b.x)[axis] = node->planeDist;
    CAaBox negBounds = bounds;
    (&negBounds.t.x)[axis] = node->planeDist;

    if (node->planeDist < queryB[axis]) {
        if (node->posChild != CAaBspNode::Flag_NoChild) {
            this->GetFaceIndices(node->posChild, query, posBounds);
        }

        return;
    }

    if (node->planeDist > queryT[axis]) {
        if (node->negChild != CAaBspNode::Flag_NoChild) {
            this->GetFaceIndices(node->negChild, query, negBounds);
        }

        return;
    }

    if (node->posChild != CAaBspNode::Flag_NoChild) {
        CAaBox part = query;
        (&part.b.x)[axis] = node->planeDist;
        this->GetFaceIndices(node->posChild, part, posBounds);
    }

    if (node->negChild != CAaBspNode::Flag_NoChild) {
        CAaBox part = query;
        (&part.t.x)[axis] = node->planeDist;
        this->GetFaceIndices(node->negChild, part, negBounds);
    }
}

#endif
