#include "WoW/Source/DB/Rec/HelmetGeosetVisDataRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

HelmetGeosetVisDataRec::HelmetGeosetVisDataRec() {
}

HelmetGeosetVisDataRec::~HelmetGeosetVisDataRec() {
}

// VERIFY: 8bbe5b41 auto
// OFFSET: 0x008B0060
const char* HelmetGeosetVisDataRec::GetFilename() {
    return "DBFilesClient\\HelmetGeosetVisData.dbc";
}

// VERIFY: 522798f8 auto
// OFFSET: 0x008B0070
bool HelmetGeosetVisDataRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_hideGeoset)) {
        return false;
    }

    return true;
}
