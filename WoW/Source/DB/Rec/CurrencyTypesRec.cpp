#include "WoW/Source/DB/Rec/CurrencyTypesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CurrencyTypesRec::CurrencyTypesRec() {
}

CurrencyTypesRec::~CurrencyTypesRec() {
}

// VERIFY: d8e8249d auto
// OFFSET: 0x008AE2E0
const char* CurrencyTypesRec::GetFilename() {
    return "DBFilesClient\\CurrencyTypes.dbc";
}

bool CurrencyTypesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_itemID)
        | !SFileReadTyped(file, &this->m_categoryID)
        | !SFileReadTyped(file, &this->m_bitIndex)) {
        return false;
    }

    return true;
}
