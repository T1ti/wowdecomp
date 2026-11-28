#include "Engine/Source/Tempest/CMath.h"
#include <cmath>
#include "WoW/Source/Object/Types.h"
#include <cstdint>
#include <new>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Event/CFocusEvent.h"
#include "Engine/Source/Event/CMouseEvent.h"
#include "Engine/Source/Frame/CSimpleTop.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/FrameXML/XMLTree.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Os/Joystick.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/SteelseriesMouse/WowMouse.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/DB/Rec/VehicleRec.h"
#include "WoW/Source/DB/Rec/VehicleSeatRec.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Object/CMoveSpline.h"
#include "WoW/Source/Object/Movement.h"
#include "WoW/Source/Object/ObjectClient/Movement_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/ObjectClient/Vehicle_C.h"
#include "WoW/Source/Object/ObjectClient/VehicleCamera_C.h"
#include "WoW/Source/Object/ObjectClient/VehiclePassenger_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/CommentatorFrame.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/UIBindings.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/UIUtil/InputControl.h"
#include "InputControl.h"
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/UIUtil/Types.h"
#include "Engine/Source/ConsoleBase/IConsole.h"

static const float MOUSE_DRAG_THRESHOLD = 8.0f;

static const float DELTAX_PER_SECOND = 800.0f;
static const float DELTAY_PER_SECOND = 600.0f;

// STATIC: 0x00AD192C
uint32_t s_joystick = 0xFFFFFFFF;

// STATIC: 0x00AD1930
int32_t s_joystickMouseEnabled = 1;

// STATIC: 0x00C24954
CGInputControl* CGInputControl::s_inputControl;

// STATIC: 0x00C24958
float s_vehicleAimNormPower;

// VERIFY: 13a95e59 auto
// OFFSET: 0x005F95D0
CGInputControl* CGInputControl::GetActive() {
    STORM_ASSERT(s_inputControl);
    return CGInputControl::s_inputControl;
}

// VERIFY: b2b6f3af auto
// OFFSET: 0x005F9670
void CGInputControl::UpdateJoystickMouseMode() {
    int32_t enable = s_joystickMouseEnabled && !s_cvCinematicJoystick->m_intValue && (this->m_joystickMouseFlags & CGInputControl::JOYSTICK_MOUSE_FLAGS::JOYSTICK_MOUSE_ALLOWED) && (this->m_mouseModeFlags & INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_CURSOR_ON);

    if (enable == (this->m_joystickMouseFlags & CGInputControl::JOYSTICK_MOUSE_FLAGS::JOYSTICK_MOUSE_ACTIVE)) {
        return;
    }

    if (enable) {
        this->m_joystickMouseFlags |= CGInputControl::JOYSTICK_MOUSE_FLAGS::JOYSTICK_MOUSE_ACTIVE;
        OsJoystickSetMouseMode(s_joystick, enable);
    } else {
        this->m_joystickMouseFlags &= ~CGInputControl::JOYSTICK_MOUSE_FLAGS::JOYSTICK_MOUSE_ACTIVE;
        OsJoystickSetMouseMode(s_joystick, 0);
    }
}

// VERIFY: faf10efa manual
// OFFSET: 0x005F96F0
void CGInputControl::SetMouseCVarHandler(bool enable) {
    if (!this->m_wowMouse) {
        if (enable) {
            this->m_wowMouse = new (SMemAlloc(sizeof(WowMouse), __FILE__, __LINE__, 0)) WowMouse();
        }
    } else if (!enable) {
        delete this->m_wowMouse;
        this->m_wowMouse = nullptr;
    }
}

// VERIFY: 36bc2098 auto
// OFFSET: 0x005FD1D0
CGInputControl::CGInputControl() : m_flags(INPUT_NONE), m_lookStartTime(0), m_pendingDefaultAction(INPUT_RELEASE_NONE), m_facingOverrideActive(0), m_facingOverride(0.0f), m_vehicleAimValid(0), m_vehicleAim(0.0f), m_mouseModeFlags(INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_INITIAL_FLAGS), m_forceCursorOn(0), m_joystickMouseFlags(CGInputControl::JOYSTICK_MOUSE_FLAGS::JOYSTICK_MOUSE_INITIAL_FLAGS), m_joystickLookX(0.0f), m_joystickLookY(0.0f), m_wowMouse(nullptr) {
    this->m_time = OsGetAsyncTimeMs();
}

// VERIFY: 67293d46 manual
// OFFSET: 0x005FD2C0
void InputControlInitialize() {
    CVar::Register("Joystick", "enable joystick control", CVAR_FLAGS::CVAR_NONE, "0", JoystickCallback, 5, false, nullptr, false);
    s_cvCinematicJoystick = CVar::Register("CinematicJoystick", "enable cinematic joystick control", CVAR_FLAGS::CVAR_NONE, "0", nullptr, 5, false, nullptr, false);
    STORM_ASSERT(!CGInputControl::s_inputControl); // 12213: "!s_inputControl"
    CGInputControl::s_inputControl = new (SMemAlloc(sizeof(CGInputControl), __FILE__, __LINE__, 0)) CGInputControl();
    s_cvEnableWowMouse = CVar::Register("enableWowMouse", "Enable Steelseries World of Warcraft Mouse", CVAR_FLAGS::CVAR_ARCHIVE, "0", WowMouseCVarCallback, 5, false, nullptr, false);
}

// VERIFY: f53f4378 auto
// OFFSET: 0x005FA890
void CGInputControl::UpdateMouseMode(BOOL force) {
    uint32_t flags = this->m_mouseModeFlags;
    uint32_t cursorOn;

    if (flags & INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_FORCE_CURSOR_ON) {
        cursorOn = 1;
    } else if (flags & INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_FORCE_CURSOR_OFF) {
        cursorOn = 0;
    } else if (s_cvCinematicJoystick->m_intValue || (flags & INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_SPELL_TARGETING) || this->m_forceCursorOn) {
        cursorOn = 1;
    } else {
        cursorOn = flags & INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_CURSOR_REQUEST_MASK;
    }

    if (force || cursorOn != (flags & INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_CURSOR_ON)) {
        if (cursorOn) {
            this->m_mouseModeFlags = flags | INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_CURSOR_ON;

            if (!(this->m_flags & INPUT_MOUSE_LOOK_MASK)) {
                g_theGxDevicePtr->CursorSetVisible(1);
            }
        } else {
            this->m_mouseModeFlags = flags & ~INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_CURSOR_ON;
            g_theGxDevicePtr->CursorSetVisible(0);
        }
    }

    this->UpdateJoystickMouseMode();
}

// INLINED
MOUSELOOKBINDING::~MOUSELOOKBINDING() {
    if (this->m_binding) {
        SMemFree(this->m_binding, __FILE__, __LINE__, 0);
    }
}

// INLINED
CGInputControl::~CGInputControl() {
    if (this->m_wowMouse) {
        delete this->m_wowMouse;
    }

    this->m_wowMouse = nullptr;
    this->m_mouseLookBindings.Clear();
}

// VERIFY: e79550cf manual
// OFFSET: 0x005FD3D0
void CGInputControl::Destroy() {
    if (CGInputControl::s_inputControl) {
        delete CGInputControl::s_inputControl;
    }

    CGInputControl::s_inputControl = nullptr;
}

// VERIFY: 3a24bb1c auto
// OFFSET: 0x005FD430
void InputControlDestroy() {
    CGInputControl::Destroy();
}

// VERIFY: fae954c6 auto
// OFFSET: 0x005F95E0
void CGInputControl::UpdateHalted() {
    this->m_flags &= ~INPUT_HALT_SENT_MASK;
}

// VERIFY: a87f5e2f auto
// OFFSET: 0x005F95F0
void CGInputControl::UpdateMoveStopped() {
    this->m_flags &= ~INPUT_MOVE_STOPPED_MASK;
}

// VERIFY: 4f6c9ca3 manual
// OFFSET: 0x005F9600
BOOL CGInputControl::IsMouseDrag(uint32_t time) const {
    uint32_t elapsed = time - this->m_lookStartTime;

    if (static_cast<int32_t>(elapsed - 800) >= 0) {
        return 1;
    }

    if (this->m_dragAccumX >= MOUSE_DRAG_THRESHOLD || this->m_dragAccumY >= MOUSE_DRAG_THRESHOLD) {
        return static_cast<int32_t>(elapsed - 200) >= 0;
    }

    return 0;
}

// VERIFY: b0dd26d4 auto
// OFFSET: 0x005F96E0
float CGInputControl::GetUIVehiclePower() {
    return s_vehicleAimNormPower;
}

// VERIFY: c8871d3b auto
// OFFSET: 0x005F9750
int32_t CGInputControl::WowMouseEnabled() {
    return s_cvEnableWowMouse && s_cvEnableWowMouse->m_intValue;
}

// VERIFY: 21c02d86 auto
// OFFSET: 0x005F9770
int32_t CGInputControl::WowMouseConnected() {
    return this->m_wowMouse && this->m_wowMouse->IsConnected();
}

