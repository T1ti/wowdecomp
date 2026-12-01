#include "Particulate.h"
#include "Engine/Source/Tempest/Color.h"
#include <cmath>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CRandom.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxVertexPCT.h"
#include "Engine/Source/Gx/Gx.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/World.h"
#include "WaterRipple.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "Engine/Source/Gx/CGxDevice/CGxShader.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "MapObjGroup.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "WoW/Source/WorldClient/BspQuery_SegmentLink.h"
#include "Engine/Source/Tempest/CFacet.h"
#include <cfloat>
#include <cstring>
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include <malloc.h>
#include "Engine/Source/Tempest/C2iVector.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "Engine/Source/Gx/CGxPool.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "CMap.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"

// STATIC: 0x00A3FA48
static const float s_liquidSoundRings[26] = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 12.0f, 14.0f, 16.0f, 18.0f, 20.0f, 24.0f, 28.0f, 32.0f, 36.0f, 40.0f, 44.0f, 48.0f, 52.0f, 56.0f, 60.0f };

// STATIC: 0x00ADF804
static float s_liquidTileScale = 0.24f;

static const float MD_RIVER_DEPTH_SCALE = 0.11111111f;


#if defined(_MSC_VER)
#else
#include <alloca.h>
#endif
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/Base/RCString.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Os/Processor.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C34Matrix.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/WorldClient/Barrier.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapChunkLiquid.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/WaterRipple.h"
#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#endif
#include "WoW/Source/WorldClient/WorldView.h"
#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"
#include "WoW/Source/DB/Rec/TerrainTypeRec.h"
#include "CMapArea.h"
#include "CMapObj.h"
#include <cstdlib>
#include <new>
#include "WoW/Source/WorldClient/PolyClipper.h"
#include "Engine/Source/Base/CDataAllocator.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Mopaq/SFile.h"
#include "Engine/Source/Gx/CGxLight.h"
#include "Engine/Source/Gx/CGxTex.h"
#include "Engine/Source/ShaderEffect/ShaderEffectManager.h"
#include "Engine/Source/Tempest/C4Vector.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include "WoW/Source/Ui/GameUI.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"

static const float PTSIZE = 0.19921875f;
static constexpr uint32_t PARTICLE_TEX_SLOTS_CNT = 5;

// STATIC: 0x00A3F970
static const int32_t s_texSlots[PARTICLE_TEX_SLOTS_CNT][8] = {
    { 0, 1, 2, 3, 4, 5, 6, 7 },
    { 8, 9, 10, 11, 8, 9, 10, 11 },
    { 12, 12, 12, 12, 12, 12, 12, 12 },
    { 13, 14, 15, 16, 13, 14, 15, 16 },
    { 17, 18, 19, 20, 21, 22, 23, 24 },
};

// STATIC: 0x00ADF808
static C3Vector s_corners[4] = {
    C3Vector(-0.5f, 0.5f, 0.0f),
    C3Vector(-0.5f, -0.5f, 0.0f),
    C3Vector(0.5f, 0.5f, 0.0f),
    C3Vector(0.5f, -0.5f, 0.0f),
};

// STATIC: 0x00ADF838
static C2Vector s_texCoords[25][4] = {
    { C2Vector(0.0f, 0.0f), C2Vector(0.0f, PTSIZE), C2Vector(PTSIZE, 0.0f), C2Vector(PTSIZE, PTSIZE) },
    { C2Vector(PTSIZE, 0.0f), C2Vector(PTSIZE, PTSIZE), C2Vector(0.3984375f, 0.0f), C2Vector(0.3984375f, PTSIZE) },
    { C2Vector(0.3984375f, 0.0f), C2Vector(0.3984375f, PTSIZE), C2Vector(0.59765625f, 0.0f), C2Vector(0.59765625f, PTSIZE) },
    { C2Vector(0.59765625f, 0.0f), C2Vector(0.59765625f, PTSIZE), C2Vector(0.796875f, 0.0f), C2Vector(0.796875f, PTSIZE) },
    { C2Vector(0.0f, PTSIZE), C2Vector(0.0f, 0.3984375f), C2Vector(PTSIZE, PTSIZE), C2Vector(PTSIZE, 0.3984375f) },
    { C2Vector(PTSIZE, PTSIZE), C2Vector(PTSIZE, 0.3984375f), C2Vector(0.3984375f, PTSIZE), C2Vector(0.3984375f, 0.3984375f) },
    { C2Vector(0.3984375f, PTSIZE), C2Vector(0.3984375f, 0.3984375f), C2Vector(0.59765625f, PTSIZE), C2Vector(0.59765625f, 0.3984375f) },
    { C2Vector(0.59765625f, PTSIZE), C2Vector(0.59765625f, 0.3984375f), C2Vector(0.796875f, PTSIZE), C2Vector(0.796875f, 0.3984375f) },
    { C2Vector(0.0f, 0.3984375f), C2Vector(0.0f, 0.59765625f), C2Vector(PTSIZE, 0.3984375f), C2Vector(PTSIZE, 0.59765625f) },
    { C2Vector(PTSIZE, 0.3984375f), C2Vector(PTSIZE, 0.59765625f), C2Vector(0.3984375f, 0.3984375f), C2Vector(0.3984375f, 0.59765625f) },
    { C2Vector(0.3984375f, 0.3984375f), C2Vector(0.3984375f, 0.59765625f), C2Vector(0.59765625f, 0.3984375f), C2Vector(0.59765625f, 0.59765625f) },
    { C2Vector(0.59765625f, 0.3984375f), C2Vector(0.59765625f, 0.59765625f), C2Vector(0.796875f, 0.3984375f), C2Vector(0.796875f, 0.59765625f) },
    { C2Vector(0.796875f, 0.0f), C2Vector(0.796875f, PTSIZE), C2Vector(0.99609375f, 0.0f), C2Vector(0.99609375f, PTSIZE) },
    { C2Vector(0.796875f, PTSIZE), C2Vector(0.796875f, 0.3984375f), C2Vector(0.99609375f, PTSIZE), C2Vector(0.99609375f, 0.3984375f) },
    { C2Vector(0.796875f, 0.3984375f), C2Vector(0.796875f, 0.59765625f), C2Vector(0.99609375f, 0.3984375f), C2Vector(0.99609375f, 0.59765625f) },
    { C2Vector(0.796875f, 0.59765625f), C2Vector(0.796875f, 0.796875f), C2Vector(0.99609375f, 0.59765625f), C2Vector(0.99609375f, 0.796875f) },
    { C2Vector(0.796875f, 0.796875f), C2Vector(0.796875f, 0.99609375f), C2Vector(0.99609375f, 0.796875f), C2Vector(0.99609375f, 0.99609375f) },
    { C2Vector(0.0f, 0.59765625f), C2Vector(0.0f, 0.796875f), C2Vector(PTSIZE, 0.59765625f), C2Vector(PTSIZE, 0.796875f) },
    { C2Vector(PTSIZE, 0.59765625f), C2Vector(PTSIZE, 0.796875f), C2Vector(0.3984375f, 0.59765625f), C2Vector(0.3984375f, 0.796875f) },
    { C2Vector(0.3984375f, 0.59765625f), C2Vector(0.3984375f, 0.796875f), C2Vector(0.59765625f, 0.59765625f), C2Vector(0.59765625f, 0.796875f) },
    { C2Vector(0.59765625f, 0.59765625f), C2Vector(0.59765625f, 0.796875f), C2Vector(0.796875f, 0.59765625f), C2Vector(0.796875f, 0.796875f) },
    { C2Vector(0.0f, 0.796875f), C2Vector(0.0f, 0.99609375f), C2Vector(PTSIZE, 0.796875f), C2Vector(PTSIZE, 0.99609375f) },
    { C2Vector(PTSIZE, 0.796875f), C2Vector(PTSIZE, 0.99609375f), C2Vector(0.3984375f, 0.796875f), C2Vector(0.3984375f, 0.99609375f) },
    { C2Vector(0.3984375f, 0.796875f), C2Vector(0.3984375f, 0.99609375f), C2Vector(0.59765625f, 0.796875f), C2Vector(0.59765625f, 0.99609375f) },
    { C2Vector(0.59765625f, 0.796875f), C2Vector(0.59765625f, 0.99609375f), C2Vector(0.796875f, 0.796875f), C2Vector(0.796875f, 0.99609375f) },
};

