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
    uint32_t tempsoundNameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_soundID)
        | !SFileReadTyped(file, &tempsoundNameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_soundName = &stringBuffer[tempsoundNameIndices[0]];
    } else {
        this->m_soundName = "";
    }

    return true;
}
