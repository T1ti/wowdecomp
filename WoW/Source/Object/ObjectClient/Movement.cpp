#include "WoW/Source/Object/Movement.h"
#include "WoW/Source/Object/Types.h"
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/DB/Rec/VehicleRec.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/CClientMoveUpdate.h"
#include "WoW/Source/Object/MovementGlobals.h"
#include "WoW/Source/Object/CMovementStatus.h"
#include "WoW/Source/Object/SplineMove.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/Object/ObjectClient/Movement_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/ObjectClient/Vehicle_C.h"
#include "WoW/Source/Object/ObjectClient/VehiclePassenger_C.h"
#include "WoW/Source/ObjectMgrClient/CClientObjCreate.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/InputControl.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/DebugFeatures.h"
#include "Engine/Source/Tempest/C4Quaternion.h"
#include "WoW/Source/Object/Movement.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/UIUtil/Camera.h"

static const float MAX_SHORT_RANGE_TELEPORT_SQUARED = 22500.0f;

static const int32_t HEARTBEAT_INTERVAL_MS = 500;

// STATIC: 0x00ADA370
TSList<CPlayerMoveEvent, TSGetExplicitLink<CPlayerMoveEvent> > CPlayerMoveQueue::s_freeList;

// STATIC: 0x00C9ECC4
static CVar* s_cvSplineOpt;

// STATIC: 0x00C9ECC8
static int32_t s_flushingQueue;

// VERIFY: 9482b603 manual
// OFFSET: 0x006EBC70
CPlayerMoveEvent* CPlayerMoveQueue::AllocEvent(uint32_t eventTime, MoveEventId eventId) {
    CPlayerMoveEvent* event = s_freeList.Head();

    if (event) {
        event->link.Unlink();
    } else {
        event = s_freeList.NewNode(TSLIST_NEWNODE_UNLINKED, 0, 0);
    }

    STORM_ASSERT(event);

    event->eventTime = eventTime;
    event->eventId = eventId;
    event->hasMoveStatus = 0;
    return event;
}

// VERIFY: 08a36d29 manual
// OFFSET: 0x006EC090
void CPlayerMoveQueue::Enqueue(CPlayerMoveEvent* event) {
    for (CPlayerMoveEvent* node = this->Head(); node; node = node->link.Next()) {
        if ((int32_t)(event->eventTime - node->eventTime) < 0) {
            this->LinkNode(event, TSLIST_LINK_BEFORE, node);
            return;
        }
    }

    this->LinkToTail(event);
}

// VERIFY: 9b07340c manual
// OFFSET: 0x006EC1F0
void CPlayerMoveQueue::FreeAll() {
    if (MovementGetGlobals()) {
        s_freeList.Combine(this, 2, nullptr);
    } else {
        this->Clear();
    }
}

// INLINED
CMovementGlobals::CMovementGlobals() {
    this->movementLog = nullptr;
    this->fallingLog = nullptr;
    this->unknown_0110 = 0;
    this->unknown_0114 = 0;
    this->movers.SetLinkOffset(offsetof(CMovementShared, m_globalUnitsLink));
    this->m_flags &= ~FLAG_INITIALIZED;
    this->m_hasTransportTime2 = 0;
#if defined(WOWDECOMP_ASSERTIONS)
    this->m_nextHeartBeatFile = nullptr;
    this->m_nextHeartBeatLine = 0;
#endif
}

// VERIFY: 67bd1f8c manual
// OFFSET: 0x006EC2C0
void MovementInitialize(const char* logFile) {
    STORM_ASSERT(MovementGetGlobals() == nullptr); // 12213: "((CMovementGlobals *)MovementGetGlobals()) == __null"

    MovementSetGlobals(new (SMemAlloc(sizeof(CMovementGlobals), __FILE__, __LINE__, 0)) CMovementGlobals());

    CMovementGlobals* globals = MovementGetGlobals();
    STORM_ASSERT(globals);
    SStrCopy(globals->logFileName, logFile, sizeof(globals->logFileName));

    uint32_t now = OsGetAsyncTimeMs();
    // 12213 checks the update time before marking the globals initialized.
    globals->SetCurrUpdateTime(now);
    globals->SetLastUpdateTime(now);
    globals->m_flags |= CMovementGlobals::FLAG_INITIALIZED;

    s_cvSplineOpt = CVar::Register("SplineOpt", "toggles use of spline coll optimization", CVAR_FLAGS::CVAR_ARCHIVE, "1", nullptr, 0, false, nullptr, false);
}

// VERIFY: 3179da62 manual
// OFFSET: 0x006F0C30
void MovementDestroy() {
    CMovementGlobals* globals = MovementGetGlobals();

    if (!globals) {
        return;
    }

    CMovementShared::StopAllLogging();
    delete globals;
    MovementSetGlobals(nullptr);
    CPlayerMoveQueue::s_freeList.Clear();
}

// VERIFY: ee0cfb58 manual
// OFFSET: 0x006EB4E0
void CPlayerMoveQueue::FreeAllExceptTimeSync() {
    CPlayerMoveEvent* event = this->Head();

    while (event) {
        CPlayerMoveEvent* next = event->link.Next();

        if (event->eventId != MOVEEVENT_TIME_SYNC) {
            event->link.Unlink();
            s_freeList.LinkToTail(event);
        }

        event = next;
    }
}

// VERIFY: e65bbdf5 manual
// OFFSET: 0x006EAC00
BOOL CPlayerMoveQueue::HasEventBetween(MoveEventId first, MoveEventId last) {
    for (CPlayerMoveEvent* event = this->Head(); event; event = event->link.Next()) {
        if (event->eventId >= first && event->eventId <= last) {
            return 1;
        }
    }

    return 0;
}

// VERIFY: 7f5da03e auto
// OFFSET: 0x006EB590
void CPlayerMoveQueue::UnlinkEventById(MoveEventId eventId) {
    for (CPlayerMoveEvent* event = this->Head(); event; event = event->link.Next()) {
        if (event->eventId == eventId) {
            event->link.Unlink();
            s_freeList.LinkToTail(event);
            return;
        }
    }
}

// VERIFY: 6a25e158 auto
// OFFSET: 0x006E9290
void CMovement_C::WrapFacingToRange(float& facing, float min, float max) {
    while (min > facing) {
        facing = facing + TWO_PI;
    }

    if (max > facing) {
        return;
    }

    float previous;
    float wrapped = facing;

    do {
        previous = wrapped;
        wrapped = previous - TWO_PI;
    } while (wrapped > max);

    facing = wrapped;

    if (wrapped <= min && previous - max < min - wrapped) {
        facing = previous;
    }
}

// VERIFY: 29f6438b auto
// OFFSET: 0x006E97D0
int32_t CMovement_C::AddTimeSkewSample(uint32_t localTime, uint32_t serverTime) {
    int32_t skew = serverTime + this->m_timeSkew - localTime;

    if ((uint32_t)(skew + 0x8000) > 0xFFFF) {
        skew = ~((skew + 0x8000) >> 31) - 0x8000;
    }

    this->m_timeSkewSamples[this->m_timeSkewIndex] = skew;
    this->m_timeSkewIndex = (this->m_timeSkewIndex + 1) & 31;

    for (int32_t i = 0; i < 32; i++) {
        if (this->m_timeSkewSamples[i] > skew) {
            skew = this->m_timeSkewSamples[i];
        }
    }

    return skew;
}

// VERIFY: be7db241 manual
// OFFSET: 0x006EC3B0
void CMovement_C::FixupQueuedSetFacingEvents(float delta) {
    for (CPlayerMoveEvent* event = this->m_moveQueue.Head(); event; event = event->link.Next()) {
        if (event->eventId == PMOVE_SET_FACING || event->hasMoveStatus) {
            event->facing = CMath::normalizeangle0to2pi_(delta + event->facing);
        }
    }
}

// VERIFY: 7291cd32 manual
// OFFSET: 0x006E9520
float CMovement_C::GetRemainingStepUpHeight() const {
    float height = this->m_unit->IsClientControlled() ? this->m_stepUpHeight : 2.0f;

    if (this->m_flags & MOVEMENTFLAG_SPLINE_ELEVATION) {
        height -= this->m_position.z - this->m_stepUpStartZ;
    }

    if (height <= 0.0f) {
        return 0.0f;
    }

    return height;
}

// VERIFY: fe524558 auto
// OFFSET: 0x006E8FC0
float CMovement_C::GetStepUpHeight() const {
    if (!this->m_unit->IsClientControlled()) {
        return 2.0f;
    }

    return this->m_stepUpHeight;
}

// VERIFY: 7f04ce16 manual
// OFFSET: 0x006E9F50
uint32_t CMovement_C::GetMoveStartTime(uint32_t elapsed) {
    if (this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover) {
        return this->m_anchorElapsedMs;
    }

    if (!(this->m_flags & MOVEMENTFLAG_MOVING_MASK)) {
        return this->m_anchorElapsedMs;
    }

    this->m_moveStartDelay += elapsed;
    uint32_t delay = this->m_moveStartDelay;

    if (delay <= 500) {
        return this->m_anchorElapsedMs;
    }

    int32_t lag = delay - 1500;

    if (lag < 0) {
        lag = 0;
    }

    int32_t ramp = delay - 500;

    if (ramp > 1000) {
        ramp = 1000;
    }

    int32_t time = this->m_anchorElapsedMs - lag;

    if (time < 0) {
        time = 0;
    }

    int32_t result = time - ramp * ramp / 2000;

    if (result < 0) {
        return 0;
    }

    return result;
}

// VERIFY: 27d22089 manual
// OFFSET: 0x006EA7E0
int32_t CMovement_C::Interpolate(uint32_t now, uint32_t elapsed, C3Vector* position, float* facing, float* pitch) {
    STORM_ASSERT(m_moveFlags2 & MOVEFLAG2_INTERP_MASK);

    CPlayerMoveEvent* next = this->m_moveQueue.Head();
    int32_t delta;

    if (!next || (delta = next->eventTime - now) < 0) {
        this->m_moveFlags2 &= ~MOVEFLAG2_INTERP_MASK;
        return 0;
    }

    float t = (float)delta / (float)this->m_interpolation;
    float inverse = 1.0f - t;

    if (this->m_moveFlags2 & MOVEFLAG2_INTERPOLATED_MOVEMENT) {
        C3Vector interpolated;
        interpolated.x = (next->position.x - this->m_interpolationPos.x * t) * inverse + position->x * t;
        interpolated.y = (next->position.y - this->m_interpolationPos.y * t) * inverse + position->y * t;
        interpolated.z = (next->position.z - this->m_interpolationPos.z * t) * inverse + position->z * t;

        float dx = interpolated.x - this->m_position.x;
        float dy = interpolated.y - this->m_position.y;
        float maxDistance = elapsed * 0.001f * 60.0f;

        if (dx * dx + dy * dy + FEQUAL8_EPSILON <= maxDistance * maxDistance) {
            *position = interpolated;
        } else {
            this->m_moveFlags2 &= ~MOVEFLAG2_INTERPOLATED_MOVEMENT;
        }
    }

    if (this->m_moveFlags2 & MOVEFLAG2_INTERPOLATED_TURNING) {
        float target = CMath::normalizeangle0to2pi_(next->facing - t * this->m_interpolationFacing);
        *facing = CMath::normalizeangle0to2pi_(CMath::normalizeAngleNegPiToPi_(target - *facing) * inverse + *facing);
    }

    if (this->m_moveFlags2 & MOVEFLAG2_INTERPOLATED_PITCHING) {
        float target = CMath::normalizeangle0to2pi_(next->pitch - t * this->m_interpolationPitch);
        *pitch = CMath::normalizeangle0to2pi_(CMath::normalizeAngleNegPiToPi_(target - *pitch) * inverse + *pitch);
    }

    return this->m_moveFlags2 & MOVEFLAG2_INTERPOLATED_MOVEMENT;
}

// VERIFY: 14204d2d auto
// OFFSET: 0x005FEDE0
BOOL CMovement_C::IsJumping() const {
    return (this->m_flags & MOVEMENTFLAG_FALLING) && 0.0f != this->m_fallVelocity;
}

// VERIFY: 47ecbc25 auto
// OFFSET: 0x006E9440
BOOL CMovement_C::IsValidPosition() const {
    return World::IsValidPosition(this->m_position.x, this->m_position.y, this->m_position.z, 2.0f) != 0;
}

// VERIFY: 28844f7c auto
// OFFSET: 0x006E90D0
void CMovement_C::OnSetRunMode(int32_t run) {
    this->SetRunMode(run);
}

// VERIFY: f0dec4a3 auto
// OFFSET: 0x006E9280
void CMovement_C::OnSkipTime(uint32_t time) {
    this->m_gameTime += time;
}

// VERIFY: 15cccdda auto
// OFFSET: 0x006E9240
void CMovement_C::OnWaterWalk(BOOL enable) {
    this->WalkOnWater(enable);
}

// VERIFY: a4045d99 manual
// OFFSET: 0x006F1490
int32_t MovementIdleMoveUnits(const void* data, void* param) {
    uint32_t now = OsGetAsyncTimeMs();
    CMovementGlobals* globals = MovementGetGlobals();
    STORM_ASSERT(globals);
    // 12213: "globals->initialized"
    STORM_ASSERT(globals->m_flags & CMovementGlobals::FLAG_INITIALIZED);
    int32_t elapsed = now - globals->GetLastUpdateTime();

    if (elapsed > 0) {
        MovementMoveTransports(now, elapsed);

        if (globals->movers.Head()) {
            CMovement_C::MoveUnits(now, globals->GetLastUpdateTime());
        }

        CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

        if (mover) {
            mover->UpdateFloodsafeMoveEvents(now);
        }

        globals->SetCurrUpdateTime(now);
        globals->SetLastUpdateTime(now);
    }

    return 1;
}

// VERIFY: 061b2da3 auto
// OFFSET: 0x0075B4F0
void CMovement_C::RestoreMoveState(const MoveState& state) {
    this->m_anchorPos = state.m_anchorPos;
    this->m_anchorFacing = state.m_anchorFacing;
    this->m_anchorPitch = state.m_anchorPitch;
    this->m_anchorElapsedMs = state.m_anchorElapsedMs;
    this->m_fallTimeMs = state.m_fallTimeMs;
    this->m_moveDir = state.m_moveDir;
    this->m_moveDir2D = state.m_moveDir2D;
    this->m_flags = state.m_flags;
    this->m_currentSpeed = state.m_currentSpeed;
}

// VERIFY: 2e29bfd8 auto
// OFFSET: 0x0075B480
void CMovement_C::SaveMoveState(MoveState& state) const {
    state.m_anchorPos = this->m_anchorPos;
    state.m_anchorFacing = this->m_anchorFacing;
    state.m_anchorPitch = this->m_anchorPitch;
    state.m_anchorElapsedMs = this->m_anchorElapsedMs;
    state.m_fallTimeMs = this->m_fallTimeMs;
    state.m_moveDir = this->m_moveDir;
    state.m_moveDir2D = this->m_moveDir2D;
    state.m_flags = this->m_flags;
    state.m_currentSpeed = this->m_currentSpeed;
}

