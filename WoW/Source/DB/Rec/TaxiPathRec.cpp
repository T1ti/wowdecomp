#include "WoW/Source/DB/Rec/TaxiPathRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

TaxiPathRec::TaxiPathRec() {
}

TaxiPathRec::~TaxiPathRec() {
}

// VERIFY: ace04574 auto
// OFFSET: 0x008BA180
const char* TaxiPathRec::GetFilename() {
    return "DBFilesClient\\TaxiPath.dbc";
}

bool TaxiPathRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_FromTaxiNode)
        | !SFileReadTyped(file, &this->m_ToTaxiNode)
        | !SFileReadTyped(file, &this->m_Cost)) {
        return false;
    }

    return true;
}