// VERIFY: 60b26448 auto
// OFFSET: 0x005F9790
bool CGInputControl::DetectWowMouse() {
    s_cvEnableWowMouse->Set("1", true, false, false, true);

    if (this->m_wowMouse) {
        bool connected = this->m_wowMouse->IsConnected();

        if (connected) {
            return connected;
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_WOW_MOUSE_NOT_FOUND, nullptr);
    return s_cvEnableWowMouse->Set("0", true, false, false, true);
}

// VERIFY: 7c49134b auto
// OFFSET: 0x005F9830
BOOL CGInputControl::IsMouseDragging() const {
    uint32_t flags = this->m_flags;

    return (flags & INPUT_TURN_PLAYER_MASK) && !(flags & INPUT_PLAYER_LOOK_MASK);
}

// VERIFY: f9f95644 manual
// OFFSET: 0x005F9850
BOOL CGInputControl::IsIdle() const {
    uint32_t flags = this->m_flags;

    return !(flags & INPUT_MOVE_WITH_AUTORUN_MASK) && !(flags & INPUT_STRAFE_PLAYER_MASK) && (!(flags & INPUT_PLAYER_LOOK_MASK) || !(flags & INPUT_TURN_PLAYER_MASK)) && (!(flags & INPUT_TURN_PLAYER_MASK) || (flags & INPUT_PLAYER_LOOK_MASK)) && !(flags & INPUT_TRACKING_MASK);
}

// VERIFY: de4cd81f manual
// OFFSET: 0x005F9890
XMLTree* LoadJoystickConfig(XMLNode*& config) {
    config = nullptr;

    if (s_joystick == 0xFFFFFFFF) {
        return nullptr;
    }

    char joystickName[1024];
    OsJoystickGetName(s_joystick, joystickName, sizeof(joystickName));

    void* buffer;
    uint32_t bytes;

    if (!SFile::ReadFile(nullptr, "Interface\\Joystick\\JoystickConfig.xml", &buffer, &bytes, 0, 1, nullptr)) {
        return nullptr;
    }

    XMLTree* tree = XMLTree_Load(static_cast<const char*>(buffer), bytes);
    SMemFree(buffer, __FILE__, __LINE__, 0);

    if (!tree) {
        return nullptr;
    }

    for (XMLNode* joystick = XMLTree_GetRoot(tree)->m_child; joystick; joystick = joystick->m_next) {
        if (SStrCmpI(joystick->m_name.m_str, "Joystick", STORM_MAX_STR)) {
            continue;
        }

        const char* platform = joystick->GetAttributeByName("platform");

        if (platform && SStrCmpI(platform, "windows", STORM_MAX_STR)) {
            continue;
        }

        for (XMLNode* child = joystick->m_child; child; child = child->m_next) {
            if (SStrCmpI(child->m_name.m_str, "name", STORM_MAX_STR)) {
                continue;
            }

            const char* name = child->GetAttributeByName("name");

            if (name && !SStrCmpI(name, joystickName, STORM_MAX_STR)) {
                config = joystick;
                return tree;
            }
        }
    }

    XMLTree_Free(tree);

    return nullptr;
}

// VERIFY: 62cd78e5 manual
// OFFSET: 0x005F9D20
CGUnit_C* GetVehicleUnitPtr() {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return nullptr;
    }

    if (!mover->m_vehiclePassenger || mover->m_vehiclePassenger->m_state != CVehiclePassenger_C::TRANSITION_STATE::STATE_RIDING) {
        return mover;
    }

    CGUnit_C* vehicle = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(WOWGUID{ mover->GetTransportGUID() }, TYPE_UNIT, __FILE__, __LINE__));

    if (!vehicle || !vehicle->m_vehicle) {
        return mover;
    }

    VehicleSeatRec* seat = vehicle->m_vehicle->GetVehicleSeatRec(mover->m_movementData.m_transportSeat);

    if (!seat || !(seat->m_flags & VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_CAN_CONTROL)) {
        return mover;
    }

    return vehicle;
}

// VERIFY: 1144f12f auto
// OFFSET: 0x005FA060
BOOL __stdcall CGInputControl::CanControl(CGUnit_C* unit) {
    if (!unit || unit->m_unit->unitFieldHealth <= 0) {
        return 0;
    }

    CMoveSpline* spline = unit->m_movement->m_spline;

    if (spline && !(spline->flags & SPLINEFLAG_NO_SPLINE)) {
        return 0;
    }

    return !unit->AnimSuppressesMovement() && (!unit->IsActivePlayer() || !(static_cast<CGPlayer_C*>(unit)->m_combatModeFlags & CGPlayer_C::COMBAT_MODE_FLAGS::COMBAT_MODE_FAR_SIGHT)) && !unit->IsAlteredFormTransitionPreventingMovement();
}

// VERIFY: 44c9ffc3 manual
// OFFSET: 0x005FA6B0
int32_t CGInputControl::CameraCanTurnPlayer() const {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return 0;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (!(((mover->m_obj->m_type >> 4) & 1) && static_cast<CGPlayer_C*>(mover)->IsCommentatorUberOrInArena())) {
        if (mover->m_unit->unitFieldHealth <= 0) {
            return 0;
        }

        CMoveSpline* spline = mover->m_movement->m_spline;

        if (spline && !(spline->flags & SPLINEFLAG_NO_SPLINE)) {
            return 0;
        }

        if ((mover->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_STUNNED) || mover->IsAlteredFormTransitionPreventingMovement() || (mover->GetClientStandState() != UNIT_STANDING)) {
            return 0;
        }

        if ((camera->m_targetGUID) != mover->m_obj->m_guid) {
            return 0;
        }
    }

    if (!(camera->m_state & CGCamera::STATE_FLAGS::STATE_FREE_LOOK)) {
        return 0;
    }

    return (this->m_flags & INPUT_PLAYER_LOOK_MASK) != 0;
}

// VERIFY: da98c994 manual
// OFFSET: 0x005FA910
void CGInputControl::SendUIVehicleAngleUpdate(float angle) {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return;
    }

    VehicleRec* rec = mover->m_vehicle ? mover->m_vehicle->m_vehicleRec : nullptr;

    if (!rec) {
        return;
    }

    float pitchMin;
    float pitchMax;

    if (rec->m_flags & VehicleRec::FLAGS::USE_PITCH_LIMITS) {
        pitchMin = rec->m_pitchMin;
        pitchMax = rec->m_pitchMax;
    } else {
        pitchMin = -HALF_PI;
        pitchMax = HALF_PI;
    }

    float range = pitchMax - pitchMin;
    float normalized = fabsf(range) <= 0.0001f ? 0.0f : (angle - pitchMin) / range;

    FrameScript_SignalEvent(SCRIPT_EVENT_VEHICLE_ANGLE_UPDATE, "%f%f", static_cast<double>(normalized), static_cast<double>(angle));
}

// VERIFY: 6da9c237 manual
// OFFSET: 0x005FB560
BOOL CGInputControl::IsVehicleSeatFlagSet(uint32_t flags) const {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return 0;
    }

    CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || !player->m_vehiclePassenger || player->m_vehiclePassenger->m_state != CVehiclePassenger_C::TRANSITION_STATE::STATE_RIDING) {
        return 0;
    }

    if (player->GetTransportGUID() != mover->m_obj->m_guid.m_guid && player->m_obj->m_guid != mover->m_obj->m_guid) {
        return 0;
    }

    CGUnit_C* vehicle = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(WOWGUID{ player->GetTransportGUID() }, TYPE_UNIT, __FILE__, __LINE__));

    if (!vehicle) {
        return 0;
    }

    VehicleSeatRec* seat = vehicle->GetVehicleSeatRec(player->m_movementData.m_transportSeat);

    return seat && (seat->m_flags & flags);
}

// VERIFY: b6a28681 manual
// OFFSET: 0x005FD440
void CGInputControl::SetMouselookOverrideBinding(const char* key, const char* binding) {
    if (!binding) {
        MOUSELOOKBINDING* entry = this->m_mouseLookBindings.Ptr(key);

        if (entry) {
            this->m_mouseLookBindings.Delete(entry);
        }

        return;
    }

    MOUSELOOKBINDING* entry = this->m_mouseLookBindings.Ptr(key);

    if (entry) {
        if (SStrCmpI(entry->m_binding, binding, STORM_MAX_STR)) {
            SMemFree(entry->m_binding, __FILE__, __LINE__, 0);
            entry->m_binding = SStrDupA(binding, __FILE__, __LINE__);
        }
    } else {
        entry = this->m_mouseLookBindings.New(key, 0, 0);
        entry->m_binding = SStrDupA(binding, __FILE__, __LINE__);
    }
}

// VERIFY: 82de0c4b manual
// OFFSET: 0x005FA0D0
BOOL __stdcall CGInputControl::CanTurn(CGUnit_C* unit) {
    return CGInputControl::CanControl(unit) && !(unit->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_STUNNED) && !unit->IsVehiclePreventingTurning();
}

// VERIFY: feb80d65 manual
// OFFSET: 0x005FA110
BOOL CGInputControl::CanSyncFreeLookFacing(CGUnit_C* unit) const {
    return CGInputControl::CanControl(unit) && !(unit->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_STUNNED) && !unit->IsVehiclePreventingTurning() && (this->m_flags & INPUT_PLAYER_LOOK_MASK) && (unit->GetClientStandState() == UNIT_STANDING);
}

// VERIFY: 83a6aa8d manual
// OFFSET: 0x005FA420
BOOL CGInputControl::IsMouseDragMoving() const {
    int32_t result = this->IsMouseDrag(OsGetAsyncTimeMs());

    if (result) {
        return g_theGxDevicePtr->m_frameCount - this->m_lastMouseMoveFrame < 2;
    }

    return result;
}

// VERIFY: 262a3d11 manual
// OFFSET: 0x005FA790
int32_t CGInputControl::CameraCanPitchPlayer() {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return 0;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (((mover->m_obj->m_type >> 4) & 1) && static_cast<CGPlayer_C*>(mover)->IsCommentatorUberOrInArena()) {
        return 1;
    }

    if (mover->m_unit->unitFieldHealth <= 0) {
        return 0;
    }

    CMoveSpline* spline = mover->m_movement->m_spline;

    if (spline && !(spline->flags & SPLINEFLAG_NO_SPLINE)) {
        return 0;
    }

    if (mover->IsAlteredFormTransitionPreventingMovement() || (mover->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_STUNNED) || (mover->GetClientStandState() != UNIT_STANDING)) {
        return 0;
    }

    CMovement_C* movement = mover->m_movement;

    if ((movement->m_moveFlags2 & MOVEFLAG2_ALWAYS_ALLOW_PITCHING) && !(movement->m_flags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK)) {
        VehicleRec* rec = mover->GetVehicleRec();

        if (!rec || !(rec->m_flags & VehicleRec::FLAGS::ALLOW_CAMERA_PITCH_INPUT)) {
            return 0;
        }
    }

    if ((camera->m_targetGUID) != mover->m_obj->m_guid) {
        return 0;
    }

    return 1;
}

// VERIFY: ed61b82c auto
// OFFSET: 0x005FAC60
void CGInputControl::EnterWorld() {
    uint32_t time = OsGetAsyncTimeMs();
    this->UnsetControlBit(INPUT_ALL, time, 0);
    this->m_time = time;
    this->m_joystickLookX = 0.0f;
    this->m_joystickLookY = 0.0f;
}

