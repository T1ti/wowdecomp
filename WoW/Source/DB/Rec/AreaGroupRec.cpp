#include "WoW/Source/DB/Rec/AreaGroupRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

AreaGroupRec::AreaGroupRec() {
}

AreaGroupRec::~AreaGroupRec() {
}

// VERIFY: 3a4fb022 auto
// OFFSET: 0x008A9520
const char* AreaGroupRec::GetFilename() {
    return "DBFilesClient\\AreaGroup.dbc";
}

// VERIFY: 9a2fa7da manual
// OFFSET: 0x008A9530
bool AreaGroupRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_areaID)
        | !SFileReadTyped(file, &this->m_nextAreaID)) {
        return false;
    }

    return true;
}
