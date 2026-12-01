#ifndef WOW_SOURCE_DB_REC_GMSURVEYSURVEYSREC_H
#define WOW_SOURCE_DB_REC_GMSURVEYSURVEYSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: questions of a GMSurveySurveys.dbc record.
constexpr int32_t NUM_GM_SURVEY_QUESTIONS = 10;

class GMSurveySurveysRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_questionIds [NUM_GM_SURVEY_QUESTIONS];

    GMSurveySurveysRec();
    ~GMSurveySurveysRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 11;
    }

    static int32_t GetRowSize() {
        return 44;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
