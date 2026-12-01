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
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_fromTaxiNode)
        | !SFileReadTyped(file, &this->m_toTaxiNode)
        | !SFileReadTyped(file, &this->m_cost)) {
        return false;
    }

    return true;
}
