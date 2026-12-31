#ifndef WOW_COMMON_IFFFILE_H
#define WOW_COMMON_IFFFILE_H

// Tool features: the chunks (SIffChunk) of a file in memory, for the tools and writers. The client walks its files by
// pointers of its own and writes none. The names are inferred.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"

// A chunk in its file
struct IFFCHUNK {
    uint32_t token = 0;
    uint32_t size = 0;
    const uint8_t* data = nullptr;

    // The structure at an offset, null when it is not all inside
    template <class T>
    const T* Get(uint32_t offset, uint32_t count = 1) const {
        return static_cast<uint64_t>(offset) + static_cast<uint64_t>(count) * sizeof(T) <= this->size ? reinterpret_cast<const T*>(this->data + offset) : nullptr;
    }
};

// Walks the chunks of a file, or those in a chunk.
class CIffReader {
    public:
    CIffReader(const uint8_t* data, uint32_t size) : m_data(data), m_end(data + size) {
    }

    bool Next(IFFCHUNK& chunk);

    // At the end: nothing is cut off.
    bool IsWhole() const {
        return this->m_whole;
    }

    private:
    const uint8_t* m_data;
    const uint8_t* m_end;
    bool m_whole = true;
};

// Appends chunks to a buffer. They may nest (a WMO's MOGP wraps the whole group): BeginChunk returns the chunk's offset
// and EndChunk patches its size.
class CIffWriter {
    public:
    TSGrowableArray<uint8_t>& m_out;

    explicit CIffWriter(TSGrowableArray<uint8_t>& out);

    uint32_t BeginChunk(uint32_t token);
    void EndChunk(uint32_t chunkOffset);
    // data null: zeros
    void Write(const void* data, uint32_t size);
    void WriteChunk(uint32_t token, const void* data, uint32_t size);
};

#endif

#endif
