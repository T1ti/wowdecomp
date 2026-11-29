#include "StdAfx.h"
#include "WowEditDoc.h"
#include <cstdio>
#include "MapDlg.h"
#include "WowEditApp.h"
#include "WowEdit/Source/App/WowEditCommands.h"
#include "WowEdit/Source/App/WowEditMapSession.h"
#include "WowEdit/Source/App/WowEditSession.h"

// See WowEditDoc.h.

// Each editor command id is ID_WOWEDIT_FIRST plus its WOWEDITCMD (resource.h).
static_assert(ID_VIEW_GAME == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_GAME, "resource.h");
static_assert(ID_VIEW_GRID == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_GRID, "resource.h");
static_assert(ID_VIEW_AREAS == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_AREAS, "resource.h");
static_assert(ID_VIEW_SLOPES == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_SLOPES, "resource.h");
static_assert(ID_VIEW_TERRAIN == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_TERRAIN, "resource.h");
static_assert(ID_VIEW_SHADOWS == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_SHADOWS, "resource.h");
static_assert(ID_VIEW_FOG == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_FOG, "resource.h");
static_assert(ID_VIEW_DOODADS == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_DOODADS, "resource.h");
static_assert(ID_VIEW_DETAIL_DOODADS == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_DETAIL_DOODADS, "resource.h");
static_assert(ID_VIEW_WMOS == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_WMOS, "resource.h");
static_assert(ID_VIEW_WATER == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_WATER, "resource.h");
static_assert(ID_VIEW_SKY == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_SKY, "resource.h");
static_assert(ID_VIEW_PARTICULATES == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_PARTICULATES, "resource.h");
static_assert(ID_VIEW_WIREFRAME == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_WIREFRAME, "resource.h");
static_assert(ID_VIEW_NORMALS == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_NORMALS, "resource.h");
static_assert(ID_VIEW_COLLISION == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_COLLISION, "resource.h");
static_assert(ID_VIEW_MARKERS == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_MARKERS, "resource.h");
static_assert(ID_TIME_DAWN == ID_WOWEDIT_FIRST + WOWEDITCMD_TIME_DAWN, "resource.h");
static_assert(ID_TIME_NOON == ID_WOWEDIT_FIRST + WOWEDITCMD_TIME_NOON, "resource.h");
static_assert(ID_TIME_DUSK == ID_WOWEDIT_FIRST + WOWEDITCMD_TIME_DUSK, "resource.h");
static_assert(ID_TIME_MIDNIGHT == ID_WOWEDIT_FIRST + WOWEDITCMD_TIME_MIDNIGHT, "resource.h");
static_assert(ID_VIEW_AZERTY == ID_WOWEDIT_FIRST + WOWEDITCMD_VIEW_AZERTY, "resource.h");
static_assert(ID_TOOL_BRUSH == ID_WOWEDIT_FIRST + WOWEDITCMD_TOOL_BRUSH, "resource.h");
static_assert(ID_TOOL_AREA_PAINT == ID_WOWEDIT_FIRST + WOWEDITCMD_AREA_PAINT, "resource.h");
static_assert(ID_WOWEDIT_LAST == ID_WOWEDIT_FIRST + NUM_WOWEDITCMDS - 1, "resource.h");

IMPLEMENT_DYNCREATE(CWowEditDoc, CDocument)

BEGIN_MESSAGE_MAP(CWowEditDoc, CDocument)
    ON_COMMAND(ID_FILE_OPEN_MAP, &CWowEditDoc::OnFileOpenMap)
    ON_UPDATE_COMMAND_UI(ID_FILE_SAVE, &CWowEditDoc::OnUpdateFileSave)
    ON_COMMAND(ID_EDIT_UNDO, &CWowEditDoc::OnEditUndo)
    ON_COMMAND(ID_EDIT_REDO, &CWowEditDoc::OnEditRedo)
    ON_UPDATE_COMMAND_UI(ID_EDIT_UNDO, &CWowEditDoc::OnUpdateEditUndo)
    ON_UPDATE_COMMAND_UI(ID_EDIT_REDO, &CWowEditDoc::OnUpdateEditRedo)
    ON_COMMAND_RANGE(ID_WOWEDIT_FIRST, ID_WOWEDIT_LAST, &CWowEditDoc::OnEditorCommand)
    ON_COMMAND(ID_TOOL_NONE, &CWowEditDoc::OnToolNone)
    ON_UPDATE_COMMAND_UI(ID_TOOL_NONE, &CWowEditDoc::OnUpdateToolNone)
    ON_UPDATE_COMMAND_UI_RANGE(ID_WOWEDIT_FIRST, ID_WOWEDIT_LAST, &CWowEditDoc::OnUpdateEditorCommand)
END_MESSAGE_MAP()

CWowEditDoc::CWowEditDoc() {
    this->m_session = nullptr;
}

void CWowEditDoc::AttachSession(CWowEditSession* session) {
    this->m_session = session;
    this->UpdateMapTitle();
}

CWowEditSession* CWowEditDoc::GetSession() const {
    return this->m_session;
}

int32_t CWowEditDoc::GetMapId() const {
    return this->m_session ? this->m_session->GetMapId() : -1;
}

bool CWowEditDoc::OpenMap(int32_t mapId) {
    if (!this->m_session) {
        return false;
    }

    if (!this->m_session->OpenMap(mapId, nullptr)) {
        CString message;
        message.Format(_T("Map %d could not be opened. See the console for details."), mapId);
        AfxMessageBox(message, MB_OK | MB_ICONEXCLAMATION);
        return false;
    }

    this->UpdateMapTitle();
    return true;
}

