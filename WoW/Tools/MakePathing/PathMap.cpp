#include "PathMap.h"
#include <cfloat>
#include <cmath>
#include <cstdio>
#include "Engine/Source/BlizzardCore/Source/System/Thread/Thread.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/SInterlocked.h"
#include "PathMapObj.h"

// ---- The log

void CPathLog::GetTileName(const char* map, int32_t x, int32_t y, char (&name)[PATHDATA_MAX_NAME]) {
    SStrPrintf(name, sizeof(name), "World\\Maps\\%s\\%s_%02d_%02d.pm4", map, map, x, y);
}

void CPathLog::Load(const char* project, const char* map) {
    TSGrowableArray<uint8_t> data;
    this->m_project = project;
    this->m_map = map;
    SStrPrintf(this->m_name, sizeof(this->m_name), "World\\Maps\\%s\\%s.pathlog", map, map);

    if (!PathLoadFile(project, this->m_name, data)) {
        return;
    }

    *data.New() = 0;

    for (const char* line = reinterpret_cast<const char*>(data.Ptr()); line; line = SStrChr(line, '\n')) {
        line += *line == '\n';
        int32_t x;
        int32_t y;
        ENTRY entry;
        entry.isKnown = true;

        if (sscanf_s(line, "%d %d %X %X", &x, &y, &entry.inputs, &entry.file) == 4 && x >= 0 && y >= 0 && x < MAP_AREAS_PER_AXIS && y < MAP_AREAS_PER_AXIS) {
            this->m_entries[y][x] = entry;
        }
    }
}

bool CPathLog::HasOwnFile(int32_t x, int32_t y) const {
    const ENTRY& entry = this->m_entries[y][x];
    TSGrowableArray<uint8_t> data;
    char name[PATHDATA_MAX_NAME];
    GetTileName(this->m_map, x, y, name);

    if (!entry.isKnown || entry.file == NO_FILE || !PathLoadFile(this->m_project, name, data)) {
        return false;
    }

    CPathCrc crc;
    crc.Add(data.Ptr(), data.Count());
    return crc.Get() == entry.file;
}

bool CPathLog::IsCurrent(int32_t x, int32_t y, uint32_t inputs) const {
    const ENTRY& entry = this->m_entries[y][x];
    return entry.isKnown && entry.inputs == inputs && (entry.file == NO_FILE || this->HasOwnFile(x, y));
}

void CPathLog::Set(int32_t x, int32_t y, uint32_t inputs, uint32_t file) {
    this->m_lock.Enter();
    ENTRY& entry = this->m_entries[y][x];
    entry.isKnown = true;
    entry.inputs = inputs;
    entry.file = file;
    TSGrowableArray<char> text;
    text.Reserve(MAP_AREA_COUNT * 32, 0);

    for (int32_t i = 0; i < MAP_AREA_COUNT; i++) {
        const ENTRY& line = this->m_entries[i / MAP_AREAS_PER_AXIS][i % MAP_AREAS_PER_AXIS];

        if (line.isKnown) {
            char buffer[64];
            size_t length = SStrPrintf(buffer, sizeof(buffer), "%d %d %08X %08X\n", i % MAP_AREAS_PER_AXIS, i / MAP_AREAS_PER_AXIS, line.inputs, line.file);
            text.Add(static_cast<uint32_t>(length), buffer);
        }
    }

    PathSaveFile(this->m_project, this->m_name, text.Ptr(), text.Count());
    this->m_lock.Leave();
}

// ---- The tiles

CPathMap::CPathMap(const PATHMAPOPTIONS& options, CPathResources& resources) : m_options(options), m_resources(resources), m_work(0, 0x7FFFFFFF) {
}

CPathMap::~CPathMap() {
    for (uint32_t i = 0; i < this->m_jobs.Count(); i++) {
        delete this->m_jobs[i]->tile;
        delete this->m_jobs[i];
    }
}

uint32_t CPathMap::ThreadProc(void* param) {
    CPathMap* map = static_cast<CPathMap*>(param);
    (map->*map->m_threadProc)();
    return 0;
}

