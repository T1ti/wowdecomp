#include "WoW/Source/DB/Rec/FootprintTexturesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

FootprintTexturesRec::FootprintTexturesRec() {
}

FootprintTexturesRec::~FootprintTexturesRec() {
}

// VERIFY: cff07304 auto
// OFFSET: 0x008AF9E0
const char* FootprintTexturesRec::GetFilename() {
    return "DBFilesClient\\FootprintTextures.dbc";
}

bool FootprintTexturesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempfootstepFilenameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempfootstepFilenameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_footstepFilename = &stringBuffer[tempfootstepFilenameIndices[0]];
    } else {
        this->m_footstepFilename = "";
    }

    return true;
}
