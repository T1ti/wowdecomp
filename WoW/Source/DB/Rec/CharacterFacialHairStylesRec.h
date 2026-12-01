#ifndef WOW_SOURCE_DB_REC_CHARACTERFACIALHAIRSTYLESREC_H
#define WOW_SOURCE_DB_REC_CHARACTERFACIALHAIRSTYLESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class CharacterFacialHairStylesRec {
    public:
    enum GEOSET_INDEX : int32_t {
        BEARD = 0,
        MOUSTACHE = 1,
        SIDEBURN = 2,
        FACIAL_JEWELRY = 3,
        EYE_EFFECTS = 4,
        COUNT = 5,
    };

    /* 0000 */ int32_t m_raceID;
    /* 0004 */ int32_t m_sexID;
    /* 0008 */ int32_t m_variationID;
    /* 000C */ int32_t m_geoset [GEOSET_INDEX::COUNT];
    /* 0020 */ int32_t m_generatedID;

    CharacterFacialHairStylesRec();
    ~CharacterFacialHairStylesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 8;
    }

    static int32_t GetRowSize() {
        return 32;
    }

    static bool NeedIDAssigned() {
        return true;
    }

    int32_t GetID() const {
        return this->m_generatedID;
    }

    void SetID(int32_t id) {
        this->m_generatedID = id;
    }
};

#endif