// VERIFY: 988e7786 manual
// OFFSET: 0x005FAC90
BOOL __stdcall CGInputControl::CanMove(CGUnit_C* unit) {
    if (!CGInputControl::CanControl(unit)) {
        return 0;
    }

    return unit->m_unit->unitFieldHealth > 0 && !(unit->m_movement->m_flags & (MOVEMENTFLAG_ONTRANSPORT | MOVEMENTFLAG_ROOT | MOVEMENTFLAG_PENDING_ROOT)) && unit->m_unit->standState != UNIT_DEAD && !unit->HasVehicleTransport();
}

// VERIFY: d0f5f494 auto
// OFFSET: 0x00568560
void __stdcall ScaleMouseDeltaByFov(float* dx, float* dy) {
    if (!CGWorldFrame::GetActive()) {
        return;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (!camera) {
        return;
    }

    float fovScale = camera->FOV() * 0.81851113f;
    float clamped = 1.0f;

    if (fovScale < 1.0f) {
        clamped = 0.05f;

        if (fovScale > 0.05f) {
            clamped = fovScale;
        }
    }

    float scale = 0.05f + clamped * 0.95f;
    *dx = *dx * scale;
    *dy = scale * *dy;
}

// VERIFY: c6ecfaf7 manual
// OFFSET: 0x005FB4B0
void CGInputControl::VehicleAimChange(uint32_t time, float delta) {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return;
    }

    float aim = this->m_vehicleAimValid ? this->m_vehicleAim : mover->GetPitch();
    this->SetPlayerPitch(mover, time, aim + delta);
}

// VERIFY: 384b5dd4 manual
// OFFSET: 0x005FB510
void CGInputControl::OnPitchToAngleStop() {
    this->m_vehicleAimValid = 0;

    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (mover) {
        CGInputControl::SendUIVehicleAngleUpdate(mover->GetPitch());
    }
}

// VERIFY: b38d40e5 manual
// OFFSET: 0x005FAB70
void CGInputControl::OnUpdate(float elapsed) {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return;
    }

    if (s_joystick != 0xFFFFFFFF && (this->m_flags & INPUT_JOYSTICK_LOOK_MASK)) {
        CGCamera* camera = CGWorldFrame::GetActiveCamera();

        if (camera) {
            // STATIC: 0x00C24964
            static C2Vector s_joystickLookScale = C2Vector(DELTAX_PER_SECOND, DELTAY_PER_SECOND);

            camera->UpdateFreeLookFacing(this->m_joystickLookX * s_joystickLookScale.x * elapsed, this->m_joystickLookY * s_joystickLookScale.y * elapsed, nullptr);

            if (this->CanSyncFreeLookFacing(mover)) {
                camera->SyncFreeLookFacing();
            }
        }
    }

    if (mover->m_movement->m_flags & MOVEMENTFLAG_PITCH_MASK) {
        CGInputControl::SendUIVehicleAngleUpdate(mover->GetPitch());
    }
}

// VERIFY: 1ec103a0 manual
// OFFSET: 0x005FBA60
void CGInputControl::OnMouseMoveRel(const CMouseEvent& evt) {
    if (!this->m_flags) {
        return;
    }

    uint32_t frame = g_theGxDevicePtr->m_frameCount;
    float x = evt.m_data.m_mousePosition.x;
    float y = evt.m_data.m_mousePosition.y;
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (mover && (mover->m_obj->m_type & TYPE_PLAYER) && static_cast<CGPlayer_C*>(mover)->IsCommentatorUberOrInArena()) {
        ScaleMouseDeltaByFov(&x, &y);
    }

    this->m_lastMouseMoveFrame = frame;
    BOOL allowPitch = 1;
    this->m_dragAccumX = std::fabs(x) + this->m_dragAccumX;
    this->m_dragAccumY = std::fabs(y) + this->m_dragAccumY;
    BOOL canSync = this->CanSyncFreeLookFacing(mover);

    if (canSync && mover && mover->m_vehicle && mover->m_vehicle->m_vehicleRec && mover->m_vehicle->IsSuppressingCameraPitchWhileMouseAiming()) {
        allowPitch = 0;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (allowPitch) {
        camera->UpdateFreeLookFacing(x, y, nullptr);
    } else {
        float pitchDelta;
        camera->UpdateFreeLookFacing(x, y, &pitchDelta);

        if (CGInputControl::CameraCanPitchPlayer()) {
            float aim = this->m_vehicleAimValid ? this->m_vehicleAim : mover->GetPitch();
            this->SetPlayerPitch(mover, OsGetAsyncTimeMs(), aim - pitchDelta);
            this->m_flags &= ~INPUT_PITCH_PLAYER_SENT;
        }
    }

    if (canSync) {
        camera->SyncFreeLookFacing();
    }
}

// VERIFY: 69f1241e manual
// OFFSET: 0x005FB260
void CGInputControl::CameraTurnPlayer(uint32_t time, float facing) {
    if (!this->CameraCanTurnPlayer()) {
        return;
    }

    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return;
    }

    if ((mover->m_obj->m_type & TYPE_PLAYER) && static_cast<CGPlayer_C*>(mover)->IsCommentatorUberOrInArena()) {
        CGCommentator::s_Commentator.m_facing = facing;
        return;
    }

    if (mover->m_vehicleCamera) {
        mover->ConvertVehicleCameraRelativeFacingToTransportRelativeFacing(facing);
    }

    if (mover->m_movement->m_moveFlags2 & MOVEFLAG2_FULL_SPEED_TURNING) {
        if (!this->m_facingOverrideActive || this->m_facingOverride != facing) {
            mover->OnTurnToAngleLocal(time, facing);
            this->m_facingOverride = facing;
        }

        if (!this->m_facingOverrideActive) {
            CGWorldFrame::GetActiveCamera()->IncIgnoreFacing();
            this->m_flags &= ~INPUT_TURN_PLAYER_SENT;
            this->m_facingOverrideActive = 1;
            return;
        }
    } else {
        mover->OnSetRawFacingLocal(time, facing);
        CVehiclePassenger_C* passenger = mover->m_vehiclePassenger;

        if (passenger && mover->m_vehicleCamera && mover->m_vehicleCamera->IsTransitioningFacing()) {
            passenger->LockWorldFacingNextFrame(mover->CGUnit::GetFacing(facing));
        }
    }

    this->m_flags &= ~INPUT_TURN_PLAYER_SENT;
}

// VERIFY: 083fadd0 auto
// OFFSET: 0x005FB3A0
void CGInputControl::SetPlayerPitch(CGUnit_C* unit, uint32_t time, float pitch) {
    VehicleRec* rec = unit->m_vehicle ? unit->m_vehicle->m_vehicleRec : nullptr;

    if (rec) {
        float min;
        float max;

        if (rec->m_flags & VehicleRec::FLAGS::USE_PITCH_LIMITS) {
            min = rec->m_pitchMin;
            max = rec->m_pitchMax;
        } else {
            min = -HALF_PI;
            max = HALF_PI;
        }

        if (pitch < min) {
            pitch = min;
        } else if (max <= pitch) {
            pitch = max;
        }
    }

    if (unit->m_movement->m_moveFlags2 & MOVEFLAG2_FULL_SPEED_PITCHING) {
        if (!this->m_vehicleAimValid || this->m_vehicleAim != pitch) {
            unit->OnPitchToAngleLocal(time, pitch);
            this->m_vehicleAim = pitch;
        }

        this->m_vehicleAimValid = 1;
    } else {
        unit->OnSetPitchLocal(time, pitch);

        if (rec && (rec->m_flags & VehicleRec::FLAGS::ADJUSTABLE_AIM_ANGLE)) {
            CGInputControl::SendUIVehicleAngleUpdate(pitch);
        }
    }

    CGUnit_C::PitchMissileTrajectoryTargetingNextFrame();
}

// VERIFY: e939e05f manual
// OFFSET: 0x005FBE70
void CGInputControl::CameraPitchPlayer(uint32_t time, float pitch) {
    if (!CGInputControl::CameraCanPitchPlayer()) {
        return;
    }

    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return;
    }

    if ((mover->m_obj->m_type & TYPE_PLAYER) && static_cast<CGPlayer_C*>(mover)->IsCommentatorUberOrInArena()) {
        CGCommentator::s_Commentator.m_pitch = pitch;
        return;
    }

    float value = -pitch;

    if (mover->m_vehicle && mover->m_vehicle->m_vehicleRec) {
        value = mover->m_vehicle->m_vehicleRec->m_mouseLookOffsetPitch - pitch;
    }

    this->SetPlayerPitch(mover, time, value);
    this->m_flags &= ~INPUT_PITCH_PLAYER_SENT;
}

// VERIFY: 673b2c02 auto
// OFFSET: 0x005F9650
void CGInputControl::OnTurnToAngleStop() {
    if (this->m_facingOverrideActive) {
        this->m_facingOverrideActive = 0;
        CGWorldFrame::GetActiveCamera()->DecIgnoreFacing();
    }
}

// VERIFY: bc220db8 manual
// OFFSET: 0x005FAA40
void CheckToCancelCurrentChannelSpell() {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || player->m_obj->m_guid != CGUnit_C::s_activeMover) {
        return;
    }

    Spell_C_CancelCastingSpellByMovement();
    int32_t channelSpell = player->m_unit->unitChannelSpell;

    if (!channelSpell) {
        return;
    }

    SpellRec spell;

    if (g_spellDB.GetRecord(channelSpell, &spell) && (spell.m_channelInterruptFlags & SpellRec::ChannelInterruptFlags::CHANNEL_INTERRUPT_ON_MOVEMENT)) {
        Spell_C_CancelChannelSpell(channelSpell);
    }
}

