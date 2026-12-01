#include "WoW/Source/DB/Rec/ObjectEffectPackageElemRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ObjectEffectPackageElemRec::ObjectEffectPackageElemRec() {
}

ObjectEffectPackageElemRec::~ObjectEffectPackageElemRec() {
}

// VERIFY: 6739603e auto
// OFFSET: 0x008BD7D0
const char* ObjectEffectPackageElemRec::GetFilename() {
    return "DBFilesClient\\ObjectEffectPackageElem.dbc";
}

bool ObjectEffectPackageElemRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_objectEffectPackageID)
        | !SFileReadTyped(file, &this->m_objectEffectGroupID)
        | !SFileReadTyped(file, &this->m_stateType)) {
        return false;
    }

    return true;
}
