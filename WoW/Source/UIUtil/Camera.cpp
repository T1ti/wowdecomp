#include "Camera.h"
#include "WoW/Source/Object/Types.h"
#include "Engine/Source/Base/Coordinate.h"
#include <cmath>
#include <cstring>
#include <limits>
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/VehicleRec.h"
#include "WoW/Source/Object/SplineMove.h"
#include "WoW/Source/Object/Movement.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/ObjectClient/Vehicle_C.h"
#include "WoW/Source/Object/ObjectClient/VehicleCamera_C.h"
#include "WoW/Source/Object/ObjectClient/VehiclePassenger_C.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Ui/BarberShop.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/UIUtil/InputControl.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/World.h"
#include <cstdint>
#include "Engine/Source/Frame/CSimpleTop.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/DebugFeatures.h"

static const float ROTATION_SPEED = 0.09f;
static const float MAX_DELTA = 0.2617994f;
static const float FOCAL_DISTANCE = 3.3333333f;
static const float WAIST_HEIGHT = 1.6666666f;

static const int32_t DELTA_Z_FREQUENCY = 100;

static const float fadeAngle = -1.1868238f;

// STATIC: 0x00AD1B4C
float MAX_PITCH_ANGLE = 1.55334306f;

// STATIC: 0x00AD1B50
float MIN_PITCH_ANGLE = -1.55334306f;

// STATIC: 0x00AD1B80
int32_t s_cameraViewAngular[NUM_CAMERA_VIEW_DATA] = { 0, 1, 1 };

// STATIC: 0x00AD1BA8
const CAMERA_DEFAULTS s_cameraViewDefaults[CGCamera::MAX_CAMERA_VIEWS] = {
    { { "0.0", "0.0", "0.0" } },
    { { "0.0", "0.0", "0.0" } },
    { { "5.55", "10.0", "0.0" } },
    { { "5.55", "20.0", "0.0" } },
    { { "13.88", "30.0", "0.0" } },
    { { "13.88", "10.0", "0.0" } },
    { { "0.0", "0.0", "0.0" } },
    { { "5.0", "10.0", "0.0" } },
};

// STATIC: 0x00A1E9C8
const float s_terrainTiltTable[10][2] = {
    { 0.0f, 0.0f },
    { 0.09f, 0.0872664626f },
    { 0.18f, 0.174532925f },
    { 0.27f, 0.261799388f },
    { 0.36f, 0.349065850f },
    { 0.47f, 0.436332313f },
    { 0.58f, 0.523598776f },
    { 0.7f, 0.610865238f },
    { 0.84f, 0.698131701f },
    { 1.0f, 0.785398163f },
};

// STATIC: 0x00C24E80
float s_targetHeightOffset;

// STATIC: 0x00AD213C
static const char* const s_cameraViewModeNames[CGCamera::MAX_CAMERA_VIEWS] = { "FIRST_PERSON", "THIRD_PERSON_A", "THIRD_PERSON_B", "THIRD_PERSON_C", "THIRD_PERSON_D", "THIRD_PERSON_E", "VIEW_COMMENTATOR", "VIEW_BARBER_SHOP" };

// STATIC: 0x00A1E368
static const float s_smoothViewDataMin[NUM_CAMERA_SMOOTH_PARAMS] = { 0.0f, 0.0f };

// STATIC: 0x00A1E370
static const float s_smoothViewDataMax[NUM_CAMERA_SMOOTH_PARAMS] = { 100.0f, 100.0f };

// STATIC: 0x00AD2178
static float s_lastLiquidBumpPitch = std::numeric_limits<float>::max();

static const float CAMERASHAKEMINDISTANCE = 9.0f;
static const float CAMERASHAKEMAXDISTANCE = 80.0f;

// STATIC: 0x00AD2114
static float s_shakeFalloffStartSqr = 81.0f;

// STATIC: 0x00AD2118
static float s_shakeFalloffMaxSqr = 6400.0f;

// VERIFY: 42a53d4c auto
// OFFSET: 0x005FD5C0
static float UnwrapAngleToward(float target, float current, float lo, float hi) {
    while (target - current < lo) {
        current -= TWO_PI;
    }

    while (target - current > hi) {
        current += TWO_PI;
    }

    return current;
}

// VERIFY: 170cb080 auto
// OFFSET: 0x005FE3C0
static float WrapAngle0To2Pi(float angle) {
    if (angle < 0.0f) {
        return angle + TWO_PI;
    }

    if (angle > TWO_PI) {
        return angle - TWO_PI;
    }

    return angle;
}

// VERIFY: 0904e9a9 auto
// OFFSET: 0x005FF500
float CGCamera::FOV() const {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // Port addition: optional world FOV while the first-person arms are shown (firstPersonWorldFov).
    float fov = this->m_targetFov + CameraArmsWorldFov(this->m_fov);
#else
    float fov = this->m_targetFov + this->m_fov;
#endif
    return 0.0f > fov ? 0.0f : (3.1241393f <= fov ? 3.1241393f : fov);
}

// VERIFY: ccdea4b6 manual
// OFFSET: 0x00600C20
C3Vector CGCamera::Forward() const {
    C3Vector forward(this->m_facing.a0, this->m_facing.a1, this->m_facing.a2);

    if (!this->m_relativeTo) {
        return forward;
    }

    return forward * this->ParentToWorld();
}

// VERIFY: c03a0375 manual
// OFFSET: 0x00600CC0
C3Vector CGCamera::Right() const {
    C3Vector right(this->m_facing.b0, this->m_facing.b1, this->m_facing.b2);

    if (!this->m_relativeTo) {
        return right;
    }

    return right * this->ParentToWorld();
}

// VERIFY: e84ff384 manual
// OFFSET: 0x00600D60
C3Vector CGCamera::Up() const {
    C3Vector up(this->m_facing.c0, this->m_facing.c1, this->m_facing.c2);

    if (!this->m_relativeTo) {
        return up;
    }

    return up * this->ParentToWorld();
}

// VERIFY: 6dc11132 auto
// OFFSET: 0x00606B30
CGCamera::CGCamera() : CSimpleCamera(World::s_nearClip, World::farClip, HALF_PI) {
    this->m_model = nullptr;
    this->m_someTime = OsGetAsyncTimeMs();
    this->m_modelCameraHandle = nullptr;

    this->m_modelMatrix.a0 = 1.0f;
    this->m_modelMatrix.a1 = 0.0f;
    this->m_modelMatrix.a2 = 0.0f;
    this->m_modelMatrix.b0 = 0.0f;
    this->m_modelMatrix.b1 = 1.0f;
    this->m_modelMatrix.b2 = 0.0f;
    this->m_modelMatrix.c0 = 0.0f;
    this->m_modelMatrix.c1 = 0.0f;
    this->m_modelMatrix.c2 = 1.0f;
    this->m_modelMatrix.d0 = 0.0f;
    this->m_modelMatrix.d1 = 0.0f;
    this->m_modelMatrix.d2 = 0.0f;

    this->m_targetGUID = WOWGUID();
    this->m_terrainTilt = 0.0f;
    this->m_guid0090 = WOWGUID();
    this->m_state = STATE_FLAGS::STATE_NONE;
    this->m_flags = FLAGS::FLAG_NONE;
    this->m_relativeTo = WOWGUID();
    this->m_ignoreFacingRefs = 0;
    this->m_groundTiltRefs = 0;

    this->m_viewIndex = s_cvCameraView->m_intValue;
    this->m_distance = SStrToFloat(s_cameraViewDefaults[this->m_viewIndex].m_values[CAMERA_VIEW_DATA_DISTANCE]);
    this->m_yaw = 0.0f;
    this->m_pitch = SStrToFloat(s_cameraViewDefaults[this->m_viewIndex].m_values[CAMERA_VIEW_DATA_PITCH]) * DEG_TO_RAD;
    this->m_roll = 0.0f;
    this->m_height = 0.0f;
    this->m_yawOffset = 0.0f;
    this->m_targetOffset = 0.0f;
    this->m_groundTilt = 0.0f;
    this->m_targetFov = 0.0f;
    this->m_flyingMountHeight = 0.0f;
    this->m_bobOffset.x = 0.0f;
    this->m_bobOffset.y = 0.0f;
    this->m_bobOffset.z = 0.0f;
    this->m_targetHeightNear = 0.0f;
    this->m_heightChangedTimeMs = 0;
    this->m_targetHeightFar = 0.0f;
    this->m_motionFlags = MOTION_FLAGS::FLAG_MOTION_NONE;
    this->m_targetHeightSwim = 0.0f;
    this->m_mountHeight = 0.0f;
    this->m_targetPosition.x = 0.0f;
    this->m_targetPosition.y = 0.0f;
    this->m_targetPosition.z = 0.0f;
    this->unused_01D0 = 0.0f;
    this->m_targetFacing = 0.0f;
    this->m_terrainTiltTime = 0;
    this->m_freeLookYaw = 0.0f;

    this->m_smoothDistance.m_startTimeMs = 0;
    this->m_smoothDistance.m_rate = 0.0f;
    this->m_smoothDistance.m_target = this->m_distance;
    this->m_smoothDistance.m_startValue = 0.0f;
    this->m_smoothDistance.m_param3 = 0.0f;
    this->m_smoothDistance.m_param4 = 0.0f;

    this->m_smoothGroundTilt.m_startTimeMs = 0;
    this->m_smoothGroundTilt.m_rate = 0.0f;
    this->m_smoothGroundTilt.m_target = 0.0f;
    this->m_smoothGroundTilt.m_startValue = 0.0f;
    this->m_smoothGroundTilt.m_param3 = 0.0f;
    this->m_smoothGroundTilt.m_param4 = 0.0f;

    this->m_smoothHeight.m_startTimeMs = 0;
    this->m_smoothHeight.m_rate = 0.0f;
    this->m_smoothHeight.m_target = 0.0f;
    this->m_smoothHeight.m_startValue = 0.0f;
    this->m_smoothHeight.m_param3 = 0.0f;
    this->m_smoothHeight.m_param4 = 0.0f;

    this->m_smoothPitch.m_startTimeMs = 0;
    this->m_smoothPitch.m_rate = 0.0f;
    this->m_smoothPitch.m_target = this->m_pitch;
    this->m_smoothPitch.m_startValue = 0.0f;
    this->m_smoothPitch.m_param3 = 0.0f;
    this->m_smoothPitch.m_param4 = 0.0f;

    this->m_smoothTargetOffset.m_startTimeMs = 0;
    this->m_smoothTargetOffset.m_rate = 0.0f;
    this->m_smoothTargetOffset.m_target = 0.0f;
    this->m_smoothTargetOffset.m_startValue = 0.0f;
    this->m_smoothTargetOffset.m_param3 = 0.0f;
    this->m_smoothTargetOffset.m_param4 = 0.0f;

    this->m_smoothYaw.m_startTimeMs = 0;
    this->m_smoothYaw.m_rate = 0.0f;
    this->m_smoothYaw.m_target = 0.0f;
    this->m_smoothYaw.m_startValue = 0.0f;
    this->m_smoothYaw.m_param3 = 0.0f;
    this->m_smoothYaw.m_param4 = 0.0f;

    this->m_smoothFoV.m_startTimeMs = 0;
    this->m_smoothFoV.m_rate = 0.0f;
    this->m_smoothFoV.m_target = 0.0f;
    this->m_smoothFoV.m_startValue = 0.0f;
    this->m_smoothFoV.m_param3 = 1.0f;
    this->m_smoothFoV.m_param4 = 0.0f;

    this->m_bobTime = 0;
    this->m_bobDuration = 0.0f;
    this->m_bobStart.x = 0.0f;
    this->m_bobStart.y = 0.0f;
    this->m_bobStart.z = 0.0f;
    this->unused_029C = 1;
    this->m_underwater = 0;
    this->m_wasFlying = 0;

    this->m_smoothFlyingHeight.m_startTimeMs = 0;
    this->m_smoothFlyingHeight.m_rate = 0.0f;
    this->m_smoothFlyingHeight.m_target = 0.0f;
    this->m_smoothFlyingHeight.m_startValue = 0.0f;
    this->m_smoothFlyingHeight.m_param3 = 0.0f;
    this->m_smoothFlyingHeight.m_param4 = 0.0f;

    this->m_collideExtent = 1.0f;
    this->m_vehicleZoomEnabled = 0;
    this->m_overrideDistanceRange.l = 0.0f;
    this->m_overrideDistanceRange.h = 0.0f;
    this->m_vehicleExitZoomDistance = 0.0f;
    this->m_vehicleYawStartTime = 0;
    this->m_vehicleYawEndTime = 0;
    this->m_vehicleYawFrom = 0.0f;
    this->m_vehicleYawTo = 0.0f;
    this->m_vehicleYawOffset = 0.0f;
    this->m_vehiclePitchStartTime = 0;
    this->m_vehiclePitchEndTime = 0;
    this->m_vehiclePitchFrom = 0.0f;
    this->m_vehiclePitchTo = 0.0f;
    this->m_vehiclePitchOffset = 0.0f;
    this->m_vehicleTrackingStyle = CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_USER_STYLE;
    this->m_vehicleCamera = nullptr;

    memset(this->m_views, 0, sizeof(this->m_views));

    this->m_motionStartTime[CAMERA_MOVE_IN] = 0;
    this->m_motionStartTime[CAMERA_MOVE_OUT] = 0;
    this->m_motionStartTime[CAMERA_MOVE_RIGHT] = 0;
    this->m_motionStartTime[CAMERA_MOVE_LEFT] = 0;
    this->m_motionStartTime[CAMERA_MOVE_UP] = 0;
    this->m_motionStartTime[CAMERA_MOVE_DOWN] = 0;
    this->m_motionStopTime[CAMERA_MOVE_IN] = 0;
    this->m_motionStopTime[CAMERA_MOVE_OUT] = 0;
    this->m_motionStopTime[CAMERA_MOVE_RIGHT] = 0;
    this->m_motionStopTime[CAMERA_MOVE_LEFT] = 0;
    this->m_motionStopTime[CAMERA_MOVE_UP] = 0;
    this->m_motionStopTime[CAMERA_MOVE_DOWN] = 0;
    this->m_motionEndTime[CAMERA_MOVE_IN] = 0;
    this->m_motionEndTime[CAMERA_MOVE_OUT] = 0;
    this->m_motionEndTime[CAMERA_MOVE_RIGHT] = 0;
    this->m_motionEndTime[CAMERA_MOVE_LEFT] = 0;
    this->m_motionEndTime[CAMERA_MOVE_UP] = 0;
    this->m_motionEndTime[CAMERA_MOVE_DOWN] = 0;

    this->InitializeView();
    this->SetTarget(nullptr, 0);

    ConsoleCommandRegister("pitchLimit", CGCamera::CCommand_PitchLimit, CATEGORY_GAME, nullptr);

    this->m_state |= (STATE_FLAGS::STATE_INITIALIZED | STATE_FLAGS::STATE_VIEW_MODIFIED);
    this->m_prevViewIndex = VIEW_THIRD_PERSON_B;
    this->m_prevDistance = 1.8315002f;
    this->m_preTelescopeDistance = 1.8315002f;
    this->m_telescopePitchOffset = 0.0f;

    this->UpdateAutoInteractState(g_cvAutoInteract->m_intValue);
}

// VERIFY: 847cb2d7 manual
// OFFSET: 0x00604D40
CGCamera::~CGCamera() {
    this->m_state &= ~STATE_FLAGS::STATE_INITIALIZED;

    if (this->m_model) {
        this->m_state &= ~STATE_FLAGS::STATE_LOADED;

        if (this->m_modelCameraHandle) {
            HandleClose(reinterpret_cast<HOBJECT>(this->m_modelCameraHandle));
            this->m_modelCameraHandle = nullptr;
        }

        this->m_model->Release();
        this->m_model = nullptr;
    }

    ConsoleCommandUnregister("pitchLimit");
}

// VERIFY: 6952a863 manual
// OFFSET: 0x00603900
void CGCamera::BarberShopSetView(float distance, float facing, float pitch) {
    this->m_views[VIEW_BARBER_SHOP].m_distance = distance;
    this->m_views[VIEW_BARBER_SHOP].m_yaw = facing;
    this->m_views[VIEW_BARBER_SHOP].m_pitch = pitch;
    this->SetView(VIEW_BARBER_SHOP, VIEW_BLEND_SMOOTH, VIEW_TRANSITION_NONE);
}

// VERIFY: 3e9e8f60 manual
// OFFSET: 0x00603A10
void CGCamera::CalcTerrainTilt(CGObject_C* target, uint32_t time) {
    if (!target) {
        return;
    }

    if (!(target->m_obj->m_type & TYPE_UNIT) || !s_cvCameraTerrainTilt->m_intValue) {
        this->m_terrainTilt = 0.0f;
        return;
    }

    C3Vector position = this->GetSafeWorldPos(target);
    float facing = target->GetFacing();

    if (static_cast<int32_t>(time - this->m_terrainTiltTime - DELTA_Z_FREQUENCY) < 0) {
        return;
    }

    this->m_terrainTiltTime = time;

    C3Vector points[5];
    position.z += WAIST_HEIGHT;

    C3Vector direction;
    direction.x = cosf(facing);
    direction.y = sinf(facing);

    points[0] = position;

    C3Vector end;
    end.x = direction.x * FOCAL_DISTANCE + position.x;
    end.y = direction.y * FOCAL_DISTANCE + position.y;
    end.z = FOCAL_DISTANCE * direction.z + position.z;

    points[1] = end;
    points[2] = end;

    float distance = 1.0f;
    World::Intersect(points[0], points[1], &points[2], &distance, WORLD_QUERY_M2_COLLISION | WORLD_QUERY_WMO_COLLISION | WORLD_QUERY_WMO_CAMERA | WORLD_QUERY_TERRAIN, nullptr);

    points[2].x -= direction.x * 0.27777779f;
    points[2].y -= direction.y * 0.27777779f;
    points[2].z -= 0.27777779f * direction.z;

    points[3].x = points[2].x;
    points[3].y = points[2].y;
    points[3].z = points[2].z - 7.1111112f;
    points[4] = points[3];

    distance = 1.0f;
    World::Intersect(points[2], points[3], &points[4], &distance, WORLD_QUERY_M2_COLLISION | WORLD_QUERY_WMO_COLLISION | WORLD_QUERY_WMO_CAMERA | WORLD_QUERY_TERRAIN, nullptr);

    C3Vector delta;
    delta.x = points[2].x - points[0].x;
    delta.y = points[2].y - points[0].y;
    delta.z = points[2].z - points[0].z;

    C2Vector horizontal(delta);
    float slope = (points[4].z - points[2].z + WAIST_HEIGHT) / CMath::sqrt_(horizontal.y * horizontal.y + horizontal.x * horizontal.x);

    float magnitude;
    float sign;

    if (slope >= 0.0f) {
        magnitude = slope;
        sign = -1.0f;
    } else {
        magnitude = -slope;
        sign = 1.0f;
    }

    uint32_t i = 10;

    do {
        i--;

        if (s_terrainTiltTable[i][0] <= magnitude) {
            float tilt = s_terrainTiltTable[i][1];

            if (tilt <= 0.0f) {
                this->m_terrainTilt = 0.0f;
            } else {
                tilt *= sign;
                this->m_terrainTilt = tilt < -0.34906584f ? -0.34906584f : (tilt >= 0.34906584f ? 0.34906584f : tilt);
            }

            return;
        }
    } while (i);

    this->m_terrainTilt = 0.0f;
}

// VERIFY: 59c41f1e manual
// OFFSET: 0x005FFC20
void CGCamera::ClampPitchToLimits(float delta) {
    float target = delta + this->m_smoothPitch.m_target;
    target = MIN_PITCH_ANGLE > target ? MIN_PITCH_ANGLE : (MAX_PITCH_ANGLE <= target ? MAX_PITCH_ANGLE : target);
    this->m_smoothPitch.m_target = target;

    float start = delta + this->m_smoothPitch.m_startValue;
    start = start < MIN_PITCH_ANGLE ? MIN_PITCH_ANGLE : (start < MAX_PITCH_ANGLE ? start : MAX_PITCH_ANGLE);
    this->m_smoothPitch.m_startValue = UnwrapAngleToward(target, start, -PI, PI);

    float pitch = this->m_pitch + delta;
    pitch = MIN_PITCH_ANGLE > pitch ? MIN_PITCH_ANGLE : (MAX_PITCH_ANGLE <= pitch ? MAX_PITCH_ANGLE : pitch);
    this->m_pitch = UnwrapAngleToward(target, pitch, -PI, PI);
}

// VERIFY: 9448842b manual
// OFFSET: 0x00601A70
void CGCamera::DecIgnoreFacing() {
    if (--this->m_ignoreFacingRefs != 0) {
        return;
    }

    float facing = 0.0f;
    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (target) {
        if (target->m_obj->m_type & TYPE_UNIT) {
            CGUnit_C* unit = static_cast<CGUnit_C*>(target);

            if (this->m_vehicleCamera && this->m_vehicleCamera->IsHierarchyChasingFacing()) {
                facing = this->GetChaseFacing(unit);
            } else if (this->m_state & STATE_FLAGS::STATE_FREE_LOOK_FACING) {
                facing = this->m_freeLookYaw;
            } else if (this->m_vehicleCamera) {
                facing = this->GetChaseFacing(unit);
            } else {
                facing = unit->GetRawFacing();
            }
        } else {
            facing = target->GetFacing();
        }
    }

    this->UpdateYaw(-facing);
}

// VERIFY: 7782f635 manual
// OFFSET: 0x00604E00
int32_t CGCamera::FinishLoadingTarget(CGObject_C* target) {
    CM2Model* model = target->GetObjectModel();

    if (model && !model->IsLoaded(0, 0)) {
        return 0;
    }

    this->m_state |= STATE_FLAGS::STATE_LOADED;
    this->m_targetHeightNear = 0.0f;
    this->m_targetHeightFar = 0.0f;
    this->m_targetHeightSwim = 0.0f;

    float scale = target->GetScale() * target->m_scaleModifier;
    float maxHeight;

    if ((target->m_obj->m_type & TYPE_UNIT) && model) {
        CGUnit_C* unit = static_cast<CGUnit_C*>(target);

        float mountScale = scale;

        if (unit->m_mountModel) {
            mountScale = scale * unit->m_mountScale;
        }

        CM2Model* worldModel = unit->m_worldModel;
        uint32_t attachment = MODEL_ATTACHMENT_ID::ATTACH_NONE;
        uint32_t sequence;

        switch (unit->GetClientStandState()) {
            case UNIT_SITTING:
                sequence = ANIM_SIT_GROUND;
                break;

            case UNIT_SLEEPING:
                sequence = ANIM_SLEEP;
                break;

            case UNIT_SITTINGCHAIRLOW:
                sequence = ANIM_SIT_CHAIR_LOW;
                break;

            case UNIT_SITTINGCHAIRMEDIUM:
                sequence = ANIM_SIT_CHAIR_MED;
                break;

            case UNIT_SITTINGCHAIRHIGH:
                sequence = ANIM_SIT_CHAIR_HIGH;
                break;

            case UNIT_DEAD:
                sequence = ANIM_DEAD;
                break;

            case UNIT_KNEEL:
                sequence = ANIM_KNEEL_LOOP;
                break;

            default:
                sequence = ANIM_STAND;
                break;
        }

        if (s_cvCameraHeightIgnoreStandState->m_intValue) {
            sequence = ANIM_STAND;
        }

        if (unit->m_mountModel) {
            sequence = ANIM_MOUNT;
            attachment = MODEL_ATTACHMENT_ID::ATTACH_SHIELD;
        }

        M2SequenceInfo standInfo;
        M2SequenceInfo sequenceInfo;
        standInfo.Clear();
        sequenceInfo.Clear();
        worldModel->GetSequenceInfo(ANIM_STAND, 0, standInfo);
        worldModel->GetSequenceInfo(sequence, 0, sequenceInfo);
        standInfo.m_bounds *= scale;
        sequenceInfo.m_bounds *= scale;

        float standOffset = standInfo.m_bounds.t.z - sequenceInfo.m_bounds.t.z;
        float height;

        if (worldModel->HasAttachment(MODEL_ATTACHMENT_ID::ATTACH_BREATH)) {
            C3Vector pivot = worldModel->GetAttachmentPivot(MODEL_ATTACHMENT_ID::ATTACH_BREATH);

            if (CGBarberShop::IsEnabled() && unit->IsActivePlayer()) {
                height = (pivot.z + 0.097222224f - standOffset) * scale;
            } else {
                height = (pivot.z + 0.097222224f) * scale;
            }
        } else {
            if (!(worldModel->m_shared->m_flags & CM2Shared::SHARED_FLAGS::FLAG_MODEL_LOADED)) {
                worldModel->WaitForLoad(nullptr);
            }

            CAaBox bounds = worldModel->m_shared->m_data->collisionBounds.m_extent;
            height = (bounds.t.z - bounds.b.z) * scale * 0.9f;
        }

        this->m_targetHeightNear += height;
        this->m_targetHeightFar += height;
        this->m_targetHeightSwim = height + this->m_targetHeightSwim;

        if (!worldModel->HasSequence(sequence)) {
            sequence = ANIM_STAND;
        }

        if (worldModel->HasSequence(ANIM_SWIM)) {
            M2SequenceInfo swimStandInfo;
            M2SequenceInfo swimInfo;
            swimStandInfo.Clear();
            swimInfo.Clear();
            worldModel->GetSequenceInfo(ANIM_STAND, 0, swimStandInfo);
            worldModel->GetSequenceInfo(ANIM_SWIM, 0, swimInfo);
            swimStandInfo.m_bounds *= scale;
            swimInfo.m_bounds *= scale;
            this->m_targetHeightSwim -= swimStandInfo.m_bounds.t.z - swimInfo.m_bounds.t.z;
        }

        this->m_targetHeightNear -= standOffset;

        if (sequence == ANIM_MOUNT) {
            this->m_targetHeightFar -= standOffset;
        }

        if (attachment != MODEL_ATTACHMENT_ID::ATTACH_NONE && model->HasAttachment(attachment)) {
            C3Vector pivot = model->GetAttachmentPivot(attachment);
            float mountHeight = pivot.z * mountScale;

            if ((unit->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI) && model->HasSequence(ANIM_FLY)) {
                M2SequenceInfo mountStandInfo;
                M2SequenceInfo mountInfo;
                mountStandInfo.Clear();
                mountInfo.Clear();
                model->GetSequenceInfo(ANIM_STAND, 0, mountStandInfo);
                model->GetSequenceInfo(ANIM_FLY, 0, mountInfo);
                mountStandInfo.m_bounds *= mountScale;
                mountInfo.m_bounds *= mountScale;
                mountHeight -= mountStandInfo.m_bounds.t.z - mountInfo.m_bounds.t.z;
            }

            this->m_targetHeightNear += mountHeight;
            this->m_targetHeightFar += mountHeight;
            this->m_targetHeightSwim = mountHeight + this->m_targetHeightSwim;
        }

        maxHeight = unit->GetMaxCameraHeight();

        if (maxHeight <= 0.0f) {
            maxHeight = 15.0f;
        }

        if (CGBarberShop::IsEnabled()) {
            maxHeight *= 1.2;
        }
    } else {
        float height;

        if ((target->m_obj->m_type & TYPE_DYNAMICOBJECT) && model) {
            CAaSphere sphere = model->GetBoundingSphere();

            if (sphere.r > 0.01f) {
                height = sphere.r * 0.99f * scale;
            } else {
                height = scale + scale;
            }
        } else {
            height = scale + scale;
        }

        this->m_targetHeightSwim = height;
        this->m_targetHeightFar = height;
        this->m_targetHeightNear = height;
        maxHeight = 15.0f;
    }

    this->m_targetHeightNear = this->m_targetHeightNear < 0.8333333f ? 0.8333333f : (this->m_targetHeightNear >= maxHeight ? maxHeight : this->m_targetHeightNear);
    this->m_targetHeightFar = this->m_targetHeightFar < 0.8333333f ? 0.8333333f : (this->m_targetHeightFar >= maxHeight ? maxHeight : this->m_targetHeightFar);
    this->m_targetHeightSwim = this->m_targetHeightSwim < 0.8333333f ? 0.8333333f : (this->m_targetHeightSwim >= maxHeight ? maxHeight : this->m_targetHeightSwim);

    this->UpdateTargetHeight(target, OsGetAsyncTimeMs());
    this->UpdateLiquidSurfaceStatus(target);

    return 1;
}

