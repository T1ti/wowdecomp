#include "WoW/Source/DB/Rec/SpellRangeRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

SpellRangeRec::SpellRangeRec() {
}

SpellRangeRec::~SpellRangeRec() {
}

// VERIFY: 01d51ea2 auto
// OFFSET: 0x008B8600
const char* SpellRangeRec::GetFilename() {
    return "DBFilesClient\\SpellRange.dbc";
}

// VERIFY: 11964489 auto
// OFFSET: 0x008B8610
bool SpellRangeRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempdisplayName_langIndices[16];
    uint32_t tempdisplayName_flag;
    uint32_t tempdisplayNameShort_langIndices[16];
    uint32_t tempdisplayNameShort_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_rangeMin)
        | !SFileReadTyped(file, &this->m_rangeMax)
        | !SFileReadTyped(file, &this->m_flags)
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
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[0])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[1])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[2])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[3])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[4])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[5])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[6])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[7])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[8])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[9])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[10])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[11])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[12])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[13])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[14])
        | !SFileReadTyped(file, &tempdisplayNameShort_langIndices[15])
        | !SFileReadTyped(file, &tempdisplayNameShort_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_displayName_lang = &stringBuffer[tempdisplayName_langIndices[s_locale]];
        this->m_displayNameShort_lang = &stringBuffer[tempdisplayNameShort_langIndices[s_locale]];
    } else {
        this->m_displayName_lang = "";
        this->m_displayNameShort_lang = "";
    }

    return true;
}
