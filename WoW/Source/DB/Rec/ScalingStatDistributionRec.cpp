#include "WoW/Source/DB/Rec/ScalingStatDistributionRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ScalingStatDistributionRec::ScalingStatDistributionRec() {
}

ScalingStatDistributionRec::~ScalingStatDistributionRec() {
}

// VERIFY: 25e758a4 auto
// OFFSET: 0x008B5680
const char* ScalingStatDistributionRec::GetFilename() {
    return "DBFilesClient\\ScalingStatDistribution.dbc";
}

// VERIFY: f0b8d343 manual
// OFFSET: 0x008B5690
bool ScalingStatDistributionRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_statID)
        | !SFileReadTyped(file, &this->m_bonus)
        | !SFileReadTyped(file, &this->m_maxlevel)) {
        return false;
    }

    return true;
}
