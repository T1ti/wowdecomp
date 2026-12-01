#include "WoW/Source/DB/Rec/ObjectEffectPackageRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ObjectEffectPackageRec::ObjectEffectPackageRec() {
}

ObjectEffectPackageRec::~ObjectEffectPackageRec() {
}

// VERIFY: d1dd9b1d auto
// OFFSET: 0x008BD7C0
const char* ObjectEffectPackageRec::GetFilename() {
    return "DBFilesClient\\ObjectEffectPackage.dbc";
}

bool ObjectEffectPackageRec::Read(SFileImpl* file, const char* stringBuffer) {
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
