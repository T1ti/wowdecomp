#include "WoW/Source/DB/Rec/CharacterFacialHairStylesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CharacterFacialHairStylesRec::CharacterFacialHairStylesRec() {
}

CharacterFacialHairStylesRec::~CharacterFacialHairStylesRec() {
}

// VERIFY: e6d77eb4 auto
// OFFSET: 0x008AB490
const char* CharacterFacialHairStylesRec::GetFilename() {
    return "DBFilesClient\\CharacterFacialHairStyles.dbc";
}

// VERIFY: 4e494991 manual
// OFFSET: 0x008AB4A0
bool CharacterFacialHairStylesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_raceID)
        | !SFileReadTyped(file, &this->m_sexID)
        | !SFileReadTyped(file, &this->m_variationID)
        | !SFileReadTyped(file, &this->m_geoset)) {
        return false;
    }

    return true;
}
