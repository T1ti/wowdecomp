#include "WoW/Source/DB/Rec/NPCSoundsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

NPCSoundsRec::NPCSoundsRec() {
}

NPCSoundsRec::~NPCSoundsRec() {
}

// VERIFY: 061c330c auto
// OFFSET: 0x008B48E0
const char* NPCSoundsRec::GetFilename() {
    return "DBFilesClient\\NPCSounds.dbc";
}

bool NPCSoundsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_SoundID)) {
        return false;
    }

    return true;
}
