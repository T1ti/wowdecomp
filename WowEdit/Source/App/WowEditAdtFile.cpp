#include "WowEdit/Source/App/WowEditAdtFile.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstddef>
#include <cstdio>
#include <cstring>
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/Types.h"

// See WowEditAdtFile.h.

uint32_t WowEditChunkKey(int32_t chunkX, int32_t chunkY) {
    return static_cast<uint32_t>(chunkX + chunkY * MAP_CHUNKS_PER_MAP_AXIS);
}

int32_t WowEditChunkKeyX(uint32_t key) {
    return static_cast<int32_t>(key % MAP_CHUNKS_PER_MAP_AXIS);
}

int32_t WowEditChunkKeyY(uint32_t key) {
    return static_cast<int32_t>(key / MAP_CHUNKS_PER_MAP_AXIS);
}

uint32_t WowEditChunkTile(uint32_t key) {
    const uint32_t x = static_cast<uint32_t>(WowEditChunkKeyX(key)) / MAP_CHUNKS_PER_AREA_AXIS;
    const uint32_t y = static_cast<uint32_t>(WowEditChunkKeyY(key)) / MAP_CHUNKS_PER_AREA_AXIS;
    return x + y * MAP_AREAS_PER_AXIS;
}

// As CMap::PrepareArea names the tile it reads.
void WowEditTilePath(uint32_t tile, char (&path)[260]) {
    snprintf(path, sizeof(path), "%s\\%s_%u_%u.adt", CMap::mapPath, CMap::mapName, tile % MAP_AREAS_PER_AXIS, tile / MAP_AREAS_PER_AXIS);
}

// ---- CWowEditAdtView

static const uint32_t IFF_HEADER_SIZE = offsetof(SIffChunk, data);
static const uint32_t ADT_VERSION = 18;
static const uint32_t MCNR_WALK_SIZE = 448; // CMapChunk::ProcessIffChunks
static const uint32_t MCVT_SIZE = TERRAIN_CHUNK_VERTEX_COUNT * sizeof(float);

// The chunk at the offset, when it has the token and fits, with at least the minimum size; its data and size.
static uint8_t* IffChunkAt(uint8_t* data, uint32_t size, uint64_t offset, uint32_t token, uint32_t minimum, uint32_t* length) {
    if (offset + IFF_HEADER_SIZE > size) {
        return nullptr;
    }

    uint32_t header[2];
    memcpy(header, data + offset, sizeof(header));

    if (header[0] != token || header[1] < minimum || offset + IFF_HEADER_SIZE + header[1] > size) {
        return nullptr;
    }

    *length = header[1];
    return data + offset + IFF_HEADER_SIZE;
}

bool CWowEditAdtView::Open(void* data, uint32_t size) {
    this->m_data = static_cast<uint8_t*>(data);
    this->m_size = size;
    this->m_chunkInfo = nullptr;

    uint32_t length;
    const uint8_t* version = IffChunkAt(this->m_data, size, 0, SIffChunk::TOKEN_MVER, sizeof(uint32_t), &length);
    if (!version) {
        return false;
    }

    uint32_t number;
    memcpy(&number, version, sizeof(number));
    const uint64_t headerOffset = static_cast<uint64_t>(version - this->m_data) + length;
    const uint8_t* header = IffChunkAt(this->m_data, size, headerOffset, SIffChunk::TOKEN_MHDR, sizeof(SMAreaHeader), &length);
    if (number != ADT_VERSION || !header) {
        return false;
    }

    // MHDR's offsets count from its data.
    uint32_t mcin;
    memcpy(&mcin, header + offsetof(SMAreaHeader, mcin), sizeof(mcin));
    this->m_chunkInfo = IffChunkAt(this->m_data, size, static_cast<uint64_t>(header - this->m_data) + mcin, SIffChunk::TOKEN_MCIN,
        sizeof(SMChunkInfo) * MAP_CHUNKS_PER_AREA, &length);
    return this->m_chunkInfo != nullptr;
}

