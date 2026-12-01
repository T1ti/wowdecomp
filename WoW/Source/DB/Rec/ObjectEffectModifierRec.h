#ifndef WOW_SOURCE_DB_REC_OBJECTEFFECTMODIFIERREC_H
#define WOW_SOURCE_DB_REC_OBJECTEFFECTMODIFIERREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class ObjectEffectModifierRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_inputType; // CObjectEffectModifier::INPUT_TYPE
    /* 0008 */ int32_t m_mapType; // CObjectEffectModifier::MAP_TYPE
    /* 000C */ int32_t m_outputType; // CObjectEffectModifier::OUTPUT_TYPE
    /* 0010 */ float m_param [4];

    ObjectEffectModifierRec();
    ~ObjectEffectModifierRec();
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
