#include "WoW/Source/DB/Rec/SpellMechanicRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

SpellMechanicRec::SpellMechanicRec() {
}

SpellMechanicRec::~SpellMechanicRec() {
}

// VERIFY: 065e6e06 auto
// OFFSET: 0x008B82F0
const char* SpellMechanicRec::GetFilename() {
    return "DBFilesClient\\SpellMechanic.dbc";
}

bool SpellMechanicRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempstateName_langIndices[16];
    uint32_t tempstateName_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempstateName_langIndices[0])
        | !SFileReadTyped(file, &tempstateName_langIndices[1])
        | !SFileReadTyped(file, &tempstateName_langIndices[2])
        | !SFileReadTyped(file, &tempstateName_langIndices[3])
        | !SFileReadTyped(file, &tempstateName_langIndices[4])
        | !SFileReadTyped(file, &tempstateName_langIndices[5])
        | !SFileReadTyped(file, &tempstateName_langIndices[6])
        | !SFileReadTyped(file, &tempstateName_langIndices[7])
        | !SFileReadTyped(file, &tempstateName_langIndices[8])
        | !SFileReadTyped(file, &tempstateName_langIndices[9])
        | !SFileReadTyped(file, &tempstateName_langIndices[10])
        | !SFileReadTyped(file, &tempstateName_langIndices[11])
        | !SFileReadTyped(file, &tempstateName_langIndices[12])
        | !SFileReadTyped(file, &tempstateName_langIndices[13])
        | !SFileReadTyped(file, &tempstateName_langIndices[14])
        | !SFileReadTyped(file, &tempstateName_langIndices[15])
        | !SFileReadTyped(file, &tempstateName_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_stateName = &stringBuffer[tempstateName_langIndices[s_locale]];
    } else {
        this->m_stateName = "";
    }

    return true;
}
