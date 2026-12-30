#include "StdAfx.h"
#include "WowEditDoc.h"
#include <cstdio>
#include "PatchDlg.h"
#include "WowEditApp.h"
#include "WowEdit/Source/App/WowEditAssets.h"
#include "WowEdit/Source/App/WowEditBakedNpcs.h"
#include "WowEdit/Source/App/WowEditLowDetail.h"
#include "WowEdit/Source/App/WowEditMapStitcher.h"
#include "WowEdit/Source/App/WowEditMapSession.h"
#include "WowEdit/Source/App/WowEditSession.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditZoneMap.h"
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
    ON_COMMAND(ID_PROJECT_BAKE_NPCS, &CWowEditDoc::OnBakeNpcs)
    ON_UPDATE_COMMAND_UI(ID_PROJECT_BAKE_NPCS, &CWowEditDoc::OnUpdateReloadAssets)
    ON_COMMAND(ID_PROJECT_REBUILD_LOW_DETAIL, &CWowEditDoc::OnRebuildLowDetail)
    ON_UPDATE_COMMAND_UI(ID_PROJECT_REBUILD_LOW_DETAIL, &CWowEditDoc::OnUpdateReloadAssets)
    ON_COMMAND(ID_PROJECT_REBUILD_ZONE_MAP, &CWowEditDoc::OnRebuildZoneMap)
    ON_UPDATE_COMMAND_UI(ID_PROJECT_REBUILD_ZONE_MAP, &CWowEditDoc::OnUpdateReloadAssets)
    ON_COMMAND_RANGE(ID_PROJECT_MINIMAP_TILE, ID_PROJECT_MINIMAP_MAP, &CWowEditDoc::OnRenderMinimap)
    ON_UPDATE_COMMAND_UI_RANGE(ID_PROJECT_MINIMAP_TILE, ID_PROJECT_MINIMAP_MAP, &CWowEditDoc::OnUpdateRenderMinimap)
    ON_COMMAND(ID_PROJECT_MINIMAP_STOP, &CWowEditDoc::OnStopMinimap)
    ON_UPDATE_COMMAND_UI(ID_PROJECT_MINIMAP_STOP, &CWowEditDoc::OnUpdateStopMinimap)
    ON_COMMAND(ID_PROJECT_EXPORT_PATCH, &CWowEditDoc::OnExportPatch)
    ON_UPDATE_COMMAND_UI(ID_PROJECT_EXPORT_PATCH, &CWowEditDoc::OnUpdateExportPatch)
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

// Project > Rebuild Low Detail Terrain (WowEditLowDetail.h). Saving already updates the tiles it saves; this is for tiles
// that another tool changed, and for WMOs that were removed.
void CWowEditDoc::OnRebuildLowDetail() {
    if (AfxMessageBox(_T("Make the open map's horizon terrain (.wdl) again from all its tiles? Every tile is read, which takes some seconds on a large map. Unsaved edits are not in it; saving adds them."),
            MB_OKCANCEL | MB_ICONQUESTION) != IDOK) {
        return;
    }

    uint32_t tiles;
    uint32_t failed;
    bool rebuilt;

    {
        CWaitCursor wait;
        rebuilt = WowEditLowDetailRebuild(tiles, failed);
    }

    CString text;

    if (!rebuilt) {
        text = _T("The horizon terrain could not be written (see the console).");
    } else if (failed) {
        text.Format(_T("Horizon terrain rebuilt: %u tiles. %u could not be read and were left as they were (see the console)."), tiles, failed);
    } else {
        text.Format(_T("Horizon terrain rebuilt: %u tiles."), tiles);
    }

    AfxMessageBox(text, MB_OK | (rebuilt && !failed ? MB_ICONINFORMATION : MB_ICONWARNING));
}

// Project > Rebuild World Map Zones (WowEditZoneMap.h). Saving area edits already updates them; this is for tiles that
// another tool changed.
void CWowEditDoc::OnRebuildZoneMap() {
    if (AfxMessageBox(_T("Make the open continent's zones on the world map (.zmp) again from all its tiles? Every tile is read, which takes some seconds. Unsaved edits are not in it; saving adds them."),
            MB_OKCANCEL | MB_ICONQUESTION) != IDOK) {
        return;
    }

    uint32_t failed;
    WOWEDITZONEMAPRESULT result;

    {
        CWaitCursor wait;
        result = WowEditZoneMapRebuild(failed);
    }

    CString text;

    if (result == WOWEDITZONEMAP_NO_CONTINENT) {
        text = _T("The open map is not a continent of the world map, so it has no zones there.");
    } else if (result == WOWEDITZONEMAP_FAILED) {
        text = _T("The world map's zones could not be written (see the console).");
    } else if (failed) {
        text.Format(_T("World map zones rebuilt. %u tiles could not be read and were left as they were (see the console)."), failed);
    } else {
        text = _T("World map zones rebuilt.");
    }

    AfxMessageBox(text, MB_OK | (result == WOWEDITZONEMAP_REBUILT && !failed ? MB_ICONINFORMATION : MB_ICONWARNING));
}

