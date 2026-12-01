#ifndef WOW_SOURCE_DB_REC_EMOTESTEXTSOUNDREC_H
#define WOW_SOURCE_DB_REC_EMOTESTEXTSOUNDREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class EmotesTextSoundRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_emotesTextID;
    /* 0008 */ int32_t m_raceID;
    /* 000C */ int32_t m_sexID;
    /* 0010 */ int32_t m_soundID;

    EmotesTextSoundRec();
    ~EmotesTextSoundRec();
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
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