// STATIC: 0x00ADFBBC
static float s_sinkSpeed = -0.02f;

// STATIC: 0x00ADFBC0
static float s_riseSpeed = 0.02f;

struct SpanRange {
    /* 0000 */ int32_t m_min;
    /* 0004 */ int32_t m_max;

    SpanRange Merge(const SpanRange& other);
};

class SpanRasterizer {
    public:
    SpanRasterizer(const C2iVector& size, SpanRange* spans);
    void AddRing(int32_t x, int32_t y, int32_t radius);

    protected:
    /* 0004 */ int32_t m_width;

    private:
    /* 0008 */ int32_t m_height;
    /* 000C */ SpanRange* m_spans;

    virtual void VisitSpan(int32_t x0, int32_t x1, int32_t y) = 0;
    void VisitRange(int32_t x0, int32_t x1, int32_t y);
    void AddSpan(int32_t x0, int32_t x1, int32_t y);
};

class LiquidSoundQuery : public SpanRasterizer {
    public:
    LiquidSoundQuery(const C2iVector& size, SpanRange* spans, const C3Vector& position, int32_t liquidType, const SMOLTile* tiles, const SMOLVert* verts, TSGrowableArray<World::LiquidQueryResult>* results);
    bool Found() const { return m_found != 0; } // (inferred)
    void SetRadiusSq(float radiusSq) { m_radiusSq = radiusSq; } // (inferred)

    private:
    /* 0010 */ C3Vector m_position;
    /* 001C */ int32_t m_liquidType;
    /* 0020 */ const SMOLTile* m_tiles;
    /* 0024 */ const SMOLVert* m_verts;
    /* 0028 */ TSGrowableArray<World::LiquidQueryResult>* m_results;
    /* 002C */ float m_radiusSq;
    /* 0030 */ uint8_t m_found;

    void VisitSpan(int32_t x0, int32_t x1, int32_t y) override;
};

struct LiquidChunkAndDistance {
    /* 0000 */ CMapChunk* m_chunk;
    /* 0004 */ CChunkLiquid* m_liquid;
    /* 0008 */ float m_distance;
};

// VERIFY: 3d3b1760 manual
// OFFSET: 0x0079B310
void SpanRasterizer::VisitRange(int32_t x0, int32_t x1, int32_t y) {
    if (x0 <= x1) {
        this->VisitSpan(x0, x1, y);
    }
}

// VERIFY: 464f8a1f auto
// OFFSET: 0x0079B360
void Particulate::SetScale(float s) {
    this->particleSize = s;
}

// VERIFY: a611df78 auto
// OFFSET: 0x0079B400
SpanRange SpanRange::Merge(const SpanRange& other) {
    int32_t maximum = this->m_max > other.m_max ? this->m_max : other.m_max;
    int32_t minimum = this->m_min < other.m_min ? this->m_min : other.m_min;
    this->m_max = maximum;
    this->m_min = minimum;
    SpanRange result;
    result.m_min = minimum;
    result.m_max = maximum;
    return result;
}

// VERIFY: 3943ee70 auto
// OFFSET: 0x0079B470
SpanRasterizer::SpanRasterizer(const C2iVector& size, SpanRange* spans) {
    this->m_width = size.x;
    this->m_spans = spans;
    this->m_height = size.y;

    for (int32_t i = 0; i < this->m_height; i++) {
        this->m_spans[i].m_min = 0x7FFFFFFF;
        this->m_spans[i].m_max = static_cast<int32_t>(0x80000000);
    }
}

// VERIFY: 3fe4e8a0 manual
// OFFSET: 0x0079B4C0
void SpanRasterizer::AddSpan(int32_t x0, int32_t x1, int32_t y) {
    if (y < 0 || y >= this->m_height || x1 < 0 || x0 >= this->m_width) {
        return;
    }

    int32_t left = Clamp(x0, 0, this->m_width - 1);
    int32_t right = Clamp(x1, 0, this->m_width - 1);
    STORM_ASSERT(left <= right);
    SpanRange& span = this->m_spans[y];

    if (span.m_max >= span.m_min) {
        this->VisitRange(left, span.m_min - 1, y);
        this->VisitRange(this->m_spans[y].m_max + 1, right, y);
    } else {
        this->VisitRange(left, right, y);
    }

    SpanRange range;
    range.m_min = left;
    range.m_max = right;
    this->m_spans[y].Merge(range);
}

