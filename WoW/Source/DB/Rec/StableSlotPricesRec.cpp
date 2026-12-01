#include "WoW/Source/DB/Rec/StableSlotPricesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

StableSlotPricesRec::StableSlotPricesRec() {
}

StableSlotPricesRec::~StableSlotPricesRec() {
}

// VERIFY: 07c61246 auto
// OFFSET: 0x008B97E0
const char* StableSlotPricesRec::GetFilename() {
    return "DBFilesClient\\StableSlotPrices.dbc";
}

bool StableSlotPricesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_cost)) {
        return false;
    }

    return true;
}
