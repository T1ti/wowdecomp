#include "WoW/Source/DB/Rec/ItemVisualsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ItemVisualsRec::ItemVisualsRec() {
}

ItemVisualsRec::~ItemVisualsRec() {
}

// VERIFY: f20ffeed auto
// OFFSET: 0x008B1940
const char* ItemVisualsRec::GetFilename() {
    return "DBFilesClient\\ItemVisuals.dbc";
}

// VERIFY: 8e950615 auto
// OFFSET: 0x008B1950
bool ItemVisualsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_slot)) {
        return false;
    }

    return true;
}
