#include "WoW/Source/DB/Rec/gtBarberShopCostBaseRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

gtBarberShopCostBaseRec::gtBarberShopCostBaseRec() {
}

gtBarberShopCostBaseRec::~gtBarberShopCostBaseRec() {
}

// VERIFY: f99fb6f7 auto
// OFFSET: 0x008AFF80
const char* gtBarberShopCostBaseRec::GetFilename() {
    return "DBFilesClient\\gtBarberShopCostBase.dbc";
}

bool gtBarberShopCostBaseRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_data)) {
        return false;
    }

    return true;
}