// VERIFY: ebd6bcc3 auto
// OFFSET: 0x006009E0
float CGCamera::GetChaseFacing(CGUnit_C* unit) const {
    if (this->m_vehicleCamera) {
        return this->m_vehicleCamera->m_facing;
    }

    return unit->m_smoothTarget.m_value;
}

// VERIFY: 92dc79b4 auto
// OFFSET: 0x00603090
C3Vector CGCamera::GetSafeWorldPos(CGObject_C* target) const {
    CVehicleCamera_C* vehicleCamera = this->m_vehicleCamera;

    if (vehicleCamera) {
        if (!(vehicleCamera->m_flags & CVehicleCamera_C::CAMERA_FLAGS::FLAG_SAFE_POSITION_VALID)) {
            vehicleCamera->ComputeSafeCurWorldPos();
        }

        return vehicleCamera->m_safeCurWorldPos;
    }

    return target->GetPosition();
}

// VERIFY: e4b8b4fb manual
// OFFSET: 0x006019B0
void CGCamera::IncIgnoreFacing() {
    if (this->m_ignoreFacingRefs++ != 0) {
        return;
    }

    float facing = 0.0f;
    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (target) {
        if (target->m_obj->m_type & TYPE_UNIT) {
            facing = this->GetChaseFacing(static_cast<CGUnit_C*>(target));
        } else {
            facing = target->GetFacing();
        }
    }

    this->UpdateYaw(facing);
}

// VERIFY: 7c4b102e auto
// OFFSET: 0x005FE510
void CGCamera::InitializeView() {
    for (uint32_t i = 0; i < MAX_CAMERA_VIEWS; i++) {
        for (uint32_t j = 0; j < NUM_CAMERA_VIEW_DATA; j++) {
            float value = s_cvCameraViewData[i][j]->m_floatValue;

            if (s_cameraViewAngular[j]) {
                value *= DEG_TO_RAD;
            }

            this->m_views[i].Component(j) = value;
        }
    }
}

// VERIFY: 39e54cfd manual
// OFFSET: 0x00604A70
void CGCamera::MakeRelativeTo(WOWGUID guid) {
    if (guid == this->m_relativeTo) {
        return;
    }

    if (this->m_relativeTo && this->m_ignoreFacingRefs > 0) {
        CGObject_C* transport = ClntObjMgrObjectPtr(this->m_relativeTo, TYPE_OBJECT, __FILE__, __LINE__);

        if (transport) {
            STORM_ASSERT(transport->IsTransport());

            float facing;

            if (transport->m_obj->m_type & TYPE_UNIT) {
                facing = static_cast<CGUnit_C*>(transport)->GetSmoothFacing();
            } else {
                facing = transport->GetFacing();
            }

            this->UpdateYaw(facing);
        }
    }

    this->m_relativeTo = guid;

    if (guid && this->m_ignoreFacingRefs > 0) {
        CGObject_C* transport = ClntObjMgrObjectPtr(guid, TYPE_OBJECT, __FILE__, __LINE__);
        STORM_ASSERT(transport);
        STORM_ASSERT(transport->IsTransport());
        float facing;

        if (transport->m_obj->m_type & TYPE_UNIT) {
            facing = static_cast<CGUnit_C*>(transport)->GetSmoothFacing();
        } else {
            facing = transport->GetFacing();
        }

        this->UpdateYaw(-facing);
    }

    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (target) {
        float yaw;
        float pitch;
        float roll;
        this->UpdateTargetFacing(target, yaw, pitch, roll);
    }
}

// VERIFY: 728f9ebd manual
// OFFSET: 0x00600B60
C33Matrix CGCamera::ParentToWorld() const {
    CGObject_C* parent = ClntObjMgrObjectPtr(this->m_relativeTo, TYPE_OBJECT, __FILE__, __LINE__);

    if (!parent) {
        C33Matrix identity;
        identity.a0 = 1.0f;
        identity.a1 = 0.0f;
        identity.a2 = 0.0f;
        identity.b0 = 0.0f;
        identity.b1 = 1.0f;
        identity.b2 = 0.0f;
        identity.c0 = 0.0f;
        identity.c1 = 0.0f;
        identity.c2 = 1.0f;
        return identity;
    }

    float facing;

    if (parent->m_obj->m_type & TYPE_UNIT) {
        CGObject_C* transport = ClntObjMgrObjectPtr(WOWGUID{ parent->GetTransportGUID() }, TYPE_OBJECT, __FILE__, __LINE__);
        facing = static_cast<CGUnit_C*>(parent)->m_smoothTarget.m_value;
        CVehicleCamera_C::ConvertSmoothFacingFromRawToWorld(facing, transport);
    } else {
        facing = parent->GetFacing();
    }

    return C33Matrix::Rotation(facing);
}

// VERIFY: fcfbed22 manual
// OFFSET: 0x00601B70
void CGCamera::PerformTerrainTilt(CGObject_C* target, uint32_t time, BOOL immediate) {
    if (!target || !(target->m_obj->m_type & TYPE_UNIT)) {
        return;
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(target);
    int32_t style = s_cvCameraSmoothStyle->m_intValue;
    int32_t state;

    if (unit->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI) {
        state = CAMERA_TERRAIN_TILT_STATE_TAXI;
    } else {
        uint32_t moveFlags = unit->m_movement->m_flags;

        if (moveFlags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) {
            state = CAMERA_TERRAIN_TILT_STATE_SWIM;
        } else if (moveFlags & MOVEMENTFLAG_FALLING) {
            state = CAMERA_TERRAIN_TILT_STATE_FALL;
        } else if (unit->IsJumping()) {
            state = CAMERA_TERRAIN_TILT_STATE_JUMP;
        } else if (this->m_state & STATE_FLAGS::STATE_TRACKING) {
            state = CAMERA_TERRAIN_TILT_STATE_TRACK;
        } else if (this->m_state & STATE_FLAGS::STATE_UNCONTROLLED) {
            state = CAMERA_TERRAIN_TILT_STATE_FEAR;
        } else if (moveFlags & MOVEMENTFLAG_MOVE_MASK) {
            state = CAMERA_TERRAIN_TILT_STATE_MOVE;
        } else if (moveFlags & MOVEMENTFLAG_STRAFE_MASK) {
            state = CAMERA_TERRAIN_TILT_STATE_STRAFE;
        } else {
            state = (moveFlags & MOVEMENTFLAG_TURN_MASK) ? CAMERA_TERRAIN_TILT_STATE_TURN : CAMERA_TERRAIN_TILT_STATE_IDLE;
        }
    }

    float delay = s_cvCameraTerrainTiltState[style][state][CAMERA_TERRAIN_TILT_PARAM_DELAY]->m_floatValue;
    float scale = s_cvCameraTerrainTiltState[style][state][CAMERA_TERRAIN_TILT_PARAM_FACTOR]->m_floatValue;
    float tilt = s_cvCameraTerrainTiltState[style][state][CAMERA_TERRAIN_TILT_PARAM_ABSORB]->m_floatValue * this->m_terrainTilt;

    if (scale < 0.0f) {
        tilt = this->m_groundTilt;
    } else if (immediate || fequal(scale, 0.0f)) {
        this->m_groundTilt = tilt;
    } else {
        if (this->SetDesiredGroundOffset(tilt, delay, scale, time)) {
            this->m_smoothGroundTilt.m_rate = fclamp(this->m_smoothGroundTilt.m_rate, scale * s_cvCameraTerrainTiltTimeMin->m_floatValue, s_cvCameraTerrainTiltTimeMax->m_floatValue * scale);
        }

        return;
    }

    this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_GROUND_TILT;
    this->m_smoothGroundTilt.m_target = tilt;
    this->m_smoothGroundTilt.m_startTimeMs = 0;
    this->m_smoothGroundTilt.m_rate = 0.0f;
}

// VERIFY: 3bb6ba68 manual
// OFFSET: 0x00604B90
void CGCamera::PickVehicleCamera() {
    CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    CGObject_C* target;

    if (!player || !(target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__)) || !(target->m_obj->m_type & TYPE_UNIT)) {
        this->m_vehicleCamera = nullptr;
        return;
    }

    CVehicleCamera_C* previous = this->m_vehicleCamera;
    this->m_vehicleCamera = player->m_vehicleCamera;

    if (!this->m_vehicleCamera || this->m_vehicleCamera->m_targetGuid != this->m_targetGUID) {
        this->m_vehicleCamera = static_cast<CGUnit_C*>(target)->m_vehicleCamera;
    }

    if (this->m_vehicleCamera) {
        this->MakeRelativeTo(WOWGUID{ this->m_vehicleCamera->GetRelativeTo() });
    }

    if (previous && previous != this->m_vehicleCamera) {
        previous->m_unit->OnVehicleCameraPossiblyUnneeded();
    }
}

// VERIFY: cfdf0028 manual
// OFFSET: 0x006030E0
int32_t CGCamera::SetDesiredFoVOffset(float offset, float delay, float scale, uint32_t time) {
    this->m_targetFov = UnwrapAngleToward(offset, this->m_targetFov, -PI, PI);

    if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_FOV) && fabsf(this->m_smoothFoV.m_target - offset) < 0.001f && fabsf(this->m_smoothFoV.m_param4 - delay) < 0.001f && fabsf(this->m_smoothFoV.m_param3 - scale) < 0.001f) {
        return 1;
    }

    if (fabsf(this->m_targetFov - offset) < 0.001f) {
        return 0;
    }

    this->m_smoothFoV.m_param4 = delay;
    this->m_smoothFoV.m_param3 = scale;

    float duration;

    if (this->m_state & STATE_FLAGS::STATE_TELESCOPE_TRANSITION_MASK) {
        duration = 0.5f;
    } else {
        duration = scale * (fabsf(offset - this->m_targetFov) / (s_cvCameraFoVSmoothSpeed->m_floatValue * DEG_TO_RAD));
    }

    return this->StartSmoothFoV(offset, duration, time - static_cast<int32_t>(delay * -1000.0f));
}

// VERIFY: efa747ec manual
// OFFSET: 0x00600FA0
int32_t CGCamera::SetDesiredGroundOffset(float offset, float delay, float scale, uint32_t time) {
    this->m_groundTilt = UnwrapAngleToward(offset, this->m_groundTilt, -PI, PI);

    if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_GROUND_TILT) && fabsf(this->m_smoothGroundTilt.m_target - offset) < 0.001f && fabsf(this->m_smoothGroundTilt.m_param4 - delay) < 0.001f && fabsf(this->m_smoothGroundTilt.m_param3 - scale) < 0.001f) {
        return 1;
    }

    if (fabsf(this->m_groundTilt - offset) < 0.001f) {
        return 0;
    }

    this->m_smoothGroundTilt.m_param4 = delay;
    this->m_smoothGroundTilt.m_param3 = scale;

    float duration = scale * (fabsf(offset - this->m_groundTilt) / (s_cvCameraGroundSmoothSpeed->m_floatValue * DEG_TO_RAD));

    return this->StartSmoothGroundTilt(offset, duration, time - static_cast<int32_t>(delay * -1000.0f));
}

// VERIFY: 74aed777 manual
// OFFSET: 0x00601FF0
void CGCamera::SetModeFreeLook() {
    if (this->m_state & STATE_FLAGS::STATE_FREE_LOOK) {
        return;
    }

    this->m_state |= STATE_FLAGS::STATE_FREE_LOOK;
    SysMsgAdd("Camera FREELOOK", SYSMSG_INFO);
    this->IncIgnoreFacing();

    if (this->m_groundTiltRefs++ == 0) {
        this->ClampPitchToLimits(this->m_groundTilt);
    }

    this->m_state &= ~(STATE_FLAGS::STATE_FREE_LOOK_FACING | STATE_FLAGS::STATE_SMOOTH_YAW | STATE_FLAGS::STATE_SMOOTH_PITCH | STATE_FLAGS::STATE_SMOOTH_TARGET_OFFSET);
    this->m_flags &= ~FLAGS::FLAG_PRESERVE_FREE_LOOK_FACING;

    this->m_smoothPitch.m_target = this->m_pitch;
    this->m_smoothPitch.m_startTimeMs = 0;
    this->m_smoothPitch.m_rate = 0.0f;

    this->m_smoothTargetOffset.m_startTimeMs = 0;
    this->m_smoothTargetOffset.m_target = this->m_targetOffset;
    this->m_smoothTargetOffset.m_rate = 0.0f;

    this->m_smoothYaw.m_startTimeMs = 0;
    this->m_smoothYaw.m_target = this->m_yaw;
    this->m_smoothYaw.m_rate = 0.0f;
}

// VERIFY: 02e820ff manual
// OFFSET: 0x00601F70
void CGCamera::SetModeNormal() {
    if (!(this->m_state & STATE_FLAGS::STATE_FREE_LOOK) || (this->m_flags & FLAGS::FLAG_TARGET_FREE_LOOK)) {
        return;
    }

    this->m_state &= ~STATE_FLAGS::STATE_FREE_LOOK;

    if (this->m_vehicleCamera && (this->m_vehicleCamera->m_flags & CVehicleCamera_C::CAMERA_FLAGS::FLAG_FACING_INTERPOLATION)) {
        this->m_state &= ~STATE_FLAGS::STATE_FREE_LOOK_FACING;
    }

    this->DecIgnoreFacing();

    if (--this->m_groundTiltRefs == 0) {
        this->ClampPitchToLimits(-this->m_groundTilt);
    }

    SysMsgAdd("Camera NORMAL", SYSMSG_INFO);
    this->m_state &= ~STATE_FLAGS::STATE_FREE_LOOK_FACING;
}

// VERIFY: 62256cd1 manual
// OFFSET: 0x00606570
int32_t CGCamera::SetModelCamera(const char* fileName, const C3Vector* position, float facing, void (*callback)(CM2Model* model, uint32_t boneId, uint32_t sequenceId, int32_t interrupted, uint32_t time, uint64_t param), uint64_t param) {
    if (this->m_model) {
        this->m_state &= ~STATE_FLAGS::STATE_LOADED;

        if (this->m_modelCameraHandle) {
            HandleClose(reinterpret_cast<HOBJECT>(this->m_modelCameraHandle));
            this->m_modelCameraHandle = nullptr;
        }

        this->m_model->Release();
        this->m_model = nullptr;
    }

    CStatus status;
    this->m_model = this->GetScene()->CreateModel(fileName, 0);
    SysMsgAdd(&status);

    if (!this->m_model) {
        return 0;
    }

    this->m_model->SetSequenceCallback(callback, param);
    this->m_modelMatrix.c2 = 1.0f;
    this->m_modelMatrix.b1 = 1.0f;
    this->m_modelMatrix.a0 = 1.0f;
    this->m_modelMatrix.d2 = 0.0f;
    this->m_modelMatrix.d1 = 0.0f;
    this->m_modelMatrix.d0 = 0.0f;
    this->m_modelMatrix.c1 = 0.0f;
    this->m_modelMatrix.c0 = 0.0f;
    this->m_modelMatrix.b2 = 0.0f;
    this->m_modelMatrix.b0 = 0.0f;
    this->m_modelMatrix.a2 = 0.0f;
    this->m_modelMatrix.a1 = 0.0f;
    this->m_modelMatrix.d0 = position->x;
    this->m_modelMatrix.d1 = position->y;
    this->m_modelMatrix.d2 = position->z;
    this->m_modelMatrix.RotateAroundZ(facing);
    CM2Model* model = this->m_model;
    model->SetWorldTransform(C44Matrix(this->m_modelMatrix));

    if (!this->m_model->IsLoaded(1, 0)) {
        this->m_state &= ~STATE_FLAGS::STATE_LOADED;
        return 1;
    }

    if (!this->FinishLoadingModel()) {
        return 0;
    }

    return 1;
}

// VERIFY: 13e871f6 manual
// OFFSET: 0x006066E0
void CGCamera::SetTarget(CGObject_C* target, int32_t freeLook) {
    if (this->m_state & STATE_FLAGS::STATE_INITIALIZED) {
        CGWorldFrame::GetActive()->SetPlayerFadeCameraValue(0xFF);
    }

    WOWGUID previous = this->m_targetGUID;
    int32_t newTarget = target && target->m_obj->m_guid != this->m_targetGUID;
    int32_t moved = 0;

    if (target) {
        C3Vector position = this->GetSafeWorldPos(target);
        moved = this->m_targetPosition.x != position.x || this->m_targetPosition.y != position.y || this->m_targetPosition.z != position.z;
    }

    int32_t immediate = !(this->m_state & STATE_FLAGS::STATE_INITIALIZED) || newTarget;

    if (!(this->m_state & STATE_FLAGS::STATE_INITIALIZED) || newTarget || moved) {
        uint32_t time = OsGetAsyncTimeMs();
        this->CalcTerrainTilt(target, time);
        this->PerformTerrainTilt(target, time, immediate);
    }

    float drunkness = 0.0f;

    if (target && (target->m_obj->m_type & TYPE_PLAYER)) {
        drunkness = static_cast<CGPlayer_C*>(target)->GetDrunknessTurnValue();
    }

    this->UpdateInebriation(drunkness, immediate);
    this->unused_01D0 = 0.0f;

    if (target) {
        this->m_targetGUID = target->m_obj->m_guid;

        if (target->m_obj->m_type & TYPE_UNIT) {
            this->m_targetFacing = target->GetRawFacing();
            WOWGUID relativeTo = WOWGUID{ static_cast<CGUnit_C*>(target)->GetCameraRelativeTo() };

            if (ClntObjMgrObjectPtr(relativeTo, TYPE_OBJECT, __FILE__, __LINE__)) {
                this->MakeRelativeTo(relativeTo);
            } else {
                this->MakeRelativeTo(WOWGUID());
            }
        } else {
            this->m_targetFacing = target->GetFacing();
            this->m_relativeTo = WOWGUID();
        }

        if (freeLook) {
            this->m_flags |= FLAGS::FLAG_TARGET_FREE_LOOK;
            this->SetModeFreeLook();
        } else if (this->m_flags & FLAGS::FLAG_TARGET_FREE_LOOK) {
            this->m_flags &= ~FLAGS::FLAG_TARGET_FREE_LOOK;
            this->SetModeNormal();
        }

        this->m_guid0090 = WOWGUID();

        if (!this->FinishLoadingTarget(target)) {
            this->m_state &= ~STATE_FLAGS::STATE_LOADED;
        }
    } else {
        this->m_targetGUID = WOWGUID();
        this->m_relativeTo = WOWGUID();
        this->m_cameraShakeList.Clear();
        this->m_flags &= ~FLAGS::FLAG_TARGET_FREE_LOOK;
    }

    this->m_state &= ~STATE_FLAGS::STATE_MOUNT_HEIGHT_INITIALIZED;

    if (!previous) {
        this->PickVehicleCamera();
    }
}

// VERIFY: 465238a4 auto
// OFFSET: 0x005FE880
void CGCamera::SetupWorldProjection(const CRect& projectionRect) {
    this->SetGxProjectionAndView(projectionRect);
}

// VERIFY: 9dd566d0 manual
// OFFSET: 0x00601550
int32_t CGCamera::SmoothSetFlyingMountHeight(float height, float delay, float scale, uint32_t time) {
    if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_FLYING_HEIGHT) && fabsf(this->m_smoothFlyingHeight.m_target - height) < 0.001f && fabsf(this->m_smoothFlyingHeight.m_param4 - delay) < 0.001f && fabsf(this->m_smoothFlyingHeight.m_param3 - scale) < 0.001f) {
        return 1;
    }

    if (fabsf(this->m_flyingMountHeight - height) < 0.001f) {
        return 0;
    }

    this->m_smoothFlyingHeight.m_param4 = delay;
    this->m_smoothFlyingHeight.m_param3 = scale;

    float duration = fabsf(height - this->m_flyingMountHeight) / s_cvCameraFlyingMountHeightSmoothSpeed->m_floatValue * scale;

    return this->StartSmoothFlyingMountHeight(height, duration, time - static_cast<int32_t>(delay * -1000.0f));
}

// VERIFY: d9ad0d06 manual
// OFFSET: 0x00603230
int32_t CGCamera::SmoothSetHeight(float height, float delay, float scale, uint32_t time) {
    if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_HEIGHT) && fabsf(this->m_smoothHeight.m_target - height) < 0.001f && fabsf(this->m_smoothHeight.m_param4 - delay) < 0.001f && fabsf(this->m_smoothHeight.m_param3 - scale) < 0.001f) {
        return 1;
    }

    if (fabsf(this->m_height - height) < 0.001f) {
        return 0;
    }

    this->m_smoothHeight.m_param4 = delay;
    this->m_smoothHeight.m_param3 = scale;

    float duration = fabsf(height - this->m_height) / s_cvCameraHeightSmoothSpeed->m_floatValue * scale;

    return this->StartSmoothHeight(height, duration, time - static_cast<int32_t>(delay * -1000.0f));
}

// VERIFY: 28d96c09 auto
// OFFSET: 0x005FF5A0
float CGCamera::SmoothTargetFacing(float facing, int32_t moved) {
    if (!s_cameraSmooth->m_intValue || !moved) {
        return facing;
    }

    float delta = facing - this->m_targetFacing;

    if (delta > PI) {
        delta -= TWO_PI;
    } else if (delta < -PI) {
        delta += TWO_PI;
    }

    float magnitude = fabsf(delta);
    float step;

    if (magnitude > MAX_DELTA) {
        step = delta < 0.0f ? -MAX_DELTA : MAX_DELTA;
    } else if (magnitude > ROTATION_SPEED) {
        step = delta < 0.0f ? -ROTATION_SPEED : ROTATION_SPEED;
    } else {
        return facing;
    }

    return WrapAngle0To2Pi(step + this->m_targetFacing);
}

// VERIFY: d70414b5 auto
// OFFSET: 0x005FEBF0
int32_t CGCamera::StartSmoothFlyingMountHeight(float height, float rate, uint32_t startTime) {
    if (fabsf(this->m_flyingMountHeight - height) < 0.001f) {
        return 0;
    }

    this->m_state |= STATE_FLAGS::STATE_SMOOTH_FLYING_HEIGHT;
    this->m_smoothFlyingHeight.m_startValue = this->m_flyingMountHeight;
    this->m_smoothFlyingHeight.m_startTimeMs = startTime;
    this->m_smoothFlyingHeight.m_target = height;
    this->m_smoothFlyingHeight.m_rate = rate;

    return 1;
}

// VERIFY: 18e5c001 auto
// OFFSET: 0x00600F00
int32_t CGCamera::StartSmoothFoV(float offset, float rate, uint32_t startTime) {
    this->m_targetFov = UnwrapAngleToward(offset, this->m_targetFov, -PI, PI);

    if (fabsf(this->m_targetFov - offset) < 0.001f && !(this->m_state & STATE_FLAGS::STATE_TELESCOPE_TRANSITION_MASK)) {
        return 0;
    }

    this->m_state |= STATE_FLAGS::STATE_SMOOTH_FOV;
    this->m_smoothFoV.m_startValue = this->m_targetFov;
    this->m_smoothFoV.m_startTimeMs = startTime;
    this->m_smoothFoV.m_target = offset;
    this->m_smoothFoV.m_rate = rate;

    return 1;
}

// VERIFY: 443312a1 auto
// OFFSET: 0x005FE9B0
int32_t CGCamera::StartSmoothGroundTilt(float offset, float rate, uint32_t startTime) {
    this->m_groundTilt = UnwrapAngleToward(offset, this->m_groundTilt, -PI, PI);

    if (fabsf(this->m_groundTilt - offset) < 0.001f) {
        return 0;
    }

    this->m_state |= STATE_FLAGS::STATE_SMOOTH_GROUND_TILT;
    this->m_smoothGroundTilt.m_startValue = this->m_groundTilt;
    this->m_smoothGroundTilt.m_startTimeMs = startTime;
    this->m_smoothGroundTilt.m_target = offset;
    this->m_smoothGroundTilt.m_rate = rate;

    return 1;
}

// VERIFY: b02bcfd3 auto
// OFFSET: 0x006010E0
int32_t CGCamera::StartSmoothHeight(float height, float rate, uint32_t startTime) {
    if (fabsf(this->m_height - height) < 0.001f) {
        return 0;
    }

    this->m_state |= STATE_FLAGS::STATE_SMOOTH_HEIGHT;
    this->m_smoothHeight.m_startValue = this->m_height;
    this->m_smoothHeight.m_startTimeMs = startTime;
    this->m_smoothHeight.m_target = height;
    this->m_smoothHeight.m_rate = rate;

    if (!(this->m_state & STATE_FLAGS::STATE_HEIGHT_INITIALIZED)) {
        this->m_height = height;
        this->m_smoothHeight.m_target = height;
        this->m_state = (this->m_state & ~STATE_FLAGS::STATE_SMOOTH_HEIGHT) | STATE_FLAGS::STATE_HEIGHT_INITIALIZED;
        this->m_smoothHeight.m_rate = 0.0f;
        this->m_smoothHeight.m_startTimeMs = 0;
    }

    return 1;
}

