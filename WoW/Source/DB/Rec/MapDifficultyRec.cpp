#include "WoW/Source/DB/Rec/MapDifficultyRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

MapDifficultyRec::MapDifficultyRec() {
}

MapDifficultyRec::~MapDifficultyRec() {
}

// VERIFY: e7571b06 auto
// OFFSET: 0x008B4490
const char* MapDifficultyRec::GetFilename() {
    return "DBFilesClient\\MapDifficulty.dbc";
}

// VERIFY: ba57036a auto
// OFFSET: 0x008B44A0
bool MapDifficultyRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempmessage_langIndices[16];
    uint32_t tempmessage_flag;
    uint32_t tempdifficultystringIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &this->m_difficulty)
        | !SFileReadTyped(file, &tempmessage_langIndices[0])
        | !SFileReadTyped(file, &tempmessage_langIndices[1])
        | !SFileReadTyped(file, &tempmessage_langIndices[2])
        | !SFileReadTyped(file, &tempmessage_langIndices[3])
        | !SFileReadTyped(file, &tempmessage_langIndices[4])
        | !SFileReadTyped(file, &tempmessage_langIndices[5])
        | !SFileReadTyped(file, &tempmessage_langIndices[6])
        | !SFileReadTyped(file, &tempmessage_langIndices[7])
        | !SFileReadTyped(file, &tempmessage_langIndices[8])
        | !SFileReadTyped(file, &tempmessage_langIndices[9])
        | !SFileReadTyped(file, &tempmessage_langIndices[10])
        | !SFileReadTyped(file, &tempmessage_langIndices[11])
        | !SFileReadTyped(file, &tempmessage_langIndices[12])
        | !SFileReadTyped(file, &tempmessage_langIndices[13])
        | !SFileReadTyped(file, &tempmessage_langIndices[14])
        | !SFileReadTyped(file, &tempmessage_langIndices[15])
        | !SFileReadTyped(file, &tempmessage_flag)
        | !SFileReadTyped(file, &this->m_raidDuration)
        | !SFileReadTyped(file, &this->m_maxPlayers)
        | !SFileReadTyped(file, &tempdifficultystringIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_message = &stringBuffer[tempmessage_langIndices[s_locale]];
        this->m_difficultystring = &stringBuffer[tempdifficultystringIndices[0]];
    } else {
        this->m_message = "";
        this->m_difficultystring = "";
    }

    return true;
}
