#ifndef ENGINE_SOURCE_TEMPEST_CPRIORITYQ_H
#define ENGINE_SOURCE_TEMPEST_CPRIORITYQ_H

#include <typeinfo>
#include "Engine/Source/Tempest/cdyntable.h"

// 12213 RTTI: CPriorityQ<T, B> : CDynTable<T>, with B the element type T points
// to (CPriorityQ<CGxuLight*, CGxuLight> in 0.5.3; B == T for value queues).
// A binary heap from entry 1, entry 0 is never used. B needs an operator>=: the
// entry that is >= all the others comes out first. Method names are the 0.9.1
// and Warcraft III ones.
template <class T, class B>
class CPriorityQ : public CDynTable<T> {
    public:
    // OFFSET: [0x006BB8F0, 0x007A0ED0, 0x007F0D40, 0x0097D730]
    explicit CPriorityQ(const CDynParms& dp)
        : CDynTable<T>(dp, 0, typeid(T).raw_name(), SLOG_OBJECT) {
        STORM_ASSERT(this->IsValid()); // 12213: "CPriorityQ<T, B>: construction of base class failed."
        const bool grew = this->Grow();
        STORM_ASSERT(grew); // 12213: "this->Grow()"
        (void)grew;
    }

    uint32_t EntriesInQueue() const {
        STORM_ASSERT(this->Used() > 0);
        return this->Used() - 1;
    }

    bool HasEntries() const {
        STORM_ASSERT(this->Used() > 0);
        return this->Used() > 1;
    }

    // OFFSET: [0x007A0F50, 0x007F0DC0]
    void Enqueue(T k) {
        this->Grow();

        uint32_t entry = this->Used() - 1;

        while (entry > 1) {
            uint32_t parent = entry >> 1;

            if (!(Base(k) >= Base((*this)[parent]))) {
                break;
            }

            (*this)[entry] = (*this)[parent];
            entry = parent;
        }

        (*this)[entry] = k;
    }

    // OFFSET: [0x0097E080, 0x007F1280]
    T Dequeue() {
        T root = (*this)[1];
        T k = (*this)[this->Used() - 1];

        this->RemoveLast();

        if (this->Used() < 2) {
            return root;
        }

        uint32_t hbound = this->Used() - 1;
        uint32_t lbound = hbound >> 1;
        uint32_t entry = 1;

        while (entry <= lbound) {
            uint32_t child = 2 * entry;

            if (child < hbound && Base((*this)[child + 1]) >= Base((*this)[child])) {
                child++;
            }

            if (Base(k) >= Base((*this)[child])) {
                break;
            }

            (*this)[entry] = (*this)[child];
            entry = child;
        }

        (*this)[entry] = k;

        return root;
    }

    void DiscardAll() {
        this->RemoveAll();
        const bool grew = this->Grow();
        STORM_ASSERT(grew); // Warcraft III: "this->Grow()"
        (void)grew;
    }

    private:
    static const B& Base(const B& k) { return k; } // (inferred)
    static const B& Base(const B* k) { return *k; } // (inferred)
};

#endif
