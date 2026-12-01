#ifndef WOW_SOURCE_DB_REC_TERRAINTYPEREC_H
#define WOW_SOURCE_DB_REC_TERRAINTYPEREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// TerrainType.dbc flags tested by the client.
enum TERRAIN_TYPE_FLAGS : int32_t {
    TERRAIN_TYPE_FLAG_NONE = 0x0,
    // CMap::NewFootprint only places footprints on terrain types with this flag.
    TERRAIN_TYPE_FLAG_FOOTPRINTS = 0x1,
};

class TerrainTypeRec {
    public:
    /* 0000 */ int32_t m_terrainID;
    /* 0004 */ const char* m_terrainDesc;
    /* 0008 */ int32_t m_footstepSprayRun;
    /* 000C */ int32_t m_footstepSprayWalk;
    /* 0010 */ int32_t m_soundID;
    /* 0014 */ int32_t m_flags; // TERRAIN_TYPE_FLAGS
    /* 0018 */ int32_t m_generatedID;

    TerrainTypeRec();
    ~TerrainTypeRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 6;
    }

    static int32_t GetRowSize() {
        return 24;
    }

    static bool NeedIDAssigned() {
        return true;
    }

    int32_t GetID() const {
        return this->m_generatedID;
    }

    void SetID(int32_t id) {
        this->m_generatedID = id;
    }
};

#endif
