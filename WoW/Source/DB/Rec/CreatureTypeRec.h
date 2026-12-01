#ifndef WOW_SOURCE_DB_REC_CREATURETYPEREC_H
#define WOW_SOURCE_DB_REC_CREATURETYPEREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// CreatureType.dbc flags tested by the client.
enum CREATURE_TYPE_REC_FLAGS : int32_t {
    CREATURE_TYPE_REC_FLAG_NONE          = 0x00000000,
    // Skipped by nearest/directional target selection.
    CREATURE_TYPE_REC_FLAG_NO_TAB_TARGET = 0x00000001,
};

class CreatureTypeRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ const char* m_name_lang;
    /* 0008 */ CREATURE_TYPE_REC_FLAGS m_flags;

    CreatureTypeRec();
    ~CreatureTypeRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 19;
    }

    static int32_t GetRowSize() {
        return 76;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_ID;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
