#include "WoW/Source/DB/Rec/ItemRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ItemRec::ItemRec() {
}

ItemRec::~ItemRec() {
}

// VERIFY: e84cbade auto
// OFFSET: 0x008B02C0
const char* ItemRec::GetFilename() {
    return "DBFilesClient\\Item.dbc";
}

bool ItemRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_classID)
        | !SFileReadTyped(file, &this->m_subclassID)
        | !SFileReadTyped(file, &this->m_soundOverrideSubclassID)
        | !SFileReadTyped(file, &this->m_material)
        | !SFileReadTyped(file, &this->m_displayInfoID)
        | !SFileReadTyped(file, &this->m_inventoryType)
        | !SFileReadTyped(file, &this->m_sheatheType)) {
        return false;
    }

    return true;
}