// Project > Render Minimap (WowEditMapStitcher.h). The view renders the tiles over its next frames.
void CWowEditDoc::OnRenderMinimap(UINT id) {
    const WOWEDITSTITCH which = id == ID_PROJECT_MINIMAP_TILE ? WOWEDITSTITCH_TILE : id == ID_PROJECT_MINIMAP_PROJECT ? WOWEDITSTITCH_PROJECT : WOWEDITSTITCH_MAP;
    const uint32_t count = WowEditMapStitcherCount(which);

    if (!count) {
        AfxMessageBox(which == WOWEDITSTITCH_TILE      ? _T("The camera is not over a tile of the map.")
                      : which == WOWEDITSTITCH_PROJECT ? _T("The project has no tiles of the open map. Save an edit first, or render this tile or the whole map.")
                                                       : _T("The open map has no terrain, so it has no minimap tiles."),
            MB_OK | MB_ICONINFORMATION);
        return;
    }

    if (which != WOWEDITSTITCH_TILE) {
        CString text;
        text.Format(_T("Render %u minimap tiles into the project's textures\\Minimap folder? Tiles already there are replaced. The view shows each tile as it renders; Esc stops."), count);

        if (AfxMessageBox(text, MB_OKCANCEL | MB_ICONQUESTION) != IDOK) {
            return;
        }
    }

    if (!WowEditMapStitcherStart(which)) {
        AfxMessageBox(_T("The minimap could not be rendered (see the console)."), MB_OK | MB_ICONWARNING);
    }
}

void CWowEditDoc::OnUpdateRenderMinimap(CCmdUI* cmdUI) {
    cmdUI->Enable(this->GetMapId() >= 0 && !WowEditMapStitcherIsRunning());
}

void CWowEditDoc::OnStopMinimap() {
    WowEditMapStitcherStop();
}

void CWowEditDoc::OnUpdateStopMinimap(CCmdUI* cmdUI) {
    cmdUI->Enable(WowEditMapStitcherIsRunning());
}

// Project > Bake NPC Textures (WowEditBakedNpcs.h): the missing ones, and those of the project again if asked: their
// records may have changed since, but a texture may also be someone's own work.
void CWowEditDoc::OnBakeNpcs() {
    uint32_t missing = 0;
    uint32_t inProject = 0;

    {
        CWaitCursor wait;
        WowEditCountBakedNpcs(missing, inProject);
    }

    CString text;

    if (!missing && !inProject) {
        AfxMessageBox(_T("Every NPC texture that CreatureDisplayInfoExtra names is there."), MB_OK | MB_ICONINFORMATION);
        return;
    }

    text.Format(_T("%u NPC textures are missing from the client data and the project."), missing);
    bool again = false;

    if (!missing) {
        text.Format(_T("No NPC texture is missing. %u are in the project: make these again, from their records? They will be replaced."), inProject);

        if (AfxMessageBox(text, MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2) != IDOK) {
            return;
        }

        again = true;
    } else if (inProject) {
        CString question;
        question.Format(_T("\n\n%u are in the project. Make these again too? They will be replaced.\n\nYes: make the missing ones and replace the project's.\nNo: make only the missing ones."), inProject);
        const int answer = AfxMessageBox(text + question, MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2);

        if (answer == IDCANCEL) {
            return;
        }

        again = answer == IDYES;
    } else if (AfxMessageBox(text + _T(" Make them, in the project?"), MB_OKCANCEL | MB_ICONQUESTION) != IDOK) {
        return;
    }

    CWaitCursor wait;
    uint32_t failed = 0;
    const uint32_t baked = WowEditBakeNpcs(again, failed);
    text.Format(failed ? _T("NPC textures: %u made, %u could not be (see the console).") : _T("NPC textures: %u made."), baked, failed);

    if (auto* frame = DYNAMIC_DOWNCAST(CFrameWnd, AfxGetMainWnd())) {
        frame->SetMessageText(text);
    }
}

bool CWowEditDoc::AskToSave(const TCHAR* purpose) {
    if (!this->IsModified()) {
        return true;
    }

    CString question;
    question.Format(_T("There are unsaved edits. Save them first, to have them %s?"), purpose);
    const int answer = AfxMessageBox(question, MB_YESNOCANCEL | MB_ICONQUESTION);
    return answer == IDNO || (answer == IDYES && this->DoFileSave());
}

// Project > Export Patch (PatchDlg.h): the project's folder as it is saved.
void CWowEditDoc::OnExportPatch() {
    if (!this->AskToSave(_T("in the patch"))) {
        return;
    }

    CPatchDlg dialog(AfxGetMainWnd());

    if (WowEditGetDataSource() == WOWEDITDATASOURCE_DATABASE) {
        dialog.AddNote(_T("The data tables go in as last exported to the project (Project Settings > Database > Export to Project)."));
    }

    dialog.DoModal();
}

void CWowEditDoc::OnUpdateExportPatch(CCmdUI* cmdUI) {
    cmdUI->Enable(this->m_session != nullptr && !this->m_session->HasPendingActions() && CPatchDlg::IsAvailable());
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
    if (WowEditMapStitcherIsRunning()) {
        WowEditMapStitcherStop();
        return;
    }

    if (this->m_session) {
        this->PutDownTools();
    }
}

void CWowEditDoc::OnUpdateToolNone(CCmdUI* cmdUI) {
    bool any = WowEditMapStitcherIsRunning();

    if (this->m_session) {
        for (CEditTool* tool : this->m_tools) {
            any = any || (tool->IsExclusive() && tool->IsUp());
        }
    }

    cmdUI->Enable(any);
}
