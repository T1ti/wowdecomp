#ifndef WOW_SOURCE_DB_REC_NPCSOUNDSREC_H
#define WOW_SOURCE_DB_REC_NPCSOUNDSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Object/ObjectClient/Types.h"

class SFileImpl;

class NPCSoundsRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_SoundID [NPCSOUNDS::NUM_NPCSOUNDS];

    NPCSoundsRec();
    ~NPCSoundsRec();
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
