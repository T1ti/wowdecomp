#ifndef WOW_SOURCE_DB_REC_SOUNDSAMPLEPREFERENCESREC_H
#define WOW_SOURCE_DB_REC_SOUNDSAMPLEPREFERENCESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class SoundSamplePreferencesRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_field0603592001;
    /* 0008 */ int32_t m_field0603592002;
    /* 000C */ int32_t m_EAX2SampleRoom;
    /* 0010 */ int32_t m_field0603592004;
    /* 0014 */ int32_t m_field0603592005;
    /* 0018 */ float m_field0603592006;
    /* 001C */ int32_t m_field0603592007;
    /* 0020 */ float m_EAX2SampleOcclusionLFRatio;
    /* 0024 */ float m_EAX2SampleOcclusionRoomRatio;
    /* 0028 */ int32_t m_field0603592010;
    /* 002C */ float m_EAX1EffectLevel;
    /* 0030 */ int32_t m_field0603592012;
    /* 0034 */ float m_field0603592013;
    /* 0038 */ float m_EAX3SampleExclusion;
    /* 003C */ float m_field0603592015;
    /* 0040 */ int32_t m_field0603592016;

    SoundSamplePreferencesRec();
    ~SoundSamplePreferencesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 17;
    }

    static int32_t GetRowSize() {
        return 68;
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
