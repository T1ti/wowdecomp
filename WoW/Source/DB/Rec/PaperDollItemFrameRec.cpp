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
    uint32_t tempItemButtonNameIndices[1];
    uint32_t tempSlotIconIndices[1];

    if (!SFileReadTyped(file, &tempItemButtonNameIndices[0])
        | !SFileReadTyped(file, &tempSlotIconIndices[0])
        | !SFileReadTyped(file, &this->m_SlotNumber)) {
        return false;
    }

    if (stringBuffer) {
        this->m_ItemButtonName = &stringBuffer[tempItemButtonNameIndices[0]];
        this->m_SlotIcon = &stringBuffer[tempSlotIconIndices[0]];
    } else {
        this->m_ItemButtonName = "";
        this->m_SlotIcon = "";
    }

    return true;
}