// Not SThread: at the end of the program Blizzard::Thread waits for watchers of the threads that are not its own but
// have used archives, and with many of them now and then for one that never comes.
void CPathMap::RunThreads(THREADPROC proc) {
    TSFixedArray<Blizzard::Thread::ThreadRecord*> threads;
    threads.SetCount(this->m_options.threads);
    this->m_threadProc = proc;

    for (uint32_t i = 0; i < threads.Count(); i++) {
        Blizzard::Thread::Create(ThreadProc, this, &threads[i], "MakePathing", 0, 0);
    }

    for (uint32_t i = 0; i < threads.Count(); i++) {
        Blizzard::Thread::WaitForever(threads[i]);
        Blizzard::Thread::Close(threads[i]);
    }
}

// The tiles that the WMO of a map without any stands on
bool CPathMap::FindMapObjTiles() {
    CPathMapObj* mapObj = this->m_resources.GetMapObj(this->m_header.m_mapObjName);

    if (!mapObj) {
        return false;
    }

    // Its box as an ADT has it, but from the model: the one in WailingCaverns.wdt is 94 yards off.
    CPathObjectDef objectDef(this->m_resources, mapObj, this->m_header.m_mapObjDef);
    CAaBox box(C3Vector(FLT_MAX, FLT_MAX, FLT_MAX), C3Vector(-FLT_MAX, -FLT_MAX, -FLT_MAX));

    for (uint32_t i = 0; i < mapObj->m_groups.Count(); i++) {
        const CPathMapObjGroup& group = mapObj->m_groups[i];

        for (uint32_t j = 0; j < group.m_vertices.m_count; j++) {
            C3Vector vertex = group.m_vertices.m_data[j] * objectDef.m_mat;
            box.b.Minimize(vertex);
            box.t.Maximize(vertex);
        }
    }

    CAaBox& extents = this->m_header.m_mapObjDef.extents;
    extents.b = C3Vector(box.b.y, box.b.z, box.b.x);
    extents.t = C3Vector(box.t.y, box.t.z, box.t.x);

    for (int32_t y = 0; y < MAP_AREAS_PER_AXIS; y++) {
        for (int32_t x = 0; x < MAP_AREAS_PER_AXIS; x++) {
            this->m_header.m_tiles[y][x] = box.b.x <= GetTileBorder(y, true) && box.t.x >= GetTileBorder(y, false) && box.b.y <= GetTileBorder(x, true) && box.t.y >= GetTileBorder(x, false);
        }
    }

    return true;
}

bool CPathMap::FindTiles() {
    if (!this->m_header.Load(this->m_options.map) || (this->m_header.m_hasMapObj && !this->FindMapObjTiles())) {
        return false;
    }

    uint32_t selected = 0;

    for (int32_t i = 0; i < MAP_AREA_COUNT; i++) {
        int32_t x = i % MAP_AREAS_PER_AXIS;
        int32_t y = i / MAP_AREAS_PER_AXIS;
        bool isInRange = !this->m_options.tiles.m_count;

        for (uint32_t j = 0; j < this->m_options.tiles.m_count; j++) {
            isInRange |= this->m_options.tiles.m_data[j].IsInside(x, y);
        }

        if (isInRange && this->m_header.m_tiles[y][x]) {
            this->m_selection[y][x] = SELECTION_ASKED;
            selected++;
        }
    }

    // A few maps have none at all.
    if (!selected && this->m_options.tiles.m_count) {
        PathReport("%s has none of these tiles", this->m_options.map);
        return false;
    }

    return true;
}