// VERIFY: e32ed6b7 auto
// OFFSET: 0x00604940
int32_t CGCamera::UpdateInebriation(float drunkness, BOOL immediate) {
    if (this->m_state & STATE_FLAGS::STATE_TELESCOPE_TRANSITION_MASK) {
        return 0;
    }

    float offset = drunkness * 1.5533429f;

    if (immediate) {
        bool changed = fnotequal(this->m_targetFov, offset);
        this->m_targetFov = offset;
        return changed;
    }

    return this->SetDesiredFoVOffset(offset, 0.0f, 1.0f, OsGetAsyncTimeMs());
}

// VERIFY: 6c4cbefa manual
// OFFSET: 0x006049C0
float CGCamera::UpdateLiquidSurfaceStatus(CGObject_C* target) {
    this->m_state &= ~STATE_FLAGS::STATE_LIQUID_MASK;

    int32_t liquidType;
    float height;
    int32_t liquidFlags;

    if (!target || !World::QueryObjectLiquid(target->m_worldObject, &liquidType, &height, &liquidFlags)) {
        return 0.0f;
    }

    float depth = height - this->GetSafeWorldPos(target).z;
    float targetHeight;

    if (target->m_obj->m_type & TYPE_UNIT) {
        targetHeight = static_cast<CGUnit_C*>(target)->m_movementData.m_collisionHeight;
    } else {
        targetHeight = target->m_height * target->m_scale;
    }

    if (targetHeight - 0.22222222f < depth) {
        this->m_state |= STATE_FLAGS::STATE_LIQUID_SUBMERGED;
    } else {
        this->m_state |= STATE_FLAGS::STATE_LIQUID_SURFACED;
    }

    return depth;
}

// VERIFY: 3ef07327 manual
// OFFSET: 0x00604490
void CGCamera::UpdateTargetFacing(CGObject_C* target, float& yaw, float& pitch, float& roll) {
    yaw = this->m_yaw;
    pitch = this->m_pitch;
    roll = this->m_roll;

    if (!target) {
        return;
    }

    C3Vector position = this->GetSafeWorldPos(target);
    bool moved = this->m_targetPosition.x != position.x || this->m_targetPosition.y != position.y || this->m_targetPosition.z != position.z;
    float facing;

    if (target->m_obj->m_type & TYPE_UNIT) {
        CGUnit_C* unit = static_cast<CGUnit_C*>(target);
        unit->UpdateSmoothFacing(nullptr);
        facing = this->GetChaseFacing(unit);

        if (unit->m_obj->m_guid != CGUnit_C::s_activeMover && !this->m_vehicleCamera) {
            facing = this->SmoothTargetFacing(facing, moved);
        }
    } else {
        facing = target->GetFacing();
    }

    this->m_targetFacing = facing;
    yaw = this->m_yawOffset + yaw;

    if (this->m_ignoreFacingRefs <= 0) {
        yaw = facing + yaw;
    }

    if (this->m_groundTiltRefs <= 0) {
        pitch = this->m_groundTilt + pitch;
    }

    yaw = CMath::normalizeangle0to2pi_(yaw);
    pitch = MIN_PITCH_ANGLE > pitch ? MIN_PITCH_ANGLE : (MAX_PITCH_ANGLE <= pitch ? MAX_PITCH_ANGLE : pitch);

    this->SetFacing(yaw, pitch, roll);
}

// VERIFY: 9718580e manual
// OFFSET: 0x00604640
void CGCamera::UpdateTargetHeight(CGObject_C* target, uint32_t time) {
    float scale = 1.0f;

    if (static_cast<int32_t>(this->m_heightChangedTimeMs) > 0) {
        if (OsGetAsyncTimeMs() - this->m_heightChangedTimeMs > 2999) {
            this->m_heightChangedTimeMs = 0;
        } else {
            scale = 0.5f;
        }
    }

    if (target && (target->m_obj->m_type & TYPE_UNIT) && (static_cast<CGUnit_C*>(target)->m_movement->m_flags & MOVEMENTFLAG_SWIMMING)) {
        this->SmoothSetHeight(this->m_targetHeightSwim + s_targetHeightOffset, 0.0f, scale, time);
    } else if (this->m_smoothDistance.m_target >= 1.8315002f || CGBarberShop::IsEnabled()) {
        this->SmoothSetHeight(this->m_targetHeightFar + s_targetHeightOffset, 0.0f, scale, time);

        if (target && (target->m_obj->m_type & TYPE_UNIT) && static_cast<CGUnit_C*>(target)->GetCanFly()) {
            this->SmoothSetFlyingMountHeight(this->m_mountHeight + s_targetHeightOffset, 0.0f, scale, time);
        } else {
            this->SmoothSetFlyingMountHeight(s_targetHeightOffset, 0.0f, scale, time);
        }
    } else {
        this->SmoothSetHeight(this->m_targetHeightNear + s_targetHeightOffset, 0.0f, scale, time);
        this->SmoothSetFlyingMountHeight(s_targetHeightOffset, 0.0f, 1.0f, time);
    }
}

// VERIFY: edc6c43f auto
// OFFSET: 0x005FE5F0
void CGCamera::UpdateYaw(float delta) {
    this->m_smoothYaw.m_target = CMath::normalizeangle0to2pi_(delta + this->m_smoothYaw.m_target);
    this->m_smoothYaw.m_startValue = UnwrapAngleToward(this->m_smoothYaw.m_target, CMath::normalizeangle0to2pi_(delta + this->m_smoothYaw.m_startValue), -PI, PI);
    this->m_yaw = UnwrapAngleToward(this->m_smoothYaw.m_target, CMath::normalizeangle0to2pi_(this->m_yaw + delta), -PI, PI);
}

// VERIFY: 3e57388a auto
// OFFSET: 0x005FE400
int32_t CGCamera::CCommand_PitchLimit(const char* command, const char* arguments) {
    MAX_PITCH_ANGLE = SStrToFloat(arguments) * DEG_TO_RAD;
    MIN_PITCH_ANGLE = SStrToFloat(arguments) * -DEG_TO_RAD;
    return 1;
}

// VERIFY: 4129fc26 auto
// OFFSET: 0x005FEC50
uint32_t CGCamera::GetCollisionQueryFlags() {
    return s_cameraWaterCollision->m_intValue ? (WORLD_QUERY_COLLISION_MASK | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_WMO_CAMERA | WORLD_QUERY_LIQUID) : (WORLD_QUERY_COLLISION_MASK | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_WMO_CAMERA);
}

// VERIFY: cf6cb77a auto
// OFFSET: 0x005FE570
float CGCamera::GetDefaultZoomMaxDistance() {
    return MAX_CAMERA_DIST;
}

// VERIFY: cfc63e8a manual
// OFFSET: 0x00606330
void CGCamera::AddShake(const C3Vector& position, CGCameraShakeType type, CGCameraDir dir, float amplitude, float frequency, float duration, float timeOffset, float damping) {
    CameraShake* shake = this->m_cameraShakeList.NewNode(TSLIST_LINK_BEFORE, 0, 0);

    if (shake) {
        shake->m_amplitude = amplitude;
        shake->m_type = type;
        shake->m_frequency = frequency;
        shake->m_dir = dir;
        shake->m_duration = duration;
        shake->m_timeOffset = timeOffset;
        shake->m_damping = damping;
        shake->m_startTime = OsGetAsyncTimeMs();
        shake->m_position = position;
    }
}

// VERIFY: 11191f2c manual
// OFFSET: 0x00600030
void CGCamera::BeginBobbingSmooth() {
    STORM_ASSERT(IsBobbing());
    this->m_state &= ~STATE_FLAGS::STATE_BOBBING;
    this->m_bobDuration = fabsf((&this->m_bobOffset.x)[this->m_bobOffset.MajorAxis()]) / s_cvCameraBobbingSmoothSpeed->m_floatValue;
    this->m_bobStart = this->m_bobOffset;
    this->m_bobTime = OsGetAsyncTimeMs();
}

// VERIFY: 14bc36d9 manual
// OFFSET: 0x00600530
void CGCamera::CameraTeleported(float facing) {
    if (!(this->m_state & STATE_FLAGS::STATE_FREE_LOOK)) {
        return;
    }

    float current = 0.0f;
    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (target) {
        current = target->GetFacing();
    }

    this->UpdateYaw(facing - current);
}

// VERIFY: fd583d08 manual
// OFFSET: 0x005FFDE0
uint32_t CGCamera::CanSmoothTargetFacing(CGObject_C* target) {
    if (!target || !(target->m_obj->m_type & TYPE_UNIT) || !s_cvCameraPivot->m_intValue) {
        return 0;
    }

    uint32_t moveFlags = static_cast<CGUnit_C*>(target)->m_movement->m_flags;

    if (moveFlags & MOVEMENTFLAG_HORIZONTAL_MOVE_MASK) {
        return 0;
    }

    if (this->m_pitch > 0.0f) {
        return 0;
    }

    if (this->m_state & STATE_FLAGS::STATE_TELESCOPE) {
        return 0;
    }

    if (moveFlags & MOVEMENTFLAG_FLYING) {
        return this->m_state & STATE_FLAGS::STATE_DISTANCE_COLLISION;
    }

    return this->m_state & STATE_FLAGS::STATE_COLLISION_MASK;
}

// VERIFY: 1d04ff0c auto
// OFFSET: 0x005FEEE0
void CGCamera::CancelSmoothPitch() {
    this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_PITCH;
    this->m_smoothPitch.m_target = this->m_pitch;
    this->m_smoothPitch.m_startTimeMs = 0;
    this->m_smoothPitch.m_rate = 0.0f;
}

// VERIFY: 25517997 auto
// OFFSET: 0x005FEF10
void CGCamera::CancelSmoothTargetOffset() {
    this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_TARGET_OFFSET;
    this->m_smoothTargetOffset.m_target = this->m_targetOffset;
    this->m_smoothTargetOffset.m_startTimeMs = 0;
    this->m_smoothTargetOffset.m_rate = 0.0f;
}

// VERIFY: 8a18d3c9 auto
// OFFSET: 0x005FEF40
void CGCamera::CancelSmoothYaw() {
    this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_YAW;
    this->m_smoothYaw.m_target = this->m_yaw;
    this->m_smoothYaw.m_startTimeMs = 0;
    this->m_smoothYaw.m_rate = 0.0f;
}

// VERIFY: fb086d48 auto
// OFFSET: 0x005FE7B0
void CGCamera::CheckUnderwater() {
    float depth;
    int32_t underwater = World::SceneCamLiquidStatus(&depth);
    SI2::SetUnderwaterStatus(underwater);

    if (!(this->m_state & STATE_FLAGS::STATE_UNDERWATER_INITIALIZED) || this->m_underwater != underwater) {
        this->m_state |= STATE_FLAGS::STATE_UNDERWATER_INITIALIZED;
        this->m_underwater = underwater;
    }
}

// VERIFY: 7eba4da4 auto
// OFFSET: 0x005FF530
void CGCamera::ClampPitchAndNormalize() {
    this->m_pitch = MIN_PITCH_ANGLE > this->m_pitch ? MIN_PITCH_ANGLE : (MAX_PITCH_ANGLE <= this->m_pitch ? MAX_PITCH_ANGLE : this->m_pitch);
    this->m_yaw = CMath::normalizeangle0to2pi_(this->m_yaw);
    this->m_yawOffset = CMath::normalizeangle0to2pi_(this->m_yawOffset);
}

// VERIFY: fcc0db6a auto
// OFFSET: 0x005FE360
void CGCamera::ClearModelCamera() {
    if (!this->m_model) {
        return;
    }

    this->m_state &= ~STATE_FLAGS::STATE_LOADED;

    if (this->m_modelCameraHandle) {
        HandleClose(reinterpret_cast<HOBJECT>(this->m_modelCameraHandle));
        this->m_modelCameraHandle = nullptr;
    }

    this->m_model->Release();
    this->m_model = nullptr;
}

// VERIFY: 07a00ca2 auto
// OFFSET: 0x005FE940
void CGCamera::ClearVehicleExitZoomDistance() {
    this->m_flags &= ~FLAGS::FLAG_VEHICLE_EXIT_ZOOM;
}

// VERIFY: cbb0bca4 auto
// OFFSET: 0x005FE4E0
void CGCamera::CreateViewFromCamera(uint32_t view) {
    this->SaveViewToCVars(view, this->m_smoothDistance.m_target, this->m_smoothPitch.m_target, this->m_smoothYaw.m_target);
}

// VERIFY: 6166086b auto
// OFFSET: 0x00604850
void CGCamera::DisableFreeLook(BOOL keepSmoothing) {
    this->SetModeNormal();

    if (keepSmoothing) {
        this->m_state |= STATE_FLAGS::STATE_FREE_LOOK_DISABLED;
    } else {
        this->m_state &= ~STATE_FLAGS::STATE_FREE_LOOK_DISABLED;
    }

    this->m_smoothPitch.m_target = this->m_pitch;
    this->m_smoothYaw.m_target = this->m_yaw;
    this->m_smoothTargetOffset.m_target = this->m_targetOffset;
}

// VERIFY: 18ff5acf manual
// OFFSET: 0x006047E0
void CGCamera::EnableFreeLook() {
    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (target && (target->m_obj->m_type & TYPE_PLAYER) && (static_cast<CGPlayer_C*>(target)->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI) && (static_cast<CGPlayer_C*>(target)->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_TAXI_BENCHMARK)) {
        return;
    }

    this->SetModeFreeLook();
}

// VERIFY: 83cdf005 manual
// OFFSET: 0x00601D60
C3Vector CGCamera::GetCameraPosition(const C3Vector& target, float distance, const C3Vector& offset) {
    C3Vector position = target;
    C3Vector forward = this->Forward();
    this->RotateOffsetByRoll(forward);

    position.x -= forward.x * distance;
    position.y -= forward.y * distance;
    position.z -= forward.z * distance;

    if (distance > 0.0f && fabsf(this->m_flyingMountHeight) >= 2.3841858e-7f) {
        float scale = this->m_collideExtent * this->m_flyingMountHeight * distance;
        float maxDistance = this->m_distance >= this->m_smoothDistance.m_target ? this->m_distance : this->m_smoothDistance.m_target;

        if (maxDistance > 0.0f) {
            scale /= maxDistance;
            C3Vector up = this->Up();
            position.x = up.x * scale + position.x;
            position.y = up.y * scale + position.y;
            position.z = up.z * scale + position.z;
        }
    }

    position.x = position.x + offset.x;
    position.y = offset.y + position.y;
    position.z = offset.z + position.z;

    return position;
}

// VERIFY: 94f5ae4c auto
// OFFSET: 0x005FE310
BOOL CGCamera::HasModelCamera() {
    return this->m_modelCameraHandle != nullptr;
}

// VERIFY: 0bbc9b0f manual
// OFFSET: 0x005FFE50
BOOL CGCamera::HasTargetOffset() {
    if (fabsf(this->m_bobOffset.z + this->m_bobOffset.y + this->m_bobOffset.x) < 0.001f) {
        return 0;
    }

    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);
    return this->IsBobbingAllowed(target) == 0;
}

// VERIFY: 2f9adb7e manual
// OFFSET: 0x005FFD20
uint32_t CGCamera::IsBobbingAllowed(CGObject_C* target) {
    if (this->m_distance > 0.16666667f) {
        return 0;
    }

    if (!target || !(target->m_obj->m_type & TYPE_UNIT)) {
        return 0;
    }

    uint32_t state = this->m_state;

    if ((state & STATE_FLAGS::STATE_TELESCOPE) || !s_cvCameraBobbing->m_intValue) {
        return 0;
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(target);
    uint32_t moveFlags = unit->m_movement->m_flags;

    if ((moveFlags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) || (moveFlags & MOVEMENTFLAG_FALLING)) {
        return 0;
    }

    if (unit->IsJumping() || unit->m_mountModel || (unit->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI)) {
        return 0;
    }

    return state & STATE_FLAGS::STATE_BOBBING;
}

// VERIFY: a444f5b9 manual
// OFFSET: 0x005FFF40
BOOL CGCamera::IsCustomViewSmoothingActive() {
    return !(this->m_state & STATE_FLAGS::STATE_FREE_LOOK_DISABLED) && (s_cvCameraCustomViewSmoothing->m_intValue || this->IsViewDefault(this->m_viewIndex)) && !(this->m_state & STATE_FLAGS::STATE_TELESCOPE_ENTERING);
}

// VERIFY: 5125ed06 auto
// OFFSET: 0x005FE3A0
BOOL CGCamera::IsFirstPersonView() {
    return this->m_distance < 1.8315002f;
}

// VERIFY: 00e1843f manual
// OFFSET: 0x005FF8E0
BOOL CGCamera::IsViewDefault(uint32_t view) {
    for (uint32_t i = 0; i < 3; i++) {
        float value = SStrToFloat(s_cameraViewDefaults[view].m_values[i]);

        if (s_cameraViewAngular[i]) {
            value *= DEG_TO_RAD;
        }

        if (!(fabsf(this->m_views[view].Component(i) - value) < 0.001f)) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: 91dbc19d auto
// OFFSET: 0x005FF3E0
void CGCamera::LoadCameraSettings() {
    float distance = s_cvCameraSavedDistance->m_floatValue;
    distance = MIN_CAMERA_DIST > distance ? MIN_CAMERA_DIST : (MAX_CAMERA_DIST <= distance ? MAX_CAMERA_DIST : distance);
    this->m_distance = distance;
    this->m_smoothDistance.m_target = distance;

    float pitch = s_cvCameraSavedPitch->m_floatValue * DEG_TO_RAD;
    this->m_pitch = pitch;
    this->m_smoothPitch.m_target = pitch;
}

// VERIFY: 76663636 auto
// OFFSET: 0x00604C70
void CGCamera::OnVehicleCameraDestroyed() {
    this->m_vehicleCamera = nullptr;
    this->PickVehicleCamera();
}

// VERIFY: a21be849 auto
// OFFSET: 0x005FE320
void CGCamera::ResetModelCamera() {
    this->m_someTime = OsGetAsyncTimeMs();
    this->GetScene()->SetTime(0);
    this->m_model->SetBoneSequence(M2_KEY_BONE_NONE, ANIM_STAND, M2_RANDOM_VARIATION, 0, 1.0f, 0, 1);
}

// VERIFY: 24591d4d auto
// OFFSET: 0x00600730
void CGCamera::RotateOffsetByRoll(C3Vector& offset) {
    if (0.0f != this->m_vehicleYawOffset) {
        C44Matrix rotation;
        rotation.RotateAroundZ(this->m_vehicleYawOffset);
        offset *= rotation;
    }
}

// VERIFY: 0adeaf5d auto
// OFFSET: 0x005FF320
void CGCamera::SaveCameraSettings() {
    char buffer[32];
    float distance;

    if (this->m_state & STATE_FLAGS::STATE_TELESCOPE) {
        distance = this->m_preTelescopeDistance;
    } else if (this->m_flags & FLAGS::FLAG_VEHICLE_EXIT_ZOOM) {
        distance = this->m_vehicleExitZoomDistance;
    } else {
        distance = this->m_smoothDistance.m_target;
    }

    SStrPrintf(buffer, sizeof(buffer), "%f", distance);

    if (this->m_vehicleZoomEnabled) {
        s_cvCameraSavedVehicleDistance->Set(buffer, true, false, false, true);
    } else {
        s_cvCameraSavedDistance->Set(buffer, true, false, false, true);
    }

    SStrPrintf(buffer, sizeof(buffer), "%f", this->m_smoothPitch.m_target * RAD_TO_DEG);
    s_cvCameraSavedPitch->Set(buffer, true, false, false, true);
}

// VERIFY: 1d053571 manual
// OFFSET: 0x005FE440
void CGCamera::SaveViewToCVars(uint32_t view, float distance, float pitch, float yaw) {
    char buffer[40];

    this->m_views[view].m_distance = distance;
    this->m_views[view].m_pitch = pitch;
    this->m_views[view].m_yaw = yaw;

    for (uint32_t i = 0; i < NUM_CAMERA_VIEW_DATA; i++) {
        float value = this->m_views[view].Component(i);

        if (s_cameraViewAngular[i]) {
            value *= RAD_TO_DEG;
        }

        SStrPrintf(buffer, sizeof(buffer), "%f", value);
        s_cvCameraViewData[view][i]->Set(buffer, true, false, false, true);
    }
}

// VERIFY: 68a3e1df manual
// OFFSET: 0x00601190
int32_t CGCamera::SetDesiredPitchAngle(float pitch, float delay, float scale, uint32_t time) {
    this->m_pitch = UnwrapAngleToward(pitch, this->m_pitch, -PI, PI);

    if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_PITCH) && fabsf(this->m_smoothPitch.m_target - pitch) < 0.001f && fabsf(this->m_smoothPitch.m_param4 - delay) < 0.001f && fabsf(this->m_smoothPitch.m_param3 - scale) < 0.001f) {
        return 1;
    }

    if (fabsf(this->m_pitch - pitch) < 0.001f) {
        return 0;
    }

    this->m_smoothPitch.m_param4 = delay;
    this->m_smoothPitch.m_param3 = scale;

    float duration = scale * (fabsf(pitch - this->m_pitch) / (s_cvCameraPitchSmoothSpeed->m_floatValue * DEG_TO_RAD));

    return this->StartSmoothPitch(pitch, duration, time - static_cast<int32_t>(delay * -1000.0f));
}

// VERIFY: cf7fb294 manual
// OFFSET: 0x006012D0
int32_t CGCamera::SetDesiredTargetOffset(float offset, float delay, float scale, uint32_t time) {
    this->m_targetOffset = UnwrapAngleToward(offset, this->m_targetOffset, -PI, PI);

    if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_TARGET_OFFSET) && fabsf(this->m_smoothTargetOffset.m_target - offset) < 0.001f && fabsf(this->m_smoothTargetOffset.m_param4 - delay) < 0.001f && fabsf(this->m_smoothTargetOffset.m_param3 - scale) < 0.001f) {
        return 1;
    }

    if (fabsf(this->m_targetOffset - offset) < 0.001f) {
        return 0;
    }

    this->m_smoothTargetOffset.m_param4 = delay;
    this->m_smoothTargetOffset.m_param3 = scale;

    float duration = scale * (fabsf(offset - this->m_targetOffset) / (s_cvCameraTargetSmoothSpeed->m_floatValue * DEG_TO_RAD));

    return this->StartSmoothTargetOffset(offset, duration, time - static_cast<int32_t>(delay * -1000.0f));
}

// VERIFY: 6959f8ee auto
// OFFSET: 0x005FE8D0
void CGCamera::SetDesiredVehiclePitchOffset(float offset, uint32_t startTime, uint32_t endTime) {
    this->m_vehiclePitchStartTime = startTime;
    this->m_vehiclePitchEndTime = endTime;

    if (startTime != endTime) {
        this->m_vehiclePitchFrom = this->m_vehiclePitchOffset;
        this->m_vehiclePitchTo = offset;
    } else {
        this->m_vehiclePitchOffset = offset;
    }
}

// VERIFY: 1da15eb3 auto
// OFFSET: 0x005FE890
void CGCamera::SetDesiredVehicleYawOffset(float offset, uint32_t startTime, uint32_t endTime) {
    this->m_vehicleYawStartTime = startTime;
    this->m_vehicleYawEndTime = endTime;

    if (startTime != endTime) {
        this->m_vehicleYawFrom = this->m_vehicleYawOffset;
        this->m_vehicleYawTo = offset;
    } else {
        this->m_vehicleYawOffset = offset;
    }
}

// VERIFY: 3c5a1872 manual
// OFFSET: 0x00601410
int32_t CGCamera::SetDesiredYawAngle(float yaw, float delay, float scale, uint32_t time) {
    this->m_yaw = UnwrapAngleToward(yaw, this->m_yaw, -PI, PI);

    if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_YAW) && fabsf(this->m_smoothYaw.m_target - yaw) < 0.001f && fabsf(this->m_smoothYaw.m_param4 - delay) < 0.001f && fabsf(this->m_smoothYaw.m_param3 - scale) < 0.001f) {
        return 1;
    }

    if (fabsf(this->m_yaw - yaw) < 0.001f) {
        return 0;
    }

    this->m_smoothYaw.m_param4 = delay;
    this->m_smoothYaw.m_param3 = scale;

    float duration = scale * (fabsf(yaw - this->m_yaw) / (s_cvCameraYawSmoothSpeed->m_floatValue * DEG_TO_RAD));

    return this->StartSmoothYaw(yaw, duration, time - static_cast<int32_t>(delay * -1000.0f));
}

// VERIFY: 1cec2544 auto
// OFFSET: 0x005FE920
void CGCamera::SetVehicleExitZoomDistance(float distance) {
    this->m_flags |= FLAGS::FLAG_VEHICLE_EXIT_ZOOM;
    this->m_vehicleExitZoomDistance = distance;
}

// VERIFY: ac42541a auto
// OFFSET: 0x00600890
void CGCamera::SetVehicleSeatZoomMaxDistance(float distance) {
    this->m_flags |= FLAGS::FLAG_VEHICLE_ZOOM_MAX;
    this->m_overrideDistanceRange.h = distance;

    if (distance < this->m_smoothDistance.m_target) {
        this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_DISTANCE;
        this->m_smoothDistance.m_target = this->m_distance;
        this->m_smoothDistance.m_startTimeMs = 0;
        this->m_smoothDistance.m_rate = 0.0f;
    }
}

// VERIFY: 08d40f6a auto
// OFFSET: 0x00600920
void CGCamera::SetVehicleSeatZoomMaxDistanceToDefault() {
    this->m_flags &= ~FLAGS::FLAG_VEHICLE_ZOOM_MAX;

    if (this->m_smoothDistance.m_target > MAX_CAMERA_DIST) {
        this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_DISTANCE;
        this->m_smoothDistance.m_target = this->m_distance;
        this->m_smoothDistance.m_startTimeMs = 0;
        this->m_smoothDistance.m_rate = 0.0f;
    }
}

// VERIFY: 88d024de auto
// OFFSET: 0x00600840
void CGCamera::SetVehicleSeatZoomMinDistance(float distance) {
    this->m_flags |= FLAGS::FLAG_VEHICLE_ZOOM_MIN;
    this->m_overrideDistanceRange.l = distance;

    if (distance > this->m_smoothDistance.m_target) {
        this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_DISTANCE;
        this->m_smoothDistance.m_target = this->m_distance;
        this->m_smoothDistance.m_startTimeMs = 0;
        this->m_smoothDistance.m_rate = 0.0f;
    }
}

// VERIFY: 399ce7db auto
// OFFSET: 0x006008E0
void CGCamera::SetVehicleSeatZoomMinDistanceToDefault() {
    this->m_flags &= ~FLAGS::FLAG_VEHICLE_ZOOM_MIN;

    if (this->m_smoothDistance.m_target < 0.0f) {
        this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_DISTANCE;
        this->m_smoothDistance.m_target = this->m_distance;
        this->m_smoothDistance.m_startTimeMs = 0;
        this->m_smoothDistance.m_rate = 0.0f;
    }
}