// VERIFY: a56d8811 manual
// OFFSET: 0x005FA170
int32_t CGInputControl::SetControlBit(uint32_t bit, uint32_t time) {
    if (bit & this->m_flags) {
        return 0;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();
    uint32_t flags = this->m_flags;
    BOOL wasIdle = !(flags & INPUT_MOVE_WITH_AUTORUN_MASK) && !(flags & INPUT_STRAFE_PLAYER_MASK) && (!(flags & INPUT_PLAYER_LOOK_MASK) || !(flags & INPUT_TURN_PLAYER_MASK)) && (!(flags & INPUT_TURN_PLAYER_MASK) || (flags & INPUT_PLAYER_LOOK_MASK)) && !(flags & INPUT_TRACKING_MASK);
    uint32_t wasLooking = flags & INPUT_FREE_LOOK_MASK;
    uint32_t wasMouseDown = flags & INPUT_MOUSE_LOOK_MASK;
    BOOL wasBothButtons = (flags & INPUT_TURN_PLAYER) && (flags & INPUT_TURN_CAMERA);
    uint32_t wasRightLook = flags & INPUT_CAMERA_LOOK_MASK;
    uint32_t wasLeftLook = flags & INPUT_PLAYER_LOOK_MASK;
    BOOL wasMouseTurn = (flags & INPUT_PLAYER_LOOK_MASK) && (flags & INPUT_TURN_PLAYER_MASK);

    this->m_flags = flags | bit;

    if (!wasLooking && (this->m_flags & INPUT_FREE_LOOK_MASK)) {
        this->m_dragAccumX = 0.0f;
        this->m_dragAccumY = 0.0f;
        this->m_lookStartTime = time;
        camera->EnableFreeLook();
    }

    if (!wasMouseDown && (this->m_flags & INPUT_MOUSE_LOOK_MASK)) {
        CGGameUI::OnMouseModeRelative();
    }

    if (!wasBothButtons && (this->m_flags & INPUT_TURN_PLAYER) && (this->m_flags & INPUT_TURN_CAMERA)) {
        CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

        if (this->CanSyncFreeLookFacing(mover)) {
            camera->SyncFreeLookFacing();
            this->m_freeLookFacingSynced = 1;
        }
    } else if (!(this->m_flags & INPUT_TURN_PLAYER) || !(this->m_flags & INPUT_TURN_CAMERA)) {
        this->m_freeLookFacingSynced = 0;
    }

    if (bit & INPUT_TRACKING_MASK) {
        camera->UpdateTrackingState(this->m_flags & INPUT_TRACKING_MASK);
    }

    if ((bit & INPUT_BOBBING_MASK) || (!wasBothButtons && (this->m_flags & INPUT_TURN_PLAYER) && (this->m_flags & INPUT_TURN_CAMERA)) || (!wasMouseTurn && (this->m_flags & INPUT_PLAYER_LOOK_MASK) && (this->m_flags & INPUT_TURN_PLAYER_MASK))) {
        uint32_t newFlags = this->m_flags;
        camera->UpdateBobbingState((newFlags & INPUT_BOBBING_MASK) || ((newFlags & INPUT_TURN_PLAYER) && (newFlags & INPUT_TURN_CAMERA)) || ((newFlags & INPUT_PLAYER_LOOK_MASK) && (newFlags & INPUT_TURN_PLAYER_MASK)));
    }

    if (this->m_facingOverrideActive && (bit & INPUT_TURN_PLAYER_MASK)) {
        this->OnTurnToAngleStop();
    }

    if ((bit & INPUT_MOVE_STRAFE_AND_TURN_MASK) || (!wasRightLook && (this->m_flags & INPUT_CAMERA_LOOK_MASK)) || (!wasLeftLook && (this->m_flags & INPUT_PLAYER_LOOK_MASK)) || (!wasMouseTurn && (this->m_flags & INPUT_PLAYER_LOOK_MASK) && (this->m_flags & INPUT_TURN_PLAYER_MASK))) {
        camera->SmoothFreeLook(this, !wasIdle && this->IsIdle());
    }

    if (bit & INPUT_MOVE_PLAYER_MASK) {
        this->m_flags &= ~INPUT_MOVE_PLAYER_AUTORUN;
    }

    if (!wasBothButtons && (this->m_flags & INPUT_TURN_PLAYER) && (this->m_flags & INPUT_TURN_CAMERA)) {
        this->m_flags &= ~INPUT_MOVE_PLAYER_AUTORUN;
    }

    if ((bit & INPUT_MOUSE_LOOK_MASK) && (this->m_flags & INPUT_MOUSE_LOOK_MASK) != bit) {
        this->m_pendingDefaultAction = INPUT_RELEASE_NONE;
    }

    return 1;
}

// VERIFY: 308e3e2e manual
// OFFSET: 0x005FA450
int32_t CGInputControl::UnsetControlBit(uint32_t bit, uint32_t time, BOOL keepSmoothing) {
    if (!(bit & this->m_flags)) {
        return 0;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();
    uint32_t flags = this->m_flags;
    uint32_t wasLooking = flags & INPUT_FREE_LOOK_MASK;
    uint32_t wasMouseDown = flags & INPUT_MOUSE_LOOK_MASK;
    BOOL wasIdle = !(flags & INPUT_MOVE_WITH_AUTORUN_MASK) && !(flags & INPUT_STRAFE_PLAYER_MASK) && (!(flags & INPUT_PLAYER_LOOK_MASK) || !(flags & INPUT_TURN_PLAYER_MASK)) && (!(flags & INPUT_TURN_PLAYER_MASK) || (flags & INPUT_PLAYER_LOOK_MASK)) && !(flags & INPUT_TRACKING_MASK);
    BOOL wasBothButtons = (flags & INPUT_TURN_PLAYER) && (flags & INPUT_TURN_CAMERA);
    uint32_t wasRightLook = flags & INPUT_CAMERA_LOOK_MASK;
    uint32_t wasLeftLook = flags & INPUT_PLAYER_LOOK_MASK;
    BOOL wasMouseTurn = (flags & INPUT_PLAYER_LOOK_MASK) && (flags & INPUT_TURN_PLAYER_MASK);

    this->m_flags = flags & ~bit;

    if (wasLooking && !(this->m_flags & INPUT_FREE_LOOK_MASK)) {
        camera->DisableFreeLook(keepSmoothing);

        if (this->m_facingOverrideActive && (this->m_flags & INPUT_TURN_PLAYER_MASK)) {
            this->OnTurnToAngleStop();
        }
    }

    if (wasMouseDown && !(this->m_flags & INPUT_MOUSE_LOOK_MASK)) {
        CGGameUI::OnMouseModeNormal();
    }

    if (bit & INPUT_TRACKING_MASK) {
        camera->UpdateTrackingState(this->m_flags & INPUT_TRACKING_MASK);
    }

    if ((bit & INPUT_BOBBING_MASK) || (wasBothButtons && (!(this->m_flags & INPUT_TURN_PLAYER) || !(this->m_flags & INPUT_TURN_CAMERA))) || (wasMouseTurn && (!(this->m_flags & INPUT_PLAYER_LOOK_MASK) || !(this->m_flags & INPUT_TURN_PLAYER_MASK)))) {
        uint32_t newFlags = this->m_flags;
        camera->UpdateBobbingState((newFlags & INPUT_BOBBING_MASK) || ((newFlags & INPUT_TURN_PLAYER) && (newFlags & INPUT_TURN_CAMERA)) || ((newFlags & INPUT_PLAYER_LOOK_MASK) && (newFlags & INPUT_TURN_PLAYER_MASK)));
    }

    if ((bit & INPUT_MOVE_STRAFE_AND_TURN_MASK) || (wasRightLook && !(this->m_flags & INPUT_CAMERA_LOOK_MASK)) || (wasLeftLook && !(this->m_flags & INPUT_PLAYER_LOOK_MASK)) || (wasMouseTurn && (!(this->m_flags & INPUT_PLAYER_LOOK_MASK) || !(this->m_flags & INPUT_TURN_PLAYER_MASK)))) {
        camera->SmoothFreeLook(this, !wasIdle && this->IsIdle());
    }

    if (wasMouseDown && !(this->m_flags & INPUT_MOUSE_LOOK_MASK)) {
        if (!this->IsMouseDrag(time)) {
            if (this->m_pendingDefaultAction == INPUT_RELEASE_SELECT) {
                CGWorldFrame::GetActive()->PerformDefaultAction(MOUSE_BUTTON_LEFT);
            } else if (this->m_pendingDefaultAction == INPUT_RELEASE_ACTION) {
                CGWorldFrame::GetActive()->PerformDefaultAction(MOUSE_BUTTON_RIGHT);
            }
        }

        this->m_pendingDefaultAction = INPUT_RELEASE_NONE;
    }

    return 1;
}

// VERIFY: b867df74 auto
// OFFSET: 0x005FAC60
void CGInputControl::Reset() {
    uint32_t time = OsGetAsyncTimeMs();
    this->UnsetControlBit(INPUT_ALL, time, 0);
    this->m_time = time;
    this->m_joystickLookX = 0.0f;
    this->m_joystickLookY = 0.0f;
}

// VERIFY: 67911eda manual
// OFFSET: 0x005FACE0
void CGInputControl::AscendDescendPlayer(uint32_t time, CGUnit_C* unit) {
    CMovement_C* movement = unit->m_movement;
    uint32_t moveFlags = movement->m_flags;

    if (!(moveFlags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK)) {
        this->m_flags &= ~INPUT_ASCEND_DESCEND_PLAYER_SENT;
        return;
    }

    uint32_t flags = this->m_flags;
    int32_t direction = (flags & INPUT_ASCEND_PLAYER_KEY) != 0;

    if (flags & INPUT_DESCEND_PLAYER_KEY) {
        direction--;
    }

    if (movement->m_moveFlags2 & MOVEFLAG2_FULL_SPEED_PITCHING) {
        if (direction > 0) {
            if (!(flags & INPUT_ASCEND_DESCEND_PLAYER_SENT) || (moveFlags & MOVEMENTFLAG_PITCH_DOWN)) {
                unit->OnPitchStartLocal(time, 1);
                this->m_flags |= INPUT_ASCEND_DESCEND_PLAYER_SENT;
            }
        } else if (direction < 0) {
            if (!(flags & INPUT_ASCEND_DESCEND_PLAYER_SENT) || (moveFlags & MOVEMENTFLAG_PITCH_UP)) {
                unit->OnPitchStartLocal(time, 0);
                this->m_flags |= INPUT_ASCEND_DESCEND_PLAYER_SENT;
            }
        } else if (flags & INPUT_ASCEND_DESCEND_PLAYER_SENT) {
            unit->OnPitchStopLocal(time);
            this->m_flags &= ~INPUT_ASCEND_DESCEND_PLAYER_SENT;
            CGInputControl::SendUIVehicleAngleUpdate(unit->GetPitch());
        }

        return;
    }

    if (!direction) {
        if (flags & INPUT_ASCEND_DESCEND_PLAYER_SENT) {
            unit->OnAscendDescendStopLocal(time);
            this->m_flags &= ~INPUT_ASCEND_DESCEND_PLAYER_SENT;
        }

        return;
    }

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        CGPlayer_C::ClearAFK(0);
    }

    if (direction > 0) {
        if (!(this->m_flags & INPUT_ASCEND_DESCEND_PLAYER_SENT) || (unit->m_movement->m_flags & MOVEMENTFLAG_DESCENDING)) {
            unit->OnAscendDescendStartLocal(time, 1);
            this->m_flags |= INPUT_ASCEND_DESCEND_PLAYER_SENT;
        }
    } else {
        if (!(this->m_flags & INPUT_ASCEND_DESCEND_PLAYER_SENT) || (unit->m_movement->m_flags & MOVEMENTFLAG_ASCENDING)) {
            unit->OnAscendDescendStartLocal(time, 0);
            this->m_flags |= INPUT_ASCEND_DESCEND_PLAYER_SENT;
        }
    }
}

// VERIFY: af3364f8 manual
// OFFSET: 0x005FAE70
void CGInputControl::MovePlayer(uint32_t now, CGUnit_C* player) {
    int32_t direction = 0;

    if ((player->m_unit->unitFieldFlags2 & UNIT_FLAGS2::UNIT_FLAG2_FORCE_MOVEMENT) || player->IsVehicleCurrentlyUnstoppable()) {
        direction = 1;
    } else {
        uint32_t flags = this->m_flags;

        if (flags & INPUT_MOVE_PLAYER_AUTORUN) {
            direction = 1;
        }

        if (flags & INPUT_MOVE_PLAYER_FORWARD_KEY) {
            direction++;
        }

        if ((flags & INPUT_TURN_PLAYER) && (flags & INPUT_TURN_CAMERA)) {
            direction++;
        }

        if (flags & INPUT_MOVE_PLAYER_BACKWARD_KEY) {
            direction--;
        }

        if (!direction) {
            if (flags & INPUT_MOVE_PLAYER_SENT) {
                player->OnMoveStopLocal(now);
                this->m_flags &= ~INPUT_MOVE_PLAYER_SENT;
            }

            return;
        }
    }

    if ((player->GetClientStandState() != UNIT_STANDING)) {
        player->ChangeStandState(UNIT_STANDING);
        CGCamera* camera = CGWorldFrame::GetActiveCamera();

        if (this->CanSyncFreeLookFacing(player)) {
            camera->SyncFreeLookFacing();
        }
    }

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        CGPlayer_C::ClearAFK(0);
    }

    if (direction > 0) {
        if (!(this->m_flags & INPUT_MOVE_PLAYER_SENT) || (player->m_movement->m_flags & MOVEMENTFLAG_BACKWARD)) {
            player->OnMoveStartLocal(now, 1);
            this->m_flags |= INPUT_MOVE_PLAYER_SENT;
        }
    } else {
        if (!(this->m_flags & INPUT_MOVE_PLAYER_SENT) || (player->m_movement->m_flags & MOVEMENTFLAG_FORWARD)) {
            player->OnMoveStartLocal(now, 0);
            this->m_flags |= INPUT_MOVE_PLAYER_SENT;
        }
    }
}

