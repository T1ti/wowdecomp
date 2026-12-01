#include "WoW/Source/DB/Rec/BattlemasterListRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

BattlemasterListRec::BattlemasterListRec() {
}

BattlemasterListRec::~BattlemasterListRec() {
}

// VERIFY: 63a2fa28 auto
// OFFSET: 0x008AA710
const char* BattlemasterListRec::GetFilename() {
    return "DBFilesClient\\BattlemasterList.dbc";
}

// VERIFY: fd343852 auto
// OFFSET: 0x008AA720
bool BattlemasterListRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &this->m_instanceType)
        | !SFileReadTyped(file, &this->m_groupsAllowed)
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
        | !SFileReadTyped(file, &this->m_maxGroupSize)
        | !SFileReadTyped(file, &this->m_holidayWorldState)
        | !SFileReadTyped(file, &this->m_minLevel)
        | !SFileReadTyped(file, &this->m_maxLevel)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
    } else {
        this->m_name = "";
    }

    return true;
}
