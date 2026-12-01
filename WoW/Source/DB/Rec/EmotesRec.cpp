#include "WoW/Source/DB/Rec/EmotesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

EmotesRec::EmotesRec() {
}

EmotesRec::~EmotesRec() {
}

// VERIFY: 56e2bcb9 auto
// OFFSET: 0x008AEDC0
const char* EmotesRec::GetFilename() {
    return "DBFilesClient\\Emotes.dbc";
}

bool EmotesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempemoteSlashCommandIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempemoteSlashCommandIndices[0])
        | !SFileReadTyped(file, &this->m_animID)
        | !SFileReadTyped(file, &this->m_EmoteFlags)
        | !SFileReadTyped(file, &this->m_EmoteSpecProc)
        | !SFileReadTyped(file, &this->m_EmoteSpecProcParam)
        | !SFileReadTyped(file, &this->m_eventSoundID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_emoteSlashCommand = &stringBuffer[tempemoteSlashCommandIndices[0]];
    } else {
        this->m_emoteSlashCommand = "";
    }

    return true;
}
