#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Object/CMovementStatus.h"
#include "WoW/Source/Object/Types.h"

// VERIFY: be14d437 manual
// OFFSET: 0x004F4CA0
uint32_t CMovementStatus::Skip(CDataStore* msg) {
    uint32_t moveFlags = MOVEMENTFLAG_NONE;
    msg->Get(moveFlags);

    uint16_t extraFlags;
    msg->Get(extraFlags);

    void* data;
    msg->GetDataInSitu(data, 20);

    uint32_t size = 0;

    if (moveFlags & MOVEMENTFLAG_ONTRANSPORT) {
        SmartGUID transport;
        *msg >> transport;
        size = (extraFlags & MOVEFLAG2_INTERPOLATED_MOVEMENT) ? 25 : 21;
    }

    if ((moveFlags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) || (extraFlags & MOVEFLAG2_ALWAYS_ALLOW_PITCHING)) {
        size += 4;
    }

    size += 4;

    if (moveFlags & MOVEMENTFLAG_FALLING) {
        size += 16;
    }

    if (moveFlags & MOVEMENTFLAG_SPLINE_ELEVATION) {
        size += 4;
    }

    msg->GetDataInSitu(data, size);
    return moveFlags;
}

// VERIFY: 36f32364 auto
// OFFSET: 0x004F4C50
CMovementStatus::CMovementStatus() {
    this->gameTime = 0;
    this->transportGuid = WOWGUID();
    this->moveFlags = MOVEMENTFLAG_NONE;
    this->moveExtraFlags = MOVEFLAG2_NONE;
    this->transportSeat = 0xFF;
    this->transportPosition.x = 0.0f;
    this->transportPosition.y = 0.0f;
    this->transportPosition.z = 0.0f;
    this->transportFacing = 0.0f;
    this->position.x = 0.0f;
    this->position.y = 0.0f;
    this->position.z = 0.0f;
    this->fallTime = 0;
    this->facing = 0.0f;
    this->pitch = 0.0f;
    this->zSpeed = 0.0f;
    this->sinAngle = 0.0f;
    this->cosAngle = 0.0f;
    this->transportTime = 0;
    this->xySpeed = 0.0f;
    this->splineElevation = 0.0f;
}

// VERIFY: 69fc2cd0 manual
// OFFSET: 0x004F4D40
CDataStore& operator>>(CDataStore& msg, CMovementStatus& status) {
    CDataStore& data = msg.Get(status.moveFlags).Get(status.moveExtraFlags).Get(status.gameTime);
    data.Get(status.position.x);
    data.Get(status.position.y);
    data.Get(status.position.z);
    data.Get(status.facing);

    if (status.moveFlags & MOVEMENTFLAG_ONTRANSPORT) {
        SmartGUID transport;
        CDataStore& transportData = msg >> transport;
        transportData.Get(status.transportPosition.x);
        transportData.Get(status.transportPosition.y);
        transportData.Get(status.transportPosition.z);
        transportData.Get(status.transportFacing).Get(status.transportTime).Get(status.transportSeat);

        if (status.moveExtraFlags & MOVEFLAG2_INTERPOLATED_MOVEMENT) {
            status.moveExtraFlags &= ~MOVEFLAG2_INTERPOLATED_MOVEMENT;
            msg.Get(status.transportTime2);
        } else {
            status.transportTime2 = status.transportTime;
        }

        status.transportGuid = transport;
    } else {
        status.transportGuid = WOWGUID();
        status.transportSeat = 0xFF;
    }

    if ((status.moveFlags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) || (status.moveExtraFlags & MOVEFLAG2_ALWAYS_ALLOW_PITCHING)) {
        msg.Get(status.pitch);
    } else {
        status.pitch = 0.0f;
    }

    msg.Get(status.fallTime);

    if (status.moveFlags & MOVEMENTFLAG_FALLING) {
        CDataStore& fall = msg.Get(status.zSpeed);
        fall.Get(status.sinAngle);
        fall.Get(status.cosAngle);
        fall.Get(status.xySpeed);
    }

    if (status.moveFlags & MOVEMENTFLAG_SPLINE_ELEVATION) {
        msg.Get(status.splineElevation);
    }

    return msg;
}

// VERIFY: 54e83d99 auto
// OFFSET: 0x004F4ED0
CDataStore& operator<<(CDataStore& msg, const CMovementStatus& status) {
    CDataStore& header = msg.Put(status.moveFlags).Put(status.moveExtraFlags).Put(status.gameTime);
    header.Put(status.position.x);
    header.Put(status.position.y);
    header.Put(status.position.z);
    header.Put(status.facing);

    if (status.moveFlags & MOVEMENTFLAG_ONTRANSPORT) {
        SmartGUID transport;
        transport.m_guid = status.transportGuid.m_guid;
        CDataStore& data = msg << transport;
        data.Put(status.transportPosition.x);
        data.Put(status.transportPosition.y);
        data.Put(status.transportPosition.z);
        data.Put(status.transportFacing).Put(status.transportTime).Put(status.transportSeat);

        if (status.moveExtraFlags & MOVEFLAG2_INTERPOLATED_MOVEMENT) {
            msg.Put(status.transportTime2);
        }
    }

    if ((status.moveFlags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) || (status.moveExtraFlags & MOVEFLAG2_ALWAYS_ALLOW_PITCHING)) {
        msg.Put(status.pitch);
    }

    msg.Put(status.fallTime);

    if (status.moveFlags & MOVEMENTFLAG_FALLING) {
        msg.Put(status.zSpeed).Put(status.sinAngle).Put(status.cosAngle).Put(status.xySpeed);
    }

    if (status.moveFlags & MOVEMENTFLAG_SPLINE_ELEVATION) {
        msg.Put(status.splineElevation);
    }

    return msg;
}
