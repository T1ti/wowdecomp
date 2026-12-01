#ifndef WOW_SOURCE_DB_REC_CAMERASHAKESREC_H
#define WOW_SOURCE_DB_REC_CAMERASHAKESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;
enum CGCameraShakeType : int32_t;
enum CGCameraDir : int32_t;

class CameraShakesRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ CGCameraShakeType m_shakeType;
    /* 0008 */ CGCameraDir m_direction;
    /* 000C */ float m_amplitude;
    /* 0010 */ float m_frequency;
    /* 0014 */ float m_duration;
    /* 0018 */ float m_phase;
    /* 001C */ float m_coefficient;

    CameraShakesRec();
    ~CameraShakesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 8;
    }

    static int32_t GetRowSize() {
        return 32;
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
