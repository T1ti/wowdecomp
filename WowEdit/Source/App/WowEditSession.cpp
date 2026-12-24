#include "WowEdit/Source/App/WowEditSession.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdio>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"
#include "WowEdit/Source/App/WowEditAreaEdits.h"
#include "WowEdit/Source/App/WowEditAssets.h"
#include "WowEdit/Source/App/WowEditChunkEdits.h"
#include "WowEdit/Source/App/WowEditLowDetailFile.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditTerrainEdits.h"
#include "WowEdit/Source/App/WowEditUndo.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "WowEdit/Source/App/WowEditWorldView.h"
#include "WowEdit/Source/App/WowEditZoneMap.h"
#include "WowEdit/Source/WowEditTerrain.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"

// See WowEditSession.h.

// Destroyed in reverse: the edits first, then the undo steps.
struct CWowEditSession::Members {
    CWowEditUndoer undoer;
    CWowEditAreaEdits areaEdits;
    CWowEditTerrainEdits terrainEdits;
    CWowEditChunkEdits chunkEdits;

    Members() : areaEdits(undoer), terrainEdits(undoer), chunkEdits(undoer) {
    }
};

// The client's one chunk-created hook, for every edit store that keeps chunk data in memory.
static CWowEditSession::Members* s_members;

static void OnChunkCreated(CMapChunk* chunk) {
    if (s_members) {
        s_members->terrainEdits.ChunkCreated(chunk);
        s_members->chunkEdits.ChunkCreated(chunk);
    }
}

CWowEditSession::CWowEditSession() {
    this->m_members = new Members();
    s_members = this->m_members;
    WorldEditSetChunkCreated(OnChunkCreated);

    const WowEditSettings& settings = WowEditGetSettings();
    WowEditWorldInitialize(this->m_members->areaEdits, this->m_members->terrainEdits, this->m_members->chunkEdits);
    WowEditWorldSetAzerty(settings.m_azerty);
    WowEditViewTogglesInitialize();
    WowEditRenderDistanceInitialize();

    C3Vector start(settings.m_start[0], settings.m_start[1], settings.m_start[2]);
    if (!this->OpenMap(settings.m_mapId, settings.m_hasStart ? &start : nullptr) && settings.m_mapId != 0) {
        this->OpenMap(0, nullptr);
    }
}

CWowEditSession::~CWowEditSession() {
    const int32_t mapId = WowEditWorldGetMapId();
    if (mapId >= 0) {
        float position[3];
        WowEditWorldGetCameraPosition(position);
        WowEditSaveStart(mapId, position);
    }

    // The game view's Ultra cvars back to the editor's, which the client may save.
    WowEditSetGameView(false);
    WowEditRenderDistanceSave();
    WowEditWorldShutdown();
    WorldEditSetChunkCreated(nullptr);
    s_members = nullptr;
    WowEditTerrainSetChunkTool(WOWEDITCHUNKTOOL_NONE);
    this->m_members->undoer.Clear();
    delete this->m_members;
}

bool CWowEditSession::CanUndo() {
    return this->m_members->undoer.CanUndo();
}

bool CWowEditSession::CanRedo() {
    return this->m_members->undoer.CanRedo();
}

// A click queued in this frame would apply after the undo or redo: drop it.
void CWowEditSession::Undo() {
    this->m_members->areaEdits.CancelPicks();
    this->m_members->terrainEdits.EndStroke();
    this->m_members->chunkEdits.EndStroke();
    this->m_members->undoer.Undo();
}

void CWowEditSession::Redo() {
    this->m_members->areaEdits.CancelPicks();
    this->m_members->terrainEdits.EndStroke();
    this->m_members->chunkEdits.EndStroke();
    this->m_members->undoer.Redo();
}

const char* CWowEditSession::GetUndoName() {
    return this->m_members->undoer.GetUndoName();
}

const char* CWowEditSession::GetRedoName() {
    return this->m_members->undoer.GetRedoName();
}

void CWowEditSession::AddUndo(CWowEditUndoable* undoable) {
    this->m_members->undoer.Add(undoable);
}

CWowEditUndoable* CWowEditSession::GetNextUndo() {
    return this->m_members->undoer.GetNextUndo();
}

bool CWowEditSession::OpenMap(int32_t mapId, const C3Vector* position) {
    if (this->m_members->terrainEdits.HasUnsavedChanges() || this->m_members->terrainEdits.IsStroking()) {
        ConsolePrintf("WowEdit: save the current map's terrain edits before opening another map");
        return false;
    }

    if (this->m_members->chunkEdits.HasUnsavedChanges() || this->m_members->chunkEdits.IsStroking()) {
        ConsolePrintf("WowEdit: save the current map's hole and impassable edits before opening another map");
        return false;
    }

    return this->m_members->areaEdits.OpenMap(mapId, position, WowEditGetSettings().m_iniPath);
}

int32_t CWowEditSession::GetMapId() {
    return WowEditWorldGetMapId();
}

bool CWowEditSession::IsAreaPainting() {
    return this->m_members->areaEdits.IsPainting();
}

// The paint strokes add their own undo steps as they apply (CWowEditAreaEdits::ApplyPending).
void CWowEditSession::SetAreaPainting(bool painting) {
    this->m_members->areaEdits.SetPainting(painting);
}

bool CWowEditSession::HasUnsavedChanges() {
    return this->m_members->areaEdits.HasUnsavedChanges() || this->m_members->terrainEdits.HasUnsavedChanges()
        || this->m_members->chunkEdits.HasUnsavedChanges();
}

bool CWowEditSession::HasPendingActions() {
    return this->m_members->areaEdits.HasPendingActions() || this->m_members->terrainEdits.IsStroking()
        || this->m_members->chunkEdits.IsStroking();
}

