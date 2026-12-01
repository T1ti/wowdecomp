#include "WoW/Source/DB/Rec/GMTicketCategoryRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

GMTicketCategoryRec::GMTicketCategoryRec() {
}

GMTicketCategoryRec::~GMTicketCategoryRec() {
}

// VERIFY: cf165486 auto
// OFFSET: 0x008AFEA0
const char* GMTicketCategoryRec::GetFilename() {
    return "DBFilesClient\\GMTicketCategory.dbc";
}

bool GMTicketCategoryRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempcategory_langIndices[16];
    uint32_t tempcategory_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempcategory_langIndices[0])
        | !SFileReadTyped(file, &tempcategory_langIndices[1])
        | !SFileReadTyped(file, &tempcategory_langIndices[2])
        | !SFileReadTyped(file, &tempcategory_langIndices[3])
        | !SFileReadTyped(file, &tempcategory_langIndices[4])
        | !SFileReadTyped(file, &tempcategory_langIndices[5])
        | !SFileReadTyped(file, &tempcategory_langIndices[6])
        | !SFileReadTyped(file, &tempcategory_langIndices[7])
        | !SFileReadTyped(file, &tempcategory_langIndices[8])
        | !SFileReadTyped(file, &tempcategory_langIndices[9])
        | !SFileReadTyped(file, &tempcategory_langIndices[10])
        | !SFileReadTyped(file, &tempcategory_langIndices[11])
        | !SFileReadTyped(file, &tempcategory_langIndices[12])
        | !SFileReadTyped(file, &tempcategory_langIndices[13])
        | !SFileReadTyped(file, &tempcategory_langIndices[14])
        | !SFileReadTyped(file, &tempcategory_langIndices[15])
        | !SFileReadTyped(file, &tempcategory_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_category = &stringBuffer[tempcategory_langIndices[s_locale]];
    } else {
        this->m_category = "";
    }

    return true;
}
