#ifndef WOW_SOURCE_DB_REC_CINEMATICSEQUENCESREC_H
#define WOW_SOURCE_DB_REC_CINEMATICSEQUENCESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: cameras of a CinematicSequences.dbc record.
constexpr int32_t NUM_CINEMATIC_SEQUENCE_CAMERAS = 8;

class CinematicSequencesRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_soundID;
    /* 0008 */ int32_t m_camera [NUM_CINEMATIC_SEQUENCE_CAMERAS];

    CinematicSequencesRec();
    ~CinematicSequencesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 10;
    }

    static int32_t GetRowSize() {
        return 40;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_ID;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