// VERIFY: 20aefe0e manual
// OFFSET: 0x006E9BB0
void CMovement_C::SendTimeSyncResp(uint32_t clientTime, uint32_t counter) {
    CDataStore msg;
    msg.Put((uint32_t)CMSG_TIME_SYNC_RESPONSE);
    msg.Put(counter);
    msg.Put(clientTime);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: dea84484 manual
// OFFSET: 0x006EA6A0
void CMovement_C::SetInterpolation(uint32_t time) {
    this->m_moveFlags2 &= ~MOVEFLAG2_INTERP_MASK;
    this->m_interpolation = 0;

    CPlayerMoveEvent* next = this->m_moveQueue.Head();

    if (!next || !next->hasMoveStatus || next->eventId == MOVEEVENT_TELEPORT) {
        return;
    }

    if (this->m_transportGUID != next->transportGuid) {
        return;
    }

    uint32_t interpolation = next->eventTime - time;

    if (!interpolation) {
        return;
    }

    if (this->m_flags & MOVEMENTFLAG_MOVING_MASK) {
        this->m_moveFlags2 |= MOVEFLAG2_INTERPOLATED_MOVEMENT;
    }

    if (CMath::fnotequal8_(this->m_facing, next->facing)) {
        this->m_moveFlags2 |= MOVEFLAG2_INTERPOLATED_TURNING;
    }

    if ((this->m_flags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) && CMath::fnotequal8_(this->m_pitch, next->pitch)) {
        this->m_moveFlags2 |= MOVEFLAG2_INTERPOLATED_PITCHING;
    }

    this->m_interpolationPos = next->position - this->m_position;
    this->m_interpolationFacing = CMath::normalizeAngleNegPiToPi_(next->facing - this->m_facing);
    this->m_interpolationPitch = CMath::normalizeAngleNegPiToPi_(next->pitch - this->m_pitch);
    this->m_interpolation = interpolation;
}

// VERIFY: 0eac7dea auto
// OFFSET: 0x006E96A0
void CMovement_C::SetSplineFaceAngle(float facing) {
    CMOVEMENT_ASSERT(IsSplineMover());

    this->m_spline->flags |= SPLINEFLAG_FINAL_ANGLE;
    this->m_spline->face.m_angle = facing;
}

// VERIFY: 8b3481cb manual
// OFFSET: 0x006E9640
void CMovement_C::SetSplineFacePoint(const C3Vector& point) {
    CMOVEMENT_ASSERT(IsSplineMover());

    this->m_spline->flags |= SPLINEFLAG_FINAL_POINT;
    CMoveSplineFaceData& face = this->m_spline->face;
    face.m_point[0] = point.x;
    face.m_point[1] = point.y;
    face.m_point[2] = point.z;
}

// VERIFY: 42b61ef1 auto
// OFFSET: 0x006E9670
void CMovement_C::SetSplineFaceTarget(const WOWGUID& target) {
    CMOVEMENT_ASSERT(IsSplineMover());

    this->m_spline->flags |= SPLINEFLAG_FINAL_TARGET;
    this->m_spline->face.m_target = target;
}

// VERIFY: 50aa2f7e auto
// OFFSET: 0x006ECAE0
void CMovement_C::AddPlayerChangeSeatsEvent(uint32_t eventTime, MoveEventId eventType, bool needAck, WOWGUID transport, uint8_t seat) {
    // 12213: "uint(eventType) < NUM_PMOVE_EVTS"
    CMOVEMENT_ASSERT(uint32_t(eventType) < NUM_PMOVE_EVTS);

    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, eventType);
    event->facing = 0.0f;
    event->pitch = 0.0f;
    event->transportGuid = transport;
    event->needAck = needAck;
    event->seat = seat;
    event->ackCounter = 0;
    event->moveExtraFlags = MOVEFLAG2_NONE;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: ea0758f0 auto
// OFFSET: 0x006EC840
void CMovement_C::AddPlayerMoveEvent(uint32_t eventTime, MoveEventId eventType, bool needAck, uint32_t ackCounter, float facing, float pitch, uint16_t extraFlags) {
    // 12213: "uint(eventType) < NUM_PMOVE_EVTS"
    CMOVEMENT_ASSERT(uint32_t(eventType) < NUM_PMOVE_EVTS);

    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, eventType);
    event->facing = facing;
    event->pitch = pitch;
    event->needAck = needAck;
    event->ackCounter = ackCounter;
    event->moveExtraFlags = extraFlags;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: b9e313d9 auto
// OFFSET: 0x006EF2A0
void CMovement_C::OnAscendDescendStartLocal(uint32_t eventTime, int32_t ascend) {
    this->AddPlayerMoveEvent(eventTime, ascend ? MOVEEVENT_START_ASCEND : MOVEEVENT_START_DESCEND, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: d22ae73c auto
// OFFSET: 0x006EF310
void CMovement_C::OnAscendDescendStopLocal(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, MOVEEVENT_STOP_ASCEND, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: 76dfcd21 auto
// OFFSET: 0x006EF060
void CMovement_C::OnCanFlyLocal(uint32_t eventTime, uint32_t ackCounter, BOOL canFly) {
    this->AddPlayerMoveEvent(eventTime, canFly ? MOVEEVENT_SET_CAN_FLY : MOVEEVENT_UNSET_CAN_FLY, true, ackCounter, 0.0f, 0.0f, 0);
}

// VERIFY: 88ede5f4 auto
// OFFSET: 0x006EF150
void CMovement_C::OnCanTransitionBetweenSwimAndFlyLocal(uint32_t eventTime, uint32_t ackCounter, BOOL canTransition) {
    this->AddPlayerMoveEvent(eventTime, canTransition ? MOVEEVENT_SET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY : MOVEEVENT_UNSET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY, true, ackCounter, 0.0f, 0.0f, 0);
}

// VERIFY: 4f5e403f auto
// OFFSET: 0x006EE690
void CMovement_C::OnDisableGravityLocal(uint32_t eventTime, uint32_t ackCounter, int32_t disable) {
    this->AddPlayerMoveEvent(eventTime, disable ? MOVEEVENT_GRAVITY_DISABLE : MOVEEVENT_GRAVITY_ENABLE, true, ackCounter, 0.0f, 0.0f, 0);
}

// VERIFY: 21a1bec5 auto
// OFFSET: 0x006EF540
void CMovement_C::OnDismissControlledVehicleLocal(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, MOVEEVENT_DISMISS_VEHICLE, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: f73677d3 manual
// OFFSET: 0x006EA1D0
int32_t CMovement_C::UpdateTransportStatus(WOWGUID transport, uint8_t seat) {
    if (this->m_transportGUID == transport && this->m_transportSeat == seat) {
        return 1;
    }


    if (this->m_transportGUID.IsVehicle() || this->m_transportGUID.IsPlayer() || transport.IsVehicle() || transport.IsPlayer()) {
        this->m_unit->VehiclePassengerOnUpdateTransport(transport, seat, 0);
    }

    this->m_transportSeat = seat;

    if (this->m_transportGUID == transport) {
        return 1;
    }

    if (this->m_transportGUID) {
        if (this->m_flags & MOVEMENTFLAG_FALLING) {
            C44Matrix matrix;
            MovementGetTransportMtxX(this->m_transportGUID, &matrix, *this->m_ownerGuid, __FILE__, __LINE__);
            this->m_moveDir = TransformDirection(this->m_moveDir, matrix.AffineInverse());
        }

        float facing = MovementGetTransportFacing(this->m_transportGUID);
        this->m_link.Unlink();


        if (this->m_transportGUID.IsVehicle() || this->m_transportGUID.IsPlayer()) {
            CGUnit_C* vehicle = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(this->m_transportGUID, TYPE_UNIT, __FILE__, __LINE__));

            if (vehicle && vehicle->m_vehicle) {
                vehicle->m_vehicle->UpdateFreeSeatMask();
            }
        }

        this->m_transportGUID = WOWGUID();
        this->ClearSplineEnabled();

        if (this->m_unit->GetObjectModel() && (this->m_unit->GetObjectModel()->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED)) {
            this->m_unit->GetObjectModel()->ChangeFrameOfReference(nullptr);
        }

        this->m_unit->RotateFacing(facing);
    }

    if (transport) {
        int32_t reason = !(this->m_unit->m_modelFlags & OBJECT_MODEL_FLAGS::OBJECT_MODEL_FLAG_POST_INITED) && (!this->m_spline || (this->m_spline->flags & SPLINEFLAG_NO_SPLINE));

        if (!MovementAddToTransport(this, transport, reason)) {
            return 0;
        }

        this->m_transportGUID = transport;
        float facing = -MovementGetTransportFacing(transport);

        C44Matrix matrix;
        MovementGetTransportMtxX(transport, &matrix, *this->m_ownerGuid, __FILE__, __LINE__);

        if (this->m_flags & MOVEMENTFLAG_FALLING) {
            this->m_moveDir = TransformDirection(this->m_moveDir, matrix);
        }

        if (this->m_unit->GetObjectModel()) {
            CM2Model* model = this->m_unit->GetObjectModel();

            if (model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) {
                model->m_frameOfReferenceMatrix = matrix;
                model->ChangeFrameOfReference(&model->m_frameOfReferenceMatrix);
            }
        }

        this->m_unit->RotateFacing(facing);
    }

    if (this->m_flags & MOVEMENTFLAG_FALLING) {
        this->m_moveDir2D = C2Vector(this->m_moveDir);
        this->m_moveDir2D.NormalizeSafe();
    }

    return 1;
}

// VERIFY: da0fd9da manual
// OFFSET: 0x006F1520
void CMovement_C::SetUpdateInfo(uint32_t time, const CClientMoveUpdate& init, int32_t activePlayer) {
    STORM_ASSERT(CMath::fnotequal_(init.runSpeed,0));
    STORM_ASSERT(CMath::fnotequal_(init.runBackSpeed,0));
    STORM_ASSERT(CMath::fnotequal_(init.walkSpeed,0));
    STORM_ASSERT(CMath::fnotequal_(init.swimSpeed,0));
    STORM_ASSERT(CMath::fnotequal_(init.swimBackSpeed,0));
    STORM_ASSERT(CMath::fnotequal_(init.flightSpeed,0));
    STORM_ASSERT(CMath::fnotequal_(init.flightBackSpeed,0));
    STORM_ASSERT(CMath::fnotequal_(init.turnRate,0));
    STORM_ASSERT(CMath::fnotequal_(init.pitchRate,0));

    this->m_walkSpeed = init.walkSpeed;
    this->m_runSpeed = init.runSpeed;
    this->m_runBackSpeed = init.runBackSpeed;
    this->m_swimSpeed = init.swimSpeed;
    this->m_swimBackSpeed = init.swimBackSpeed;
    this->m_flightSpeed = init.flightSpeed;
    this->m_flightBackSpeed = init.flightBackSpeed;
    this->m_turnRate = init.turnRate;
    this->m_pitchRate = init.pitchRate;
    this->m_anchorElapsedMs = 0;
    this->m_flags = MOVEMENTFLAG_NONE;

    if (init.status.moveFlags & MOVEMENTFLAG_SPLINE_ENABLED) {
        this->AddSpline(this->m_position);
        this->FlushMoveQueue(0, 1);
        this->RemoveFromMoversList(0);
        this->m_spline->CopyFrom(init.moveSpline);
        this->m_spline->spline.splineMode = (this->m_spline->flags & SPLINEFLAG_CATMULLROM_MASK) != 0 ? MODE_CATMULLROM : MODE_LINEAR;
    } else {
        if (this->m_spline && (this->m_spline->flags & SPLINEFLAG_PARABOLIC)) {
            this->m_unit->OnCollideFallLand(0, 1);
        }

        this->RemoveSpline();
    }

    int32_t statusChanged;
    this->UpdateStatusInternal(time, init.status, statusChanged, activePlayer, 1);

    if ((this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) || this->m_moveQueue.Head()) {
        this->AddToMoversList();
    } else {
        this->RemoveFromMoversList(1);
    }

    if ((this->m_flags & MOVEMENTFLAG_MOVING_MASK) && this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover) {
        MovementGetGlobals()->SetNextHeartBeatTime(time + HEARTBEAT_INTERVAL_MS);
    }

    if (!(this->m_flags & MOVEMENTFLAG_ACTIVE_MASK)) {
        if (activePlayer) {
            this->OnFallLocal(time);
        } else if (this->TryStartFalling()) {
            this->AddToMoversList();
        }
    }

    MovementUpdateCameraYaw(*this->m_ownerGuid, WOWGUID{ this->m_unit->GetCameraRelativeTo() });
}

// VERIFY: efedeeb5 auto
// OFFSET: 0x006ECCF0
void CMovement_C::OnFallLocal(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, PMOVE_FALL, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: f9f6ad58 auto
// OFFSET: 0x006EEE50
void CMovement_C::OnFeatherFallLocal(uint32_t eventTime, uint32_t ackCounter, int32_t featherFall) {
    this->AddPlayerMoveEvent(eventTime, featherFall ? MOVEEVENT_FEATHER_FALL : MOVEEVENT_NORMAL_FALL, true, ackCounter, 0.0f, 0.0f, 0);
}

// VERIFY: 1b613e65 auto
// OFFSET: 0x006EE120
void CMovement_C::OnFlightBackSpeedChange(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_FLIGHT_BACK_SPEED);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: d16823ed auto
// OFFSET: 0x006EE0D0
void CMovement_C::OnFlightBackSpeedChangeLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_FLIGHT_BACK_SPEED);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: b7c435c0 auto
// OFFSET: 0x006EF230
void CMovement_C::OnFlightLocal(uint32_t eventTime, int32_t flying) {
    this->AddPlayerMoveEvent(eventTime, flying ? MOVEEVENT_SET_FLYING : MOVEEVENT_UNSET_FLYING, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: 435caaf0 auto
// OFFSET: 0x006EE030
void CMovement_C::OnFlightSpeedChange(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_FLIGHT_SPEED);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 2e542412 auto
// OFFSET: 0x006EDFE0
void CMovement_C::OnFlightSpeedChangeLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_FLIGHT_SPEED);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: ad9f01bd auto
// OFFSET: 0x006EEEF0
void CMovement_C::OnHoverLocal(uint32_t eventTime, uint32_t ackCounter, int32_t hover) {
    this->AddPlayerMoveEvent(eventTime, hover ? MOVEEVENT_SET_HOVER : MOVEEVENT_UNSET_HOVER, true, ackCounter, 0.0f, 0.0f, 0);
}

// VERIFY: 814c2c88 auto
// OFFSET: 0x006ECC20
void CMovement_C::OnJumpLocal(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, PMOVE_JUMP, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: 25983ce1 auto
// OFFSET: 0x006ECC80
void CMovement_C::OnLaunchLocal(uint32_t eventTime, uint32_t ackCounter, const C2Vector& direction, float speed, float verticalSpeed) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_KNOCK_BACK);
    event->ackCounter = ackCounter;
    event->needAck = 1;
    event->value = direction.x;
    event->launchDirY = direction.y;
    event->launchSpeed = speed;
    event->launchVerticalSpeed = verticalSpeed;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: f22b99fe auto
// OFFSET: 0x006ECB50
void CMovement_C::OnMoveStartLocal(uint32_t eventTime, int32_t forward) {
    this->AddPlayerMoveEvent(eventTime, (MoveEventId)(forward == 0), true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: be31074a auto
// OFFSET: 0x006ECDE0
void CMovement_C::OnMoveStopLocal(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, PMOVE_MOVE_STOP, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: 26308ea1 auto
// OFFSET: 0x006EE300
void CMovement_C::OnPitchRateChange(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_PITCH_RATE);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 8a5eeb60 auto
// OFFSET: 0x006EE2B0
void CMovement_C::OnPitchRateChangeLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_PITCH_RATE);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 85716caa auto
// OFFSET: 0x006EECA0
void CMovement_C::OnPitchStopLocal(uint32_t eventTime) {
    CMOVEMENT_ASSERT(IsSwimmingOrFlying() || IsAlwaysAllowPitching());

    this->AddPlayerMoveEvent(eventTime, PMOVE_PITCH_STOP, true, 0, 0.0f, 0.0f, 0);
    this->m_moveQueue.UnlinkEventById(MOVEEVENT_STOP_PITCH_AT_ANGLE);
}

// VERIFY: d068e179 auto
// OFFSET: 0x006EF490
void CMovement_C::OnPitchToAngleLocal(uint32_t eventTime, float pitch) {
    CVehicle_C* vehicle = this->m_unit->m_vehicle;
    VehicleRec* rec = vehicle ? vehicle->m_vehicleRec : nullptr;

    if (rec && (rec->m_flags & VehicleRec::FLAGS::USE_PITCH_LIMITS)) {
        if (pitch < rec->m_pitchMin) {
            pitch = rec->m_pitchMin;
        } else if (rec->m_pitchMax <= pitch) {
            pitch = rec->m_pitchMax;
        }
    }

    this->AddPlayerMoveEvent(eventTime, MOVEEVENT_PITCH_TO_ANGLE, true, 0, 0.0f, pitch, 0);
}

// VERIFY: 721988e2 auto
// OFFSET: 0x006EEFF0
void CMovement_C::OnRootLocal(uint32_t eventTime, uint32_t ackCounter, int32_t root) {
    this->AddPlayerMoveEvent(eventTime, root ? MOVEEVENT_ROOT : MOVEEVENT_UNROOT, true, ackCounter, 0.0f, 0.0f, 0);
}

// VERIFY: b5f3f880 auto
// OFFSET: 0x006EDC70
void CMovement_C::OnRunBackSpeedChange(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_RUN_BACK_SPEED);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 83d31a1b auto
// OFFSET: 0x006EDC20
void CMovement_C::OnRunBackSpeedChangeLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_RUN_BACK_SPEED);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 7b9ea868 auto
// OFFSET: 0x006EDB80
void CMovement_C::OnRunSpeedChange(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_RUN_SPEED);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 55f19341 auto
// OFFSET: 0x006EDB30
void CMovement_C::OnRunSpeedChangeLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_RUN_SPEED);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 31a38b65 auto
// OFFSET: 0x006EE7B0
void CMovement_C::OnSetCollisionHeight(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_COLLISION_HEIGHT);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 213e5c5a auto
// OFFSET: 0x006EE760
void CMovement_C::OnSetCollisionHeightLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_COLLISION_HEIGHT);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: b7c54e54 auto
// OFFSET: 0x006EE460
void CMovement_C::OnSetPitchLocal(uint32_t eventTime, float pitch) {
    CVehicle_C* vehicle = this->m_unit->m_vehicle;
    VehicleRec* rec = vehicle ? vehicle->m_vehicleRec : nullptr;

    if (rec && (rec->m_flags & VehicleRec::FLAGS::USE_PITCH_LIMITS)) {
        if (pitch < rec->m_pitchMin) {
            pitch = rec->m_pitchMin;
        } else if (rec->m_pitchMax <= pitch) {
            pitch = rec->m_pitchMax;
        }
    }

    this->AddPlayerMoveEvent(eventTime, PMOVE_SET_PITCH, true, 0, 0.0f, pitch, 0);
}

// VERIFY: df4fb107 auto
// OFFSET: 0x006ECF10
void CMovement_C::OnSetRunModeLocal(uint32_t eventTime, int32_t run) {
    this->AddPlayerMoveEvent(eventTime, run ? PMOVE_SET_RUN_MODE : PMOVE_SET_WALK_MODE, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: 2facaa06 auto
// OFFSET: 0x006ECBB0
void CMovement_C::OnStrafeStartLocal(uint32_t eventTime, int32_t left) {
    this->AddPlayerMoveEvent(eventTime, left ? PMOVE_STRAFE_START_LFT : PMOVE_STRAFE_START_RGT, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: 73637dde auto
// OFFSET: 0x006ECE40
void CMovement_C::OnStrafeStopLocal(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, PMOVE_STRAFE_STOP, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: 8ba9d836 auto
// OFFSET: 0x006EDF40
void CMovement_C::OnSwimBackSpeedChange(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_SWIM_BACK_SPEED);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: c6690fa9 auto
// OFFSET: 0x006EDEF0
void CMovement_C::OnSwimBackSpeedChangeLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_SWIM_BACK_SPEED);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: a35422a3 auto
// OFFSET: 0x006EDE50
void CMovement_C::OnSwimSpeedChange(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_SWIM_SPEED);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 7f0fc534 auto
// OFFSET: 0x006EDE00
void CMovement_C::OnSwimSpeedChangeLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_SWIM_SPEED);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 25306062 auto
// OFFSET: 0x006EE9F0
void CMovement_C::OnSwimStart(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, PMOVE_MOVE_START_SWIM, false, 0, 0.0f, 0.0f, 0);
}

// VERIFY: e8806cc6 auto
// OFFSET: 0x006EEB20
void CMovement_C::OnSwimStop(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, PMOVE_MOVE_STOP_SWIM, false, 0, 0.0f, 0.0f, 0);
}

// VERIFY: e8d0639d auto
// OFFSET: 0x006EF370
void CMovement_C::OnTimeSyncRequest(uint32_t eventTime, uint32_t counter) {
    this->AddPlayerMoveEvent(eventTime, MOVEEVENT_TIME_SYNC, true, counter, 0.0f, 0.0f, 0);
}

// VERIFY: b49a921d auto
// OFFSET: 0x006EE210
void CMovement_C::OnTurnRateChange(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_TURN_RATE);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 003e4758 auto
// OFFSET: 0x006EE1C0
void CMovement_C::OnTurnRateChangeLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_TURN_RATE);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 6df42ae1 auto
// OFFSET: 0x006ECEA0
void CMovement_C::OnTurnStopLocal(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, PMOVE_TURN_STOP, true, 0, 0.0f, 0.0f, 0);
    this->m_moveQueue.UnlinkEventById(MOVEEVENT_STOP_TURN_AT_ANGLE);
}

// VERIFY: 7f375340 auto
// OFFSET: 0x006EDD60
void CMovement_C::OnWalkSpeedChange(uint32_t eventTime, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_WALK_SPEED);
    event->value = value;
    event->needAck = 0;
    event->ackCounter = 0;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: d5ba5c2f auto
// OFFSET: 0x006EDD10
void CMovement_C::OnWalkSpeedChangeLocal(uint32_t eventTime, uint32_t ackCounter, float value) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_SET_WALK_SPEED);
    event->value = value;
    event->ackCounter = ackCounter;
    event->needAck = 1;
    this->m_moveQueue.Enqueue(event);
    this->AddToMoversList();
}

// VERIFY: 6af8b4ef auto
// OFFSET: 0x006EED70
void CMovement_C::OnWaterWalkLocal(uint32_t eventTime, uint32_t ackCounter, int32_t waterWalk) {
    this->AddPlayerMoveEvent(eventTime, waterWalk ? MOVEEVENT_WATER_WALK : MOVEEVENT_LAND_WALK, true, ackCounter, 0.0f, 0.0f, 0);
}

// VERIFY: 181a5182 auto
// OFFSET: 0x006ECD50
void CMovement_C::QueueFallEvent(uint32_t eventTime) {
    this->AddPlayerMoveEvent(eventTime, PMOVE_FALL, this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover, 0, 0.0f, 0.0f, 0);
}

// VERIFY: 2b0fe832 auto
// OFFSET: 0x006E91D0
int32_t CMovement_C::OnFlightBackSpeedChange(float value) {
    return this->ChangeFlightBackSpeed(value);
}

// VERIFY: 8ce26848 auto
// OFFSET: 0x006E91B0
int32_t CMovement_C::OnFlightSpeedChange(float value) {
    return this->ChangeFlightSpeed(value);
}

// VERIFY: e6981de6 auto
// OFFSET: 0x006E9210
int32_t CMovement_C::OnPitchRateChange(float value) {
    return this->ChangePitchRate(value);
}

// VERIFY: ffcdbdf3 auto
// OFFSET: 0x006E9130
int32_t CMovement_C::OnRunBackSpeedChange(float value) {
    return this->ChangeRunBackSpeed(value);
}

// VERIFY: 8076b053 auto
// OFFSET: 0x006E9110
int32_t CMovement_C::OnRunSpeedChange(float value) {
    return this->ChangeRunSpeed(value);
}

// VERIFY: bb3db46c auto
// OFFSET: 0x006E9190
int32_t CMovement_C::OnSwimBackSpeedChange(float value) {
    return this->ChangeSwimBackSpeed(value);
}

// VERIFY: 622e8b42 auto
// OFFSET: 0x006E9170
int32_t CMovement_C::OnSwimSpeedChange(float value) {
    return this->ChangeSwimSpeed(value);
}

// VERIFY: 56a6fec9 auto
// OFFSET: 0x006E91F0
int32_t CMovement_C::OnTurnRateChange(float value) {
    return this->ChangeTurnRate(value);
}

// VERIFY: a98a8ed5 auto
// OFFSET: 0x006E9150
int32_t CMovement_C::OnWalkSpeedChange(float value) {
    return this->ChangeWalkSpeed(value);
}

// VERIFY: b9bcc84b auto
// OFFSET: 0x006E9250
void CMovement_C::OnFeatherFall(BOOL enable) {
    this->FeatherFall(enable);
    this->PostFeatherFall();
}

// VERIFY: 4bc4b2f5 auto
// OFFSET: 0x006EF5A0
void CMovement_C::OnChangeSeatsOnControlledVehicleLocal(uint32_t eventTime, WOWGUID transport, uint8_t seat) {
    this->AddPlayerChangeSeatsEvent(eventTime, MOVEEVENT_CHANGE_SEAT, true, transport, seat);
}

// VERIFY: 047dad0f auto
// OFFSET: 0x006E9570
void CMovement_C::SetCollisionBox(float width, float height, float scale, float referenceScale, BOOL force) {
    float stepUpScale = 1.0f;

    if (!(fabs(referenceScale) < FEQUAL_EPSILON)) {
        stepUpScale = scale / referenceScale;
    }

    this->m_stepUpHeight = stepUpScale;
    this->m_collisionRadius = width * scale * 0.5f;

    if (force || !this->m_unit->IsClientControlled()) {
        this->m_collisionHeight = scale * height;
    }

    this->ValidateWorldPosition(CPassenger::GetPosition(this->m_position));
}

// VERIFY: 8b6b9a4f manual
// OFFSET: 0x006E9470
void CMovement_C::SnapToSpline(const C3Vector& position, BOOL force) {
    if (!force) {
        float dx = position.x - this->m_position.x;
        float dy = position.y - this->m_position.y;
        float dz = position.z - this->m_position.z;

        if (dx * dx + dy * dy + dz * dz < 9.0f) {
            return;
        }
    }

    this->m_position = position;

    if (this->m_spline->flags & SPLINEFLAG_FALLING) {
        this->m_fallTimeMs = this->m_spline->start;
        this->UpdateAnchors(0);
    } else {
        this->StopFallingAlwaysAnchor();
    }

    this->ValidateWorldPosition(CPassenger::GetPosition(this->m_position));
}

// VERIFY: bec49cf6 auto
// OFFSET: 0x00632050
void CMovement_C::ValidateWorldPosition(const C3Vector& position) const {
    // Empty in the 3.3.5a Windows release. 12213 keeps the check (Collide.cpp:1228) and inlines it into GetMoveFacets
    // and PassengerMove as well; 4.1 names the caller CMovement_C::ValidateWorldPosition(C3Vector const&) const.
    CMOVEMENT_ASSERT(World::IsValidPosition(position.x, position.y, position.z, 0.0f));
    (void)position;
}

#if defined(WOWDECOMP_ASSERTIONS)
// Assertion builds only. 12213 0x003B5530 (wow-patch-3_3_5-BNet branch), 11 callers; 3.0.2 0x0061F4D0 has the same
// report without the move flags and spline lines; 4.1 moves it to CMovementData_C::DisplayAssertion(char const*, char
// const*, int) const. 12213 prints the guids with %016llX (Mac), 3.0.2 Windows with %016I64X. "facing (%g degrees)"
// gets the raw facing in radians in every build.
int32_t CMovement_C::DisplayAssertion(const char* expression, const char* fileName, int32_t lineNumber) const {
    CMovementGlobals* globals = MovementGetGlobals();
    int32_t simTime = 0;

    if (globals) {
        simTime = static_cast<int32_t>(globals->currUpdateTime - globals->GetLastUpdateTime());
    }

    const char* mover = this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover ? "active mover" : "not active mover";

    if (this->m_spline) {
        return SErrDisplayErrorFmt(
            STORM_ERROR_ASSERTION,
            fileName,
            lineNumber,
            0,
            1,
            "\"%s\"\n"
            "guid (0x%016I64X) (%s)\n"
            "move flags (0x%08X) (0x%04hX)\n"
            "loc (%.7g, %.7g, %.7g) facing (%g degrees)\n"
            "transport (0x%016I64X)\n"
            "time moved (%u), time fallen (%u), sim time (%d)\n"
            "fall start elevation (%.7g), jump velocity (%.7g)\n"
            "spline {\n"
            "    flags (0x%08X)\n"
            "    elapsed (%d)\n"
            "    duration (%u)\n"
            "    destination (%g,%g,%g)\n"
            "}",
            expression,
            this->m_ownerGuid->m_guid,
            mover,
            this->m_flags,
            this->m_moveFlags2,
            this->m_position.x,
            this->m_position.y,
            this->m_position.z,
            this->m_facing,
            this->m_transportGUID.m_guid,
            this->m_anchorElapsedMs,
            this->m_fallTimeMs,
            simTime,
            this->m_fallStartZ,
            this->m_fallVelocity,
            this->m_spline->flags,
            static_cast<int32_t>(this->m_spline->start),
            this->m_spline->duration,
            this->m_spline->finalDestination.x,
            this->m_spline->finalDestination.y,
            this->m_spline->finalDestination.z);
    }

    return SErrDisplayErrorFmt(
        STORM_ERROR_ASSERTION,
        fileName,
        lineNumber,
        0,
        1,
        "\"%s\"\n"
        "guid (0x%016I64X) (%s)\n"
        "move flags (0x%08X) (0x%04hX)\n"
        "loc (%.7g, %.7g, %.7g) facing (%g degrees)\n"
        "transport (0x%016I64X)\n"
        "time moved (%u), time fallen (%u), sim time (%d)\n"
        "fall start elevation (%.7g), jump velocity (%.7g)\n"
        "spline (none)",
        expression,
        this->m_ownerGuid->m_guid,
        mover,
        this->m_flags,
        this->m_moveFlags2,
        this->m_position.x,
        this->m_position.y,
        this->m_position.z,
        this->m_facing,
        this->m_transportGUID.m_guid,
        this->m_anchorElapsedMs,
        this->m_fallTimeMs,
        simTime,
        this->m_fallStartZ,
        this->m_fallVelocity);
}

// Assertion builds only. 12213 0x00361700 (callers RequestMove and the GetMoveFacets check below); 4.1 names it
// CMovement_C::DisplayVectorAssertion(char const*, unsigned int, C3Vector const&, unsigned int, C3Vector const&) const.
// The "sim time" line prints the time argument here, not the globals' clock.
int32_t CMovement_C::DisplayVectorAssertion(const char* fileName, int32_t lineNumber, const C3Vector& position, uint32_t time, const C3Vector& move) const {
    const char* mover = this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover ? "active mover" : "not active mover";

    if (this->m_spline) {
        return SErrDisplayErrorFmt(
            STORM_ERROR_ASSERTION,
            fileName,
            lineNumber,
            0,
            1,
            "Move vector out of bounds:\n"
            "guid (%#018I64x) (%s)\n"
            "flags (%#010x)(%#06hx)\n"
            "current speed (%.7g)\n"
            "loc (%.7g, %.7g, %.7g) facing (%g degrees)\n"
            "transport (%#018I64x)\n"
            "time moved (%u), time fallen (%u), sim time (%d)\n"
            "fall start elevation (%.7g), jump velocity (%.7g)\n"
            "move (%.7g, %.7g, %.7g)\n"
            "spline {\n"
            "    flags (%#010x)\n"
            "    elapsed (%d)\n"
            "    duration (%u)\n"
            "    destination (%g,%g,%g)\n"
            "}",
            this->m_ownerGuid->m_guid,
            mover,
            this->m_flags,
            this->m_moveFlags2,
            this->m_currentSpeed,
            position.x,
            position.y,
            position.z,
            this->m_facing,
            this->m_transportGUID.m_guid,
            this->m_anchorElapsedMs,
            this->m_fallTimeMs,
            time,
            this->m_fallStartZ,
            this->m_fallVelocity,
            move.x,
            move.y,
            move.z,
            this->m_spline->flags,
            static_cast<int32_t>(this->m_spline->start),
            this->m_spline->duration,
            this->m_spline->finalDestination.x,
            this->m_spline->finalDestination.y,
            this->m_spline->finalDestination.z);
    }

    return SErrDisplayErrorFmt(
        STORM_ERROR_ASSERTION,
        fileName,
        lineNumber,
        0,
        1,
        "Move vector out of bounds:\n"
        "guid (%#018I64x) (%s)\n"
        "flags (%#010x)(%#06hx)\n"
        "current speed (%.7g)\n"
        "loc (%.7g, %.7g, %.7g) facing (%g degrees)\n"
        "transport (%#018I64x)\n"
        "time moved (%u), time fallen (%u), sim time (%d)\n"
        "fall start elevation (%.7g), jump velocity (%.7g)\n"
        "move (%.7g, %.7g, %.7g)\n"
        "spline (none)",
        this->m_ownerGuid->m_guid,
        mover,
        this->m_flags,
        this->m_moveFlags2,
        this->m_currentSpeed,
        position.x,
        position.y,
        position.z,
        this->m_facing,
        this->m_transportGUID.m_guid,
        this->m_anchorElapsedMs,
        this->m_fallTimeMs,
        time,
        this->m_fallStartZ,
        this->m_fallVelocity,
        move.x,
        move.y,
        move.z);
}

// Assertion builds only (name inferred). 12213 0x00361C70, called once from GetMoveFacets (Collide.cpp:1413): the
// moved position must be finite and inside the 17066.666 yard world square.
void CMovement_C::CheckMoveVector(const char* fileName, int32_t lineNumber, const C3Vector& position, uint32_t time, const C3Vector& move) const {
    float x = position.x + move.x;
    float y = position.y + move.y;
    float z = position.z + move.z;

    if (!CMath::finite_(x) || !CMath::finite_(y) || !CMath::finite_(z)) {
        this->DisplayVectorAssertion(fileName, lineNumber, position, time, move);
        return;
    }

    float gridY = -(y - 17066.666f);
    float gridX = -(x - 17066.666f);

    if (gridY < 0.0f || gridY >= 34133.332f || gridX < 0.0f || gridX >= 34133.332f) {
        this->DisplayVectorAssertion(fileName, lineNumber, position, time, move);
    }
}
#endif

// VERIFY: 9474deaa manual
// OFFSET: 0x0072FE00
CMovement_C::~CMovement_C() {
    this->Disable();
}

// VERIFY: 927722c0 manual
// OFFSET: 0x006EBD30
CMovement_C::CMovement_C(const C3Vector& position, float facing, const WOWGUID& ownerGuid, CGUnit_C* unit) : CMovementShared(WOWGUID(), position, facing, ownerGuid) {
    this->m_collisionRadius = 0.33333334f;
    this->m_collisionHeight = 2.0277777f;
    this->m_stepUpHeight = 1.0f;
    this->m_interpolationPos.x = 0.0f;
    this->m_interpolationPos.y = 0.0f;
    this->m_interpolationPos.z = 0.0f;
    this->m_timeSkewIndex = 0;
    this->m_interpolation = 0;
    this->m_moveStartDelay = 0;
    this->m_unit = unit;
    this->CalcDirection(0);

    for (uint32_t i = 0; i < 16; i++) {
        this->m_timeSkewSamples[i] = -50;
    }

    for (uint32_t i = 16; i < 32; i++) {
        this->m_timeSkewSamples[i] = 50;
    }

    this->m_timeSkew = 50;
}

// VERIFY: 4914c81c manual
// OFFSET: 0x006E90E0
void CMovement_C::GetMoveStatus(NETMESSAGE msgId, uint32_t gameTime, CMovementStatus* status) const {
    status->moveFlags = this->m_flags & ~MOVEMENTFLAG_LOCAL_MASK;
    CMovementShared::GetMoveStatus(msgId, gameTime, status);
}

// VERIFY: da8cd466 auto
// OFFSET: 0x006EB3B0
int32_t CMovement_C::HandlePendingActions() {
    uint32_t oldFlags = this->m_flags;

    if (oldFlags & MOVEMENTFLAG_PENDING_STOP) {
        this->ForceStopMove(1);

        if (this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover && !this->m_moveQueue.HasEventBetween(PMOVE_MOVE_START_FWD, PMOVE_MOVE_START_BWD)) {
            CGInputControl::GetActive()->UpdateMoveStopped();
        }
    }

    if (this->m_flags & MOVEMENTFLAG_PENDING_STRAFE_STOP) {
        this->ForceStopStrafe();
    }

    if (this->m_flags & MOVEMENTFLAG_PENDING_MOVE_MASK) {
        this->StartMove(this->m_flags & MOVEMENTFLAG_PENDING_FORWARD, 0);
    }

    if (this->m_flags & MOVEMENTFLAG_PENDING_STRAFE_MASK) {
        this->StartStrafe(this->m_flags & MOVEMENTFLAG_PENDING_STRAFE_LEFT);
    }

    this->m_flags &= ~MOVEMENTFLAG_PENDING_MASK;
    return (oldFlags ^ this->m_flags) & MOVEMENTFLAG_HORIZONTAL_MOVE_MASK;
}

// VERIFY: 29d51d84 manual
// OFFSET: 0x006E9FF0
void CMovement_C::Launch(const C2Vector& direction, float speed, float verticalSpeed) {
    STORM_ASSERT(!IsSplineFlyer());

    if (this->m_flags & MOVEMENTFLAG_SWIMMING) {
        this->StopSwim();
    } else if (this->m_flags & MOVEMENTFLAG_FLYING) {
        this->StopFlying();
    }

    if (this->m_flags & MOVEMENTFLAG_ROOT) {
        this->m_flags = (this->m_flags & ~(MOVEMENTFLAG_ROOT | MOVEMENTFLAG_PENDING_ROOT)) | MOVEMENTFLAG_PENDING_ROOT;
    }

    this->m_flags &= ~MOVEMENTFLAG_CAN_FLY;
    this->StartFalling(verticalSpeed);
    this->m_moveDir2D = direction;
    this->m_moveDir = C3Vector(direction.x, direction.y, 0.0f);

    WOWGUID transport = *(const WOWGUID*)&this->m_transportGUID;

    if (transport && this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover) {
        C44Matrix matrix;
        MovementGetTransportMtxX(transport, &matrix, *this->m_ownerGuid, __FILE__, __LINE__);
        C44Matrix inverse = matrix.AffineInverse();

        this->m_moveDir = C3Vector(
            inverse.b0 * this->m_moveDir2D.y + this->m_moveDir2D.x * inverse.a0,
            inverse.b1 * this->m_moveDir2D.y + inverse.a1 * this->m_moveDir2D.x,
            inverse.b2 * this->m_moveDir2D.y + inverse.a2 * this->m_moveDir2D.x);
        this->m_moveDir2D = C2Vector(this->m_moveDir);

        float lengthSq = this->m_moveDir2D.y * this->m_moveDir2D.y + this->m_moveDir2D.x * this->m_moveDir2D.x;

        if (lengthSq > FEQUAL_EPSILON) {
            float scale = 1.0f / CMath::sqrt_(lengthSq);
            this->m_moveDir2D.x = this->m_moveDir2D.x * scale;
            this->m_moveDir2D.y = scale * this->m_moveDir2D.y;
        }
    }

    this->m_currentSpeed = speed;
    this->m_flags = (this->m_flags & ~MOVEMENTFLAG_BACKWARD) | MOVEMENTFLAG_FORWARD | MOVEMENTFLAG_PENDING_STOP;
}

// VERIFY: 9bb92d2b auto
// OFFSET: 0x006EBE50
void CMovement_C::SplineToggleEnableFlying(BOOL enable) {
    if (enable) {
        if (this->StartFlight()) {
            this->HandlePendingActions();
        }
    } else {
        this->StopFlying();
    }
}

// VERIFY: 6e48f367 auto
// OFFSET: 0x006E9B70
void CMovement_C::UpdateHeartbeatTimerA(uint32_t time) {
    if (this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover) {
        MovementGetGlobals()->SetNextHeartBeatTime(time + HEARTBEAT_INTERVAL_MS);
    }
}

// VERIFY: cd3e6593 auto
// OFFSET: 0x006EAA50
int32_t CMovement_C::ComputeLegalRawFacingRange(float& min, float& max) const {
    CGUnit_C* unit = this->m_unit;
    CVehicle_C* vehicle = unit->m_vehicle;

    if (!vehicle || !vehicle->m_vehicleRec) {
        return 0;
    }

    VehicleRec* rec = vehicle->m_vehicleRec;

    if (!rec || !(rec->m_flags & VehicleRec::FLAGS::LIMIT_FACING)) {
        return 0;
    }

    float facing = unit->m_vehicle->m_rawFacing;
    min = facing - rec->m_facingLimitRight;
    max = facing + rec->m_facingLimitLeft;
    return 1;
}

// VERIFY: 08ba40d8 manual
// OFFSET: 0x006EF3D0
void CMovement_C::OnTurnToAngleLocal(uint32_t eventTime, float facing) {
    float min;
    float max;

    if (this->ComputeLegalRawFacingRange(min, max)) {
        CMovement_C::WrapFacingToRange(facing, min, max);

        if (facing < min) {
            facing = min;
        } else if (max <= facing) {
            facing = max;
        }
    }

    this->AddPlayerMoveEvent(eventTime, MOVEEVENT_TURN_TO_ANGLE, true, 0, facing, 0.0f, 0);
}

// VERIFY: 77cf4a10 manual
// OFFSET: 0x006EE940
void CMovement_C::OnSwimStartLocal(uint32_t eventTime) {
    if (this->IsSplineMover()) {
        this->OnSplineStartSwim();
        this->m_unit->ProcessLocalMoveEvent(eventTime, MSG_MOVE_START_SWIM, true, 0.0f, 0, 0, 255);
        return;
    }

    this->AddPlayerMoveEvent(eventTime, PMOVE_MOVE_START_SWIM, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: a91c7c3b manual
// OFFSET: 0x006EEA50
void CMovement_C::OnSwimStopLocal(uint32_t eventTime) {
    if (this->IsSplineMover()) {
        this->StopSwim();

        if ((this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) || this->m_moveQueue.Head()) {
            this->AddToMoversList();
        }

        this->m_unit->ProcessLocalMoveEvent(eventTime, MSG_MOVE_STOP_SWIM, true, 0.0f, 0, 0, 255);
        return;
    }

    this->AddPlayerMoveEvent(eventTime, PMOVE_MOVE_STOP_SWIM, true, 0, 0.0f, 0.0f, 0);
}

// VERIFY: 1011e33b auto
// OFFSET: 0x006F0F70
void CMovement_C::OnTurnStartLocal(uint32_t eventTime, int32_t left) {
    float min;
    float max;

    if (this->ComputeLegalRawFacingRange(min, max)) {
        this->OnTurnToAngleLocal(eventTime, left ? max : min);
        return;
    }

    this->AddPlayerMoveEvent(eventTime, left ? PMOVE_TURN_START_LFT : PMOVE_TURN_START_RGT, true, 0, 0.0f, 0.0f, 0);
    this->m_moveQueue.UnlinkEventById(MOVEEVENT_STOP_TURN_AT_ANGLE);
    CGInputControl::GetActive()->OnTurnToAngleStop();
}

// VERIFY: 0d7fb371 manual
// OFFSET: 0x006F1310
void CMovement_C::OnPitchStartLocal(uint32_t eventTime, int32_t up) {
    CVehicle_C* vehicle = this->m_unit->m_vehicle;
    VehicleRec* rec = vehicle ? vehicle->m_vehicleRec : nullptr;

    if (rec && (rec->m_flags & VehicleRec::FLAGS::USE_PITCH_LIMITS)) {
        this->OnPitchToAngleLocal(eventTime, up ? rec->m_pitchMax : rec->m_pitchMin);
        return;
    }

    this->AddPlayerMoveEvent(eventTime, up ? PMOVE_PITCH_START_UP : PMOVE_PITCH_START_DOWN, true, 0, 0.0f, 0.0f, 0);
    this->m_moveQueue.UnlinkEventById(MOVEEVENT_STOP_PITCH_AT_ANGLE);
    CGInputControl::GetActive()->OnPitchToAngleStop();
}

// VERIFY: d22f991a auto
// OFFSET: 0x007164B0
void CMovement_C::WriteMovementStatusToPacket(uint32_t msgId, uint32_t time, CDataStore* msg) const {
    if (msgId == MSG_MOVE_TELEPORT_ACK) {
        msg->Put(time);
        return;
    }

    CMovementStatus status;
    this->GetMoveStatus(static_cast<NETMESSAGE>(msgId), time, &status);
    *msg << status;
}

// VERIFY: cc7ae3d9 auto
// OFFSET: 0x006E8FF0
int32_t CMovement_C::CollisionBoxDoesntFit(float width, float height, float scale) {
    float radius = width * scale * 0.5f;

    if (radius * 1.849399f > scale) {
        radius = scale * 0.54071623f;
    }

    return this->BoxDoesntFit(height * scale, radius);
}

// VERIFY: 4eb4d8a8 auto
// OFFSET: 0x006E9270
void CMovement_C::SendFallReset(uint32_t time) {
    this->m_unit->OnCollideFallReset(time);
}

// VERIFY: 19cf6d99 auto
// OFFSET: 0x006EC7B0
int32_t CMovement_C::SetTransport(WOWGUID transport) {
    if (this->m_unit->m_obj->m_guid != CGUnit_C::s_activeMover) {
        return 0;
    }

    if (this->IsSplineMover()) {
        return 0;
    }

    if (!transport && this->m_transportGUID && MovementInsideTransport(this->m_transportGUID, this->m_position)) {
        return 0;
    }

    return this->ForceSetTransportInt(transport, 255, 0);
}

// VERIFY: 1038edbb auto
// OFFSET: 0x006EAE70
void CMovement_C::OnSplineStop(uint32_t eventTime) {
    this->m_spline->flags |= SPLINEFLAG_NO_SPLINE;

    if (this->m_spline->flags & SPLINEFLAG_PARABOLIC) {
        this->m_unit->OnCollideFallLand(0, 1);
    }

    if (this->m_spline->flags & SPLINEFLAG_FALL_MASK) {
        this->StopFalling();
    }

    this->SetJumpSplineInAir(0);
    CGUnit_C* unit = this->m_unit;

    if (unit->m_obj->m_guid != CGUnit_C::s_activeMover) {
        return;
    }

    CMoveSpline* spline = this->m_spline;
    uint32_t splineId = spline->id;

    if (spline && (spline->flags & SPLINEFLAG_PARABOLIC)) {
        unit->OnCollideFallLand(0, 1);
    }

    this->RemoveSpline();

    if (this->TryStartFalling()) {
        this->AddToMoversList();
    }

    this->m_unit->SendSplineDone(eventTime, splineId);
    STORM_ASSERT(!IsTranslating() || int32_t(eventTime - MovementGetGlobals()->GetNextHeartBeatTime()) < 0);
    // 12213: "!IsTranslating() || !(!(int((eventTime)-(((CMovementGlobals *)MovementGetGlobals())->GetNextHeartBeatTime())) < 0))"
}

// VERIFY: c68d5a1e auto
// OFFSET: 0x006E9B20
void CMovement_C::SkipTime(uint32_t time) {
    if (this->m_unit->m_obj->m_guid != CGUnit_C::s_activeMover) {
        return;
    }

    CMovementGlobals* globals = MovementGetGlobals();
    STORM_ASSERT(globals);
    this->m_unit->SendTimeSkip(time);
    globals->SetNextHeartBeatTime(globals->GetNextHeartBeatTime() + (time));
}

// VERIFY: 728cff7e manual
// OFFSET: 0x006EB0B0
void CMovement_C::CallMoveEventHandlers(uint32_t time, uint32_t remaining, uint32_t oldFlags, uint32_t oldFlags2, int32_t jumping, int32_t transportChanged) {
    CMoveSpline* spline = this->m_spline;

    if (!remaining && spline && !(spline->flags & SPLINEFLAG_NO_SPLINE) && (this->m_flags & MOVEMENTFLAG_MOVE_MASK) && (spline->flags & SPLINEFLAG_DONE)) {
        this->ForceStopMove(1);
        this->SnapToSpline(this->m_spline->finalDestination, 0);
        spline = this->m_spline;

        if (spline->flags & SPLINEFLAG_FINAL_ANGLE) {
            this->m_facing = spline->face.m_angle;
        } else if (spline->flags & SPLINEFLAG_FINAL_TARGET) {
            CGObject_C* target = ClntObjMgrObjectPtr(spline->face.m_target, TYPE_OBJECT, __FILE__, __LINE__);

            if (target) {
                C3Vector targetPosition = target->GetPosition();
                C3Vector position = this->GetPosition();
                this->SetFacing(CalculateFacingTo(&position, &targetPosition));
            }
        } else if (spline->flags & SPLINEFLAG_FINAL_POINT) {
            this->m_facing = CalculateFacingTo(&this->m_position, reinterpret_cast<const C3Vector*>(spline->face.m_point));
        }

        uint32_t splineFlags = this->m_spline->flags;
        uint32_t parabolic = splineFlags & SPLINEFLAG_PARABOLIC;
        uint32_t falling = splineFlags & SPLINEFLAG_FALL_MASK;
        this->OnSplineStop(time);

        if (falling) {
            this->m_unit->OnCollideFallLand(oldFlags, parabolic);
        } else {
            this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_STOP, false, 0.0f, 0, 0, 255);
        }
    } else if (spline && (spline->flags & SPLINEFLAG_NO_SPLINE)) {
        this->SnapToSpline(spline->finalDestination, 0);
        this->OnSplineStop(time);
    }

    if ((this->m_flags & MOVEMENTFLAG_FALLING) || !(oldFlags & MOVEMENTFLAG_FALLING) || !this->m_unit->OnCollideFallLandNotify(time, oldFlags, oldFlags2, jumping)) {
        CGUnit_C* unit = this->m_unit;

        if (transportChanged && unit->m_obj->m_guid == CGUnit_C::s_activeMover && !this->IsSplineMover()) {
            unit->SendMovementUpdate(time, CMSG_MOVE_CHANGE_TRANSPORT, 0.0f, 0, 0, 255);
        } else if ((oldFlags ^ this->m_flags) & MOVEMENTFLAG_HORIZONTAL_MOVE_MASK) {
            unit = this->m_unit;

            if (unit->m_obj->m_guid == CGUnit_C::s_activeMover && !this->IsSplineMover()) {
                unit->SendMovementUpdate(time, this->GetMoveEventMsgId(oldFlags, jumping), 0.0f, 0, 0, 255);
            }
        }
    }

    uint32_t flags = this->m_flags;

    if (((flags & MOVEMENTFLAG_FALLING) && !(oldFlags & MOVEMENTFLAG_FALLING)) || ((flags & MOVEMENTFLAG_FALLING_FAR) && !(oldFlags & MOVEMENTFLAG_FALLING_FAR))) {
        this->m_unit->OnCollideFalling();
    }

    if (!(this->m_flags & MOVEMENTFLAG_SWIMMING) && (oldFlags & MOVEMENTFLAG_SWIMMING)) {
        CGUnit_C* unit = this->m_unit;

        if (unit->m_obj->m_guid == CGUnit_C::s_activeMover && !this->IsSplineMover()) {
            unit->ProcessLocalMoveEvent(time, MSG_MOVE_JUMP, true, 0.0f, 0, 0, 255);
        }
    }
}

// VERIFY: 731c68ba auto
// OFFSET: 0x006E9380
int32_t CMovement_C::UpdatePitch(uint32_t time, CPlayerMoveEvent* event) {
    if (!this->SetPitch(event->pitch)) {
        return this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_SET_PITCH, event->needAck, 0.0f, 0, 0, 255);
    }

    int32_t liquidType;
    float height;
    int32_t liquid;

    if (!event->needAck || !World::QueryObjectLiquid(this->m_unit->m_worldObject, &liquidType, &height, &liquid) || !this->TryStartFalling()) {
        return 0;
    }

    this->m_unit->SendMovementUpdate(time, MSG_MOVE_HEARTBEAT, 0.0f, 0, 0, 255);
    return 1;
}

// VERIFY: 68d8e0b0 auto
// OFFSET: 0x006E9600
void CMovement_C::SetCollisionHeight(float height) {
    this->m_collisionHeight = height;
    this->ValidateWorldPosition(CPassenger::GetPosition(this->m_position));
}

// VERIFY: 520b8fb1 manual
// OFFSET: 0x006E9920
void CMovement_C::UpdateHoverState(BOOL hover, BOOL startFalling) {
    if (startFalling && !hover) {
        int32_t started = this->TryStartFalling();
        uint32_t flags = this->m_flags;

        if ((flags & MOVEMENTFLAG_FALLING) && !(flags & MOVEMENTFLAG_FALLING_FAR)) {
            this->m_flags = flags | MOVEMENTFLAG_FALLING_FAR;
            this->m_unit->OnCollideFalling();
        } else if (started) {
            this->m_unit->OnCollideFalling();
        }
    }

    this->Hover(hover);
}

// VERIFY: 35d20696 manual
// OFFSET: 0x006E9980
void CMovement_C::Halt() {
    this->StopFalling();
    this->m_flags &= ~(MOVEMENTFLAG_PENDING_MOTION_MASK | MOVEMENTFLAG_ASCEND_DESCEND_MASK | MOVEMENTFLAG_SPLINE_ELEVATION);

    if (this->StopTurn()) {
        this->m_unit->ProcessLocalMoveEvent(MovementGetGlobals()->GetLastUpdateTime(), MSG_MOVE_STOP_TURN, false, 0.0f, 0, 0, 255);
    }

    if (this->StopPitch()) {
        this->m_unit->ProcessLocalMoveEvent(MovementGetGlobals()->GetLastUpdateTime(), MSG_MOVE_STOP_PITCH, false, 0.0f, 0, 0, 255);
    }

    if (this->m_flags & MOVEMENTFLAG_STRAFE_MASK) {
        this->ForceStopStrafe();
        this->m_unit->ProcessLocalMoveEvent(MovementGetGlobals()->GetLastUpdateTime(), MSG_MOVE_STOP_STRAFE, false, 0.0f, 0, 0, 255);
    }

    this->ForceStopMove(0);
    this->m_flags &= ~MOVEMENTFLAG_FALL_MASK;
}

// VERIFY: e3d98fe3 auto
// OFFSET: 0x006E9F10
void CMovement_C::FinishSpline(BOOL force) {
    this->SnapToSpline(this->m_spline->finalDestination, force);
    this->m_spline->start = this->m_spline->duration;
    this->m_spline->flags |= SPLINEFLAG_DONE;
}

// VERIFY: bbf210de auto
// OFFSET: 0x006EA9B0
int32_t CMovement_C::HeartBeat(const CPlayerMoveEvent* event) {
    int32_t result = this->UpdateTransportStatus(event->transportGuid, event->seat);

    if (!result) {
        return result;
    }

    this->m_flags ^= (this->m_flags ^ event->moveFlags) & ~MOVEMENTFLAG_LOCAL_MASK;
    uint32_t falling = this->m_flags & MOVEMENTFLAG_FALLING;
    this->m_position = event->position;
    this->m_facing = event->facing;
    this->m_pitch = event->pitch;

    if (falling) {
        uint32_t fallTime = event->fallTime;
        this->m_fallTimeMs = fallTime;
        this->m_fallStartZ = this->CalcFallStartElevation(fallTime);
    }

    this->UpdateAnchors(0);
    this->CalcCurrentSpeed(0);
    return 1;
}

// INLINED: links the mover into the global movers list so CMovementGlobals updates it; counterpart of RemoveFromMoversList.
void CMovement_C::AddToMoversList() {
    if (!this->m_globalUnitsLink.IsLinked()) {
        CMovementGlobals* globals = MovementGetGlobals();

        if (globals) {
            globals->movers.LinkToHead(this);
        }
    }
}

// VERIFY: 16a88b02 auto
// OFFSET: 0x006EAF50
void CMovement_C::RemoveFromMoversList(BOOL stopSpline) {
    if (!this->m_globalUnitsLink.IsLinked()) {
        return;
    }

    if (this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) {
        return;
    }

    if (this->m_moveQueue.Head()) {
        return;
    }

    if (this->m_flags & MOVEMENTFLAG_HOVER) {
        float height;

        if (!this->GetCurrentHoverHeight(&height, nullptr, nullptr) || CMath::fnotequal8_(height, this->m_hoverHeight)) {
            return;
        }
    }

    CMoveSpline* spline = this->m_spline;

    if (spline && !(spline->flags & SPLINEFLAG_NO_SPLINE)) {
        if (stopSpline) {
            this->OnSplineStop(MovementGetGlobals()->currUpdateTime);

            if (this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) {
                return;
            }
        } else {
            spline->flags |= SPLINEFLAG_NO_SPLINE;
        }
    }

    this->m_globalUnitsLink.Unlink();
}

// VERIFY: 8de068f5 manual
// OFFSET: 0x006EBA60
void CMovement_C::GravityStateChanged() {
    CMoveSpline* spline = this->m_spline;

    if (spline && !(spline->flags & SPLINEFLAG_NO_SPLINE) && (spline->flags & SPLINEFLAG_FALLING)) {
        goto falling;
    }

    if ((spline && !(spline->flags & SPLINEFLAG_NO_SPLINE) && (spline->flags & SPLINEFLAG_FLYING)) || (this->m_moveFlags2 & MOVEFLAG2_DISABLE_GRAVITY) || (this->m_flags & MOVEMENTFLAG_DISABLE_GRAVITY)) {
        uint32_t flags = this->m_flags;
        int32_t jumping = (flags & MOVEMENTFLAG_FALLING) && 0.0f != this->m_fallVelocity;
        uint32_t oldFlags = flags & ~MOVEMENTFLAG_DISABLE_GRAVITY;
        this->StopFalling();
        this->HandlePendingActions();

        if (!(this->m_flags & MOVEMENTFLAG_FALLING) && (oldFlags & MOVEMENTFLAG_FALLING)) {
            this->m_unit->OnCollideFallLand(oldFlags, jumping);
        }

        this->RemoveFromMoversList(1);
        return;
    }

falling:
    if (this->TryStartFalling()) {
        this->AddToMoversList();
    }
}

// VERIFY: 2f45a2e1 auto
// OFFSET: 0x006EBB40
int32_t CMovement_C::FallStateChangedLocal(uint32_t time, uint32_t msgId, uint32_t oldFlags, uint32_t oldFlags2, bool needAck, float value) {
    if (this->IsFallingSwimmingFlying()) {
        if (this->m_flags & MOVEMENTFLAG_FALLING) {
            int32_t jumping = 0.0f != this->m_fallVelocity;
            this->StopFalling();
            int32_t result = this->m_unit->ProcessLocalMoveEvent(time, msgId, needAck, value, 0, 0, 255);
            this->HandlePendingActions();
            this->CallMoveEventHandlers(time, 0, oldFlags, oldFlags2, jumping, 0);
            return result;
        }

        return this->m_unit->ProcessLocalMoveEvent(time, msgId, needAck, value, 0, 0, 255);
    }

    if (this->TryStartFalling()) {
        return this->m_unit->ProcessLocalMoveEvent(time, msgId, needAck, value, 0, 0, 255);
    }

    return 0;
}

// VERIFY: 667c9636 manual
// OFFSET: 0x006EBC50
int32_t CMovement_C::TryStartFlight() {
    int32_t result = this->StartFlight();

    if (result) {
        this->HandlePendingActions();
        return 1;
    }

    return result;
}

// VERIFY: 69ee52cb manual
// OFFSET: 0x006EC170
int32_t CPlayerMoveQueue::RequeueEntry(MoveEventId eventId, uint32_t eventTime) {
    for (CPlayerMoveEvent* event = this->Head(); event; event = this->Next(event)) {
        if (event->eventId == eventId) {
            event->link.Unlink();
            event->eventTime = eventTime;
            this->Enqueue(event);
            return 1;
        }
    }

    return 0;
}

// VERIFY: 527cd32d manual
// OFFSET: 0x006EF6A0
int32_t CMovement_C::InsertTurnToAngleStop(uint32_t time, float facing) {
    float min;
    float max;
    float delta;

    if (this->ComputeLegalRawFacingRange(min, max)) {
        float current = this->m_facing;
        CMovement_C::WrapFacingToRange(current, min, max);
        delta = facing - current;
    } else {
        delta = CMath::normalizeAngleNegPiToPi_(facing - this->m_facing);
    }

    uint32_t stopTime = fabs(delta) / this->m_turnRate * 1000.0f + time;

    if (!this->m_moveQueue.RequeueEntry(MOVEEVENT_STOP_TURN_AT_ANGLE, stopTime)) {
        this->AddPlayerMoveEvent(stopTime, MOVEEVENT_STOP_TURN_AT_ANGLE, true, 0, 0.0f, 0.0f, 0);
    }

    return delta > 0.0f;
}

// VERIFY: d3e9c1b0 manual
// OFFSET: 0x006EF7A0
int32_t CMovement_C::InsertPitchToAngleStop(uint32_t time, float pitch) {
    float delta = CMath::normalizeAngleNegPiToPi_(pitch - this->m_pitch);
    uint32_t stopTime = fabs(delta) / this->m_pitchRate * 1000.0f + time;

    if (!this->m_moveQueue.RequeueEntry(MOVEEVENT_STOP_PITCH_AT_ANGLE, stopTime)) {
        this->AddPlayerMoveEvent(stopTime, MOVEEVENT_STOP_PITCH_AT_ANGLE, true, 0, 0.0f, 0.0f, 0);
    }

    return delta > 0.0f;
}

// VERIFY: 4ab3008b auto
// OFFSET: 0x006E9E20
uint32_t CMovement_C::RequestMove(uint32_t time, uint32_t elapsed, const C3Vector& move) {
    C3Vector target(move.x + this->m_anchorPos.x, this->m_anchorPos.y + move.y, this->m_anchorPos.z + move.z);
    CGUnit_C* unit = this->m_unit;

    if (unit->m_obj->m_guid == CGUnit_C::s_activeMover || !this->m_spline || (unit->m_modelFlags & OBJECT_MODEL_FLAGS::OBJECT_MODEL_FLAG_COLLIDE_MOVEMENT)) {
        C3Vector delta(target.x - this->m_position.x, target.y - this->m_position.y, target.z - this->m_position.z);
#if defined(WOWDECOMP_ASSERTIONS)
        // Assertion builds only: 12213 checks the delta here (Movement.cpp:1215).
        if (!CMath::finite_(delta.x) || !CMath::finite_(delta.y) || !CMath::finite_(delta.z)) {
            this->DisplayVectorAssertion(__FILE__, __LINE__, this->m_position, elapsed, delta);
        }
#endif
        return this->CollideRequestMove(time, elapsed, delta);
    }

    if (!(this->m_spline->flags & SPLINEFLAG_FALLING)) {
        this->StopFalling();
    }

    this->m_anchorElapsedMs += elapsed;
    this->m_position = target;
    this->ValidateWorldPosition(CPassenger::GetPosition(this->m_position));
    return elapsed;
}

// VERIFY: 617282b5 manual
// OFFSET: 0x006EF860
int32_t CMovement_C::UpdatePlayerMovement(uint32_t time) {
    CPlayerMoveEvent* event;

    while ((event = this->m_moveQueue.Head()) && static_cast<int32_t>(time - event->eventTime) >= 0) {
        CGUnit_C* unit = this->m_unit;

        if ((unit->m_vehiclePassenger && (unit->m_vehiclePassenger->m_flags & VEHICLE_PASSENGER_FLAGS::VEHICLE_PASSENGER_FLAG_WAITING_FOR_TRANSITION_ANIM))
            || (event->eventId == MOVEEVENT_TELEPORT && CGUnit_C::MaybeDeferTeleport(&event->transportGuid))) {
            return 2;
        }

        this->m_moveQueue.Head()->link.Unlink();
        uint32_t flags = this->m_flags;
        this->m_moveStartDelay = 0;
        MoveEventId eventId = event->eventId;
        bool movement = eventId <= PMOVE_STRAFE_STOP || eventId == PMOVE_FALL || eventId == PMOVE_JUMP || eventId == MOVEEVENT_SET_FLYING || eventId == MOVEEVENT_UNSET_FLYING;
        bool swim = eventId >= PMOVE_MOVE_START_SWIM && eventId <= PMOVE_MOVE_STOP_SWIM;

        if ((flags & MOVEMENTFLAG_ONTRANSPORT) && (movement || swim || eventId == MOVEEVENT_KNOCK_BACK)) {
        } else if ((flags & MOVEMENTFLAG_ROOT) && (movement || swim)) {
        } else if ((flags & MOVEMENTFLAG_PENDING_ROOT) && movement) {
        } else {
            uint32_t oldFlags = flags;
            int32_t jumping = this->IsJumping();
            int32_t stoppedFalling = 0;

            if (event->hasMoveStatus) {
                if (!(event->moveFlags & MOVEMENTFLAG_SPLINE_ENABLED)) {
                    if (this->m_spline && (this->m_spline->flags & SPLINEFLAG_PARABOLIC)) {
                        this->m_unit->OnCollideFallLand(0, 1);
                    }

                    this->RemoveSpline();
                }

                if ((this->m_flags & MOVEMENTFLAG_FALLING) && !(event->moveFlags & MOVEMENTFLAG_FALLING)) {
                    this->StopFalling();
                    stoppedFalling = 1;
                }
            }

            int32_t sent = 0;

            switch (event->eventId) {
                case PMOVE_MOVE_START_FWD:
                    this->StartMove(1, 0);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_FORWARD, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_MOVE_START_BWD:
                    this->StartMove(0, 0);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_BACKWARD, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_MOVE_STOP:
                    this->StopMove();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_STOP, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_STRAFE_START_LFT:
                    this->StartStrafe(1);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_STRAFE_LEFT, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_STRAFE_START_RGT:
                    this->StartStrafe(0);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_STRAFE_RIGHT, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_STRAFE_STOP:
                    this->StopStrafe();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_STOP_STRAFE, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case MOVEEVENT_START_ASCEND:
                    if (this->StartAscensionDescension(1)) {
                        sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_ASCEND, event->needAck, 0.0f, 0, 0, 255);
                    }

                    break;

                case MOVEEVENT_START_DESCEND:
                    if (this->StartAscensionDescension(0)) {
                        sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_DESCEND, event->needAck, 0.0f, 0, 0, 255);
                    }

                    break;

                case MOVEEVENT_STOP_ASCEND:
                    if (this->StopAscensionDescension()) {
                        sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_STOP_ASCEND, event->needAck, 0.0f, 0, 0, 255);
                    }

                    break;

                case PMOVE_FALL:
                    if (!this->TryStartFalling()) {
                        break;
                    }

                    this->m_unit->OnCollideFalling();

                    if (!event->needAck) {
                        goto heartbeat;
                    }

                    this->m_unit->SendMovementUpdate(time, MSG_MOVE_HEARTBEAT, 0.0f, 0, 0, 255);
                    sent = 1;
                    break;

                case PMOVE_JUMP:
                    if (this->Jump(1)) {
                        sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_JUMP, event->needAck, 0.0f, 0, 0, 255);
                    }

                    break;

                case PMOVE_TURN_START_LFT:
                    this->StartTurn(1);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_TURN_LEFT, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_TURN_START_RGT:
                    this->StartTurn(0);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_TURN_RIGHT, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_TURN_STOP:
                case MOVEEVENT_STOP_TURN_AT_ANGLE:
                    this->StopTurn();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_STOP_TURN, event->needAck, 0.0f, 0, 0, 255);
                    CGInputControl::GetActive()->OnTurnToAngleStop();
                    break;

                case PMOVE_PITCH_START_UP:
                    this->StartPitch(1);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_PITCH_UP, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_PITCH_START_DOWN:
                    this->StartPitch(0);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_PITCH_DOWN, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_PITCH_STOP:
                case MOVEEVENT_STOP_PITCH_AT_ANGLE:
                    this->StopPitch();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_STOP_PITCH, event->needAck, 0.0f, 0, 0, 255);
                    CGInputControl::GetActive()->OnPitchToAngleStop();
                    break;

                case PMOVE_SET_RUN_MODE:
                    this->SetRunMode(1);
                    this->m_unit->UpdateObjectEffectMovementStates();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_SET_RUN_MODE, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_SET_WALK_MODE:
                    this->SetRunMode(0);
                    this->m_unit->UpdateObjectEffectMovementStates();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_SET_WALK_MODE, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_SET_FACING:
                    this->SetRawFacing(event->facing);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_SET_FACING, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_SET_PITCH:
                    sent = this->UpdatePitch(time, event);
                    break;

                case PMOVE_MOVE_START_SWIM:
                    this->StartSwim();
                    this->HandlePendingActions();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_START_SWIM, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case PMOVE_MOVE_STOP_SWIM:
                    this->StopSwim();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_STOP_SWIM, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case MOVEEVENT_SET_RUN_SPEED:
                    this->ChangeRunSpeed(event->value);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_RUN_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_RUN_BACK_SPEED:
                    this->ChangeRunBackSpeed(event->value);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_RUN_BACK_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_WALK_SPEED:
                    this->ChangeWalkSpeed(event->value);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_WALK_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_SWIM_SPEED:
                    this->ChangeSwimSpeed(event->value);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_SWIM_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_SWIM_BACK_SPEED:
                    this->ChangeSwimBackSpeed(event->value);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_SWIM_BACK_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_FLIGHT_SPEED:
                    this->ChangeFlightSpeed(event->value);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_FLIGHT_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_FLIGHT_BACK_SPEED:
                    this->ChangeFlightBackSpeed(event->value);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_FLIGHT_BACK_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_TURN_RATE:
                    this->ChangeTurnRate(event->value);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_TURN_RATE_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_PITCH_RATE:
                    this->ChangePitchRate(event->value);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_PITCH_RATE_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_GRAVITY_ENABLE:
                    if (this->EnableGravity(1)) {
                        this->GravityStateChanged();
                    }

                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_GRAVITY_ENABLE_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_GRAVITY_DISABLE:
                    if (this->EnableGravity(0)) {
                        this->GravityStateChanged();
                    }

                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_GRAVITY_DISABLE_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_KNOCK_BACK:
                    this->Launch(C2Vector(event->value, event->launchDirY), event->launchSpeed, event->launchVerticalSpeed);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_KNOCK_BACK_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_FEATHER_FALL:
                case MOVEEVENT_NORMAL_FALL: {
                    int32_t enable = event->eventId == MOVEEVENT_FEATHER_FALL;
                    this->FeatherFall(enable);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_FEATHER_FALL_ACK, event->needAck, enable ? 1.0f : 0.0f, event->ackCounter, 0, 255);
                    this->PostFeatherFall();
                    this->m_unit->OnCollideFalling();
                    break;
                }

                case MOVEEVENT_SET_HOVER:
                    this->Hover(1);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_HOVER_ACK, event->needAck, 1.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_UNSET_HOVER:
                    if (!event->needAck || this->m_unit->IsActiveMover()) {
                        this->UpdateHoverState(0, 1);
                    } else {
                        this->UpdateHoverState(0, 0);
                    }

                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_HOVER_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_WATER_WALK:
                    this->WalkOnWater(1);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_WATER_WALK_ACK, event->needAck, 1.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_LAND_WALK:
                    this->WalkOnWater(0);

                    if (!event->needAck || this->m_unit->IsActiveMover()) {
                        this->TryStartFalling();
                    }

                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_WATER_WALK_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_ROOT: {
                    if (event->needAck && this->IsSplineMover()) {
                        this->FinishSpline(0);
                    }

                    int32_t wasJumping = this->IsJumping();
                    uint32_t rootFlags = this->m_flags;
                    uint32_t rootFlags2 = this->m_moveFlags2;
                    this->TryRoot();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_MOVE_ROOT_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    this->CallMoveEventHandlers(time, 0, rootFlags, rootFlags2, wasJumping, 0);
                    break;
                }

                case MOVEEVENT_UNROOT: {
                    BOOL wasJumping = this->IsJumping();
                    uint32_t rootFlags = this->m_flags;
                    uint32_t rootFlags2 = this->m_moveFlags2;
                    this->UnRoot(!event->needAck || this->m_unit->IsActiveMover());
                    this->m_unit->UnRootEffects();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_MOVE_UNROOT_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    this->CallMoveEventHandlers(time, 0, rootFlags, rootFlags2, wasJumping, 0);
                    break;
                }

                case MOVEEVENT_TELEPORT:
                    this->m_moveFlags2 ^= (this->m_moveFlags2 ^ event->moveExtraFlags) & MOVEFLAG2_TELEPORT_MASK;

                    if (event->hasMoveStatus) {
                        this->HeartBeat(event);
                    }

                    this->Teleport(event->transportGuid, event->position, event->facing, 1, event->needAck, event->seat);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_TELEPORT_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_FLYING: {
                    uint32_t flyFlags = this->m_flags;
                    uint32_t flyFlags2 = this->m_moveFlags2;

                    if (this->TryStartFlight()) {
                        sent = this->FallStateChangedLocal(time, CMSG_MOVE_SET_FLY, flyFlags, flyFlags2, event->needAck, 0.0f);
                        this->m_unit->UpdateObjectEffectMovementStates();
                    }

                    break;
                }

                case MOVEEVENT_UNSET_FLYING:
                    this->StopFlying();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_FLY, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case MOVEEVENT_SET_CAN_FLY:
                    this->m_flags |= MOVEMENTFLAG_CAN_FLY;
                    this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_CAN_FLY_ACK, event->needAck, 1.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_UNSET_CAN_FLY:
                    if (this->m_flags & MOVEMENTFLAG_FLYING) {
                        this->StopFlying();
                    }

                    this->m_flags &= ~MOVEMENTFLAG_CAN_FLY;
                    this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_CAN_FLY_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_TIME_SYNC:
                    if (this->m_flags & MOVEMENTFLAG_ONTRANSPORT) {
                        this->m_flags &= ~MOVEMENTFLAG_ONTRANSPORT;

                        if (this->TryStartFalling()) {
                            this->m_unit->OnCollideFalling();
                        }

                        sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_MOVE_UNROOT_ACK, false, 0.0f, 0, 0, 255);
                        this->UpdateHeartbeatTimerA(time);
                    }

                    this->SendTimeSyncResp(event->eventTime, event->ackCounter);
                    break;

                case MOVEEVENT_DISMISS_VEHICLE:
                    this->Halt();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_DISMISS_CONTROLLED_VEHICLE, event->needAck, 0.0f, 0, 0, 255);
                    break;

                case MOVEEVENT_TURN_TO_ANGLE: {
                    int32_t left = this->InsertTurnToAngleStop(time, event->facing);
                    this->StartTurn(left);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, left ? MSG_MOVE_START_TURN_LEFT : MSG_MOVE_START_TURN_RIGHT, event->needAck, 0.0f, 0, 0, 255);
                    break;
                }

                case MOVEEVENT_PITCH_TO_ANGLE: {
                    int32_t up = this->InsertPitchToAngleStop(time, event->pitch);
                    this->StartPitch(up);
                    sent = this->m_unit->ProcessLocalMoveEvent(time, up ? MSG_MOVE_START_PITCH_UP : MSG_MOVE_START_PITCH_DOWN, event->needAck, 0.0f, 0, 0, 255);
                    break;
                }

                case MOVEEVENT_CHANGE_SEAT:
                    this->Halt();
                    sent = this->m_unit->ProcessLocalMoveEvent(time, CMSG_CHANGE_SEATS_ON_CONTROLLED_VEHICLE, event->needAck, 0.0f, 0, event->transportGuid.m_guid, event->seat);
                    break;

                case MOVEEVENT_SET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY:
                    this->m_moveFlags2 |= MOVEFLAG2_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY;
                    this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY_ACK, event->needAck, 1.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_UNSET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY:
                    this->m_moveFlags2 &= ~MOVEFLAG2_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY;
                    this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY_ACK, event->needAck, 0.0f, event->ackCounter, 0, 255);
                    break;

                case MOVEEVENT_SET_COLLISION_HEIGHT:
                    this->SetCollisionHeight(event->value);
                    this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_COLLISION_HGT_ACK, event->needAck, event->value, event->ackCounter, 0, 255);
                    break;

                default:
                    break;
            }

            if (event->needAck && !sent && (this->m_flags & MOVEMENTFLAG_MOVING_MASK) && !(oldFlags & MOVEMENTFLAG_MOVING_MASK)) {
                this->UpdateHeartbeatTimerA(time);
            }

        heartbeat:
            if (event->eventId != MOVEEVENT_TELEPORT) {
                this->m_unit->m_clientFlags |= UNIT_CLIENT_FLAGS::UNIT_CLIENT_FLAG_ALLOW_VEHICLE_TRANSITION;

                if (event->hasMoveStatus && this->HeartBeat(event) && stoppedFalling) {
                    this->m_unit->OnCollideFallLand(oldFlags, jumping);
                }

                this->m_unit->m_clientFlags &= ~UNIT_CLIENT_FLAGS::UNIT_CLIENT_FLAG_ALLOW_VEHICLE_TRANSITION;
            }

            this->SetInterpolation(time);
        }

        event->link.Unlink();
        CPlayerMoveQueue::s_freeList.LinkToTail(event);
    }

    return this->m_moveQueue.Head() || (this->m_flags & MOVEMENTFLAG_ACTIVE_MASK);
}