bool CWowEditAdtView::GetChunk(int32_t x, int32_t y, WowEditAdtChunk& chunk) const {
    chunk = {};

    if (!this->m_chunkInfo || x < 0 || x >= MAP_CHUNKS_PER_AREA_AXIS || y < 0 || y >= MAP_CHUNKS_PER_AREA_AXIS) {
        return false;
    }

    // MCIN's offsets count from the start of the file.
    uint32_t offset;
    memcpy(&offset, this->m_chunkInfo + (x + y * MAP_CHUNKS_PER_AREA_AXIS) * sizeof(SMChunkInfo) + offsetof(SMChunkInfo, offset), sizeof(offset));
    uint32_t length;
    uint8_t* data = IffChunkAt(this->m_data, this->m_size, offset, SIffChunk::TOKEN_MCNK, sizeof(SMChunk), &length);
    if (!data) {
        return false;
    }

    auto* header = reinterpret_cast<SMChunk*>(data);
    if (header->indexX != static_cast<uint32_t>(x) || header->indexY != static_cast<uint32_t>(y)) {
        return false;
    }

    // The sub-chunks, walked as CMapChunk::ProcessIffChunks walks them.
    uint8_t* cursor = data + sizeof(SMChunk);
    const uint8_t* end = data + length;

    while (cursor + IFF_HEADER_SIZE <= end) {
        uint32_t subHeader[2];
        memcpy(subHeader, cursor, sizeof(subHeader));
        uint8_t* subData = cursor + IFF_HEADER_SIZE;
        uint32_t subSize = subHeader[1];

        switch (subHeader[0]) {
            case SIffChunk::TOKEN_MCNR:
                subSize = MCNR_WALK_SIZE;

                if (subData + WOWEDIT_ADT_NORMALS_SIZE <= end) {
                    chunk.normals = reinterpret_cast<int8_t*>(subData);
                }

                break;

            case SIffChunk::TOKEN_MCVT:
                if (subSize >= MCVT_SIZE && subData + MCVT_SIZE <= end) {
                    chunk.height = reinterpret_cast<float*>(subData);
                }

                break;

            case SIffChunk::TOKEN_MCAL:
                subSize = header->sizeAlpha >= IFF_HEADER_SIZE ? header->sizeAlpha - IFF_HEADER_SIZE : subSize;
                break;

            case SIffChunk::TOKEN_MCLQ:
                subSize = header->sizeLiquid > IFF_HEADER_SIZE ? header->sizeLiquid - IFF_HEADER_SIZE : subSize;
                break;
        }

        if (subSize > static_cast<uint32_t>(end - subData)) {
            break;
        }

        cursor = subData + subSize;
    }

    if (!chunk.height || !chunk.normals) {
        chunk = {};
        return false;
    }

    chunk.header = header;
    return true;
}

// ---- CWowEditTileWriter

CWowEditTileWriter::~CWowEditTileWriter() {
    for (uint32_t i = 0; i < this->m_staged.Count(); i++) {
        if (this->m_staged[i].temp[0]) {
            DeleteFileA(this->m_staged[i].temp);
        }
    }
}

bool CWowEditTileWriter::Stage(const char* target, const void* data, uint32_t size) {
    Staged* staged = this->m_staged.New();
    *staged = {};

    if (snprintf(staged->target, sizeof(staged->target), "%s", target) >= static_cast<int>(sizeof(staged->target))
        || snprintf(staged->temp, sizeof(staged->temp), "%s.wowedit-save", target) >= static_cast<int>(sizeof(staged->temp))) {
        staged->temp[0] = '\0';
        return false;
    }

    // A tile only in the MPQs gets its folders in the project (World\Maps\<map>\).
    char folder[MAX_PATH];
    snprintf(folder, sizeof(folder), "%s", target);
    if (char* separator = strrchr(folder, '\\')) {
        *separator = '\0';
        OsCreateDirectory(folder, 1);
    }

    HANDLE file = CreateFileA(staged->temp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        staged->temp[0] = '\0';
        return false;
    }

    DWORD written = 0;
    const bool complete = WriteFile(file, data, size, &written, nullptr) && written == size && FlushFileBuffers(file);
    CloseHandle(file);
    return complete;
}

bool CWowEditTileWriter::Publish() {
    AsyncFileReadWaitAll();
    bool published = true;

    for (uint32_t i = 0; i < this->m_staged.Count(); i++) {
        Staged& staged = this->m_staged[i];

        if (MoveFileExA(staged.temp, staged.target, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            staged.temp[0] = '\0';
        } else {
            ConsolePrintf("WowEdit: could not replace %s (Windows error %u)", staged.target, GetLastError());
            published = false;
        }
    }

    return published;
}

#endif
