#include "WoW/Source/DB/Rec/Cfg_ConfigsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

Cfg_ConfigsRec::Cfg_ConfigsRec() {
}

Cfg_ConfigsRec::~Cfg_ConfigsRec() {
}

// VERIFY: d11d1835 auto
// OFFSET: 0x008AAD90
const char* Cfg_ConfigsRec::GetFilename() {
    return "DBFilesClient\\Cfg_Configs.dbc";
}

// VERIFY: ddfb4f4a manual
// OFFSET: 0x008B72B0
bool Cfg_ConfigsRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_realmType)
        | !SFileReadTyped(file, &this->m_playerKillingAllowed)
        | !SFileReadTyped(file, &this->m_roleplaying)) {
        return false;
    }

    return true;
}
