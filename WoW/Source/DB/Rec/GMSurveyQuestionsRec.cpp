#include "WoW/Source/DB/Rec/GMSurveyQuestionsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

GMSurveyQuestionsRec::GMSurveyQuestionsRec() {
}

GMSurveyQuestionsRec::~GMSurveyQuestionsRec() {
}

// VERIFY: bc0f5d86 auto
// OFFSET: 0x008AFE30
const char* GMSurveyQuestionsRec::GetFilename() {
    return "DBFilesClient\\GMSurveyQuestions.dbc";
}

bool GMSurveyQuestionsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempquestion_langIndices[16];
    uint32_t tempquestion_flag;

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempquestion_langIndices[0])
        | !SFileReadTyped(file, &tempquestion_langIndices[1])
        | !SFileReadTyped(file, &tempquestion_langIndices[2])
        | !SFileReadTyped(file, &tempquestion_langIndices[3])
        | !SFileReadTyped(file, &tempquestion_langIndices[4])
        | !SFileReadTyped(file, &tempquestion_langIndices[5])
        | !SFileReadTyped(file, &tempquestion_langIndices[6])
        | !SFileReadTyped(file, &tempquestion_langIndices[7])
        | !SFileReadTyped(file, &tempquestion_langIndices[8])
        | !SFileReadTyped(file, &tempquestion_langIndices[9])
        | !SFileReadTyped(file, &tempquestion_langIndices[10])
        | !SFileReadTyped(file, &tempquestion_langIndices[11])
        | !SFileReadTyped(file, &tempquestion_langIndices[12])
        | !SFileReadTyped(file, &tempquestion_langIndices[13])
        | !SFileReadTyped(file, &tempquestion_langIndices[14])
        | !SFileReadTyped(file, &tempquestion_langIndices[15])
        | !SFileReadTyped(file, &tempquestion_flag)) {
        return false;
    }

    if (stringBuffer) {
        this->m_question = &stringBuffer[tempquestion_langIndices[s_locale]];
    } else {
        this->m_question = "";
    }

    return true;
}
