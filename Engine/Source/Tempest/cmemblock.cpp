#include <cstddef>
#include <cstdint>
#include <cstring>
#include "Engine/Source/Tempest/cmemblock.h"
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: ba4475ac manual
// OFFSET: 0x009844E0
void CMemBlock::Set32b_(uint32_t* dest, uint32_t value, uint32_t bytes) {
    uint32_t blocks = bytes >> 4;
    uint32_t remaining = (bytes >> 2) - 4 * (bytes >> 4);

    for (; blocks; blocks--) {
        dest[0] = value;
        dest[1] = value;
        dest[2] = value;
        dest[3] = value;
        dest += 4;
    }

    switch (remaining) {
        case 3:
            dest[2] = value;
        case 2:
            dest[1] = value;
        case 1:
            dest[0] = value;
    }
}

// VERIFY: f0c9764e auto
// OFFSET: 0x00984540
void CMemBlock::Set32b_(uint8_t* dest, uint8_t value, uint32_t bytes) {
    uint32_t head = static_cast<uint32_t>(-reinterpret_cast<intptr_t>(dest)) & 3;
    uint32_t tail = (bytes - head) & 3;
    uint32_t body = bytes - tail - head;

    switch (head) {
        case 3:
            dest[2] = value;
        case 2:
            dest[1] = value;
        case 1:
            dest[0] = value;
    }

    uint8_t* cur = dest + head;

    if (body) {
        STORM_ASSERT((body & 0x3) == 0);
        CMemBlock::Set32b_(reinterpret_cast<uint32_t*>(cur), value | ((value | ((value | (value << 8)) << 8)) << 8), body);
        cur += body;
    }

    switch (tail) {
        case 3:
            cur[2] = value;
        case 2:
            cur[1] = value;
        case 1:
            cur[0] = value;
    }
}

// VERIFY: 24816e3e auto
// OFFSET: 0x009845D0
void CMemBlock::SetM_(uint8_t* dest, uint8_t value, uint32_t bytes) {
    if (bytes >= 16) {
        CMemBlock::Set32b_(dest, value, bytes);
        return;
    }

    switch (bytes) {
        case 15:
            dest[14] = value;
        case 14:
            dest[13] = value;
        case 13:
            dest[12] = value;
        case 12:
            dest[11] = value;
        case 11:
            dest[10] = value;
        case 10:
            dest[9] = value;
        case 9:
            dest[8] = value;
        case 8:
            dest[7] = value;
        case 7:
            dest[6] = value;
        case 6:
            dest[5] = value;
        case 5:
            dest[4] = value;
        case 4:
            dest[3] = value;
        case 3:
            dest[2] = value;
        case 2:
            dest[1] = value;
        case 1:
            dest[0] = value;
    }
}

// INLINED
inline void CMemBlock::Free() {
    if (this->mem_) {
        STORM_ASSERT(mem_ <= mem && size_ >= size);
        if (this->mem_ != reinterpret_cast<uint8_t*>(-1)) {
            SMemFree(this->mem_, __FILE__, __LINE__, 0);
        }

        this->size = 0;
        this->size_ = 0;
        this->mem = nullptr;
        this->mem_ = nullptr;
    }
}

// VERIFY: e1352d2f manual
// OFFSET: [0x00984670, 0x00984770]
CMemBlock::~CMemBlock() {
    this->Free();
}

// VERIFY: 2b816450 manual
// OFFSET: 0x009846B0
void CMemBlock::Constructor_(uint32_t size, uint32_t offset, const char* name, int32_t line) {
    this->Free();

    uint8_t* block = size + offset ? static_cast<uint8_t*>(SMemAlloc(size + offset, __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY)) : reinterpret_cast<uint8_t*>(-1);

    this->mem_ = block;
    STORM_ASSERT(mem_ != nullptr); // 12213: "mem_ != __null"
    this->size_ = size + offset;
    this->size = size;
    this->mem = block + offset;
}

// VERIFY: 65708b0d auto
// OFFSET: 0x00984730
CMemBlock::CMemBlock(uint32_t size, uint32_t offset, const char* name, int32_t line) {
    this->mem_ = nullptr;
    this->Constructor_(size, offset, name, line);
}

// VERIFY: c22b0826 manual
// OFFSET: 0x009847D0
bool CMemBlock::Resize(uint32_t size, bool keep) {
    if (size != this->size) {
        uint32_t offset = this->size_ - this->size;
        uint32_t total = offset + size;
        uint8_t* block;

        STORM_ASSERT(IsValid()); // 12213: cmemblock.h:92
        if (this->mem_ == reinterpret_cast<uint8_t*>(-1)) {
            block = static_cast<uint8_t*>(SMemAlloc(total, __FILE__, __LINE__, 0));
        } else {
            block = static_cast<uint8_t*>(SMemReAlloc(this->mem_, total, __FILE__, __LINE__, 0));
        }

        this->mem_ = block;
        this->mem = block + offset;

        if (size > this->size) {
            memset(this->mem + this->size, 0, size - this->size);
        }

        STORM_ASSERT(mem_ != nullptr); // 12213: "mem_ != __null"
        this->size_ = total;
        this->size = size;
    }

    if (!keep) {
        CMemBlock::SetM_(this->mem, 0, this->size);
    }

    return true;
}

