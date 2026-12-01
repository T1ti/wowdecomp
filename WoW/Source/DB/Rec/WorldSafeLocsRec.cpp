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
    uint32_t tempareaName_langIndices[16];
    uint32_t tempareaName_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_continent)
        | !SFileReadTyped(file, &this->m_loc[0])
        | !SFileReadTyped(file, &this->m_loc[1])
        | !SFileReadTyped(file, &this->m_loc[2])
        | !SFileReadTyped(file, &tempareaName_langIndices[0])
        | !SFileReadTyped(file, &tempareaName_langIndices[1])
        | !SFileReadTyped(file, &tempareaName_langIndices[2])
        | !SFileReadTyped(file, &tempareaName_langIndices[3])
        | !SFileReadTyped(file, &tempareaName_langIndices[4])
        | !SFileReadTyped(file, &tempareaName_langIndices[5])
        | !SFileReadTyped(file, &tempareaName_langIndices[6])
        | !SFileReadTyped(file, &tempareaName_langIndices[7])
        | !SFileReadTyped(file, &tempareaName_langIndices[8])
        | !SFileReadTyped(file, &tempareaName_langIndices[9])
        | !SFileReadTyped(file, &tempareaName_langIndices[10])
        | !SFileReadTyped(file, &tempareaName_langIndices[11])
        | !SFileReadTyped(file, &tempareaName_langIndices[12])
        | !SFileReadTyped(file, &tempareaName_langIndices[13])
        | !SFileReadTyped(file, &tempareaName_langIndices[14])
        | !SFileReadTyped(file, &tempareaName_langIndices[15])
        | !SFileReadTyped(file, &tempareaName_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_areaName = &stringBuffer[tempareaName_langIndices[s_locale]];
    } else {
        this->m_areaName = "";
    }

    return true;
}
