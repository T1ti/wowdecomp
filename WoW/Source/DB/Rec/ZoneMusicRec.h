#ifndef WOW_SOURCE_DB_REC_ZONEMUSICREC_H
#define WOW_SOURCE_DB_REC_ZONEMUSICREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/SoundInterface/Types.h"

class SFileImpl;

class ZoneMusicRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_setName;
    /* 0008 */ int32_t m_silenceIntervalMin [NUM_AMBIENCES];
    /* 0010 */ int32_t m_silenceIntervalMax [NUM_AMBIENCES];
    /* 0018 */ int32_t m_sounds [NUM_AMBIENCES];

    ZoneMusicRec();
    ~ZoneMusicRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 8;
    }

    static int32_t GetRowSize() {
        return 32;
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