// The frame title: "<map name> (<id>) - World of Warcraft Editor".
void CWowEditDoc::UpdateMapTitle() {
    const int32_t mapId = this->GetMapId();

    if (mapId < 0) {
        this->SetTitle(_T("No Map"));
        return;
    }

    for (uint32_t i = 0; i < CWowEditMapSession::GetMapCount(); i++) {
        const WowEditMapInfo info = CWowEditMapSession::GetMapInfo(i);

        if (info.id == mapId) {
            CString title;
            title.Format(_T("%s (%d)"), info.name, mapId);
            this->SetTitle(title);
            return;
        }
    }
}

// ---- Saving

BOOL CWowEditDoc::IsModified() {
    return this->m_session && this->m_session->HasUnsavedChanges();
}

// MFC's "Save changes to <title>?"; "No" drops the edits, so another map can open.
BOOL CWowEditDoc::SaveModified() {
    if (!CDocument::SaveModified()) {
        return FALSE;
    }

    if (this->IsModified()) {
        this->m_session->DiscardChanges();
    }

    return TRUE;
}

// File > Save Area Edits (CDocument::OnFileSave) and the "Yes" of SaveModified.
BOOL CWowEditDoc::DoFileSave() {
    if (!this->m_session) {
        return FALSE;
    }

    if (!this->m_session->SaveChanges()) {
        AfxMessageBox(_T("Area edits could not be saved. Check the console for details and try again."), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    return TRUE;
}

void CWowEditDoc::OnUpdateFileSave(CCmdUI* cmdUI) {
    cmdUI->Enable(this->IsModified() && !this->m_session->HasPendingActions());
}

// ---- Commands

void CWowEditDoc::OnFileOpenMap() {
    if (!this->m_session) {
        return;
    }

    CMapDlg dialog(this->GetMapId());

    if (dialog.DoModal() == IDOK && dialog.GetMapId() >= 0 && this->SaveModified()) {
        this->OpenMap(dialog.GetMapId());
    }
}

void CWowEditDoc::OnEditUndo() {
    if (this->m_session) {
        this->m_session->DoCommand(WOWEDITCMD_UNDO);
    }
}

void CWowEditDoc::OnEditRedo() {
    if (this->m_session) {
        this->m_session->DoCommand(WOWEDITCMD_REDO);
    }
}

void CWowEditDoc::OnUpdateEditUndo(CCmdUI* cmdUI) {
    this->UpdateCommand(cmdUI, WOWEDITCMD_UNDO);
    this->UpdateUndoText(cmdUI, "Undo", this->m_session ? this->m_session->GetUndoName() : nullptr, "Ctrl+Z");
}

void CWowEditDoc::OnUpdateEditRedo(CCmdUI* cmdUI) {
    this->UpdateCommand(cmdUI, WOWEDITCMD_REDO);
    this->UpdateUndoText(cmdUI, "Redo", this->m_session ? this->m_session->GetRedoName() : nullptr, "Ctrl+Y");
}

// "&Undo Paint Area\tCtrl+Z" in the Edit menu.
void CWowEditDoc::UpdateUndoText(CCmdUI* cmdUI, const char* verb, const char* name, const char* key) {
    if (!cmdUI->m_pMenu) {
        return;
    }

    char text[128];
    snprintf(text, sizeof(text), name ? "&%s %s\t%s" : "&%s%s\t%s", verb, name ? name : "", key);
    cmdUI->SetText(text);
}

// The tools (the left toolbar's modes) are toggles, one at a time: picking one up puts the others down, and Esc (the
// null tool) puts the current one down.
static const int32_t s_tools[] = { WOWEDITCMD_TOOL_BRUSH, WOWEDITCMD_AREA_PAINT };

static bool IsTool(int32_t command) {
    for (int32_t tool : s_tools) {
        if (tool == command) {
            return true;
        }
    }

    return false;
}

void CWowEditDoc::OnEditorCommand(UINT id) {
    if (!this->m_session) {
        return;
    }

    const int32_t command = static_cast<int32_t>(id - ID_WOWEDIT_FIRST);

    if (IsTool(command)) {
        this->PutDownTools(command);
    }

    this->m_session->DoCommand(command);
}

// Toggles off every checked tool but the one given.
void CWowEditDoc::PutDownTools(int32_t except) {
    for (int32_t tool : s_tools) {
        bool enabled = false;
        bool checked = false;
        this->m_session->GetCommandStatus(tool, &enabled, &checked);

        if (checked && tool != except) {
            this->m_session->DoCommand(tool);
        }
    }
}

void CWowEditDoc::OnToolNone() {
    if (this->m_session) {
        this->PutDownTools(-1);
    }
}

void CWowEditDoc::OnUpdateToolNone(CCmdUI* cmdUI) {
    bool any = false;

    for (int32_t tool : s_tools) {
        bool enabled = false;
        bool checked = false;

        if (this->m_session) {
            this->m_session->GetCommandStatus(tool, &enabled, &checked);
        }

        any = any || checked;
    }

    cmdUI->Enable(any);
}

void CWowEditDoc::OnUpdateEditorCommand(CCmdUI* cmdUI) {
    this->UpdateCommand(cmdUI, static_cast<int32_t>(cmdUI->m_nID - ID_WOWEDIT_FIRST));
}

void CWowEditDoc::UpdateCommand(CCmdUI* cmdUI, int32_t command) {
    bool enabled = false;
    bool checked = false;

    if (this->m_session) {
        this->m_session->GetCommandStatus(command, &enabled, &checked);
    }

    cmdUI->Enable(enabled);
    cmdUI->SetCheck(checked ? 1 : 0);
}
