#ifndef ENGINE_SOURCE_TEMPEST_CDYNTABLE_H
#define ENGINE_SOURCE_TEMPEST_CDYNTABLE_H

#include <cstdint>
#include <cstring>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/cmemblock.h"

// 0.5.3 type: how many entries a table holds from the start, and how many it
// takes each time it is full.
class CDynParms {
    public:
    /* 0000 */ uint32_t prealloc;
    /* 0004 */ uint32_t expandf;
};

// Member and method names are the 0.5.3 ones.
template <class T>
class CDynTable : public CMemBlockT<T> {
    public:
    CDynTable(const CDynParms& dp, uint32_t offset, const char* name, int32_t line)
        : CMemBlockT<T>(sizeof(T) * dp.prealloc, offset, name, line),
          expand(dp.expandf), iallocated(dp.prealloc), iused(0) {
    }

    uint32_t Used() const {
        STORM_ASSERT(this->IsValid());
        return this->iused;
    }

    const T& operator[](uint32_t i) const {
        STORM_ASSERT(this->IsValid() && i < iused);
        return reinterpret_cast<const T*>(this->mem)[i];
    }

    T& operator[](uint32_t i) {
        STORM_ASSERT(this->IsValid() && i < iused);
        return reinterpret_cast<T*>(this->mem)[i];
    }

    bool Grow(const T* entry = nullptr, uint32_t count = 1) {
        STORM_ASSERT(this->IsValid());

        if (!count) {
            return true;
        }

        if (this->iused + count > this->iallocated) {
            uint32_t toexpand = this->expand;

            if (!toexpand) {
                return false;
            }

            uint32_t needed = this->iused - this->iallocated + count;
            if (toexpand <= needed) {
                toexpand = needed;
            }

            if (!this->Resize(sizeof(T) * (toexpand + this->iallocated), true)) {
                return false;
            }

            this->iallocated += toexpand;
        }

        uint32_t at = this->iused;
        this->iused += count;

        if (entry) {
            this->SetEntry(at, entry, count);
        }

        return true;
    }

    // Copies count entries over the ones from "at", stopping at the last used.
    void SetEntry(uint32_t at, const T* entry, uint32_t count) {
        STORM_ASSERT(this->IsValid());

        uint32_t end = at + count < this->iused ? at + count : this->iused;

        for (uint32_t i = at; i < end; i++) {
            reinterpret_cast<T*>(this->mem)[i] = *entry++;
        }
    }

    // OFFSET: 0x007A0C70 for the eight-byte record instantiations.
    bool Remove(uint32_t at, uint32_t count) {
        STORM_ASSERT(this->IsValid());

        if (at >= this->iused) {
            return false;
        }

        if (at + count > this->iused) {
            count = this->iused - at;
        }

        uint32_t moventries = this->iused - at - count;
        if (moventries) {
            memmove(&(*this)[at], &(*this)[at + count], sizeof(T) * moventries);
        }

        this->iused -= count;
        return true;
    }

    // INLINED
    bool RemoveLast() {
        return this->iused ? this->Remove(this->iused - 1, 1) : false;
    }

    void RemoveAll() {
        STORM_ASSERT(this->IsValid());
        this->iused = 0;
    }

    private:
    /* 0014 */ uint32_t expand;
    /* 0018 */ uint32_t iallocated;
    /* 001C */ uint32_t iused;
};

#endif
