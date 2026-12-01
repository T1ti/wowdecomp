#include "WoW/Source/DB/Rec/TaxiNodesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

TaxiNodesRec::TaxiNodesRec() {
}

TaxiNodesRec::~TaxiNodesRec() {
}

// VERIFY: 337d981c auto
// OFFSET: 0x008B9E30
const char* TaxiNodesRec::GetFilename() {
    return "DBFilesClient\\TaxiNodes.dbc";
}

// VERIFY: 5bd04236 auto
// OFFSET: 0x008B9E40
bool TaxiNodesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempName_langIndices[16];
    uint32_t tempName_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_ContinentID)
        | !SFileReadTyped(file, &this->m_pos[0])
        | !SFileReadTyped(file, &this->m_pos[1])
        | !SFileReadTyped(file, &this->m_pos[2])
        | !SFileReadTyped(file, &tempName_langIndices[0])
        | !SFileReadTyped(file, &tempName_langIndices[1])
        | !SFileReadTyped(file, &tempName_langIndices[2])
        | !SFileReadTyped(file, &tempName_langIndices[3])
        | !SFileReadTyped(file, &tempName_langIndices[4])
        | !SFileReadTyped(file, &tempName_langIndices[5])
        | !SFileReadTyped(file, &tempName_langIndices[6])
        | !SFileReadTyped(file, &tempName_langIndices[7])
        | !SFileReadTyped(file, &tempName_langIndices[8])
        | !SFileReadTyped(file, &tempName_langIndices[9])
        | !SFileReadTyped(file, &tempName_langIndices[10])
        | !SFileReadTyped(file, &tempName_langIndices[11])
        | !SFileReadTyped(file, &tempName_langIndices[12])
        | !SFileReadTyped(file, &tempName_langIndices[13])
        | !SFileReadTyped(file, &tempName_langIndices[14])
        | !SFileReadTyped(file, &tempName_langIndices[15])
        | !SFileReadTyped(file, &tempName_flag)
        | !SFileReadTyped(file, &this->m_mountCreatureID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_Name_lang = &stringBuffer[tempName_langIndices[s_locale]];
    } else {
        this->m_Name_lang = "";
    }

    return true;
}
