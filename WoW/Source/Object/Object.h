#ifndef WOW_SOURCE_OBJECT_OBJECT_H
#define WOW_SOURCE_OBJECT_OBJECT_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/Object/Types.h"
#include "WoW/Source/Object/WGUID.h"

class CGObjectData;

class CGObject {
    public:
    static const int32_t NUM_SAVED_FIELDS = 3;
    static const uint32_t s_savedFields[NUM_SAVED_FIELDS];

    static int32_t GetSavedIndexFromDataIndex(uint32_t index, uint32_t count, uint32_t unused_local);
    static int32_t TotalFieldsSaved();
    static uint32_t GetDataSize();
    static uint32_t TotalFields() {
        return GetDataSize() / sizeof(uint32_t);
    }

    /* 0004 */ uint32_t unknown_0004;
    /* 0008 */ CGObjectData* m_obj;
    /* 000C */ void* m_objMirror;
    /* 0010 */ uint32_t m_heapIndex;
    /* 0014 */ OBJECT_TYPE_ID m_typeId;

    virtual ~CGObject();

    const WOWGUID& GetGUID() const;
    int32_t GetEntryID() const;
    OBJECT_TYPE_ID GetTypeID() const;
    BOOL IsA(uint32_t type) const;
    BOOL IsA(OBJECT_TYPE_ID identity) const;
};

class CGObjectData {
    public:
    // Descriptor spans are measured in DWORDs.
    enum FIELD_SIZE : uint32_t {
        OBJECT_FIELD_GUID_SIZE = 2,
    };


    /* 0000 */ WOWGUID m_guid;
    /* 0008 */ OBJECT_TYPE m_type;
    /* 000C */ uint32_t m_entryID;
    /* 0010 */ float m_scale;
    /* 0014 */ uint32_t m_pad;
};

// INLINED
inline uint32_t CGObject::GetDataSize() {
    return sizeof(CGObjectData);
}

// INLINED
inline const WOWGUID& CGObject::GetGUID() const {
    return this->m_obj->m_guid;
}

// INLINED
inline int32_t CGObject::GetEntryID() const {
    return this->m_obj->m_entryID;
}

// INLINED: 3.0.2's ObjectMgrClient.cpp prints "object->GetTypeID()" when "object->IsA(type)" fails.
inline OBJECT_TYPE_ID CGObject::GetTypeID() const {
    return this->m_typeId;
}

// INLINED: takes TYPE_* bits, "IsA(TYPE_PLAYER)" in 3.0.2's Unit_C.cpp.
inline BOOL CGObject::IsA(uint32_t type) const {
    return (this->m_obj->m_type & type) != 0;
}

// INLINED: 3.0.2 Object.h:292.
inline BOOL CGObject::IsA(OBJECT_TYPE_ID identity) const {
    STORM_ASSERT(identity < NUM_OBJECT_TYPES); // 3.0, 12213: "identity < NUM_OBJECT_TYPES"
    return ((1 << identity) & this->m_obj->m_type) != 0;
}

#endif