// VERIFY: 18abb990 manual
// OFFSET: 0x006EAC40
void CMovement_C::ApplyMovement(uint32_t time, uint32_t elapsed) {
    if (!World::IsValidPosition(this->m_position.x, this->m_position.y, this->m_position.z, 2.0f)) {
        return;
    }

    if (!elapsed) {
        return;
    }

    C3Vector destination;
    uint32_t consumed = 0;

    if (this->IsSplineMover()) {
        destination = this->m_spline->finalDestination;
    }

    int32_t interpolated = 0;

    while (true) {
        uint32_t flags = this->m_flags;

        if (!(flags & MOVEMENTFLAG_ACTIVE_MASK) && (!(flags & MOVEMENTFLAG_HOVER) || (flags & MOVEMENTFLAG_ROOT))) {
            break;
        }

        uint32_t step = elapsed - consumed;
        C3Vector move;
        this->m_anchorElapsedMs += step;

        if (this->IsSplineMover()) {
            if (!this->PlotUnitSplineMovement(time, step, &destination)) {
                return;
            }

            move.x = destination.x - this->m_anchorPos.x;
            move.y = destination.y - this->m_anchorPos.y;
            move.z = destination.z - this->m_anchorPos.z;
        } else {
            if (!this->PlotUnitMovement(this->GetMoveStartTime(step), &move) && !(this->m_flags & MOVEMENTFLAG_HOVER)) {
                return;
            }

            if (this->m_moveFlags2 & MOVEFLAG2_INTERP_MASK) {
                C3Vector target(this->m_anchorPos.x + move.x, this->m_anchorPos.y + move.y, this->m_anchorPos.z + move.z);

                if (this->Interpolate(time - step, step, &target, &this->m_facing, &this->m_pitch)) {
                    interpolated = 1;
                    move.x = target.x - this->m_anchorPos.x;
                    move.y = target.y - this->m_anchorPos.y;
                    move.z = target.z - this->m_anchorPos.z;
                }
            }
        }

        consumed += this->RequestMove(time - step, step, move);

        if (interpolated) {
            this->UpdateAnchors(0);
        }

        if (consumed >= elapsed) {
            break;
        }
    }

    if (this->IsValidPosition()) {
        CMoveSpline* spline = this->m_spline;

        if (spline && !(spline->flags & SPLINEFLAG_NO_SPLINE)) {
            this->SnapToSpline(destination, 0);
        }

        if (this->IsSplineFlyer()) {
            this->UpdateAnchors(0);
        }
    }
}

