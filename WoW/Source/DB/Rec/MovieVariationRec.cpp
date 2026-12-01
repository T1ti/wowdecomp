#include "WoW/Source/DB/Rec/MovieVariationRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

MovieVariationRec::MovieVariationRec() {
}

MovieVariationRec::~MovieVariationRec() {
}

// VERIFY: 7dbd6c65 auto
// OFFSET: 0x008B4800
const char* MovieVariationRec::GetFilename() {
    return "DBFilesClient\\MovieVariation.dbc";
}

bool MovieVariationRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_movieID)
        | !SFileReadTyped(file, &this->m_fileDataID)) {
        return false;
    }

    return true;
}
