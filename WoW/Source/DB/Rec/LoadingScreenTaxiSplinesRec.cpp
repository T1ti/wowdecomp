#include "WoW/Source/DB/Rec/LoadingScreenTaxiSplinesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LoadingScreenTaxiSplinesRec::LoadingScreenTaxiSplinesRec() {
}

LoadingScreenTaxiSplinesRec::~LoadingScreenTaxiSplinesRec() {
}

// VERIFY: cabcf3fb auto
// OFFSET: 0x008B2BF0
const char* LoadingScreenTaxiSplinesRec::GetFilename() {
    return "DBFilesClient\\LoadingScreenTaxiSplines.dbc";
}

// VERIFY: 19351ca8 manual
// OFFSET: 0x008B2C00
bool LoadingScreenTaxiSplinesRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_pathID)
        | !SFileReadTyped(file, &this->m_locx)
        | !SFileReadTyped(file, &this->m_locy)
        | !SFileReadTyped(file, &this->m_legIndex)) {
        return false;
    }

    return true;
}
