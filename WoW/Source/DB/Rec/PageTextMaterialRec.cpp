#include "WoW/Source/DB/Rec/PageTextMaterialRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

PageTextMaterialRec::PageTextMaterialRec() {
}

PageTextMaterialRec::~PageTextMaterialRec() {
}

// VERIFY: 2dbeb3ae auto
// OFFSET: 0x008B4CA0
const char* PageTextMaterialRec::GetFilename() {
    return "DBFilesClient\\PageTextMaterial.dbc";
}

bool PageTextMaterialRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempnameIndices[0])) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
    } else {
        this->m_name = "";
    }

    return true;
}
