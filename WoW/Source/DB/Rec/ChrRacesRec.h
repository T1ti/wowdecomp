#ifndef WOW_SOURCE_DB_REC_CHRRACESREC_H
#define WOW_SOURCE_DB_REC_CHRRACESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class ChrRacesRec {
    public:
    enum RACE_FLAGS : int32_t {
        NON_PLAYABLE = 0x1, // NPCOnly
        BARE_FEET = 0x2, // DoNotComponentFeet
        CAN_MOUNT = 0x4, // CanMount
        HAS_BALD = 0x8, // HasBald
    };

    /* 0000 */ int32_t m_ID;
    /* 0004 */ RACE_FLAGS m_flags;
    /* 0008 */ int32_t m_factionID;
    /* 000C */ int32_t m_explorationSoundID;
    /* 0010 */ int32_t m_MaleDisplayId;
    /* 0014 */ int32_t m_FemaleDisplayId;
    /* 0018 */ const char* m_ClientPrefix; // max 230 bytes with the longest head model's ItemDisplayInfo modelName: strcpy into a 260-byte path
    /* 001C */ int32_t m_BaseLanguage;
    /* 0020 */ int32_t m_creatureType;
    /* 0024 */ int32_t m_ResSicknessSpellID;
    /* 0028 */ int32_t m_SplashSoundID;
    /* 002C */ const char* m_clientFileString;
    /* 0030 */ int32_t m_cinematicSequenceID;
    /* 0034 */ int32_t m_alliance;
    /* 0038 */ const char* m_name_lang;
    /* 003C */ const char* m_nameFemale;
    /* 0040 */ const char* m_nameMale;
    /* 0044 */ const char* m_facialHairCustomization [2];
    /* 004C */ const char* m_hairCustomization;
    /* 0050 */ int32_t m_requiredExpansion;

    ChrRacesRec();
    ~ChrRacesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 69;
    }

    static int32_t GetRowSize() {
        return 276;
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
