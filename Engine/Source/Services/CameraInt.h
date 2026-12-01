#ifndef ENGINE_SOURCE_SERVICES_CAMERAINT_H
#define ENGINE_SOURCE_SERVICES_CAMERAINT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Services/DataMgrInt.h"
#include "Engine/Source/Tempest/C3Vector.h"

class CRect;

class CAngle : public TManaged<float> {
    public:
    /* 0020 */ float m_cos;
    /* 0024 */ float m_sin;

    CAngle(float angle);
    virtual void Set_(const float& angle);

    private:
    float ClampTo2Pi(float angle);
};

class CCamera : public CDataMgr {
    public:
    /* 0020 */ TManaged<C3Vector> m_position;
    /* 0048 */ TManaged<C3Vector> m_target;
    /* 0070 */ TManaged<float> m_distance;
    /* 0090 */ TManaged<float> m_zFar;
    /* 00B0 */ TManaged<float> m_zNear;
    /* 00D0 */ CAngle m_aoa;
    /* 00F8 */ CAngle m_fov;
    /* 0120 */ CAngle m_roll;
    /* 0148 */ CAngle m_rotation;

    CCamera();
    virtual ~CCamera();
    void SetupWorldProjection(const CRect& projectionRect, uint32_t flags);
};

#endif