// VERIFY: d4ff9c2f manual
// OFFSET: 0x006F09F0
void CMovement_C::ExecuteMovement(uint32_t time, uint32_t lastTime) {
    uint32_t cursor = lastTime;
    uint32_t delta = time - lastTime;
    uint32_t total = delta;
    uint32_t processed = 0;
    CMovementGlobals* globals = MovementGetGlobals();
    STORM_ASSERT(globals);
    int32_t result;

    if (delta > 250) {
        cursor = time - 250;
        this->SkipTime(delta - 250);
        total = 250;
        delta = 250;
    } else if (!delta) {
        goto done;
    }

    while (true) {
        uint32_t step = delta - processed;
        CPlayerMoveEvent* head = this->m_moveQueue.Head();

        if (head) {
            int32_t untilEvent = head->eventTime - cursor;

            if (untilEvent < 0) {
                untilEvent = 0;
            }

            if (step > static_cast<uint32_t>(untilEvent)) {
                step = untilEvent;
            }
        }

        if (this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover && !this->IsSplineMover() && (this->m_flags & MOVEMENTFLAG_MOVING_MASK)) {
#if defined(WOWDECOMP_ASSERTIONS)
            // Assertion builds only: 12213 Movement.cpp:789, 3.0.2 Movement.cpp:779 (without the move flags line).
            if (static_cast<int32_t>(cursor - globals->GetNextHeartBeatTime()) >= 0) {
                SErrPrepareAppFatal(__FILE__, __LINE__);
                SErrDisplayAppFatal(
                    "Heart beat time fell behind:\n"
                    "updateTime(%#010x), next heart beat time(%#010x)\n"
                    "last set by %s(%d)\n"
                    "move flags(%#010x)(%#010x)",
                    cursor,
                    globals->GetNextHeartBeatTime(),
                    globals->m_nextHeartBeatFile,
                    globals->m_nextHeartBeatLine,
                    this->m_flags,
                    this->m_moveFlags2);
            }
#endif

            if (globals->GetNextHeartBeatTime() - cursor < step) {
                step = globals->GetNextHeartBeatTime() - cursor;
            }
        }

        cursor += step;
        globals->SetCurrUpdateTime(cursor);

        if (step) {
            uint32_t flags = this->m_flags;

            if (flags & (MOVEMENTFLAG_ACTIVE_MASK | MOVEMENTFLAG_HOVER)) {
                if (flags & MOVEMENTFLAG_ONTRANSPORT) {
                    globals->SetNextHeartBeatTime(globals->GetNextHeartBeatTime() + (step));
                } else {
                    this->ApplyMovement(cursor, step);

                    if (this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover && (this->m_flags & MOVEMENTFLAG_MOVING_MASK) && !this->IsSplineMover() && static_cast<int32_t>(cursor - globals->GetNextHeartBeatTime()) >= 0) {
                        this->m_unit->SendMovementUpdate(cursor, MSG_MOVE_HEARTBEAT, 0.0f, 0, 0, 255);
                    }
                }
            }

            processed += step;
        }

        result = this->UpdatePlayerMovement(cursor);

        if (result != 1) {
            break;
        }

        if (processed >= total) {
            goto done;
        }

        delta = total;
    }

    if (result) {
        if (this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover) {
            globals->SetNextHeartBeatTime(globals->GetNextHeartBeatTime() + (total - processed));
        }
    } else {
        this->RemoveFromMoversList(1);
    }

done:
    this->m_unit->OnMoveUpdate(time, 0, 0);

    if (std::isnan(static_cast<double>(this->m_position.x)) || std::isnan(static_cast<double>(this->m_position.y)) || std::isnan(static_cast<double>(this->m_position.z))) {
        ConsolePrintf("Mover at invalid position");
    }

    this->m_unit->m_modelFlags &= ~OBJECT_MODEL_FLAGS::OBJECT_MODEL_FLAG_COLLIDE_MOVEMENT;
}