void CPathMap::AddJobs() {
    uint32_t known = this->m_jobs.Count();

    for (int32_t i = 0; i < MAP_AREA_COUNT; i++) {
        int32_t x = i % MAP_AREAS_PER_AXIS;
        int32_t y = i / MAP_AREAS_PER_AXIS;
        bool isNeeded = false;

        for (int32_t j = 0; j < 9; j++) {
            int32_t row = y + j / 3 - 1;
            int32_t column = x + j % 3 - 1;
            isNeeded |= row >= 0 && column >= 0 && row < MAP_AREAS_PER_AXIS && column < MAP_AREAS_PER_AXIS && this->m_selection[row][column] != SELECTION_NONE;
        }

        if (isNeeded && this->m_header.m_tiles[y][x] && !this->m_places[y][x]) {
            JOB* job = new JOB;
            job->x = x;
            job->y = y;
            this->m_places[y][x] = job;
            *this->m_jobs.New() = job;
        }
    }

    this->m_nextInput = static_cast<long>(known);
    this->RunThreads(&CPathMap::ReadInputs);
    this->m_jobs.SetCount(0);

    // Row by row again
    for (int32_t i = 0; i < MAP_AREA_COUNT; i++) {
        JOB* job = this->m_places[i / MAP_AREAS_PER_AXIS][i % MAP_AREAS_PER_AXIS];

        if (job) {
            *this->m_jobs.New() = job;
        }
    }
}

void CPathMap::ReadInputs() {
    for (uint32_t i; (i = SInterlockedIncrement(&this->m_nextInput) - 1) < this->m_jobs.Count();) {
        JOB* job = this->m_jobs[i];

        if (this->m_header.m_hasMapObj) {
            job->inputs.SetMapObj(this->m_resources, this->m_header);
        } else {
            // The development map's WDT lists tiles that have no files. One that is broken fails when its floors are made.
            job->isMissing = job->inputs.Load(this->m_resources, this->m_options.map, job->x, job->y) == PATHAREA_MISSING;
        }
    }
}

// An object that has left a tile is not in its ADT any more. But that tile was made with it, so the log knows that its
// file is out of date.
void CPathMap::SelectReachedTiles() {
    uint32_t count = this->m_jobs.Count();
    uint32_t reached = 0;
    TSGrowableArray<const JOB*> asked;

    for (uint32_t i = 0; i < count; i++) {
        if (this->m_selection[this->m_jobs[i]->y][this->m_jobs[i]->x] == SELECTION_ASKED) {
            *asked.New() = this->m_jobs[i];
        }
    }

    for (uint32_t i = 0; i < asked.Count(); i++) {
        const JOB* job = asked[i];

        for (int32_t j = 0; j < MAP_AREA_COUNT; j++) {
            int32_t x = j % MAP_AREAS_PER_AXIS;
            int32_t y = j / MAP_AREAS_PER_AXIS;
            SELECTION& selection = this->m_selection[y][x];

            if (selection == SELECTION_ASKED || !this->m_header.m_tiles[y][x]) {
                continue;
            }

            for (uint32_t k = 0; k < job->inputs.m_reaches.m_count && selection != SELECTION_ASKED; k++) {
                if (job->inputs.m_reaches.m_data[k].IsInside(x, y)) {
                    selection = SELECTION_ASKED;
                    reached++;
                }
            }

            if (selection == SELECTION_NONE && abs(x - job->x) <= 1 && abs(y - job->y) <= 1 && this->m_log.IsKnown(x, y)) {
                selection = SELECTION_CHANGED;
            }
        }
    }

    printf("%s: %u more tiles are reached by objects of the %u asked for\n", this->m_options.map, reached, asked.Count());
}

