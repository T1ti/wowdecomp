#ifndef WOW_SOURCE_DB_REC_SPELLVISUALKITMODELATTACHREC_H
#define WOW_SOURCE_DB_REC_SPELLVISUALKITMODELATTACHREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class SpellVisualKitModelAttachRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_parentSpellVisualKitID;
    /* 0008 */ int32_t m_spellVisualEffectNameID;
    /* 000C */ int32_t m_attachmentID;
    /* 0010 */ float m_offset [3];
    /* 001C */ float m_yaw;
    /* 0020 */ float m_pitch;
    /* 0024 */ float m_roll;

    SpellVisualKitModelAttachRec();
    ~SpellVisualKitModelAttachRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 10;
    }

    static int32_t GetRowSize() {
        return 40;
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
