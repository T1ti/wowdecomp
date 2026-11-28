#ifndef WOW_SOURCE_OBJECT_CMOVEMENTGLOBALS_H
#define WOW_SOURCE_OBJECT_CMOVEMENTGLOBALS_H

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"

class CMovement_C;

class CMovementGlobals {
    public:
    enum FLAGS : uint32_t {
        FLAG_INITIALIZED = 0x1, // Set by MovementInitialize; lastUpdateTime is valid.
    };

    /* 0000 */ char m_logFileName [260];
    /* 0104 */ FILE* m_movementLog;
    /* 0108 */ FILE* m_fallingLog;
    /* 010C */ uint32_t unknown_010C;
    /* 0110 */ uint32_t unknown_0110;
    /* 0114 */ uint32_t unknown_0114;
    /* 0118 */ TSList<CMovement_C, TSGetExplicitLink<CMovement_C> > m_movers;
    /* 0124 */ uint32_t m_flags; // FLAGS
    private:
    /* 0128 */ uint32_t lastUpdateTime;

    public:
    /* 012C */ uint32_t m_idleTime;
    /* 0130 */ uint32_t m_transportTime;
    /* 0134 */ uint32_t m_hasTransportTime2;
    /* 0138 */ uint32_t m_transportTime2;
    private:
    /* 013C */ uint32_t m_nextHeartBeatTime; // (inferred)

    public:
    // INLINED
    uint32_t GetLastUpdateTime() const {
        return this->lastUpdateTime;
    }

    // INLINED
    void SetLastUpdateTime(uint32_t time) { // (inferred)
        STORM_ASSERT(!(this->m_flags & FLAG_INITIALIZED) || static_cast<int32_t>(time - this->lastUpdateTime) >= 0); // 12213: "!initialized || (int(time - lastUpdateTime) >= 0)"
        this->lastUpdateTime = time;
    }

    // INLINED
    uint32_t GetNextHeartBeatTime() const {
        return this->m_nextHeartBeatTime;
    }

    // INLINED
    void SetNextHeartBeatTime(uint32_t time) { // (inferred)
        this->m_nextHeartBeatTime = time;
    }

    CMovementGlobals();
    ~CMovementGlobals();
};

#endif
