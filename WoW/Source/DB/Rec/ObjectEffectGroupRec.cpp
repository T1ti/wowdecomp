#include "WoW/Source/DB/Rec/ObjectEffectGroupRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ObjectEffectGroupRec::ObjectEffectGroupRec() {
}

ObjectEffectGroupRec::~ObjectEffectGroupRec() {
}

// VERIFY: 2bce8cb4 auto
// OFFSET: 0x008BD6F0
const char* ObjectEffectGroupRec::GetFilename() {
    return "DBFilesClient\\ObjectEffectGroup.dbc";
}

bool ObjectEffectGroupRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