// VERIFY: 7f7f8ecb manual
// OFFSET: 0x0079B590
void SpanRasterizer::AddRing(int32_t x, int32_t y, int32_t radius) {
    if (!radius) {
        this->AddSpan(x, x, y);
        return;
    }

    if (radius == 1) {
        this->AddSpan(x - 1, x + 1, y);
        this->AddSpan(x - 1, x + 1, y - 1);
        this->AddSpan(x - 1, x + 1, y + 1);
        return;
    }

    int32_t right = x + radius - 1;
    int32_t error = radius - 1;
    int32_t limit = radius - 1;
    this->AddSpan(x - (radius - 1), right, y);
    int32_t step = 0;

    if (radius - 1 < 0) {
        return;
    }

    int32_t left = x - (radius - 1);
    int32_t dx = 1;
    int32_t dy = 1 - 2 * (radius - 1);
    int32_t nextDy = dy;
    int32_t up = x;
    int32_t down = x;
    int32_t offset = y - x;

    while (true) {
        step++;
        int32_t nextDx = dx + 2;
        up++;
        down--;
        error -= dx;

        if (error < 0) {
            limit--;
            left++;
            right--;
            error -= dy;
            nextDy = dy + 2;
        }

        this->AddSpan(left, right, offset + down);
        this->AddSpan(left, right, offset + up);
        this->AddSpan(down, up, offset + left);
        this->AddSpan(down, up, offset + right);

        if (step > limit) {
            break;
        }

        dx = nextDx;
        dy = nextDy;
    }
}

// VERIFY: fc3235a2 auto
// OFFSET: 0x0079B700
LiquidSoundQuery::LiquidSoundQuery(const C2iVector& size, SpanRange* spans, const C3Vector& position, int32_t liquidType, const SMOLTile* tiles, const SMOLVert* verts, TSGrowableArray<World::LiquidQueryResult>* results) : SpanRasterizer(size, spans) {
    this->m_position = position;
    this->m_liquidType = liquidType;
    this->m_results = results;
    this->m_tiles = tiles;
    this->m_verts = verts;
    this->m_found = 0;
}

// VERIFY: 04c2b9e5 manual
// OFFSET: 0x0079B760
void CMapObjGroup::QueryLiquidSounds(const C3Vector& pos, TSGrowableArray<World::LiquidQueryResult>& results) {
    if (!this->liquidType || !this->liquidTiles.x || !this->liquidTiles.y) {
        return;
    }

    C3Vector local;
    local.x = pos.x - this->liquidCorner.x;
    local.y = pos.y - this->liquidCorner.y;
    local.z = pos.z;
    int32_t tileX = static_cast<int32_t>(local.x * s_liquidTileScale);
    int32_t tileY = static_cast<int32_t>(s_liquidTileScale * local.y);
    SpanRange* spans = static_cast<SpanRange*>(alloca(sizeof(SpanRange) * this->liquidTiles.y));
    LiquidSoundQuery query(this->liquidTiles, spans, local, this->liquidType, this->liquidTileList, this->liquidVertexList, &results);

    for (uint32_t i = 0; i < sizeof(s_liquidSoundRings) / sizeof(s_liquidSoundRings[0]); i++) {
        if (query.Found()) {
            break;
        }

        float ring = s_liquidSoundRings[i];
        query.SetRadiusSq(SMOLTILE_SIZE * ring * (SMOLTILE_SIZE * ring));
        query.AddRing(tileX, tileY, static_cast<int32_t>(ring));
    }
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

// VERIFY: 38a1ef74 manual
// OFFSET: 0x0079BAD0
static void SortLiquidChunks(LiquidChunkAndDistance* array, uint32_t count) {
    if (count < 2) {
        return;
    }

    uint32_t start = (count >> 1) + 1;
    LiquidChunkAndDistance* last = &array[count - 1];

    for (;;) {
        if (start > 1) {
            start--;
        } else {
            LiquidChunkAndDistance swap = array[0];
            array[0] = *last;
            *last = swap;
            count--;

            if (count == 1) {
                return;
            }

            last--;
        }

        uint32_t index = start;
        LiquidChunkAndDistance* node = &array[start - 1];

        while (2 * index <= count) {
            index *= 2;
            LiquidChunkAndDistance* parent = node;
            node = &array[index - 1];

            if (index < count && node[0].m_distance - node[1].m_distance < 0.0f) {
                index++;
                node++;
            }

            if (parent->m_distance - node->m_distance >= 0.0f) {
                break;
            }

            LiquidChunkAndDistance swap = *parent;
            *parent = *node;
            *node = swap;
        }
    }
}

// VERIFY: 688ff659 manual
// OFFSET: 0x0079BBF0
void CMapObj::QueryLiquidSounds(uint32_t groupIndex, uint32_t fromGroup, uint32_t depth, uint32_t* minDepth, const C3Vector& pos, TSGrowableArray<World::LiquidQueryResult>& results) {
    if (depth > CMapObj::s_maxLiquidQueryDepth) {
        return;
    }

    if (!this->GetGroupInfo(groupIndex)->boundingBox.ContainsPoint(pos)) {
        return;
    }

    CMapObjGroup* group = this->GetGroup(groupIndex, 0);

    if (!group) {
        return;
    }

    if ((group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) && depth < *minDepth) {
        *minDepth = depth;
    }

    group->QueryLiquidSounds(pos, results);

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->portalCount); i++) {
        uint32_t neighbor = this->portalRefList[group->portalStart + i].groupIndex;

        if (neighbor != 0xFFFF && neighbor != fromGroup) {
            this->QueryLiquidSounds(neighbor, groupIndex, depth + 1, minDepth, pos, results);
        }
    }
}

