#include "WoW/Source/DB/Rec/BarberShopStyleRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

BarberShopStyleRec::BarberShopStyleRec() {
}

BarberShopStyleRec::~BarberShopStyleRec() {
}

// VERIFY: ee4cd2b0 auto
// OFFSET: 0x008AA140
const char* BarberShopStyleRec::GetFilename() {
    return "DBFilesClient\\BarberShopStyle.dbc";
}

// VERIFY: 8a1ae8d0 auto
// OFFSET: 0x008AA150
bool BarberShopStyleRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempdisplayName_langIndices[16];
    uint32_t tempdisplayName_flag;
    uint32_t tempdescription_langIndices[16];
    uint32_t tempdescription_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_type)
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
        | !SFileReadTyped(file, &this->m_costModifier)
        | !SFileReadTyped(file, &this->m_race)
        | !SFileReadTyped(file, &this->m_sex)
        | !SFileReadTyped(file, &this->m_data)) {
        return false;
    }

    if (stringBuffer) {
        this->m_displayName = &stringBuffer[tempdisplayName_langIndices[s_locale]];
        this->m_description = &stringBuffer[tempdescription_langIndices[s_locale]];
    } else {
        this->m_displayName = "";
        this->m_description = "";
    }

    return true;
}