// VERIFY: 300a157b auto
// OFFSET: 0x005FE910
void CGCamera::SetVehicleTrackingStyle(uint32_t style) {
    this->m_vehicleTrackingStyle = style;
}

// VERIFY: 2dba7f2c auto
// OFFSET: 0x00600590
void CGCamera::SetVehicleZoomEnabled(BOOL enabled, float duration, int32_t animate) {
    if (this->m_vehicleZoomEnabled == enabled) {
        return;
    }

    if (duration < 0.5f) {
        duration = 0.5f;
    }

    this->SaveCameraSettings();

    float distance;

    if (enabled) {
        distance = s_cvCameraSavedVehicleDistance->m_floatValue;

        if (distance < 0.0f) {
            distance = MAX_CAMERA_DIST;
        }
    } else {
        distance = s_cvCameraSavedDistance->m_floatValue;
        distance = distance < MIN_CAMERA_DIST ? MIN_CAMERA_DIST : (distance >= MAX_CAMERA_DIST ? MAX_CAMERA_DIST : distance);
    }

    if (animate && fabsf(distance - this->m_distance) >= 0.001f) {
        if (distance <= this->m_distance) {
            this->ZoomIn(this->m_distance - distance, OsGetAsyncTimeMs(), duration);
        } else {
            this->ZoomOut(distance - this->m_distance, OsGetAsyncTimeMs(), duration);
        }
    }

    this->m_vehicleZoomEnabled = enabled;
}

// VERIFY: ebb194ac manual
// OFFSET: 0x005FFEB0
BOOL CGCamera::ShouldSmoothPitch(float minPitch, float maxPitch) {
    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_UNIT, __FILE__, __LINE__);

    return target && !(this->m_state & STATE_FLAGS::STATE_FREE_LOOK) && s_cvCameraSmoothPitch->m_intValue && !(static_cast<CGUnit_C*>(target)->m_movement->m_flags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) && (minPitch > this->m_pitch || maxPitch < this->m_pitch);
}

// VERIFY: d2778348 manual
// OFFSET: 0x00600E00
int32_t CGCamera::SmoothSetDistance(float distance, float delay, float scale, uint32_t time) {
    if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_DISTANCE) && fabsf(this->m_smoothDistance.m_target - distance) < 0.001f && fabsf(this->m_smoothDistance.m_param4 - delay) < 0.001f && fabsf(this->m_smoothDistance.m_param3 - scale) < 0.001f) {
        return 1;
    }

    if (fabsf(this->m_distance - distance) < 0.001f) {
        return 0;
    }

    this->m_smoothDistance.m_param4 = delay;
    this->m_smoothDistance.m_param3 = scale;

    float duration = fabsf(distance - this->m_distance) / s_cvCameraDistanceSmoothSpeed->m_floatValue * scale;

    return this->StartSmoothDistance(distance, duration, time - static_cast<int32_t>(delay * -1000.0f));
}

// VERIFY: 6daea45a auto
// OFFSET: 0x005FE580
void CGCamera::StartMotion(CGCameraMotion move, uint32_t time, uint32_t duration, float speed) {
    STORM_ASSERT(move < NUM_CAMERA_MOTIONS);

    if (this->m_flags & FLAGS::FLAG_ZOOM_TO_DISTANCE) {
        return;
    }

    uint32_t bit = 1 << (2 * move);

    if (!(this->m_motionFlags & bit)) {
        this->m_motionFlags |= bit;
        this->m_motionStartTime[move] = time;
    }

    this->m_motionSpeed[move] = speed;
    this->m_motionEndTime[move] = duration ? duration + time : 0;
}

// VERIFY: f3b61fd8 auto
// OFFSET: 0x005FE950
int32_t CGCamera::StartSmoothDistance(float distance, float rate, uint32_t startTime) {
    if (fabsf(this->m_distance - distance) < 0.001f) {
        return 0;
    }

    this->m_state |= STATE_FLAGS::STATE_SMOOTH_DISTANCE;
    this->m_smoothDistance.m_rate = rate;
    this->m_smoothDistance.m_startTimeMs = startTime;
    this->m_smoothDistance.m_startValue = this->m_distance;
    this->m_smoothDistance.m_target = distance;

    return 1;
}

// VERIFY: d9c18e76 auto
// OFFSET: 0x005FEA40
int32_t CGCamera::StartSmoothPitch(float pitch, float rate, uint32_t startTime) {
    this->m_pitch = UnwrapAngleToward(pitch, this->m_pitch, -PI, PI);

    if (fabsf(this->m_pitch - pitch) < 0.001f) {
        return 0;
    }

    this->m_state |= STATE_FLAGS::STATE_SMOOTH_PITCH;
    this->m_smoothPitch.m_startValue = this->m_pitch;
    this->m_smoothPitch.m_startTimeMs = startTime;
    this->m_smoothPitch.m_target = pitch;
    this->m_smoothPitch.m_rate = rate;

    return 1;
}

// VERIFY: bc92f038 auto
// OFFSET: 0x005FEAD0
int32_t CGCamera::StartSmoothTargetOffset(float offset, float rate, uint32_t startTime) {
    this->m_targetOffset = UnwrapAngleToward(offset, this->m_targetOffset, -PI, PI);

    if (fabsf(this->m_targetOffset - offset) < 0.001f) {
        return 0;
    }

    this->m_state |= STATE_FLAGS::STATE_SMOOTH_TARGET_OFFSET;
    this->m_smoothTargetOffset.m_startValue = this->m_targetOffset;
    this->m_smoothTargetOffset.m_startTimeMs = startTime;
    this->m_smoothTargetOffset.m_target = offset;
    this->m_smoothTargetOffset.m_rate = rate;

    return 1;
}

// VERIFY: fed19b69 auto
// OFFSET: 0x005FEB60
int32_t CGCamera::StartSmoothYaw(float yaw, float rate, uint32_t startTime) {
    this->m_yaw = UnwrapAngleToward(yaw, this->m_yaw, -PI, PI);

    if (fabsf(this->m_yaw - yaw) < 0.001f) {
        return 0;
    }

    this->m_state |= STATE_FLAGS::STATE_SMOOTH_YAW;
    this->m_smoothYaw.m_startValue = this->m_yaw;
    this->m_smoothYaw.m_startTimeMs = startTime;
    this->m_smoothYaw.m_target = yaw;
    this->m_smoothYaw.m_rate = rate;

    return 1;
}

// VERIFY: 64b57dbf auto
// OFFSET: 0x005FE6A0
void CGCamera::UpdateAutoInteractState(BOOL enabled) {
    if (enabled) {
        this->m_flags |= FLAGS::FLAG_AUTO_INTERACT;
    } else {
        this->m_flags &= ~FLAGS::FLAG_AUTO_INTERACT;
    }
}

// VERIFY: 8b6e732e auto
// OFFSET: 0x00600090
void CGCamera::UpdateBobbingState(int32_t moving) {
    if (!this->IsBobbing() && moving) {
        this->m_state |= STATE_FLAGS::STATE_BOBBING;
        this->m_bobTime = OsGetAsyncTimeMs();
    }

    if (this->IsBobbing() && !moving) {
        this->BeginBobbingSmooth();
    }
}

// VERIFY: acb663e0 manual
// OFFSET: 0x00600A10
void CGCamera::UpdateMountHeightOrOffset(CGUnit_C* unit) {
    this->m_flags &= ~FLAGS::FLAG_MOUNT_CAMERA_POSITION;
    this->m_mountHeight = 0.0f;

    if (!unit->GetCanFly()) {
        return;
    }

    CM2Model* mount = unit->m_mountModel;

    if (!mount || !mount->IsLoaded(0, 0) || !unit->m_worldModel || !unit->m_worldModel->IsLoaded(0, 0)) {
        return;
    }

    if (mount->HasEvent(M2_EVENT_ID::CameraPosition_CMA)) {
        this->m_heightChangedTimeMs = OsGetAsyncTimeMs();
        this->m_mountHeight = 0.0f;

        float height = mount->GetEventPosition(M2_EVENT_ID::CameraPosition_CMA).z - mount->GetWorldPosition().z;
        float delta = fabsf(height - this->m_targetHeightFar);
        this->m_flags |= FLAGS::FLAG_MOUNT_CAMERA_POSITION;

        if (delta > 0.05f) {
            this->m_targetHeightFar = height;
            this->m_targetHeightNear = height;
            this->m_targetHeightSwim = height;
        }
    } else if (!(this->m_state & STATE_FLAGS::STATE_MOUNT_HEIGHT_INITIALIZED)) {
        if (mount->HasEvent(M2_EVENT_ID::MountHeightOffset_CFM)) {
            this->m_mountHeight = mount->GetEventPivot(M2_EVENT_ID::MountHeightOffset_CFM).z;
        }

        this->m_state |= STATE_FLAGS::STATE_MOUNT_HEIGHT_INITIALIZED;
    }
}

// VERIFY: f7142bf7 manual
// OFFSET: 0x00600970
void CGCamera::UpdateVehicleTarget(uint32_t time) {
    if (!this->m_vehicleCamera) {
        return;
    }

    this->m_vehicleCamera->Update(time);

    if (!this->m_vehicleCamera) {
        return;
    }

    WOWGUID relativeTo = WOWGUID{ this->m_vehicleCamera->GetRelativeTo() };

    if (!relativeTo || ClntObjMgrObjectPtr(relativeTo, TYPE_OBJECT, __FILE__, __LINE__)) {
        this->m_relativeTo = relativeTo;
    }
}

// VERIFY: d360aee9 manual
// OFFSET: 0x005FF950
void CGCamera::ZoomIn(float distance, uint32_t time, float duration) {
    if (this->m_flags & FLAGS::FLAG_ZOOM_TO_DISTANCE) {
        return;
    }

    float speed = 1.0f;
    uint32_t motionTime;

    if (duration > 0.0f) {
        motionTime = static_cast<uint32_t>(duration * 1000.0f);
        speed = static_cast<float>(static_cast<uint32_t>(distance * 1000.0f)) / (1000.0f * (duration * s_cvCameraDistanceMoveSpeed->m_floatValue));
    } else {
        motionTime = static_cast<uint32_t>(distance / s_cvCameraDistanceMoveSpeed->m_floatValue * 1000.0f);
    }

    if (this->m_motionFlags & MOTION_FLAGS::FLAG_MOVE_OUT_ACTIVE) {
        this->m_motionStopTime[CAMERA_MOVE_OUT] = time;
        this->m_motionFlags |= MOTION_FLAGS::FLAG_MOVE_OUT_STOP_REQUESTED;
    }

    if (this->m_motionEndTime[CAMERA_MOVE_IN] && (this->m_motionFlags & MOTION_FLAGS::FLAG_MOVE_IN_ACTIVE)) {
        this->m_motionEndTime[CAMERA_MOVE_IN] += motionTime;
    } else {
        this->StartMotion(CAMERA_MOVE_IN, time, motionTime, speed);
    }
}

// VERIFY: b31ca820 manual
// OFFSET: 0x005FFA60
void CGCamera::ZoomOut(float distance, uint32_t time, float duration) {
    if (this->m_flags & FLAGS::FLAG_ZOOM_TO_DISTANCE) {
        return;
    }

    float speed = 1.0f;
    uint32_t motionTime;

    if (duration > 0.0f) {
        motionTime = static_cast<uint32_t>(duration * 1000.0f);
        speed = static_cast<float>(static_cast<uint32_t>(distance * 1000.0f)) / (1000.0f * (duration * s_cvCameraDistanceMoveSpeed->m_floatValue));
    } else {
        motionTime = static_cast<uint32_t>(distance / s_cvCameraDistanceMoveSpeed->m_floatValue * 1000.0f);
    }

    if (this->m_motionFlags & MOTION_FLAGS::FLAG_MOVE_IN_ACTIVE) {
        this->m_motionStopTime[CAMERA_MOVE_IN] = time;
        this->m_motionFlags |= MOTION_FLAGS::FLAG_MOVE_IN_STOP_REQUESTED;
    }

    if (this->m_motionEndTime[CAMERA_MOVE_OUT] && (this->m_motionFlags & MOTION_FLAGS::FLAG_MOVE_OUT_ACTIVE)) {
        this->m_motionEndTime[CAMERA_MOVE_OUT] += motionTime;
    } else {
        this->StartMotion(CAMERA_MOVE_OUT, time, motionTime, speed);
    }
}

// VERIFY: bf3dc605 auto
// OFFSET: 0x005FFB70
void CGCamera::ZoomToDistance(float distance, uint32_t time, float duration, int32_t lock) {
    if (this->m_flags & FLAGS::FLAG_ZOOM_TO_DISTANCE) {
        return;
    }

    if (fabsf(distance - this->m_distance) < 0.001f) {
        return;
    }

    if (this->m_motionFlags & MOTION_FLAGS::FLAG_MOVE_IN_ACTIVE) {
        this->m_motionStopTime[CAMERA_MOVE_IN] = time;
        this->m_motionFlags &= ~MOTION_FLAGS::FLAG_MOVE_IN_MASK;
    }

    if (this->m_motionFlags & MOTION_FLAGS::FLAG_MOVE_OUT_ACTIVE) {
        this->m_motionStopTime[CAMERA_MOVE_OUT] = time;
        this->m_motionFlags &= ~MOTION_FLAGS::FLAG_MOVE_OUT_MASK;
    }

    if (distance <= this->m_distance) {
        this->ZoomIn(this->m_distance - distance, time, duration);
    } else {
        this->ZoomOut(distance - this->m_distance, time, duration);
    }

    if (lock) {
        this->m_flags |= FLAGS::FLAG_ZOOM_TO_DISTANCE;
    }
}

// VERIFY: ac24e033 manual
// OFFSET: 0x00606F90
void CGCamera::CalcTargetCamera(CGObject_C* target, uint32_t time) {
    if (!target) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (!(this->m_state & STATE_FLAGS::STATE_LOADED) && !this->FinishLoadingTarget(target)) {
        return;
    }

    this->UpdateVehicleTarget(FrameTime::s_curTimeMs);

    float unitPitch = 0.0f;
    CGUnit_C* unit = nullptr;
    uint32_t flying = 0;
    int32_t autoTracking = 0;
    int32_t onFlyingSpline = 0;
    uint32_t swimming = 0;
    int32_t uncontrolled = 0;

    if (target->m_obj->m_type & TYPE_UNIT) {
        unit = static_cast<CGUnit_C*>(target);
        flying = (unit->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI) != 0;
        autoTracking = unit->IsAutoTracking();

        if (unit->IsOnFlyingSpline() || (unit->m_movement->m_flags & MOVEMENTFLAG_FLYING)) {
            onFlyingSpline = 1;
        }

        swimming = unit->m_movement->m_flags & MOVEMENTFLAG_SWIMMING;

        CMoveSpline* spline = unit->m_movement->m_spline;
        int32_t splineControlled = spline && !(spline->flags & SPLINEFLAG_NO_SPLINE) ? 1 : 0;

        unitPitch = unit->GetPitch();
        this->UpdateMountHeightOrOffset(unit);
        uncontrolled = splineControlled && !flying ? 1 : 0;
    }

    this->UpdateUncontrolledState(uncontrolled);

    C3Vector safePos = this->GetSafeWorldPos(target);
    float flightLower = -500.0f;
    World::GetFlightBoundsLower(safePos, &flightLower);

    // STATIC: 0x00C24EA8
    static uint8_t s_aboveFlightBounds;

    if (flightLower <= safePos.z) {
        s_aboveFlightBounds = 1;
    } else {
        safePos = C3Vector(this->m_targetPosition.x, this->m_targetPosition.y, flightLower);

        if (s_aboveFlightBounds) {
            SI2::PlaySoundKit("SpaceDeathUniversal", nullptr, nullptr, nullptr);
        }

        s_aboveFlightBounds = 0;
    }

    if (flying && !this->m_wasFlying) {
        this->SetDesiredYawAngle(0.0f, 0.0f, 1.0f, OsGetAsyncTimeMs());

        if (unit && (unit->m_obj->m_type & TYPE_PLAYER) && (static_cast<CGPlayer_C*>(unit)->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_TAXI_BENCHMARK)) {
            this->SetDesiredPitchAngle(0.0f, 0.0f, 1.0f, OsGetAsyncTimeMs());
        }
    }

    if (this->m_motionFlags) {
        this->UpdateMotion(time);
    }

    this->UpdateTargetSmoothing(target, time);

    float facingYaw;
    float facingDistance;
    float facingRoll;
    this->UpdateTargetFacing(target, facingYaw, facingDistance, facingRoll);

    C3Vector offset = C3Vector(0.0f, 0.0f, 0.0f);

    if (!onFlyingSpline && !swimming) {
        C3Vector base = C3Vector(safePos.x, safePos.y, this->m_height + safePos.z);
        C3Vector forward = this->Forward();
        C3Vector position = C3Vector(base.x - forward.x * this->m_distance, base.y - forward.y * this->m_distance, base.z - forward.z * this->m_distance);
        this->RunShakes(position, offset);
    }

    this->RunBobs(this->m_bobOffset);
    offset.x = offset.x + this->m_bobOffset.x;
    offset.y = this->m_bobOffset.y + offset.y;
    offset.z = this->m_bobOffset.z + offset.z;

    uint32_t wasSubmerged = this->m_state & STATE_FLAGS::STATE_LIQUID_SUBMERGED;
    uint32_t wasSurfaced = this->m_state & STATE_FLAGS::STATE_LIQUID_SURFACED;
    float liquid = this->UpdateLiquidSurfaceStatus(target);
    CGInputControl* input = CGInputControl::GetActive();
    float cameraDist = facingDistance + this->m_targetOffset;

    if (swimming && !(unit && (unit->m_obj->m_type & TYPE_PLAYER) && static_cast<CGPlayer_C*>(unit)->GetDrunknessTurnValue() != 0.0f)) {
        uint32_t state = this->m_state;
        uint32_t surfacing = state & STATE_FLAGS::STATE_LIQUID_SURFACED;

        if ((surfacing || (state & STATE_FLAGS::STATE_LIQUID_SUBMERGED)) && s_cvCameraDive->m_intValue && fnotequal(unitPitch, 0.0f) && !autoTracking) {
            float surfacePitch = s_cvCameraSurfacePitch->m_floatValue * DEG_TO_RAD;
            float submergePitch = DEG_TO_RAD * s_cvCameraSubmergePitch->m_floatValue;
            bool pitchPlayer = false;
            bool decided = false;

            if ((state & STATE_FLAGS::STATE_LIQUID_SUBMERGED) && surfacePitch < 0.0f) {
                if (!(input->m_flags & INPUT_PLAYER_LOOK_MASK) || (cameraDist < 0.0f && cameraDist > surfacePitch)) {
                    pitchPlayer = true;
                    decided = true;
                }
            }

            if (!decided && surfacing && 0.0f < submergePitch) {
                if (!(input->m_flags & INPUT_PLAYER_LOOK_MASK) || (0.0f < cameraDist && cameraDist < submergePitch)) {
                    pitchPlayer = true;
                }
            }

            if (pitchPlayer) {
                CGInputControl::GetActive()->CameraPitchPlayer(time, 0.0f);
            }
        }
    }

    if (s_cameraWaterCollision->m_intValue) {
        float finalPitch;
        bool haveFinalPitch = false;

        if (wasSubmerged && (this->m_state & STATE_FLAGS::STATE_LIQUID_SURFACED)) {
            finalPitch = s_cvCameraSurfaceFinalPitch->m_floatValue;
            haveFinalPitch = true;
        } else if (wasSurfaced && (this->m_state & STATE_FLAGS::STATE_LIQUID_SUBMERGED)) {
            finalPitch = s_cvCameraSubmergeFinalPitch->m_floatValue;
            haveFinalPitch = true;
        }

        if (haveFinalPitch) {
            finalPitch = finalPitch * DEG_TO_RAD;

            if (0.0f != finalPitch) {
                if (this->m_state & STATE_FLAGS::STATE_FREE_LOOK) {
                    this->m_pitch = finalPitch;
                    this->m_smoothPitch.m_target = finalPitch;
                } else {
                    this->SetDesiredPitchAngle(finalPitch, 0.0f, 1.0f, time);
                }
            }
        }
    }

    if (this->m_vehicleYawStartTime != this->m_vehicleYawEndTime) {
        this->UpdateVehicleYawOffset(time);
    }

    float heightAdjust = 0.0f;
    this->m_state &= ~STATE_FLAGS::STATE_COLLISION_MASK;
    this->m_state |= this->CollideCameraWithWorld(safePos, cameraDist, heightAdjust, offset, liquid, this->m_collideExtent);
    STORM_ASSERT(cameraDist >= 0.0f);

    C3Vector cameraTarget = C3Vector(safePos.x + offset.x, safePos.y + offset.y, offset.z + safePos.z + heightAdjust);

    if (!(this->m_state & STATE_FLAGS::STATE_TELESCOPE) && !(this->m_state & STATE_FLAGS::STATE_TELESCOPE_LEAVING)) {
        if (this->CanSmoothTarget()) {
            this->SetDesiredTargetOffset(0.0f, 0.0f, 1.0f, time);
        } else {
            this->CancelSmoothTargetOffset();
        }
    }

    uint32_t state = this->m_state;

    if ((state & STATE_FLAGS::STATE_TELESCOPE) && !(state & STATE_FLAGS::STATE_SMOOTH_FOV)) {
        cameraDist = 0.0f;
        this->m_state = state & ~STATE_FLAGS::STATE_TELESCOPE_ENTERING;
    } else if ((state & STATE_FLAGS::STATE_TELESCOPE_LEAVING) && !(state & STATE_FLAGS::STATE_SMOOTH_FOV)) {
        this->m_state = state & ~STATE_FLAGS::STATE_TELESCOPE_LEAVING;
    }

    C3Vector noOffset = C3Vector(0.0f, 0.0f, 0.0f);
    this->m_position = this->GetCameraPosition(cameraTarget, cameraDist, noOffset);
    this->m_position = this->BumpCameraPositionFromLiquid(cameraTarget, cameraDist, this->m_position);

    if (!this->m_relativeTo && !s_cameraWaterCollision->m_intValue && 0.0f == this->m_vehicleYawOffset && (!unit || !unit->GetCanFly())) {
        C3Vector forward = C3Vector(cameraTarget.x - this->m_position.x, cameraTarget.y - this->m_position.y, cameraTarget.z - this->m_position.z);

        if (forward.SquaredMag() > 0.1f) {
            forward.Normalize();
            this->SetFacing(forward);
        }
    }

    if (this->m_vehiclePitchStartTime != this->m_vehiclePitchEndTime) {
        this->UpdateVehiclePitchOffset(time);
    }

    if (0.0f != this->m_vehiclePitchOffset) {
        this->m_facing.RotateAroundY(-this->m_vehiclePitchOffset);
    }

    if (fabsf(this->m_targetOffset) >= 0.001f) {
        this->m_facing.RotateAroundY(this->m_targetOffset);
    }

    if (this->m_distance - cameraDist > 0.11111111f) {
        this->m_state |= STATE_FLAGS::STATE_SMOOTH_DISTANCE;
        this->m_smoothDistance.m_startTimeMs = time;
        this->m_distance = cameraDist + 0.11111207f;
        this->m_smoothDistance.m_startValue = cameraDist + 0.11111207f;
        this->m_smoothDistance.m_rate = 2.0f;
    }

    if (this->m_height - heightAdjust > 0.11111111f) {
        this->m_state |= STATE_FLAGS::STATE_SMOOTH_HEIGHT;
        this->m_smoothHeight.m_startTimeMs = time;
        this->m_height = heightAdjust + 0.11111207f;
        this->m_smoothHeight.m_startValue = heightAdjust + 0.11111207f;
        this->m_smoothHeight.m_rate = 2.0f;
    }

    uint8_t fade = 0xFF;
    CGPlayer_C* activePlayer = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t sharedVehicle = 0;

    if (activePlayer && unit && activePlayer->IsInVehicle() && activePlayer->m_vehiclePassenger->m_state != CVehiclePassenger_C::TRANSITION_STATE::STATE_RIDING) {
        if (activePlayer == unit || activePlayer->GetTransportGUID() == unit->m_obj->m_guid.m_guid) {
            sharedVehicle = 1;
        }
    }

    CGUnit_C* fadeUnit = unit;

    while (true) {
        float fadeStart = 1.8315002f;
        float fadeEnd = 0.0027777778f;

        if (fadeUnit && ((fadeUnit->m_vehicle && fadeUnit->m_vehicle->m_vehicleRec) || (fadeUnit->IsSeatedInVehicle())) && !sharedVehicle) {
            if (!fadeUnit->m_vehicle || !fadeUnit->m_vehicle->m_vehicleRec) {
                fadeUnit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(WOWGUID{ fadeUnit->GetTransportGUID() }, TYPE_UNIT, __FILE__, __LINE__));
            }

            if (fadeUnit) {
                VehicleRec* vehicleRec = fadeUnit->m_vehicle ? fadeUnit->m_vehicle->m_vehicleRec : nullptr;

                if (vehicleRec && (vehicleRec->m_flags & VehicleRec::FLAGS::CUSTOM_CAMERA_FADE_DISTANCE)) {
                    CM2Model* model = fadeUnit->GetObjectModel();

                    if (model && model->IsLoaded(0, 0)) {
                        M2SequenceInfo info;
                        info.Clear();
                        model->GetSequenceInfo(ANIM_STAND, 0, info);
                        fadeEnd = vehicleRec->m_cameraFadeDistScalarMin * info.m_radius;
                        fadeStart = info.m_radius * vehicleRec->m_cameraFadeDistScalarMax;
                        cameraDist = C3Vector::Distance(this->m_position, model->GetWorldPosition());
                    }
                }
            }
        }

        if (CGBarberShop::IsEnabled()) {
            fadeStart = fadeStart * 0.33333334f;
        }

        if (cameraDist < this->m_height && this->m_pitch < fadeAngle) {
            float scale = (-HALF_PI - this->m_pitch) * -2.604353f;

            if (fabsf(scale) >= 0.00000023841858f) {
                fadeStart = fadeStart / (scale * scale);
            }
        }

        float nearDistance = cameraDist - this->m_clipRange.l;

        if (nearDistance < fadeStart) {
            if (fadeEnd >= nearDistance) {
                fade = 0;
                break;
            }

            uint8_t value = static_cast<uint8_t>(static_cast<int32_t>(OrganicSmooth(0.0f, 255.0f, (nearDistance - fadeEnd) / (fadeStart - fadeEnd))));

            if (fade > value) {
                fade = value;
            }
        }

        if (fadeUnit && fadeUnit->HasVehicleTransport() && !sharedVehicle) {
            fadeUnit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(WOWGUID{ fadeUnit->GetTransportGUID() }, TYPE_UNIT, __FILE__, __LINE__));

            if (fadeUnit) {
                continue;
            }
        }

        break;
    }

