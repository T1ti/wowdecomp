#ifndef WOW_SOURCE_WORLDCLIENT_MAPENTITY_H
#define WOW_SOURCE_WORLDCLIENT_MAPENTITY_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/cpriorityq.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/MapLoad.h"

struct MINIMAPQUADINFO;
class CMapObjDef;
namespace World { struct LiquidQueryResult; }

class FogQ {
    public:
    /* 0000 */ float dist;
    /* 0004 */ uint32_t subscript;
};

class FogQueue : public CPriorityQ<FogQ, FogQ> {
    public:
    FogQueue(const uint32_t* params);
    FogQ Pop();
    void Push(float distance, uint32_t fogIndex);
};

class WMOAreaTableRec;

struct CMapEntity : public CMapStaticEntity {
    ~CMapEntity() override;
    void Tick();
    /* 0090 */ int32_t (*m_func)(void*, uint32_t, uint64_t, uintptr_t);
    /* 0094 */ void* funcParam;
    /* 0098 */ uint64_t funcParam64;
    /* 00A0 */ uintptr_t funcParam32;
    /* 00A4 */ uint32_t splitBodyBone; // CWorldScene::CullModelSplitBody bone (the unit torso key bone)
    /* 00A8 */ C3Vector unused_00A8;
    /* 00B4 */ uint32_t unused_00B4;
    /* 00B8 */ int32_t groundType;
    /* 00BC */ uint16_t liquidType;
    /* 00BE */ uint16_t unused_00BE;
    /* 00C0 */ CImVector targetAmbientColor;
    /* 00C4 */ float targetDiffuseLightScale;
    /* 00C8 */ TSLink<CMapEntity> sortEntryLink;

    static int32_t QueryCameraFog(SMOFog* fog, CMapObjDef** mapObjDef, uint8_t* found, TSGrowableArray<uint32_t>** groups, float* distance);

    virtual bool QueryInteriorLighting(CMapObjDef* mapObjDef, int32_t groupNum, uint16_t* faceIndex, C3Vector* pos);

    CMapEntity();
    int32_t QueryInterior();
    int32_t QueryMapObjZoneName(const char** zoneName);
    int32_t QueryMapObjSubzoneName(const char** subzoneName, int32_t* areaId);
    bool QueryMapObjAreaTable(WMOAreaTableRec** groupRec, WMOAreaTableRec** rootRec, int32_t* wmoGroupId);
    bool QueryMapObjIDs(int32_t* wmoId, int32_t* wmoHash, int32_t* groupNum);
    int32_t QueryMapObjFileName(const char** fileName);
    bool QueryMapObjMinimap(CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint8_t indoorArea);
    bool QueryMapObjMatrix(C44Matrix* mtx, C44Matrix* invMtx);
    void QueryLiquidSounds(TSGrowableArray<World::LiquidQueryResult>& results, uint32_t* distance);
    bool UpdateMapObjLiquid();
};

// Cleared by CWorldScene while it walks the entity lists; CMap::UpdateEntity asserts it (inferred).
extern int32_t s_entityCanLink;

#endif
