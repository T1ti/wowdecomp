#include "WoW/Source/DB/Rec/TaxiPathNodeRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

TaxiPathNodeRec::TaxiPathNodeRec() {
}

TaxiPathNodeRec::~TaxiPathNodeRec() {
}

// VERIFY: 78f6f62f auto
// OFFSET: 0x008BA170
const char* TaxiPathNodeRec::GetFilename() {
    return "DBFilesClient\\TaxiPathNode.dbc";
}

// VERIFY: 7dbb2de8 auto
// OFFSET: 0x008BA5B0
bool TaxiPathNodeRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_PathID)
        | !SFileReadTyped(file, &this->m_NodeIndex)
        | !SFileReadTyped(file, &this->m_ContinentID)
        | !SFileReadTyped(file, &this->m_loc[0])
        | !SFileReadTyped(file, &this->m_loc[1])
        | !SFileReadTyped(file, &this->m_loc[2])
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_delay)
        | !SFileReadTyped(file, &this->m_arrivalEventID)
        | !SFileReadTyped(file, &this->m_departureEventID)) {
        return false;
    }

    return true;
}
