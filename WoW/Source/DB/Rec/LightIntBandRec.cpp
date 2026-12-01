#include "WoW/Source/DB/Rec/LightIntBandRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LightIntBandRec::LightIntBandRec() {
}

LightIntBandRec::~LightIntBandRec() {
}

// VERIFY: bf18bcf3 auto
// OFFSET: 0x008BE100
const char* LightIntBandRec::GetFilename() {
    return "DBFilesClient\\LightIntBand.dbc";
}

bool LightIntBandRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_num)
        | !SFileReadTyped(file, &this->m_time)
        | !SFileReadTyped(file, &this->m_data)) {
        return false;
    }

    return true;
}
