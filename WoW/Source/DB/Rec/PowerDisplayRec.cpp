#include "WoW/Source/DB/Rec/PowerDisplayRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

PowerDisplayRec::PowerDisplayRec() {
}

PowerDisplayRec::~PowerDisplayRec() {
}

// VERIFY: ba658dad auto
// OFFSET: 0x008B50E0
const char* PowerDisplayRec::GetFilename() {
    return "DBFilesClient\\PowerDisplay.dbc";
}

// VERIFY: 14710959 manual
// OFFSET: 0x008B50F0
bool PowerDisplayRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempglobalStringBaseTagIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_actualType)
        | !SFileReadTyped(file, &tempglobalStringBaseTagIndices[0])
        | !SFileReadTyped(file, &this->m_red)
        | !SFileReadTyped(file, &this->m_green)
        | !SFileReadTyped(file, &this->m_blue)) {
        return false;
    }

    if (stringBuffer) {
        this->m_globalStringBaseTag = &stringBuffer[tempglobalStringBaseTagIndices[0]];
    } else {
        this->m_globalStringBaseTag = "";
    }

    return true;
}
