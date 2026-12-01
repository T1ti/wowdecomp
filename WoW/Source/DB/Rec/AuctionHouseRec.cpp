#include "WoW/Source/DB/Rec/AuctionHouseRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

AuctionHouseRec::AuctionHouseRec() {
}

AuctionHouseRec::~AuctionHouseRec() {
}

// VERIFY: 9d03984b auto
// OFFSET: 0x008AA110
const char* AuctionHouseRec::GetFilename() {
    return "DBFilesClient\\AuctionHouse.dbc";
}

// VERIFY: 7a54e65c auto
// OFFSET: 0x008AAAB0
bool AuctionHouseRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_factionID)
        | !SFileReadTyped(file, &this->m_depositRate)
        | !SFileReadTyped(file, &this->m_consignmentRate)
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
        | !SFileReadTyped(file, &tempname_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_name = "";
    }

    return true;
}
