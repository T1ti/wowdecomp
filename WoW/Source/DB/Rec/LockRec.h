#ifndef WOW_SOURCE_DB_REC_LOCKREC_H
#define WOW_SOURCE_DB_REC_LOCKREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Lock.dbc key discriminators; m_Index has a different domain for each type.
// https://github.com/TrinityCore/TrinityCore/blob/3.3.5/src/server/shared/SharedDefines.h
enum LOCK_KEY_TYPE : int32_t {
    LOCK_KEY_NONE = 0,
    LOCK_KEY_ITEM = 1,
    LOCK_KEY_SKILL = 2,
    LOCK_KEY_SPELL = 3,
};

// Lock.dbc action IDs as tested by CGGameObject_C::IsValidOpenAction.
// Action 4 requires the destroyed display state; its meaning is unresolved.
enum LOCK_ACTION : int32_t {
    // Local search sentinel; IsValidOpenAction keeps its native fallback.
    LOCK_ACTION_NOT_FOUND = -1,
    LOCK_ACTION_OPEN = 0,
    LOCK_ACTION_UNLOCK = 1,
    LOCK_ACTION_CLOSE = 2,
    LOCK_ACTION_OPEN_IGNORE_LOCK = 3,
    LOCK_ACTION_UNKNOWN_4 = 4,
};

constexpr int32_t NUM_LOCK_KEYS = 8;

class LockRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ LOCK_KEY_TYPE m_type [NUM_LOCK_KEYS];
    /* 0024 */ int32_t m_Index [NUM_LOCK_KEYS];
    /* 0044 */ int32_t m_Skill [NUM_LOCK_KEYS];
    /* 0064 */ LOCK_ACTION m_Action [NUM_LOCK_KEYS];

    LockRec();
    ~LockRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 33;
    }

    static int32_t GetRowSize() {
        return 132;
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

// INLINED (name inferred): a lock without a skill value takes it from the level of the object or item.
inline int32_t GetLockRequiredSkill(const LockRec& lock, int32_t index, int32_t level) {
    return lock.m_Skill[index] ? lock.m_Skill[index] : 5 * level;
}

#endif
