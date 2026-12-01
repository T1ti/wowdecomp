#include "WoW/Source/DB/Rec/AreaPOIRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

AreaPOIRec::AreaPOIRec() {
}

AreaPOIRec::~AreaPOIRec() {
}

// VERIFY: 3252b06a auto
// OFFSET: 0x008A95A0
const char* AreaPOIRec::GetFilename() {
    return "DBFilesClient\\AreaPOI.dbc";
}

// VERIFY: a276845d auto
// OFFSET: 0x008A95B0
bool AreaPOIRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempdescription_langIndices[16];
    uint32_t tempdescription_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_importance)
        | !SFileReadTyped(file, &this->m_icon)
        | !SFileReadTyped(file, &this->m_factionID)
        | !SFileReadTyped(file, &this->m_pos[0])
        | !SFileReadTyped(file, &this->m_pos[1])
        | !SFileReadTyped(file, &this->m_pos[2])
        | !SFileReadTyped(file, &this->m_continentID)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_areaID)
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
        | !SFileReadTyped(file, &tempdescription_flag)
        | !SFileReadTyped(file, &this->m_worldStateID)
        | !SFileReadTyped(file, &this->m_worldMapLink)) {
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
