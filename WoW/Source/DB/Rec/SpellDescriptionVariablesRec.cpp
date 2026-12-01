#include "WoW/Source/DB/Rec/SpellDescriptionVariablesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellDescriptionVariablesRec::SpellDescriptionVariablesRec() {
}

SpellDescriptionVariablesRec::~SpellDescriptionVariablesRec() {
}

// VERIFY: 4635fe8b auto
// OFFSET: 0x008B7A60
const char* SpellDescriptionVariablesRec::GetFilename() {
    return "DBFilesClient\\SpellDescriptionVariables.dbc";
}

bool SpellDescriptionVariablesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempvariablesIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempvariablesIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_variables = &stringBuffer[tempvariablesIndices[0]];
    } else {
        this->m_variables = "";
    }

    return true;
}
