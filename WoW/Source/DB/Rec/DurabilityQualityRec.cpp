#include "WoW/Source/DB/Rec/DurabilityQualityRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

DurabilityQualityRec::DurabilityQualityRec() {
}

DurabilityQualityRec::~DurabilityQualityRec() {
}

// VERIFY: e635c809 auto
// OFFSET: 0x008AEDB0
const char* DurabilityQualityRec::GetFilename() {
    return "DBFilesClient\\DurabilityQuality.dbc";
}

bool DurabilityQualityRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_data)) {
        return false;
    }

    return true;
}
