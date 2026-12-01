#include "WowEdit/Source/App/WowEditAreaEdits.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstring>
#include <windows.h>
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"
#include "WowEdit/Source/App/WowEditUndo.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See WowEditAreaEdits.h.

static const char* const AREAS_FILE_TYPE = "WOWEDIT_AREAS";
static const int32_t AREAS_FILE_VERSION = 1;
static const char* const AREAS_WHITESPACE = " \t\r\n";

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
                !Find(overrides, WowEditChunkKey(x, y), &index);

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
        entry->key = WowEditChunkKey(x, y);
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

void CWowEditAreaEdits::CollectTiles(TSGrowableArray<uint32_t>& tiles) const {
    for (uint32_t i = 0; i < this->m_overrides.Count(); i++) {
        const uint32_t tile = WowEditChunkTile(this->m_overrides.m_data[i].key);
        bool listed = false;

        for (uint32_t j = 0; j < tiles.Count() && !listed; j++) {
            listed = tiles[j] == tile;
        }

        if (!listed) {
            *tiles.New() = tile;
        }
    }
}

bool CWowEditAreaEdits::WriteTile(uint32_t tile, const CWowEditAdtView& adt) const {
    for (uint32_t i = 0; i < this->m_overrides.Count(); i++) {
        const Override& edit = this->m_overrides.m_data[i];
        WowEditAdtChunk chunk;

        if (WowEditChunkTile(edit.key) != tile) {
            continue;
        }

        if (!adt.GetChunk(WowEditChunkKeyX(edit.key) % MAP_CHUNKS_PER_AREA_AXIS, WowEditChunkKeyY(edit.key) % MAP_CHUNKS_PER_AREA_AXIS, chunk)) {
            return false;
        }

        chunk.header->areaid = static_cast<uint32_t>(edit.areaId);
    }

    return true;
}

void CWowEditAreaEdits::CommitSave() {
    // The saved IDs into the loaded tiles, rather than reading them again: each area's copy of its ADT, which its
    // chunks are created from (complete, as the save waited for the reads in flight), and the chunks already created.
    for (uint32_t i = 0; i < this->m_overrides.Count(); i++) {
        const Override& edit = this->m_overrides[i];
        const int32_t x = WowEditChunkKeyX(edit.key);
        const int32_t y = WowEditChunkKeyY(edit.key);
        CMapArea* area = CMap::GetAreaForChunk(x, y);

        if (!area) {
            continue;
        }

        CWowEditAdtView view;
        WowEditAdtChunk data;
        if (area->rawAreaData && view.Open(area->rawAreaData, static_cast<uint32_t>(area->rawAreaDataSize))
            && view.GetChunk(x % MAP_CHUNKS_PER_AREA_AXIS, y % MAP_CHUNKS_PER_AREA_AXIS, data)) {
            data.header->areaid = static_cast<uint32_t>(edit.areaId);
        }

        if (CMapChunk* chunk = area->GetChunk(x, y)) {
            chunk->areaId = edit.areaId;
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
}

void CWowEditAreaEdits::DiscardChanges() {
    this->CancelPicks();
    this->m_undoer.Clear();
    this->m_overrides.SetCount(0);
}

// ---- Painting

int32_t CWowEditAreaEdits::AreaId(const CMapChunk& chunk) const {
    uint32_t index;
    return Find(this->m_overrides, WowEditChunkKey(chunk.cOffset.x, chunk.cOffset.y), &index)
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
        const uint32_t key = WowEditChunkKey(chunk->cOffset.x, chunk->cOffset.y);
        Set(this->m_saved, key, chunk->areaId);
        auto* change = new CWowEditAreaChange(*this, key, currentAreaId, this->m_selectedAreaId);
        change->Redo();
        this->m_undoer.Add(change);
    }
}

#endif
