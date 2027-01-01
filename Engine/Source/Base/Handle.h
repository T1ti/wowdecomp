#ifndef ENGINE_SOURCE_BASE_HANDLE_H
#define ENGINE_SOURCE_BASE_HANDLE_H

#include <cstdint>
#include "Engine/Source/Base/Types.h"
#include "Engine/Source/Storm/H/storm.h"

class CHandleObject {
    public:
    /* 0004 */ int32_t m_refcount;

    virtual ~CHandleObject();
    virtual const char* GetObjectName();

    CHandleObject();

    // INLINED
    void IncRef() {
        this->m_refcount++;
    }

    // INLINED: 12213 Base.h; the name is 0.9.1's.
    void DecRef() {
        STORM_ASSERT(this->m_refcount > 0);

        if (this->m_refcount-- == 1) {
            delete this;
        }
    }
};

void HandleClose(HOBJECT handle);
int32_t HandleCompare(HOBJECT a, HOBJECT b);
HOBJECT HandleCreate(CHandleObject* ptr, const char* handleName);
CHandleObject* HandleDereference(HOBJECT handle);
void HandleDestroy();
HOBJECT HandleDuplicate(HOBJECT handle);
void HandleInitialize();

#endif
