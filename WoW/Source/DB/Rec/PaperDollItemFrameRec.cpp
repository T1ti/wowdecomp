#include "WoW/Source/DB/Rec/PaperDollItemFrameRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

PaperDollItemFrameRec::PaperDollItemFrameRec() {
}

PaperDollItemFrameRec::~PaperDollItemFrameRec() {
}

// VERIFY: 1696320d auto
// OFFSET: 0x008B4CB0
const char* PaperDollItemFrameRec::GetFilename() {
    return "DBFilesClient\\PaperDollItemFrame.dbc";
}

// VERIFY: 64d49e0c auto
// OFFSET: 0x008B4CC0
bool PaperDollItemFrameRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempitemButtonNameIndices[1];
    uint32_t tempslotIconIndices[1];

    if (!SFileReadTyped(file, &tempitemButtonNameIndices[0])
        | !SFileReadTyped(file, &tempslotIconIndices[0])
        | !SFileReadTyped(file, &this->m_slotNumber)) {
        return false;
    }

    if (stringBuffer) {
        this->m_itemButtonName = &stringBuffer[tempitemButtonNameIndices[0]];
        this->m_slotIcon = &stringBuffer[tempslotIconIndices[0]];
    } else {
        this->m_itemButtonName = "";
        this->m_slotIcon = "";
    }

    return true;
}
