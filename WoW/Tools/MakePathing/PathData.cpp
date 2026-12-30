#include "PathData.h"
#include <cstdarg>
#include <cstdio>
#include <windows.h>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Os/OsFile.h"

void PathReport(const char* format, ...) {
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    fprintf(stderr, "MakePathing: %s\n", text);
}

CPathData::~CPathData() {
    this->Unload();
}

bool CPathData::Load(const char* name) {
    void* data = nullptr;
    this->Unload();

    if (!SFile::LoadFile(name, &data, &this->m_size, 0, nullptr)) {
        this->m_size = 0;
        return false;
    }

    this->m_data = static_cast<uint8_t*>(data);

    if (!this->m_size) {
        this->Unload();
    }

    return this->m_data != nullptr;
}

void CPathData::Unload() {
    if (this->m_data) {
        SFile::Unload(this->m_data);
    }

    this->m_data = nullptr;
    this->m_size = 0;
}

bool PathSaveFile(const char* project, const char* name, const void* data, uint32_t size) {
    static volatile long s_count;
    char path[PATHDATA_MAX_NAME * 2];
    char partial[PATHDATA_MAX_NAME * 2 + 32];

    // The names come from the maps: none may lead out of the project.
    if (SStrStr(name, "..") || SStrChr(name, ':') || name[0] == '\\') {
        PathReport("%s: not a name in the game's directories", name);
        return false;
    }

    SStrPrintf(path, sizeof(path), "%s\\%s", project, name);
    SStrPrintf(partial, sizeof(partial), "%s.%u-%u.tmp", path, static_cast<uint32_t>(GetCurrentProcessId()), static_cast<uint32_t>(InterlockedIncrement(&s_count)));
    char* last = SStrChrR(path, '\\');
    *last = 0;
    OsCreateDirectory(path, 1);
    *last = '\\';

    HOSFILE file = OsCreateFile(partial, OS_GENERIC_WRITE, 0, OS_CREATE_ALWAYS, OS_FILE_ATTRIBUTE_NORMAL, OS_FILE_TYPE_ANY);
    uint32_t written = 0;
    bool isWritten = file != HOSFILE_INVALID && OsWriteFile(file, data, size, &written) && written == size;

    if (file != HOSFILE_INVALID) {
        OsCloseFile(file);
    }

    // OsMoveFile does not replace a file.
    if (!isWritten || !MoveFileExA(partial, path, MOVEFILE_REPLACE_EXISTING)) {
        PathReport("could not write %s", path);
        OsDeleteFile(partial);
        return false;
    }

    return true;
}

bool PathLoadFile(const char* project, const char* name, TSGrowableArray<uint8_t>& data) {
    char path[PATHDATA_MAX_NAME * 2];
    SStrPrintf(path, sizeof(path), "%s\\%s", project, name);
    return PathLoadFile(path, data);
}

bool PathLoadFile(const char* path, TSGrowableArray<uint8_t>& data) {
    if (!OsFileExists(path)) {
        return false;
    }

    HOSFILE file = OsCreateFile(path, OS_GENERIC_READ, 1, OS_OPEN_EXISTING, OS_FILE_ATTRIBUTE_NORMAL, OS_FILE_TYPE_ANY);

    if (file == HOSFILE_INVALID) {
        return false;
    }

    uint32_t read = 0;
    data.SetCount(static_cast<uint32_t>(OsGetFileSize(file)));
    bool isRead = OsReadFile(file, data.Ptr(), data.Count(), &read) && read == data.Count();
    OsCloseFile(file);
    return isRead;
}

void PathDeleteFile(const char* project, const char* name) {
    char path[PATHDATA_MAX_NAME * 2];
    SStrPrintf(path, sizeof(path), "%s\\%s", project, name);
    OsDeleteFile(path);
}

bool CPathChunkReader::Next(PATHCHUNK& chunk) {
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
