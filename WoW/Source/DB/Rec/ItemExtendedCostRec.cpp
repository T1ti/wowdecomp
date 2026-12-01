#include "WoW/Source/DB/Rec/ItemExtendedCostRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ItemExtendedCostRec::ItemExtendedCostRec() {
}

ItemExtendedCostRec::~ItemExtendedCostRec() {
}

// VERIFY: a3d3f578 auto
// OFFSET: 0x008B0300
const char* ItemExtendedCostRec::GetFilename() {
    return "DBFilesClient\\ItemExtendedCost.dbc";
}

// VERIFY: 3a2ac30c manual
// OFFSET: 0x008B0310
bool ItemExtendedCostRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_honorPoints)
        | !SFileReadTyped(file, &this->m_arenaPoints)
        | !SFileReadTyped(file, &this->m_arenaBracket)
        | !SFileReadTyped(file, &this->m_itemID)
        | !SFileReadTyped(file, &this->m_itemCount)
        | !SFileReadTyped(file, &this->m_requiredArenaRating)
        | !SFileReadTyped(file, &this->m_itemPurchaseGroup)) {
        return false;
    }

    return true;
}