// VERIFY: 02452f4c manual
// OFFSET: 0x005FAFB0
void CGInputControl::StrafePlayer(uint32_t now, CGUnit_C* player) {
    uint32_t flags = this->m_flags;
    int32_t direction = (flags & INPUT_STRAFE_PLAYER_LEFT_KEY) != 0;

    if ((flags & INPUT_PLAYER_LOOK_MASK) && (flags & INPUT_TURN_PLAYER_LEFT_KEY)) {
        direction++;
    }

    if (flags & INPUT_STRAFE_PLAYER_RIGHT_KEY) {
        direction--;
    }

    if ((flags & INPUT_PLAYER_LOOK_MASK) && (flags & INPUT_TURN_PLAYER_RIGHT_KEY)) {
        direction--;
    }

    if (!direction) {
        if (flags & INPUT_STRAFE_PLAYER_SENT) {
            player->OnStrafeStopLocal(now);
            this->m_flags &= ~INPUT_STRAFE_PLAYER_SENT;
        }

        return;
    }

    if ((player->GetClientStandState() != UNIT_STANDING)) {
        player->ChangeStandState(UNIT_STANDING);
    }

    if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
        CGPlayer_C::ClearAFK(0);
    }

    if (direction > 0) {
        if (!(this->m_flags & INPUT_STRAFE_PLAYER_SENT)) {
            player->OnStrafeStartLocal(now, 1);
            this->m_flags |= INPUT_STRAFE_PLAYER_SENT;
        }
    } else {
        if (!(this->m_flags & INPUT_STRAFE_PLAYER_SENT)) {
            player->OnStrafeStartLocal(now, 0);
            this->m_flags |= INPUT_STRAFE_PLAYER_SENT;
        }
    }
}

// VERIFY: f065952b manual
// OFFSET: 0x005FB0B0
void CGInputControl::TurnPlayer(uint32_t now, CGUnit_C* player) {
    uint32_t flags = this->m_flags;
    int32_t direction = (flags & INPUT_TURN_PLAYER_LEFT_KEY) != 0;

    if (flags & INPUT_TURN_PLAYER_RIGHT_KEY) {
        direction--;
    }

    if ((!(flags & INPUT_PLAYER_LOOK_MASK) || player->IsStrafingDisabled()) && direction) {
        if ((player->GetClientStandState() != UNIT_STANDING)) {
            player->ChangeStandState(UNIT_STANDING);
        }

        if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__)) {
            CGPlayer_C::ClearAFK(0);
        }

        if (direction > 0) {
            if (!(this->m_flags & INPUT_TURN_PLAYER_SENT)) {
                player->OnTurnStartLocal(now, 1);
                this->m_flags |= INPUT_TURN_PLAYER_SENT;
            }
        } else {
            if (!(this->m_flags & INPUT_TURN_PLAYER_SENT)) {
                player->OnTurnStartLocal(now, 0);
                this->m_flags |= INPUT_TURN_PLAYER_SENT;
            }
        }
    } else if (this->m_flags & INPUT_TURN_PLAYER_SENT) {
        player->OnTurnStopLocal(now);
        this->m_flags &= ~INPUT_TURN_PLAYER_SENT;
    }
}

// VERIFY: 391fcf83 manual
// OFFSET: 0x005FB1A0
void CGInputControl::PitchPlayer(uint32_t now, CGUnit_C* player) {
    uint32_t flags = this->m_flags;

    if (flags & INPUT_PLAYER_LOOK_MASK) {
        return;
    }

    int32_t direction = (flags & INPUT_PITCH_PLAYER_UP_KEY) != 0;

    if (flags & INPUT_PITCH_PLAYER_DOWN_KEY) {
        direction--;
    }

    if (direction > 0) {
        if (!(flags & INPUT_PITCH_PLAYER_SENT)) {
            player->OnPitchStartLocal(now, 1);
            this->m_flags |= INPUT_PITCH_PLAYER_SENT;
        }
    } else if (direction < 0) {
        if (!(flags & INPUT_PITCH_PLAYER_SENT)) {
            player->OnPitchStartLocal(now, 0);
            this->m_flags |= INPUT_PITCH_PLAYER_SENT;
        }
    } else if (flags & INPUT_PITCH_PLAYER_SENT) {
        player->OnPitchStopLocal(now);
        this->m_flags &= ~INPUT_PITCH_PLAYER_SENT;
        CGInputControl::SendUIVehicleAngleUpdate(player->GetPitch());
    }
}

// VERIFY: c0d2e3b9 manual
// OFFSET: 0x005FBBC0
void CGInputControl::UpdatePlayer(uint32_t time, BOOL canControl) {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return;
    }

    if ((mover->m_obj->m_type & TYPE_PLAYER) && static_cast<CGPlayer_C*>(mover)->IsCommentatorUberOrInArena()) {
        CGCommentator::s_Commentator.UpdateCameraVelocity(this->m_flags, canControl);
        return;
    }

    uint32_t lastUpdateTime;

    if (MovementGetLastUpdateTime(&lastUpdateTime) && static_cast<int32_t>(time - lastUpdateTime) < 0) {
        time = lastUpdateTime;
    }

    bool canMove = canControl && CGInputControl::CanMove(mover);
    bool canTurn = canControl && CGInputControl::CanTurn(mover);

    if (canMove) {
        this->MovePlayer(time, mover);
        this->StrafePlayer(time, mover);
        this->AscendDescendPlayer(time, mover);
    } else {
        if (!canTurn) {
            mover->ClearTrackingTarget(false, true);
        }

        if (this->m_flags & INPUT_MOVE_PLAYER_SENT) {
            if (!mover->m_movement->IsSplineMover()) {
                mover->OnMoveStopLocal(time);
            }

            this->m_flags &= ~INPUT_MOVE_PLAYER_SENT;
        }

        if (this->m_flags & INPUT_STRAFE_PLAYER_SENT) {
            if (!mover->m_movement->IsSplineMover()) {
                mover->OnStrafeStopLocal(time);
            }

            this->m_flags &= ~INPUT_STRAFE_PLAYER_SENT;
        }

        if (this->m_flags & INPUT_MOVE_PLAYER_AUTORUN) {
            this->m_flags &= ~INPUT_MOVE_PLAYER_AUTORUN;
        }

        if (this->m_flags & INPUT_ASCEND_DESCEND_PLAYER_SENT) {
            if (!mover->m_movement->IsSplineMover()) {
                mover->OnAscendDescendStopLocal(time);
            }

            this->m_flags &= ~INPUT_ASCEND_DESCEND_PLAYER_SENT;
        }
    }

    if (canTurn) {
        this->TurnPlayer(time, mover);

        if ((mover->m_movement->m_flags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) || (mover->m_movement->m_moveFlags2 & MOVEFLAG2_ALWAYS_ALLOW_PITCHING)) {
            this->PitchPlayer(time, mover);
        }
    } else {
        if (this->m_flags & INPUT_TURN_PLAYER_SENT) {
            if (!mover->m_movement->IsSplineMover()) {
                mover->OnTurnStopLocal(time);
            }

            this->m_flags &= ~INPUT_TURN_PLAYER_SENT;
        }

        if (this->m_flags & INPUT_PITCH_PLAYER_SENT) {
            if (!mover->m_movement->IsSplineMover() && (mover->m_movement->m_flags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK)) {
                mover->OnPitchStopLocal(time);
            }

            this->m_flags &= ~INPUT_PITCH_PLAYER_SENT;
        }
    }
}

