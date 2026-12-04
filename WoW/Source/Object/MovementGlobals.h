#ifndef WOW_SOURCE_OBJECT_MOVEMENTGLOBALS_H
#define WOW_SOURCE_OBJECT_MOVEMENTGLOBALS_H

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

    /* 0000 */ char logFileName [260];
    /* 0104 */ FILE* movementLog;
    /* 0108 */ FILE* fallingLog;
    /* 010C */ uint32_t unknown_010C;
    /* 0110 */ uint32_t unknown_0110;
    /* 0114 */ uint32_t unknown_0114;
    /* 0118 */ TSList<CMovement_C, TSGetExplicitLink<CMovement_C> > movers;
    /* 0124 */ uint32_t m_flags; // FLAGS
    private:
    /* 0128 */ uint32_t lastUpdateTime;

    public:
    /* 012C */ uint32_t currUpdateTime; // 3.0.2 assert "int(currUpdateTime - time) >= 0"; 4.1 CMovement_C::GetCurrUpdateTime
    /* 0130 */ uint32_t m_transportTime;
    /* 0134 */ uint32_t m_hasTransportTime2;
    /* 0138 */ uint32_t m_transportTime2;
    private:
    /* 013C */ uint32_t m_nextHeartBeatTime; // (inferred)
#if defined(WOWDECOMP_ASSERTIONS)
    public:
    // Assertion builds only (12213 keeps them right after the heartbeat time and zeroes them in MovementInitialize).
    /* 0140 */ const char* m_nextHeartBeatFile; // (inferred)
    /* 0144 */ int32_t m_nextHeartBeatLine; // (inferred)
#endif

    public:
    // INLINED
    uint32_t GetLastUpdateTime() const {
        return this->lastUpdateTime;
    }

    // INLINED
    void SetLastUpdateTime(uint32_t time) { // (inferred)
        this->lastUpdateTime = time;
    }

    // INLINED: asserted at MovementGlobals.h:37 in 12213, where it writes currUpdateTime against lastUpdateTime
    // (MovementInitialize, MoveUnits and ExecuteMovement).
    void SetCurrUpdateTime(uint32_t time) { // (inferred)
        STORM_ASSERT(!(this->m_flags & FLAG_INITIALIZED) || static_cast<int32_t>(time - this->lastUpdateTime) >= 0); // 12213: "!initialized || (int(time - lastUpdateTime) >= 0)"
        this->currUpdateTime = time;
    }

    // INLINED
    uint32_t GetNextHeartBeatTime() const {
        return this->m_nextHeartBeatTime;
    }

    // INLINED
#if defined(WOWDECOMP_ASSERTIONS)
    // Assertion builds also record who set the time, for ExecuteMovement's "Heart beat time fell behind" report
    // (12213 stores __FILE__/__LINE__ next to it; the default arguments stand in for its macro).
    void SetNextHeartBeatTime(uint32_t time, const char* fileName = __builtin_FILE(), int32_t lineNumber = __builtin_LINE()) { // (inferred)
        this->m_nextHeartBeatTime = time;
        this->m_nextHeartBeatFile = fileName;
        this->m_nextHeartBeatLine = lineNumber;
    }
#else
    void SetNextHeartBeatTime(uint32_t time) { // (inferred)
        this->m_nextHeartBeatTime = time;
    }
#endif

    CMovementGlobals();
    ~CMovementGlobals();
};

#endif
