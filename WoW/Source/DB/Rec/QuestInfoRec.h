#ifndef WOW_SOURCE_DB_REC_QUESTINFOREC_H
#define WOW_SOURCE_DB_REC_QUESTINFOREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class QuestInfoRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_infoName;

    QuestInfoRec();
    ~QuestInfoRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 18;
    }

    static int32_t GetRowSize() {
        return 72;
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
