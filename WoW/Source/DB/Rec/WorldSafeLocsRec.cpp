#include "WoW/Source/DB/Rec/WorldSafeLocsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

WorldSafeLocsRec::WorldSafeLocsRec() {
}

WorldSafeLocsRec::~WorldSafeLocsRec() {
}

// VERIFY: 76e180ef auto
// OFFSET: 0x008BBEF0
const char* WorldSafeLocsRec::GetFilename() {
    return "DBFilesClient\\WorldSafeLocs.dbc";
}

// VERIFY: 1581896c auto
// OFFSET: 0x008BBF00
bool WorldSafeLocsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempAreaName_langIndices[16];
    uint32_t tempAreaName_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_continent)
        | !SFileReadTyped(file, &this->m_loc[0])
        | !SFileReadTyped(file, &this->m_loc[1])
        | !SFileReadTyped(file, &this->m_loc[2])
        | !SFileReadTyped(file, &tempAreaName_langIndices[0])
        | !SFileReadTyped(file, &tempAreaName_langIndices[1])
        | !SFileReadTyped(file, &tempAreaName_langIndices[2])
        | !SFileReadTyped(file, &tempAreaName_langIndices[3])
        | !SFileReadTyped(file, &tempAreaName_langIndices[4])
        | !SFileReadTyped(file, &tempAreaName_langIndices[5])
        | !SFileReadTyped(file, &tempAreaName_langIndices[6])
        | !SFileReadTyped(file, &tempAreaName_langIndices[7])
        | !SFileReadTyped(file, &tempAreaName_langIndices[8])
        | !SFileReadTyped(file, &tempAreaName_langIndices[9])
        | !SFileReadTyped(file, &tempAreaName_langIndices[10])
        | !SFileReadTyped(file, &tempAreaName_langIndices[11])
        | !SFileReadTyped(file, &tempAreaName_langIndices[12])
        | !SFileReadTyped(file, &tempAreaName_langIndices[13])
        | !SFileReadTyped(file, &tempAreaName_langIndices[14])
        | !SFileReadTyped(file, &tempAreaName_langIndices[15])
        | !SFileReadTyped(file, &tempAreaName_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_AreaName_lang = &stringBuffer[tempAreaName_langIndices[s_locale]];
    } else {
        this->m_AreaName_lang = "";
    }

    return true;
}
