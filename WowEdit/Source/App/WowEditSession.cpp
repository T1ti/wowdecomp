#include "WowEdit/Source/App/WowEditSession.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Tempest/C3Vector.h"
#include "WowEdit/Source/App/WowEditAreaEdits.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditUndo.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See WowEditSession.h.

// Destroyed in reverse: the edits first, then the undo steps.
struct CWowEditSession::Members {
    CWowEditUndoer undoer;
    CWowEditAreaEdits areaEdits;

    Members() : areaEdits(undoer) {
    }
};

CWowEditSession::CWowEditSession() {
    this->m_members = new Members();

    const WowEditSettings& settings = WowEditGetSettings();
    WowEditWorldInitialize(this->m_members->areaEdits);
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

bool CWowEditSession::CanUndo() {
    return this->m_members->undoer.CanUndo();
}

bool CWowEditSession::CanRedo() {
    return this->m_members->undoer.CanRedo();
}

// A click queued in this frame would apply after the undo or redo: drop it.
void CWowEditSession::Undo() {
    this->m_members->areaEdits.CancelPicks();
    this->m_members->undoer.Undo();
}

void CWowEditSession::Redo() {
    this->m_members->areaEdits.CancelPicks();
    this->m_members->undoer.Redo();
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

bool CWowEditSession::IsAreaPainting() {
    return this->m_members->areaEdits.IsPainting();
}

// The paint strokes add their own undo steps as they apply (CWowEditAreaEdits::ApplyPending).
void CWowEditSession::SetAreaPainting(bool painting) {
    this->m_members->areaEdits.SetPainting(painting);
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