#if defined(WOWDECOMP_TOOL_FEATURES)

// Not in the 3.3.5a binary: names, signatures and bodies from 0.5.3. Most are still in Blizzard's Tempest in 2019 (the
// Warcraft III World Editor): the library had them all along, the linker left them out of the client.

CMemBlock::CMemBlock(const CMemBlock& m) {
    this->mem_ = nullptr;
    STORM_ASSERT(m.IsValid());
    STORM_ASSERT(m.mem_ <= m.mem && m.size_ >= m.size);
    this->Constructor_(m.size, m.size_ - m.size, nullptr, 0);
    const uint32_t copied = this->Copy_(m);
    STORM_ASSERT(copied == size_);
    (void)copied;
}

CMemBlock& CMemBlock::operator=(const CMemBlock& m) {
    if (this == &m) {
        return *this; // 0.5.3 frees the block first, then copies from it
    }

    STORM_ASSERT(m.IsValid());
    STORM_ASSERT(m.mem_ <= m.mem && m.size_ >= m.size);
    this->Constructor_(m.size, m.size_ - m.size, nullptr, 0);
    const uint32_t copied = this->Copy_(m);
    STORM_ASSERT(copied == size_);
    (void)copied;
    return *this;
}

uint32_t CMemBlock::Copy(const CMemBlock& from) {
    STORM_ASSERT(this->IsValid());
    STORM_ASSERT(from.IsValid());

    uint32_t bytes = this->size < from.size ? this->size : from.size;
    memmove(this->mem, from.mem, bytes);
    return bytes;
}

uint32_t CMemBlock::Copy_(const CMemBlock& from) {
    STORM_ASSERT(this->IsValid());
    STORM_ASSERT(from.IsValid());

    uint32_t bytes = this->size_ < from.size_ ? this->size_ : from.size_;
    memmove(this->mem_, from.mem_, bytes);
    return bytes;
}

int32_t CMemBlock::Compare(const CMemBlock& to) const {
    STORM_ASSERT(this->IsValid());
    STORM_ASSERT(to.IsValid());
    return memcmp(this->mem, to.mem, this->size < to.size ? this->size : to.size);
}

int32_t CMemBlock::Compare_(const CMemBlock& to) const {
    STORM_ASSERT(this->IsValid());
    STORM_ASSERT(to.IsValid());
    return memcmp(this->mem_, to.mem_, this->size_ < to.size_ ? this->size_ : to.size_);
}

bool CMemBlock::Swap(CMemBlock& with) {
    STORM_ASSERT(this->IsValid());
    STORM_ASSERT(with.IsValid());
    STORM_ASSERT(size_ >= size && with.size_ >= with.size);
    STORM_ASSERT(mem_ <= mem && with.mem_ <= with.mem);

    uint8_t* tmem_ = this->mem_;
    uint8_t* tmem = this->mem;
    uint32_t tsize_ = this->size_;
    uint32_t tsize = this->size;
    this->mem_ = with.mem_;
    this->mem = with.mem;
    this->size_ = with.size_;
    this->size = with.size;
    with.mem_ = tmem_;
    with.mem = tmem;
    with.size_ = tsize_;
    with.size = tsize;
    return true;
}

void CMemBlock::Detach(uint8_t*& mem, uint32_t& size) {
    STORM_ASSERT(this->size_ == this->size);
    mem = this->mem_;
    size = this->size_;
    this->mem_ = nullptr;
    this->mem = nullptr;
    this->size_ = 0;
    this->size = 0;
}

void CMemBlock::Attach(uint8_t* mem, uint32_t size) {
    STORM_ASSERT(this->IsValid() == false);
    STORM_ASSERT(mem != nullptr);
    this->mem_ = mem;
    this->mem = mem;
    this->size_ = size;
    this->size = size;
}

void CMemBlock::Detach_(uint8_t*& mem, uint32_t& size, uint8_t*& mem_, uint32_t& size_) {
    mem_ = this->mem_;
    mem = this->mem;
    size_ = this->size_;
    size = this->size;
    this->mem_ = nullptr;
    this->mem = nullptr;
    this->size_ = 0;
    this->size = 0;
}

void CMemBlock::Attach_(uint8_t* mem, uint32_t size, uint8_t* mem_, uint32_t size_) {
    STORM_ASSERT(this->IsValid() == false);
    STORM_ASSERT(size_ >= size);
    STORM_ASSERT(mem == mem_ + (size_ - size));
    this->mem_ = mem_;
    this->mem = mem;
    this->size_ = size_;
    this->size = size;
}

#endif