// Which tiles have changed, and what has to be made for them
void CPathMap::PlanWork() {
    for (uint32_t i = 0; i < this->m_jobs.Count(); i++) {
        JOB* job = this->m_jobs[i];
        CPathCrc crc;

        for (int32_t j = 0; j < 9 && !job->isMissing; j++) {
            int32_t row = job->y + j / 3 - 1;
            int32_t column = job->x + j % 3 - 1;
            JOB* neighbor = row >= 0 && column >= 0 && row < MAP_AREAS_PER_AXIS && column < MAP_AREAS_PER_AXIS ? this->m_places[row][column] : nullptr;
            job->neighbors[j / 3][j % 3] = neighbor && !neighbor->isMissing ? neighbor : nullptr;

            if (neighbor == job) {
                crc.Add(job->inputs.m_crc);
            } else {
                // What it has for the tile on the other side
                crc.Add(job->neighbors[j / 3][j % 3] ? neighbor->inputs.GetBorderCrc(1 - j / 3, 1 - j % 3) : 0);
            }
        }

        job->allInputs = crc.Get();
        SELECTION selection = this->m_selection[job->y][job->x];
        job->isWritten = selection != SELECTION_NONE && !job->isMissing
            && ((this->m_options.isForced && selection == SELECTION_ASKED) || !this->m_log.IsCurrent(job->x, job->y, job->allInputs));
        this->m_left += job->isWritten;
    }

    this->m_count = this->m_left;

    for (uint32_t i = this->m_jobs.Count(); i; i--) {
        JOB* job = this->m_jobs[i - 1];

        for (int32_t j = 0; j < 9; j++) {
            const JOB* neighbor = job->neighbors[j / 3][j % 3];
            job->users += neighbor && neighbor->isWritten;
            job->waiting += neighbor != nullptr;
        }

        if (job->users) {
            *this->m_floorJobs.New() = job;
        }
    }
}

void CPathMap::MakeFloors(JOB* job) {
    CPathTile* tile = new CPathTile(job->x, job->y);
    bool isDone = true;

    if (this->m_header.m_hasMapObj) {
        tile->AddMapObjDef(this->m_resources, this->m_header.m_mapObjName, this->m_header.m_mapObjDef);
    } else {
        CPathArea area;
        isDone = area.Load(this->m_options.map, job->x, job->y) == PATHAREA_OK && tile->SetArea(this->m_resources, area);
    }

    if (isDone) {
        tile->MakeFloors();
    } else {
        delete tile;
        tile = nullptr;
    }

    this->m_lock.Enter();
    job->tile = tile;

    for (int32_t i = 0; i < 9; i++) {
        JOB* neighbor = job->neighbors[i / 3][i % 3];

        if (neighbor && !--neighbor->waiting && neighbor->isWritten) {
            *this->m_readyJobs.New() = neighbor;
            this->m_work.Signal(1);
        }
    }

    this->m_lock.Leave();
}

void CPathMap::WriteTile(JOB* job) {
    uint32_t start = OsGetAsyncTimeMs();
    CPathFile file;
    bool isDone = false;
    // The WMO of a map without tiles has a box that is larger than its floors.
    bool isEmpty = job->tile && this->m_header.m_hasMapObj && !job->tile->HasFloors();

    char name[PATHDATA_MAX_NAME];
    CPathLog::GetTileName(this->m_options.map, job->x, job->y, name);

    if (isEmpty) {
        // One of an earlier run, from when the tile had floors
        if (this->m_log.HasOwnFile(job->x, job->y)) {
            PathDeleteFile(this->m_options.project, name);
        }

        this->m_log.Set(job->x, job->y, job->allInputs, CPathLog::NO_FILE);
    } else if (job->tile) {
        const CPathTile* neighbors[3][3];
        uint32_t crc;

        for (int32_t i = 0; i < 9; i++) {
            const JOB* neighbor = job->neighbors[i / 3][i % 3];
            neighbors[i / 3][i % 3] = neighbor ? neighbor->tile : nullptr;
        }

        isDone = job->tile->MakeFile(neighbors, file) && file.Save(this->m_options.project, name, &crc);
        job->tile->DropGround();

        if (isDone) {
            this->m_log.Set(job->x, job->y, job->allInputs, crc);
        }
    }

    CPathTile* unused[9];
    uint32_t unusedCount = 0;
    this->m_lock.Enter();
    this->m_left--;

    if (isDone) {
        this->m_crowded += job->tile->IsCrowded();
        printf("[%u/%u] %s_%d_%d: %u floors, %u links, %u contacts, %.1f s\n", this->m_count - this->m_left, this->m_count, this->m_options.map, job->x, job->y, file.m_surfaces.Count(),
            file.m_links.Count(), file.m_contacts.Count(), (OsGetAsyncTimeMs() - start) / 1000.0);
        fflush(stdout);
    } else if (isEmpty) {
        this->m_empty++;
    } else {
        this->m_failed++;
        PathReport("%s_%d_%d failed", this->m_options.map, job->x, job->y);
    }

    for (int32_t i = 0; i < 9; i++) {
        JOB* neighbor = job->neighbors[i / 3][i % 3];

        if (neighbor && !--neighbor->users && neighbor->tile) {
            unused[unusedCount++] = neighbor->tile;
            neighbor->tile = nullptr;
        }
    }

    if (!this->m_left) {
        this->m_work.Signal(this->m_options.threads);
    }

    this->m_lock.Leave();

    while (unusedCount) {
        delete unused[--unusedCount];
    }
}