// VERIFY: dd010149 manual
// OFFSET: 0x0079C1A0
void LiquidSoundQuery::VisitSpan(int32_t x0, int32_t x1, int32_t y) {
    const SMOLTile* tile = &this->m_tiles[x0 + y * this->m_width];
    const SMOLVert* vert = &this->m_verts[x0 + y * (this->m_width + 1)];

    for (int32_t x = x0; x <= x1; x++, tile++, vert++) {
        if ((tile->flags & SMOLTile::LIQUID_TYPE_MASK) == SMOLTile::LIQUID_TYPE_NONE) {
            continue;
        }

        World::LiquidQueryResult* result = nullptr;

        for (uint32_t i = 0; i < this->m_results->Count(); i++) {
            if (this->m_results->m_data[i].m_liquidType == this->m_liquidType) {
                result = &this->m_results->m_data[i];
                break;
            }
        }

        float dz = vert->m_waterVert.height - this->m_position.z;

        if (result) {
            if (dz * dz + this->m_radiusSq >= result->m_offset.z * result->m_offset.z + result->m_offset.y * result->m_offset.y + result->m_offset.x * result->m_offset.x) {
                continue;
            }
        } else {
            result = this->m_results->New();
        }

        result->m_liquidType = this->m_liquidType;
        result->m_offset.x = x * SMOLTILE_SIZE - this->m_position.x;
        result->m_offset.y = y * SMOLTILE_SIZE - this->m_position.y;
        result->m_offset.z = dz;
        this->m_found = 1;
    }
}

