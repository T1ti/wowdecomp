#include "Engine/Source/Tempest/cmath.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Services/CameraInt.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CRect.h"

static const float DEFAULT_DIST = 100.0f;
static const float DEFAULT_FARZ = 5000.0f;
static const float DEFAULT_NEARZ = 8.0f;
static const float DEFAULT_FOV = HALF_PI;
static const float DEFAULT_SCREEN_FRUSTUM_LENGTH = 500.0f;

// STATIC: 0x00B4A304
static float s_inv2Pi = 1.0f / TWO_PI;

// INLINED
CBaseManaged::CBaseManaged() {
    this->m_dataTypeId = CBaseManaged::DATA_TYPE::UNKNOWN_0;
    this->m_flags = 0;
    this->m_updateFcn = nullptr;
    this->m_updateData = nullptr;
    this->m_updatePriority = 0.0f;
}

void CBaseManaged::Update(float time) {
}

void CBaseManaged::Validate(float time) {
}

// INLINED
CAngle::CAngle(float angle) : TManaged<float>(0.0f) {
    this->Set_(angle);
}

// VERIFY: a5190ff5 manual
// OFFSET: 0x004BEC90
void CAngle::Set_(const float& angle) {
    TManaged<float>::Set_(this->ClampTo2Pi(angle));
    this->m_cos = cos(this->m_data);
    this->m_sin = sin(this->m_data);
}

// VERIFY: 72a398ea auto
// OFFSET: 0x004BECF0
void CCamera::SetupWorldProjection(const CRect& projectionRect, uint32_t flags) {
    C44Matrix projection;
    GxuXformCreateProjection_SG(this->m_fov.m_data, (projectionRect.maxX - projectionRect.minX) / (projectionRect.maxY - projectionRect.minY), this->m_zNear.m_data, this->m_zFar.m_data, projection);
    GxXformSetProjection(projection);

    C44Matrix view;
    C3Vector eye(0.0f, 0.0f, 0.0f);
    C3Vector target = this->m_target.m_data - this->m_position.m_data;
    C3Vector up(this->m_rotation.m_sin * this->m_roll.m_sin, -(this->m_rotation.m_cos * this->m_roll.m_sin), this->m_roll.m_cos);
    GxuXformCreateLookAtSgCompat(eye, target, up, view);
    GxXformSetView(view);

    CShaderEffect::UpdateProjMatrix();
}

// VERIFY: 5a7761be auto
// OFFSET: 0x004BEE60
void CameraSetupScreenProjection(const CRect& rect, const C2Vector& offset, float depth, BOOL forceOrtho) {
    float centerX = (rect.minX + rect.maxX) * 0.5f;
    float centerY = 0.5f * (rect.minY + rect.maxY);
    float left = rect.minX - centerX;
    float right = rect.maxX - centerX;
    float bottom = rect.minY + -centerY;
    float top = -centerY + rect.maxY;

    C44Matrix projection;

    if (forceOrtho || !g_theGxDevicePtr->StereoEnabled()) {
        GxuXformCreateOrtho(left, right, bottom, top, -DEFAULT_SCREEN_FRUSTUM_LENGTH, DEFAULT_SCREEN_FRUSTUM_LENGTH, projection);
        projection.Scale(C3Vector(1.0f, 1.0f, -1.0f));
    } else {
        GxuXformCreateOrthoDepth(left, right, bottom, top, -DEFAULT_SCREEN_FRUSTUM_LENGTH, DEFAULT_SCREEN_FRUSTUM_LENGTH, projection);
    }

    const CGxCaps& caps = GxCaps();

    if (!caps.m_pixelCenterOnEdge && caps.m_texelCenterOnEdge) {
        CRect window = { 0.0f, 0.0f, 0.0f, 0.0f };
        GxCapsWindowSizeInScreenCoords(window);
        projection.d0 = projection.d0 - (rect.maxX - rect.minX) / (window.maxX - window.minX) * 0.5f;
        projection.d1 = 0.5f * ((rect.maxY - rect.minY) / (window.maxY - window.minY)) + projection.d1;
    }

    GxXformSetProjection(projection);

    C44Matrix view;
    view.Translate(C3Vector(offset.x - centerX, offset.y - centerY, 0.0f));
    GxXformSetView(view);
}

// VERIFY: 523f309e auto
// OFFSET: 0x004BF0C0
void CameraSetupWorldProjection(HCAMERA camera, const CRect& rect, uint32_t flags) {
    CCamera* cameraPtr = reinterpret_cast<CCamera*>(camera);

    if (!cameraPtr) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    cameraPtr->SetupWorldProjection(rect, flags);
}