// VERIFY: 8023e94a manual
// OFFSET: 0x006F13E0
void CMovement_C::MoveUnits(uint32_t time, uint32_t lastUpdateTime) {
    CMovementGlobals* globals = MovementGetGlobals();

    if (!globals) {
        return;
    }

    CMovement_C* mover = globals->movers.Head();

    while (mover) {
        CMovement_C* next = globals->movers.Next(mover);

        if (mover->m_flags & MOVEMENTFLAG_SPLINE_ENABLED) {
            mover->SkipTime(time - lastUpdateTime);
        } else {
            mover->ExecuteMovement(time, lastUpdateTime);
        }

        mover = next;
    }
}

// VERIFY: 1ce66aca manual
// OFFSET: 0x006E9C30
int32_t CMovement_C::PlotUnitSplineMovement(uint32_t time, uint32_t elapsed, C3Vector* position) {
    BOOL wasInAir = (this->m_moveFlags2 & MOVEFLAG2_JUMP_SPLINE_IN_AIR) && this->IsSplineMover() && (this->m_spline->flags & SPLINEFLAG_PARABOLIC);
    BOOL wasAnimTier = (this->m_moveFlags2 & MOVEFLAG2_ANIM_TIER_IN_TRANS) && this->IsSplineMover() && (this->m_spline->flags & SPLINEFLAG_ANIMATION);

    if (!this->CMovementShared::PlotUnitSplineMovement(time, position)) {
        return 0;
    }

    if (!wasInAir && (this->m_moveFlags2 & MOVEFLAG2_JUMP_SPLINE_IN_AIR) && this->IsSplineMover() && (this->m_spline->flags & SPLINEFLAG_PARABOLIC)) {
        this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_JUMP, true, 0.0f, 0, 0, 255);
    }

    if (!wasAnimTier && (this->m_moveFlags2 & MOVEFLAG2_ANIM_TIER_IN_TRANS) && this->IsSplineMover() && (this->m_spline->flags & SPLINEFLAG_ANIMATION)) {
        this->m_unit->SetAnimType(static_cast<uint8_t>(this->m_spline->flags));
    }

    uint32_t flags = this->m_flags;

    if (!(flags & MOVEMENTFLAG_MOVING_MASK)) {
        return 1;
    }

    float dx = position->x - this->m_position.x;
    float dy = position->y - this->m_position.y;
    float dz = position->z - this->m_position.z;
    float distSq = dx * dx + dy * dy;
    float dt = elapsed * 0.001f;

    if (distSq / (dt * dt) <= 3600.0f && dz * dz + distSq <= 9.0f) {
        return 1;
    }

