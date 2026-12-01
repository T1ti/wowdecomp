#include "WoW/Source/DB/Rec/CharStartOutfitRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CharStartOutfitRec::CharStartOutfitRec() {
}

CharStartOutfitRec::~CharStartOutfitRec() {
}

// VERIFY: ea2a9491 auto
// OFFSET: 0x008AAE10
const char* CharStartOutfitRec::GetFilename() {
    return "DBFilesClient\\CharStartOutfit.dbc";
}

// VERIFY: 72658a34 manual
// OFFSET: 0x008AAE20
bool CharStartOutfitRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_raceID)
        | !SFileReadTyped(file, &this->m_classID)
        | !SFileReadTyped(file, &this->m_sexID)
        | !SFileReadTyped(file, &this->m_outfitID)
        | !SFileReadTyped(file, &this->m_itemID)
        | !SFileReadTyped(file, &this->m_displayItemID)
        | !SFileReadTyped(file, &this->m_inventoryType)) {
        return false;
    }

    return true;
}
