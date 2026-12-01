#ifndef WOW_SOURCE_DB_REC_FOOTSTEPTERRAINLOOKUPREC_H
#define WOW_SOURCE_DB_REC_FOOTSTEPTERRAINLOOKUPREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class FootstepTerrainLookupRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_CreatureFootstepID;
    /* 0008 */ int32_t m_TerrainSoundID;
    /* 000C */ int32_t m_SoundID;
    /* 0010 */ int32_t m_SoundIDSplash;

    FootstepTerrainLookupRec();
    ~FootstepTerrainLookupRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 5;
    }

    static int32_t GetRowSize() {
        return 20;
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
