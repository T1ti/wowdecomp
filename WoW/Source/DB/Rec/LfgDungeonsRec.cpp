#include "WoW/Source/DB/Rec/LfgDungeonsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

LfgDungeonsRec::LfgDungeonsRec() {
}

LfgDungeonsRec::~LfgDungeonsRec() {
}

// VERIFY: a5db0432 auto
// OFFSET: 0x008B1FE0
const char* LfgDungeonsRec::GetFilename() {
    return "DBFilesClient\\LfgDungeons.dbc";
}

// VERIFY: 0317313f auto
// OFFSET: 0x008B1FF0
bool LfgDungeonsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t temptextureFilenameIndices[1];
    uint32_t tempdescription_langIndices[16];
    uint32_t tempdescription_flag;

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
        | !SFileReadTyped(file, &this->m_minLevel)
        | !SFileReadTyped(file, &this->m_maxLevel)
        | !SFileReadTyped(file, &this->m_targetLevel)
        | !SFileReadTyped(file, &this->m_targetLevelMin)
        | !SFileReadTyped(file, &this->m_targetLevelMax)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &this->m_difficulty)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_typeID)
        | !SFileReadTyped(file, &this->m_faction)
        | !SFileReadTyped(file, &temptextureFilenameIndices[0])
        | !SFileReadTyped(file, &this->m_expansionLevel)
        | !SFileReadTyped(file, &this->m_orderIndex)
        | !SFileReadTyped(file, &this->m_groupID)
        | !SFileReadTyped(file, &tempdescription_langIndices[0])
        | !SFileReadTyped(file, &tempdescription_langIndices[1])
        | !SFileReadTyped(file, &tempdescription_langIndices[2])
        | !SFileReadTyped(file, &tempdescription_langIndices[3])
        | !SFileReadTyped(file, &tempdescription_langIndices[4])
        | !SFileReadTyped(file, &tempdescription_langIndices[5])
        | !SFileReadTyped(file, &tempdescription_langIndices[6])
        | !SFileReadTyped(file, &tempdescription_langIndices[7])
        | !SFileReadTyped(file, &tempdescription_langIndices[8])
        | !SFileReadTyped(file, &tempdescription_langIndices[9])
        | !SFileReadTyped(file, &tempdescription_langIndices[10])
        | !SFileReadTyped(file, &tempdescription_langIndices[11])
        | !SFileReadTyped(file, &tempdescription_langIndices[12])
        | !SFileReadTyped(file, &tempdescription_langIndices[13])
        | !SFileReadTyped(file, &tempdescription_langIndices[14])
        | !SFileReadTyped(file, &tempdescription_langIndices[15])
        | !SFileReadTyped(file, &tempdescription_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_textureFilename = &stringBuffer[temptextureFilenameIndices[0]];
        this->m_description = &stringBuffer[tempdescription_langIndices[s_locale]];
    } else {
        this->m_name = "";
        this->m_textureFilename = "";
        this->m_description = "";
    }

    return true;
}
