#ifndef WOW_SOURCE_DB_REC_ACHIEVEMENT_CRITERIAREC_H
#define WOW_SOURCE_DB_REC_ACHIEVEMENT_CRITERIAREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Achievement_Criteria.dbc flags tested by the client (also returned to Lua).
// PROGRESS_BAR and HIDDEN follow FrameXML ACHIEVEMENT_CRITERIA_*.
enum ACHIEVEMENT_CRITERIA_FLAGS : int32_t {
    ACHIEVEMENT_CRITERIA_FLAG_NONE         = 0x00000000,
    ACHIEVEMENT_CRITERIA_FLAG_PROGRESS_BAR = 0x00000001,
    ACHIEVEMENT_CRITERIA_FLAG_HIDDEN       = 0x00000002,
    // The quantity is a packed date.
    ACHIEVEMENT_CRITERIA_FLAG_IS_DATE      = 0x00000010,
    // The quantity is an amount of copper.
    ACHIEVEMENT_CRITERIA_FLAG_IS_MONEY     = 0x00000020,
};

class Achievement_CriteriaRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_achievementID;
    /* 0008 */ int32_t m_type;
    /* 000C */ int32_t m_assetID;
    /* 0010 */ int32_t m_quantity;
    /* 0014 */ int32_t m_startEvent;
    /* 0018 */ int32_t m_startAsset;
    /* 001C */ int32_t m_failEvent;
    /* 0020 */ int32_t m_failAsset;
    /* 0024 */ const char* m_description;
    /* 0028 */ int32_t m_flags; // ACHIEVEMENT_CRITERIA_FLAGS
    /* 002C */ int32_t m_timerStartEvent;
    /* 0030 */ int32_t m_timerAssetID;
    /* 0034 */ int32_t m_timerTime;
    /* 0038 */ int32_t m_uiOrder;

    Achievement_CriteriaRec();
    ~Achievement_CriteriaRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 31;
    }

    static int32_t GetRowSize() {
        return 124;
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