// VERIFY: ad249167 manual
// OFFSET: 0x005FBE10
void CGInputControl::ToggleControlBit(uint32_t bit, BOOL enable, uint32_t time, BOOL keepSmoothing) {
    int32_t changed = enable ? this->SetControlBit(bit, time) : this->UnsetControlBit(bit, time, keepSmoothing);

    if (!changed) {
        return;
    }

    if (enable && ((bit & INPUT_MOVE_AND_STRAFE_MASK) || ((bit & INPUT_MOUSE_LOOK_MASK) && (this->m_flags & INPUT_TURN_PLAYER) && (this->m_flags & INPUT_TURN_CAMERA)))) {
        CheckToCancelCurrentChannelSpell();
    }

    this->UpdatePlayer(time, 1);
}

// VERIFY: 2645b833 manual
// OFFSET: 0x005FBF10
void CGInputControl::StopMovementAndTurning(uint32_t time) {
    uint32_t bits = this->m_flags & INPUT_MOVE_AND_TURN_MASK;
    this->ToggleControlBit(bits, 0, time, 0);
    this->UpdatePlayer(time, 1);
    this->ToggleControlBit(bits, 1, time, 0);
}

// VERIFY: 2d993d52 auto
// OFFSET: 0x005F9540
uint32_t GetJoystick() {
    return s_joystick;
}

// VERIFY: 321bafa5 auto
// OFFSET: 0x005FC0F0
void DescendStart() {
    CGInputControl* inputControl = CGInputControl::s_inputControl;

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        uint32_t time = CSimpleTop::GetEventTime();

        if (inputControl->SetControlBit(INPUT_DESCEND_PLAYER_KEY, time)) {
            inputControl->UpdatePlayer(time, 1);
        }
    }

    CheckToCancelCurrentChannelSpell();
}

// VERIFY: c131355d auto
// OFFSET: 0x005FC960
void CGInputControl::OnFocusChange(const CFocusEvent& event) {
    if (!event.m_data.focus) {
        this->m_flags &= ~INPUT_DIRECTION_KEYS_MASK;
        this->UpdatePlayer(OsGetAsyncTimeMs(), 1);
    }

    if (event.m_data.focus) {
        this->m_mouseModeFlags &= ~INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_FORCE_CURSOR_ON;
    } else {
        this->m_mouseModeFlags |= INPUT_MOUSE_MODE_FLAGS::INPUT_MOUSE_MODE_FORCE_CURSOR_ON;
    }

    this->UpdateMouseMode(0);
}

// VERIFY: 0826014e manual
// OFFSET: 0x005FCB20
void CGInputControl::SetMouselookOverrideBindings() {
    CGUIBindings* bindings = CGUIBindings::s_bindings;

    for (MOUSELOOKBINDING* entry = this->m_mouseLookBindings.m_fulllist.Head(); entry; entry = this->m_mouseLookBindings.Next(entry)) {
        bindings->SetOverrideBinding(this, 1, entry->m_key.m_str, entry->m_binding, false);
    }
}

// VERIFY: 46af036c manual
// OFFSET: 0x005FBF80
static int32_t Script_JumpOrAscendStart(lua_State* L) {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return 0;
    }

    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_ASCEND_PLAYER_KEY, 1, CSimpleTop::GetEventTime(), 0);

    if (mover->m_movement->m_flags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) {
        return 0;
    }

    CheckToCancelCurrentChannelSpell();

    if (mover->m_unit->unitFieldHealth <= 0 || mover->IsOnSpline() || mover->IsAlteredFormTransitionPreventingMovement() || !mover->CanMove() || mover->AnimSuppressesMovement()) {
        return 0;
    }

    uint32_t time = CSimpleTop::GetEventTime();

    if ((mover->GetClientStandState() != UNIT_STANDING)) {
        mover->ChangeStandState(UNIT_STANDING);
    }

    if (ClntObjMgrGetActivePlayerObj()) {
        CGPlayer_C::ClearAFK(0);
    }

    if (mover->GetCanFly()) {
        mover->OnFlightLocal(time, 1);
    } else {
        mover->TryJumpOrAscend(time);
    }

    return 0;
}

// VERIFY: 1ad525fe manual
// OFFSET: 0x005FC0A0
static int32_t Script_AscendStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_ASCEND_PLAYER_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: d72c7867 manual
// OFFSET: 0x005FC140
static int32_t Script_DescendStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_DESCEND_PLAYER_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 8076179f manual
// OFFSET: 0x005FAAE0
static int32_t Script_ToggleRun(lua_State* L) {
    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return 0;
    }

    uint32_t time = CSimpleTop::GetEventTime();

    if (mover->m_unit->unitFieldHealth > 0 && !mover->m_movement->IsSplineMover() && !mover->IsAlteredFormTransitionPreventingMovement() && mover->CanMove()) {
        mover->ToggleRunModeLocal(time);
    }

    return 0;
}

// VERIFY: d7467083 manual
// OFFSET: 0x005FC190
static int32_t Script_ToggleAutoRun(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;
    int32_t enable = !(input->m_flags & INPUT_MOVE_PLAYER_AUTORUN);

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_MOVE_PLAYER_AUTORUN, enable, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 8852ef68 manual
// OFFSET: 0x005FC200
static int32_t Script_MoveForwardStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_MOVE_PLAYER_FORWARD_KEY, 1, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 662e594c manual
// OFFSET: 0x005FC250
static int32_t Script_MoveForwardStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_MOVE_PLAYER_FORWARD_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: f8b5bc47 manual
// OFFSET: 0x005FC290
static int32_t Script_MoveBackwardStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_MOVE_PLAYER_BACKWARD_KEY, 1, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 3c08cf9a manual
// OFFSET: 0x005FC2E0
static int32_t Script_MoveBackwardStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_MOVE_PLAYER_BACKWARD_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 4e295838 manual
// OFFSET: 0x005FC320
static int32_t Script_TurnLeftStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_TURN_PLAYER_LEFT_KEY, 1, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 9ce3a768 manual
// OFFSET: 0x005FC360
static int32_t Script_TurnLeftStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_TURN_PLAYER_LEFT_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 7e560f07 manual
// OFFSET: 0x005FC3B0
static int32_t Script_TurnRightStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_TURN_PLAYER_RIGHT_KEY, 1, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 519204d4 manual
// OFFSET: 0x005FC3F0
static int32_t Script_TurnRightStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_TURN_PLAYER_RIGHT_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 0be9d4b2 manual
// OFFSET: 0x005FC440
static int32_t Script_StrafeLeftStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_STRAFE_PLAYER_LEFT_KEY, 1, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 8954b43d manual
// OFFSET: 0x005FC490
static int32_t Script_StrafeLeftStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_STRAFE_PLAYER_LEFT_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 7ddc8426 manual
// OFFSET: 0x005FC4D0
static int32_t Script_StrafeRightStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_STRAFE_PLAYER_RIGHT_KEY, 1, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 080d2052 manual
// OFFSET: 0x005FC520
static int32_t Script_StrafeRightStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_STRAFE_PLAYER_RIGHT_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: bc849210 manual
// OFFSET: 0x005FC570
static int32_t Script_VehicleAimUpStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_PITCH_PLAYER_UP_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 994e08c2 manual
// OFFSET: 0x005FC5C0
static int32_t Script_VehicleAimDownStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_PITCH_PLAYER_DOWN_KEY, 0, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 03a4e142 manual
// OFFSET: 0x005FC8E0
static int32_t Script_VehicleAimUpStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_PITCH_PLAYER_UP_KEY, 1, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: ddbbfc22 manual
// OFFSET: 0x005FC920
static int32_t Script_VehicleAimDownStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    input->ToggleControlBit(INPUT_PITCH_PLAYER_DOWN_KEY, 1, CSimpleTop::GetEventTime(), 0);
    return 0;
}

// VERIFY: 1a4f0ed8 auto
// OFFSET: 0x005FC610
static int32_t Script_TurnOrActionStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        uint32_t time = CSimpleTop::GetEventTime();

        if (!(input->m_flags & INPUT_MOUSE_LOOK_MASK)) {
            input->m_pendingDefaultAction = INPUT_RELEASE_ACTION;
            CGWorldFrame::GetActive()->SetupDefaultAction();
        }

        if (input->SetControlBit(INPUT_TURN_PLAYER, time)) {
            if ((input->m_flags & INPUT_TURN_PLAYER) && (input->m_flags & INPUT_TURN_CAMERA)) {
                CheckToCancelCurrentChannelSpell();
            }

            input->UpdatePlayer(time, 1);
        }
    }

    return 0;
}

// VERIFY: 984926de auto
// OFFSET: 0x005FC680
static int32_t Script_TurnOrActionStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        uint32_t time = CSimpleTop::GetEventTime();

        if (input->UnsetControlBit(INPUT_TURN_PLAYER, time, 0)) {
            input->UpdatePlayer(time, 1);
        }
    }

    return 0;
}

// VERIFY: a57bba4d auto
// OFFSET: 0x005FC6C0
static int32_t Script_CameraOrSelectOrMoveStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        uint32_t time = CSimpleTop::GetEventTime();

        if (!(input->m_flags & INPUT_MOUSE_LOOK_MASK)) {
            input->m_pendingDefaultAction = INPUT_RELEASE_SELECT;
            CGWorldFrame::GetActive()->SetupDefaultAction();
        }

        if (input->SetControlBit(INPUT_TURN_CAMERA, time)) {
            if ((input->m_flags & INPUT_TURN_PLAYER) && (input->m_flags & INPUT_TURN_CAMERA)) {
                CheckToCancelCurrentChannelSpell();
            }

            input->UpdatePlayer(time, 1);
        }
    }

    return 0;
}

// VERIFY: 082fb5e1 auto
// OFFSET: 0x005FC730
static int32_t Script_CameraOrSelectOrMoveStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        uint32_t time = CSimpleTop::GetEventTime();

        if (input->UnsetControlBit(INPUT_TURN_CAMERA, time, StringToBOOL(L, 1, 0))) {
            input->UpdatePlayer(time, 1);
        }
    }

    return 0;
}

