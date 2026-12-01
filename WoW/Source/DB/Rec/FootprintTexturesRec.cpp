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
    uint32_t tempFootstepFilenameIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempFootstepFilenameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_FootstepFilename = &stringBuffer[tempFootstepFilenameIndices[0]];
    } else {
        this->m_FootstepFilename = "";
    }

    return true;
}
