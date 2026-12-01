#ifndef WOW_SOURCE_DB_REC_SOUNDPROVIDERPREFERENCESREC_H
#define WOW_SOURCE_DB_REC_SOUNDPROVIDERPREFERENCESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/SoundInterface/Types.h"

class SFileImpl;

class SoundProviderPreferencesRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ const char* m_Description;
    /* 0008 */ int32_t m_flags;
    /* 000C */ SNDROOMTYPE m_EAXEnvironmentSelection;
    /* 0010 */ float m_EAXDecayTime;
    /* 0014 */ float m_EAX2EnvironmentSize;
    /* 0018 */ float m_EAX2EnvironmentDiffusion;
    /* 001C */ int32_t m_EAX2Room;
    /* 0020 */ int32_t m_EAX2RoomHF;
    /* 0024 */ float m_EAX2DecayHFRatio;
    /* 0028 */ int32_t m_EAX2Reflections;
    /* 002C */ float m_EAX2ReflectionsDelay;
    /* 0030 */ int32_t m_EAX2Reverb;
    /* 0034 */ float m_EAX2ReverbDelay;
    /* 0038 */ float m_EAX2RoomRolloff;
    /* 003C */ float m_EAX2AirAbsorption;
    /* 0040 */ int32_t m_EAX3RoomLF;
    /* 0044 */ float m_EAX3DecayLFRatio;
    /* 0048 */ float m_EAX3EchoTime;
    /* 004C */ float m_EAX3EchoDepth;
    /* 0050 */ float m_EAX3ModulationTime;
    /* 0054 */ float m_EAX3ModulationDepth;
    /* 0058 */ float m_EAX3HFReference;
    /* 005C */ float m_EAX3LFReference;

    SoundProviderPreferencesRec();
    ~SoundProviderPreferencesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 24;
    }

    static int32_t GetRowSize() {
        return 96;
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
