#include "WoW/Common/IffFile.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstddef>
#include <cstring>
#include "WoW/Source/WorldClient/Types.h"

bool CIffReader::Next(IFFCHUNK& chunk) {
    const uint32_t headerSize = offsetof(SIffChunk, data);

    if (static_cast<size_t>(this->m_end - this->m_data) < headerSize) {
        return false;
    }

    const SIffChunk* header = reinterpret_cast<const SIffChunk*>(this->m_data);
    chunk.token = header->token;
    chunk.size = header->size;
    chunk.data = this->m_data + headerSize;

    if (chunk.size > static_cast<size_t>(this->m_end - chunk.data)) {
        this->m_whole = false;
        return false;
    }

    this->m_data = chunk.data + chunk.size;
    return true;
}

CIffWriter::CIffWriter(TSGrowableArray<uint8_t>& out)
    : m_out(out) {
}

void CIffWriter::Write(const void* data, uint32_t size) {
    uint32_t offset = this->m_out.m_count;
    this->m_out.SetCount(offset + size);

    if (size) {
        if (data) {
            memcpy(&this->m_out.m_data[offset], data, size);
        } else {
            memset(&this->m_out.m_data[offset], 0, size);
        }
    }
}

uint32_t CIffWriter::BeginChunk(uint32_t token) {
    uint32_t offset = this->m_out.m_count;
    uint32_t header[2] = { token, 0 };
    this->Write(header, sizeof(header));
    return offset;
}

void CIffWriter::EndChunk(uint32_t chunkOffset) {
    uint32_t size = this->m_out.m_count - chunkOffset - 8;
    memcpy(&this->m_out.m_data[chunkOffset + 4], &size, sizeof(size));
}

void CIffWriter::WriteChunk(uint32_t token, const void* data, uint32_t size) {
    uint32_t chunk = this->BeginChunk(token);
    this->Write(data, size);
    this->EndChunk(chunk);
}

#endif
