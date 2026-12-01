#include "WoW/Source/DB/Rec/ObjectEffectModifierRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ObjectEffectModifierRec::ObjectEffectModifierRec() {
}

ObjectEffectModifierRec::~ObjectEffectModifierRec() {
}

// VERIFY: 191fc968 auto
// OFFSET: 0x008BD700
const char* ObjectEffectModifierRec::GetFilename() {
    return "DBFilesClient\\ObjectEffectModifier.dbc";
}

// VERIFY: 0b5f1b1d manual
// OFFSET: 0x008BD710
bool ObjectEffectModifierRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_inputType)
        | !SFileReadTyped(file, &this->m_mapType)
        | !SFileReadTyped(file, &this->m_outputType)
        | !SFileReadTyped(file, &this->m_param)) {
        return false;
    }

    return true;
}
