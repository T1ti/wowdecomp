#ifndef ENGINE_SOURCE_BASE_STATUS_H
#define ENGINE_SOURCE_BASE_STATUS_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Base/Types.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"

class CStatus {
    public:
    struct STATUSENTRY {
        /* 0000 */ char* text;
        /* 0004 */ STATUS_TYPE severity;
        /* 0008 */ TSLink<CStatus::STATUSENTRY> link;

        ~STATUSENTRY();
    };

    /* 0004 */ TSExplicitList<CStatus::STATUSENTRY, offsetof(CStatus::STATUSENTRY, link)> m_statusList;
    /* 0010 */ STATUS_TYPE m_highestSeverity;

    virtual ~CStatus();
    virtual void Display();
    virtual void Add(STATUS_TYPE severity, const char* format, ...);
    virtual void Add(const CStatus& source);
    virtual void Prepend(STATUS_TYPE severity, const char* format, ...);

    CStatus();
    void Clear();
    char* GetErrorStr(char* buffer, size_t bufchars, STATUS_TYPE minSeverity, const char* separator);
    char* GetErrorStrAlloc(STATUS_TYPE minSeverity, const char* separator);
    uint32_t GetErrorStrLen(STATUS_TYPE minSeverity, const char* separator);
    STATUS_TYPE GetHighestSeverity() const;
    int32_t IsEmpty();
};

// INLINED: 0.5.3 (0x0040DD90) and 0.9.1 name it; they take the first entry's, before the status kept the highest one.
inline STATUS_TYPE CStatus::GetHighestSeverity() const {
    return this->m_highestSeverity;
}

CStatus& GetGlobalStatusObj();

#endif
