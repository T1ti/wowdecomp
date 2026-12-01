#ifndef WOW_SOURCE_DB_REC_LIGHTREC_H
#define WOW_SOURCE_DB_REC_LIGHTREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CRange.h"

class SFileImpl;

// Inferred name: LightParams entries of a Light.dbc record.
constexpr int32_t NUM_LIGHT_PARAMS = 8;

// Light.dbc record IDs the client selects directly. The table has no name
// column; record 1 is the continent 0 light at the origin, used as the fallback
// when no default light is found (inferred name).
enum LIGHT_ID : int32_t {
    LIGHT_ID_DEFAULT = 1,
};

class LightRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_continentID;
    /* 0008 */ float m_gameCoords [3];
    /* 0014 */ CRange m_gameFalloff;
    /* 001C */ int32_t m_lightParamsID [NUM_LIGHT_PARAMS];

    LightRec();
    ~LightRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 15;
    }

    static int32_t GetRowSize() {
        return 60;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
