#include "WoW/Source/DB/Rec/CharHairGeosetsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

CharHairGeosetsRec::CharHairGeosetsRec() {
}

CharHairGeosetsRec::~CharHairGeosetsRec() {
}

// VERIFY: f6818543 auto
// OFFSET: 0x008AAE00
const char* CharHairGeosetsRec::GetFilename() {
    return "DBFilesClient\\CharHairGeosets.dbc";
}

// VERIFY: ced97cbd manual
// OFFSET: 0x008B5200
bool CharHairGeosetsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_raceID)
        | !SFileReadTyped(file, &this->m_sexID)
        | !SFileReadTyped(file, &this->m_variationID)
        | !SFileReadTyped(file, &this->m_geosetID)
        | !SFileReadTyped(file, &this->m_showscalp)) {
        return false;
    }

    return true;
}
