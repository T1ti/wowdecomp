#include "WoW/Source/DB/Rec/GMSurveySurveysRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

GMSurveySurveysRec::GMSurveySurveysRec() {
}

GMSurveySurveysRec::~GMSurveySurveysRec() {
}

// VERIFY: 9720fafd auto
// OFFSET: 0x008AFE40
const char* GMSurveySurveysRec::GetFilename() {
    return "DBFilesClient\\GMSurveySurveys.dbc";
}

// VERIFY: 0111dfdf auto
// OFFSET: 0x008AFE50
bool GMSurveySurveysRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_questionIds)) {
        return false;
    }

    return true;
}
