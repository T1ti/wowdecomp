#ifndef WOW_TOOLS_MAKEPATHING_PATHMAP_H
#define WOW_TOOLS_MAKEPATHING_PATHMAP_H

// All tiles of a map, on several threads, in as little memory as the order of the tiles allows. A tile's file is the
// same whatever the number of threads and whichever other tiles are made with it.

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/Source/SLock.h"
#include "PathArea.h"
#include "PathInputs.h"
#include "PathResources.h"
#include "PathTerrain.h"
#include "PathTile.h"
#include "WoW/Common/MapDefs.h"

struct PATHMAPOPTIONS {
    char map[PATHDATA_MAX_NAME] = {}; // "Azeroth"
    char project[PATHDATA_MAX_NAME] = {}; // the files go to World\Maps\<map> in it
    TSGrowableArray<PATHTILERANGE> tiles; // none: the whole map
    // With the tiles that objects of these reach, and of the tiles round them those that a change of these has put out of
    // date
    bool isWithReached = false;
    uint32_t threads = 1;
    bool isForced = false; // makes also the tiles that have not changed
};

// What the tiles of a map were made from: World\Maps\<map>\<map>.pathlog, a line of x, y, the CRC of all that went into
// the tile and that of its file, NO_FILE for one without floors that gets none. A run that was stopped goes on where it
// was.
class CPathLog {
    public:
    static const uint32_t NO_FILE = 0;

    void Load(const char* project, const char* map);
    // It was made, or found to have no floors.
    bool IsKnown(int32_t x, int32_t y) const {
        return this->m_entries[y][x].isKnown;
    }

    bool IsCurrent(int32_t x, int32_t y, uint32_t inputs) const;
    // The file is as the tool wrote it.
    bool HasOwnFile(int32_t x, int32_t y) const;
    // From every thread
    void Set(int32_t x, int32_t y, uint32_t inputs, uint32_t file);

    static void GetTileName(const char* map, int32_t x, int32_t y, char (&name)[PATHDATA_MAX_NAME]);

    private:
    struct ENTRY {
        bool isKnown;
        uint32_t inputs;
        uint32_t file;
    };

    const char* m_project = nullptr;
    const char* m_map = nullptr;
    char m_name[PATHDATA_MAX_NAME];
    SCritSect m_lock;
    ENTRY m_entries[MAP_AREAS_PER_AXIS][MAP_AREAS_PER_AXIS] = {}; // [y][x]
};

class CPathMap {
    public:
    CPathMap(const PATHMAPOPTIONS& options, CPathResources& resources);
    ~CPathMap();

    // True when every tile was made or already there
    bool MakeTiles();

    private:
    enum SELECTION : uint8_t {
        SELECTION_NONE,
        SELECTION_CHANGED, // round a tile that was asked for: only when it is out of date
        SELECTION_ASKED, // asked for, or reached by an object of such a tile
    };

    // A tile to be written, or a neighbor of one
    struct JOB {
        int32_t x = 0;
        int32_t y = 0;
        bool isMissing = false; // in the WDT only
        bool isWritten = false; // it is to be
        CPathInputs inputs;
        uint32_t allInputs = 0; // the CRC of its own, and of what it needs of its neighbors'
        JOB* neighbors[3][3] = {}; // [row + 1][column + 1], itself in the middle
        CPathTile* tile = nullptr; // with its floors; null before, when it is broken, and when nobody needs it any more
        uint32_t waiting = 0; // of the tiles round it, those whose floors are not made yet
        uint32_t users = 0; // tiles round it that are still to be written
    };

    typedef void (CPathMap::*THREADPROC)();

    const PATHMAPOPTIONS& m_options;
    CPathResources& m_resources;
    CPathMapHeader m_header;
    CPathLog m_log;
    SELECTION m_selection[MAP_AREAS_PER_AXIS][MAP_AREAS_PER_AXIS] = {}; // [y][x]
    JOB* m_places[MAP_AREAS_PER_AXIS][MAP_AREAS_PER_AXIS] = {}; // [y][x]
    TSGrowableArray<JOB*> m_jobs; // row by row
    THREADPROC m_threadProc = nullptr;
    volatile long m_nextInput = 0; // of m_jobs, for ReadInputs

    SCritSect m_lock; // of all below, and of the jobs' tile, waiting and users
    SSemaphore m_work; // counts the jobs in the next two
    TSGrowableArray<JOB*> m_floorJobs; // the last one is next
    TSGrowableArray<JOB*> m_readyJobs; // to be written
    uint32_t m_left = 0; // tiles to be written
    uint32_t m_count = 0;
    uint32_t m_failed = 0;
    uint32_t m_empty = 0;
    uint32_t m_crowded = 0;

    static uint32_t ThreadProc(void* param);
    // On all threads, until each comes back
    void RunThreads(THREADPROC proc);
    bool FindTiles();
    bool FindMapObjTiles();
    // Jobs for the selected tiles and those round them, with their inputs
    void AddJobs();
    void SelectReachedTiles();
    void ReadInputs();
    void PlanWork();
    void Work();
    void MakeFloors(JOB* job);
    void WriteTile(JOB* job);
};

#endif
