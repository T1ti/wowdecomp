#ifndef WOW_SOURCE_DB_REC_OBJECTEFFECTPACKAGEELEMREC_H
#define WOW_SOURCE_DB_REC_OBJECTEFFECTPACKAGEELEMREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class ObjectEffectPackageElemRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_objectEffectPackageID;
    /* 0008 */ int32_t m_objectEffectGroupID;
    /* 000C */ int32_t m_stateType; // ENUM OBJECT_EFFECT_STATE

    ObjectEffectPackageElemRec();
    ~ObjectEffectPackageElemRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 4;
    }

    static int32_t GetRowSize() {
        return 16;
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
