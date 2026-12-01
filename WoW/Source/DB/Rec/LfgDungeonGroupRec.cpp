#include "WoW/Source/DB/Rec/LfgDungeonGroupRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

LfgDungeonGroupRec::LfgDungeonGroupRec() {
}

LfgDungeonGroupRec::~LfgDungeonGroupRec() {
}

// VERIFY: 4073fb01 auto
// OFFSET: 0x008B1CF0
const char* LfgDungeonGroupRec::GetFilename() {
    return "DBFilesClient\\LfgDungeonGroup.dbc";
}

// VERIFY: 9f35793d auto
// OFFSET: 0x008B1D00
bool LfgDungeonGroupRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempname_langIndices[0])
        | !SFileReadTyped(file, &tempname_langIndices[1])
        | !SFileReadTyped(file, &tempname_langIndices[2])
        | !SFileReadTyped(file, &tempname_langIndices[3])
        | !SFileReadTyped(file, &tempname_langIndices[4])
        | !SFileReadTyped(file, &tempname_langIndices[5])
        | !SFileReadTyped(file, &tempname_langIndices[6])
        | !SFileReadTyped(file, &tempname_langIndices[7])
        | !SFileReadTyped(file, &tempname_langIndices[8])
        | !SFileReadTyped(file, &tempname_langIndices[9])
        | !SFileReadTyped(file, &tempname_langIndices[10])
        | !SFileReadTyped(file, &tempname_langIndices[11])
        | !SFileReadTyped(file, &tempname_langIndices[12])
        | !SFileReadTyped(file, &tempname_langIndices[13])
        | !SFileReadTyped(file, &tempname_langIndices[14])
        | !SFileReadTyped(file, &tempname_langIndices[15])
        | !SFileReadTyped(file, &tempname_flag)
        | !SFileReadTyped(file, &this->m_orderIndex)
        | !SFileReadTyped(file, &this->m_parentGroupID)
        | !SFileReadTyped(file, &this->m_typeID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_name = "";
    }

    return true;
}
