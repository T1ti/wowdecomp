#include "WoW/Source/DB/Rec/AnimationDataRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

AnimationDataRec::AnimationDataRec() {
}

AnimationDataRec::~AnimationDataRec() {
}

// VERIFY: f23fb774 auto
// OFFSET: 0x008A93D0
const char* AnimationDataRec::GetFilename() {
    return "DBFilesClient\\AnimationData.dbc";
}

// VERIFY: 2ead5348 manual
// OFFSET: 0x008A93E0
bool AnimationDataRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_weaponflags)
        | !SFileReadTyped(file, &this->m_bodyflags)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_fallback)
        | !SFileReadTyped(file, &this->m_behaviorID)
        | !SFileReadTyped(file, &this->m_behaviorTier)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