// VERIFY: 6c58d581 manual
// OFFSET: 0x004BF0F0
void CameraGetLineSegment(float x, float y, C3Vector* start, C3Vector* end) {
    if (!start || !end || !(x >= 0.0f) || !(x <= 1.0f) || !(y >= 0.0f) || !(y <= 1.0f)) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    C3Vector corners[8];
    C44Matrix view;
    C44Matrix projection;
    GxXformView(view);
    GxXformProjection(projection);
    GxuXformCalcFrustumCorners(view, projection, corners);

    C3Vector nearLeft = corners[0] + (corners[1] - corners[0]) * y;
    C3Vector nearRight = corners[3] + (corners[2] - corners[3]) * y;

    *start = nearLeft + (nearRight - nearLeft) * x;

    C3Vector farLeft = corners[4] + (corners[5] - corners[4]) * y;
    C3Vector farRight = corners[7] + (corners[6] - corners[7]) * y;

    *end = farLeft + (farRight - farLeft) * x;
}

// VERIFY: a8b9e377 manual
// OFFSET: 0x004BF660
CBaseManaged::~CBaseManaged() {
}

// VERIFY: 11178118 manual
// OFFSET: [0x004BF6D0, 0x004BF740]
CDataMgr::~CDataMgr() {
}

// INLINED
CDataMgr::CDataMgr(uint32_t count) {
    this->m_managedArray.SetCount(count);
}

// VERIFY: a7d7446b manual
// OFFSET: 0x004BF770
CCamera::CCamera() : CDataMgr(9), m_position(C3Vector(DEFAULT_DIST, 0.0f, 0.0f)), m_target(C3Vector(0.0f, 0.0f, 0.0f)), m_distance(DEFAULT_DIST), m_zFar(DEFAULT_FARZ), m_zNear(DEFAULT_NEARZ), m_aoa(0.0f), m_fov(DEFAULT_FOV), m_roll(0.0f), m_rotation(0.0f) {
    this->AddManaged(&this->m_position, 7, 0);
    this->AddManaged(&this->m_target, 8, 0);
    this->AddManaged(&this->m_distance, 1, 0);
    this->AddManaged(&this->m_zFar, 2, 0);
    this->AddManaged(&this->m_zNear, 3, 0);
    this->AddManaged(&this->m_aoa, 0, 0);
    this->AddManaged(&this->m_fov, 4, 0);
    this->AddManaged(&this->m_roll, 5, 0);
    this->AddManaged(&this->m_rotation, 6, 0);
}

// VERIFY: d759f72d auto
// OFFSET: 0x004BFCA0
HCAMERA CameraCreate() {
    void* mem = SMemAlloc(sizeof(CCamera), "HCAMERA", SLOG_OBJECT, 0);
    CCamera* camera = mem ? new (mem) CCamera : nullptr;

    if (!camera) {
        return nullptr;
    }

    return reinterpret_cast<HCAMERA>(HandleCreate(camera, "HCAMERA"));
}

// VERIFY: 2e746ce9 manual
// OFFSET: 0x004BFCE0
HCAMERA CameraDuplicate(HCAMERA source) {
    CCamera* srcPtr = reinterpret_cast<CCamera*>(source);

    if (!srcPtr) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return nullptr;
    }

    void* mem = SMemAlloc(sizeof(CCamera), "HCAMERA", SLOG_OBJECT, 0);
    CCamera* camera = mem ? new (mem) CCamera : nullptr;

    if (!camera) {
        return nullptr;
    }

    camera->m_position.ClearUpdate();
    camera->m_position.Set_(srcPtr->m_position.m_data);

    camera->m_target.ClearUpdate();
    camera->m_target.Set_(srcPtr->m_target.m_data);

    camera->m_distance.ClearUpdate();
    camera->m_distance.Set_(srcPtr->m_distance.m_data);

    camera->m_zNear.ClearUpdate();
    camera->m_zNear.Set_(srcPtr->m_zNear.m_data);

    camera->m_zFar.ClearUpdate();
    camera->m_zFar.Set_(srcPtr->m_zFar.m_data);

    camera->m_aoa.ClearUpdate();
    camera->m_aoa.Set_(srcPtr->m_aoa.m_data);

    camera->m_fov.ClearUpdate();
    camera->m_fov.Set_(srcPtr->m_fov.m_data);

    camera->m_roll.ClearUpdate();
    camera->m_roll.Set_(srcPtr->m_roll.m_data);

    camera->m_rotation.ClearUpdate();
    camera->m_rotation.Set_(srcPtr->m_rotation.m_data);

    return reinterpret_cast<HCAMERA>(HandleCreate(camera, "HCAMERA"));
}

// VERIFY: 1384d21a auto
// OFFSET: 0x004C1140
float CAngle::ClampTo2Pi(float angle) {
    float turns = static_cast<float>(static_cast<int32_t>(angle * s_inv2Pi)) * TWO_PI;

    if (angle < 0.0f) {
        turns -= TWO_PI;
    }

    return angle - turns;
}

// VERIFY: e9e02e6c manual
// OFFSET: [0x004BFA50, 0x004BFC70]
CCamera::~CCamera() {
}