#ifdef WOWDECOMP_DEBUG_FEATURES
    // Port addition: first-person arms while the player is fully hidden (UIUtil/Camera_FirstPerson.cpp).
    CameraArmsSetActive(unit, fade == 0 && !(this->m_state & (STATE_FLAGS::STATE_TELESCOPE | STATE_FLAGS::STATE_TELESCOPE_TRANSITION_MASK)));
    // ... and the camera lowers with the body while it kneels or loots (firstPersonFollowKneel).
    this->m_position.z -= CameraArmsEyeDrop(unit);
#endif

    CGWorldFrame::GetActive()->SetPlayerFadeCameraValue(fade);

    state = this->m_state;

    if ((state & STATE_FLAGS::STATE_SMOOTH_FOV) && ((state & STATE_FLAGS::STATE_TELESCOPE_ENTERING) || (state & STATE_FLAGS::STATE_TELESCOPE_LEAVING))) {
        int32_t elapsed = time - this->m_smoothFoV.m_startTimeMs;

        if (elapsed >= 0) {
            float t = static_cast<uint32_t>(elapsed) * 0.001f / this->m_smoothFoV.m_rate * 1.5f;

            if (t >= 1.0f) {
                t = 1.0f;
            }

            t = t * t;

            if (state & STATE_FLAGS::STATE_TELESCOPE_ENTERING) {
                t = 1.0f - t;
            }

            uint8_t value = static_cast<uint8_t>(static_cast<int32_t>(t * 255.0f));

            if (fade >= value) {
                fade = value;
            }

            CGWorldFrame::GetActive()->SetPlayerFadeCameraValue(fade);
        }
    }

    this->UpdateTargetHeight(target, time);
    this->m_targetPosition = target->GetPosition();
    this->m_wasFlying = flying;
}

// VERIFY: 4dd64323 manual
// OFFSET: 0x00607B00
int32_t CGCamera::UpdateCallback(const void* data, void* param) {
    CGCamera* camera = static_cast<CGCamera*>(param);

    if (!camera) {
        return 1;
    }

    uint32_t time = OsGetAsyncTimeMs();
    camera->m_clipRange.l = World::s_nearClip;
    camera->m_clipRange.h = World::farClip;

    if (camera->m_model) {
        camera->CalcModelCamera(time);
        camera->CheckUnderwater();
        return 1;
    }

    CGObject_C* target = ClntObjMgrObjectPtr(camera->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (target) {
        camera->CalcTargetCamera(target, time);
        camera->CheckUnderwater();
        return 1;
    }

    CGObject_C* faceTarget = ClntObjMgrObjectPtr(camera->m_guid0090, TYPE_OBJECT, __FILE__, __LINE__);

    if (faceTarget) {
        camera->FaceTarget(faceTarget, time);
        camera->CheckUnderwater();
    }

    return 1;
}

// VERIFY: b42392d2 manual
// OFFSET: 0x006020B0
void CGCamera::UpdateFreeLookFacing(float x, float y, float* pitchOut) {
    if (pitchOut) {
        *pitchOut = 0.0f;
    }

    if (this->m_state & STATE_FLAGS::STATE_TELESCOPE_ENTERING) {
        return;
    }

    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (target && (target->m_obj->m_type & TYPE_PLAYER) && (static_cast<CGUnit_C*>(target)->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI) && (static_cast<CGPlayer_C*>(target)->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_TAXI_BENCHMARK)) {
        return;
    }

    this->m_state |= STATE_FLAGS::STATE_VIEW_MODIFIED;
    float pitchSpeed = s_cvCameraPitchMoveSpeed->m_floatValue;
    float yawSpeed = s_cvCameraYawMoveSpeed->m_floatValue;
    float pivotDXMax = s_cvCameraPivotDXMax->m_floatValue;
    float pivotDYMin = s_cvCameraPivotDYMin->m_floatValue;
    DDCToNDC(x, y, &x, &y);

    float yawDelta = yawSpeed * DEG_TO_RAD * (x * 0.00125f);
    float pitchDelta = DEG_TO_RAD * pitchSpeed * (y * 0.0016666667f);
    float pitchSign = s_cvMouseInvertPitch->m_intValue ? -1.0f : 1.0f;
    float yawSign = s_cvMouseInvertYaw->m_intValue ? -1.0f : 1.0f;

    if (pitchOut) {
        *pitchOut = pitchDelta * pitchSign;
        pitchDelta = 0.0f;
    }

    uint32_t canSmooth = this->CanSmoothTargetFacing(target);
    uint32_t state = this->m_state;
    int32_t adjust = 0;

    if (!(state & STATE_FLAGS::STATE_SMOOTH_TARGET_OFFSET) && std::fabs(this->m_targetOffset) >= 0.001f) {
        adjust = 1;
    }

    if (canSmooth) {
        if (std::fabs(pitchDelta) > pivotDYMin && std::fabs(yawDelta) < pivotDXMax) {
            adjust = 1;
        }

        if (pitchDelta > 0.0f) {
            int32_t nearZero = std::fabs(this->m_targetOffset) < 0.00000023841858f;

            if (this->m_targetOffset < 0.0f && pitchSign * pitchDelta + this->m_targetOffset > 0.0f) {
                pitchDelta = pitchDelta + this->m_targetOffset;
                adjust = 0;
                this->m_targetOffset = 0.0f;
                this->m_smoothTargetOffset.m_target = 0.0f;
            } else if (nearZero) {
                adjust = 0;
                this->m_targetOffset = 0.0f;
                this->m_smoothTargetOffset.m_target = 0.0f;
            }
        }
    }

    int32_t setDesired = adjust == 0;

    if (adjust) {
        this->m_targetOffset = pitchDelta * pitchSign + this->m_targetOffset;

        if (this->m_pitch >= 0.0f) {
            setDesired = 1;
        }

        float minOffset = MIN_PITCH_ANGLE - this->m_pitch;

        if (this->m_pitch < 0.0f && this->m_targetOffset < minOffset) {
            this->m_targetOffset = minOffset;
        }

        if (this->m_targetOffset > 0.0f) {
            setDesired = 1;
        }
    }

    if (setDesired) {
        this->SetDesiredTargetOffset(0.0f, 0.0f, 1.0f, OsGetAsyncTimeMs());
        this->ClampPitchToLimits(pitchSign * pitchDelta);
    } else {
        this->m_smoothTargetOffset.m_target = this->m_targetOffset;
        this->m_smoothTargetOffset.m_startTimeMs = 0;
        this->m_state = state & ~STATE_FLAGS::STATE_SMOOTH_TARGET_OFFSET;
        this->m_smoothTargetOffset.m_rate = 0.0f;
    }

    this->UpdateYaw(-(yawSign * yawDelta));
    this->ClampPitchAndNormalize();
}

// VERIFY: 7981f8de manual
// OFFSET: 0x006023D0
void CGCamera::SyncFreeLookFacing() {
    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_UNIT, __FILE__, __LINE__));
    float yaw = this->m_yaw;

    if (!unit || !unit->ClampRawAngleToLegalFacingRange(yaw)) {
        this->m_state |= STATE_FLAGS::STATE_FREE_LOOK_FACING;
        this->m_flags |= FLAGS::FLAG_PRESERVE_FREE_LOOK_FACING;
        this->m_freeLookYaw = this->m_yaw;
    } else if (this->m_flags & FLAGS::FLAG_PRESERVE_FREE_LOOK_FACING) {
        this->m_state |= STATE_FLAGS::STATE_FREE_LOOK_FACING;
        this->m_smoothYaw.m_target = yaw;
        this->m_yaw = yaw;
        this->m_freeLookYaw = yaw;
    } else {
        this->m_state &= ~STATE_FLAGS::STATE_FREE_LOOK_FACING;
    }

    float pitch = this->m_targetOffset + this->m_pitch;

    if (MIN_PITCH_ANGLE > pitch) {
        pitch = MIN_PITCH_ANGLE;
    } else if (MAX_PITCH_ANGLE <= pitch) {
        pitch = MAX_PITCH_ANGLE;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_PLAYER, __FILE__, __LINE__));
    uint32_t state = this->m_state;

    if (!(state & STATE_FLAGS::STATE_TRACKING) && ((state & STATE_FLAGS::STATE_LIQUID_SURFACED) || (state & STATE_FLAGS::STATE_LIQUID_SUBMERGED)) && s_cvCameraDive->m_intValue && (!player || player->GetDrunknessTurnValue() == 0.0f)) {
        float surfacePitch = s_cvCameraSurfacePitch->m_floatValue * DEG_TO_RAD;
        float submergePitch = DEG_TO_RAD * s_cvCameraSubmergePitch->m_floatValue;

        if ((state & STATE_FLAGS::STATE_LIQUID_SUBMERGED) && surfacePitch < 0.0f && pitch < 0.0f && pitch > surfacePitch) {
            pitch = 0.0f;
        }

        if ((state & STATE_FLAGS::STATE_LIQUID_SURFACED) && submergePitch > 0.0f && pitch > 0.0f && pitch < submergePitch) {
            pitch = 0.0f;
        }
    }

    uint32_t time = OsGetAsyncTimeMs();
    CGInputControl* input = CGInputControl::GetActive();
    input->CameraTurnPlayer(time, this->m_yaw);

    if (!unit || !unit->m_vehicle || !unit->m_vehicle->m_vehicleRec || !unit->m_vehicle->IsSuppressingCameraPitchWhileMouseAiming()) {
        input->CameraPitchPlayer(time, pitch);
    }
}

// VERIFY: 33ddff2e manual
// OFFSET: 0x006000E0
void CGCamera::UpdateMotion(uint32_t timestamp) {
    float minDistance;

    if (this->m_flags & FLAGS::FLAG_VEHICLE_ZOOM_MIN) {
        minDistance = this->m_overrideDistanceRange.l;
    } else if (CGBarberShop::IsEnabled()) {
        minDistance = CGBarberShop::GetMinCameraDistance();
    } else {
        minDistance = MIN_CAMERA_DIST;
    }

    float maxDistance;

    if (this->m_flags & FLAGS::FLAG_VEHICLE_ZOOM_MAX) {
        maxDistance = this->m_overrideDistanceRange.h;
    } else if (this->m_vehicleZoomEnabled) {
        maxDistance = MAX_CAMERA_DIST;
    } else {
        maxDistance = s_cvCameraDistanceMaxFactor->m_floatValue * s_cvCameraDistanceMax->m_floatValue;

        if (maxDistance < MIN_CAMERA_DIST) {
            maxDistance = MIN_CAMERA_DIST;
        } else if (MAX_CAMERA_DIST <= maxDistance) {
            maxDistance = MAX_CAMERA_DIST;
        }
    }

    this->m_state |= STATE_FLAGS::STATE_VIEW_MODIFIED;

    for (int32_t i = 0; i < NUM_CAMERA_MOTIONS; i++) {
        uint32_t bit = 1 << (2 * i);

        if (!(this->m_motionFlags & bit)) {
            continue;
        }

        uint32_t endTime = this->m_motionEndTime[i];

        if (endTime && static_cast<int32_t>(timestamp - endTime) >= 0) {
            this->m_motionStopTime[i] = endTime;
            this->m_motionFlags |= 1 << (2 * i + 1);
        }

        uint32_t elapsed;

        if (this->m_motionFlags & (1 << (2 * i + 1))) {
            int32_t delta = this->m_motionStopTime[i] - this->m_motionStartTime[i];
            elapsed = delta < 0 ? 0 : delta;
            this->m_motionFlags &= ~(3 << (2 * i));

            if (!(this->m_motionFlags & bit)) {
                this->m_flags &= ~FLAGS::FLAG_ZOOM_TO_DISTANCE;
            }
        } else {
            elapsed = timestamp - this->m_motionStartTime[i];

            if (static_cast<int32_t>(elapsed) < 0) {
                continue;
            }

            this->m_motionStartTime[i] = timestamp;
        }

        switch (i) {
            case CAMERA_MOVE_IN:
                this->m_smoothDistance.m_target = this->m_smoothDistance.m_target - s_cvCameraDistanceMoveSpeed->m_floatValue * this->m_motionSpeed[CAMERA_MOVE_IN] * static_cast<float>(elapsed) * 0.001f;

                if (this->m_smoothDistance.m_target < minDistance) {
                    this->m_smoothDistance.m_target = minDistance;
                }

                if (!(this->m_state & STATE_FLAGS::STATE_SMOOTH_DISTANCE)) {
                    this->m_distance = this->m_smoothDistance.m_target;
                }

                break;

            case CAMERA_MOVE_OUT:
                this->m_smoothDistance.m_target = s_cvCameraDistanceMoveSpeed->m_floatValue * this->m_motionSpeed[CAMERA_MOVE_OUT] * static_cast<float>(elapsed) * 0.001f + this->m_smoothDistance.m_target;

                if (this->m_smoothDistance.m_target > maxDistance) {
                    this->m_smoothDistance.m_target = maxDistance;
                }

                if (!(this->m_state & STATE_FLAGS::STATE_SMOOTH_DISTANCE)) {
                    this->m_distance = this->m_smoothDistance.m_target;
                }

                break;

            case CAMERA_MOVE_RIGHT:
                this->m_smoothYaw.m_target = s_cvCameraYawMoveSpeed->m_floatValue * this->m_motionSpeed[CAMERA_MOVE_RIGHT] * static_cast<float>(elapsed) * 0.001f * DEG_TO_RAD + this->m_smoothYaw.m_target;

                if (this->m_smoothYaw.m_target > TWO_PI) {
                    do {
                        this->m_smoothYaw.m_target = this->m_smoothYaw.m_target - TWO_PI;
                    } while (TWO_PI < this->m_smoothYaw.m_target);
                }

                if (!(this->m_state & STATE_FLAGS::STATE_SMOOTH_YAW)) {
                    this->m_yaw = this->m_smoothYaw.m_target;
                }

                break;

            case CAMERA_MOVE_LEFT:
                this->m_smoothYaw.m_target = this->m_smoothYaw.m_target - s_cvCameraYawMoveSpeed->m_floatValue * this->m_motionSpeed[CAMERA_MOVE_LEFT] * static_cast<float>(elapsed) * 0.001f * DEG_TO_RAD;

                if (this->m_smoothYaw.m_target < 0.0f) {
                    do {
                        this->m_smoothYaw.m_target = this->m_smoothYaw.m_target + TWO_PI;
                    } while (0.0f > this->m_smoothYaw.m_target);
                }

                if (!(this->m_state & STATE_FLAGS::STATE_SMOOTH_YAW)) {
                    this->m_yaw = this->m_smoothYaw.m_target;
                }

                break;

            case CAMERA_MOVE_UP:
                this->m_smoothPitch.m_target = s_cvCameraPitchMoveSpeed->m_floatValue * this->m_motionSpeed[CAMERA_MOVE_UP] * static_cast<float>(elapsed) * 0.001f * DEG_TO_RAD + this->m_smoothPitch.m_target;

                if (this->m_smoothPitch.m_target > MAX_PITCH_ANGLE) {
                    this->m_smoothPitch.m_target = MAX_PITCH_ANGLE;
                }

                if (!(this->m_state & STATE_FLAGS::STATE_SMOOTH_PITCH)) {
                    this->m_pitch = this->m_smoothPitch.m_target;
                }

                break;

            case CAMERA_MOVE_DOWN:
                this->m_smoothPitch.m_target = this->m_smoothPitch.m_target - s_cvCameraPitchMoveSpeed->m_floatValue * this->m_motionSpeed[CAMERA_MOVE_DOWN] * static_cast<float>(elapsed) * 0.001f * DEG_TO_RAD;

                if (this->m_smoothPitch.m_target < MIN_PITCH_ANGLE) {
                    this->m_smoothPitch.m_target = MIN_PITCH_ANGLE;
                }

                if (!(this->m_state & STATE_FLAGS::STATE_SMOOTH_PITCH)) {
                    this->m_pitch = this->m_smoothPitch.m_target;
                }

                break;
        }
    }
}

// VERIFY: 8786c823 manual
// OFFSET: 0x006048A0
void CGCamera::ResetView(int32_t view) {
    if (view < 0) {
        for (int32_t i = 0; i < MAX_CAMERA_VIEWS; i++) {
            this->ResetView(i);
        }

        return;
    }

    STORM_ASSERT(view < MAX_CAMERA_VIEWS);

    for (uint32_t i = 0; i < NUM_CAMERA_VIEW_DATA; i++) {
        if (s_cameraViewAngular[i]) {
            this->m_views[view].Component(i) = SStrToFloat(s_cameraViewDefaults[view].m_values[i]) * DEG_TO_RAD;
        } else {
            this->m_views[view].Component(i) = SStrToFloat(s_cameraViewDefaults[view].m_values[i]);
        }
    }

    if (view == this->m_viewIndex) {
        this->SetView(this->m_viewIndex, s_cvCameraViewBlendStyle->m_intValue, VIEW_TRANSITION_NONE);
    }
}

// VERIFY: 9a9cfabb manual
// OFFSET: 0x00603330
void CGCamera::SetView(int32_t newView, int32_t blendStyle, int32_t transition) {
    STORM_ASSERT(newView >= VIEW_FIRST_PERSON);
    STORM_ASSERT(newView < MAX_CAMERA_VIEWS);

    if (this->m_state & STATE_FLAGS::STATE_TELESCOPE) {
        return;
    }

    if (newView == VIEW_COMMENTATOR) {
        CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

        if (!(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
            return;
        }
    }

    if (this->m_viewIndex == newView && !(this->m_state & STATE_FLAGS::STATE_VIEW_MODIFIED) && blendStyle) {
        blendStyle = VIEW_BLEND_INSTANT;
    }

    SysMsgPrintf(SYSMSG_INFO, SYSMSG_FILTER_UI, "Camera newView %s", s_cameraViewModeNames[newView]);
    uint32_t time = OsGetAsyncTimeMs();

    if (this->m_viewIndex != newView) {
        if (transition == VIEW_TRANSITION_NONE) {
            char value[16];
            SStrPrintf(value, sizeof(value), "%d", newView);
            s_cvCameraView->Set(value, true, false, false, true);
        }

        this->m_viewIndex = newView;
    }

    this->m_state &= ~STATE_FLAGS::STATE_VIEW_MODIFIED;
    uint32_t state = this->m_state;

    if (transition == VIEW_TRANSITION_TELESCOPE_ENTER) {
        this->m_preTelescopeDistance = this->m_smoothDistance.m_target;
    }

    this->m_smoothDistance.m_target = this->m_distance;
    state &= ~(STATE_FLAGS::STATE_SMOOTH_PITCH | STATE_FLAGS::STATE_SMOOTH_DISTANCE);
    this->m_smoothDistance.m_rate = 0.0f;
    this->m_smoothDistance.m_startTimeMs = 0;
    this->m_smoothPitch.m_startTimeMs = 0;
    this->m_smoothPitch.m_target = this->m_pitch;
    this->m_state = state;
    this->m_smoothPitch.m_rate = 0.0f;

    if (transition != VIEW_TRANSITION_TELESCOPE_ENTER) {
        this->m_smoothTargetOffset.m_target = this->m_targetOffset;
        this->m_smoothTargetOffset.m_startTimeMs = 0;
        this->m_state = state & ~STATE_FLAGS::STATE_SMOOTH_TARGET_OFFSET;
        this->m_smoothTargetOffset.m_rate = 0.0f;
    }

    if (transition != VIEW_TRANSITION_TELESCOPE_LEAVE) {
        this->CancelSmoothYaw();
    }

    float yaw = this->m_views[this->m_viewIndex].m_yaw;

    if (this->m_ignoreFacingRefs > 0) {
        CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);
        float facing;

        if (!target) {
            facing = 0.0f;
        } else if (target->m_obj->m_type & TYPE_UNIT) {
            CGUnit_C* unit = static_cast<CGUnit_C*>(target);
            unit->UpdateSmoothFacing(nullptr);
            facing = this->m_vehicleCamera ? this->m_vehicleCamera->m_facing : unit->m_smoothTarget.m_value;
        } else {
            facing = target->GetFacing();
        }

        yaw = CMath::normalizeangle0to2pi_(facing + yaw);
    }

    if (blendStyle == VIEW_BLEND_SMOOTH) {
        int32_t distanceSet = this->SmoothSetDistance(this->m_views[newView].m_distance, 0.0f, 1.0f, time);
        int32_t pitchSet = this->SetDesiredPitchAngle(this->m_views[newView].m_pitch, 0.0f, 1.0f, time);
        int32_t yawSet = this->SetDesiredYawAngle(yaw, 0.0f, 1.0f, time);
        int32_t offsetSet = this->SetDesiredTargetOffset(0.0f, 0.0f, 1.0f, time);
        float rate = 0.0f;

        if (distanceSet && !(this->m_smoothDistance.m_rate < 0.0f)) {
            rate = this->m_smoothDistance.m_rate;
        }

        if (pitchSet && rate <= this->m_smoothPitch.m_rate) {
            rate = this->m_smoothPitch.m_rate;
        }

        if (yawSet && rate <= this->m_smoothYaw.m_rate) {
            rate = this->m_smoothYaw.m_rate;
        }

        if (offsetSet && rate <= this->m_smoothTargetOffset.m_rate) {
            rate = this->m_smoothTargetOffset.m_rate;
        }

        float minTime = s_cvCameraSmoothTimeMin->m_floatValue;
        float maxTime = s_cvCameraSmoothTimeMax->m_floatValue;

        if (rate < minTime) {
            rate = minTime;
        }

        if (rate > maxTime) {
            rate = maxTime;
        }

        if (distanceSet) {
            this->m_smoothDistance.m_rate = rate;
        }

        if (pitchSet) {
            this->m_smoothPitch.m_rate = rate;
        }

        if (yawSet) {
            this->m_smoothYaw.m_rate = rate;
        }

        if (offsetSet) {
            this->m_smoothTargetOffset.m_rate = rate;
        }

        if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_GROUND_TILT) && (distanceSet || pitchSet || yawSet || offsetSet)) {
            this->m_smoothGroundTilt.m_rate = rate;
        }

        return;
    }

    if (blendStyle != VIEW_BLEND_INSTANT) {
        return;
    }

    BOOL changed;

    if (transition == VIEW_TRANSITION_NONE) {
        int32_t distanceChanged = fnotequalz(this->m_distance, this->m_views[newView].m_distance, 0.001f) != 0;
        int32_t pitchChanged = fnotequalz(this->m_pitch, this->m_views[newView].m_pitch, 0.001f) != 0;
        int32_t yawChanged = fnotequalz(this->m_yaw, yaw, 0.001f) != 0;
        int32_t offsetChanged = fnotequalz(this->m_targetOffset, 0.0f, 0.001f) != 0;
        this->m_distance = this->m_views[newView].m_distance;
        this->m_smoothDistance.m_target = this->m_views[newView].m_distance;
        this->m_pitch = this->m_views[newView].m_pitch;
        this->m_smoothPitch.m_target = this->m_views[newView].m_pitch;
        this->m_yaw = yaw;
        this->m_smoothYaw.m_target = yaw;
        this->m_targetOffset = 0.0f;
        this->m_smoothTargetOffset.m_target = 0.0f;
        changed = distanceChanged || pitchChanged || yawChanged || offsetChanged;
    } else if (transition == VIEW_TRANSITION_TELESCOPE_ENTER) {
        this->m_prevDistance = this->m_distance;
        this->m_prevViewIndex = this->m_viewIndex;
        changed = 1;
    } else if (transition == VIEW_TRANSITION_TELESCOPE_LEAVE) {
        this->m_smoothDistance.m_target = 0.0f;
        this->m_distance = 0.0f;
        changed = 1;
    } else {
        changed = 0;
    }

    if ((this->m_state & STATE_FLAGS::STATE_INITIALIZED) && (this->m_state & STATE_FLAGS::STATE_SMOOTH_GROUND_TILT) && changed) {
        this->PerformTerrainTilt(ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__), time, 1);
    }
}

// VERIFY: 4ff11508 manual
// OFFSET: 0x00602DC0
void CGCamera::UpdateTrackingState(int32_t tracking) {
    uint32_t wasTracking = this->m_state & STATE_FLAGS::STATE_TRACKING;
    this->m_state &= ~STATE_FLAGS::STATE_FREE_LOOK_FACING;

    if (wasTracking) {
        if (!tracking) {
            this->m_state &= ~STATE_FLAGS::STATE_TRACKING;
        }
    } else if (tracking) {
        this->m_state |= STATE_FLAGS::STATE_TRACKING;
    }

    uint32_t ignoring = this->m_state & STATE_FLAGS::STATE_TRACKING_IGNORES_FACING;
    int32_t ignore;

    if (!(this->m_state & STATE_FLAGS::STATE_TRACKING)) {
        ignore = 0;
    } else if (this->m_vehicleTrackingStyle == CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_IGNORE_FACING) {
        ignore = 1;
    } else if (this->m_vehicleTrackingStyle == CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_FOLLOW_FACING) {
        ignore = 0;
    } else {
        int32_t style = s_cvCameraSmoothTrackingStyle->m_intValue;

        if (style == CAMERA_SMOOTH_STYLE_NEVER) {
            ignore = 1;
        } else if (style == CAMERA_SMOOTH_STYLE_ALWAYS) {
            ignore = 0;
        } else {
            uint32_t type = CGUnit_C::GetTrackingType();
            ignore = type != TRACKTYPE_SPELLCHANNEL && type != TRACKTYPE_FOLLOW;
        }
    }

    if (ignoring) {
        if (!ignore) {
            this->DecIgnoreFacing();
            this->m_state &= ~STATE_FLAGS::STATE_TRACKING_IGNORES_FACING;
        }
    } else if (ignore) {
        this->IncIgnoreFacing();
        this->m_state |= STATE_FLAGS::STATE_TRACKING_IGNORES_FACING;
    }

    this->SmoothFreeLook(CGInputControl::GetActive(), 0);
}

// VERIFY: 3634e85f manual
// OFFSET: 0x00602600
BOOL CGCamera::CanSmoothTarget() {
    if (fabs(this->m_targetOffset) < 0.001f) {
        return 0;
    }

    if (this->m_state & STATE_FLAGS::STATE_TRACKING) {
        if (this->m_vehicleTrackingStyle == CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_IGNORE_FACING) {
            return 0;
        }

        if (this->m_vehicleTrackingStyle != CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_FOLLOW_FACING && (!s_cvCameraSmoothTrackingStyle->m_intValue || !CGUnit_C::GetTrackingType())) {
            return 0;
        }
    }

    return !this->CanSmoothTargetFacing(ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__));
}

