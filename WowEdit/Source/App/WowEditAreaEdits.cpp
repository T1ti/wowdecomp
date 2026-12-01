#include "WowEdit/Source/App/WowEditAreaEdits.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <windows.h>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapArea.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "WowEdit/Source/App/WowEditUndo.h"
#include "WowEdit/Source/App/WowEditAssets.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See WowEditAreaEdits.h.

static const char* const AREAS_FILE_TYPE = "WOWEDIT_AREAS";
static const int32_t AREAS_FILE_VERSION = 1;
static const char* const AREAS_WHITESPACE = " \t\r\n";

static uint32_t ChunkKey(int32_t x, int32_t y) {
    return static_cast<uint32_t>(x + y * MAP_CHUNKS_PER_MAP_AXIS);
}

static bool ValidChunk(int32_t x, int32_t y) {
    return x >= 0 && x < MAP_CHUNKS_PER_MAP_AXIS && y >= 0 && y < MAP_CHUNKS_PER_MAP_AXIS;
}

// A whole decimal number (SStrToInt reads a number's start and ignores the rest).
static bool ParseInt(const char* text, int32_t* value) {
    const char* digits = *text == '-' ? text + 1 : text;

    if (!*digits) {
        return false;
    }

    for (const char* c = digits; *c; c++) {
        if (*c < '0' || *c > '9') {
            return false;
        }
    }

    *value = SStrToInt(text);
    return true;
}

static bool NextInt(const char** cursor, int32_t* value) {
    char token[32];
    SStrTokenize(cursor, token, sizeof(token), AREAS_WHITESPACE, nullptr);
    return ParseInt(token, value);
}

// ---- CWowEditAreaChange

class CWowEditAreaChange : public CWowEditUndoable {
    public:
    CWowEditAreaChange(CWowEditAreaEdits& edits, uint32_t key, int32_t before, int32_t after)
        : m_edits(edits), m_key(key), m_before(before), m_after(after) {
    }

    const char* GetName() override {
        return "Paint Area";
    }

    void Undo() override {
        this->m_edits.SetOverride(this->m_key, this->m_before);
    }

    void Redo() override {
        this->m_edits.SetOverride(this->m_key, this->m_after);
    }

    private:
    CWowEditAreaEdits& m_edits;
    uint32_t m_key;
    int32_t m_before;
    int32_t m_after;
};

// ---- Overrides

CWowEditAreaEdits::CWowEditAreaEdits(CWowEditUndoer& undoer) : m_undoer(undoer) {
}