// Each edited tile read once (the project's loose ADT when there is one, as the project folder is read first, otherwise
// the client's), every store's edits written into it, and written whole to the project folder. The files are replaced
// together once all are written; only then do the edits become the saved state. The horizon terrain is made from the
// ADTs, so new heights or holes also update the edited tiles in it; so are a continent's zones on the world map, with
// new area IDs.
bool CWowEditSession::SaveChanges(uint32_t* savedTiles) {
    CWowEditAreaEdits& areaEdits = this->m_members->areaEdits;
    CWowEditTerrainEdits& terrainEdits = this->m_members->terrainEdits;
    CWowEditChunkEdits& chunkEdits = this->m_members->chunkEdits;

    if (savedTiles) {
        *savedTiles = 0;
    }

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
        ConsolePrintf("WowEdit: no project folder to save the edits to");
        return false;
    }

    TSGrowableArray<uint32_t> tiles;
    areaEdits.CollectTiles(tiles);
    terrainEdits.CollectTiles(tiles);
    chunkEdits.CollectTiles(tiles);

    CWowEditLowDetail lowDetail;
    const bool terrainChanged = terrainEdits.HasUnsavedChanges() || chunkEdits.HasUnsavedChanges();
    if (terrainChanged && !lowDetail.Load()) {
        lowDetail.Build();
    }

    CWowEditZoneMap zoneMap;
    char zoneMapPath[260];
    const bool areasChanged = areaEdits.HasUnsavedChanges() && CWowEditZoneMap::GetPath(zoneMapPath);
    if (areasChanged && !zoneMap.Load()) {
        zoneMap.Build();
    }

    CWowEditTileWriter writer;
    for (uint32_t i = 0; i < tiles.Count(); i++) {
        char path[260];
        WowEditTilePath(tiles[i], path);
        char target[MAX_PATH];
        if (snprintf(target, sizeof(target), "%s%s", project, path) >= static_cast<int>(sizeof(target))) {
            ConsolePrintf("WowEdit: the project path is too long for %s", path);
            return false;
        }

        void* data = nullptr;
        uint32_t size = 0;
        if (!SFileLoadFileEx(nullptr, path, &data, &size, 0, 0, nullptr)) {
            ConsolePrintf("WowEdit: could not read %s", path);
            return false;
        }

        CWowEditAdtView adt;
        const bool opened = adt.Open(data, size);
        WowEditZoneMapTile areasBefore;
        const bool hasAreas = areasChanged && opened && CWowEditZoneMap::ReadTile(adt, areasBefore);
        const bool written = opened && areaEdits.WriteTile(tiles[i], adt) && terrainEdits.WriteTile(tiles[i], adt)
            && chunkEdits.WriteTile(tiles[i], adt) && writer.Stage(target, data, size);
        if (written && terrainChanged && !lowDetail.SetTile(tiles[i], adt)) {
            ConsolePrintf("WowEdit: %s lacks terrain chunks; the horizon keeps its old shape there", path);
        }

        WowEditZoneMapTile areasAfter;
        if (written && hasAreas && CWowEditZoneMap::ReadTile(adt, areasAfter)) {
            zoneMap.UpdateTile(tiles[i], areasBefore, areasAfter);
        }

        SFileUnloadFile(data);
        if (!written) {
            ConsolePrintf("WowEdit: could not save ADT %s", target);
            return false;
        }
    }

    const bool lowDetailChanged = terrainChanged && lowDetail.IsChanged();
    if (lowDetailChanged) {
        char path[260];
        WowEditLowDetailPath(path);
        char target[MAX_PATH];
        TSGrowableArray<uint8_t> data;
        lowDetail.Write(data);
        if (snprintf(target, sizeof(target), "%s%s", project, path) >= static_cast<int>(sizeof(target))
            || !writer.Stage(target, &data[0], data.Count())) {
            ConsolePrintf("WowEdit: could not save the horizon terrain %s", path);
            return false;
        }

        WowEditAssetsOwnWrite(path);
    }

    if (areasChanged && zoneMap.IsChanged()) {
        char target[MAX_PATH];
        if (snprintf(target, sizeof(target), "%s%s", project, zoneMapPath) >= static_cast<int>(sizeof(target))
            || !writer.Stage(target, zoneMap.GetData(), CWowEditZoneMap::GetSize())) {
            ConsolePrintf("WowEdit: could not save the world map's zones %s", zoneMapPath);
            return false;
        }
    }

    // The watcher would only reload what is already in memory.
    for (uint32_t i = 0; i < tiles.Count(); i++) {
        char path[260];
        WowEditTilePath(tiles[i], path);
        WowEditAssetsOwnWrite(path);
    }

    if (!writer.Publish()) {
        ConsolePrintf("WowEdit: could not save every file; the edits stay unsaved");
        return false;
    }

    if (lowDetailChanged) {
        WowEditLowDetailReload();
    }

    areaEdits.CommitSave();
    terrainEdits.CommitSave();
    chunkEdits.CommitSave();
    if (savedTiles) {
        *savedTiles = tiles.Count();
    }
    ConsolePrintf("WowEdit: saved %u ADT%s to %s", tiles.Count(), tiles.Count() == 1 ? "" : "s", project);
    return true;
}

void CWowEditSession::DiscardChanges() {
    // The terrain first: a stroke in progress ends as an undo step, which the area edits' discard then clears.
    this->m_members->terrainEdits.DiscardChanges();
    this->m_members->chunkEdits.DiscardChanges();
    this->m_members->areaEdits.DiscardChanges();
}

#endif
