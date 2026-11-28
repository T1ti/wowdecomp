#ifndef WOW_SOURCE_OBJECT_CPLAYERMOVEEVENT_H
#define WOW_SOURCE_OBJECT_CPLAYERMOVEEVENT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/Object/Types.h"
#include "WoW/Source/Object/WGUID.h"

class CMovementStatus;

class CPlayerMoveEvent {
    public:
    /* 0000 */ TSLink<CPlayerMoveEvent> link;
    /* 0008 */ uint32_t eventTime;
    /* 000C */ PLAYER_MOVE_EVT eventId;
    /* 0010 */ C3Vector position;
    /* 001C */ float facing;
    /* 0020 */ float pitch;
    /* 0024 */ uint32_t unknown_0024;
    /* 0028 */ WOWGUID transportGuid;
    /* 0030 */ uint32_t moveFlags; // MovementFlags
    /* 0034 */ uint16_t moveExtraFlags; // MovementFlags2
    /* 0036 */ uint16_t unknown_0036;
    /* 0038 */ uint32_t fallTime;
    /* 003C */ float value;
    /* 0040 */ float launchDirY;
    /* 0044 */ float launchSpeed;
    /* 0048 */ float launchVerticalSpeed;
    /* 004C */ uint32_t ackCounter;
    /* 0050 */ uint8_t hasMoveStatus; // Filled by FromMoveStatus; replayed through HeartBeat (name inferred).
    /* 0051 */ uint8_t needAck;
    /* 0052 */ uint8_t seat;
    /* 0053 */ uint8_t unknown_0053;
    /* 0054 */ uint32_t unknown_0054;

    void FromMoveStatus(const CMovementStatus& status);
};

#endif
