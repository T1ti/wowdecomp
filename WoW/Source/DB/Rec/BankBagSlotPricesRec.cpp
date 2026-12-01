#include "WoW/Source/DB/Rec/BankBagSlotPricesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

BankBagSlotPricesRec::BankBagSlotPricesRec() {
}

BankBagSlotPricesRec::~BankBagSlotPricesRec() {
}

// VERIFY: 6052eb86 auto
// OFFSET: 0x008AA120
const char* BankBagSlotPricesRec::GetFilename() {
    return "DBFilesClient\\BankBagSlotPrices.dbc";
}

// VERIFY: b107146c auto
// OFFSET: 0x008B7350
bool BankBagSlotPricesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_cost)) {
        return false;
    }

    return true;
}
