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

// INLINED
inline void CDataMgr::AddManaged(CBaseManaged* manage, uint32_t fieldId, uint8_t flags, CBaseManaged::DATA_TYPE dataTypeId) {
    STORM_ASSERT(manage);
    STORM_ASSERT(fieldId < m_managedArray.Count());
    STORM_ASSERT(dataTypeId < CBaseManaged::DATATYPEIDS);

    manage->m_flags = flags;
    manage->m_dataTypeId = dataTypeId;
    this->m_managedArray[fieldId] = manage;

    if (flags & CBaseManaged::ALWAYSUPDATE) {
        this->InsertByPriority(manage);
    }
}

// VERIFY: d430685f manual
// OFFSET: 0x004C1180
static void GetManagedValue(HDATAMGR mgr, uint32_t fieldId, float* value, CBaseManaged::DATA_TYPE dataTypeId) {
    STORM_ASSERT(mgr);
    CDataMgr* mgrPtr = reinterpret_cast<CDataMgr*>(mgr);
    CBaseManaged* data = value && mgrPtr ? mgrPtr->GetManagedField(fieldId) : nullptr;
    if (!data || data->GetDataTypeId() != dataTypeId) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (data->HasFlag(CBaseManaged::REQUIRESUPDATE)) {
        if (data->HasFlag(CBaseManaged::READONLY)) {
            data->Validate(0.0f);
        } else {
            data->Update(0.0f);
        }
    }

    *value = static_cast<TManaged<float>*>(data)->m_data;
}

// VERIFY: c7e90e1f auto
// OFFSET: 0x004C11F0
float DataMgrGetFloat(HDATAMGR mgr, uint32_t fieldId) {
    float value = 0.0f;
    GetManagedValue(mgr, fieldId, &value, CBaseManaged::DATA_TYPE::FLOAT);

    return value;
}

// VERIFY: ecbbb5cc manual
// OFFSET: 0x004C1220
static void GetManagedValue(HDATAMGR mgr, uint32_t fieldId, C3Vector* value, CBaseManaged::DATA_TYPE dataTypeId) {
    STORM_ASSERT(mgr);
    CDataMgr* mgrPtr = reinterpret_cast<CDataMgr*>(mgr);
    CBaseManaged* data = value && mgrPtr ? mgrPtr->GetManagedField(fieldId) : nullptr;
    if (!data || data->GetDataTypeId() != dataTypeId) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (data->HasFlag(CBaseManaged::REQUIRESUPDATE)) {
        if (data->HasFlag(CBaseManaged::READONLY)) {
            data->Validate(0.0f);
        } else {
            data->Update(0.0f);
        }
    }

    *value = static_cast<TManaged<C3Vector>*>(data)->m_data;
}

// VERIFY: 15f73a5e auto
// OFFSET: 0x004C1290
void DataMgrGetCoord(HDATAMGR mgr, uint32_t fieldId, C3Vector* value) {
    GetManagedValue(mgr, fieldId, value, CBaseManaged::DATA_TYPE::VECTOR3);
}

// VERIFY: 6e02d0ab manual
// OFFSET: 0x004C12B0
void DataMgrSetCoord(HDATAMGR mgr, uint32_t fieldId, const C3Vector& value, uint32_t keepMask) {
    C3Vector current(0.0f, 0.0f, 0.0f);
    GetManagedValue(mgr, fieldId, &current, CBaseManaged::DATA_TYPE::VECTOR3);

    C3Vector newValue((keepMask & 0x1) ? current.x : value.x, (keepMask & 0x2) ? current.y : value.y, (keepMask & 0x4) ? current.z : value.z);

    STORM_ASSERT(mgr);
    CDataMgr* mgrPtr = reinterpret_cast<CDataMgr*>(mgr);
    STORM_ASSERT(mgrPtr);
    STORM_ASSERT(fieldId < mgrPtr->m_managedArray.Count());
    CBaseManaged* manage = mgrPtr ? mgrPtr->GetManagedField(fieldId) : nullptr;
    if (!manage || manage->GetDataTypeId() != CBaseManaged::DATA_TYPE::VECTOR3 || manage->HasFlag(CBaseManaged::READONLY)) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    TManaged<C3Vector>* data = static_cast<TManaged<C3Vector>*>(manage);
    data->ClearUpdate();
    data->Set_(newValue);
}

// VERIFY: ef5a2ea9 manual
// OFFSET: 0x004C1360
void DataMgrSetFloat(HDATAMGR mgr, uint32_t fieldId, float val) {
    STORM_ASSERT_FLOAT(CMath::finite_(val), val); // 12213 DataMgr.cpp:258; parameter name from it.
    STORM_ASSERT(mgr);
    CDataMgr* mgrPtr = reinterpret_cast<CDataMgr*>(mgr);
    STORM_ASSERT(mgrPtr);
    STORM_ASSERT(fieldId < mgrPtr->m_managedArray.Count());
    CBaseManaged* manage = mgrPtr ? mgrPtr->GetManagedField(fieldId) : nullptr;
    if (!manage || manage->GetDataTypeId() != CBaseManaged::DATA_TYPE::FLOAT || manage->HasFlag(CBaseManaged::READONLY)) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    TManaged<float>* data = static_cast<TManaged<float>*>(manage);
    data->ClearUpdate();
    data->Set_(val);
}

// VERIFY: 8e9f0604 manual
// OFFSET: 0x004C13B0
void CDataMgr::InsertByPriority(CBaseManaged* data) {
    for (CBaseManaged* node = this->m_updateList.Head(); node; node = this->m_updateList.Next(node)) {
        if (node->m_updatePriority <= data->m_updatePriority) {
            this->m_updateList.LinkNode(data, TSLIST_LINK_BEFORE, node);
            return;
        }
    }

    this->m_updateList.LinkToTail(data);
}

// VERIFY: e2e5042b auto
// OFFSET: 0x004C14B0
void CDataMgr::AddManaged(TManaged<C3Vector>* manage, uint32_t fieldId, uint8_t flags) {
    this->AddManaged(manage, fieldId, flags, CBaseManaged::DATA_TYPE::VECTOR3);
}

// VERIFY: 0e9ed7c7 auto
// OFFSET: 0x004C14E0
void CDataMgr::AddManaged(TManaged<float>* manage, uint32_t fieldId, uint8_t flags) {
    this->AddManaged(manage, fieldId, flags, CBaseManaged::DATA_TYPE::FLOAT);
}
