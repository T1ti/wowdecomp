#include "WoW/Source/DB/Rec/SheatheSoundLookupsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SheatheSoundLookupsRec::SheatheSoundLookupsRec() {
}

SheatheSoundLookupsRec::~SheatheSoundLookupsRec() {
}

// VERIFY: 9271078b auto
// OFFSET: 0x008B5B70
const char* SheatheSoundLookupsRec::GetFilename() {
    return "DBFilesClient\\SheatheSoundLookups.dbc";
}

// VERIFY: f3af1a8b manual
// OFFSET: 0x008B5B80
bool SheatheSoundLookupsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_classID)
        | !SFileReadTyped(file, &this->m_subclassID)
        | !SFileReadTyped(file, &this->m_material)
        | !SFileReadTyped(file, &this->m_checkMaterial)
        | !SFileReadTyped(file, &this->m_sheatheSound)
        | !SFileReadTyped(file, &this->m_unsheatheSound)) {
        return false;
    }

    return true;
}
