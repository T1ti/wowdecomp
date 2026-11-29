#include "WowEdit/Source/App/WowEditSession.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Tempest/C3Vector.h"
#include "WowEdit/Source/App/WowEditAreaEdits.h"
#include "WowEdit/Source/App/WowEditCommander.h"
#include "WowEdit/Source/App/WowEditModule.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditUndo.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See WowEditSession.h.

// Destroyed in reverse: the modules first, then the edits they refer to, then the undo steps.
struct CWowEditSession::Members {
    CWowEditUndoer undoer;
    CWowEditAreaEdits areaEdits;
    CWowEditCommander commander;

    Members() : areaEdits(undoer), commander(&undoer) {
    }
};

CWowEditSession::CWowEditSession(void (*setViewportCursor)(bool looking)) {
    this->m_members = new Members();
    this->m_members->commander.AddModule(WowEditCreateViewModule());
    this->m_members->commander.AddModule(WowEditCreateTerrainModule());
    this->m_members->commander.AddModule(WowEditCreateAreaModule(this->m_members->areaEdits));

    const WowEditSettings& settings = WowEditGetSettings();
    WowEditWorldInitialize(this->m_members->areaEdits, setViewportCursor);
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

    WowEditRenderDistanceSave();
    WowEditWorldShutdown();
    this->m_members->undoer.Clear();
    delete this->m_members;
}

bool CWowEditSession::DoCommand(int32_t command) {
    if (command == WOWEDITCMD_UNDO || command == WOWEDITCMD_REDO) {
        // A click queued in this frame would apply after the undo: drop it.
        this->m_members->areaEdits.CancelPicks();
    }

    return this->m_members->commander.DoCommand(command);
}

void CWowEditSession::GetCommandStatus(int32_t command, bool* enabled, bool* checked) {
    this->m_members->commander.GetCommandStatus(command, enabled, checked);
}

const char* CWowEditSession::GetUndoName() {
    return this->m_members->undoer.GetUndoName();
}

const char* CWowEditSession::GetRedoName() {
    return this->m_members->undoer.GetRedoName();
}

bool CWowEditSession::OpenMap(int32_t mapId, const C3Vector* position) {
    return this->m_members->areaEdits.OpenMap(mapId, position, WowEditGetSettings().m_iniPath);
}

int32_t CWowEditSession::GetMapId() {
    return WowEditWorldGetMapId();
}

bool CWowEditSession::HasUnsavedChanges() {
    return this->m_members->areaEdits.HasUnsavedChanges();
}

bool CWowEditSession::HasPendingActions() {
    return this->m_members->areaEdits.HasPendingActions();
}

bool CWowEditSession::SaveChanges() {
    return this->m_members->areaEdits.Save();
}

void CWowEditSession::DiscardChanges() {
    this->m_members->areaEdits.DiscardChanges();
}

#endif
