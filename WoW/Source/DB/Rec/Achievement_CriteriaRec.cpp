#include "WoW/Source/DB/Rec/Achievement_CriteriaRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

Achievement_CriteriaRec::Achievement_CriteriaRec() {
}

Achievement_CriteriaRec::~Achievement_CriteriaRec() {
}

// VERIFY: 3fed5d5e auto
// OFFSET: 0x008A8CB0
const char* Achievement_CriteriaRec::GetFilename() {
    return "DBFilesClient\\Achievement_Criteria.dbc";
}

// VERIFY: 578704de auto
// OFFSET: 0x008A8CC0
bool Achievement_CriteriaRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempdescription_langIndices[16];
    uint32_t tempdescription_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_achievementID)
        | !SFileReadTyped(file, &this->m_type)
        | !SFileReadTyped(file, &this->m_assetID)
        | !SFileReadTyped(file, &this->m_quantity)
        | !SFileReadTyped(file, &this->m_startEvent)
        | !SFileReadTyped(file, &this->m_startAsset)
        | !SFileReadTyped(file, &this->m_failEvent)
        | !SFileReadTyped(file, &this->m_failAsset)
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
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_timerStartEvent)
        | !SFileReadTyped(file, &this->m_timerAssetID)
        | !SFileReadTyped(file, &this->m_timerTime)
        | !SFileReadTyped(file, &this->m_uiOrder)) {
        return false;
    }

    if (stringBuffer) {
        this->m_description = &stringBuffer[tempdescription_langIndices[s_locale]];
    } else {
        this->m_description = "";
    }

    return true;
}
