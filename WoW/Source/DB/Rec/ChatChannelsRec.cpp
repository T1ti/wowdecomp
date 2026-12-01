#include "WoW/Source/DB/Rec/ChatChannelsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

ChatChannelsRec::ChatChannelsRec() {
}

ChatChannelsRec::~ChatChannelsRec() {
}

// VERIFY: ed5e8df4 auto
// OFFSET: 0x008AB530
const char* ChatChannelsRec::GetFilename() {
    return "DBFilesClient\\ChatChannels.dbc";
}

// VERIFY: b42ab8cc auto
// OFFSET: 0x008AB540
bool ChatChannelsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempshortcut_langIndices[16];
    uint32_t tempshortcut_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_factionGroup)
        | !SFileReadTyped(file, &tempname_langIndices[0])
        | !SFileReadTyped(file, &tempname_langIndices[1])
        | !SFileReadTyped(file, &tempname_langIndices[2])
        | !SFileReadTyped(file, &tempname_langIndices[3])
        | !SFileReadTyped(file, &tempname_langIndices[4])
        | !SFileReadTyped(file, &tempname_langIndices[5])
        | !SFileReadTyped(file, &tempname_langIndices[6])
        | !SFileReadTyped(file, &tempname_langIndices[7])
        | !SFileReadTyped(file, &tempname_langIndices[8])
        | !SFileReadTyped(file, &tempname_langIndices[9])
        | !SFileReadTyped(file, &tempname_langIndices[10])
        | !SFileReadTyped(file, &tempname_langIndices[11])
        | !SFileReadTyped(file, &tempname_langIndices[12])
        | !SFileReadTyped(file, &tempname_langIndices[13])
        | !SFileReadTyped(file, &tempname_langIndices[14])
        | !SFileReadTyped(file, &tempname_langIndices[15])
        | !SFileReadTyped(file, &tempname_flag)
        | !SFileReadTyped(file, &tempshortcut_langIndices[0])
        | !SFileReadTyped(file, &tempshortcut_langIndices[1])
        | !SFileReadTyped(file, &tempshortcut_langIndices[2])
        | !SFileReadTyped(file, &tempshortcut_langIndices[3])
        | !SFileReadTyped(file, &tempshortcut_langIndices[4])
        | !SFileReadTyped(file, &tempshortcut_langIndices[5])
        | !SFileReadTyped(file, &tempshortcut_langIndices[6])
        | !SFileReadTyped(file, &tempshortcut_langIndices[7])
        | !SFileReadTyped(file, &tempshortcut_langIndices[8])
        | !SFileReadTyped(file, &tempshortcut_langIndices[9])
        | !SFileReadTyped(file, &tempshortcut_langIndices[10])
        | !SFileReadTyped(file, &tempshortcut_langIndices[11])
        | !SFileReadTyped(file, &tempshortcut_langIndices[12])
        | !SFileReadTyped(file, &tempshortcut_langIndices[13])
        | !SFileReadTyped(file, &tempshortcut_langIndices[14])
        | !SFileReadTyped(file, &tempshortcut_langIndices[15])
        | !SFileReadTyped(file, &tempshortcut_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_shortcut = &stringBuffer[tempshortcut_langIndices[s_locale]];
    } else {
        this->m_name = "";
        this->m_shortcut = "";
    }

    return true;
}
