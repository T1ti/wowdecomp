#ifndef WOW_SOURCE_OBJECT_CMOVEMENTSTATUS_H
#define WOW_SOURCE_OBJECT_CMOVEMENTSTATUS_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/Object/WGUID.h"

class CDataStore;

class CMovementStatus {
    public:
    /* 0000 */ uint32_t gameTime;
    /* 0004 */ uint32_t unknown_0004;
    /* 0008 */ WOWGUID transportGuid;
    /* 0010 */ uint32_t moveFlags; // MovementFlags
    /* 0014 */ uint16_t moveExtraFlags; // MovementFlags2
    /* 0016 */ uint8_t transportSeat;
    /* 0017 */ uint8_t uint17;
    /* 0018 */ C3Vector transportPosition;
    /* 0024 */ float transportFacing;
    /* 0028 */ C3Vector position;
    /* 0034 */ float facing;
    /* 0038 */ float pitch;
    /* 003C */ uint32_t fallTime;
    /* 0040 */ float zSpeed;
    /* 0044 */ float sinAngle;
    /* 0048 */ float cosAngle;
    /* 004C */ float xySpeed;
    /* 0050 */ float splineElevation;
    /* 0054 */ uint32_t transportTime;
    /* 0058 */ uint32_t transportTime2;
    /* 005C */ float unknown_005C;

    static uint32_t Skip(CDataStore* msg);

    CMovementStatus();
};

CDataStore& operator>>(CDataStore& msg, CMovementStatus& status);
CDataStore& operator<<(CDataStore& msg, const CMovementStatus& status);

#endif