// VERIFY: 11cb6f50 manual
// OFFSET: 0x0079C360
void CMapArea::QueryLiquidSounds(C3Vector* pos, float radius, TSGrowableArray<World::LiquidQueryResult>& results) {
    float relY = -(pos->y - this->topLeft2.y);
    int32_t chunkX = CMath::fint_(-(pos->x - this->topLeft2.x) * OO_COORD_TO_CHUNK - 0.5f);
    int32_t chunkY = CMath::fint_(relY * OO_COORD_TO_CHUNK - 0.5f);
    // 12213: "radius / (150.0f/36.0f) < 256.0f"
    STORM_ASSERT(radius / SMOLTILE_SIZE < 256.0f);
    int32_t chunkRadius = CMath::fint_(static_cast<float>(ceil(radius * OO_COORD_TO_CHUNK_RADIUS)) - 0.5f);
    int32_t rowStart = chunkX - chunkRadius <= 0 ? 0 : chunkX - chunkRadius;
    int32_t colStart = chunkY - chunkRadius <= 0 ? 0 : chunkY - chunkRadius;
    int32_t rowEnd = chunkX + chunkRadius >= MAP_CHUNKS_PER_AREA_AXIS - 1 ? MAP_CHUNKS_PER_AREA_AXIS - 1 : chunkX + chunkRadius;
    int32_t colEnd = chunkY + chunkRadius >= MAP_CHUNKS_PER_AREA_AXIS - 1 ? MAP_CHUNKS_PER_AREA_AXIS - 1 : chunkY + chunkRadius;
    float radiusSq = radius * radius;

    TSGrowableArray<LiquidChunkAndDistance> chunks;

    for (int32_t row = rowStart; row <= rowEnd; row++) {
        for (int32_t col = colStart; col <= colEnd; col++) {
            CMapChunk* chunk = this->chunkTable[row * MAP_CHUNKS_PER_AREA_AXIS + col];

            if (!chunk) {
                continue;
            }

            for (CChunkLiquid* liquid = chunk->liquidsList.Head(); liquid; liquid = chunk->liquidsList.Next(liquid)) {
                float height = (liquid->m_height.h + liquid->m_height.l) * 0.5f;
                LiquidChunkAndDistance* entry = chunks.New();
                entry->m_chunk = chunk;
                entry->m_liquid = liquid;
                float dx = chunk->topLeftCoords.x - HALF_LIQUID_TILE_GRID_SIZE - pos->x;
                float dy = chunk->topLeftCoords.y - HALF_LIQUID_TILE_GRID_SIZE - pos->y;
                float dz = height - pos->z;
                entry->m_distance = dx * dx + dz * dz + dy * dy - HALF_LIQUID_TILE_GRID_SIZE_SQ;
            }
        }
    }

    if (!chunks.Count()) {
        return;
    }

    SortLiquidChunks(chunks.m_data, chunks.Count());

    for (LiquidChunkAndDistance* entry = chunks.m_data; entry != chunks.m_data + chunks.Count(); entry++) {
        CChunkLiquid* liquid = entry->m_liquid;

        if (liquid->tiles) {
            CMapChunk* chunk = entry->m_chunk;
            float dx = chunk->topLeftCoords.x - pos->x;
            float dy = chunk->topLeftCoords.y - pos->y;
            float dz = (liquid->m_height.h + liquid->m_height.l) * 0.5f - pos->z;

            for (uint32_t row = 0; row < LIQUID_TILES_PER_CHUNK_AXIS; row++) {
                for (uint32_t col = 0; col < LIQUID_TILES_PER_CHUNK_AXIS; col++) {
                    if ((reinterpret_cast<const uint8_t*>(liquid->tiles)[row * LIQUID_TILES_PER_CHUNK_AXIS + col] & 0xF) != 0xF) {
                        if (dx * dx + dy * dy + dz * dz > radiusSq) {
                            continue;
                        }

                        World::LiquidQueryResult* result = results.New();
                        result->m_liquidType = liquid->type;
                        result->m_offset.x = dx;
                        result->m_offset.y = dy;
                        result->m_offset.z = dz;
                    }

                    dy -= SMOLTILE_SIZE;
                }

                dy += LIQUID_TILE_GRID_SIZE;
                dx -= SMOLTILE_SIZE;
            }
        } else {
            CMapChunk* chunk = entry->m_chunk;
            float relTileY = -(pos->y - chunk->topLeftCoords.y);
            float relTileX = -(pos->x - chunk->topLeftCoords.x);
            int32_t tileRadius = CMath::fint_(static_cast<float>(ceil(radius * OOSMOLTILE_SIZE)) - 0.5f);
            int32_t tileY = CMath::fint_(relTileY * OO_COORD_TO_SUBCHUNK - 0.5f);
            int32_t tileX = CMath::fint_(relTileX * OO_COORD_TO_SUBCHUNK - 0.5f);
            int32_t tileRowStart = tileX - tileRadius;
            int32_t tileColStart = tileY - tileRadius;
            int32_t tileRowEnd = tileX + tileRadius + 1;
            int32_t tileColEnd = tileY + tileRadius + 1;

            if (tileColEnd >= liquid->tileEnd.y) {
                tileColEnd = liquid->tileEnd.y;
            }

            if (tileRowEnd >= liquid->tileEnd.x) {
                tileRowEnd = liquid->tileEnd.x;
            }

            if (tileColStart <= liquid->tileBegin.y) {
                tileColStart = liquid->tileBegin.y;
            }

            if (tileRowStart <= liquid->tileBegin.x) {
                tileRowStart = liquid->tileBegin.x;
            }

            if (tileRowStart >= tileRowEnd || tileColStart >= tileColEnd) {
                continue;
            }

            float dx = chunk->topLeftCoords.x - static_cast<float>(tileRowStart) * SMOLTILE_SIZE - HALF_SMOLTILE_SIZE - pos->x;
            float dy = chunk->topLeftCoords.y - static_cast<float>(tileColStart) * SMOLTILE_SIZE - HALF_SMOLTILE_SIZE - pos->y;
            float dz = (liquid->m_height.h + liquid->m_height.l) * 0.5f - pos->z;

            int32_t colBegin = tileColStart - liquid->tileBegin.y;
            int32_t colEnd = tileColEnd - liquid->tileBegin.y;
            int32_t colSpan = colEnd - colBegin;
            int32_t rowLast = tileRowEnd - liquid->tileBegin.x;
            int32_t stride = liquid->tileEnd.y - liquid->tileBegin.y;
            int32_t rowFirst = tileRowStart - liquid->tileBegin.x;

            if (rowFirst >= rowLast) {
                continue;
            }

            float rowStep = static_cast<float>(colSpan) * SMOLTILE_SIZE;
            int32_t bitIndex = rowFirst * stride;

            for (int32_t rows = rowLast - rowFirst; rows; rows--) {
                for (int32_t col = colBegin; col < colEnd; col++) {
                    if (liquid->tileBits.Get(bitIndex + col) && dy * dy + dx * dx + dz * dz <= radiusSq) {
                        World::LiquidQueryResult* result = results.New();
                        result->m_liquidType = liquid->type;
                        result->m_offset.x = dx;
                        result->m_offset.y = dy;
                        result->m_offset.z = dz;
                    }

                    dy -= SMOLTILE_SIZE;
                }

                bitIndex += stride;
                dy += rowStep;
                dx -= SMOLTILE_SIZE;
            }
        }
    }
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

// VERIFY: 1f1e47d5 manual
// OFFSET: 0x0079E100
Particulate::Particulate(float particleScale, float boxSize, const char* particulateTexture) {
    this->enabled = 0;
    this->texture = nullptr;
    this->particleSize = particleScale;
    this->maxParticles = sizeof(this->particles) / sizeof(this->particles[0]);
    this->spawnAreaSize = boxSize;
    this->SetTexture(particulateTexture);
    this->InitParticles(2);
    this->InitMovement();
}

// VERIFY: 1e6bbe9a auto
// OFFSET: 0x0079B340
Particulate::~Particulate() {
    if (this->texture) {
        HandleClose(reinterpret_cast<HOBJECT>(this->texture));
    }
}

// VERIFY: 2471da3f manual
// OFFSET: 0x0079B8E0
void Particulate::InitParticles(uint32_t l) {
    float minSize = this->particleSize * 0.5f;
    float sizeRange = this->particleSize * 1.5f - minSize;
    float halfArea = 0.5f * this->spawnAreaSize;

    for (uint32_t i = 0; i < this->maxParticles; i++) {
        this->particles[i].m_position = C3Vector(CRandom::ufloat_(g_rndSeed) * this->spawnAreaSize - halfArea, CRandom::ufloat_(g_rndSeed) * this->spawnAreaSize - halfArea, CRandom::ufloat_(g_rndSeed) * this->spawnAreaSize - halfArea);
        this->particles[i].m_size = CRandom::ufloat_(g_rndSeed) * sizeRange + minSize;
    }

    this->liquidType = l;
}

// VERIFY: d68e0ec8 manual
// OFFSET: 0x0079BCC0
void Particulate::InitMovement() {
    float theta = CRandom::sfloat_(g_rndSeed) * PI;
    float phi = CRandom::sfloat_(g_rndSeed) * PI;
    float sinTheta = sin(theta);

    this->movement.dir.y = sin(phi) * sinTheta;
    this->movement.dir.x = sinTheta * cos(phi);
    this->movement.dir.z = cos(theta) * 0.25f;

    if (this->movement.dir.z < 0.0f) {
        this->movement.dir.z = -this->movement.dir.z;
    }

    float invLength = 1.0f / CMath::sqrt_(this->movement.dir.SquaredMag());
    this->movement.dir.x = this->movement.dir.x * invLength;
    this->movement.dir.y = this->movement.dir.y * invLength;
    this->movement.dir.z = this->movement.dir.z * invLength;

    this->movement.time = 0.0f;
    this->movement.freq = (CRandom::ufloat_(g_rndSeed) + 1.0f) * 0.0125f;
    this->movement.amplitude = (CRandom::ufloat_(g_rndSeed) + 1.0f) * 0.005f;
}

// VERIFY: d40a0168 manual
// OFFSET: 0x0079DFF0
void Particulate::SetTexture(const char* textureName) {
    if (this->texture) {
        HandleClose(reinterpret_cast<HOBJECT>(this->texture));
    }

    CStatus status;
    this->texture = TextureCreate(textureName, CGxTexFlags(GxTex_LinearMipNearest, 0, 0, 0, 0, 0, 1), &status, 0);
    SysMsgAdd(&status);
}

// VERIFY: 830c4e88 manual
// OFFSET: 0x0079BE50
C3Vector Particulate::ComputeMovement(float elapsed) {
    LiquidTypeRec* liquidType = g_liquidTypeDB.GetRecord(this->liquidType);

    if (liquidType->m_particleMovement == LIQUID_PARTICLE_MOVEMENT_SINK) {
        return C3Vector(0.0f, 0.0f, s_sinkSpeed * elapsed);
    }

    if (liquidType->m_particleMovement == LIQUID_PARTICLE_MOVEMENT_RISE) {
        return C3Vector(0.0f, 0.0f, s_riseSpeed * elapsed);
    }

    if (liquidType->m_particleMovement != LIQUID_PARTICLE_MOVEMENT_DEFAULT) {
        STORM_ASSERT(0 && "Unknown particle movement type!");
        return C3Vector(0.0f, 0.0f, 0.0f);
    }

    this->movement.time = elapsed + this->movement.time;
    float phase = this->movement.time * this->movement.freq;

    if (phase > 0.5f) {
        this->InitMovement();
        phase = 0.0f;
    }

    float amount = CMath::sin_(phase * TWO_PI) * this->movement.amplitude;
    return C3Vector(this->movement.dir.x * amount, this->movement.dir.y * amount, amount * this->movement.dir.z);
}

// VERIFY: 680e77ec manual
// OFFSET: 0x0079BF40
void Particulate::Update() {
    if (!this->enabled) {
        return;
    }

    float halfArea = this->spawnAreaSize * 0.5f;
    C3Vector delta(this->prevCameraPos.x - CWorldScene::s_activeWorldView.x, this->prevCameraPos.y - CWorldScene::s_activeWorldView.y, this->prevCameraPos.z - CWorldScene::s_activeWorldView.z);
    this->prevCameraPos = CWorldScene::s_activeWorldView;

    if (this->spawnAreaSize * this->spawnAreaSize < delta.SquaredMag()) {
        this->InitParticles(this->liquidType);
        delta.x = 0.0f;
        delta.y = 0.0f;
        delta.z = 0.0f;
    }

    C3Vector movement = this->ComputeMovement(FrameTime::s_tickTimeSec);
    float moveX = delta.x + movement.x;
    float moveY = movement.y + delta.y;
    float moveZ = movement.z + delta.z;

    for (uint32_t i = 0; i < this->maxParticles; i++) {
        C3Vector& position = this->particles[i].m_position;
        float x = position.x + moveX;
        position.x = x;
        float y = position.y + moveY;
        position.y = y;
        float z = position.z + moveZ;
        position.z = z;

        if (x > halfArea) {
            position.x = x - this->spawnAreaSize;
        } else if (-halfArea > x) {
            position.x = x + this->spawnAreaSize;
        }

        if (y > halfArea) {
            position.y = y - this->spawnAreaSize;
        } else if (-halfArea > y) {
            position.y = y + this->spawnAreaSize;
        }

        if (z > halfArea) {
            position.z = z - this->spawnAreaSize;
        } else if (-halfArea > z) {
            position.z = z + this->spawnAreaSize;
        }
    }
}

// VERIFY: 74f44f8f manual
// OFFSET: 0x0079CA70
void Particulate::Render() {
    if (!this->enabled) {
        return;
    }

    CGxTex* texture = TextureGetGxTex(this->texture, 0, nullptr);

    if (!texture) {
        return;
    }

    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPCT0), 2664);
    CGxVertexPCT0* vertices = reinterpret_cast<CGxVertexPCT0*>(g_theGxDevicePtr->BufLock(vertexBuf));
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), 3996);
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    C44Matrix view;
    GxXformView(view);
    C44Matrix identity;
    g_theGxDevicePtr->XformSetView(identity);
    LiquidTypeRec* rec = g_liquidTypeDB.GetRecord(this->liquidType);
    STORM_ASSERT(rec->m_particleTexSlots < PARTICLE_TEX_SLOTS_CNT);
    uint32_t vertexCount = 0;
    int32_t texSlot = 8;

    for (uint32_t i = 0; i < this->maxParticles; i++) {
        LiquidParticle& particle = this->particles[i];
        float viewX = particle.m_position.z * view.c0 + view.b0 * particle.m_position.y + view.a0 * particle.m_position.x;
        float depth = particle.m_position.z * view.c2 + view.b2 * particle.m_position.y + view.a2 * particle.m_position.x;

        if (depth > 0.0f && depth > viewX && -depth < viewX) {
            float viewY = particle.m_position.z * view.c1 + view.a1 * particle.m_position.x + view.b1 * particle.m_position.y;

            if (viewY < depth && viewY > -depth) {
                for (uint32_t j = 0; j < 4; j++) {
                    vertices->p.x = s_corners[j].x * particle.m_size + viewX;
                    vertices->p.y = s_corners[j].y * particle.m_size + viewY;
                    vertices->p.z = depth;
                    vertices->c = CImVector(COLOR_WHITE_BGRA);
                    vertices->tc = s_texCoords[texSlot][j];
                    vertices++;
                }

                indices[0] = vertexCount;
                indices[3] = vertexCount + 3;
                indices[1] = vertexCount + 1;
                indices[2] = vertexCount + 2;
                indices[4] = vertexCount + 2;
                indices[5] = vertexCount + 1;
                vertexCount += 4;
                indices += 6;

                if ((vertexCount & ~0x3) >= 2664) {
                    break;
                }
            }
        }

        texSlot = s_texSlots[rec->m_particleTexSlots][i & 7];
    }

    GxBufUnlock(indexBuf, 0);
    GxBufUnlock(vertexBuf, 0);
    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Fog, (rec->m_flags & LIQUID_TYPE_FLAG_PARTICLE_FOG) != 0);
    GxRsSet(GxRs_Texture0, texture);
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxPrimVertexPtr(vertexBuf, GxVBF_PCT);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = 6 * (vertexCount >> 2);
    batch.m_minIndex = 0;
    batch.m_maxIndex = vertexCount - 1;
    g_theGxDevicePtr->Draw(&batch, 1);
    g_theGxDevicePtr->RsPop();
    g_theGxDevicePtr->XformSetView(view);
}

