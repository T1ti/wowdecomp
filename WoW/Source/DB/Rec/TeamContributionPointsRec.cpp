#include "WoW/Source/DB/Rec/TeamContributionPointsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

TeamContributionPointsRec::TeamContributionPointsRec() {
}

TeamContributionPointsRec::~TeamContributionPointsRec() {
}

// VERIFY: 93076cbe auto
// OFFSET: 0x008BA190
const char* TeamContributionPointsRec::GetFilename() {
    return "DBFilesClient\\TeamContributionPoints.dbc";
}

bool TeamContributionPointsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_data)) {
        return false;
    }

    return true;
}
