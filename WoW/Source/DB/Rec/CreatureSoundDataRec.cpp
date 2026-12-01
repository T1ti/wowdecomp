#include "WoW/Source/DB/Rec/CreatureSoundDataRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CreatureSoundDataRec::CreatureSoundDataRec() {
}

CreatureSoundDataRec::~CreatureSoundDataRec() {
}

// VERIFY: 762752b4 auto
// OFFSET: 0x008ADBB0
const char* CreatureSoundDataRec::GetFilename() {
    return "DBFilesClient\\CreatureSoundData.dbc";
}

// VERIFY: cce59143 auto
// OFFSET: 0x008ADBC0
bool CreatureSoundDataRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_soundExertionID)
        | !SFileReadTyped(file, &this->m_soundExertionCriticalID)
        | !SFileReadTyped(file, &this->m_soundInjuryID)
        | !SFileReadTyped(file, &this->m_soundInjuryCriticalID)
        | !SFileReadTyped(file, &this->m_soundInjuryCrushingBlowID)
        | !SFileReadTyped(file, &this->m_soundDeathID)
        | !SFileReadTyped(file, &this->m_soundStunID)
        | !SFileReadTyped(file, &this->m_soundStandID)
        | !SFileReadTyped(file, &this->m_soundFootstepID)
        | !SFileReadTyped(file, &this->m_soundAggroID)
        | !SFileReadTyped(file, &this->m_soundWingFlapID)
        | !SFileReadTyped(file, &this->m_soundWingGlideID)
        | !SFileReadTyped(file, &this->m_soundAlertID)
        | !SFileReadTyped(file, &this->m_soundFidget)
        | !SFileReadTyped(file, &this->m_customAttack)
        | !SFileReadTyped(file, &this->m_npcsoundID)
        | !SFileReadTyped(file, &this->m_loopSoundID)
        | !SFileReadTyped(file, &this->m_creatureImpactType)
        | !SFileReadTyped(file, &this->m_soundJumpStartID)
        | !SFileReadTyped(file, &this->m_soundJumpEndID)
        | !SFileReadTyped(file, &this->m_soundPetAttackID)
        | !SFileReadTyped(file, &this->m_soundPetOrderID)
        | !SFileReadTyped(file, &this->m_soundPetDismissID)
        | !SFileReadTyped(file, &this->m_fidgetDelaySeconds.l)
        | !SFileReadTyped(file, &this->m_fidgetDelaySeconds.h)
        | !SFileReadTyped(file, &this->m_birthSoundID)
        | !SFileReadTyped(file, &this->m_spellCastDirectedSoundID)
        | !SFileReadTyped(file, &this->m_submergeSoundID)
        | !SFileReadTyped(file, &this->m_submergedSoundID)
        | !SFileReadTyped(file, &this->m_creatureSoundDataIdpet)) {
        return false;
    }

    return true;
}
