#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

LiquidMaterialRec::LiquidMaterialRec() {
}

LiquidMaterialRec::~LiquidMaterialRec() {
}

// VERIFY: c7c6fa39 auto
// OFFSET: 0x008B2A90
const char* LiquidMaterialRec::GetFilename() {
    return "DBFilesClient\\LiquidMaterial.dbc";
}

bool LiquidMaterialRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_lvf)
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    return true;
}
