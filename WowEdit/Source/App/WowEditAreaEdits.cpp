#include "WowEdit/Source/App/WowEditAreaEdits.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "WowEdit/Source/App/WowEditUndo.h"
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

static bool WriteText(HOSFILE file, const char* text) {
    const uint32_t length = static_cast<uint32_t>(SStrLen(text));
    uint32_t written = 0;
    return OsWriteFile(file, text, length, &written) && written == length;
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

bool CWowEditAreaEdits::Equal(const Overrides& a, const Overrides& b) {
    if (a.Count() != b.Count()) {
        return false;
    }

    for (uint32_t i = 0; i < a.Count(); i++) {
        if (a.m_data[i].key != b.m_data[i].key || a.m_data[i].areaId != b.m_data[i].areaId) {
            return false;
        }
    }

    return true;
}

void CWowEditAreaEdits::Copy(Overrides& dest, const Overrides& source) {
    dest.SetCount(source.Count());

    for (uint32_t i = 0; i < source.Count(); i++) {
        dest.m_data[i] = source.m_data[i];
    }
}

int32_t CWowEditAreaEdits::GetOverride(uint32_t key) const {
    uint32_t index;
    return Find(this->m_overrides, key, &index) ? this->m_overrides.m_data[index].areaId : 0;
}

void CWowEditAreaEdits::SetOverride(uint32_t key, int32_t areaId) {
    uint32_t index;
    const bool found = Find(this->m_overrides, key, &index);
    const uint32_t count = this->m_overrides.Count();

    if (found && areaId) {
        this->m_overrides.m_data[index].areaId = areaId;
    } else if (found) {
        for (uint32_t i = index + 1; i < count; i++) {
            this->m_overrides.m_data[i - 1] = this->m_overrides.m_data[i];
        }

        this->m_overrides.SetCount(count - 1);
    } else if (areaId) {
        this->m_overrides.SetCount(count + 1);

        for (uint32_t i = count; i > index; i--) {
            this->m_overrides.m_data[i] = this->m_overrides.m_data[i - 1];
        }

        this->m_overrides.m_data[index].key = key;
        this->m_overrides.m_data[index].areaId = areaId;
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

    char path[sizeof(this->m_path)];
    SStrPrintf(path, sizeof(path), "%s.map-%d.areas", settingsPath, mapId);

    Overrides overrides;
    if (!Load(path, mapId, overrides) || !WowEditWorldLoadMap(mapId, position)) {
        return false;
    }

    this->m_undoer.Clear();
    this->m_mapId = mapId;
    SStrCopy(this->m_path, path, sizeof(this->m_path));
    Copy(this->m_overrides, overrides);
    Copy(this->m_saved, overrides);
    this->m_selectedAreaId = 0;
    return true;
}

bool CWowEditAreaEdits::HasUnsavedChanges() const {
    return !Equal(this->m_overrides, this->m_saved);
}

bool CWowEditAreaEdits::HasPendingActions() const {
    return this->m_pending.Count() != 0;
}

// Written to a temporary file first, then copied over the old one, so a failed write leaves the old file.
bool CWowEditAreaEdits::Save() {
    if (this->HasPendingActions()) {
        return false;
    }

    if (!this->HasUnsavedChanges()) {
        return true;
    }

    char temp[sizeof(this->m_path) + 8];
    SStrPrintf(temp, sizeof(temp), "%s.tmp", this->m_path);

    HOSFILE file = OsCreateFile(temp, OS_GENERIC_WRITE, 0, OS_CREATE_ALWAYS, OS_FILE_ATTRIBUTE_NORMAL, OS_FILE_TYPE_ANY);
    bool written = file != HOSFILE_INVALID;

    if (written) {
        char line[64];
        SStrPrintf(line, sizeof(line), "%s %d %d\n", AREAS_FILE_TYPE, AREAS_FILE_VERSION, this->m_mapId);
        written = WriteText(file, line);

        for (uint32_t i = 0; written && i < this->m_overrides.Count(); i++) {
            const Override& entry = this->m_overrides.m_data[i];
            SStrPrintf(line, sizeof(line), "%u %u %d\n", entry.key % MAP_CHUNKS_PER_MAP_AXIS, entry.key / MAP_CHUNKS_PER_MAP_AXIS, entry.areaId);
            written = WriteText(file, line);
        }

        written = OsCloseFile(file) && written;
    }

    if (!written || !OsCopyFile(temp, this->m_path, 0)) {
        OsDeleteFile(temp);
        ConsolePrintf("WowEdit: could not save area edits to %s", this->m_path);
        return false;
    }

    OsDeleteFile(temp);
    Copy(this->m_saved, this->m_overrides);
    ConsolePrintf("WowEdit: saved area edits to %s", this->m_path);
    return true;
}

void CWowEditAreaEdits::DiscardChanges() {
    this->CancelPicks();
    this->m_undoer.Clear();
    Copy(this->m_overrides, this->m_saved);
}

// ---- Painting

int32_t CWowEditAreaEdits::AreaId(const CMapChunk& chunk) const {
    const int32_t areaId = this->GetOverride(ChunkKey(chunk.cOffset.x, chunk.cOffset.y));
    return areaId ? areaId : chunk.areaId;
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
        const int32_t before = this->GetOverride(key);
        const int32_t after = this->m_selectedAreaId == chunk->areaId ? 0 : this->m_selectedAreaId;
        auto* change = new CWowEditAreaChange(*this, key, before, after);
        change->Redo();
        this->m_undoer.Add(change);
    }
}

#endif
