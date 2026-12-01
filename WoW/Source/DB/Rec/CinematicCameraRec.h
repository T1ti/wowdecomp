#ifndef WOW_SOURCE_DB_REC_CINEMATICCAMERAREC_H
#define WOW_SOURCE_DB_REC_CINEMATICCAMERAREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class CinematicCameraRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_model;
    /* 0008 */ int32_t m_soundID;
    /* 000C */ float m_origin [3];
    /* 0018 */ float m_originFacing;

    CinematicCameraRec();
    ~CinematicCameraRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 7;
    }

    static int32_t GetRowSize() {
        return 28;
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
