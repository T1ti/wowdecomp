#include "WoW/Source/DB/Rec/HolidayDescriptionsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

HolidayDescriptionsRec::HolidayDescriptionsRec() {
}

HolidayDescriptionsRec::~HolidayDescriptionsRec() {
}

// VERIFY: 31557813 auto
// OFFSET: 0x008B00C0
const char* HolidayDescriptionsRec::GetFilename() {
    return "DBFilesClient\\HolidayDescriptions.dbc";
}

bool HolidayDescriptionsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempdescription_langIndices[16];
    uint32_t tempdescription_flag;

    if (!SFileReadTyped(file, &this->m_id)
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
        this->m_description = &stringBuffer[tempdescription_langIndices[s_locale]];
    } else {
        this->m_description = "";
    }

    return true;
}