// VERIFY: 76fb08be manual
// OFFSET: 0x00602680
BOOL CGCamera::CanSmoothYaw(float yawMin, float yawMax) {
    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (!target || (this->m_state & STATE_FLAGS::STATE_FREE_LOOK) || !s_cvCameraSmoothYaw->m_intValue) {
        return 0;
    }

    if (this->m_ignoreFacingRefs <= 0) {
        return yawMin > this->m_yaw || yawMax < this->m_yaw;
    }

    float facing;

    if (target->m_obj->m_type & TYPE_UNIT) {
        CGUnit_C* unit = static_cast<CGUnit_C*>(target);

        if (this->m_state & STATE_FLAGS::STATE_TRACKING) {
            facing = CGUnit_C::GetTrackingTurn();
        } else {
            unit->UpdateSmoothFacing(nullptr);
            facing = this->GetChaseFacing(unit);
        }
    } else {
        facing = target->GetFacing();
    }

    return fnotequal(this->m_yaw, facing);
}

// VERIFY: e499a980 manual
// OFFSET: 0x00602760
void CGCamera::SmoothFreeLook(CGInputControl* input, int32_t idle) {
    if (!input) {
        return;
    }

    uint32_t reasons = 0;

    if (this->m_state & STATE_FLAGS::STATE_UNCONTROLLED) {
        reasons = CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_FEAR);
    }

    uint32_t flags = input->m_flags;

    if (((flags & INPUT_TURN_PLAYER_MASK) && !(flags & INPUT_PLAYER_LOOK_MASK)) || (flags & INPUT_PLAYER_LOOK_MASK)) {
        reasons |= CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_TURN);
    }

    if ((flags & INPUT_STRAFE_PLAYER_MASK) || ((flags & INPUT_PLAYER_LOOK_MASK) && (flags & INPUT_TURN_PLAYER_MASK))) {
        reasons |= CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_STRAFE);
    }

    if ((flags & INPUT_MOVE_WITH_AUTORUN_MASK) || ((flags & INPUT_TURN_PLAYER) && (flags & INPUT_TURN_CAMERA))) {
        reasons |= CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_MOVE);
    }

    if (this->m_state & STATE_FLAGS::STATE_TRACKING) {
        if (CGUnit_C::GetTrackingType() == TRACKTYPE_FOLLOW && !(this->m_flags & FLAGS::FLAG_AUTO_INTERACT)) {
            reasons |= CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_MOVE);
        } else {
            reasons |= CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_TRACK);
        }
    }

    if (idle) {
        reasons |= CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_STOP);
    }

    flags = input->m_flags;

    if (!(flags & INPUT_MOVE_WITH_AUTORUN_MASK) && !(flags & INPUT_STRAFE_PLAYER_MASK) && (!(flags & INPUT_PLAYER_LOOK_MASK) || !(flags & INPUT_TURN_PLAYER_MASK)) && (!(flags & INPUT_TURN_PLAYER_MASK) || (flags & INPUT_PLAYER_LOOK_MASK)) && !(flags & INPUT_TRACKING_MASK)) {
        reasons |= CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_IDLE);
    }

    this->m_state &= ~STATE_FLAGS::STATE_FREE_LOOK_FACING;
    reasons &= CAMERA_SMOOTH_STATE_ALL_BITS;

    if (!reasons || !this->IsCustomViewSmoothingActive()) {
        return;
    }

    uint32_t time = OsGetAsyncTimeMs();
    uint32_t style;

    if (reasons & (CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_TRACK) | CAMERA_SMOOTH_STATE_BIT(CAMERA_SMOOTH_STATE_FEAR))) {
        if (this->m_vehicleTrackingStyle == CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_IGNORE_FACING) {
            style = CAMERA_SMOOTH_STYLE_NEVER;
        } else if (this->m_vehicleTrackingStyle == CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_FOLLOW_FACING) {
            style = CAMERA_SMOOTH_STYLE_SPLINE;
        } else {
            style = s_cvCameraSmoothTrackingStyle->m_intValue;
        }
    } else {
        style = s_cvCameraSmoothStyle->m_intValue;
    }

    float smoothState[NUM_CAMERA_SMOOTH_PARAMS];

    for (int32_t state = NUM_CAMERA_SMOOTH_STATES; state-- > 0;) {
        if (!((1 << state) & reasons) || style >= NUM_CAMERA_SMOOTH_STYLES || static_cast<uint32_t>(state) >= NUM_CAMERA_SMOOTH_STATES) {
            continue;
        }

        smoothState[CAMERA_SMOOTH_PARAM_DELAY] = s_cvCameraSmoothState[style][state][CAMERA_SMOOTH_PARAM_DELAY]->m_floatValue;

        if (smoothState[CAMERA_SMOOTH_PARAM_DELAY] < 0.0f) {
            smoothState[CAMERA_SMOOTH_PARAM_DELAY] = 0.0f;
        } else if (smoothState[CAMERA_SMOOTH_PARAM_DELAY] >= 100.0f) {
            smoothState[CAMERA_SMOOTH_PARAM_DELAY] = 99.0f;
        }

        smoothState[CAMERA_SMOOTH_PARAM_FACTOR] = s_cvCameraSmoothState[style][state][CAMERA_SMOOTH_PARAM_FACTOR]->m_floatValue;

        if (smoothState[CAMERA_SMOOTH_PARAM_FACTOR] < 0.0f) {
            smoothState[CAMERA_SMOOTH_PARAM_FACTOR] = 0.0f;
        } else if (smoothState[CAMERA_SMOOTH_PARAM_FACTOR] >= 100.0f) {
            smoothState[CAMERA_SMOOTH_PARAM_FACTOR] = 99.0f;
        }

        break;
    }

    float viewData[NUM_CAMERA_VIEW_DATA][NUM_CAMERA_SMOOTH_PARAMS];

    for (uint32_t view = NUM_CAMERA_VIEW_DATA; view-- > 0;) {
        if (style >= NUM_CAMERA_SMOOTH_STYLES || view >= NUM_CAMERA_VIEW_DATA) {
            continue;
        }

        for (int32_t i = NUM_CAMERA_SMOOTH_PARAMS; i-- > 0;) {
            viewData[view][i] = s_cvCameraSmoothViewData[style][view][i]->m_floatValue;

            switch (i) {
                case CAMERA_SMOOTH_PARAM_DELAY:
                    viewData[view][CAMERA_SMOOTH_PARAM_DELAY] = viewData[view][CAMERA_SMOOTH_PARAM_DELAY] + smoothState[CAMERA_SMOOTH_PARAM_DELAY];
                    break;
                case CAMERA_SMOOTH_PARAM_FACTOR:
                    viewData[view][CAMERA_SMOOTH_PARAM_FACTOR] = viewData[view][CAMERA_SMOOTH_PARAM_FACTOR] * smoothState[CAMERA_SMOOTH_PARAM_FACTOR];
                    break;
                default:
                    STORM_ASSERT(!"Unknown smooth data");
                    break;
            }

            if (s_smoothViewDataMin[i] > viewData[view][i]) {
                viewData[view][i] = s_smoothViewDataMin[i];
            }

            if (s_smoothViewDataMax[i] <= viewData[view][i]) {
                viewData[view][i] = s_smoothViewDataMax[i] - 1.0f;
            }
        }
    }

    float pitchMin = s_cvCameraPitchSmoothMin->m_floatValue * DEG_TO_RAD;
    float pitchMax = s_cvCameraPitchSmoothMax->m_floatValue * DEG_TO_RAD;
    float yawMin = s_cvCameraYawSmoothMin->m_floatValue * DEG_TO_RAD;
    float yawMax = DEG_TO_RAD * s_cvCameraYawSmoothMax->m_floatValue;

    int32_t smoothPitch = this->ShouldSmoothPitch(pitchMin, pitchMax);
    int32_t smoothTarget = this->CanSmoothTarget();
    int32_t smoothYaw = this->CanSmoothYaw(yawMin, yawMax);
    float rate = 0.0f;

    if (smoothPitch) {
        if (viewData[CAMERA_VIEW_DATA_PITCH][CAMERA_SMOOTH_PARAM_FACTOR] == 0.0f) {
            this->CancelSmoothPitch();
            smoothPitch = 0;
        } else {
            float pitch = this->m_views[this->m_viewIndex].m_pitch;

            if (pitchMin > this->m_pitch) {
                pitch = pitchMin;
            }

            if (pitchMax < this->m_pitch) {
                pitch = pitchMax;
            }

            smoothPitch = this->SetDesiredPitchAngle(pitch, viewData[CAMERA_VIEW_DATA_PITCH][CAMERA_SMOOTH_PARAM_DELAY], viewData[CAMERA_VIEW_DATA_PITCH][CAMERA_SMOOTH_PARAM_FACTOR], time);

            if (smoothPitch && this->m_smoothPitch.m_rate >= 0.0f) {
                rate = this->m_smoothPitch.m_rate;
            }
        }
    }

    if (smoothTarget) {
        if (smoothState[CAMERA_SMOOTH_PARAM_FACTOR] == 0.0f) {
            this->CancelSmoothTargetOffset();
            smoothTarget = 0;
        } else {
            smoothTarget = this->SetDesiredTargetOffset(0.0f, smoothState[CAMERA_SMOOTH_PARAM_DELAY], smoothState[CAMERA_SMOOTH_PARAM_FACTOR], time);

            if (smoothTarget && rate <= this->m_smoothTargetOffset.m_rate) {
                rate = this->m_smoothTargetOffset.m_rate;
            }
        }
    }

    if (smoothYaw) {
        if (0.0f == viewData[CAMERA_VIEW_DATA_YAW][CAMERA_SMOOTH_PARAM_FACTOR]) {
            this->CancelSmoothYaw();
            smoothYaw = 0;
        } else {
            float base = this->m_views[this->m_viewIndex].m_yaw;
            float yaw = base;

            if (this->m_ignoreFacingRefs <= 0) {
                if (yawMin > this->m_yaw) {
                    yaw = yawMin;
                }

                if (yawMax < this->m_yaw) {
                    yaw = yawMax;
                }
            } else {
                CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

                if (target && (target->m_obj->m_type & TYPE_UNIT)) {
                    CGUnit_C* unit = static_cast<CGUnit_C*>(target);

                    if (this->m_state & STATE_FLAGS::STATE_TRACKING) {
                        yaw = CMath::normalizeangle0to2pi_(CGUnit_C::GetTrackingTurn() + base);
                    } else {
                        unit->UpdateSmoothFacing(nullptr);

                        if (input->m_facingOverrideActive) {
                            yaw = CMath::normalizeangle0to2pi_(input->m_facingOverride + base);
                        } else {
                            yaw = CMath::normalizeangle0to2pi_(this->GetChaseFacing(unit) + base);
                        }
                    }
                } else {
                    yaw = CMath::normalizeangle0to2pi_(target->GetFacing() + base);
                }
            }

            smoothYaw = this->SetDesiredYawAngle(yaw, viewData[CAMERA_VIEW_DATA_YAW][CAMERA_SMOOTH_PARAM_DELAY], viewData[CAMERA_VIEW_DATA_YAW][CAMERA_SMOOTH_PARAM_FACTOR], time);

            if (smoothYaw && rate <= this->m_smoothYaw.m_rate) {
                rate = this->m_smoothYaw.m_rate;
            }
        }
    }

    float minTime = s_cvCameraSmoothTimeMin->m_floatValue;
    float maxTime = s_cvCameraSmoothTimeMax->m_floatValue;

    if (rate >= minTime) {
        minTime = rate;
    }

    if (minTime <= maxTime) {
        maxTime = minTime;
    }

    if (smoothYaw) {
        this->m_smoothYaw.m_rate = maxTime;
    }

    if (smoothPitch) {
        this->m_smoothPitch.m_rate = maxTime;
    }

    if (smoothTarget) {
        this->m_smoothTargetOffset.m_rate = maxTime;
    }
}

// VERIFY: 3503b548 manual
// OFFSET: 0x006061D0
C3Vector CGCamera::BumpCameraPositionFromLiquid(const C3Vector& target, float distance, const C3Vector& position) {
    C3Vector result = position;

    if (!(0.0f < distance)) {
        return result;
    }

    C3Vector start = C3Vector(position.x, position.y, position.z + 0.22222222f);
    C3Vector end = C3Vector(position.x, position.y, position.z - 0.22222222f);
    float hitDistance = 1.0f;
    C3Vector hit = C3Vector(0.0f, 0.0f, 0.0f);

    if (World::Intersect(start, end, &hit, &hitDistance, WORLD_QUERY_LIQUID, nullptr)) {
        result = hit;

        if (result.z < position.z) {
            result.z = result.z + 0.22222222f;
        } else {
            result.z = result.z - 0.22222222f;
        }

        if (this->GetCameraDistance(distance, result, target, WORLD_QUERY_COLLISION_MASK | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_WMO_CAMERA)) {
            C3Vector forward = this->Forward();
            this->RotateOffsetByRoll(forward);
            result = C3Vector(target.x - forward.x * distance, target.y - forward.y * distance, target.z - forward.z * distance);
        }
    }

    s_lastLiquidBumpPitch = this->m_pitch;
    return result;
}

// VERIFY: 6643b868 manual
// OFFSET: 0x00602F30
void CGCamera::RunBobs(C3Vector& offset) {
    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_UNIT, __FILE__, __LINE__));

    if (!unit || !this->IsBobbingAllowed(unit)) {
        return;
    }

    float facing = this->m_vehicleCamera ? this->m_vehicleCamera->m_facing : unit->m_smoothTarget.m_value;
    float horizontal = s_cameraBobHorizontalAmplitude * 0.027777778f;
    float vertical = 0.027777778f * s_cameraBobVerticalAmplitude;
    float frequency = s_cameraBobFrequency;
    float speed = unit->m_movement->GetBaseSpeed(0) * 0.14285715f;

    if (0.5f > speed) {
        speed = 0.5f;
    } else if (1.5f <= speed) {
        speed = 1.5f;
    }

    frequency = speed * frequency;
    float time = static_cast<float>(OsGetAsyncTimeMs() - this->m_bobTime) * 0.001f;
    float sway = std::sin(time * frequency * TWO_PI) * horizontal;
    float angle = facing + HALF_PI;
    float c = std::cos(angle);
    float s = std::sin(angle);
    offset.x = c * sway;
    offset.y = sway * s;
    offset.z = std::sin((frequency + frequency) * time * TWO_PI) * vertical;
}

// VERIFY: e7e240bc manual
// OFFSET: 0x00602EB0
void CGCamera::UpdateUncontrolledState(int32_t uncontrolled) {
    if (uncontrolled) {
        if (!(this->m_state & STATE_FLAGS::STATE_UNCONTROLLED)) {
            this->IncIgnoreFacing();
            this->m_state = (this->m_state & ~(STATE_FLAGS::STATE_UNCONTROLLED | STATE_FLAGS::STATE_FREE_LOOK_FACING)) | STATE_FLAGS::STATE_UNCONTROLLED;
        }

        this->SmoothFreeLook(CGInputControl::GetActive(), 0);
    }

    if ((this->m_state & STATE_FLAGS::STATE_UNCONTROLLED) && !uncontrolled) {
        this->DecIgnoreFacing();
        this->m_state &= ~(STATE_FLAGS::STATE_UNCONTROLLED | STATE_FLAGS::STATE_FREE_LOOK_FACING);
        this->SmoothFreeLook(CGInputControl::GetActive(), 0);
    }
}

// VERIFY: 13ff6f44 manual
// OFFSET: 0x00605D60
uint32_t CGCamera::CollideCameraWithWorld(const C3Vector& target, float& distance, float& height, const C3Vector& offset, float liquid, float& extent) {
    extent = 1.0f;
    uint32_t result = STATE_FLAGS::STATE_NONE;
    distance = this->m_distance < this->m_smoothDistance.m_target ? this->m_smoothDistance.m_target : this->m_distance;
    height = this->m_height < this->m_smoothHeight.m_target ? this->m_smoothHeight.m_target : this->m_height;
    uint32_t state = this->m_state;

    if (state & STATE_FLAGS::STATE_TELESCOPE) {
        distance = this->m_distance;
        return STATE_FLAGS::STATE_NONE;
    }

    uint32_t flags = s_cameraWaterCollision->m_intValue ? (WORLD_QUERY_COLLISION_MASK | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_WMO_CAMERA | WORLD_QUERY_LIQUID) : (WORLD_QUERY_COLLISION_MASK | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_WMO_CAMERA);
    float minHeight = 0.83333331f;
    float maxHeight = this->m_height;

    if (height - this->m_clipRange.l > 0.00000095367432f) {
        if (flags & WORLD_QUERY_LIQUID_MASK) {
            if (state & STATE_FLAGS::STATE_LIQUID_SURFACED) {
                minHeight = liquid + 0.22222222f;

                if (!(minHeight < maxHeight)) {
                    maxHeight = minHeight;
                }
            } else if (state & STATE_FLAGS::STATE_LIQUID_SUBMERGED) {
                maxHeight = liquid - 0.83333331f;

                if (maxHeight <= 0.83333331f) {
                    maxHeight = 0.83333331f;
                }
            }
        }

        C3Vector start = C3Vector(target.x, target.y, target.z + minHeight);
        height = height - minHeight;
        height = height + this->m_flyingMountHeight;

        if (!(0.11111111f < height)) {
            height = 0.11111111f;
        }

        C3Vector hit = C3Vector(0.0f, 0.0f, 0.0f);
        float probe = height;
        C3Vector end = C3Vector(target.x, target.y, start.z + height);
        float hitDistance = 1.0f;

        if (World::Intersect(start, end, &hit, &hitDistance, flags, nullptr)) {
            extent = hitDistance;
            result = STATE_FLAGS::STATE_HEIGHT_COLLISION;
            height = hitDistance * height;
        }

        if (std::fabs(probe - height) >= 0.00000023841858f) {
            height = height - 0.11111111f;

            if (height <= 0.11111111f) {
                height = 0.11111111f;
            }
        }

        height = height + minHeight;
        height = height - this->m_flyingMountHeight;
        CGObject_C* object = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

        if (object && (object->m_obj->m_type & TYPE_UNIT)) {
            float collisionHeight = static_cast<CGUnit_C*>(object)->m_movementData.m_collisionHeight;
            float minimum = object->m_obj->m_guid == ClntObjMgrGetActivePlayer() && CGBarberShop::IsEnabled() ? collisionHeight : collisionHeight * 0.75f;

            if (!(minimum <= height)) {
                height = minimum;
            }
        }
    }

    if (!(minHeight <= height)) {
        height = minHeight;
    }

    if (maxHeight < height) {
        height = maxHeight;
    }

    C3Vector base = C3Vector(target.x, target.y, height + target.z);
    float original = distance;

    if (distance - this->m_clipRange.l > 0.00000095367432f) {
        C3Vector hit = C3Vector(0.0f, 0.0f, 0.0f);
        C3Vector forward = this->Forward();
        C3Vector end = C3Vector(base.x - forward.x * distance, base.y - forward.y * distance, base.z - forward.z * distance);

        if (std::fabs(this->m_flyingMountHeight) >= 0.00000023841858f) {
            float lift = this->m_flyingMountHeight;
            C3Vector up = this->Up();
            end.x = up.x * lift * extent + end.x;
            end.y = up.y * lift * extent + end.y;
            end.z = up.z * lift * extent + end.z;
        }

        float hitDistance = 1.0f;

        if (World::Intersect(base, end, &hit, &hitDistance, flags, nullptr)) {
            result |= STATE_FLAGS::STATE_DISTANCE_COLLISION;
            distance = distance * hitDistance;
        }

        if (0.00000095367432f < distance) {
            C3Vector position = this->GetCameraPosition(base, distance, offset);

            if (this->GetCameraDistance(distance, position, base, flags)) {
                result |= STATE_FLAGS::STATE_DISTANCE_COLLISION;
            }

            if (fnotequal(original, distance)) {
                distance = distance - 0.11111111f;

                if (!(0.0f < distance)) {
                    distance = 0.0f;
                }
            }
        }
    }

    if (this->m_distance < distance) {
        distance = this->m_distance;
    }

    return result;
}


// VERIFY: fd0b92f6 manual
// OFFSET: 0x00603D30
void CGCamera::UpdateTargetSmoothing(CGObject_C* target, uint32_t time) {
    if (this->HasTargetOffset()) {
        float t = (time - this->m_bobTime) * 0.001f / this->m_bobDuration;

        if (t < 1.0f) {
            this->m_bobOffset.x = OrganicSmooth(this->m_bobStart.x, 0.0f, t);
            this->m_bobOffset.y = OrganicSmooth(this->m_bobStart.y, 0.0f, t);
            this->m_bobOffset.z = OrganicSmooth(this->m_bobStart.z, 0.0f, t);
        } else {
            this->m_bobOffset.x = 0.0f;
            this->m_bobOffset.y = 0.0f;
            this->m_bobOffset.z = 0.0f;
        }
    }

    if (fabsf(this->m_smoothFoV.m_target - this->m_targetFov) < 2.3841858e-7f) {
        this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_FOV;
        this->m_smoothFoV.m_target = this->m_targetFov;
        this->m_smoothFoV.m_startTimeMs = 0;
        this->m_smoothFoV.m_rate = 0.0f;
    } else if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_FOV) && static_cast<int32_t>(time - this->m_smoothFoV.m_startTimeMs) >= 0) {
        float t = (time - this->m_smoothFoV.m_startTimeMs) * 0.001f / this->m_smoothFoV.m_rate;
        this->m_targetFov = t < 1.0f ? OrganicSmooth(this->m_smoothFoV.m_startValue, this->m_smoothFoV.m_target, t) : this->m_smoothFoV.m_target;
    }

    if (fabsf(this->m_smoothDistance.m_target - this->m_distance) < 2.3841858e-7f) {
        this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_DISTANCE;
        this->m_smoothDistance.m_target = this->m_distance;
        this->m_smoothDistance.m_startTimeMs = 0;
        this->m_smoothDistance.m_rate = 0.0f;
    } else if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_DISTANCE) && static_cast<int32_t>(time - this->m_smoothDistance.m_startTimeMs) >= 0) {
        float t = (time - this->m_smoothDistance.m_startTimeMs) * 0.001f / this->m_smoothDistance.m_rate;
        this->m_distance = t < 1.0f ? OrganicSmooth(this->m_smoothDistance.m_startValue, this->m_smoothDistance.m_target, t) : this->m_smoothDistance.m_target;
    }

    if (fabsf(this->m_smoothHeight.m_target - this->m_height) < 2.3841858e-7f) {
        this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_HEIGHT;
        this->m_smoothHeight.m_target = this->m_height;
        this->m_smoothHeight.m_startTimeMs = 0;
        this->m_smoothHeight.m_rate = 0.0f;
    } else if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_HEIGHT) && static_cast<int32_t>(time - this->m_smoothHeight.m_startTimeMs) >= 0) {
        float t = (time - this->m_smoothHeight.m_startTimeMs) * 0.001f / this->m_smoothHeight.m_rate;
        this->m_height = t < 1.0f ? OrganicSmooth(this->m_smoothHeight.m_startValue, this->m_smoothHeight.m_target, t) : this->m_smoothHeight.m_target;
    }

    if (fabsf(this->m_smoothGroundTilt.m_target - this->m_groundTilt) < 2.3841858e-7f) {
        this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_GROUND_TILT;
        this->m_smoothGroundTilt.m_target = this->m_groundTilt;
        this->m_smoothGroundTilt.m_startTimeMs = 0;
        this->m_smoothGroundTilt.m_rate = 0.0f;
    } else if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_GROUND_TILT) && static_cast<int32_t>(time - this->m_smoothGroundTilt.m_startTimeMs) >= 0) {
        float t = (time - this->m_smoothGroundTilt.m_startTimeMs) * 0.001f / this->m_smoothGroundTilt.m_rate;
        this->m_groundTilt = t < 1.0f ? OrganicSmooth(this->m_smoothGroundTilt.m_startValue, this->m_smoothGroundTilt.m_target, t) : this->m_smoothGroundTilt.m_target;
    }

    if (fabsf(this->m_smoothTargetOffset.m_target - this->m_targetOffset) < 2.3841858e-7f) {
        if (!(this->m_state & STATE_FLAGS::STATE_TELESCOPE_LEAVING)) {
            this->m_smoothTargetOffset.m_target = this->m_targetOffset;
            this->m_smoothTargetOffset.m_startTimeMs = 0;
            this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_TARGET_OFFSET;
            this->m_smoothTargetOffset.m_rate = 0.0f;
        }
    } else if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_TARGET_OFFSET) && static_cast<int32_t>(time - this->m_smoothTargetOffset.m_startTimeMs) >= 0) {
        float t = (time - this->m_smoothTargetOffset.m_startTimeMs) * 0.001f / this->m_smoothTargetOffset.m_rate;
        this->m_targetOffset = t < 1.0f ? OrganicSmooth(this->m_smoothTargetOffset.m_startValue, this->m_smoothTargetOffset.m_target, t) : this->m_smoothTargetOffset.m_target;
    }

    if (fabsf(this->m_smoothPitch.m_target - this->m_pitch) < 2.3841858e-7f) {
        this->CancelSmoothPitch();
    } else if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_PITCH) && static_cast<int32_t>(time - this->m_smoothPitch.m_startTimeMs) >= 0) {
        float t = (time - this->m_smoothPitch.m_startTimeMs) * 0.001f / this->m_smoothPitch.m_rate;
        this->m_pitch = t < 1.0f ? OrganicSmooth(this->m_smoothPitch.m_startValue, this->m_smoothPitch.m_target, t) : this->m_smoothPitch.m_target;
    }

    uint32_t state = this->m_state;

    if ((state & STATE_FLAGS::STATE_TELESCOPE) && (state & STATE_FLAGS::STATE_SMOOTH_YAW)) {
        this->m_smoothYaw.m_startTimeMs = time;
    }

    if (!(state & STATE_FLAGS::STATE_FREE_LOOK) && !(state & STATE_FLAGS::STATE_TELESCOPE)) {
        if (fabsf(this->m_smoothYaw.m_target - this->m_yaw) < 2.3841858e-7f) {
            this->m_smoothYaw.m_target = this->m_yaw;
            this->m_smoothYaw.m_startTimeMs = 0;
            this->m_state = state & ~STATE_FLAGS::STATE_SMOOTH_YAW;
            this->m_smoothYaw.m_rate = 0.0f;
        } else if ((state & STATE_FLAGS::STATE_SMOOTH_YAW) && static_cast<int32_t>(time - this->m_smoothYaw.m_startTimeMs) >= 0) {
            float t = (time - this->m_smoothYaw.m_startTimeMs) * 0.001f / this->m_smoothYaw.m_rate;
            this->m_yaw = t < 1.0f ? OrganicSmooth(this->m_smoothYaw.m_startValue, this->m_smoothYaw.m_target, t) : this->m_smoothYaw.m_target;
        }
    }

    this->ClampPitchAndNormalize();

    if (fabsf(this->m_smoothFlyingHeight.m_target - this->m_flyingMountHeight) < 2.3841858e-7f) {
        this->m_state &= ~STATE_FLAGS::STATE_SMOOTH_FLYING_HEIGHT;
        this->m_smoothFlyingHeight.m_target = this->m_flyingMountHeight;
        this->m_smoothFlyingHeight.m_startTimeMs = 0;
        this->m_smoothFlyingHeight.m_rate = 0.0f;
    } else if ((this->m_state & STATE_FLAGS::STATE_SMOOTH_FLYING_HEIGHT) && static_cast<int32_t>(time - this->m_smoothFlyingHeight.m_startTimeMs) >= 0) {
        float t = (time - this->m_smoothFlyingHeight.m_startTimeMs) * 0.001f / this->m_smoothFlyingHeight.m_rate;
        this->m_flyingMountHeight = t < 1.0f ? OrganicSmooth(this->m_smoothFlyingHeight.m_startValue, this->m_smoothFlyingHeight.m_target, t) : this->m_smoothFlyingHeight.m_target;
    }

    this->CalcTerrainTilt(target, time);
    this->PerformTerrainTilt(target, time, 0);
}

