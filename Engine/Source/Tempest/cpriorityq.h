#ifndef ENGINE_SOURCE_TEMPEST_CPRIORITYQ_H
#define ENGINE_SOURCE_TEMPEST_CPRIORITYQ_H

#include <typeinfo>
#include "Engine/Source/Tempest/cdyntable.h"

// 12213 RTTI: CPriorityQ<T, B> : CDynTable<T>, with B the element type T points
// to (CPriorityQ<CGxuLight*, CGxuLight> in 0.5.3; B == T for value queues).
template <class T, class B>
class CPriorityQ : public CDynTable<T> {
    public:
    bool Empty() const { // (inferred)
        STORM_ASSERT(this->Used() > 0);
        return this->Used() <= 1;
    }

    using CDynTable<T>::Used;

    protected:
    explicit CPriorityQ(const uint32_t* params)
        : CDynTable<T>(params[0], params[1], typeid(T).raw_name()) {
        STORM_ASSERT(this->IsValid()); // 12213: "CPriorityQ<T, B>: construction of base class failed."
        const bool grew = this->Grow();
        STORM_ASSERT(grew); // 12213: "this->Grow()"
        (void)grew;
    }
};

#endif
