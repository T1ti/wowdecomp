#ifndef WOW_SOURCE_DB_REC_GEMPROPERTIESREC_H
#define WOW_SOURCE_DB_REC_GEMPROPERTIESREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Socket colors, as item socket masks and GemProperties m_type; bit i matches s_socketColorNames[i].
enum SOCKET_COLOR : int32_t {
    SOCKET_COLOR_META = 0x1,
    SOCKET_COLOR_RED = 0x2,
    SOCKET_COLOR_YELLOW = 0x4,
    SOCKET_COLOR_BLUE = 0x8,
};

// Inferred name: number of SOCKET_COLOR bits.
constexpr int32_t NUM_SOCKET_COLORS = 4;

class GemPropertiesRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_enchantID;
    /* 0008 */ int32_t m_maxcountInv;
    /* 000C */ int32_t m_maxcountItem;
    /* 0010 */ int32_t m_type; // SOCKET_COLOR

    GemPropertiesRec();
    ~GemPropertiesRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 5;
    }

    static int32_t GetRowSize() {
        return 20;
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