#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: movement logs. 0.9.1 CMovement::PlotUnitSplineMovement (0x003534A4) wrote this to the fall log
    // when the unit was more than 3 yards from its spline point; 3.3.5 also snaps a unit moving faster than 60 yards
    // per second, which logs the same line.
    CMovementShared::FallLogWrite("0x%016I64X: %g away from path, forcing to (%.7g,%.7g,%.7g)\n", this->m_unit->m_obj->m_guid.m_guid, sqrt(dz * dz + distSq), position->x, position->y, position->z);
#endif

    this->m_position = *position;

    if (flags & MOVEMENTFLAG_FALLING) {
        if (this->IsOnFallingSpline()) {
            this->m_fallTimeMs = this->m_spline->start;
        } else {
            this->m_fallStartZ = this->CalcFallStartElevation(this->m_fallTimeMs);
        }
    }

    this->ValidateWorldPosition(this->GetPosition(this->m_position));
    return 0;
}

// VERIFY: 1b35a700 manual
// OFFSET: 0x006EC400
int32_t CMovement_C::ForceSetTransportInt(WOWGUID transport, uint8_t seat, BOOL force) {
    if ((transport == this->m_transportGUID && seat == this->m_transportSeat) || (!force && this->m_spline) || (transport && !MovementObjIsTransport(transport))) {
        return 0;
    }

    if (this->m_transportGUID && !ClntObjMgrObjectPtr(this->m_transportGUID, TYPE_OBJECT, __FILE__, __LINE__)) {
        DebugLog("CMovementData_C::ForceSetTransportInt() was called with an invalid m_transportGUID: (m_transportGUID: %016I64X) (guid: %016I64X)", this->m_transportGUID, transport);
        this->m_transportGUID = WOWGUID();
        return 0;
    }


    if (this->m_transportGUID.IsVehicle() || this->m_transportGUID.IsPlayer() || transport.IsVehicle() || transport.IsPlayer()) {
        this->m_unit->VehiclePassengerOnUpdateTransport(transport, seat, 0);
    }

    this->m_transportSeat = seat;

    if (transport == this->m_transportGUID) {
        return 1;
    }

    C44Matrix transportMatrix(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);

    if (this->m_transportGUID) {
        float facing = this->RemoveFromTransport(&transportMatrix);

        if (this->m_unit->GetObjectModel()) {
            CM2Model* model = this->m_unit->GetObjectModel();

            if (model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) {
                model->ChangeFrameOfReference(nullptr);
            }
        }

        this->m_unit->RotateFacing(facing);
        this->m_unit->TrackingMakeRelativeTo(&transportMatrix, facing);


        if (this->m_transportGUID.IsVehicle() || this->m_transportGUID.IsPlayer()) {
            CGUnit_C* vehicle = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(this->m_transportGUID, TYPE_UNIT, __FILE__, __LINE__));

            if (vehicle && vehicle->m_vehicle) {
                vehicle->m_vehicle->UpdateFreeSeatMask();
            }
        } else {
            this->FixupQueuedSetFacingEvents(facing);
        }
    }

    if (transport) {
        C44Matrix inverse;
        float facing = this->AddToTransport(transport, &inverse, &transportMatrix);

        if (this->m_unit->GetObjectModel()) {
            CM2Model* model = this->m_unit->GetObjectModel();

            if (model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) {
                model->m_frameOfReferenceMatrix = transportMatrix;
                model->ChangeFrameOfReference(&model->m_frameOfReferenceMatrix);
            }
        }

        this->m_unit->RotateFacing(facing);
        this->m_unit->TrackingMakeRelativeTo(&inverse, facing);

        if (!transport.IsVehicle() && !transport.IsPlayer()) {
            this->FixupQueuedSetFacingEvents(facing);
        }

        if (this->m_flags & MOVEMENTFLAG_SWIMMING) {
            this->StopSwim();
        }

        if (this->m_transportGUID && this->m_unit->IsActiveMover()) {
            CMovementGlobals* globals = MovementGetGlobals();
            globals->m_hasTransportTime2 = globals->m_transportTime != globals->m_transportTime2;
        }
    }

    if (this->m_flags & MOVEMENTFLAG_ASCEND_DESCEND_MASK) {
        this->UpdateAnchors(0);
    }

    this->m_transportGUID = transport;
    MovementUpdateCameraYaw(*this->m_ownerGuid, WOWGUID{ this->m_unit->GetCameraRelativeTo() });
    return 1;
}

// VERIFY: 0fab2c50 manual
// OFFSET: 0x006ECF80
void CMovement_C::Teleport(WOWGUID transport, const C3Vector& position, float facing, BOOL removeSpline, BOOL needAck, uint8_t seat) {
    if (this->m_moveFlags2 & MOVEFLAG2_WAIT_FOR_VEHICLE_TRANSITION_ANIM) {
        this->m_unit->m_clientFlags |= UNIT_CLIENT_FLAGS::UNIT_CLIENT_FLAG_ALLOW_VEHICLE_TRANSITION;
    } else {
        this->m_unit->m_clientFlags &= ~UNIT_CLIENT_FLAGS::UNIT_CLIENT_FLAG_ALLOW_VEHICLE_TRANSITION;
    }

    this->ForceSetTransportInt(transport, seat, 1);
    this->m_unit->m_clientFlags &= ~UNIT_CLIENT_FLAGS::UNIT_CLIENT_FLAG_ALLOW_VEHICLE_TRANSITION;

    if (!(this->m_transportGUID == transport)) {
        return;
    }

    float dx = this->m_position.x - position.x;
    float dy = this->m_position.y - position.y;
    float dz = this->m_position.z - position.z;
    int32_t preload = dz * dz + dy * dy + dx * dx > MAX_SHORT_RANGE_TELEPORT_SQUARED;

    this->CMovementShared::Teleport(position, facing, removeSpline);
    this->RemoveFromMoversList(1);

    if ((!needAck || this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover) && this->TryStartFalling()) {
        this->AddToMoversList();
    }

    C3Vector world = this->GetPosition(this->m_position);
    this->ValidateWorldPosition(world);
    MovementUpdateCameraYaw(*this->m_ownerGuid, WOWGUID{ this->m_unit->GetCameraRelativeTo() });
    MovementUpdateWorld(*this->m_ownerGuid, world, preload);
    this->m_moveFlags2 &= (MOVEFLAG2_ALL_MASK & ~MOVEFLAG2_INTERP_MASK);
}

// VERIFY: 930c3840 manual
// OFFSET: 0x006EB730
int32_t CMovement_C::UpdateStatusInternal(uint32_t time, const CMovementStatus& status, int32_t& timeOffset, int32_t local, BOOL force) {
    if ((!this->m_spline || (this->m_spline->flags & SPLINEFLAG_NO_SPLINE))
        && this->m_unit->m_vehiclePassenger
        && (this->m_unit->m_vehiclePassenger->m_flags & VEHICLE_PASSENGER_FLAGS::VEHICLE_PASSENGER_FLAG_WAITING_FOR_TRANSITION_ANIM)) {
        return 0;
    }

    if (this->m_spline) {
        force = 1;
    }

    if (!(this->m_flags & MOVEMENTFLAG_STATUS_APPLIED)) {
        this->m_gameTime = status.gameTime;
        this->m_statusTimeMs = time;
        this->m_flags |= MOVEMENTFLAG_STATUS_APPLIED;
    }

    CMovementGlobals* globals = MovementGetGlobals();
    STORM_ASSERT(globals);

    if (static_cast<int32_t>(time - globals->GetLastUpdateTime()) < 0) {
        time = globals->GetLastUpdateTime();
    }

    int32_t serverDelta = status.gameTime - this->m_gameTime;
    int32_t localDelta = time - this->m_statusTimeMs;

    if (serverDelta > 0) {
        this->m_gameTime = status.gameTime;
    } else {
        serverDelta = 0;
    }

    timeOffset = serverDelta - localDelta;
    uint32_t skew = this->AddTimeSkewSample(serverDelta, localDelta);

    if (force) {
        this->m_statusTimeMs = time + timeOffset;
    } else {
        if (!(this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) && !this->m_moveQueue.Head()) {
            timeOffset += skew - this->m_timeSkew;
            timeOffset = static_cast<uint32_t>(timeOffset + 500) > 1500 ? (timeOffset + 500 < 0 ? -500 : 1000) : timeOffset;

            if (static_cast<int32_t>(time + timeOffset - this->m_statusTimeMs) < 0) {
                timeOffset = this->m_statusTimeMs - time;
            }

            this->m_timeSkew = skew;
        }

        timeOffset = static_cast<uint32_t>(timeOffset + 500) > 1500 ? (timeOffset + 500 < 0 ? -500 : 1000) : timeOffset;
        this->m_statusTimeMs = time + timeOffset;

        if (static_cast<int32_t>(globals->GetLastUpdateTime() - this->m_statusTimeMs) < 0) {
            return 0;
        }
    }

    uint32_t oldFlags = this->m_flags;
    int32_t falling = (oldFlags & MOVEMENTFLAG_FALLING) && this->m_fallVelocity != 0.0f;

    if (local && !force) {
        this->m_flags = oldFlags ^ ((status.moveFlags ^ oldFlags) & ~(MOVEMENTFLAG_LOCAL_MASK | MOVEMENTFLAG_PENDING_MASK | MOVEMENTFLAG_FALL_MASK));
    } else {
        this->m_flags = oldFlags ^ ((status.moveFlags ^ oldFlags) & ~MOVEMENTFLAG_LOCAL_MASK);
    }

    this->m_moveFlags2 = status.moveExtraFlags;
    this->UpdateBaseStatus(status);

    if (this->m_unit->m_modelFlags & OBJECT_MODEL_FLAGS::OBJECT_MODEL_FLAG_POST_INITED) {
        this->UpdateTransportStatus(WOWGUID{ CMovementShared::UpdateTransportStatus(status) }, status.transportSeat);
    }

    if (this->m_flags & MOVEMENTFLAG_FALLING) {
        this->UpdateFallState(status);
    } else {
        this->CalcDirection(0);

        if (oldFlags & MOVEMENTFLAG_FALLING) {
            this->m_unit->OnCollideFallLand(oldFlags, falling);
        }
    }

    if (!force) {
        this->Extrapolate(this->m_statusTimeMs, globals->GetLastUpdateTime() - this->m_statusTimeMs);
    }

    if (!(this->m_flags & MOVEMENTFLAG_ACTIVE_MASK)) {
        this->m_unit->OnMoveUpdate(time, 1, 0);
    }

    this->m_moveQueue.FreeAllExceptTimeSync();
    this->m_moveStartDelay = 0;
    return 1;
}

// VERIFY: cb3d6470 auto
// OFFSET: 0x006EC8B0
void CMovement_C::AddPlayerSpeedEvent(uint32_t eventTime, MoveEventId eventType, bool needAck, uint32_t ackCounter, float value, const CMovementStatus* status) {
    // 12213: "uint(eventType) < NUM_PMOVE_EVTS"
    CMOVEMENT_ASSERT(uint32_t(eventType) < NUM_PMOVE_EVTS);

    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, eventType);
    event->value = value;
    event->needAck = needAck;
    event->ackCounter = ackCounter;
    bool queued = this->m_moveQueue.Head() != nullptr;

    if (status) {
        event->FromMoveStatus(*status);
    }

    this->m_moveQueue.Enqueue(event);

    this->AddToMoversList();

    if (status && !queued) {
        this->SetInterpolation(MovementGetGlobals()->GetLastUpdateTime());
    }
}