enum WaterRippleLimits : uint32_t {
    NUM_PLAYER_RIPPLES = 32,
    NUM_RIPPLES = 128,
};

// STATIC: 0x00ADF7F4
static const char* s_rippleTextureNames[2] = {
    "XTextures\\splash\\splash.blp",
    "XTextures\\splash\\wake.blp"
};

// STATIC: 0x00A3FAC0
static float s_rippleFadeFraction[2] = { 0.4f, 0.4f };

// STATIC: 0x00ADFB58
static TSExplicitList<Water0Ripple, offsetof(Water0Ripple, m_link)> water0RippleList;

// STATIC: 0x00CDF7C0
static HTEXTURE s_rippleTextures[2];

// STATIC: 0x00CDFFDC
static int32_t s_ripplesInitialized;

// STATIC: 0x00CDFFE0
static TSFixedArray<Water0Ripple> s_ripplePool;

// STATIC: 0x00CDF7C8
uint32_t WaterRipple::s_nextUnitRipple;

// STATIC: 0x00CDF7CC
uint32_t WaterRipple::s_nextPlayerRipple;

// STATIC: 0x00CDFFD4
CGxShader* WaterRipple::s_vsWaterRipples;

// STATIC: 0x00CDFFD8
CGxShader* WaterRipple::s_psWaterRipples;

