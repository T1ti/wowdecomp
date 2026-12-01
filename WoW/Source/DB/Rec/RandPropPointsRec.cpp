#include "WoW/Source/DB/Rec/RandPropPointsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

RandPropPointsRec::RandPropPointsRec() {
}

RandPropPointsRec::~RandPropPointsRec() {
}

// VERIFY: 655a04e0 auto
// OFFSET: 0x008B5310
const char* RandPropPointsRec::GetFilename() {
    return "DBFilesClient\\RandPropPoints.dbc";
}

// VERIFY: 1ab2e275 manual
// OFFSET: 0x008B5320
bool RandPropPointsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_epic)
        | !SFileReadTyped(file, &this->m_superior)
        | !SFileReadTyped(file, &this->m_good)) {
        return false;
    }

    return true;
}
