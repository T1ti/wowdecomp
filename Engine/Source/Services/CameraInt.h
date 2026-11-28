#ifndef ENGINE_SOURCE_SERVICES_CAMERAINT_H
#define ENGINE_SOURCE_SERVICES_CAMERAINT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Vector.h"

class CRect;

class CBaseManaged {
    public:
    // Internal managed-value tag; zero is the base constructor's initial value.
    // 0.5.3 named this ManagedTypeIds (__int32): UNKNOWN=0, ALPHACOLOR=1,
    // COLOR=2, COORD=3, C33MATRIX=4, INT=5, FLOAT=6, DATATYPEIDS=7.
    // VECTOR3 below corresponds to the older COORD name. No 3.3.5 camera
    // producers/consumers were located for ALPHACOLOR, COLOR, C33MATRIX or INT;
    // this does not establish that they are unused outside the recovered paths.
    // Keep the current tag byte: the older enum's width is not its storage width.
    enum DATA_TYPE : uint8_t {
        UNKNOWN_0 = 0,
        VECTOR3 = 3,
        FLOAT = 6,
        DATATYPEIDS = 7,
    };

    enum : uint8_t {
        ALWAYSUPDATE = 0x1,
        READONLY = 0x2,
        REQUIRESUPDATE = 0x4,
        UPDATED = 0x8,
    };

    CBaseManaged();
    virtual ~CBaseManaged();
    virtual void Update(float time);
    virtual void Validate(float time);

    DATA_TYPE GetDataTypeId() const { return this->m_dataTypeId; } // (inferred)
    bool HasFlag(uint8_t flag) const { return (this->m_flags & flag) != 0; } // (inferred)
    void ClearUpdate() { // (inferred)
        this->m_updateFcn = nullptr;
        this->m_updateData = nullptr;
        this->m_updatePriority = 0.0f;
    }

    private:
    friend class CDataMgr; // (inferred)
    /* 0004 */ TSLink<CBaseManaged> m_link;
    /* 000C */ DATA_TYPE m_dataTypeId;

    protected:
    /* 000D */ uint8_t m_flags;
    /* 0010 */ void (*m_updateFcn)(float, void*, void*);
    /* 0014 */ void* m_updateData;

    private:
    /* 0018 */ float m_updatePriority;
};

template <class T>
class TManaged : public CBaseManaged {
    public:
    /* 001C */ T m_data;

    TManaged(const T& value);
    virtual void Update(float time);
    virtual void Validate(float time);
    virtual void Set_(const T& angle);
};

class CAngle : public TManaged<float> {
    public:
    /* 0020 */ float m_cos;
    /* 0024 */ float m_sin;

    CAngle(float angle);
    virtual void Set_(const float& angle);

    private:
    float ClampTo2Pi(float angle);
};

class CDataMgr : public CHandleObject {
    public:
    CDataMgr(uint32_t count);
    virtual ~CDataMgr();
    CBaseManaged* GetManagedField(uint32_t fieldId) const { // (inferred)
        return fieldId < this->m_managedArray.Count() ? this->m_managedArray.m_data[fieldId] : nullptr;
    }

    private:
    void InsertByPriority(CBaseManaged* data);

    /* 0008 */ TSFixedArray<CBaseManaged*> m_managedArray;
    /* 0014 */ TSExplicitList<CBaseManaged, offsetof(CBaseManaged, m_link)> m_updateList;

    protected:
    void AddManaged(TManaged<C3Vector>* manage, uint32_t fieldId, uint8_t flags);
    void AddManaged(TManaged<float>* manage, uint32_t fieldId, uint8_t flags);
    void AddManaged(CBaseManaged* manage, uint32_t fieldId, uint8_t flags, CBaseManaged::DATA_TYPE dataTypeId);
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
