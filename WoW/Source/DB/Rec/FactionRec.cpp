#include "WoW/Source/DB/Rec/FactionRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

FactionRec::FactionRec() {
}

FactionRec::~FactionRec() {
}

// VERIFY: ebc644d5 auto
// OFFSET: 0x008AF1C0
const char* FactionRec::GetFilename() {
    return "DBFilesClient\\Faction.dbc";
}

// VERIFY: a5ce2ad2 auto
// OFFSET: 0x008AF1D0
bool FactionRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempdescription_langIndices[16];
    uint32_t tempdescription_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_reputationIndex)
        | !SFileReadTyped(file, &this->m_reputationRaceMask)
        | !SFileReadTyped(file, &this->m_reputationClassMask)
        | !SFileReadTyped(file, &this->m_reputationBase)
        | !SFileReadTyped(file, &this->m_reputationFlags)
        | !SFileReadTyped(file, &this->m_parentFactionID)
        | !SFileReadTyped(file, &this->m_parentFactionMod)
        | !SFileReadTyped(file, &this->m_parentFactionCap)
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
        | !SFileReadTyped(file, &tempdescription_langIndices[0])
        | !SFileReadTyped(file, &tempdescription_langIndices[1])
        | !SFileReadTyped(file, &tempdescription_langIndices[2])
        | !SFileReadTyped(file, &tempdescription_langIndices[3])
        | !SFileReadTyped(file, &tempdescription_langIndices[4])
        | !SFileReadTyped(file, &tempdescription_langIndices[5])
        | !SFileReadTyped(file, &tempdescription_langIndices[6])
        | !SFileReadTyped(file, &tempdescription_langIndices[7])
        | !SFileReadTyped(file, &tempdescription_langIndices[8])
        | !SFileReadTyped(file, &tempdescription_langIndices[9])
        | !SFileReadTyped(file, &tempdescription_langIndices[10])
        | !SFileReadTyped(file, &tempdescription_langIndices[11])
        | !SFileReadTyped(file, &tempdescription_langIndices[12])
        | !SFileReadTyped(file, &tempdescription_langIndices[13])
        | !SFileReadTyped(file, &tempdescription_langIndices[14])
        | !SFileReadTyped(file, &tempdescription_langIndices[15])
        | !SFileReadTyped(file, &tempdescription_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_description = &stringBuffer[tempdescription_langIndices[s_locale]];
    } else {
        this->m_name_lang = "";
        this->m_description = "";
    }

    return true;
}
