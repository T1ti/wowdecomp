#include "WoW/Source/DB/Rec/SpellEffectCameraShakesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellEffectCameraShakesRec::SpellEffectCameraShakesRec() {
}

SpellEffectCameraShakesRec::~SpellEffectCameraShakesRec() {
}

// VERIFY: 722bd6dc auto
// OFFSET: 0x008B7D90
const char* SpellEffectCameraShakesRec::GetFilename() {
    return "DBFilesClient\\SpellEffectCameraShakes.dbc";
}

// VERIFY: 3a2078f5 auto
// OFFSET: 0x008BA750
bool SpellEffectCameraShakesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_CameraShake)) {
        return false;
    }

    return true;
}
