#include "WoW/Source/DB/Rec/ItemCondExtCostsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ItemCondExtCostsRec::ItemCondExtCostsRec() {
}

ItemCondExtCostsRec::~ItemCondExtCostsRec() {
}

// VERIFY: 7b64adfa auto
// OFFSET: 0x008B02F0
const char* ItemCondExtCostsRec::GetFilename() {
    return "DBFilesClient\\ItemCondExtCosts.dbc";
}

bool ItemCondExtCostsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_condExtendedCost)
        | !SFileReadTyped(file, &this->m_itemExtendedCostEntry)
        | !SFileReadTyped(file, &this->m_arenaSeason)) {
        return false;
    }

    return true;
}