// VERIFY: 471c9dcd manual
// OFFSET: 0x005FF670
static void CreateFrustum(const C44Matrix& proj, const C44Matrix& view, float scale, CWFrustum& frustum, const C3Vector& offset) {
    C3Vector corners[8];
    GxuXformCalcFrustumCorners(view, proj, corners);

    C3Vector center = (corners[1] + corners[0] + corners[2] + corners[3]);
    center.x *= 0.25f;
    center.y *= 0.25f;
    center.z *= 0.25f;

    for (uint32_t i = 0; i < 4; i++) {
        corners[i].x = (corners[i].x - center.x) * scale + center.x;
        corners[i].y = (corners[i].y - center.y) * scale + center.y;
        corners[i].z = (corners[i].z - center.z) * scale + center.z;
    }

    for (uint32_t i = 0; i < 4; i++) {
        corners[i + 4] = offset + corners[i];
    }

    frustum.CalcPlanesFromCorners(corners);
}

// VERIFY: 02fe038b manual
// OFFSET: 0x006057B0
static int32_t CollideWithWorld(CWFrustum& frustum, uint32_t flags, float& hit) {
    if (!flags) {
        return 0;
    }

    // STATIC: 0x00C24E84
    static World::FacetData s_facets;

    s_facets.facets.SetCount(0);
    s_facets.facetIds.m_count = 0;
    World::GetFacets(&frustum, &s_facets, flags, nullptr);

    if (!s_facets.facets.m_count) {
        return 0;
    }

    C44Matrix xform;

    if (!World::NDCXform(&frustum, &xform, false)) {
        return 0;
    }

    int32_t result = 0;

    for (uint32_t i = 0; i < s_facets.facets.m_count; i++) {
        CFacet& facet = s_facets.facets.m_data[i];

        for (uint32_t j = 0; j < 3; j++) {
            facet.vertices[j] = (facet.vertices[j] - frustum.corners[0]) * xform;
        }

        C3Vector** clipped;
        uint32_t count;

        if (World::NDCClip(facet.vertices, 3, &clipped, &count)) {
            result = 1;

            for (uint32_t j = 0; j < count; j++) {
                if (hit < clipped[j]->z) {
                    hit = clipped[j]->z;
                }
            }
        }
    }

    return result;
}

// VERIFY: a4eee95a manual
// OFFSET: 0x006059E0
int32_t CGCamera::GetCameraDistance(float& distance, const C3Vector& position, const C3Vector& target, uint32_t flags) {
    float range = distance - this->m_clipRange.l;

    if (range < 0.001f) {
        distance = 0.0f;
        return 1;
    }

    C3Vector dir = target - position;

    if (dir.SquaredMag() < 0.001f) {
        return 0;
    }

    float inv = 1.0f / CMath::sqrt_(dir.z * dir.z + dir.y * dir.y + dir.x * dir.x);
    C3Vector forward(dir.x * inv, dir.y * inv, dir.z * inv);
    C3Vector up(forward.y * 0.0f - forward.z * 0.0f, forward.z - forward.x * 0.0f, forward.x * 0.0f - forward.y);

    if (up.y * up.y + up.z * up.z + up.x * up.x < 0.001f) {
        up = C3Vector(forward.y * 0.0f - forward.z, forward.z * 0.0f - forward.x * 0.0f, forward.x - forward.y * 0.0f);
    }

    float upInv = 1.0f / CMath::sqrt_(up.z * up.z + up.y * up.y + up.x * up.x);
    up.x *= upInv;
    up.y *= upInv;
    up.z *= upInv;

    C3Vector offset(forward.x * range, forward.y * range, forward.z * range);
    C44Matrix view;
    C44Matrix proj;
    C3Vector at(forward.x + position.x, forward.y + position.y, forward.z + position.z);
    GxuXformCreateLookAtSgCompat(position, at, up, view);
    GxuXformCreateProjection_SG(this->FOV(), this->m_aspect, this->m_clipRange.l, this->m_clipRange.h, proj);

    float hit = 0.0f;
    int32_t collided = 0;
    CWFrustum frustum;
    CreateFrustum(proj, view, 1.0f, frustum, offset);

    if (CollideWithWorld(frustum, flags & WORLD_QUERY_LIQUID_MASK, hit)) {
        collided = 1;
    }

    CreateFrustum(proj, view, 1.75f, frustum, offset);

    if (!CollideWithWorld(frustum, flags & ~WORLD_QUERY_LIQUID_MASK, hit) && !collided) {
        return 0;
    }

    distance -= hit * range;

    if (distance < 0.0f) {
        distance = 0.0f;
    }

    return 1;
}

// VERIFY: fd0d5ecb manual
// OFFSET: 0x006004B0
static int32_t __stdcall ComputeShakeFalloff(const C3Vector& position, const C3Vector& shakePosition, float& amplitude, float start, float startSqr, float max, float maxSqr) {
    float dy = position.y - shakePosition.y;
    float dz = position.z - shakePosition.z;
    float dx = position.x - shakePosition.x;
    float distSqr = dx * dx + dz * dz + dy * dy;

    if (maxSqr < distSqr) {
        return 0;
    }

    if (startSqr < distSqr) {
        amplitude = static_cast<float>(pow(0.699999988079071, (CMath::sqrt_(distSqr) - start) / start)) * amplitude;
    }

    return 1;
}

// VERIFY: 6b01b912 manual
// OFFSET: 0x005FE6C0
void CGCamera::AddShakeOffset(C3Vector& offset, float facing, float amplitude, float time, float frequency, CGCameraShakeType type, float damping, CGCameraDir dir) {
    float value = sinf(frequency * time * TWO_PI) * amplitude;

    if (type == CAMSHAKE_DECAYED_SINE) {
        value = value * expf(-(time * damping));
    }

    if (dir == CAMERA_FORWARD) {
        float c = cosf(facing);
        float s = sinf(facing);
        offset.x = c * value + offset.x;
        offset.y = value * s + offset.y;
    } else if (dir == CAMERA_RIGHT) {
        float angle = facing + HALF_PI;
        float c = cosf(angle);
        float s = sinf(angle);
        offset.x = c * value + offset.x;
        offset.y = value * s + offset.y;
    } else if (dir == CAMERA_UP) {
        offset.z = value + offset.z;
    }
}

// VERIFY: 1bac5159 manual
// OFFSET: 0x00606970
void CGCamera::RunShakes(const C3Vector& position, C3Vector& offset) {
    if (!this->m_cameraShakeList.Head()) {
        return;
    }

    uint32_t now = OsGetAsyncTimeMs();
    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_UNIT, __FILE__, __LINE__));

    if (!unit) {
        return;
    }

    float facing = unit->GetSmoothFacing();
    float amplitudes[NUM_CAMERA_DIRECTIONS] = { 0.0f, 0.0f, 0.0f };
    float times[NUM_CAMERA_DIRECTIONS] = { 0.0f, 0.0f, 0.0f };
    CameraShake* shakes[NUM_CAMERA_DIRECTIONS] = { nullptr, nullptr, nullptr };
    CameraShake* next;

    for (CameraShake* shake = this->m_cameraShakeList.Head(); !this->m_cameraShakeList.IsEnd(shake); shake = next) {
        next = this->m_cameraShakeList.RawNext(shake);
        float time = (now - shake->m_startTime) * 0.001f + shake->m_timeOffset;

        if (time < shake->m_duration) {
            float amplitude = shake->m_amplitude;

            if (ComputeShakeFalloff(position, shake->m_position, amplitude, CAMERASHAKEMINDISTANCE, s_shakeFalloffStartSqr, CAMERASHAKEMAXDISTANCE, s_shakeFalloffMaxSqr) && amplitude > amplitudes[shake->m_dir]) {
                amplitudes[shake->m_dir] = amplitude;
                shakes[shake->m_dir] = shake;
                times[shake->m_dir] = time;
            }
        } else {
            this->m_cameraShakeList.DeleteNode(shake);
        }
    }

    for (uint32_t i = 0; i < NUM_CAMERA_DIRECTIONS; i++) {
        CameraShake* shake = shakes[i];

        if (shake) {
            CGCamera::AddShakeOffset(offset, facing, amplitudes[i], times[i], shake->m_frequency, shake->m_type, shake->m_damping, shake->m_dir);
        }
    }
}

// VERIFY: 1192d076 manual
// OFFSET: 0x006053D0
void CGCamera::SetTelescope(int32_t telescope) {
    if (!telescope) {
        if (this->m_state & STATE_FLAGS::STATE_TELESCOPE) {
            float offset = this->m_smoothTargetOffset.m_target;
            uint32_t time = OsGetAsyncTimeMs();
            this->StartSmoothFoV(0.0f, 0.5f, time);
            this->m_state = (this->m_state & ~(STATE_FLAGS::STATE_TELESCOPE | STATE_FLAGS::STATE_TELESCOPE_ENTERING | STATE_FLAGS::STATE_TELESCOPE_LEAVING)) | STATE_FLAGS::STATE_TELESCOPE_LEAVING;
            this->SetView(this->m_prevViewIndex, VIEW_BLEND_INSTANT, VIEW_TRANSITION_TELESCOPE_LEAVE);
            this->StartSmoothDistance(this->m_preTelescopeDistance, 0.5f, time);

            if (fabsf(this->m_telescopePitchOffset) >= 2.3841858e-7f) {
                this->StartSmoothTargetOffset(offset - this->m_telescopePitchOffset, 0.5f, time);
                this->m_telescopePitchOffset = 0.0f;
            }
        }

        return;
    }

    uint32_t time = OsGetAsyncTimeMs();
    this->SetView(VIEW_FIRST_PERSON, VIEW_BLEND_INSTANT, VIEW_TRANSITION_TELESCOPE_ENTER);
    this->m_state = (this->m_state & ~(STATE_FLAGS::STATE_TELESCOPE | STATE_FLAGS::STATE_TELESCOPE_ENTERING | STATE_FLAGS::STATE_TELESCOPE_LEAVING)) | (STATE_FLAGS::STATE_TELESCOPE | STATE_FLAGS::STATE_TELESCOPE_ENTERING);
    this->StartSmoothFoV(telescope * DEG_TO_RAD - this->m_fov, 0.5f, time);
    this->StartSmoothDistance(0.0f, 0.5f, time);

    if (fabsf(this->m_targetOffset) < 2.3841858e-7f) {
        return;
    }

    CGObject_C* target = ClntObjMgrObjectPtr(this->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (!target) {
        return;
    }

    C33Matrix facing = this->m_facing;
    C3Vector forward = this->Forward();
    C3Vector aim(forward.x * 100.0f + this->m_position.x, this->m_position.y + forward.y * 100.0f, this->m_position.z + forward.z * 100.0f);

    float yaw;
    float pitch;
    float roll;
    this->UpdateTargetFacing(target, yaw, pitch, roll);

    float distance = this->m_distance;
    C3Vector back = this->Forward();
    C3Vector eye(back.x * distance + this->m_position.x, this->m_position.y + back.y * distance, this->m_position.z + back.z * distance);
    this->m_facing = facing;

    C3Vector dir(aim.x - eye.x, aim.y - eye.y, aim.z - eye.z);
    dir.NormalizeSafe();

    float offset = this->m_smoothTargetOffset.m_target;
    this->m_targetOffset = offset;
    float base = offset + this->m_pitch;

    if (this->m_groundTiltRefs <= 0) {
        base = base + this->m_groundTilt;
    }

    float angle = UnwrapAngleToward(0.0f, -atan2f(dir.z, CMath::sqrt_(1.0f - dir.z * dir.z)) - base, -PI, PI);
    this->StartSmoothTargetOffset(angle + offset, 0.5f, time);
    this->m_telescopePitchOffset = angle;
}

// VERIFY: 6665d6c2 auto
// OFFSET: 0x005FF440
void CGCamera::SetPositionAndTargetWithRoll(const C3Vector& position, const C3Vector& target, float roll) {
    C3Vector forward(target.x - position.x, target.y - position.y, target.z - position.z);
    float lengthSqr = forward.z * forward.z + forward.y * forward.y + forward.x * forward.x;

    if (lengthSqr > 2.3841858e-7f) {
        float inv = 1.0f / CMath::sqrt_(lengthSqr);
        forward.x *= inv;
        forward.y *= inv;
        forward.z *= inv;
    }

    float c = cosf(roll);
    float s = sinf(roll);
    C3Vector up(0.0f, s, c);
    this->m_position = position;
    this->SetFacing(forward, up);
}

// VERIFY: beb906c7 auto
// OFFSET: 0x006018C0
int32_t CGCamera::FinishLoadingModel() {
    this->m_state |= STATE_FLAGS::STATE_LOADED;
    this->ResetModelCamera();
    this->m_model->SetAnimating(1);
    C3Vector cameraPos;
    this->GetScene()->Animate(cameraPos);
    HCAMERA camera = this->m_model->GetCameraByIndex(0);

    if (!camera) {
        this->m_model->Release();
        this->m_model = nullptr;
        return 0;
    }

    this->m_modelCameraHandle = reinterpret_cast<HCAMERA>(HandleDuplicate(reinterpret_cast<HOBJECT>(camera)));
    C3Vector position;
    C3Vector target;
    DataMgrGetCoord(reinterpret_cast<HDATAMGR>(this->m_modelCameraHandle), 7, &position);
    DataMgrGetCoord(reinterpret_cast<HDATAMGR>(this->m_modelCameraHandle), 8, &target);
    this->SetPositionAndTargetWithRoll(position, target, DataMgrGetFloat(reinterpret_cast<HDATAMGR>(this->m_modelCameraHandle), 5));
    return 1;
}

// VERIFY: 580b1867 auto
// OFFSET: 0x00601E90
void CGCamera::CalcModelCamera(uint32_t timestamp) {
    if (!(this->m_state & STATE_FLAGS::STATE_LOADED) && !(this->m_model->IsLoaded(0, 0) && this->FinishLoadingModel())) {
        return;
    }

    uint32_t now = OsGetAsyncTimeMs();
    this->m_model->SetAnimating(1);
    this->GetScene()->AdvanceTime(now - this->m_someTime);
    C3Vector cameraPos;
    this->GetScene()->Animate(cameraPos);
    C3Vector position;
    C3Vector target;
    this->m_someTime = now;
    DataMgrGetCoord(reinterpret_cast<HDATAMGR>(this->m_modelCameraHandle), 7, &position);
    DataMgrGetCoord(reinterpret_cast<HDATAMGR>(this->m_modelCameraHandle), 8, &target);
    this->SetPositionAndTargetWithRoll(position, target, DataMgrGetFloat(reinterpret_cast<HDATAMGR>(this->m_modelCameraHandle), 5));
}

// VERIFY: 399367f6 auto
// OFFSET: 0x006038A0
void CGCamera::CommentatorSetViewAndPosition(const C3Vector& position, float facing, float pitch) {
    this->m_views[VIEW_COMMENTATOR].m_distance = 0.0f;
    this->m_views[VIEW_COMMENTATOR].m_yaw = facing;
    this->m_views[VIEW_COMMENTATOR].m_pitch = pitch;
    this->m_position = position;
    this->m_position = position;
    this->SetView(VIEW_COMMENTATOR, VIEW_BLEND_INSTANT, VIEW_TRANSITION_NONE);
}

// VERIFY: fcc9622c auto
// OFFSET: 0x005FF3E0
void CGCamera::RestoreSavedDistancePitch() {
    float distance = s_cvCameraSavedDistance->m_floatValue;

    if (distance < MIN_CAMERA_DIST) {
        distance = MIN_CAMERA_DIST;
    } else if (distance >= MAX_CAMERA_DIST) {
        distance = MAX_CAMERA_DIST;
    }

    this->m_distance = distance;
    this->m_smoothDistance.m_target = distance;

    float pitch = s_cvCameraSavedPitch->m_floatValue * DEG_TO_RAD;
    this->m_pitch = pitch;
    this->m_smoothPitch.m_target = pitch;
}

// VERIFY: e29a855f auto
// OFFSET: 0x004D5EE0
float CGCamera::GetDefaultZoomMinDistance() {
    return 0.0f;
}

// VERIFY: 26a4f582 manual
// OFFSET: 0x00606410
void CGCamera::AddShakeById(int32_t shakeId, const C3Vector* position) {
    CameraShakesRec* shake = g_cameraShakesDB.GetRecord(shakeId);

    if (shake) {
        this->AddShake(*position, shake->m_shakeType, shake->m_direction, shake->m_amplitude * 0.027777778f, shake->m_frequency, shake->m_duration, shake->m_phase, shake->m_coefficient);
    }
}

// VERIFY: 8de48629 auto
// OFFSET: 0x005FFFD0
float CameraEaseInOut(float t) {
    return 0.5f - CMath::cos_(t * PI) * 0.5f;
}

// VERIFY: f1d24674 auto
// OFFSET: 0x006006A0
void CGCamera::UpdateVehicleYawOffset(uint32_t time) {
    float t = static_cast<float>(time - this->m_vehicleYawStartTime) / static_cast<float>(this->m_vehicleYawEndTime - this->m_vehicleYawStartTime);

    if (t > 1.0f) {
        this->m_vehicleYawStartTime = this->m_vehicleYawEndTime;
        this->m_vehicleYawOffset = this->m_vehicleYawTo;
    } else {
        this->m_vehicleYawOffset = CameraEaseInOut(t) * (this->m_vehicleYawTo - this->m_vehicleYawFrom) + this->m_vehicleYawFrom;
    }
}

// VERIFY: 1b6d5b25 auto
// OFFSET: 0x006007B0
void CGCamera::UpdateVehiclePitchOffset(uint32_t time) {
    float t = static_cast<float>(time - this->m_vehiclePitchStartTime) / static_cast<float>(this->m_vehiclePitchEndTime - this->m_vehiclePitchStartTime);

    if (t > 1.0f) {
        this->m_vehiclePitchStartTime = this->m_vehiclePitchEndTime;
        this->m_vehiclePitchOffset = this->m_vehiclePitchTo;
    } else {
        this->m_vehiclePitchOffset = CameraEaseInOut(t) * (this->m_vehiclePitchTo - this->m_vehiclePitchFrom) + this->m_vehiclePitchFrom;
    }
}

// VERIFY: cf40d06b manual
// OFFSET: 0x00605700
void CGCamera::FaceTarget(CGObject_C* target, uint32_t time) {
    if (!target) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (!(this->m_state & STATE_FLAGS::STATE_LOADED) && !this->FinishLoadingTarget(target)) {
        return;
    }

    C3Vector direction(0.0f, 0.0f, 0.0f);
    direction = this->GetSafeWorldPos(target);
    direction.x = direction.x - this->m_position.x;
    direction.y = direction.y - this->m_position.y;
    direction.z = this->m_targetHeightFar + direction.z - this->m_position.z;
    direction.NormalizeSafe();
    this->SetFacing(direction);
}

// VERIFY: 60071b01 auto
// OFFSET: 0x006017E0
static int32_t Script_CameraZoomIn(lua_State* L) {
    STORM_ASSERT(CGInputControl::GetActive());
    uint32_t time = CSimpleTop::GetEventTime();
    double distance = lua_isnumber(L, 1) ? lua_tonumber(L, 1) : 1.0;

    if (CGBarberShop::IsEnabled()) {
        distance *= 0.2f;
    }

    CGWorldFrame::GetActiveCamera()->ZoomIn(static_cast<float>(distance), time, 0.0f);
    return 0;
}

// VERIFY: 2a60fd0e auto
// OFFSET: 0x00601840
static int32_t Script_CameraZoomOut(lua_State* L) {
    STORM_ASSERT(CGInputControl::GetActive());
    uint32_t time = CSimpleTop::GetEventTime();
    double distance = lua_isnumber(L, 1) ? lua_tonumber(L, 1) : 1.0;

    if (CGBarberShop::IsEnabled()) {
        distance *= 0.2f;
    }

    CGWorldFrame::GetActiveCamera()->ZoomOut(static_cast<float>(distance), time, 0.0f);
    return 0;
}

// VERIFY: 1a486e5c manual
// OFFSET: 0x005FF000
static int32_t MoveViewStart(lua_State* L, CGCameraMotion motion) {
    STORM_ASSERT(CGInputControl::GetActive());
    uint32_t time = CSimpleTop::GetEventTime();
    float speed = 1.0f;

    if (lua_isnumber(L, 1)) {
        speed = static_cast<float>(lua_tonumber(L, 1));
    }

    CGWorldFrame::GetActiveCamera()->StartMotion(motion, time, 0, speed);
    return 0;
}

// VERIFY: 833c8351 auto
// OFFSET: 0x005FF080
static int32_t Script_MoveViewInStart(lua_State* L) {
    return MoveViewStart(L, CAMERA_MOVE_IN);
}

static inline int32_t MoveViewStop(CGCameraMotion move) { // (inferred)
    STORM_ASSERT(CGInputControl::GetActive());
    const uint32_t time = CSimpleTop::GetEventTime();
    CGWorldFrame::GetActiveCamera()->StopMotion(move, time);
    return 0;
}

// VERIFY: 5d39c109 manual
// OFFSET: 0x005FF0A0
static int32_t Script_MoveViewInStop(lua_State* L) {
    return MoveViewStop(CAMERA_MOVE_IN);
}

// VERIFY: 6a295394 auto
// OFFSET: 0x005FF0D0
static int32_t Script_MoveViewOutStart(lua_State* L) {
    return MoveViewStart(L, CAMERA_MOVE_OUT);
}

// VERIFY: b4961425 manual
// OFFSET: 0x005FF0F0
static int32_t Script_MoveViewOutStop(lua_State* L) {
    return MoveViewStop(CAMERA_MOVE_OUT);
}

// VERIFY: 12f10ad4 auto
// OFFSET: 0x005FF170
static int32_t Script_MoveViewLeftStart(lua_State* L) {
    return MoveViewStart(L, CAMERA_MOVE_LEFT);
}

// VERIFY: 2c3e8bcb manual
// OFFSET: 0x005FF190
static int32_t Script_MoveViewLeftStop(lua_State* L) {
    return MoveViewStop(CAMERA_MOVE_LEFT);
}

// VERIFY: 7e563174 auto
// OFFSET: 0x005FF120
static int32_t Script_MoveViewRightStart(lua_State* L) {
    return MoveViewStart(L, CAMERA_MOVE_RIGHT);
}

// VERIFY: 3f6208a0 manual
// OFFSET: 0x005FF140
static int32_t Script_MoveViewRightStop(lua_State* L) {
    return MoveViewStop(CAMERA_MOVE_RIGHT);
}

// VERIFY: 57783860 auto
// OFFSET: 0x005FF1C0
static int32_t Script_MoveViewUpStart(lua_State* L) {
    return MoveViewStart(L, CAMERA_MOVE_UP);
}

// VERIFY: a013e6fb manual
// OFFSET: 0x005FF1E0
static int32_t Script_MoveViewUpStop(lua_State* L) {
    return MoveViewStop(CAMERA_MOVE_UP);
}

// VERIFY: f815dfb9 auto
// OFFSET: 0x005FF210
static int32_t Script_MoveViewDownStart(lua_State* L) {
    return MoveViewStart(L, CAMERA_MOVE_DOWN);
}

// VERIFY: 8438c7a5 manual
// OFFSET: 0x005FF230
static int32_t Script_MoveViewDownStop(lua_State* L) {
    return MoveViewStop(CAMERA_MOVE_DOWN);
}

// VERIFY: 4cdf1c55 auto
// OFFSET: 0x006039B0
static int32_t Script_SetView(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetView(viewModeIndex)");
        return 0;
    }

    int32_t view = static_cast<int32_t>(lua_tonumber(L, 1));

    if (view >= CGCamera::VIEW_THIRD_PERSON_A && view <= CGCamera::VIEW_THIRD_PERSON_E) {
        CGWorldFrame::GetActiveCamera()->SetView(view, s_cvCameraViewBlendStyle->m_intValue, CGCamera::VIEW_TRANSITION_NONE);
    }

    return 0;
}

// VERIFY: 9e9f4da1 auto
// OFFSET: 0x005FF260
static int32_t Script_SaveView(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SaveView(viewModeIndex)");
        return 0;
    }

    int32_t view = static_cast<int32_t>(lua_tonumber(L, 1));

    if (view >= CGCamera::VIEW_THIRD_PERSON_A && view <= CGCamera::VIEW_THIRD_PERSON_E) {
        CGWorldFrame::GetActiveCamera()->CreateViewFromCamera(view);
    }

    return 0;
}

// VERIFY: 2c84a3e5 auto
// OFFSET: 0x00604C80
static int32_t Script_ResetView(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ResetView(viewModeIndex)");
        return 0;
    }

    int32_t view = static_cast<int32_t>(lua_tonumber(L, 1));

    if (view >= CGCamera::VIEW_THIRD_PERSON_A && view <= CGCamera::VIEW_THIRD_PERSON_E) {
        CGWorldFrame::GetActiveCamera()->ResetView(view);
    }

    return 0;
}

// VERIFY: 62f6a98c auto
// OFFSET: 0x00604CE0
static int32_t Script_NextView(lua_State* L) {
    CGCamera* camera = CGWorldFrame::GetActiveCamera();
    int32_t view = camera->m_viewIndex;

    if (view < CGCamera::VIEW_THIRD_PERSON_E) {
        camera->SetView(view + 1, s_cvCameraViewBlendStyle->m_intValue, CGCamera::VIEW_TRANSITION_NONE);
    }

    return 0;
}

// VERIFY: 7e911a30 manual
// OFFSET: 0x00604D10
static int32_t Script_PrevView(lua_State* L) {
    CGCamera* camera = CGWorldFrame::GetActiveCamera();
    int32_t view = camera->m_viewIndex;

    if (view > CGCamera::VIEW_THIRD_PERSON_A) {
        camera->SetView(view - 1, s_cvCameraViewBlendStyle->m_intValue, CGCamera::VIEW_TRANSITION_NONE);
    }

    return 0;
}