// INLINED
Water0Ripple::Water0Ripple() {
}

// VERIFY: 7160b523 manual
// OFFSET: 0x0079C110
Water0Ripple::~Water0Ripple() {
}

// VERIFY: 801d27b4 manual
// OFFSET: 0x0079D5E0
void CMap::RenderWaterRipples() {
    Water0Ripple* ripple = water0RippleList.Head();

    if (!ripple) {
        return;
    }

    uint32_t vertexCounts[2] = { 0, 0 };
    TSExplicitList<Water0Ripple, offsetof(Water0Ripple, m_bucketLink)> buckets[2];

    while (ripple) {
        Water0Ripple* next = water0RippleList.Next(ripple);

        if (ripple->m_endTime <= FrameTime::s_curTimeSec) {
            ripple->m_link.Unlink();
            ripple = next;
            continue;
        }

        ripple->m_size = ripple->m_growth * FrameTime::s_tickTimeSec + ripple->m_size;
        float tick = FrameTime::s_tickTimeSec;

        if (ripple->m_fadeIn != 0.0f) {
            float alpha = tick * ripple->m_fadeIn + ripple->m_alpha;
            ripple->m_alpha = alpha;

            if (alpha > ripple->m_maxAlpha) {
                tick = tick - (alpha - ripple->m_maxAlpha) / ripple->m_fadeIn;
                ripple->m_alpha = ripple->m_maxAlpha;
                ripple->m_fadeIn = 0.0f;
            }
        }

        if (ripple->m_fadeIn == 0.0f) {
            ripple->m_alpha = tick * ripple->m_fadeOut + ripple->m_alpha;
        }

        if (ripple->m_alpha <= 0.0f) {
            ripple->m_link.Unlink();
        } else {
            vertexCounts[ripple->m_type] += ripple->m_verts.Count();
            buckets[ripple->m_type].LinkToTail(ripple);
        }

        ripple = next;
    }

    if (!vertexCounts[Water0Ripple::SPLASH] && !vertexCounts[Water0Ripple::WAKE]) {
        return;
    }

    float polygonOffset = CWorldParam::cvar_footstepBias->m_floatValue * 0.0009765774f;

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Add);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_PolygonOffset, polygonOffset);

    C44Matrix world;
    world.d0 = -CWorldScene::s_activeWorldView.x;
    world.d1 = -CWorldScene::s_activeWorldView.y;
    world.d2 = -CWorldScene::s_activeWorldView.z;

    if (s_ripplesInitialized) {
        g_theGxDevicePtr->RsSet(GxRs_VertexShader, WaterRipple::s_vsWaterRipples);
        g_theGxDevicePtr->RsSet(GxRs_PixelShader, WaterRipple::s_psWaterRipples);

        CGxDevice* device = g_theGxDevicePtr;
        C44Matrix view;
        view = device->m_xforms[GxXform_View].m_mtx[device->m_xforms[GxXform_View].m_level];
        C44Matrix projection;
        GxXformProjNative(projection);

        C44Matrix worldViewProj = world * view * projection;
        g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 0, &worldViewProj.a0, 4);

        float pixelConstants[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 3, pixelConstants, 1);
    } else {
        g_theGxDevicePtr->XformPushAndSet(GxXform_World, world);
    }

    C44Matrix texMatrix;
    C44Matrix fadeMatrix;

    for (uint32_t type = 0; type < 2; type++) {
        uint32_t count = vertexCounts[type];

        if (!count) {
            continue;
        }

        CGxTex* gxTex = TextureGetGxTex(s_rippleTextures[type], 0, nullptr);

        if (!gxTex) {
            continue;
        }

        CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPCT0), count);
        CGxVertexPCT0* vertices = reinterpret_cast<CGxVertexPCT0*>(g_theGxDevicePtr->BufLock(vertexBuf));
        CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), count);
        uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
        uint16_t index = 0;

        for (Water0Ripple* bucketRipple = buckets[type].Head(); bucketRipple; bucketRipple = buckets[type].Next(bucketRipple)) {
            if (!bucketRipple->m_verts.Count()) {
                continue;
            }

            C44Matrix spin = C44Matrix::RotationAroundZ(bucketRipple->m_rotation);
            CAaBox box;
            box.b.x = bucketRipple->m_position.x - bucketRipple->m_size;
            box.b.y = bucketRipple->m_position.y - bucketRipple->m_size;
            box.b.z = bucketRipple->m_position.z - 1.0f;
            box.t.x = bucketRipple->m_size + bucketRipple->m_position.x;
            box.t.y = bucketRipple->m_size + bucketRipple->m_position.y;
            box.t.z = bucketRipple->m_position.z + 1.0f;
            ProjectTex2dMakeMatrices(texMatrix, fadeMatrix, box, &spin, 0.5f, 1);

            CImVector color;
            color.b = 0xFF;
            color.g = 0xFF;
            color.r = 0xFF;
            color.a = static_cast<uint8_t>(static_cast<int32_t>(bucketRipple->m_alpha * 255.0f));

            if (g_theGxDevicePtr->Caps().m_colorFormat == GxCF_rgba) {
                CImVector swapped = color;
                swapped.r = color.b;
                swapped.b = color.r;
                color = swapped;
            }

            for (uint32_t i = 0; i < bucketRipple->m_verts.Count(); i++) {
                const C3Vector& vert = bucketRipple->m_verts.m_data[i];
                vertices->p = vert;
                vertices->c = color;
                vertices->tc = C2Vector(vert * texMatrix);
                *indices++ = index++;
                vertices++;
            }
        }

        g_theGxDevicePtr->BufUnlock(indexBuf, 0);
        indexBuf->m_hasData = 1;
        g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
        vertexBuf->m_hasData = 1;

        if (index) {
            GxPrimVertexPtr(vertexBuf, GxVBF_PCT);
            g_theGxDevicePtr->PrimIndexPtr(indexBuf);
            g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);

            CGxBatch batch;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = 0;
            batch.m_count = index;
            batch.m_minIndex = 0;
            batch.m_maxIndex = index - 1;
            g_theGxDevicePtr->Draw(&batch, 1);
        }
    }

    g_theGxDevicePtr->RsPop();

    if (!s_ripplesInitialized) {
        GxXformPop(GxXform_World);
    }
}