// VERIFY: b4c52bb1 manual
// OFFSET: 0x006ED0F0
void CMovement_C::FlushMoveEvent(CPlayerMoveEvent* event, BOOL removeSpline) {
    uint32_t time = MovementGetGlobals()->currUpdateTime;
    event->link.Unlink();

    switch (event->eventId) {
        case PMOVE_SET_RUN_MODE:
            this->SetRunMode(1);
            break;
        case PMOVE_SET_WALK_MODE:
            this->SetRunMode(0);
            break;
        case MOVEEVENT_SET_RUN_SPEED:
            this->ChangeRunSpeed(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_RUN_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_RUN_BACK_SPEED:
            this->ChangeRunBackSpeed(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_RUN_BACK_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_WALK_SPEED:
            this->ChangeWalkSpeed(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_WALK_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_SWIM_SPEED:
            this->ChangeSwimSpeed(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_SWIM_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_SWIM_BACK_SPEED:
            this->ChangeSwimBackSpeed(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_SWIM_BACK_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_FLIGHT_SPEED:
            this->ChangeFlightSpeed(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_FLIGHT_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_FLIGHT_BACK_SPEED:
            this->ChangeFlightBackSpeed(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_FLIGHT_BACK_SPEED_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_TURN_RATE:
            this->ChangeTurnRate(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_TURN_RATE_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_PITCH_RATE:
            this->ChangePitchRate(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_PITCH_RATE_CHANGE_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_GRAVITY_ENABLE:
            this->EnableGravity(1);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_GRAVITY_ENABLE_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_GRAVITY_DISABLE:
            this->EnableGravity(0);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_GRAVITY_DISABLE_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_KNOCK_BACK:
            this->Launch(*reinterpret_cast<const C2Vector*>(&event->value), event->launchSpeed, event->launchVerticalSpeed);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_KNOCK_BACK_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_FEATHER_FALL:
            this->FeatherFall(1);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_FEATHER_FALL_ACK, event->needAck, 1.0f, event->ackCounter, 0, 0xFF);
            this->PostFeatherFall();
            this->m_unit->OnCollideFalling();
            break;
        case MOVEEVENT_NORMAL_FALL:
            this->FeatherFall(0);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_FEATHER_FALL_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            this->PostFeatherFall();
            this->m_unit->OnCollideFalling();
            break;
        case MOVEEVENT_SET_HOVER:
            this->Hover(1);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_HOVER_ACK, event->needAck, 1.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_UNSET_HOVER:
            this->UpdateHoverState(0, !event->needAck || this->m_unit->IsActiveMover());
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_HOVER_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_WATER_WALK:
            this->WalkOnWater(1);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_WATER_WALK_ACK, event->needAck, 1.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_LAND_WALK:
            this->WalkOnWater(0);

            if (!event->needAck || this->m_unit->IsActiveMover()) {
                this->TryStartFalling();
            }

            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_WATER_WALK_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_ROOT:
            if (event->needAck && this->IsSplineMover()) {
                this->FinishSpline(0);
            }

            this->TryRoot();
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_MOVE_ROOT_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_UNROOT:
            this->UnRoot(!event->needAck || this->m_unit->IsActiveMover());
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_FORCE_MOVE_UNROOT_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_TELEPORT:
            this->m_moveFlags2 ^= (this->m_moveFlags2 ^ event->moveExtraFlags) & MOVEFLAG2_TELEPORT_MASK;
            this->Teleport(event->transportGuid, event->position, event->facing, removeSpline, event->needAck, event->seat);
            this->m_unit->ProcessLocalMoveEvent(time, MSG_MOVE_TELEPORT_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_CAN_FLY:
            this->m_flags |= MOVEMENTFLAG_CAN_FLY;
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_CAN_FLY_ACK, event->needAck, 1.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_UNSET_CAN_FLY:
            if (this->m_flags & MOVEMENTFLAG_FLYING) {
                this->StopFlying();
            }

            this->m_flags &= ~MOVEMENTFLAG_CAN_FLY;
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_CAN_FLY_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_TIME_SYNC:
            if (this->m_flags & MOVEMENTFLAG_ONTRANSPORT) {
                this->m_flags &= ~MOVEMENTFLAG_ONTRANSPORT;
            }

            this->SendTimeSyncResp(event->eventTime, event->ackCounter);
            break;
        case MOVEEVENT_SET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY:
            this->m_moveFlags2 |= MOVEFLAG2_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY;
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY_ACK, event->needAck, 1.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_UNSET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY:
            this->m_moveFlags2 &= ~MOVEFLAG2_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY;
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY_ACK, event->needAck, 0.0f, event->ackCounter, 0, 0xFF);
            break;
        case MOVEEVENT_SET_COLLISION_HEIGHT:
            this->SetCollisionHeight(event->value);
            this->m_unit->ProcessLocalMoveEvent(time, CMSG_MOVE_SET_COLLISION_HGT_ACK, event->needAck, event->value, event->ackCounter, 0, 0xFF);
            break;
        default:
            break;
    }

    if (event->hasMoveStatus) {
        this->HeartBeat(event);
    }

    CPlayerMoveQueue::s_freeList.LinkToTail(event);
}

// VERIFY: 7bf10fbf auto
// OFFSET: 0x006ED7E0
void CMovement_C::FlushMoveQueue(BOOL removeSpline, BOOL halt) {
    if (s_flushingQueue) {
        return;
    }

    this->m_moveFlags2 &= (MOVEFLAG2_ALL_MASK & ~MOVEFLAG2_INTERP_MASK);
    CVehiclePassenger_C* passenger = this->m_unit->m_vehiclePassenger;
    s_flushingQueue = 1;

    if (passenger && passenger->m_vehicleAnimDeferredSpline) {
        if (passenger->m_flags & VEHICLE_PASSENGER_FLAGS::VEHICLE_PASSENGER_FLAG_WAITING_FOR_TRANSITION_ANIM) {
            passenger->StopWaitingForVehicleTransitionAnim();
        } else {
            STORM_ASSERT(!"Passenger has deferred vehicle transition spline but isn't waiting for vehicle animation");
            passenger->DeleteAllDeferredVehicleTransitionAnimSplines();
        }
    }

    while (this->m_moveQueue.Head()) {
        this->FlushMoveEvent(this->m_moveQueue.Head(), removeSpline);
    }

    if (halt || !this->m_spline || (this->m_spline->flags & SPLINEFLAG_NO_SPLINE)) {
        this->Halt();
    }

    s_flushingQueue = 0;
}

// VERIFY: 95bc9c30 manual
// OFFSET: 0x006ED990
int32_t CMovement_C::UpdateStatus(uint32_t time, const CMovementStatus& status, MoveEventId eventId, float value) {
    int32_t timeOffset;

    if (!this->UpdateStatusInternal(time, status, timeOffset, 0, 0)) {
        this->AddPlayerSpeedEvent(time + timeOffset, eventId, false, 0, value, &status);
        return 0;
    }

    if (!(status.moveFlags & MOVEMENTFLAG_SPLINE_ENABLED)) {
        if (this->m_spline && (this->m_spline->flags & SPLINEFLAG_PARABOLIC)) {
            this->m_unit->OnCollideFallLand(0, 1);
        }

        this->RemoveSpline();
    }

    if ((this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) || this->m_moveQueue.Head()) {
        this->AddToMoversList();
    } else {
        this->RemoveFromMoversList(1);
    }

    return 1;
}

// VERIFY: 601e11e6 manual
// OFFSET: 0x006EDA60
int32_t CMovement_C::UpdateFacingStatus(uint32_t time, const CMovementStatus& status) {
    int32_t timeOffset;

    if (!this->UpdateStatusInternal(time, status, timeOffset, 0, 0)) {
        this->AddPlayerSpeedEvent(time + timeOffset, PMOVE_SET_FACING, false, 0, 0.0f, &status);
        return 0;
    }

    if (!(status.moveFlags & MOVEMENTFLAG_SPLINE_ENABLED)) {
        if (this->m_spline && (this->m_spline->flags & SPLINEFLAG_PARABOLIC)) {
            this->m_unit->OnCollideFallLand(0, 1);
        }

        this->RemoveSpline();
    }

    if ((this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) || this->m_moveQueue.Head()) {
        this->AddToMoversList();
    } else {
        this->RemoveFromMoversList(1);
    }

    return 1;
}

// VERIFY: a4d55470 auto
// OFFSET: 0x006EDBE0
int32_t CMovement_C::OnRunSpeedChangeOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_RUN_SPEED, value)) {
        return 0;
    }

    return this->ChangeRunSpeed(value);
}

// VERIFY: fbc0354f auto
// OFFSET: 0x006EDCD0
int32_t CMovement_C::OnRunBackSpeedChangeOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_RUN_BACK_SPEED, value)) {
        return 0;
    }

    return this->ChangeRunBackSpeed(value);
}

// VERIFY: 97a87176 auto
// OFFSET: 0x006EDDC0
int32_t CMovement_C::OnWalkSpeedChangeOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_WALK_SPEED, value)) {
        return 0;
    }

    return this->ChangeWalkSpeed(value);
}

// VERIFY: 4cb312d1 auto
// OFFSET: 0x006EDEB0
int32_t CMovement_C::OnSwimSpeedChangeOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_SWIM_SPEED, value)) {
        return 0;
    }

    return this->ChangeSwimSpeed(value);
}

// VERIFY: 561910b3 auto
// OFFSET: 0x006EDFA0
int32_t CMovement_C::OnSwimBackSpeedChangeOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_SWIM_BACK_SPEED, value)) {
        return 0;
    }

    return this->ChangeSwimBackSpeed(value);
}

// VERIFY: 97328e94 auto
// OFFSET: 0x006EE090
int32_t CMovement_C::OnFlightSpeedChangeOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_FLIGHT_SPEED, value)) {
        return 0;
    }

    return this->ChangeFlightSpeed(value);
}

// VERIFY: e7e57f2a auto
// OFFSET: 0x006EE180
int32_t CMovement_C::OnFlightBackSpeedChangeOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_FLIGHT_BACK_SPEED, value)) {
        return 0;
    }

    return this->ChangeFlightBackSpeed(value);
}

// VERIFY: 366fff91 auto
// OFFSET: 0x006EE270
int32_t CMovement_C::OnTurnRateChangeOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_TURN_RATE, value)) {
        return 0;
    }

    return this->ChangeTurnRate(value);
}

// VERIFY: 66f9bfe5 auto
// OFFSET: 0x006EE360
int32_t CMovement_C::OnPitchRateChangeOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_PITCH_RATE, value)) {
        return 0;
    }

    return this->ChangePitchRate(value);
}

// VERIFY: cb8a4ced manual
// OFFSET: 0x006EE550
int32_t CMovement_C::OnSetFacing(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateFacingStatus(time, status)) {
        return 0;
    }

    this->RemoveFromMoversList(1);
    return 1;
}

// VERIFY: 3c7304ba manual
// OFFSET: 0x006EE590
int32_t CMovement_C::OnSetPitch(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, PMOVE_SET_PITCH, status.pitch)) {
        return 0;
    }

    this->RemoveFromMoversList(1);
    return 1;
}

// VERIFY: f508bc09 manual
// OFFSET: 0x006EE5D0
int32_t CMovement_C::OnMoveRoot(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_ROOT, 0.0f)) {
        return 0;
    }

    this->TryRoot();
    this->RemoveFromMoversList(1);
    return 1;
}

// VERIFY: 168e7f22 manual
// OFFSET: 0x006EE620
int32_t CMovement_C::OnMoveUnRoot(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_UNROOT, 0.0f)) {
        return 0;
    }

    this->OnSplineUnRoot();
    return 1;
}

// VERIFY: a945886f manual
// OFFSET: 0x006EE700
int32_t CMovement_C::OnGravityChange(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, (status.moveFlags & MOVEMENTFLAG_DISABLE_GRAVITY) ? MOVEEVENT_GRAVITY_DISABLE : MOVEEVENT_GRAVITY_ENABLE, 0.0f)) {
        return 0;
    }

    this->UpdateAnchors(0);
    this->GravityStateChanged();
    return 1;
}

// VERIFY: 9e468ccc auto
// OFFSET: 0x006EE810
int32_t CMovement_C::OnSetCollisionHeightOther(uint32_t time, const CMovementStatus& status, float value) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_SET_COLLISION_HEIGHT, value)) {
        return 0;
    }

    this->SetCollisionHeight(value);
    return 1;
}

// VERIFY: 17386a46 manual
// OFFSET: 0x006EEB80
int32_t CMovement_C::OnStartSwim(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, PMOVE_MOVE_START_SWIM, 0.0f)) {
        return 0;
    }

    this->OnSplineStartSwim();
    return 1;
}

// VERIFY: f6d6b699 auto
// OFFSET: 0x006EEBD0
int32_t CMovement_C::OnStopSwim(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, PMOVE_MOVE_STOP_SWIM, 0.0f)) {
        return 0;
    }

    this->StopSwim();

    this->AddToMoversList();

    return 1;
}

// VERIFY: 5ee7b4e3 auto
// OFFSET: 0x006EEC30
int32_t CMovement_C::OnPitchStart(uint32_t time, const CMovementStatus& status, int32_t up) {
    if (!this->UpdateStatus(time, status, up ? PMOVE_PITCH_START_UP : PMOVE_PITCH_START_DOWN, 0.0f)) {
        return 0;
    }

    this->StartPitch(up);

    this->AddToMoversList();

    return 1;
}

// VERIFY: 4eecd34a manual
// OFFSET: 0x006EED10
int32_t CMovement_C::OnPitchStop(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, PMOVE_PITCH_STOP, 0.0f)) {
        return 0;
    }

    int32_t result = this->StopPitch();

    if (!(this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) && !this->m_moveQueue.Head()) {
        this->RemoveFromMoversList(1);
    }

    return result;
}

// VERIFY: 6eafa297 auto
// OFFSET: 0x006EEDE0
int32_t CMovement_C::OnSetWaterWalk(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, (status.moveFlags & MOVEMENTFLAG_WATERWALKING) ? MOVEEVENT_WATER_WALK : MOVEEVENT_LAND_WALK, 0.0f)) {
        return 0;
    }

    if (!(this->m_flags & MOVEMENTFLAG_WATERWALKING) && this->TryStartFalling()) {
        this->AddToMoversList();
    }

    return 1;
}

// VERIFY: 1cb0d9e1 auto
// OFFSET: 0x006EEEC0
int32_t CMovement_C::OnSetFeatherFall(uint32_t time, const CMovementStatus& status) {
    return this->UpdateStatus(time, status, (status.moveFlags & MOVEMENTFLAG_SAFE_FALL) ? MOVEEVENT_FEATHER_FALL : MOVEEVENT_NORMAL_FALL, 0.0f);
}

// VERIFY: eef93de1 auto
// OFFSET: 0x006EEF60
int32_t CMovement_C::OnMoveHover(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, (status.moveFlags & MOVEMENTFLAG_HOVER) ? MOVEEVENT_SET_HOVER : MOVEEVENT_UNSET_HOVER, 0.0f)) {
        return 0;
    }

    uint32_t hover = this->m_flags & MOVEMENTFLAG_HOVER;

    if (hover) {
        this->Jump(0);
    } else {
        this->TryStartFalling();
    }

    this->AddToMoversList();

    this->Hover(hover);
    return 1;
}

// VERIFY: c3324cc2 manual
// OFFSET: 0x006EF0D0
int32_t CMovement_C::OnUpdateCanFly(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, (status.moveFlags & MOVEMENTFLAG_CAN_FLY) ? MOVEEVENT_SET_CAN_FLY : MOVEEVENT_UNSET_CAN_FLY, 0.0f)) {
        return 0;
    }

    if (status.moveFlags & MOVEMENTFLAG_CAN_FLY) {
        this->m_flags |= MOVEMENTFLAG_CAN_FLY;
        return 1;
    }

    if (this->m_flags & MOVEMENTFLAG_FLYING) {
        this->StopFlying();
    }

    this->m_flags &= ~MOVEMENTFLAG_CAN_FLY;
    return 1;
}

// VERIFY: a2673483 manual
// OFFSET: 0x006EF1C0
int32_t CMovement_C::OnUpdateCanTransitionBetweenSwimAndFly(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, (status.moveExtraFlags & MOVEFLAG2_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY) ? MOVEEVENT_SET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY : MOVEEVENT_UNSET_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY, 0.0f)) {
        return 0;
    }

    if (status.moveExtraFlags & MOVEFLAG2_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY) {
        this->m_moveFlags2 |= MOVEFLAG2_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY;
    } else {
        this->m_moveFlags2 &= ~MOVEFLAG2_CAN_TRANSITION_BETWEEN_SWIM_AND_FLY;
    }

    return 1;
}

// VERIFY: dbacfc0d auto
// OFFSET: 0x006EF5C0
int32_t CMovement_C::OnStartAscendDescend(uint32_t time, const CMovementStatus& status, int32_t ascend) {
    if (!this->UpdateStatus(time, status, ascend ? MOVEEVENT_START_ASCEND : MOVEEVENT_START_DESCEND, 0.0f) || !this->StartAscensionDescension(ascend)) {
        return 0;
    }

    this->AddToMoversList();

    return 1;
}

// VERIFY: d6b72520 auto
// OFFSET: 0x006EF630
int32_t CMovement_C::OnStopAscend(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_STOP_ASCEND, 0.0f) || (this->m_flags & MOVEMENTFLAG_HORIZONTAL_MOVE_MASK)) {
        return 0;
    }

    this->RemoveFromMoversList(1);
    return 1;
}

// VERIFY: d8bc09d5 auto
// OFFSET: 0x006EF680
int32_t CMovement_C::OnHeartBeat(uint32_t time, const CMovementStatus& status) {
    return this->UpdateStatus(time, status, MOVEEVENT_HEARTBEAT, 0.0f);
}

// VERIFY: fb49d8f7 auto
// OFFSET: 0x006F0CF0
int32_t CMovement_C::OnMoveStart(uint32_t time, const CMovementStatus& status, int32_t forward) {
    if (!this->UpdateStatus(time, status, forward ? PMOVE_MOVE_START_FWD : PMOVE_MOVE_START_BWD, 0.0f) || !this->StartMove(forward, 0)) {
        return 0;
    }

    this->AddToMoversList();

    return 1;
}

// VERIFY: ed1ed978 auto
// OFFSET: 0x006F0D60
int32_t CMovement_C::OnStrafeStart(uint32_t time, const CMovementStatus& status, int32_t left) {
    if (!this->UpdateStatus(time, status, left ? PMOVE_STRAFE_START_LFT : PMOVE_STRAFE_START_RGT, 0.0f) || !this->StartStrafe(left)) {
        return 0;
    }

    this->AddToMoversList();

    return 1;
}

// VERIFY: dc4c0e32 auto
// OFFSET: 0x006F0DD0
int32_t CMovement_C::OnJump(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, PMOVE_JUMP, 0.0f) || !this->Jump(1)) {
        return 0;
    }

    this->AddToMoversList();

    return 1;
}

