#include "WoW/Source/DB/Rec/UnitBloodLevelsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

UnitBloodLevelsRec::UnitBloodLevelsRec() {
}

UnitBloodLevelsRec::~UnitBloodLevelsRec() {
}

// VERIFY: 22cd7205 auto
// OFFSET: 0x008BA740
const char* UnitBloodLevelsRec::GetFilename() {
    return "DBFilesClient\\UnitBloodLevels.dbc";
}

bool UnitBloodLevelsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_violencelevel)) {
        return false;
    }

    return true;
}