// Binary search: true and the index when the key is there, false and the index to insert it at when not.
bool CWowEditAreaEdits::Find(const Overrides& overrides, uint32_t key, uint32_t* index) {
    uint32_t low = 0;
    uint32_t high = overrides.Count();

    while (low < high) {
        const uint32_t middle = (low + high) / 2;

        if (overrides.m_data[middle].key < key) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    *index = low;
    return low < overrides.Count() && overrides.m_data[low].key == key;
}

void CWowEditAreaEdits::Set(Overrides& overrides, uint32_t key, int32_t areaId) {
    uint32_t index;
    if (!Find(overrides, key, &index)) {
        overrides.New();
        for (uint32_t i = overrides.Count() - 1; i > index; i--) {
            overrides[i] = overrides[i - 1];
        }
    }
    overrides[index] = { key, areaId };
}

void CWowEditAreaEdits::SetOverride(uint32_t key, int32_t areaId) {
    uint32_t savedIndex;
    if (!Find(this->m_saved, key, &savedIndex) || this->m_saved[savedIndex].areaId != areaId) {
        Set(this->m_overrides, key, areaId);
        return;
    }

    uint32_t index;
    if (Find(this->m_overrides, key, &index)) {
        for (uint32_t i = index + 1; i < this->m_overrides.Count(); i++) {
            this->m_overrides[i - 1] = this->m_overrides[i];
        }
        this->m_overrides.SetCount(this->m_overrides.Count() - 1);
    }
}

// ---- File

// False (with a console message) when the file exists and cannot be used; a missing file is an empty set.
bool CWowEditAreaEdits::Load(const char* path, int32_t mapId, Overrides& overrides) {
    overrides.SetCount(0);

    if (!OsFileExists(path)) {
        return true;
    }

    HOSFILE file = OsCreateFile(path, OS_GENERIC_READ, 1, OS_OPEN_EXISTING, OS_FILE_ATTRIBUTE_NORMAL, OS_FILE_TYPE_ANY);

    if (file == HOSFILE_INVALID) {
        ConsolePrintf("WowEdit: could not read area edits in %s", path);
        return false;
    }

    const uint32_t size = static_cast<uint32_t>(OsGetFileSize(file));
    char* text = static_cast<char*>(SMemAlloc(size + 1, __FILE__, __LINE__, 0));
    uint32_t read = 0;
    const bool readAll = OsReadFile(file, text, size, &read) && read == size;
    OsCloseFile(file);
    text[readAll ? size : 0] = '\0';

    bool valid = readAll;
    const char* cursor = text;
    char type[32];
    int32_t version = 0;
    int32_t fileMap = -1;

    if (valid) {
        SStrTokenize(&cursor, type, sizeof(type), AREAS_WHITESPACE, nullptr);
        valid = !SStrCmp(type, AREAS_FILE_TYPE, sizeof(type)) && NextInt(&cursor, &version) && version == AREAS_FILE_VERSION &&
                NextInt(&cursor, &fileMap) && fileMap == mapId;

        if (!valid) {
            ConsolePrintf("WowEdit: invalid area edits header in %s", path);
        }
    } else {
        ConsolePrintf("WowEdit: could not read area edits in %s", path);
    }

    while (valid) {
        while (*cursor && SStrChr(AREAS_WHITESPACE, *cursor)) {
            cursor++;
        }

        if (!*cursor) {
            break;
        }

        int32_t x;
        int32_t y;
        int32_t areaId;
        uint32_t index;
        valid = NextInt(&cursor, &x) && NextInt(&cursor, &y) && NextInt(&cursor, &areaId) && ValidChunk(x, y) && areaId > 0 &&
                !Find(overrides, ChunkKey(x, y), &index);

        if (!valid) {
            ConsolePrintf("WowEdit: invalid chunk area override in %s", path);
            break;
        }

        // Saved in key order, so usually at the end.
        Override* entry = overrides.New();
        for (uint32_t i = overrides.Count() - 1; i > index; i--) {
            overrides.m_data[i] = overrides.m_data[i - 1];
        }

        entry = &overrides.m_data[index];
        entry->key = ChunkKey(x, y);
        entry->areaId = areaId;
    }

    SMemFree(text, __FILE__, __LINE__, 0);
    return valid;
}

bool CWowEditAreaEdits::OpenMap(int32_t mapId, const C3Vector* position, const char* settingsPath) {
    if (this->HasUnsavedChanges() || this->HasPendingActions()) {
        ConsolePrintf("WowEdit: save the current map's area edits before opening another map");
        return false;
    }

    // The area edits of older builds, kept beside WowEdit.ini until they are saved into ADTs.
    char path[sizeof(this->m_sidecarPath)];
    SStrPrintf(path, sizeof(path), "%s.map-%d.areas", settingsPath, mapId);

    Overrides overrides;
    if (!Load(path, mapId, overrides) || !WowEditWorldLoadMap(mapId, position)) {
        return false;
    }

    this->m_undoer.Clear();
    this->m_mapId = mapId;
    SStrCopy(this->m_sidecarPath, path, sizeof(this->m_sidecarPath));
    this->m_overrides.Set(overrides.Count(), overrides.Ptr());
    this->m_saved.SetCount(0);
    this->m_selectedAreaId = 0;
    return true;
}

bool CWowEditAreaEdits::HasUnsavedChanges() const {
    return this->m_overrides.Count() != 0;
}

bool CWowEditAreaEdits::HasPendingActions() const {
    return this->m_pending.Count() != 0;
}

static uint32_t TileKey(uint32_t key) {
    const uint32_t x = key % MAP_CHUNKS_PER_MAP_AXIS;
    const uint32_t y = key / MAP_CHUNKS_PER_MAP_AXIS;
    return x / MAP_CHUNKS_PER_AREA_AXIS + y / MAP_CHUNKS_PER_AREA_AXIS * MAP_AREAS_PER_AXIS;
}

static void TilePath(uint32_t tile, char (&path)[260]) {
    SStrPrintf(path, sizeof(path), "%s\\%s_%u_%u.adt", CMap::mapPath, CMap::mapName,
        tile % MAP_AREAS_PER_AXIS, tile / MAP_AREAS_PER_AXIS);
}

static const uint8_t* FindAdtChunk(const uint8_t* data, uint32_t size, uint64_t offset,
    uint32_t token, uint32_t minimum, uint32_t* length = nullptr) {
    constexpr uint32_t chunkHeader = offsetof(SIffChunk, data);
    if (offset + chunkHeader > size) {
        return nullptr;
    }
    uint32_t header[2];
    memcpy(header, data + offset, sizeof(header));
    if (header[0] != token || header[1] < minimum || offset + chunkHeader + header[1] > size) {
        return nullptr;
    }
    if (length) {
        *length = header[1];
    }
    return data + offset + chunkHeader;
}

static const uint8_t* FindChunkIndex(const uint8_t* data, uint32_t size) {
    uint32_t length;
    const uint8_t* version = FindAdtChunk(data, size, 0, SIffChunk::TOKEN_MVER, sizeof(uint32_t), &length);
    uint32_t number;
    if (!version) {
        return nullptr;
    }
    memcpy(&number, version, sizeof(number));
    const uint8_t* header = FindAdtChunk(data, size, version - data + length, SIffChunk::TOKEN_MHDR, sizeof(SMAreaHeader));
    if (number != 18 || !header) {
        return nullptr;
    }
    uint32_t indexOffset;
    memcpy(&indexOffset, header + offsetof(SMAreaHeader, mcin), sizeof(indexOffset));
    return FindAdtChunk(data, size, static_cast<uint64_t>(header - data) + indexOffset, SIffChunk::TOKEN_MCIN,
        sizeof(SMChunkInfo) * MAP_CHUNKS_PER_AREA_AXIS * MAP_CHUNKS_PER_AREA_AXIS);
}

static bool PatchAreaId(uint8_t* data, uint32_t size, const uint8_t* index, uint32_t key, uint32_t areaId) {
    const uint32_t x = key % MAP_CHUNKS_PER_AREA_AXIS;
    const uint32_t y = (key / MAP_CHUNKS_PER_MAP_AXIS) % MAP_CHUNKS_PER_AREA_AXIS;
    uint32_t chunkOffset;
    memcpy(&chunkOffset, index + (x + y * MAP_CHUNKS_PER_AREA_AXIS) * sizeof(SMChunkInfo), sizeof(chunkOffset));
    const uint8_t* chunk = FindAdtChunk(data, size, chunkOffset, SIffChunk::TOKEN_MCNK, sizeof(SMChunk));
    if (!chunk) {
        return false;
    }
    uint32_t coords[2];
    memcpy(coords, chunk + offsetof(SMChunk, indexX), sizeof(coords));
    if (coords[0] != x || coords[1] != y) {
        return false;
    }
    memcpy(data + (chunk - data) + offsetof(SMChunk, areaid), &areaId, sizeof(areaId));
    return true;
}

// Save writes each edited tile as a loose ADT in the project folder, which the editor and the tool-enabled client read
// above the MPQs. Each file is written beside its target first and moved over it once every tile is staged, so a
// failed save replaces nothing it had not finished; the staged files left over are deleted.
class CWowEditLooseSave {
    public:
    CWowEditLooseSave() = default;
    CWowEditLooseSave(const CWowEditLooseSave&) = delete;
    CWowEditLooseSave& operator=(const CWowEditLooseSave&) = delete;

    ~CWowEditLooseSave() {
        for (uint32_t i = 0; i < this->m_staged.Count(); i++) {
            if (this->m_staged[i].temp[0]) {
                DeleteFileA(this->m_staged[i].temp);
            }
        }
    }

    bool Stage(const char* target, const void* data, uint32_t size) {
        Staged* staged = this->m_staged.New();
        *staged = {};
        if (snprintf(staged->target, sizeof(staged->target), "%s", target) >= static_cast<int>(sizeof(staged->target))
            || snprintf(staged->temp, sizeof(staged->temp), "%s.wowedit-save", target) >= static_cast<int>(sizeof(staged->temp))) {
            staged->temp[0] = '\0';
            return false;
        }

        // A tile only in the MPQs gets its folders in the project (World\Maps\<map>\).
        char folder[MAX_PATH];
        SStrCopy(folder, target, sizeof(folder));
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

    // After the reads in flight, which may hold a target open. A failure keeps every edit unsaved: saving again is
    // safe, as patching an area ID twice gives the same file.
    bool Publish() {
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

    private:
    struct Staged {
        char target[MAX_PATH];
        char temp[MAX_PATH];
    };

    TSGrowableArray<Staged> m_staged;
};

bool CWowEditAreaEdits::Save() {
    if (this->HasPendingActions()) {
        return false;
    }

    if (!this->HasUnsavedChanges()) {
        return true;
    }

    WowEditAssetsUpdate();
    char project[MAX_PATH];
    WowEditGetProjectPath(project, sizeof(project));
    if (!project[0]) {
        ConsolePrintf("WowEdit: no project folder to save the area edits to");
        return false;
    }

    Overrides edits;
    edits.Set(this->m_overrides.Count(), this->m_overrides.Ptr());
    std::sort(edits.Ptr(), edits.Ptr() + edits.Count(), [](const Override& a, const Override& b) {
        return TileKey(a.key) < TileKey(b.key);
    });

    CWowEditLooseSave save;
    TSGrowableArray<uint32_t> tiles;
    for (uint32_t i = 0; i < edits.Count();) {
        const uint32_t tile = TileKey(edits[i].key);
        char path[260];
        TilePath(tile, path);
        char target[MAX_PATH];
        if (snprintf(target, sizeof(target), "%s%s", project, path) >= static_cast<int>(sizeof(target))) {
            ConsolePrintf("WowEdit: the project path is too long for %s", path);
            return false;
        }

        // The project's loose ADT when there is one (the project folder is read first), otherwise the client's.
        void* data = nullptr;
        uint32_t size = 0;
        if (!SFileLoadFileEx(nullptr, path, &data, &size, 0, 0, nullptr)) {
            ConsolePrintf("WowEdit: could not read %s", path);
            return false;
        }

        auto* bytes = static_cast<uint8_t*>(data);
        const uint8_t* index = FindChunkIndex(bytes, size);
        bool valid = index != nullptr;
        do {
            valid = valid && PatchAreaId(bytes, size, index, edits[i].key, edits[i].areaId);
            ++i;
        } while (i < edits.Count() && TileKey(edits[i].key) == tile);

        const bool written = valid && save.Stage(target, bytes, size);
        SFileUnloadFile(data);
        if (!written) {
            ConsolePrintf("WowEdit: could not save ADT %s", target);
            return false;
        }
        *tiles.New() = tile;
    }

    // The watcher would only reload what is already in memory.
    for (uint32_t i = 0; i < tiles.Count(); i++) {
        char path[260];
        TilePath(tiles[i], path);
        WowEditAssetsOwnWrite(path);
    }

    if (!save.Publish()) {
        ConsolePrintf("WowEdit: could not save every ADT; the area edits stay unsaved");
        return false;
    }

    // The saved IDs into the loaded tiles, rather than reading them again: each area's copy of its ADT, which its
    // chunks are created from (complete, as Publish waited for the reads in flight), and the chunks already created.
    for (CMapBaseObjLink* link = CMap::areaLinkList.Head(); link; link = CMap::areaLinkList.Next(link)) {
        auto* area = static_cast<CMapArea*>(link->owner);
        auto* data = static_cast<uint8_t*>(area->rawAreaData);
        const uint32_t tile = area->index.x + area->index.y * MAP_AREAS_PER_AXIS;
        const uint8_t* index = data ? FindChunkIndex(data, area->rawAreaDataSize) : nullptr;

        for (uint32_t i = 0; i < this->m_overrides.Count(); i++) {
            const Override& edit = this->m_overrides[i];
            if (TileKey(edit.key) != tile) {
                continue;
            }

            if (index) {
                PatchAreaId(data, area->rawAreaDataSize, index, edit.key, edit.areaId);
            }

            const uint32_t x = edit.key % MAP_CHUNKS_PER_AREA_AXIS;
            const uint32_t y = (edit.key / MAP_CHUNKS_PER_MAP_AXIS) % MAP_CHUNKS_PER_AREA_AXIS;
            if (CMapChunk* chunk = area->chunkTable[x + y * MAP_CHUNKS_PER_AREA_AXIS]) {
                chunk->areaId = edit.areaId;
            }
        }
    }

    for (uint32_t i = 0; i < this->m_overrides.Count(); i++) {
        const Override& edit = this->m_overrides[i];
        Set(this->m_saved, edit.key, edit.areaId);
    }
    this->m_overrides.SetCount(0);

    // The old sidecar's edits were among the ones saved: set it aside so the next open does not load them again.
    if (this->m_sidecarPath[0] && GetFileAttributesA(this->m_sidecarPath) != INVALID_FILE_ATTRIBUTES) {
        char imported[sizeof(this->m_sidecarPath) + 16];
        SStrPrintf(imported, sizeof(imported), "%s.imported", this->m_sidecarPath);
        if (!MoveFileExA(this->m_sidecarPath, imported, MOVEFILE_REPLACE_EXISTING)) {
            ConsolePrintf("WowEdit: could not rename %s; its edits will load again as unsaved", this->m_sidecarPath);
        }
    }

    ConsolePrintf("WowEdit: saved area edits for %u tiles to %s", tiles.Count(), project);
    return true;
}

void CWowEditAreaEdits::DiscardChanges() {
    this->CancelPicks();
    this->m_undoer.Clear();
    this->m_overrides.SetCount(0);
}

// ---- Painting

int32_t CWowEditAreaEdits::AreaId(const CMapChunk& chunk) const {
    uint32_t index;
    return Find(this->m_overrides, ChunkKey(chunk.cOffset.x, chunk.cOffset.y), &index)
        ? this->m_overrides.m_data[index].areaId : chunk.areaId;
}

bool CWowEditAreaEdits::IsPainting() const {
    return this->m_painting;
}

void CWowEditAreaEdits::SetPainting(bool painting) {
    this->m_painting = painting;
    if (painting) {
        ConsolePrintf("WowEdit: Ctrl+click terrain to sample an area, then click a chunk to paint it");
    }
}

bool CWowEditAreaEdits::SelectArea(int32_t areaId) {
    if (areaId <= 0 || !g_areaTableDB.GetRecord(areaId)) {
        return false;
    }

    this->m_selectedAreaId = areaId;
    return true;
}

int32_t CWowEditAreaEdits::SelectedArea() const {
    return this->m_selectedAreaId;
}

void CWowEditAreaEdits::QueuePick(float x, float y, bool sample) {
    if (this->m_mapId >= 0 && x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f) {
        PendingPick* pick = this->m_pending.New();
        pick->x = x;
        pick->y = y;
        pick->sample = sample;
    }
}

void CWowEditAreaEdits::CancelPicks() {
    this->m_pending.SetCount(0);
}

void CWowEditAreaEdits::ApplyPending(const C3Vector& cameraPosition) {
    for (uint32_t i = 0; i < this->m_pending.Count(); i++) {
        this->ApplyPick(this->m_pending.m_data[i], cameraPosition);
    }

    this->m_pending.SetCount(0);
}

void CWowEditAreaEdits::ApplyPick(const PendingPick& pick, const C3Vector& cameraPosition) {
    C3Vector start;
    C3Vector end;
    CameraGetLineSegment(pick.x, pick.y, &start, &end);
    start += cameraPosition;
    end += cameraPosition;

    C3Vector hit;
    float fraction = 1.0f;
    if (!World::Intersect(start, end, &hit, &fraction, WORLD_QUERY_TERRAIN, nullptr) || !World::IsValidPosition(hit, 0.0f)) {
        return;
    }

    const C2Vector xy(hit.x, hit.y);
    const CMapChunk* chunk = CMap::GetChunkAtPosition(&xy);
    if (!chunk || !ValidChunk(chunk->cOffset.x, chunk->cOffset.y)) {
        return;
    }

    const int32_t currentAreaId = this->AreaId(*chunk);
    if (pick.sample) {
        if (this->SelectArea(currentAreaId)) {
            ConsolePrintf("WowEdit: selected area %d", currentAreaId);
        }
        return;
    }

    if (!this->m_selectedAreaId) {
        ConsolePrintf("WowEdit: Ctrl+click a chunk to select an area before painting");
        return;
    }

    if (this->m_selectedAreaId != currentAreaId) {
        const uint32_t key = ChunkKey(chunk->cOffset.x, chunk->cOffset.y);
        Set(this->m_saved, key, chunk->areaId);
        auto* change = new CWowEditAreaChange(*this, key, currentAreaId, this->m_selectedAreaId);
        change->Redo();
        this->m_undoer.Add(change);
    }
}

#endif
