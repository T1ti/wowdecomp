#ifndef WOW_SOURCE_DB_REC_CREATURESOUNDDATAREC_H
#define WOW_SOURCE_DB_REC_CREATURESOUNDDATAREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CRange.h"

class SFileImpl;

// Inferred name: custom attack sounds of a CreatureSoundData.dbc record.
constexpr int32_t NUM_CREATURE_SOUND_CUSTOM_ATTACKS = 4;

// Inferred name: fidget sounds of a CreatureSoundData.dbc record.
constexpr int32_t NUM_CREATURE_SOUND_FIDGETS = 5;

class CreatureSoundDataRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_soundExertionID;
    /* 0008 */ int32_t m_soundExertionCriticalID;
    /* 000C */ int32_t m_soundInjuryID;
    /* 0010 */ int32_t m_soundInjuryCriticalID;
    /* 0014 */ int32_t m_soundInjuryCrushingBlowID;
    /* 0018 */ int32_t m_soundDeathID;
    /* 001C */ int32_t m_soundStunID;
    /* 0020 */ int32_t m_soundStandID;
    /* 0024 */ int32_t m_soundFootstepID;
    /* 0028 */ int32_t m_soundAggroID;
    /* 002C */ int32_t m_soundWingFlapID;
    /* 0030 */ int32_t m_soundWingGlideID;
    /* 0034 */ int32_t m_soundAlertID;
    /* 0038 */ int32_t m_soundFidget [NUM_CREATURE_SOUND_FIDGETS];
    /* 004C */ int32_t m_customAttack [NUM_CREATURE_SOUND_CUSTOM_ATTACKS];
    /* 005C */ int32_t m_NPCSoundID;
    /* 0060 */ int32_t m_loopSoundID;
    /* 0064 */ int32_t m_creatureImpactType;
    /* 0068 */ int32_t m_soundJumpStartID;
    /* 006C */ int32_t m_soundJumpEndID;
    /* 0070 */ int32_t m_soundPetAttackID;
    /* 0074 */ int32_t m_soundPetOrderID;
    /* 0078 */ int32_t m_soundPetDismissID;
    /* 007C */ CRange m_fidgetDelaySeconds;
    /* 0084 */ int32_t m_birthSoundID;
    /* 0088 */ int32_t m_spellCastDirectedSoundID;
    /* 008C */ int32_t m_submergeSoundID;
    /* 0090 */ int32_t m_submergedSoundID;
    /* 0094 */ int32_t m_creatureSoundDataIdpet;

    CreatureSoundDataRec();
    ~CreatureSoundDataRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 38;
    }

    static int32_t GetRowSize() {
        return 152;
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
