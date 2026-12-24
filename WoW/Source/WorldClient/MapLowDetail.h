#ifndef WOW_SOURCE_WORLDCLIENT_MAPLOWDETAIL_H
#define WOW_SOURCE_WORLDCLIENT_MAPLOWDETAIL_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2iVector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Common/MapDefs.h"

class CMapObjDef;
struct SMMapObjDef;

class CMapAreaLow {
    public:
    enum FLAGS : uint32_t {
        NONE = 0x0,
        // Never set in this client; when set, the shared full-grid index buffer is not used.
        UNKNOWN_1 = 0x1,
    };

    /* 0000 */ uint32_t objectIndex;
    /* 0004 */ CAaBox bbox;
    /* 001C */ CAaSphere sphere;
    /* 002C */ C3Vector topLeft;
    /* 0038 */ C2iVector index;
    /* 0040 */ uint32_t indexCount;
    /* 0044 */ const int16_t* heights;
    /* 0048 */ const uint16_t* holes;
    /* 004C */ TSLink<CMapAreaLow> horizonLink;
    /* 0054 */ FVBBList::Block* block;
    /* 0058 */ uint32_t flags;

    CMapAreaLow();
};

class CMapAreaLowHeap {
    public:
    /* 0000 */ uint32_t m_heapId;

    void Delete(CMapAreaLow* areaLow);
};

class CMapLowDetail {
    private:
    /* 0000 */ char* m_data;
    /* 0004 */ char* m_mapObjNames;
    /* 0008 */ const uint32_t* m_mapObjNameOffsets;
    /* 000C */ SMMapObjDef* m_mapObjDefs;
    /* 0010 */ uint32_t m_mapObjDefCount;
    /* 0014 */ const uint32_t* m_areaOffsets;
    /* 0018 */ CMapAreaLow* m_areaTable [MAP_AREA_COUNT];
    /* 4018 */ TSGrowableArray<CMapObjDef*> m_mapObjDefList;

    public:
    CMapLowDetail();
#if defined(WOWDECOMP_ASSERTIONS)
    ~CMapLowDetail();
#endif
    void CullHorizonAreas(const C3Vector* pos);
    void Load(const char* mapPath, const char* mapName);
    void Purge();
    void Unload();
#ifdef WOWDECOMP_TOOL_FEATURES
    // The horizon's terrain height near a place, on any tile of the map. False where the .wdl has none.
    bool GetHeight(const C3Vector& position, float& height) const;
#endif
};

#endif
