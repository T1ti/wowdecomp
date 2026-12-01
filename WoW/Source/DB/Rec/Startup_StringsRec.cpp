#include "WoW/Source/DB/Rec/Startup_StringsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

Startup_StringsRec::Startup_StringsRec() {
}

Startup_StringsRec::~Startup_StringsRec() {
}

// VERIFY: d5cac60d auto
// OFFSET: 0x00464090
const char* Startup_StringsRec::GetFilename() {
    return "DBFilesClient\\Startup_Strings.dbc";
}

// VERIFY: 33e52feb auto
// OFFSET: 0x004640A0
bool Startup_StringsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];
    uint32_t tempmessage_langIndices[16];
    uint32_t tempmessage_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &tempmessage_langIndices[0])
        | !SFileReadTyped(file, &tempmessage_langIndices[1])
        | !SFileReadTyped(file, &tempmessage_langIndices[2])
        | !SFileReadTyped(file, &tempmessage_langIndices[3])
        | !SFileReadTyped(file, &tempmessage_langIndices[4])
        | !SFileReadTyped(file, &tempmessage_langIndices[5])
        | !SFileReadTyped(file, &tempmessage_langIndices[6])
        | !SFileReadTyped(file, &tempmessage_langIndices[7])
        | !SFileReadTyped(file, &tempmessage_langIndices[8])
        | !SFileReadTyped(file, &tempmessage_langIndices[9])
        | !SFileReadTyped(file, &tempmessage_langIndices[10])
        | !SFileReadTyped(file, &tempmessage_langIndices[11])
        | !SFileReadTyped(file, &tempmessage_langIndices[12])
        | !SFileReadTyped(file, &tempmessage_langIndices[13])
        | !SFileReadTyped(file, &tempmessage_langIndices[14])
        | !SFileReadTyped(file, &tempmessage_langIndices[15])
        | !SFileReadTyped(file, &tempmessage_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
        this->m_message = &stringBuffer[tempmessage_langIndices[s_locale]];
    } else {
        this->m_name = "";
        this->m_message = "";
    }

    return true;
}
