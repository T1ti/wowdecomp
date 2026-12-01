#include "WoW/Source/DB/Rec/GameTablesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

GameTablesRec::GameTablesRec() {
}

GameTablesRec::~GameTablesRec() {
}

// VERIFY: 596c7158 auto
// OFFSET: 0x008AFD20
const char* GameTablesRec::GetFilename() {
    return "DBFilesClient\\GameTables.dbc";
}

// VERIFY: a7a21b5f auto
// OFFSET: 0x008AFD30
bool GameTablesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &this->m_numRows)
        | !SFileReadTyped(file, &this->m_numColumns)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
