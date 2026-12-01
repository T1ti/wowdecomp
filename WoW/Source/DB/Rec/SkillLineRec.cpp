#include "WoW/Source/DB/Rec/SkillLineRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

SkillLineRec::SkillLineRec() {
}

SkillLineRec::~SkillLineRec() {
}

// VERIFY: 6b1cd64e auto
// OFFSET: 0x008B5EB0
const char* SkillLineRec::GetFilename() {
    return "DBFilesClient\\SkillLine.dbc";
}

// VERIFY: 8a831634 auto
// OFFSET: 0x008B5EC0
bool SkillLineRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempdisplayName_langIndices[16];
    uint32_t tempdisplayName_flag;
    uint32_t tempdescription_langIndices[16];
    uint32_t tempdescription_flag;
    uint32_t tempalternateVerb_langIndices[16];
    uint32_t tempalternateVerb_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_categoryID)
        | !SFileReadTyped(file, &this->m_skillCostsID)
        | !SFileReadTyped(file, &tempdisplayName_langIndices[0])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[1])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[2])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[3])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[4])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[5])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[6])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[7])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[8])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[9])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[10])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[11])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[12])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[13])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[14])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[15])
        | !SFileReadTyped(file, &tempdisplayName_flag)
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
        | !SFileReadTyped(file, &this->m_spellIconID)
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[0])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[1])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[2])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[3])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[4])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[5])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[6])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[7])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[8])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[9])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[10])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[11])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[12])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[13])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[14])
        | !SFileReadTyped(file, &tempalternateVerb_langIndices[15])
        | !SFileReadTyped(file, &tempalternateVerb_flag)
        | !SFileReadTyped(file, &this->m_canLink)) {
        return false;
    }

    if (stringBuffer) {
        this->m_displayName_lang = &stringBuffer[tempdisplayName_langIndices[s_locale]];
        this->m_description = &stringBuffer[tempdescription_langIndices[s_locale]];
        this->m_alternateVerb = &stringBuffer[tempalternateVerb_langIndices[s_locale]];
    } else {
        this->m_displayName_lang = "";
        this->m_description = "";
        this->m_alternateVerb = "";
    }

    return true;
}
