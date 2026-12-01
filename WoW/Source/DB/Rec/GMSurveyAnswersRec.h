#ifndef WOW_SOURCE_DB_REC_GMSURVEYANSWERSREC_H
#define WOW_SOURCE_DB_REC_GMSURVEYANSWERSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class GMSurveyAnswersRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_sortIndex;
    /* 0008 */ int32_t m_gmsurveyQuestionID;
    /* 000C */ const char* m_answer;

    GMSurveyAnswersRec();
    ~GMSurveyAnswersRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 20;
    }

    static int32_t GetRowSize() {
        return 80;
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
