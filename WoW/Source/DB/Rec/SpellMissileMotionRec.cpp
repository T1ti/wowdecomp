#include "WoW/Source/DB/Rec/SpellMissileMotionRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellMissileMotionRec::SpellMissileMotionRec() {
}

SpellMissileMotionRec::~SpellMissileMotionRec() {
}

// VERIFY: 1146fd6c auto
// OFFSET: 0x008B84F0
const char* SpellMissileMotionRec::GetFilename() {
    return "DBFilesClient\\SpellMissileMotion.dbc";
}

// VERIFY: 957e3870 auto
// OFFSET: 0x008B8500
bool SpellMissileMotionRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];
    uint32_t tempscriptBodyIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &tempscriptBodyIndices[0])
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_missileCount)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
        this->m_scriptBody = &stringBuffer[tempscriptBodyIndices[0]];
    } else {
        this->m_name = "";
        this->m_scriptBody = "";
    }

    return true;
}