// VERIFY: 9859ab0a auto
// OFFSET: 0x005FF2C0
static int32_t Script_FlipCameraYaw(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: FlipCameraYaw(degrees)");
        return 0;
    }

    float degrees = static_cast<float>(lua_tonumber(L, 1));
    CGCamera* camera = CGWorldFrame::GetActiveCamera();
    camera->m_yawOffset = degrees * DEG_TO_RAD + camera->m_yawOffset;
    return 0;
}

// VERIFY: a2394a6a auto
// OFFSET: 0x006018A0
static int32_t Script_VehicleCameraZoomIn(lua_State* L) {
    return Script_CameraZoomIn(L);
}

// VERIFY: e94d57e0 auto
// OFFSET: 0x006018B0
static int32_t Script_VehicleCameraZoomOut(lua_State* L) {
    return Script_CameraZoomOut(L);
}

// STATIC: 0x00AD2060
static FrameScript_Method s_ScriptFunctions[] = {
    { "CameraZoomIn", &Script_CameraZoomIn },
    { "CameraZoomOut", &Script_CameraZoomOut },
    { "MoveViewInStart", &Script_MoveViewInStart },
    { "MoveViewInStop", &Script_MoveViewInStop },
    { "MoveViewOutStart", &Script_MoveViewOutStart },
    { "MoveViewOutStop", &Script_MoveViewOutStop },
    { "MoveViewLeftStart", &Script_MoveViewLeftStart },
    { "MoveViewLeftStop", &Script_MoveViewLeftStop },
    { "MoveViewRightStart", &Script_MoveViewRightStart },
    { "MoveViewRightStop", &Script_MoveViewRightStop },
    { "MoveViewUpStart", &Script_MoveViewUpStart },
    { "MoveViewUpStop", &Script_MoveViewUpStop },
    { "MoveViewDownStart", &Script_MoveViewDownStart },
    { "MoveViewDownStop", &Script_MoveViewDownStop },
    { "SetView", &Script_SetView },
    { "SaveView", &Script_SaveView },
    { "ResetView", &Script_ResetView },
    { "NextView", &Script_NextView },
    { "PrevView", &Script_PrevView },
    { "FlipCameraYaw", &Script_FlipCameraYaw },
    { "VehicleCameraZoomIn", &Script_VehicleCameraZoomIn },
    { "VehicleCameraZoomOut", &Script_VehicleCameraZoomOut },
};

// VERIFY: bb9ee072 auto
// OFFSET: 0x005FE2C0
void CameraRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: cfd72b5f auto
// OFFSET: 0x005FE2F0
void CameraUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}

// STATIC: 0x00C24970
CVar* s_cvCameraSmoothTimeMax;

// STATIC: 0x00C24974
CVar* s_cvCameraSmoothTimeMin;

// STATIC: 0x00C24978
CVar* s_cvCameraYawSmoothMax;

// STATIC: 0x00C2497C
CVar* s_cvCameraYawSmoothMin;

// STATIC: 0x00C24980
CVar* s_cvCameraPitchSmoothMax;

// STATIC: 0x00C24984
CVar* s_cvCameraPitchSmoothMin;

// STATIC: 0x00C24988
CVar* s_cvCameraDistanceMaxFactor;

// STATIC: 0x00C2498C
CVar* s_cvCameraDistanceMax;

// STATIC: 0x00C24990
CVar* s_cvCameraSubmergeFinalPitch;

// STATIC: 0x00C24994
CVar* s_cvCameraSurfaceFinalPitch;

// STATIC: 0x00C24998
CVar* s_cvCameraSubmergePitch;

// STATIC: 0x00C2499C
CVar* s_cvCameraSurfacePitch;

// STATIC: 0x00C249A0
CVar* s_cvCameraDive;

// STATIC: 0x00C249A4
CVar* s_cvCameraPivotDYMin;

// STATIC: 0x00C249A8
CVar* s_cvCameraPivotDXMax;

// STATIC: 0x00C249AC
CVar* s_cvCameraPivot;

// STATIC: 0x00C249B0
CVar* s_cvCameraHeightIgnoreStandState;

// STATIC: 0x00C249B4
CVar* s_cameraWaterCollision;

// STATIC: 0x00C249B8
CVar* s_cvCameraTerrainTiltTimeMax;

// STATIC: 0x00C249BC
CVar* s_cvCameraTerrainTiltTimeMin;

// STATIC: 0x00C249C0
CVar* s_cvCameraTerrainTiltState[NUM_CAMERA_SMOOTH_STYLES][NUM_CAMERA_TERRAIN_TILT_STATES][NUM_CAMERA_TERRAIN_TILT_PARAMS];

// STATIC: 0x00C24C18
CVar* s_cvCameraTerrainTilt;

// STATIC: 0x00C24C1C
CVar* s_cvCameraSmoothStyle;

// STATIC: 0x00C24C20
CVar* s_cvCameraSmoothViewData[NUM_CAMERA_SMOOTH_STYLES][NUM_CAMERA_VIEW_DATA][NUM_CAMERA_SMOOTH_PARAMS];

// STATIC: 0x00C24C98
CVar* s_cvCameraSmoothState[NUM_CAMERA_SMOOTH_STYLES][NUM_CAMERA_SMOOTH_STATES][NUM_CAMERA_SMOOTH_PARAMS];

// STATIC: 0x00C24DB0
CVar* s_cvCameraSmoothYaw;

// STATIC: 0x00C24DB4
CVar* s_cvCameraSmoothTrackingStyle;

// STATIC: 0x00C24DB8
CVar* s_cvCameraSmoothPitch;

// STATIC: 0x00C24DBC
CVar* s_cameraSmooth;

// STATIC: 0x00C24DC0
CVar* s_cvCameraCustomViewSmoothing;

// STATIC: 0x00C24DC4
CVar* s_cvCameraView;

// STATIC: 0x00C24DC8
CVar* s_cvCameraViewData[CGCamera::MAX_CAMERA_VIEWS][NUM_CAMERA_VIEW_DATA];

// STATIC: 0x00C24E28
CVar* s_cvCameraViewBlendStyle;

// STATIC: 0x00C24E2C
CVar* s_cvCameraFlyingMountHeightSmoothSpeed;

// STATIC: 0x00C24E30
CVar* s_cvCameraYawSmoothSpeed;

// STATIC: 0x00C24E34
CVar* s_cvCameraTargetSmoothSpeed;

// STATIC: 0x00C24E38
CVar* s_cvCameraPitchSmoothSpeed;

// STATIC: 0x00C24E3C
CVar* s_cvCameraHeightSmoothSpeed;

// STATIC: 0x00C24E40
CVar* s_cvCameraGroundSmoothSpeed;

// STATIC: 0x00C24E44
CVar* s_cvCameraFoVSmoothSpeed;

// STATIC: 0x00C24E48
CVar* s_cvCameraDistanceSmoothSpeed;

// STATIC: 0x00C24E4C
CVar* s_cvCameraBobbingSmoothSpeed;

// STATIC: 0x00C24E50
CVar* s_cvCameraYawMoveSpeed;

// STATIC: 0x00C24E54
CVar* s_cvCameraPitchMoveSpeed;

// STATIC: 0x00C24E58
CVar* s_cvCameraDistanceMoveSpeed;

// STATIC: 0x00C24E5C
float s_cameraBobFrequency;

// STATIC: 0x00C24E60
float s_cameraBobVerticalAmplitude;

// STATIC: 0x00C24E64
float s_cameraBobHorizontalAmplitude;

// STATIC: 0x00C24E68
CVar* s_cvCameraBobbing;

// STATIC: 0x00C24E6C
CVar* s_cvMouseInvertPitch;

// STATIC: 0x00C24E70
CVar* s_cvMouseInvertYaw;

// STATIC: 0x00C24E74
CVar* s_cvCameraSavedPitch;

// STATIC: 0x00C24E78
CVar* s_cvCameraSavedVehicleDistance;

// STATIC: 0x00C24E7C
CVar* s_cvCameraSavedDistance;

// STATIC: 0x00AD1B54
static const char* s_cameraViewNames[CGCamera::MAX_CAMERA_VIEWS] = { "", "A", "B", "C", "D", "E", "Com", "Barber Shop" };

// STATIC: 0x00AD1B74
static const char* s_cameraViewDataNames[NUM_CAMERA_VIEW_DATA] = { "Distance", "Pitch", "Yaw" };

// STATIC: 0x00AD1B8C
static const char* s_defaultCameraViewBlendStyle = "1";

// STATIC: 0x00AD1B90
static const char* s_defaultCameraView = "2";

// STATIC: 0x00AD1B94
static const char* s_cameraSmoothStyleNames[NUM_CAMERA_SMOOTH_STYLES] = { "Never", "Smart", "Always", "Spline", "Smarter" };

// STATIC: 0x00AD1C08
static const char* s_cameraSmoothParamNames[NUM_CAMERA_SMOOTH_PARAMS] = { "Delay", "Factor" };

// STATIC: 0x00AD1C10
static const char* s_cameraSmoothStateNames[NUM_CAMERA_SMOOTH_STATES] = { "Idle", "Stop", "Track", "Move", "Strafe", "Turn", "Fear" };

// STATIC: 0x00AD1C2C
static const char* s_defaultCameraSmoothStyle = "4";

// STATIC: 0x00AD1C30
static const char* s_cameraSmoothStateDefaults[NUM_CAMERA_SMOOTH_STYLES][NUM_CAMERA_SMOOTH_STATES][NUM_CAMERA_SMOOTH_PARAMS] = {
    {
        { "0.0", "0.0" },
        { "0.0", "0.0" },
        { "0.0", "0.0" },
        { "0.0", "0.0" },
        { "0.0", "0.0" },
        { "0.0", "0.0" },
        { "0.0", "0.0" },
    },
    {
        { "0.0", "0.0" },
        { "0.0", "0.0" },
        { "0.4", "10.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.4", "10.0" },
    },
    {
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
    },
    {
        { "0.0", "4.0" },
        { "0.0", "4.0" },
        { "0.0", "4.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.0", "4.0" },
    },
    {
        { "0.0", "0.0" },
        { "0.0", "0.0" },
        { "0.4", "10.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
        { "0.4", "10.0" },
    },
};

// STATIC: 0x00AD1D48
static const char* s_cameraSmoothViewDataDefaults[NUM_CAMERA_SMOOTH_STYLES][NUM_CAMERA_VIEW_DATA][NUM_CAMERA_SMOOTH_PARAMS] = {
    {
        { "0.0", "0.0" },
        { "0.0", "0.0" },
        { "0.0", "0.0" },
    },
    {
        { "0.0", "0.0" },
        { "0.0", "0.0" },
        { "0.0", "1.0" },
    },
    {
        { "0.0", "0.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
    },
    {
        { "0.0", "0.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
    },
    {
        { "0.0", "0.0" },
        { "0.0", "1.0" },
        { "0.0", "1.0" },
    },
};

// STATIC: 0x00AD1DC0
static const char* s_cameraTerrainTiltStateNames[NUM_CAMERA_TERRAIN_TILT_STATES] = { "Fall", "Fear", "Idle", "Jump", "Move", "Strafe", "Swim", "Taxi", "Track", "Turn" };

// STATIC: 0x00AD1DE8
static const char* s_cameraTerrainTiltParamNames[NUM_CAMERA_TERRAIN_TILT_PARAMS] = { "Absorb", "Delay", "Factor" };

// STATIC: 0x00AD1DF8
static const char* s_cameraTerrainTiltStateDefaults[NUM_CAMERA_SMOOTH_STYLES][NUM_CAMERA_TERRAIN_TILT_STATES][NUM_CAMERA_TERRAIN_TILT_PARAMS] = {
    {
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
    },
    {
        { "1.0", "0.0", "0.75" },
        { "1.0", "0.0", "1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "1.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
        { "0.0", "0.0", "1.0" },
        { "0.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
    },
    {
        { "1.0", "0.0", "0.75" },
        { "1.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
        { "0.0", "0.0", "-1.0" },
        { "1.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
        { "0.0", "0.0", "1.0" },
        { "0.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
    },
    {
        { "1.0", "0.0", "0.75" },
        { "1.0", "0.0", "1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "1.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
        { "0.0", "0.0", "1.0" },
        { "0.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
    },
    {
        { "1.0", "0.0", "0.75" },
        { "1.0", "0.0", "1.0" },
        { "0.0", "0.0", "-1.0" },
        { "0.0", "0.0", "-1.0" },
        { "1.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
        { "0.0", "0.0", "1.0" },
        { "0.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
        { "1.0", "0.0", "1.0" },
    },
};

// VERIFY: 53117c38 auto
// OFFSET: 0x005FD630
static bool ValidateCameraView(CVar* var, const char* oldValue, const char* newValue, void* arg) {
    STORM_ASSERT(newValue);

    float view = SStrToFloat(newValue);

    if (view >= CGCamera::VIEW_FIRST_PERSON && view <= CGCamera::VIEW_BARBER_SHOP) {
        return true;
    }

    ConsoleWriteA("Value out of range (%f - %f)\n", DEFAULT_COLOR, static_cast<double>(CGCamera::VIEW_FIRST_PERSON), static_cast<double>(CGCamera::VIEW_BARBER_SHOP));
    return false;
}

// VERIFY: 35928b19 auto
// OFFSET: 0x005FD680
static bool ValidateCameraDistance(CVar* var, const char* oldValue, const char* newValue, void* arg) {
    STORM_ASSERT(newValue);

    float distance = SStrToFloat(newValue);

    if (distance >= MIN_CAMERA_DIST && distance <= MAX_CAMERA_DIST) {
        return true;
    }

    ConsoleWriteA("Value out of range (%f - %f)\n", DEFAULT_COLOR, static_cast<double>(MIN_CAMERA_DIST), static_cast<double>(MAX_CAMERA_DIST));
    return false;
}

// VERIFY: c58861df auto
// OFFSET: 0x005FD6D0
static bool ValidateCameraPitch(CVar* var, const char* oldValue, const char* newValue, void* arg) {
    STORM_ASSERT(newValue);

    float minPitch = MIN_PITCH_ANGLE * RAD_TO_DEG;
    float maxPitch = MAX_PITCH_ANGLE * RAD_TO_DEG;
    float pitch = SStrToFloat(newValue);

    if (pitch >= minPitch && pitch <= maxPitch) {
        return true;
    }

    ConsoleWriteA("Value out of range (%f - %f)\n", DEFAULT_COLOR, minPitch, maxPitch);
    return false;
}

// VERIFY: 72713edf auto
// OFFSET: 0x005FD750
static bool ValidateCameraTime(CVar* var, const char* oldValue, const char* newValue, void* arg) {
    STORM_ASSERT(newValue);

    float time = SStrToFloat(newValue);

    if (time >= 0.001f && time <= 300.0f) {
        return true;
    }

    ConsoleWriteA("Value out of range (%f - %f)\n", DEFAULT_COLOR, 0.001f, 300.0f);
    return false;
}

// VERIFY: 513f85d3 auto
// OFFSET: 0x005FD7B0
static bool ValidateCameraYaw(CVar* var, const char* oldValue, const char* newValue, void* arg) {
    STORM_ASSERT(newValue);

    float yaw = SStrToFloat(newValue);

    if (yaw >= 0.0f && yaw <= 360.0f) {
        return true;
    }

    ConsoleWriteA("Value out of range (%f - %f)\n", DEFAULT_COLOR, 0.0, 360.00001422012247);
    return false;
}

// VERIFY: a191501b auto
// OFFSET: 0x005FD800
static bool ValidateCameraAngularSpeed(CVar* var, const char* oldValue, const char* newValue, void* arg) {
    STORM_ASSERT(newValue);

    float speed = SStrToFloat(newValue);

    if (speed >= 0.1f && speed <= 360.0f) {
        return true;
    }

    ConsoleWriteA("Value out of range (%f - %f)\n", DEFAULT_COLOR, 0.10000000039264378, 360.00001422012247);
    return false;
}

// VERIFY: 73659631 auto
// OFFSET: 0x005FD860
static bool ValidateCameraLinearSpeed(CVar* var, const char* oldValue, const char* newValue, void* arg) {
    STORM_ASSERT(newValue);

    float speed = SStrToFloat(newValue);

    if (speed >= 0.0027777778f && speed <= 50.0f) {
        return true;
    }

    ConsoleWriteA("Value out of range (%f - %f)\n", DEFAULT_COLOR, 0.0027777778f, 50.0f);
    return false;
}

// VERIFY: 09a53f38 auto
// OFFSET: 0x005FD8C0
static bool ValidateCameraSmoothStyle(CVar* var, const char* oldValue, const char* newValue, void* arg) {
    STORM_ASSERT(newValue);

    float style = SStrToFloat(newValue);

    // The upper bound admits NUM_CAMERA_SMOOTH_STYLES itself.
    if (style >= CAMERA_SMOOTH_STYLE_NEVER && style <= NUM_CAMERA_SMOOTH_STYLES) {
        return true;
    }

    ConsoleWriteA("Value out of range (%f - %f)\n", DEFAULT_COLOR, static_cast<double>(CAMERA_SMOOTH_STYLE_NEVER), static_cast<double>(NUM_CAMERA_SMOOTH_STYLES));
    return false;
}

// STATIC: 0x00AD2054
static bool (*s_cameraViewDataValidators[NUM_CAMERA_VIEW_DATA])(CVar*, const char*, const char*, void*) = { ValidateCameraDistance, ValidateCameraPitch, ValidateCameraYaw };

// VERIFY: f67b59e2 manual
// OFFSET: 0x005FD910
void CameraRegisterCVars() {
    s_cvCameraSavedDistance = CVar::Register("cameraSavedDistance", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_CHARACTER, s_cameraViewDefaults[SStrToInt(s_defaultCameraView)].m_values[CAMERA_VIEW_DATA_DISTANCE], nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSavedVehicleDistance = CVar::Register("cameraSavedVehicleDistance", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_CHARACTER, "-1.0", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSavedPitch = CVar::Register("cameraSavedPitch", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_CHARACTER, s_cameraViewDefaults[SStrToInt(s_defaultCameraView)].m_values[CAMERA_VIEW_DATA_PITCH], nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvMouseInvertYaw = CVar::Register("mouseInvertYaw", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvMouseInvertPitch = CVar::Register("mouseInvertPitch", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraBobbing = CVar::Register("cameraBobbing", nullptr, CVAR_FLAGS::CVAR_NONE, "0", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cameraBobHorizontalAmplitude = 2.0f;
    s_cameraBobVerticalAmplitude = 2.0f;
    s_cameraBobFrequency = 0.8f;
    s_cvCameraDistanceMoveSpeed = CVar::Register("cameraDistanceMoveSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "8.33", ValidateCameraLinearSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraPitchMoveSpeed = CVar::Register("cameraPitchMoveSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "90", ValidateCameraAngularSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraYawMoveSpeed = CVar::Register("cameraYawMoveSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "180", ValidateCameraAngularSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraBobbingSmoothSpeed = CVar::Register("cameraBobbingSmoothSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0.8", ValidateCameraLinearSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraFoVSmoothSpeed = CVar::Register("cameraFoVSmoothSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0.5", ValidateCameraAngularSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraDistanceSmoothSpeed = CVar::Register("cameraDistanceSmoothSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "8.33", ValidateCameraLinearSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraGroundSmoothSpeed = CVar::Register("cameraGroundSmoothSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "7.5", ValidateCameraAngularSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraHeightSmoothSpeed = CVar::Register("cameraHeightSmoothSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "1.2", ValidateCameraLinearSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraPitchSmoothSpeed = CVar::Register("cameraPitchSmoothSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "45", ValidateCameraAngularSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraTargetSmoothSpeed = CVar::Register("cameraTargetSmoothSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "90", ValidateCameraAngularSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraYawSmoothSpeed = CVar::Register("cameraYawSmoothSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "180", ValidateCameraAngularSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraFlyingMountHeightSmoothSpeed = CVar::Register("cameraFlyingMountHeightSmoothSpeed", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "2.0", ValidateCameraLinearSpeed, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraViewBlendStyle = CVar::Register("cameraViewBlendStyle", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, s_defaultCameraViewBlendStyle, nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraView = CVar::Register("cameraView", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, s_defaultCameraView, ValidateCameraView, CATEGORY_DEFAULT, false, nullptr, false);

    char name[64];

    for (uint32_t view = 0; view < CGCamera::MAX_CAMERA_VIEWS; view++) {
        for (uint32_t i = 0; i < NUM_CAMERA_VIEW_DATA; i++) {
            name[0] = '\0';
            SStrPack(name, "camera", sizeof(name));
            SStrPack(name, s_cameraViewDataNames[i], sizeof(name));
            SStrPack(name, s_cameraViewNames[view], sizeof(name));
            s_cvCameraViewData[view][i] = CVar::Register(name, nullptr, CVAR_FLAGS::CVAR_ACCOUNT_HIDDEN, s_cameraViewDefaults[view].m_values[i], s_cameraViewDataValidators[i], CATEGORY_DEFAULT, false, nullptr, false);
        }
    }

    s_cameraSmooth = CVar::Register("camerasmooth", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSmoothPitch = CVar::Register("cameraSmoothPitch", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSmoothYaw = CVar::Register("cameraSmoothYaw", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSmoothStyle = CVar::Register("cameraSmoothStyle", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, s_defaultCameraSmoothStyle, ValidateCameraSmoothStyle, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSmoothTrackingStyle = CVar::Register("cameraSmoothTrackingStyle", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, s_defaultCameraSmoothStyle, ValidateCameraSmoothStyle, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraCustomViewSmoothing = CVar::Register("cameraCustomViewSmoothing", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
#ifdef WOWDECOMP_DEBUG_FEATURES
    // Port addition: first-person arms CVars (UIUtil/Camera_FirstPerson.cpp).
    CameraArmsRegisterCVars();
#endif

    for (uint32_t style = 0; style < NUM_CAMERA_SMOOTH_STYLES; style++) {
        for (uint32_t state = 0; state < NUM_CAMERA_SMOOTH_STATES; state++) {
            for (uint32_t i = 0; i < NUM_CAMERA_SMOOTH_PARAMS; i++) {
                name[0] = '\0';
                SStrPack(name, "cameraSmooth", sizeof(name));
                SStrPack(name, s_cameraSmoothStyleNames[style], sizeof(name));
                SStrPack(name, s_cameraSmoothStateNames[state], sizeof(name));
                SStrPack(name, s_cameraSmoothParamNames[i], sizeof(name));
                s_cvCameraSmoothState[style][state][i] = CVar::Register(name, nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, s_cameraSmoothStateDefaults[style][state][i], nullptr, CATEGORY_DEFAULT, false, nullptr, false);
            }
        }

        for (uint32_t data = 0; data < NUM_CAMERA_VIEW_DATA; data++) {
            for (uint32_t i = 0; i < NUM_CAMERA_SMOOTH_PARAMS; i++) {
                name[0] = '\0';
                SStrPack(name, "cameraSmoothViewData", sizeof(name));
                SStrPack(name, s_cameraSmoothStyleNames[style], sizeof(name));
                SStrPack(name, s_cameraViewDataNames[data], sizeof(name));
                SStrPack(name, s_cameraSmoothParamNames[i], sizeof(name));
                s_cvCameraSmoothViewData[style][data][i] = CVar::Register(name, nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, s_cameraSmoothViewDataDefaults[style][data][i], nullptr, CATEGORY_DEFAULT, false, nullptr, false);
            }
        }

        for (uint32_t state = 0; state < NUM_CAMERA_TERRAIN_TILT_STATES; state++) {
            for (uint32_t i = 0; i < NUM_CAMERA_TERRAIN_TILT_PARAMS; i++) {
                name[0] = '\0';
                SStrPack(name, "cameraTerrainTilt", sizeof(name));
                SStrPack(name, s_cameraSmoothStyleNames[style], sizeof(name));
                SStrPack(name, s_cameraTerrainTiltStateNames[state], sizeof(name));
                SStrPack(name, s_cameraTerrainTiltParamNames[i], sizeof(name));
                s_cvCameraTerrainTiltState[style][state][i] = CVar::Register(name, nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, s_cameraTerrainTiltStateDefaults[style][state][i], nullptr, CATEGORY_DEFAULT, false, nullptr, false);
            }
        }
    }

    s_cvCameraTerrainTilt = CVar::Register("cameraTerrainTilt", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraTerrainTiltTimeMin = CVar::Register("cameraTerrainTiltTimeMin", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "3.0", ValidateCameraTime, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraTerrainTiltTimeMax = CVar::Register("cameraTerrainTiltTimeMax", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "10.0", ValidateCameraTime, CATEGORY_DEFAULT, false, nullptr, false);
    s_cameraWaterCollision = CVar::Register("cameraWaterCollision", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraHeightIgnoreStandState = CVar::Register("cameraHeightIgnoreStandState", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraPivot = CVar::Register("cameraPivot", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraPivotDXMax = CVar::Register("cameraPivotDXMax", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0.05", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraPivotDYMin = CVar::Register("cameraPivotDYMin", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0.00", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraDive = CVar::Register("cameraDive", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSurfacePitch = CVar::Register("cameraSurfacePitch", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0.0", ValidateCameraPitch, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSubmergePitch = CVar::Register("cameraSubmergePitch", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "18.0", ValidateCameraPitch, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSurfaceFinalPitch = CVar::Register("cameraSurfaceFinalPitch", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "5.0", ValidateCameraPitch, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSubmergeFinalPitch = CVar::Register("cameraSubmergeFinalPitch", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "5.0", ValidateCameraPitch, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraDistanceMax = CVar::Register("cameraDistanceMax", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "15.0", ValidateCameraDistance, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraDistanceMaxFactor = CVar::Register("cameraDistanceMaxFactor", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "1.0", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraPitchSmoothMin = CVar::Register("cameraPitchSmoothMin", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0.0", ValidateCameraPitch, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraPitchSmoothMax = CVar::Register("cameraPitchSmoothMax", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "30.0", ValidateCameraPitch, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraYawSmoothMin = CVar::Register("cameraYawSmoothMin", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0.0", ValidateCameraYaw, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraYawSmoothMax = CVar::Register("cameraYawSmoothMax", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0.0", ValidateCameraYaw, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSmoothTimeMin = CVar::Register("cameraSmoothTimeMin", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "0.1", ValidateCameraTime, CATEGORY_DEFAULT, false, nullptr, false);
    s_cvCameraSmoothTimeMax = CVar::Register("cameraSmoothTimeMax", nullptr, CVAR_ARCHIVE_SCOPE::CVAR_SCOPE_ACCOUNT, "2.0", ValidateCameraTime, CATEGORY_DEFAULT, false, nullptr, false);
}