// VERIFY: c71b4971 auto
// OFFSET: 0x005FC890
static int32_t Script_MouselookStop(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;
    uint32_t time = CSimpleTop::GetEventTime();
    input->m_pendingDefaultAction = INPUT_RELEASE_NONE;

    if (input->UnsetControlBit(INPUT_TURN_PLAYER, time, 0)) {
        input->UpdatePlayer(time, 1);
    }

    CGUIBindings::s_bindings->ClearOverrideBindings(input, false);
    return 0;
}

// VERIFY: 0e9ff1d1 manual
// OFFSET: 0x005FCC10
static int32_t Script_MouselookStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;
    uint32_t time = CSimpleTop::GetEventTime();
    input->m_pendingDefaultAction = INPUT_RELEASE_NONE;

    if (input->SetControlBit(INPUT_TURN_PLAYER, time)) {
        if ((input->m_flags & INPUT_TURN_PLAYER) && (input->m_flags & INPUT_TURN_CAMERA)) {
            CheckToCancelCurrentChannelSpell();
        }

        input->UpdatePlayer(time, 1);
    }

    input->SetMouselookOverrideBindings();
    return 0;
}

// VERIFY: a6e9f837 auto
// OFFSET: 0x005F9550
static int32_t Script_VehicleAimGetNormPower(lua_State* L) {
    lua_pushnumber(L, s_vehicleAimNormPower);
    return 1;
}

