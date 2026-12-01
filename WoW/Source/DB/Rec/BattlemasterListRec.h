#ifndef WOW_SOURCE_DB_REC_BATTLEMASTERLISTREC_H
#define WOW_SOURCE_DB_REC_BATTLEMASTERLISTREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: maps of a BattlemasterList.dbc record.
constexpr int32_t NUM_BATTLEMASTER_LIST_MAPS = 8;

// BattlemasterList.dbc IDs the client special-cases.
enum BATTLEMASTER_LIST_ID : int32_t {
    // Random battleground queue: the joined map comes from the queue data (NPC_PVPQUEUE_ANYWHERE).
    BATTLEMASTER_LIST_RANDOM_BATTLEGROUND = 32,
};

class BattlemasterListRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_mapID [NUM_BATTLEMASTER_LIST_MAPS];
    /* 0024 */ int32_t m_instanceType;
    /* 0028 */ int32_t m_groupsAllowed;
    /* 002C */ const char* m_name;
    /* 0030 */ int32_t m_maxGroupSize;
    /* 0034 */ int32_t m_holidayWorldState;
    /* 0038 */ int32_t m_minLevel;
    /* 003C */ int32_t m_maxLevel;

    BattlemasterListRec();
    ~BattlemasterListRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 32;
    }

    static int32_t GetRowSize() {
        return 128;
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
