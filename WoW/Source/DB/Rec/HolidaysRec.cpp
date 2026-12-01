#include "WoW/Source/DB/Rec/HolidaysRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

HolidaysRec::HolidaysRec() {
}

HolidaysRec::~HolidaysRec() {
}

// VERIFY: edb14f24 auto
// OFFSET: 0x008B00E0
const char* HolidaysRec::GetFilename() {
    return "DBFilesClient\\Holidays.dbc";
}

// VERIFY: 3a1dc65c auto
// OFFSET: 0x008B00F0
bool HolidaysRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextureFileNameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_duration)
        | !SFileReadTyped(file, &this->m_date)
        | !SFileReadTyped(file, &this->m_region)
        | !SFileReadTyped(file, &this->m_looping)
        | !SFileReadTyped(file, &this->m_calendarFlags)
        | !SFileReadTyped(file, &this->m_holidayNameID)
        | !SFileReadTyped(file, &this->m_holidayDescriptionID)
        | !SFileReadTyped(file, &temptextureFileNameIndices[0])
        | !SFileReadTyped(file, &this->m_priority)
        | !SFileReadTyped(file, &this->m_calendarFilterType)
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    if (stringBuffer) {
        this->m_textureFileName = &stringBuffer[temptextureFileNameIndices[0]];
    } else {
        this->m_textureFileName = "";
    }

    return true;
}