// VERIFY: 07912041 auto
// OFFSET: 0x005F9DD0
static int32_t Script_IsMouselooking(lua_State* L) {
    if (CGInputControl::s_inputControl->m_flags & INPUT_PLAYER_LOOK_MASK) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 1c122e10 manual
// OFFSET: 0x005F9E10
static int32_t Script_VehicleAimGetAngle(lua_State* L) {
    CGUnit_C* vehicle = GetVehicleUnitPtr();

    if (vehicle) {
        lua_pushnumber(L, vehicle->GetPitch());
    } else {
        lua_pushnumber(L, 0.0);
    }

    return 1;
}

// VERIFY: b1728266 manual
// OFFSET: 0x005FB970
static int32_t Script_IsUsingVehicleControls(lua_State* L) {
    if (CGInputControl::s_inputControl->IsVehicleSeatFlagSet(VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_IS_USING_VEHICLE_CONTROLS)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 5b29d740 auto
// OFFSET: 0x005FB9C0
static int32_t Script_CanExitVehicle(lua_State* L) {
    if (CGInputControl::s_inputControl->IsVehicleSeatFlagSet(VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_CAN_EXIT)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 19ba3dd9 auto
// OFFSET: 0x005FBA10
static int32_t Script_CanSwitchVehicleSeats(lua_State* L) {
    if (CGInputControl::s_inputControl->IsVehicleSeatFlagSet(VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_CAN_SWITCH)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 3a809a8e auto
// OFFSET: 0x005F9F10
static int32_t Script_VehicleAimSetNormPower(lua_State* L) {
    if (!GetVehicleUnitPtr() || !lua_isnumber(L, 1)) {
        return 0;
    }

    double power = lua_tonumber(L, 1);
    s_vehicleAimNormPower = static_cast<float>(power);

    if (power < 0.0) {
        s_vehicleAimNormPower = 0.0f;
    } else if (power >= 1.0) {
        s_vehicleAimNormPower = 1.0f;
    }

    return 0;
}

// VERIFY: 2026e785 auto
// OFFSET: 0x005FC830
static int32_t Script_MoveAndSteerStop(lua_State* L) {
    CGInputControl* inputControl = CGInputControl::s_inputControl;

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        uint32_t time = CSimpleTop::GetEventTime();

        if (inputControl->UnsetControlBit(INPUT_TURN_CAMERA, time, 0)) {
            inputControl->UpdatePlayer(time, 1);
        }

        if (inputControl->UnsetControlBit(INPUT_TURN_PLAYER, time, 0)) {
            inputControl->UpdatePlayer(time, 1);
        }
    }

    return 0;
}

// VERIFY: f929ce28 auto
// OFFSET: 0x005F9F70
static int32_t Script_IsVehicleAimAngleAdjustable(lua_State* L) {
    CGUnit_C* unit = GetVehicleUnitPtr();
    VehicleRec* rec = unit && unit->m_vehicle ? unit->m_vehicle->m_vehicleRec : nullptr;

    if (rec && (rec->m_flags & VehicleRec::FLAGS::ADJUSTABLE_AIM_ANGLE)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: c2775bae auto
// OFFSET: 0x005F9FE0
static int32_t Script_IsVehicleAimPowerAdjustable(lua_State* L) {
    CGUnit_C* unit = GetVehicleUnitPtr();
    VehicleRec* rec = unit && unit->m_vehicle ? unit->m_vehicle->m_vehicleRec : nullptr;

    if (rec && (rec->m_flags & VehicleRec::FLAGS::ADJUSTABLE_AIM_POWER)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 2474fdc2 auto
// OFFSET: 0x005FD550
static int32_t Script_SetMouselookOverrideBinding(lua_State* L) {
    CGInputControl* inputControl = CGInputControl::s_inputControl;

    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SetMouselookOverrideBinding(\"key\", \"binding\" or nil)");
        return 0;
    }

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_BINDING)) {
        inputControl->SetMouselookOverrideBinding(lua_tolstring(L, 1, nullptr), lua_tolstring(L, 2, nullptr));
    }

    return 0;
}

// VERIFY: 1724ff8a auto
// OFFSET: 0x005F9E60
static int32_t Script_VehicleAimGetNormAngle(lua_State* L) {
    CGUnit_C* unit = GetVehicleUnitPtr();

    if (!unit) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    VehicleRec* rec = unit->m_vehicle ? unit->m_vehicle->m_vehicleRec : nullptr;
    float pitchMin;
    float pitchMax;

    if (rec && (rec->m_flags & VehicleRec::FLAGS::USE_PITCH_LIMITS)) {
        pitchMin = rec->m_pitchMin;
        pitchMax = rec->m_pitchMax;
    } else {
        pitchMin = -HALF_PI;
        pitchMax = HALF_PI;
    }

    float range = pitchMax - pitchMin;
    float angle = fabs(range) <= 0.0001f ? 0.0f : (unit->GetPitch() - pitchMin) / range;
    lua_pushnumber(L, angle);
    return 1;
}

// VERIFY: 821e98a1 manual
// OFFSET: 0x005FB820
static int32_t Script_VehicleAimRequestAngle(lua_State* L) {
    CGInputControl* inputControl = CGInputControl::s_inputControl;
    uint32_t time = CSimpleTop::GetEventTime();
    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (unit) {
        VehicleRec* rec = unit->m_vehicle ? unit->m_vehicle->m_vehicleRec : nullptr;

        if (rec && (rec->m_flags & VehicleRec::FLAGS::ADJUSTABLE_AIM_ANGLE) && lua_isnumber(L, 1)) {
            inputControl->SetPlayerPitch(unit, time, static_cast<float>(lua_tonumber(L, 1)));
        }
    }

    return 0;
}

// VERIFY: 6a8a12ad auto
// OFFSET: 0x005FB8C0
static int32_t Script_VehicleAimRequestNormAngle(lua_State* L) {
    CGInputControl* inputControl = CGInputControl::s_inputControl;
    uint32_t time = CSimpleTop::GetEventTime();
    CGUnit_C* unit = GetVehicleUnitPtr();

    if (!unit) {
        return 0;
    }

    VehicleRec* rec = unit->m_vehicle ? unit->m_vehicle->m_vehicleRec : nullptr;

    if (!rec || !(rec->m_flags & VehicleRec::FLAGS::ADJUSTABLE_AIM_ANGLE)) {
        return 0;
    }

    if (lua_isnumber(L, 1)) {
        double value = lua_tonumber(L, 1);
        float pitchMin;
        float pitchMax;

        if (rec->m_flags & VehicleRec::FLAGS::USE_PITCH_LIMITS) {
            pitchMin = rec->m_pitchMin;
            pitchMax = rec->m_pitchMax;
        } else {
            pitchMin = -HALF_PI;
            pitchMax = HALF_PI;
        }

        inputControl->SetPlayerPitch(unit, time, static_cast<float>(value * (pitchMax - pitchMin) + pitchMin));
    }

    return 0;
}

// VERIFY: 2a01745d auto
// OFFSET: 0x005FA050
static int32_t Script_DetectWowMouse(lua_State* L) {
    CGInputControl::s_inputControl->DetectWowMouse();
    return 0;
}

// VERIFY: 67de4681 manual
// OFFSET: 0x005FB660
static int32_t Script_VehicleExit(lua_State* L) {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return 0;
    }

    if (!CGInputControl::s_inputControl->IsVehicleSeatFlagSet(VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_CAN_EXIT)) {
        CGGameUI::DisplayError(ERR_SPELL_FAILED_S, FrameScript_GetText("SPELL_FAILED_CANT_DO_THAT_RIGHT_NOW", -1, GENDER_NOT_APPLICABLE));
        return 0;
    }

    mover->VehicleExit();
    return 0;
}

// VERIFY: aedf0962 manual
// OFFSET: 0x005FB6D0
static int32_t Script_VehiclePrevSeat(lua_State* L) {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (mover && CGInputControl::s_inputControl->IsVehicleSeatFlagSet(VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_CAN_SWITCH)) {
        mover->VehiclePrevSeat();
    }

    return 0;
}

// VERIFY: 5481f00f manual
// OFFSET: 0x005FB720
static int32_t Script_VehicleNextSeat(lua_State* L) {
    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (mover && CGInputControl::s_inputControl->IsVehicleSeatFlagSet(VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_CAN_SWITCH)) {
        mover->VehicleNextSeat();
    }

    return 0;
}

// VERIFY: f9b60516 auto
// OFFSET: 0x005FB770
static int32_t Script_VehicleAimIncrement(lua_State* L) {
    uint32_t time = CSimpleTop::GetEventTime();
    CGInputControl* input = CGInputControl::s_inputControl;

    if (lua_isnumber(L, 1)) {
        input->VehicleAimChange(time, static_cast<float>(lua_tonumber(L, 1)));
    } else {
        input->VehicleAimChange(time, 0.1f);
    }

    return 0;
}

// VERIFY: 40c0ff35 auto
// OFFSET: 0x005FB7D0
static int32_t Script_VehicleAimDecrement(lua_State* L) {
    uint32_t time = CSimpleTop::GetEventTime();
    CGInputControl* input = CGInputControl::s_inputControl;
    double delta = lua_isnumber(L, 1) ? lua_tonumber(L, 1) : 0.1;
    input->VehicleAimChange(time, static_cast<float>(-delta));
    return 0;
}

// VERIFY: 6579b2cf auto
// OFFSET: 0x005FC780
static int32_t Script_MoveAndSteerStart(lua_State* L) {
    CGInputControl* input = CGInputControl::s_inputControl;

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_MOVEMENT)) {
        return 0;
    }

    uint32_t time = CSimpleTop::GetEventTime();

    if (!(input->m_flags & INPUT_MOUSE_LOOK_MASK)) {
        input->m_pendingDefaultAction = INPUT_RELEASE_SELECT;
        CGWorldFrame::GetActive()->SetupDefaultAction();
    }

    if (input->SetControlBit(INPUT_TURN_CAMERA, time)) {
        if ((input->m_flags & INPUT_TURN_PLAYER) && (input->m_flags & INPUT_TURN_CAMERA)) {
            CheckToCancelCurrentChannelSpell();
        }

        input->UpdatePlayer(time, 1);
    }

    if (!(input->m_flags & INPUT_MOUSE_LOOK_MASK)) {
        input->m_pendingDefaultAction = INPUT_RELEASE_ACTION;
        CGWorldFrame::GetActive()->SetupDefaultAction();
    }

    if (input->SetControlBit(INPUT_TURN_PLAYER, time)) {
        if ((input->m_flags & INPUT_TURN_PLAYER) && (input->m_flags & INPUT_TURN_CAMERA)) {
            CheckToCancelCurrentChannelSpell();
        }

        input->UpdatePlayer(time, 1);
    }

    return 0;
}

// STATIC: 0x00AD1938
static FrameScript_Method s_ScriptFunctions[] = {
    { "JumpOrAscendStart", &Script_JumpOrAscendStart },
    { "AscendStop", &Script_AscendStop },
    { "DescendStop", &Script_DescendStop },
    { "ToggleRun", &Script_ToggleRun },
    { "ToggleAutoRun", &Script_ToggleAutoRun },
    { "MoveForwardStart", &Script_MoveForwardStart },
    { "MoveForwardStop", &Script_MoveForwardStop },
    { "MoveBackwardStart", &Script_MoveBackwardStart },
    { "MoveBackwardStop", &Script_MoveBackwardStop },
    { "TurnLeftStart", &Script_TurnLeftStart },
    { "TurnLeftStop", &Script_TurnLeftStop },
    { "TurnRightStart", &Script_TurnRightStart },
    { "TurnRightStop", &Script_TurnRightStop },
    { "StrafeLeftStart", &Script_StrafeLeftStart },
    { "StrafeLeftStop", &Script_StrafeLeftStop },
    { "StrafeRightStart", &Script_StrafeRightStart },
    { "StrafeRightStop", &Script_StrafeRightStop },
    { "PitchUpStart", &Script_VehicleAimUpStart },
    { "PitchUpStop", &Script_VehicleAimUpStop },
    { "PitchDownStart", &Script_VehicleAimDownStart },
    { "PitchDownStop", &Script_VehicleAimDownStop },
    { "TurnOrActionStart", &Script_TurnOrActionStart },
    { "TurnOrActionStop", &Script_TurnOrActionStop },
    { "CameraOrSelectOrMoveStart", &Script_CameraOrSelectOrMoveStart },
    { "CameraOrSelectOrMoveStop", &Script_CameraOrSelectOrMoveStop },
    { "MoveAndSteerStart", &Script_MoveAndSteerStart },
    { "MoveAndSteerStop", &Script_MoveAndSteerStop },
    { "SetMouselookOverrideBinding", &Script_SetMouselookOverrideBinding },
    { "MouselookStart", &Script_MouselookStart },
    { "MouselookStop", &Script_MouselookStop },
    { "IsMouselooking", &Script_IsMouselooking },
    { "VehicleExit", &Script_VehicleExit },
    { "VehiclePrevSeat", &Script_VehiclePrevSeat },
    { "VehicleNextSeat", &Script_VehicleNextSeat },
    { "VehicleAimUpStart", &Script_VehicleAimUpStart },
    { "VehicleAimUpStop", &Script_VehicleAimUpStop },
    { "VehicleAimDownStart", &Script_VehicleAimDownStart },
    { "VehicleAimDownStop", &Script_VehicleAimDownStop },
    { "VehicleAimIncrement", &Script_VehicleAimIncrement },
    { "VehicleAimDecrement", &Script_VehicleAimDecrement },
    { "VehicleAimRequestAngle", &Script_VehicleAimRequestAngle },
    { "VehicleAimGetAngle", &Script_VehicleAimGetAngle },
    { "VehicleAimRequestNormAngle", &Script_VehicleAimRequestNormAngle },
    { "VehicleAimGetNormAngle", &Script_VehicleAimGetNormAngle },
    { "VehicleAimSetNormPower", &Script_VehicleAimSetNormPower },
    { "VehicleAimGetNormPower", &Script_VehicleAimGetNormPower },
    { "IsUsingVehicleControls", &Script_IsUsingVehicleControls },
    { "CanExitVehicle", &Script_CanExitVehicle },
    { "CanSwitchVehicleSeats", &Script_CanSwitchVehicleSeats },
    { "IsVehicleAimAngleAdjustable", &Script_IsVehicleAimAngleAdjustable },
    { "IsVehicleAimPowerAdjustable", &Script_IsVehicleAimPowerAdjustable },
    { "DetectWowMouse", &Script_DetectWowMouse },
};

// VERIFY: ee8cb67b auto
// OFFSET: 0x005F9580
void InputControlRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: b76a41b1 auto
// OFFSET: 0x005F95B0
void InputControlUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}

// STATIC: 0x00C2495C
CVar* s_cvCinematicJoystick;

// STATIC: 0x00C24960
CVar* s_cvEnableWowMouse;

// VERIFY: a786a3e1 manual
// OFFSET: 0x005F99F0
static void ApplyJoystickConfig(XMLNode* config) {
    char name[32];

    for (XMLNode* child = config->m_child; child; child = child->m_next) {
        if (!SStrCmpI(child->m_name.m_str, "stick", STORM_MAX_STR)) {
            int32_t stick = 0;
            int32_t xAxis = 0;
            int32_t yAxis = 1;

            const char* value = child->GetAttributeByName("index");

            if (value) {
                stick = SStrToInt(value) - 1;
            }

            value = child->GetAttributeByName("axisX");

            if (value) {
                xAxis = SStrToInt(value) - 1;
            }

            value = child->GetAttributeByName("axisY");

            if (value) {
                yAxis = SStrToInt(value) - 1;
            }

            OsJoystickMapStick(s_joystick, stick, xAxis, yAxis);
        } else if (!SStrCmpI(child->m_name.m_str, "slider", STORM_MAX_STR)) {
            const char* value = child->GetAttributeByName("axis");

            if (value) {
                OsJoystickMapSlider(s_joystick, SStrToInt(value) - 1);
            }
        } else if (!SStrCmpI(child->m_name.m_str, "hat", STORM_MAX_STR)) {
            int32_t hat = 0;
            int32_t buttons[4] = { -1, -1, -1, -1 };

            const char* value = child->GetAttributeByName("index");

            if (value) {
                hat = SStrToInt(value) - 1;
            }

            for (uint32_t i = 0; i < 4; i++) {
                SStrPrintf(name, sizeof(name), "button%d", i + 1);
                value = child->GetAttributeByName(name);

                if (value) {
                    buttons[i] = SStrToInt(value) - 1;
                }
            }

            OsJoystickMapHat(s_joystick, hat, buttons[0], buttons[1], buttons[2], buttons[3]);
        }
    }

    XMLNode* mouse = config->GetChildByName("mouse");

    if (!mouse) {
        return;
    }

    const char* value = mouse->GetAttributeByName("enabled");

    if (value) {
        s_joystickMouseEnabled = StringToBOOL(value);
    }

    if (!s_joystickMouseEnabled) {
        return;
    }

    float speed = 1.5f;
    int32_t stick = 0;
    int32_t leftButton = 0;
    int32_t rightButton = 1;

    value = mouse->GetAttributeByName("stickIndex");

    if (value) {
        stick = SStrToInt(value) - 1;
    }

    value = mouse->GetAttributeByName("buttonLeft");

    if (value) {
        leftButton = SStrToInt(value) - 1;
    }

    value = mouse->GetAttributeByName("buttonRight");

    if (value) {
        rightButton = SStrToInt(value) - 1;
    }

    value = mouse->GetAttributeByName("speedScale");
    OsJoystickConfigureMouseMode(s_joystick, stick, leftButton, rightButton, value ? SStrToFloat(value) : speed);
}

// VERIFY: ff53c0b8 auto
// OFFSET: 0x005F9C80
bool JoystickCallback(CVar* var, const char* oldValue, const char* value, void* arg) {
    if (*value == '1') {
        if (s_joystick == 0xFFFFFFFF) {
            s_joystick = OsJoystickOpen(0);

            if (s_joystick == 0xFFFFFFFF) {
                return true;
            }
        }

        char name[1024];
        ConsolePrintf("Joystick: %s", OsJoystickGetName(s_joystick, name, sizeof(name)));

        XMLNode* config;
        XMLTree* tree = LoadJoystickConfig(config);

        if (tree) {
            ApplyJoystickConfig(config);
            XMLTree_Free(tree);
        }
    } else if (s_joystick != 0xFFFFFFFF) {
        OsJoystickClose(s_joystick);
        s_joystick = 0xFFFFFFFF;
    }

    return true;
}

// VERIFY: 0766c614 auto
// OFFSET: 0x005FA9B0
bool WowMouseCVarCallback(CVar* var, const char* oldValue, const char* value, void* arg) {
    CGInputControl::s_inputControl->SetMouseCVarHandler((value ? SStrToInt(value) : 0) != 0);
    return true;
}
