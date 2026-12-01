#include "WoW/Source/DB/Rec/CharSectionsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CharSectionsRec::CharSectionsRec() {
}

CharSectionsRec::~CharSectionsRec() {
}

// VERIFY: 96d2e822 auto
// OFFSET: 0x008BCC10
const char* CharSectionsRec::GetFilename() {
    return "DBFilesClient\\CharSections.dbc";
}

// VERIFY: e4364a8f manual
// OFFSET: 0x008BCC20
bool CharSectionsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextureNameIndices[3];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_raceID)
        | !SFileReadTyped(file, &this->m_sexID)
        | !SFileReadTyped(file, &this->m_baseSection)
        | !SFileReadTyped(file, &temptextureNameIndices[0])
        | !SFileReadTyped(file, &temptextureNameIndices[1])
        | !SFileReadTyped(file, &temptextureNameIndices[2])
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_variationIndex)
        | !SFileReadTyped(file, &this->m_colorIndex)) {
        return false;
    }

    if (stringBuffer) {
        this->m_textureName[0] = &stringBuffer[temptextureNameIndices[0]];
        this->m_textureName[1] = &stringBuffer[temptextureNameIndices[1]];
        this->m_textureName[2] = &stringBuffer[temptextureNameIndices[2]];
    } else {
        this->m_textureName[0] = "";
        this->m_textureName[1] = "";
        this->m_textureName[2] = "";
    }

    return true;
}
