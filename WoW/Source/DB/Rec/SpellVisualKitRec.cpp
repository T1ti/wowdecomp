#include "WoW/Source/DB/Rec/SpellVisualKitRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellVisualKitRec::SpellVisualKitRec() {
}

SpellVisualKitRec::~SpellVisualKitRec() {
}

// VERIFY: ce41987d auto
// OFFSET: 0x008B9110
const char* SpellVisualKitRec::GetFilename() {
    return "DBFilesClient\\SpellVisualKit.dbc";
}

// VERIFY: 78045f5c auto
// OFFSET: 0x008B9120
bool SpellVisualKitRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_startAnimID)
        | !SFileReadTyped(file, &this->m_animID)
        | !SFileReadTyped(file, &this->m_headEffect)
        | !SFileReadTyped(file, &this->m_chestEffect)
        | !SFileReadTyped(file, &this->m_baseEffect)
        | !SFileReadTyped(file, &this->m_leftHandEffect)
        | !SFileReadTyped(file, &this->m_rightHandEffect)
        | !SFileReadTyped(file, &this->m_breathEffect)
        | !SFileReadTyped(file, &this->m_leftWeaponEffect)
        | !SFileReadTyped(file, &this->m_rightWeaponEffect)
        | !SFileReadTyped(file, &this->m_specialEffect)
        | !SFileReadTyped(file, &this->m_worldEffect)
        | !SFileReadTyped(file, &this->m_soundID)
        | !SFileReadTyped(file, &this->m_shakeID)
        | !SFileReadTyped(file, &this->m_charProc)
        | !SFileReadTyped(file, &this->m_charParamZero)
        | !SFileReadTyped(file, &this->m_charParamOne)
        | !SFileReadTyped(file, &this->m_charParamTwo)
        | !SFileReadTyped(file, &this->m_charParamThree)
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    return true;
}
