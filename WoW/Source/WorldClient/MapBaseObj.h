#ifndef WOW_SOURCE_WORLDCLIENT_MAPBASEOBJ_H
#define WOW_SOURCE_WORLDCLIENT_MAPBASEOBJ_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/Types.h"

class CM2Lighting;
class CMapBaseObj;

// 12213 RTTI: CMapBaseObj : TObjectAllocMemHandle (+4, after the vfptr).
class CMapBaseObj : public TObjectAllocMemHandle {
    public:
    enum : uint16_t {
        Type_BaseObj = 1,
        Type_Chunk = 0x4,
        Type_MapObjDef = 0x8,
        Type_MapObjDefGroup = 0x10,
        Type_Entity = 0x20,
        Type_DoodadDef = 0x40,
        Type_Light = 0x80,
        Type_UserCreated = 0x200,
        Type_StaticEntityEx = 0x300,
    };

    // Caller-created entities survive map unload; StaticEntityEx is a combined factory tag.
    // Historical Type_Area = 0x2 is not set by the current area factory.
    private:
    friend class CMap;
    /* 0008 */ uint16_t type;

    protected:
    /* 000A */ uint16_t m_refCount;

    public:
    /* 000C */ MapObjFlag flags;
    /* 0010 */ TSLink<CMapBaseObj> lameAssLink;
    /* 0018 */ TSExplicitList<CMapBaseObjLink, offsetof(CMapBaseObjLink, ownerLink)> m_parentLinkList;

    // INLINED
    uint16_t GetType() const {
        return this->type;
    }

    int16_t GetRefCount() const { return static_cast<int16_t>(m_refCount); }
    void AddRef() { ++m_refCount; } // (inferred)
    void ReleaseRef() { --m_refCount; } // (inferred)

    virtual ~CMapBaseObj();
    virtual void SelectLights(CM2Lighting* lighting);
    virtual void SelectUnderwater(CM2Lighting* lighting);

    CMapBaseObj();

    protected:
    void AddType(uint16_t type) { this->type |= type; } // (inferred)
};

#endif
