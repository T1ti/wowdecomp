#include "WoW/Source/DB/Rec/UISoundLookupsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

UISoundLookupsRec::UISoundLookupsRec() {
}

UISoundLookupsRec::~UISoundLookupsRec() {
}

// VERIFY: daa61280 auto
// OFFSET: 0x008BA730
const char* UISoundLookupsRec::GetFilename() {
    return "DBFilesClient\\UISoundLookups.dbc";
}

bool UISoundLookupsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempSoundNameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_SoundID)
        | !SFileReadTyped(file, &tempSoundNameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_SoundName = &stringBuffer[tempSoundNameIndices[0]];
    } else {
        this->m_SoundName = "";
    }

    return true;
}
