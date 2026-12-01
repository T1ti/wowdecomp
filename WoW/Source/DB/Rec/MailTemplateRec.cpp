#include "WoW/Source/DB/Rec/MailTemplateRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

MailTemplateRec::MailTemplateRec() {
}

MailTemplateRec::~MailTemplateRec() {
}

// VERIFY: cb8f39f0 auto
// OFFSET: 0x008B3580
const char* MailTemplateRec::GetFilename() {
    return "DBFilesClient\\MailTemplate.dbc";
}

// VERIFY: 5953eb3f auto
// OFFSET: 0x008B3590
bool MailTemplateRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempsubject_langIndices[16];
    uint32_t tempsubject_flag;
    uint32_t tempbody_langIndices[16];
    uint32_t tempbody_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempsubject_langIndices[0])
        | !SFileReadTyped(file, &tempsubject_langIndices[1])
        | !SFileReadTyped(file, &tempsubject_langIndices[2])
        | !SFileReadTyped(file, &tempsubject_langIndices[3])
        | !SFileReadTyped(file, &tempsubject_langIndices[4])
        | !SFileReadTyped(file, &tempsubject_langIndices[5])
        | !SFileReadTyped(file, &tempsubject_langIndices[6])
        | !SFileReadTyped(file, &tempsubject_langIndices[7])
        | !SFileReadTyped(file, &tempsubject_langIndices[8])
        | !SFileReadTyped(file, &tempsubject_langIndices[9])
        | !SFileReadTyped(file, &tempsubject_langIndices[10])
        | !SFileReadTyped(file, &tempsubject_langIndices[11])
        | !SFileReadTyped(file, &tempsubject_langIndices[12])
        | !SFileReadTyped(file, &tempsubject_langIndices[13])
        | !SFileReadTyped(file, &tempsubject_langIndices[14])
        | !SFileReadTyped(file, &tempsubject_langIndices[15])
        | !SFileReadTyped(file, &tempsubject_flag)
        | !SFileReadTyped(file, &tempbody_langIndices[0])
        | !SFileReadTyped(file, &tempbody_langIndices[1])
        | !SFileReadTyped(file, &tempbody_langIndices[2])
        | !SFileReadTyped(file, &tempbody_langIndices[3])
        | !SFileReadTyped(file, &tempbody_langIndices[4])
        | !SFileReadTyped(file, &tempbody_langIndices[5])
        | !SFileReadTyped(file, &tempbody_langIndices[6])
        | !SFileReadTyped(file, &tempbody_langIndices[7])
        | !SFileReadTyped(file, &tempbody_langIndices[8])
        | !SFileReadTyped(file, &tempbody_langIndices[9])
        | !SFileReadTyped(file, &tempbody_langIndices[10])
        | !SFileReadTyped(file, &tempbody_langIndices[11])
        | !SFileReadTyped(file, &tempbody_langIndices[12])
        | !SFileReadTyped(file, &tempbody_langIndices[13])
        | !SFileReadTyped(file, &tempbody_langIndices[14])
        | !SFileReadTyped(file, &tempbody_langIndices[15])
        | !SFileReadTyped(file, &tempbody_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_subject = &stringBuffer[tempsubject_langIndices[s_locale]];
        this->m_body = &stringBuffer[tempbody_langIndices[s_locale]];
    } else {
        this->m_subject = "";
        this->m_body = "";
    }

    return true;
}
