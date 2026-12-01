#include "WoW/Source/DB/Rec/LightFloatBandRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LightFloatBandRec::LightFloatBandRec() {
}

LightFloatBandRec::~LightFloatBandRec() {
}

// VERIFY: 9c915bb5 auto
// OFFSET: 0x008BE1A0
const char* LightFloatBandRec::GetFilename() {
    return "DBFilesClient\\LightFloatBand.dbc";
}

// VERIFY: 77794b45 manual
// OFFSET: 0x008BE110
bool LightFloatBandRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_num)
        | !SFileReadTyped(file, &this->m_time)
        | !SFileReadTyped(file, &this->m_data)) {
        return false;
    }

    return true;
}
