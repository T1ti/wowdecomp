#ifndef WOW_TOOLS_MAKEPATHING_PATHDATA_H
#define WOW_TOOLS_MAKEPATHING_PATHDATA_H

// The game's files (SFile), the project's, and what they add up to.

#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"

// The names of files, and room for them
static const uint32_t PATHDATA_MAX_NAME = 260;

// To stderr, a line at a time; from every thread
void PathReport(const char* format, ...);

// A file of the archives or directories, in memory
class CPathData {
    public:
    uint8_t* m_data = nullptr;
    uint32_t m_size = 0;

    CPathData() = default;
    ~CPathData();
    CPathData(const CPathData&) = delete;
    CPathData& operator=(const CPathData&) = delete;

    // False without a file; one of no bytes counts as none.
    bool Load(const char* name);
    void Unload();
};

// Writes a file of the project, name as in the game's archives. Under another name first, so the file there is always
// whole: safe from several threads and processes. Reports what goes wrong.
bool PathSaveFile(const char* project, const char* name, const void* data, uint32_t size);

// The project's own file, whatever the game has under that name
bool PathLoadFile(const char* project, const char* name, TSGrowableArray<uint8_t>& data);
void PathDeleteFile(const char* project, const char* name);

// Storm's CRC over several pieces: what a file was made from
class CPathCrc {
    public:
    CPathCrc() {
        SCrcCompute(nullptr, 0, &this->m_crc, SCRC_INITIALIZE);
    }

    void Add(const void* data, uint32_t size) {
        SCrcCompute(data, size, &this->m_crc, SCRC_PROCESS);
    }

    void Add(uint32_t value) {
        this->Add(&value, sizeof(value));
    }

    uint32_t Get() const {
        uint32_t crc = this->m_crc;
        SCrcCompute(nullptr, 0, &crc, SCRC_FINALIZE);
        return crc;
    }

    private:
    uint32_t m_crc = 0;
};

#endif