// VERIFY: b22d4fe5 auto
// OFFSET: 0x0079E1A0
void WaterRipple::Initialize() {
    WaterRipple::s_nextPlayerRipple = 0;
    WaterRipple::s_nextUnitRipple = NUM_PLAYER_RIPPLES;

    CGxTexFlags flags;
    CStatus status;

    for (uint32_t i = 0; i < sizeof(s_rippleTextures) / sizeof(s_rippleTextures[0]); i++) {
        s_rippleTextures[i] = TextureCreate(s_rippleTextureNames[i], flags, &status, 1);
    }

    s_ripplePool.SetCount(NUM_RIPPLES);
    // 12213: "water0RippleList.Head()==__null"
    STORM_ASSERT(water0RippleList.Head() == nullptr);
    s_ripplesInitialized = 0;

    g_theGxDevicePtr->ShaderCreate(&WaterRipple::s_vsWaterRipples, GxSh_Vertex, "Shaders\\Vertex", "WaterRipples", 1);
    g_theGxDevicePtr->ShaderCreate(&WaterRipple::s_psWaterRipples, GxSh_Pixel, "Shaders\\Pixel", "WaterRipples", 1);

    if (WaterRipple::s_vsWaterRipples && WaterRipple::s_vsWaterRipples->Valid() && WaterRipple::s_psWaterRipples && WaterRipple::s_psWaterRipples->Valid()) {
        s_ripplesInitialized = 1;
    }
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

// VERIFY: c46ff70f manual
// OFFSET: 0x0079E460
void WaterRipple::Destroy() {
    Liquid::DestroyProceduralTextures();

    for (uint32_t i = 0; i < sizeof(s_rippleTextures) / sizeof(s_rippleTextures[0]); i++) {
        HandleClose(reinterpret_cast<HOBJECT>(s_rippleTextures[i]));
    }

    if (s_ripplePool.Count()) {
        s_ripplePool.Clear();
    }

    water0RippleList.Clear();

    if (WaterRipple::s_vsWaterRipples) {
        g_theGxDevicePtr->ShaderDestroy(WaterRipple::s_vsWaterRipples);
    }

    if (WaterRipple::s_psWaterRipples) {
        g_theGxDevicePtr->ShaderDestroy(WaterRipple::s_psWaterRipples);
    }
}

// VERIFY: 3fca29ac manual
// OFFSET: 0x0079CF40
void Water0Ripple::InitRipple(const C3Vector& pos, float rotation, float size, float alpha, float duration, float growth, int32_t type) {
    TYPE directional = static_cast<TYPE>(type != 0);
    this->m_type = directional;
    this->m_position = pos;
    this->m_rotation = rotation;
    this->m_size = size;
    float endSize = growth * duration + size;
    this->m_growth = (endSize - size) / duration;
    this->m_alpha = 0.0f;
    this->m_maxAlpha = alpha;
    this->m_fadeIn = alpha / (s_rippleFadeFraction[directional] * duration);
    this->m_fadeOut = -(alpha / ((1.0f - s_rippleFadeFraction[directional]) * duration));
    this->m_endTime = duration + FrameTime::s_curTimeSec;
    CAaBox box;
    box.b.x = pos.x - endSize;
    box.b.y = pos.y - endSize;
    box.b.z = pos.z - 1.0f;
    box.t.x = pos.x + endSize;
    box.t.y = endSize + pos.y;
    box.t.z = pos.z + 1.0f;
    this->m_verts.SetCount(0);
    World::TriData::ResetPools();
    World::TriData triData;

    if (!World::GetTris(box, &triData, WORLD_QUERY_LIQUID)) {
        return;
    }

    for (uint32_t i = 0; i < World::TriData::nBatches; i++) {
        const World::TriData::Batch& batch = World::TriData::GetBatch(i);
        const uint16_t* indices = batch.vertexIndices;
        uint32_t base = this->m_verts.Count();
        this->m_verts.SetCount(batch.faceCount + base + 2 * batch.faceCount);
        C3Vector* out = &this->m_verts.m_data[base];

        for (uint32_t j = 0; j < batch.faceCount; j++) {
            *out++ = batch.GetVertex(indices[0]) * *batch.matrix;
            *out++ = batch.GetVertex(indices[1]) * *batch.matrix;
            *out++ = batch.GetVertex(indices[2]) * *batch.matrix;
            indices += 3;
        }
    }
}

// VERIFY: f24850ef auto
// OFFSET: 0x0079D180
void WaterRipple::Create(const C3Vector& pos, float facing, float size, float alpha, float duration, float growth, int32_t type, int32_t player) {
    uint32_t index;

    if (player) {
        index = WaterRipple::s_nextPlayerRipple++;

        if (WaterRipple::s_nextPlayerRipple >= NUM_PLAYER_RIPPLES) {
            WaterRipple::s_nextPlayerRipple = 0;
        }
    } else {
        index = WaterRipple::s_nextUnitRipple++;

        if (WaterRipple::s_nextUnitRipple >= NUM_RIPPLES) {
            WaterRipple::s_nextUnitRipple = NUM_PLAYER_RIPPLES;
        }
    }

    Water0Ripple* ripple = &s_ripplePool.m_data[index];
    ripple->InitRipple(pos, -facing, size, alpha, duration, growth, type);
    water0RippleList.LinkToTail(ripple);
}
