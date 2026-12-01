#include "WoW/Source/DB/Rec/VehicleUIIndicatorRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

VehicleUIIndicatorRec::VehicleUIIndicatorRec() {
}

VehicleUIIndicatorRec::~VehicleUIIndicatorRec() {
}

// VERIFY: 576f72d8 auto
// OFFSET: 0x008A8350
const char* VehicleUIIndicatorRec::GetFilename() {
    return "DBFilesClient\\VehicleUIIndicator.dbc";
}

bool VehicleUIIndicatorRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempbackgroundTextureIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempbackgroundTextureIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_backgroundTexture = &stringBuffer[tempbackgroundTextureIndices[0]];
    } else {
        this->m_backgroundTexture = "";
    }

    return true;
}
