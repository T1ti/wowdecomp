#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/ObjectMgrClient/CClientObjCreate.h"

// VERIFY: e0224246 auto
// OFFSET: 0x004D3A80
void CClientObjCreate::Skip(CDataStore* msg) {
    uint16_t flags = 0;
    msg->Get(flags);

    if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_LIVING) {
        CClientMoveUpdate::Skip(msg);
    } else if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_POSITION) {
        C3Vector position(0.0f, 0.0f, 0.0f);
        C3Vector transportPosition(0.0f, 0.0f, 0.0f);
        SmartGUID transport;
        *msg >> transport;
        msg->Get(position.x);
        msg->Get(position.y);
        msg->Get(position.z);
        msg->Get(transportPosition.x);
        msg->Get(transportPosition.y);
        msg->Get(transportPosition.z);

        float facing;
        msg->Get(facing);

        float transportFacing;
        msg->Get(transportFacing);
    } else if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_STATIONARY_POSITION) {
        C3Vector position(0.0f, 0.0f, 0.0f);
        *msg >> position;

        float facing;
        msg->Get(facing);
    }

    if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_UNKNOWN) {
        uint32_t lowGuid = 0;
        msg->Get(lowGuid);
    }

    if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_LOWGUID) {
        uint32_t highGuid = 0;
        msg->Get(highGuid);
    }

    if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_HAS_TARGET) {
        SmartGUID target;
        *msg >> target;
    }

    if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_TRANSPORT) {
        uint32_t transportTime = 0;
        msg->Get(transportTime);
    }

    if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_VEHICLE) {
        uint32_t vehicleId = 0;
        msg->Get(vehicleId);

        uint32_t vehicleOrientation = 0;
        msg->Get(vehicleOrientation);
    }

    if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_ROTATION) {
        uint64_t rotation = 0;
        msg->Get(rotation);
    }
}

// INLINED
CClientObjCreate::CClientObjCreate() {
    this->updateFlags = OBJECT_UPDATE_FLAGS::UPDATEFLAG_NONE;
    this->attackTarget = WOWGUID();
    this->packedRotation = 0;
}

// VERIFY: 3e2ce9a0 manual
// OFFSET: 0x004D3890
int32_t CClientObjCreate::Get(CDataStore* msg) {
    uint16_t flags = 0;
    msg->Get(flags);
    this->updateFlags = flags;

    if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_LIVING) {
        *msg >> this->move;
    } else if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_POSITION) {
        SmartGUID transport;
        *msg >> transport;
        this->move.status.transportGuid = transport;
        msg->Get(this->move.status.position.x);
        msg->Get(this->move.status.position.y);
        msg->Get(this->move.status.position.z);
        msg->Get(this->move.status.transportPosition.x);
        msg->Get(this->move.status.transportPosition.y);
        msg->Get(this->move.status.transportPosition.z);
        msg->Get(this->move.status.facing);
        msg->Get(this->move.status.transportFacing);
    } else if (flags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_STATIONARY_POSITION) {
        *msg >> this->move.status.position;
        msg->Get(this->move.status.facing);
        this->move.status.transportGuid = WOWGUID();
        this->move.status.transportPosition = this->move.status.position;
    }

    if (this->updateFlags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_UNKNOWN) {
        msg->Get(this->lowGuid);
    } else {
        this->lowGuid = 0;
    }

    if (this->updateFlags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_LOWGUID) {
        msg->Get(this->highGuid);
    } else {
        this->highGuid = 0;
    }

    if (this->updateFlags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_HAS_TARGET) {
        *msg >> *reinterpret_cast<SmartGUID*>(&this->attackTarget);
    } else {
        this->attackTarget = WOWGUID();
    }

    if (this->updateFlags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_TRANSPORT) {
        msg->Get(this->transportTime);
    }

    if (this->updateFlags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_VEHICLE) {
        msg->Get(this->vehicleId);
        msg->Get(this->vehicleOrientation);
    }

    if (this->updateFlags & OBJECT_UPDATE_FLAGS::UPDATEFLAG_ROTATION) {
        uint64_t rotation = 0;
        msg->Get(rotation);
        this->packedRotation = rotation;
    } else {
        this->packedRotation = 0;
    }

    return msg->m_size >= msg->m_read;
}
