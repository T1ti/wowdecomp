#include "StdAfx.h"
#include "WowEditDoc.h"
#include <cstdio>
#include "WowEditApp.h"
#include "WowEdit/Source/App/WowEditAssets.h"
#include "WowEdit/Source/App/WowEditMapSession.h"
#include "WowEdit/Source/App/WowEditSession.h"
#include "WowEdit/Source/WowEditShaders.h"

// See WowEditDoc.h.

// The frame's title after the application's name (see WowEditDoc.h).
static const TCHAR* const PROJECT_TITLE = _T("Data 3.3.5");

IMPLEMENT_DYNCREATE(CWowEditDoc, CDocument)

BEGIN_MESSAGE_MAP(CWowEditDoc, CDocument)
    ON_UPDATE_COMMAND_UI(ID_FILE_SAVE, &CWowEditDoc::OnUpdateFileSave)
    ON_COMMAND(ID_PROJECT_RELOAD_ASSETS, &CWowEditDoc::OnReloadAssets)
    ON_UPDATE_COMMAND_UI(ID_PROJECT_RELOAD_ASSETS, &CWowEditDoc::OnUpdateReloadAssets)
    ON_COMMAND(ID_PROJECT_RELOAD_SHADERS, &CWowEditDoc::OnReloadShaders)
    ON_UPDATE_COMMAND_UI(ID_PROJECT_RELOAD_SHADERS, &CWowEditDoc::OnUpdateReloadAssets)
    ON_COMMAND(ID_EDIT_UNDO, &CWowEditDoc::OnEditUndo)
    ON_COMMAND(ID_EDIT_REDO, &CWowEditDoc::OnEditRedo)
    ON_UPDATE_COMMAND_UI(ID_EDIT_UNDO, &CWowEditDoc::OnUpdateEditUndo)
    ON_UPDATE_COMMAND_UI(ID_EDIT_REDO, &CWowEditDoc::OnUpdateEditRedo)
    ON_COMMAND(ID_TOOL_NONE, &CWowEditDoc::OnToolNone)
    ON_UPDATE_COMMAND_UI(ID_TOOL_NONE, &CWowEditDoc::OnUpdateToolNone)
END_MESSAGE_MAP()

CWowEditDoc::CWowEditDoc() : m_terrainTool(*this), m_areaTool(*this), m_flightBoundsTool(*this), m_locationInfoTool(*this),
                           m_placementPreviewTool(*this), m_spawnTool(*this), m_holesTool(*this), m_impassableTool(*this), m_pathingTool(*this),
                           m_doodadsTool(*this),
                           m_tools { &m_terrainTool, &m_areaTool, &m_flightBoundsTool, &m_locationInfoTool, &m_placementPreviewTool, &m_spawnTool,
                                     &m_holesTool, &m_impassableTool, &m_pathingTool, &m_doodadsTool } {
    this->m_session = nullptr;
}

void CWowEditDoc::AttachSession(CWowEditSession* session) {
    this->m_session = session;
    this->SetTitle(PROJECT_TITLE);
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

    return true;
}

bool CWowEditDoc::ChangeMap(int32_t mapId) {
    return this->m_session && this->SaveModified() && this->OpenMap(mapId);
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

// File > Save Edits (CDocument::OnFileSave) and the "Yes" of SaveModified; the status bar confirms it.
BOOL CWowEditDoc::DoFileSave() {
    if (!this->m_session) {
        return FALSE;
    }

    uint32_t savedTiles = 0;
    if (!this->m_session->SaveChanges(&savedTiles)) {
        AfxMessageBox(_T("Edits could not be saved. Check the console for details and try again."), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    if (auto* frame = dynamic_cast<CFrameWnd*>(AfxGetMainWnd())) {
        TCHAR text[64];
        if (savedTiles) {
            _stprintf_s(text, _T("Saved %u ADT%s"), savedTiles, savedTiles == 1 ? _T("") : _T("s"));
        } else {
            _stprintf_s(text, _T("Nothing to save"));
        }
        frame->SetMessageText(text);
    }

    return TRUE;
}

void CWowEditDoc::OnUpdateFileSave(CCmdUI* cmdUI) {
    cmdUI->Enable(this->IsModified() && !this->m_session->HasPendingActions());
}

void CWowEditDoc::OnReloadAssets() {
    if (this->m_session) {
        WowEditAssetsRequestReload();
    }
}

void CWowEditDoc::OnReloadShaders() {
    uint32_t failed;
    const uint32_t reloaded = WowEditShadersReload(failed);
    CString text;
    text.Format(failed ? "Shaders reloaded: %u permutations. %u file(s) kept their old code (see the console)." : "Shaders reloaded: %u permutations.", reloaded, failed);

    if (auto* frame = DYNAMIC_DOWNCAST(CFrameWnd, AfxGetMainWnd())) {
        frame->SetMessageText(text);
    }
}

void CWowEditDoc::OnUpdateReloadAssets(CCmdUI* cmdUI) {
    cmdUI->Enable(this->m_session != nullptr);
}

// ---- Commands

// The tools and view settings first, while there is a session to work on; then the document's own.
BOOL CWowEditDoc::OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handlerInfo) {
    if (this->m_session) {
        if (this->m_viewSettings.OnCmdMsg(id, code, extra, handlerInfo)) {
            return TRUE;
        }

        for (CEditTool* tool : this->m_tools) {
            if (tool->OnCmdMsg(id, code, extra, handlerInfo)) {
                return TRUE;
            }
        }
    }

    return CDocument::OnCmdMsg(id, code, extra, handlerInfo);
}

void CWowEditDoc::OnEditUndo() {
    if (this->m_session) {
        this->m_session->Undo();
    }
}

void CWowEditDoc::OnEditRedo() {
    if (this->m_session) {
        this->m_session->Redo();
    }
}

void CWowEditDoc::OnUpdateEditUndo(CCmdUI* cmdUI) {
    cmdUI->Enable(this->m_session && this->m_session->CanUndo());
    this->UpdateUndoText(cmdUI, "Undo", this->m_session ? this->m_session->GetUndoName() : nullptr, "Ctrl+Z");
}

void CWowEditDoc::OnUpdateEditRedo(CCmdUI* cmdUI) {
    cmdUI->Enable(this->m_session && this->m_session->CanRedo());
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

// The tools (the left toolbar's modes) are toggles, one at a time: picking one up puts the others down
// (CEditTool::Toggle), and Esc (the null tool) puts the current one down. The cursor mode (Location Info) is not one
// of them: it stays on through both.
void CWowEditDoc::PutDownTools(const CEditTool* except) {
    for (CEditTool* tool : this->m_tools) {
        if (tool != except && tool->IsExclusive() && tool->IsUp()) {
            tool->SetUp(false);
        }
    }
}

void CWowEditDoc::OnToolNone() {
    if (this->m_session) {
        this->PutDownTools();
    }
}

void CWowEditDoc::OnUpdateToolNone(CCmdUI* cmdUI) {
    bool any = false;

    if (this->m_session) {
        for (CEditTool* tool : this->m_tools) {
            any = any || (tool->IsExclusive() && tool->IsUp());
        }
    }

    cmdUI->Enable(any);
}
