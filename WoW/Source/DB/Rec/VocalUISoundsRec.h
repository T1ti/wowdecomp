#ifndef WOW_SOURCE_DB_REC_VOCALUISOUNDSREC_H
#define WOW_SOURCE_DB_REC_VOCALUISOUNDSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;
enum VOCALUISOUNDS : int32_t;

class VocalUISoundsRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ VOCALUISOUNDS m_vocalUienum;
    /* 0008 */ int32_t m_raceID;
    /* 000C */ int32_t m_normalSoundID [2];
    /* 0014 */ int32_t m_pissedSoundID [2];

    VocalUISoundsRec();
    ~VocalUISoundsRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 7;
    }

    static int32_t GetRowSize() {
        return 28;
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
