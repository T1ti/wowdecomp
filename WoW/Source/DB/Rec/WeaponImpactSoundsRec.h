#ifndef WOW_SOURCE_DB_REC_WEAPONIMPACTSOUNDSREC_H
#define WOW_SOURCE_DB_REC_WEAPONIMPACTSOUNDSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/SoundInterface/Types.h"

class SFileImpl;

// Inferred name: impact sounds of a WeaponImpactSounds.dbc record.
constexpr int32_t NUM_WEAPON_IMPACT_SOUNDS = 10;

class WeaponImpactSoundsRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_WeaponSubClassID;
    /* 0008 */ PARRYMATERIALS m_ParrySoundType;
    /* 000C */ int32_t m_impactSoundID [NUM_WEAPON_IMPACT_SOUNDS];
    /* 0034 */ int32_t m_critImpactSoundID [NUM_WEAPON_IMPACT_SOUNDS];

    WeaponImpactSoundsRec();
    ~WeaponImpactSoundsRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 23;
    }

    static int32_t GetRowSize() {
        return 92;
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
