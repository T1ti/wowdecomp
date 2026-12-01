#include "WoW/Source/DB/Rec/GMSurveyAnswersRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

GMSurveyAnswersRec::GMSurveyAnswersRec() {
}

GMSurveyAnswersRec::~GMSurveyAnswersRec() {
}

// VERIFY: c0f15259 auto
// OFFSET: 0x008AFE10
const char* GMSurveyAnswersRec::GetFilename() {
    return "DBFilesClient\\GMSurveyAnswers.dbc";
}

// VERIFY: d8d8a0a5 auto
// OFFSET: 0x008B53C0
bool GMSurveyAnswersRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempanswer_langIndices[16];
    uint32_t tempanswer_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_sortIndex)
        | !SFileReadTyped(file, &this->m_gmsurveyQuestionID)
        | !SFileReadTyped(file, &tempanswer_langIndices[0])
        | !SFileReadTyped(file, &tempanswer_langIndices[1])
        | !SFileReadTyped(file, &tempanswer_langIndices[2])
        | !SFileReadTyped(file, &tempanswer_langIndices[3])
        | !SFileReadTyped(file, &tempanswer_langIndices[4])
        | !SFileReadTyped(file, &tempanswer_langIndices[5])
        | !SFileReadTyped(file, &tempanswer_langIndices[6])
        | !SFileReadTyped(file, &tempanswer_langIndices[7])
        | !SFileReadTyped(file, &tempanswer_langIndices[8])
        | !SFileReadTyped(file, &tempanswer_langIndices[9])
        | !SFileReadTyped(file, &tempanswer_langIndices[10])
        | !SFileReadTyped(file, &tempanswer_langIndices[11])
        | !SFileReadTyped(file, &tempanswer_langIndices[12])
        | !SFileReadTyped(file, &tempanswer_langIndices[13])
        | !SFileReadTyped(file, &tempanswer_langIndices[14])
        | !SFileReadTyped(file, &tempanswer_langIndices[15])
        | !SFileReadTyped(file, &tempanswer_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_answer = &stringBuffer[tempanswer_langIndices[s_locale]];
    } else {
        this->m_answer = "";
    }

    return true;
}
