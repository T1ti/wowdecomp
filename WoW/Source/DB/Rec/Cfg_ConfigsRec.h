#ifndef WOW_SOURCE_DB_REC_CFG_CONFIGSREC_H
#define WOW_SOURCE_DB_REC_CFG_CONFIGSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class Cfg_ConfigsRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_realmType;
    /* 0008 */ int32_t m_playerKillingAllowed;
    /* 000C */ int32_t m_roleplaying;
    /* 0010 */ int32_t m_generatedID;

    Cfg_ConfigsRec();
    ~Cfg_ConfigsRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 4;
    }

    static int32_t GetRowSize() {
        return 16;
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
