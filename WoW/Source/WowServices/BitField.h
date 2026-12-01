#ifndef WOW_SOURCE_WOWSERVICES_BITFIELD_H
#define WOW_SOURCE_WOWSERVICES_BITFIELD_H

#include <cstdint>
#include <cstring>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"

template <class T>
class TSBitField {
    public:
    /* 0000 */ uint32_t m_numBits;
    /* 0004 */ T m_array;

    void Load(const void* data, uint32_t byteCount, int32_t bitCount);

    // INLINED: named by 12213's BitField.h:106 assert "GetCount() >= m.GetCount()".
    uint32_t GetCount() const {
        return this->m_numBits;
    }

    // INLINED bit accessors; no out-of-line copies in the client.
    bool IsSet(uint32_t bitNum) const {
        STORM_ASSERT(bitNum < m_numBits);
        return (this->m_array.m_data[bitNum >> 5] & (1 << (bitNum & 0x1F))) != 0;
    }

    void Set(uint32_t bitNum) {
        STORM_ASSERT(bitNum < m_numBits);
        this->m_array.m_data[bitNum >> 5] |= 1 << (bitNum & 0x1F);
    }

    void Clear(uint32_t bitNum) {
        STORM_ASSERT(bitNum < m_numBits);
        this->m_array.m_data[bitNum >> 5] &= ~(1 << (bitNum & 0x1F));
    }
};

// INLINED
template <class T>
void TSBitField<T>::Load(const void* data, uint32_t byteCount, int32_t bitCount) {
#if defined(WOWDECOMP_ASSERTIONS)
    if (bitCount != -1) {
        STORM_ASSERT(byteCount == static_cast<uint32_t>(((bitCount - 1) / (sizeof(this->m_array.m_data[0]) * 8)) + 1) * sizeof(this->m_array.m_data[0])); // 12213: "byteCount == (uint)(((bitCount - 1) / (m_array.SizeOfElement() * 8)) + 1) * m_array.SizeOfElement()"
    }
#endif
    uint32_t count = bitCount == -1 ? byteCount * 8 : bitCount;
    this->m_numBits = count;
    this->m_array.SetCount(count ? ((count - 1) >> 5) + 1 : 0);
    memcpy(this->m_array.m_data, data, byteCount);
}

#endif