// VERIFY: c7518338 auto
// OFFSET: 0x006F0EB0
int32_t CMovement_C::OnMoveStop(uint32_t time, const CMovementStatus& status) {
    uint32_t oldFlags = this->m_flags;

    if (!this->UpdateStatus(time, status, PMOVE_MOVE_STOP, 0.0f) || !this->StopMove(oldFlags) || (this->m_flags & MOVEMENTFLAG_STRAFE_MASK)) {
        return 0;
    }

    this->RemoveFromMoversList(1);
    return 1;
}

// VERIFY: dc709fa2 manual
// OFFSET: 0x006F0F10
int32_t CMovement_C::OnStrafeStop(uint32_t time, const CMovementStatus& status) {
    uint32_t oldFlags = this->m_flags;

    if (!this->UpdateStatus(time, status, PMOVE_STRAFE_STOP, 0.0f) || !this->StopStrafe(oldFlags) || (this->m_flags & MOVEMENTFLAG_TRANSLATION_MASK)) {
        return 0;
    }

    this->RemoveFromMoversList(1);
    return 1;
}

// VERIFY: 6d7dfd89 auto
// OFFSET: 0x006F1010
int32_t CMovement_C::OnTurnStart(uint32_t time, const CMovementStatus& status, int32_t left) {
    if (!this->UpdateStatus(time, status, left ? PMOVE_TURN_START_LFT : PMOVE_TURN_START_RGT, 0.0f)) {
        return 0;
    }

    this->StartTurn(left);

    this->AddToMoversList();

    return 1;
}

// VERIFY: 0b0c6839 auto
// OFFSET: 0x006F1080
int32_t CMovement_C::OnTurnStop(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, PMOVE_TURN_STOP, 0.0f)) {
        return 0;
    }

    int32_t result = this->StopTurn();
    this->RemoveFromMoversList(1);
    return result;
}

// VERIFY: 1d65bf31 manual
// OFFSET: 0x006F10D0
int32_t CMovement_C::OnSetRunMode(uint32_t time, const CMovementStatus& status, int32_t run) {
    if (!this->UpdateStatus(time, status, run ? PMOVE_SET_RUN_MODE : PMOVE_SET_WALK_MODE, 0.0f)) {
        return 0;
    }

    this->SetRunMode(run);
    return 1;
}

// VERIFY: c9e3d5be manual
// OFFSET: 0x006F1120
int32_t CMovement_C::OnTeleport(uint32_t time, const CMovementStatus& status) {
    if (!this->UpdateStatus(time, status, MOVEEVENT_TELEPORT, 0.0f)) {
        return 0;
    }

    if (status.transportGuid.m_guid) {
        this->Teleport(status.transportGuid, status.transportPosition, status.transportFacing, 1, 0, status.transportSeat);
    } else {
        this->Teleport(WOWGUID{ 0 }, status.position, status.facing, 1, 0, 0xFF);
    }

    if (this->m_flags & MOVEMENTFLAG_MOVING_MASK) {
        this->UpdateHeartbeatTimerA(MovementGetGlobals()->currUpdateTime);
    }

    return 1;
}

// VERIFY: 64beef1a manual
// OFFSET: 0x006EB020
void CMovement_C::OnSplineStopSwim() {
    this->StopSwim();

    if (((this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) || this->m_moveQueue.Head())) {
        this->AddToMoversList();
    }
}

// VERIFY: 02499f55 auto
// OFFSET: 0x006EB060
void CMovement_C::OnSplineToggleHover(int32_t hover) {
    if (hover) {
        this->Jump(0);
    } else {
        this->TryStartFalling();
    }

    this->AddToMoversList();

    this->Hover(hover);
}

// VERIFY: c5691530 auto
// OFFSET: 0x006EB9D0
void CMovement_C::OnSplineRoot() {
    this->TryRoot();

    if (this->m_spline) {
        this->FinishSpline(0);
    }

    this->RemoveFromMoversList(1);
}

// VERIFY: f48a070e manual
// OFFSET: 0x006EBA20
void CMovement_C::OnSplineUnRoot() {
    this->UnRoot(1);

    if ((this->m_flags & MOVEMENTFLAG_ACTIVE_MASK)) {
        this->AddToMoversList();
    }

    this->m_unit->UnRootEffects();
}

// VERIFY: 341da3f2 auto
// OFFSET: 0x006EBC20
int32_t CMovement_C::OnSplineEnableGravity(BOOL enable) {
    if (!this->EnableGravity(enable)) {
        return 0;
    }

    this->GravityStateChanged();
    return 1;
}

// VERIFY: d3d4d3de auto
// OFFSET: 0x006EBF70
void CMovement_C::OnSplineStartSwim() {
    this->StartSwim();
    this->HandlePendingActions();
    this->RemoveFromMoversList(1);
}

// VERIFY: 7c5d2bd6 manual
// OFFSET: 0x006E96C0
void CMovement_C::SetSplineParabolic(float verticalAcceleration, uint32_t effectStartTime) {
    CMOVEMENT_ASSERT(IsSplineMover());
    STORM_ASSERT(m_spline->flags & 0x00000800);

    this->m_spline->verticalAcceleration = verticalAcceleration;
    this->m_spline->effectStartTime = effectStartTime;

    if (this->m_spline->effectStartTime) {
        this->SetJumpSplineInAir(0);
        return;
    }

    this->SetJumpSplineInAir(1);

    if (this->m_spline->flags & SPLINEFLAG_ORIENTATION_FIXED) {
        this->m_unit->ProcessLocalMoveEvent(MovementGetGlobals()->GetLastUpdateTime(), CMSG_MOVE_KNOCK_BACK_ACK, false, 0.0f, 0, 0, 0xFF);
    } else {
        this->m_unit->ProcessLocalMoveEvent(MovementGetGlobals()->GetLastUpdateTime(), MSG_MOVE_JUMP, false, 0.0f, 0, 0, 0xFF);
    }
}

// VERIFY: e1e1b87f auto
// OFFSET: 0x006E9780
void CMovement_C::SetSplineAnimation(uint8_t animType, uint32_t effectStartTime) {
    CMOVEMENT_ASSERT(IsSplineMover());
    STORM_ASSERT(m_spline->flags & 0x00200000);

    this->m_spline->flags = (this->m_spline->flags & ~(SPLINEFLAG_ANIMATION_ID_MASK)) | animType;
    this->m_spline->effectStartTime = effectStartTime;

    if (!effectStartTime) {
        this->SetAnimTierInTrans(1);
        this->m_unit->SetAnimType(animType);
    }
}

// VERIFY: ac05273e auto
// OFFSET: 0x006EB650
int32_t CMovement_C::TryStartFallingLocal() {
    if (!this->TryStartFalling()) {
        return 0;
    }

    this->AddToMoversList();

    return 1;
}

// VERIFY: b800678d manual
// OFFSET: 0x006EB680
int32_t CMovement_C::OnSpline(const C3Vector* points, uint32_t pointCount, uint32_t duration, uint32_t splineFlags, uint32_t splineId) {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: movement logs. 0.9.1 CMovement::OnSpline (0x004672F8) wrote this first and "Done receiving new
    // spline path" last, to both logs. A spline 3.3.5 rejects below logs no "Done" line.
    CMovementShared::BothLogWrite("0x%016I64X: Receiving new spline path\n", this->m_unit->m_obj->m_guid.m_guid);
#endif

    if (splineFlags & SPLINEFLAG_TRANSPORT_MASK) {
        return 0;
    }

    this->RemoveFromMoversList(0);

    if ((this->m_flags & (MOVEMENTFLAG_ROOT | MOVEMENTFLAG_PENDING_ROOT)) && !(splineFlags & SPLINEFLAG_FALL_MASK)) {
        return 0;
    }

    this->AddSpline(points[pointCount - 1]);
    CMovementShared::OnSpline(MovementGetGlobals()->GetLastUpdateTime(), points, pointCount, duration, splineFlags, splineId);

    this->AddToMoversList();

    this->m_spline->spline.Pos(1.0f, this->m_spline->finalDestination, C3Spline::EVAL_ARCLENGTH);

#ifdef WOWDECOMP_DEBUG_FEATURES
    CMovementShared::BothLogWrite("0x%016I64X: Done receiving new spline path\n", this->m_unit->m_obj->m_guid.m_guid);
#endif

    return 1;
}

// VERIFY: 64ba484e manual
// OFFSET: 0x006EE510
void CMovement_C::SetFacingAndFlush(float facing, int32_t flush) {
    this->SetFacing(facing);

    if (!(this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) && flush) {
        this->FlushMoveQueue(1, 1);
        this->RemoveFromMoversList(1);
    }
}

// VERIFY: 1d0f2200 auto
// OFFSET: 0x006F0C70
void CMovement_C::ForceSetTransport(WOWGUID transport, uint8_t seat, BOOL force) {
    if (this->ForceSetTransportInt(transport, seat, force) && this->m_unit->m_obj->m_guid == CGUnit_C::s_activeMover) {
        this->m_unit->SendMovementUpdate(MovementGetGlobals()->GetLastUpdateTime(), CMSG_MOVE_CHANGE_TRANSPORT, 0.0f, 0, 0, 0xFF);
    }
}

// VERIFY: 05a10712 auto
// OFFSET: 0x006F11B0
void CMovement_C::OnSplineSnap(uint32_t splineId, const C3Vector& destination, uint32_t splineFlags, int32_t flush) {
    this->AddSpline(destination);

    if (flush) {
        this->FlushMoveQueue(0, 1);
        this->RemoveFromMoversList(0);
    }

    this->ResetSpline(splineId, splineFlags);
    this->SnapToSpline(this->m_spline->finalDestination, splineFlags & SPLINEFLAG_TRANSPORT_MASK);
    this->m_spline->start = this->m_spline->duration;
    this->m_spline->flags |= SPLINEFLAG_DONE;
    this->OnSplineStop(MovementGetGlobals()->currUpdateTime);
}

// VERIFY: ada38338 manual
// OFFSET: 0x006E9050
void CPlayerMoveEvent::FromMoveStatus(const CMovementStatus& status) {
    this->transportGuid = status.transportGuid;
    this->moveFlags = status.moveFlags;
    this->moveExtraFlags = status.moveExtraFlags;

    if (status.transportGuid.m_guid) {
        this->position = status.transportPosition;
        this->facing = status.transportFacing;
        this->seat = status.transportSeat;
        this->pitch = status.pitch;
        this->hasMoveStatus = 1;
    } else {
        this->position = status.position;
        this->facing = status.facing;
        this->hasMoveStatus = 1;
        this->pitch = status.pitch;
    }

    this->fallTime = status.fallTime;
}

// VERIFY: 90a2e8c4 manual
// OFFSET: 0x006EA550
void CMovement_C::Extrapolate(uint32_t time, uint32_t elapsed) {
    if (!elapsed || !(this->m_flags & MOVEMENTFLAG_MOVING_MASK) || this->IsSplineMover()) {
        return;
    }

    C3Vector move = { 0.0f, 0.0f, 0.0f };

    if (elapsed > 250) {
        for (uint32_t steps = (elapsed - 251) / 250 + 1; steps; steps--) {
            if (this->m_flags & MOVEMENTFLAG_TRANSLATION_MASK) {
                this->m_anchorElapsedMs += 250;
            }

            this->PlotUnitMovement(250, &move);

            if (World::IsValidPosition(this->m_position.x + move.x, this->m_position.y + move.y, this->m_position.z + move.z, 0.0f)) {
                this->RequestMove(time, 250, move);
            }

            elapsed -= 250;
            time += 250;
        }
    }

    if (this->m_flags & MOVEMENTFLAG_TRANSLATION_MASK) {
        this->m_anchorElapsedMs += elapsed;
    }

    this->PlotUnitMovement(this->m_anchorElapsedMs, &move);

    if (World::IsValidPosition(this->m_position.x + move.x, this->m_position.y + move.y, this->m_position.z + move.z, 0.0f)) {
        this->RequestMove(time, elapsed, move);
    }
}

// VERIFY: 760d3d30 auto
// OFFSET: 0x006EC950
void CMovement_C::AddPlayerMoveEvent(uint32_t eventTime, MoveEventId eventType, bool needAck, uint32_t ackCounter, const C2Vector& direction, float speed, float verticalSpeed, const CMovementStatus* status) {
    // 12213: "uint(eventType) < NUM_PMOVE_EVTS"
    CMOVEMENT_ASSERT(uint32_t(eventType) < NUM_PMOVE_EVTS);

    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, eventType);
    event->ackCounter = ackCounter;
    event->needAck = needAck;
    event->value = direction.x;
    event->launchDirY = direction.y;
    event->launchSpeed = speed;
    event->launchVerticalSpeed = verticalSpeed;
    bool queued = this->m_moveQueue.Head() != nullptr;

    if (status) {
        event->FromMoveStatus(*status);
    }

    this->m_moveQueue.Enqueue(event);

    this->AddToMoversList();

    if (status && !queued) {
        this->SetInterpolation(MovementGetGlobals()->GetLastUpdateTime());
    }
}

// VERIFY: 0708a62a auto
// OFFSET: 0x006ECA00
void CMovement_C::AddPlayerTeleportEvent(uint32_t eventTime, bool needAck, uint32_t ackCounter, const CMovementStatus& status) {
    CPlayerMoveEvent* event = CPlayerMoveQueue::AllocEvent(eventTime, MOVEEVENT_TELEPORT);
    event->needAck = needAck;
    event->ackCounter = ackCounter;
    event->pitch = status.pitch;
    event->transportGuid = status.transportGuid;
    event->moveFlags = status.moveFlags;
    event->moveExtraFlags = status.moveExtraFlags;

    if (status.transportGuid.m_guid) {
        event->position = status.transportPosition;
        event->facing = status.transportFacing;
        event->seat = status.transportSeat;
    } else {
        event->position = status.position;
        event->facing = status.facing;
    }

    this->m_moveQueue.Enqueue(event);

    this->AddToMoversList();

    if (status.moveExtraFlags & MOVEFLAG2_WAIT_FOR_VEHICLE_TRANSITION_ANIM) {
        this->m_unit->VehiclePassengerStartWaitingForVehicleTransitionAnim(status.transportGuid.m_guid, status.transportSeat);
    }
}

// VERIFY: 69b75879 auto
// OFFSET: 0x006ED890
void CMovement_C::OnTeleportLocal(uint32_t eventTime, uint32_t ackCounter, const CMovementStatus& status) {
    this->AddPlayerTeleportEvent(eventTime, true, ackCounter, status);
}

// VERIFY: 72a548fd manual
// OFFSET: 0x006ED8B0
int32_t CMovement_C::UpdateLaunchStatus(uint32_t time, const CMovementStatus& status, MoveEventId eventId, const C2Vector& direction, float speed, float verticalSpeed) {
    int32_t timeOffset;

    if (!this->UpdateStatusInternal(time, status, timeOffset, 0, 0)) {
        this->AddPlayerMoveEvent(time + timeOffset, eventId, false, 0, direction, speed, verticalSpeed, &status);
        return 0;
    }

    if (!(status.moveFlags & MOVEMENTFLAG_SPLINE_ENABLED)) {
        if (this->m_spline && (this->m_spline->flags & SPLINEFLAG_PARABOLIC)) {
            this->m_unit->OnCollideFallLand(0, 1);
        }

        this->RemoveSpline();
    }

    if ((this->m_flags & MOVEMENTFLAG_ACTIVE_MASK) || this->m_moveQueue.Head()) {
        this->AddToMoversList();
    } else {
        this->RemoveFromMoversList(1);
    }

    return 1;
}

// VERIFY: 2804acae manual
// OFFSET: 0x006EE870
void CMovement_C::OnSetActiveMover() {
    this->FlushMoveQueue(0, 0);
    CMovementGlobals* globals = MovementGetGlobals();
    STORM_ASSERT(globals);

    if (this->m_transportGUID.m_guid) {
        CGGameObject_C* transport = static_cast<CGGameObject_C*>(ClntObjMgrObjectPtr(this->m_transportGUID, TYPE_GAMEOBJECT, __FILE__, __LINE__));

        if (transport) {
            uint32_t transportTime = transport->GetBaseObject()->GetTransportUpdateTime();
            globals->m_transportTime2 = globals->m_transportTime;
            globals->m_transportTime = transportTime;
        }
    }

    if (this->m_spline && (this->m_spline->flags & SPLINEFLAG_NO_SPLINE)) {
        this->OnSplineStop(globals->GetLastUpdateTime());
    }

    this->m_flags &= ~MOVEMENTFLAG_STATUS_APPLIED;

    if (!this->m_spline || (this->m_spline->flags & SPLINEFLAG_NO_SPLINE)) {
        this->OnFallLocal(globals->GetLastUpdateTime());
        STORM_ASSERT(!IsTranslating() || int32_t(globals->GetLastUpdateTime() - globals->GetNextHeartBeatTime()) < 0);
        // 12213: "!IsTranslating() || !(!(int((globals->GetLastUpdateTime())-(globals->GetNextHeartBeatTime())) < 0))"
    }
}

// VERIFY: d88e4018 auto
// OFFSET: 0x006EE920
void CMovement_C::OnUnsetActiveMover() {
    this->FlushMoveQueue(1, 1);
    this->m_flags &= ~MOVEMENTFLAG_STATUS_APPLIED;
}

// VERIFY: aa2810cf manual
// OFFSET: 0x006F0E30
int32_t CMovement_C::OnLaunch(uint32_t time, const CMovementStatus& status, const C2Vector& direction, float speed, float verticalSpeed) {
    if (!this->UpdateLaunchStatus(time, status, MOVEEVENT_KNOCK_BACK, direction, speed, verticalSpeed)) {
        return 0;
    }

    this->Launch(direction, speed, verticalSpeed);

    this->AddToMoversList();

    return 1;
}

// VERIFY: d0faedce manual
// OFFSET: 0x006EE3A0
void CMovement_C::OnSetRawFacingLocal(uint32_t eventTime, float facing) {
    float min;
    float max;

    if (this->ComputeLegalRawFacingRange(min, max)) {
        CMovement_C::WrapFacingToRange(facing, min, max);

        if (facing < min) {
            facing = min;
        } else if (max <= facing) {
            facing = max;
        }
    }

    this->AddPlayerMoveEvent(eventTime, PMOVE_SET_FACING, true, 0, facing, 0.0f, 0);
}

// VERIFY: 7d47e49c auto
// OFFSET: 0x006EA520
int32_t CMovement_C::UpdateTransportStatus(const CClientObjCreate& create) {
    return this->UpdateTransportStatus(WOWGUID{ CMovementShared::UpdateTransportStatus(create.move.status) }, create.move.status.transportSeat);
}

// VERIFY: 81c65e19 auto
// OFFSET: 0x006EC390
void CMovement_C::Disable() {
    CMovementShared::Disable();
    this->m_moveQueue.FreeAll();
}
