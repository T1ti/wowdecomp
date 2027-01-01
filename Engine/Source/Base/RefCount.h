#ifndef ENGINE_SOURCE_BASE_REFCOUNT_H
#define ENGINE_SOURCE_BASE_REFCOUNT_H

#include <cstdint>

class TRefCnt {
    public:
    /* 0004 */ uint32_t m_refcnt;

    TRefCnt();
    virtual void DeleteSelf();
    virtual ~TRefCnt();

    // INLINED: the names are 0.5.3's.
    void IncrRef() {
        this->m_refcnt++;
    }

    // INLINED
    void DecrRef() {
        if (--this->m_refcnt == 0) {
            this->DeleteSelf();
        }
    }
};

#endif
