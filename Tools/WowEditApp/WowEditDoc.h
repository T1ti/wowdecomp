#ifndef TOOLS_WOWEDITAPP_WOWEDITDOC_H
#define TOOLS_WOWEDITAPP_WOWEDITDOC_H

// WowEdit application: the document, the project (port; see WowEditApp.h).
//
// As WoWEdit's: the document is the project, the data the editor works on, not a map. WoWEdit's menu bar starts with
// Project and its title names the data ("World Of Warcraft Editor - Data 4.0.0"); maps open from its World tool
// (WorldDlg.h). This port's project is the 3.3.5 client data, so its title is "World of Warcraft Editor - Data 3.3.5".
//
// The document wraps the editor session (WowEdit/Source/App/WowEditSession.h) once the engine has created it, and
// holds the editor's tools and view settings (EditTools.h): it hands them the commands MFC routes to it (OnCmdMsg)
// while the session is there. Edit > Undo / Redo are the document's own, on the session's undo stack. The document's
// modified state is the session's unsaved edits (areas, terrain, holes and impassable chunks), so MFC's SaveModified asks to save them before
// another map opens or the editor closes.

#include "StdAfx.h"
#include <cstdint>
#include "EditTools.h"

class CWowEditSession;

class CWowEditDoc : public CDocument {
    DECLARE_DYNCREATE(CWowEditDoc)

    public:
    CWowEditDoc();

    void AttachSession(CWowEditSession* session);
    CWowEditSession* GetSession() const;
    int32_t GetMapId() const;
    bool OpenMap(int32_t mapId);
    // From the World window: asks to save the project's edits, then opens the map.
    bool ChangeMap(int32_t mapId);
    // Before a tool of its own reads the project: offers to save the edits. purpose: "in the patch". False to cancel.
    bool AskToSave(const TCHAR* purpose);

    BOOL IsModified() override;
    BOOL SaveModified() override;
    BOOL OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handlerInfo) override;

    // The left toolbar's tools, one up at a time.
    CTerrainTool& GetTerrainTool() {
        return this->m_terrainTool;
    }
    CSpawnTool& GetSpawnTool() {
        return this->m_spawnTool;
    }
    CHolesTool& GetHolesTool() {
        return this->m_holesTool;
    }
    CPathingTool& GetPathingTool() {
        return this->m_pathingTool;
    }
    CImpassableTool& GetImpassableTool() {
        return this->m_impassableTool;
    }
    CDoodadsTool& GetDoodadsTool() {
        return this->m_doodadsTool;
    }
    void PutDownTools(const CEditTool* except = nullptr);

    protected:
    BOOL DoFileSave() override;

    afx_msg void OnUpdateFileSave(CCmdUI* cmdUI);
    afx_msg void OnReloadAssets();
    afx_msg void OnReloadShaders();
    afx_msg void OnUpdateReloadAssets(CCmdUI* cmdUI);
    afx_msg void OnBakeNpcs();
    afx_msg void OnRebuildLowDetail();
    afx_msg void OnRebuildZoneMap();
    afx_msg void OnRenderMinimap(UINT id);
    afx_msg void OnUpdateRenderMinimap(CCmdUI* cmdUI);
    afx_msg void OnStopMinimap();
    afx_msg void OnUpdateStopMinimap(CCmdUI* cmdUI);
    afx_msg void OnExportPatch();
    afx_msg void OnUpdateExportPatch(CCmdUI* cmdUI);
    afx_msg void OnEditUndo();
    afx_msg void OnEditRedo();
    afx_msg void OnUpdateEditUndo(CCmdUI* cmdUI);
    afx_msg void OnUpdateEditRedo(CCmdUI* cmdUI);
    afx_msg void OnToolNone();
    afx_msg void OnUpdateToolNone(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()

    private:
    void UpdateUndoText(CCmdUI* cmdUI, const char* verb, const char* name, const char* key);

    CWowEditSession* m_session;
    CViewSettings m_viewSettings;
    CTerrainTool m_terrainTool;
    CAreaTool m_areaTool;
    CFlightBoundsTool m_flightBoundsTool;
    CLocationInfoTool m_locationInfoTool;
    CPlacementPreviewTool m_placementPreviewTool;
    CSpawnTool m_spawnTool;
    CHolesTool m_holesTool;
    CImpassableTool m_impassableTool;
    CPathingTool m_pathingTool;
    CDoodadsTool m_doodadsTool;
    CEditTool* const m_tools[10];
};

#endif
