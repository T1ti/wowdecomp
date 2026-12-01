#include "WoW/Source/DB/Rec/DanceMovesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

DanceMovesRec::DanceMovesRec() {
}

DanceMovesRec::~DanceMovesRec() {
}

// VERIFY: ac4a36a0 auto
// OFFSET: 0x008AE300
const char* DanceMovesRec::GetFilename() {
    return "DBFilesClient\\DanceMoves.dbc";
}

// VERIFY: 0c2096fc auto
// OFFSET: 0x008AE310
bool DanceMovesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempinternalNameIndices[1];
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_type)
        | !SFileReadTyped(file, &this->m_param)
        | !SFileReadTyped(file, &this->m_fallback)
        | !SFileReadTyped(file, &this->m_racemask)
        | !SFileReadTyped(file, &tempinternalNameIndices[0])
        | !SFileReadTyped(file, &tempname_langIndices[0])
        | !SFileReadTyped(file, &tempname_langIndices[1])
        | !SFileReadTyped(file, &tempname_langIndices[2])
        | !SFileReadTyped(file, &tempname_langIndices[3])
        | !SFileReadTyped(file, &tempname_langIndices[4])
        | !SFileReadTyped(file, &tempname_langIndices[5])
        | !SFileReadTyped(file, &tempname_langIndices[6])
        | !SFileReadTyped(file, &tempname_langIndices[7])
        | !SFileReadTyped(file, &tempname_langIndices[8])
        | !SFileReadTyped(file, &tempname_langIndices[9])
        | !SFileReadTyped(file, &tempname_langIndices[10])
        | !SFileReadTyped(file, &tempname_langIndices[11])
        | !SFileReadTyped(file, &tempname_langIndices[12])
        | !SFileReadTyped(file, &tempname_langIndices[13])
        | !SFileReadTyped(file, &tempname_langIndices[14])
        | !SFileReadTyped(file, &tempname_langIndices[15])
        | !SFileReadTyped(file, &tempname_flag)
        | !SFileReadTyped(file, &this->m_lockID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_internalName = &stringBuffer[tempinternalNameIndices[0]];
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_internalName = "";
        this->m_name = "";
    }

    return true;
}
