#include "WoW/Source/DB/Rec/ItemSubClassRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

ItemSubClassRec::ItemSubClassRec() {
}

ItemSubClassRec::~ItemSubClassRec() {
}

// VERIFY: dbf5b208 auto
// OFFSET: 0x008B12D0
const char* ItemSubClassRec::GetFilename() {
    return "DBFilesClient\\ItemSubClass.dbc";
}

// VERIFY: 988cfb78 auto
// OFFSET: 0x008B12E0
bool ItemSubClassRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempdisplayName_langIndices[16];
    uint32_t tempdisplayName_flag;
    uint32_t tempverboseName_langIndices[16];
    uint32_t tempverboseName_flag;

    if (!SFileReadTyped(file, &this->m_classID)
        | !SFileReadTyped(file, &this->m_subClassID)
        | !SFileReadTyped(file, &this->m_prerequisiteProficiency)
        | !SFileReadTyped(file, &this->m_postrequisiteProficiency)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_displayFlags)
        | !SFileReadTyped(file, &this->m_weaponParrySeq)
        | !SFileReadTyped(file, &this->m_weaponReadySeq)
        | !SFileReadTyped(file, &this->m_weaponAttackSeq)
        | !SFileReadTyped(file, &this->m_WeaponSwingSize)
        | !SFileReadTyped(file, &tempdisplayName_langIndices[0])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[1])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[2])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[3])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[4])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[5])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[6])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[7])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[8])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[9])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[10])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[11])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[12])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[13])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[14])
        | !SFileReadTyped(file, &tempdisplayName_langIndices[15])
        | !SFileReadTyped(file, &tempdisplayName_flag)
        | !SFileReadTyped(file, &tempverboseName_langIndices[0])
        | !SFileReadTyped(file, &tempverboseName_langIndices[1])
        | !SFileReadTyped(file, &tempverboseName_langIndices[2])
        | !SFileReadTyped(file, &tempverboseName_langIndices[3])
        | !SFileReadTyped(file, &tempverboseName_langIndices[4])
        | !SFileReadTyped(file, &tempverboseName_langIndices[5])
        | !SFileReadTyped(file, &tempverboseName_langIndices[6])
        | !SFileReadTyped(file, &tempverboseName_langIndices[7])
        | !SFileReadTyped(file, &tempverboseName_langIndices[8])
        | !SFileReadTyped(file, &tempverboseName_langIndices[9])
        | !SFileReadTyped(file, &tempverboseName_langIndices[10])
        | !SFileReadTyped(file, &tempverboseName_langIndices[11])
        | !SFileReadTyped(file, &tempverboseName_langIndices[12])
        | !SFileReadTyped(file, &tempverboseName_langIndices[13])
        | !SFileReadTyped(file, &tempverboseName_langIndices[14])
        | !SFileReadTyped(file, &tempverboseName_langIndices[15])
        | !SFileReadTyped(file, &tempverboseName_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_displayName_lang = &stringBuffer[tempdisplayName_langIndices[s_locale]];
        this->m_verboseName_lang = &stringBuffer[tempverboseName_langIndices[s_locale]];
    } else {
        this->m_displayName_lang = "";
        this->m_verboseName_lang = "";
    }

    return true;
}
