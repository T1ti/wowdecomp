#ifndef ENGINE_SOURCE_TEMPEST_CMEMBLOCK_H
#define ENGINE_SOURCE_TEMPEST_CMEMBLOCK_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/CEntity.h"

class CMemBlock : public CEntity {
    public:
    CMemBlock(uint32_t size, uint32_t offset, const char* name, int32_t line);
    virtual ~CMemBlock();
    bool Resize(uint32_t size, bool keep);

#if defined(WOWDECOMP_TOOL_FEATURES)
    CMemBlock(const CMemBlock& m);
    CMemBlock& operator=(const CMemBlock& m);
    // The names that end in _ take the whole block, with the room in front of the data.
    void Attach(uint8_t* mem, uint32_t size);
    void Attach_(uint8_t* mem, uint32_t size, uint8_t* mem_, uint32_t size_);
    int32_t Compare(const CMemBlock& to) const;
    int32_t Compare_(const CMemBlock& to) const;
    uint32_t Copy(const CMemBlock& from);
    uint32_t Copy_(const CMemBlock& from);
    void Detach(uint8_t*& mem, uint32_t& size);
    void Detach_(uint8_t*& mem, uint32_t& size, uint8_t*& mem_, uint32_t& size_);
    bool Swap(CMemBlock& with);
#endif

    protected:
    bool IsValid() const { return this->mem_ != nullptr; } // (inferred)

    private:
    /* 0004 */ uint8_t* mem_;
    /* 0008 */ uint32_t size_;

    protected:
    /* 000C */ uint8_t* mem;

    private:
    /* 0010 */ uint32_t size;

    void Free(); // (inferred)

    protected:
    static void Set32b_(uint32_t* dest, uint32_t value, uint32_t bytes);
    static void Set32b_(uint8_t* dest, uint8_t value, uint32_t bytes);
    static void SetM_(uint8_t* dest, uint8_t value, uint32_t bytes);
    void Constructor_(uint32_t size, uint32_t offset, const char* name, int32_t line);
};

// 12213 RTTI: CDynTable<T> : CMemBlockT<T> : CMemBlock.
template <class T>
class CMemBlockT : public CMemBlock {
    protected:
    CMemBlockT(uint32_t size, uint32_t offset, const char* name, int32_t line)
        : CMemBlock(size, offset, name, line) {
    }
};

#endif