// A tile is written as soon as the floors round it are there, before any new floors are made: row by row, few tiles
// are open at a time.
void CPathMap::Work() {
    while (true) {
        this->m_work.Wait(0xFFFFFFFF);
        this->m_lock.Enter();
        JOB* job = nullptr;
        bool isReady = this->m_readyJobs.Count() != 0;

        if (isReady) {
            uint32_t first = 0;

            for (uint32_t i = 1; i < this->m_readyJobs.Count(); i++) {
                const JOB* other = this->m_readyJobs[i];
                const JOB* best = this->m_readyJobs[first];
                first = other->y < best->y || (other->y == best->y && other->x < best->x) ? i : first;
            }

            job = this->m_readyJobs[first];
            this->m_readyJobs[first] = this->m_readyJobs[this->m_readyJobs.Count() - 1];
            this->m_readyJobs.SetCount(this->m_readyJobs.Count() - 1);
        } else if (this->m_floorJobs.Count()) {
            job = this->m_floorJobs[this->m_floorJobs.Count() - 1];
            this->m_floorJobs.SetCount(this->m_floorJobs.Count() - 1);
        }

        this->m_lock.Leave();

        if (!job) {
            return; // the last tile is written
        }

        if (isReady) {
            this->WriteTile(job);
        } else {
            this->MakeFloors(job);
        }
    }
}

bool CPathMap::MakeTiles() {
    uint32_t start = OsGetAsyncTimeMs();

    if (!this->FindTiles()) {
        return false;
    }

    const char* map = this->m_options.map;
    this->m_log.Load(this->m_options.project, map);
    this->AddJobs();

    if (this->m_options.isWithReached) {
        this->SelectReachedTiles();
        this->AddJobs();
    }

    this->PlanWork();
    uint32_t selected = 0;
    uint32_t missing = 0;

    for (uint32_t i = 0; i < this->m_jobs.Count(); i++) {
        bool isSelected = this->m_selection[this->m_jobs[i]->y][this->m_jobs[i]->x] != SELECTION_NONE;
        selected += isSelected;
        missing += isSelected && this->m_jobs[i]->isMissing;
    }

    printf("%s: %u tiles, %u to make\n", map, selected - missing, this->m_count);

    if (missing) {
        printf("%s: %u more are in the WDT but have no ADT\n", map, missing);
    }

    fflush(stdout);

    if (this->m_left) {
        this->m_work.Signal(this->m_floorJobs.Count());
        this->RunThreads(&CPathMap::Work);
    }

    printf("%s: %u tiles made, %u failed, %.1f s; floors of %u WMOs made, of %u read; %u models missing or broken\n", map, this->m_count - this->m_failed - this->m_empty, this->m_failed,
        (OsGetAsyncTimeMs() - start) / 1000.0, static_cast<uint32_t>(CPathMapObj::s_counts.made), static_cast<uint32_t>(CPathMapObj::s_counts.read), this->m_resources.GetMissing());

    if (this->m_crowded) {
        printf("%s: %u tiles have places with more than %u floors, which see only that many of each other\n", map, this->m_crowded, static_cast<uint32_t>(PATHFLOORSEARCH::MAX_FLOORS));
    }

    return !this->m_failed;
}
