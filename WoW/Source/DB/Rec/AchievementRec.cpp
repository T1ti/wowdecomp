#include "WoW/Source/DB/Rec/AchievementRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

AchievementRec::AchievementRec() {
}

AchievementRec::~AchievementRec() {
}

// VERIFY: e4636bf3 auto
// OFFSET: 0x008A8360
const char* AchievementRec::GetFilename() {
    return "DBFilesClient\\Achievement.dbc";
}

// VERIFY: 3052a4c9 auto
// OFFSET: 0x008A8370
bool AchievementRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptitle_langIndices[16];
    uint32_t temptitle_flag;
    uint32_t tempdescription_langIndices[16];
    uint32_t tempdescription_flag;
    uint32_t tempreward_langIndices[16];
    uint32_t tempreward_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_faction)
        | !SFileReadTyped(file, &this->m_instanceID)
        | !SFileReadTyped(file, &this->m_supercedes)
        | !SFileReadTyped(file, &temptitle_langIndices[0])
        | !SFileReadTyped(file, &temptitle_langIndices[1])
        | !SFileReadTyped(file, &temptitle_langIndices[2])
        | !SFileReadTyped(file, &temptitle_langIndices[3])
        | !SFileReadTyped(file, &temptitle_langIndices[4])
        | !SFileReadTyped(file, &temptitle_langIndices[5])
        | !SFileReadTyped(file, &temptitle_langIndices[6])
        | !SFileReadTyped(file, &temptitle_langIndices[7])
        | !SFileReadTyped(file, &temptitle_langIndices[8])
        | !SFileReadTyped(file, &temptitle_langIndices[9])
        | !SFileReadTyped(file, &temptitle_langIndices[10])
        | !SFileReadTyped(file, &temptitle_langIndices[11])
        | !SFileReadTyped(file, &temptitle_langIndices[12])
        | !SFileReadTyped(file, &temptitle_langIndices[13])
        | !SFileReadTyped(file, &temptitle_langIndices[14])
        | !SFileReadTyped(file, &temptitle_langIndices[15])
        | !SFileReadTyped(file, &temptitle_flag)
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
        | !SFileReadTyped(file, &tempdescription_flag)
        | !SFileReadTyped(file, &this->m_category)
        | !SFileReadTyped(file, &this->m_points)
        | !SFileReadTyped(file, &this->m_uiOrder)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_iconID)
        | !SFileReadTyped(file, &tempreward_langIndices[0])
        | !SFileReadTyped(file, &tempreward_langIndices[1])
        | !SFileReadTyped(file, &tempreward_langIndices[2])
        | !SFileReadTyped(file, &tempreward_langIndices[3])
        | !SFileReadTyped(file, &tempreward_langIndices[4])
        | !SFileReadTyped(file, &tempreward_langIndices[5])
        | !SFileReadTyped(file, &tempreward_langIndices[6])
        | !SFileReadTyped(file, &tempreward_langIndices[7])
        | !SFileReadTyped(file, &tempreward_langIndices[8])
        | !SFileReadTyped(file, &tempreward_langIndices[9])
        | !SFileReadTyped(file, &tempreward_langIndices[10])
        | !SFileReadTyped(file, &tempreward_langIndices[11])
        | !SFileReadTyped(file, &tempreward_langIndices[12])
        | !SFileReadTyped(file, &tempreward_langIndices[13])
        | !SFileReadTyped(file, &tempreward_langIndices[14])
        | !SFileReadTyped(file, &tempreward_langIndices[15])
        | !SFileReadTyped(file, &tempreward_flag)
        | !SFileReadTyped(file, &this->m_minimumCriteria)
        | !SFileReadTyped(file, &this->m_sharesCriteria)) {
        return false;
    }

    if (stringBuffer) {
        this->m_title = &stringBuffer[temptitle_langIndices[s_locale]];
        this->m_description = &stringBuffer[tempdescription_langIndices[s_locale]];
        this->m_reward = &stringBuffer[tempreward_langIndices[s_locale]];
    } else {
        this->m_title = "";
        this->m_description = "";
        this->m_reward = "";
    }

    return true;
}
