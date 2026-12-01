#ifndef WOW_SOURCE_DB_REC_SOUNDAMBIENCEREC_H
#define WOW_SOURCE_DB_REC_SOUNDAMBIENCEREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/SoundInterface/Types.h"

class SFileImpl;

class SoundAmbienceRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_ambienceID [NUM_AMBIENCES];

    SoundAmbienceRec();
    ~SoundAmbienceRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 3;
    }

    static int32_t GetRowSize() {
        return 12;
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
