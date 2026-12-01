#include "WoW/Source/DB/Rec/GemPropertiesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

GemPropertiesRec::GemPropertiesRec() {
}

GemPropertiesRec::~GemPropertiesRec() {
}

// VERIFY: 51f3d8a1 auto
// OFFSET: 0x008AFDE0
const char* GemPropertiesRec::GetFilename() {
    return "DBFilesClient\\GemProperties.dbc";
}

bool GemPropertiesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_enchantID)
        | !SFileReadTyped(file, &this->m_maxcountInv)
        | !SFileReadTyped(file, &this->m_maxcountItem)
        | !SFileReadTyped(file, &this->m_type)) {
        return false;
    }

    return true;
}
