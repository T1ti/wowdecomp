#include "WoW/Source/DB/Rec/GroundEffectDoodadRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

GroundEffectDoodadRec::GroundEffectDoodadRec() {
}

GroundEffectDoodadRec::~GroundEffectDoodadRec() {
}

// VERIFY: 8ed0d168 auto
// OFFSET: 0x008AFEB0
const char* GroundEffectDoodadRec::GetFilename() {
    return "DBFilesClient\\GroundEffectDoodad.dbc";
}

bool GroundEffectDoodadRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempdoodadpathIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempdoodadpathIndices[0])
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    if (stringBuffer) {
        this->m_doodadpath = &stringBuffer[tempdoodadpathIndices[0]];
    } else {
        this->m_doodadpath = "";
    }

    return true;
}
