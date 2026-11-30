#ifndef TOOLS_WOWEDITAPP_WOWEDITDOC_H
#define TOOLS_WOWEDITAPP_WOWEDITDOC_H

// WowEdit application: the document, the project (port; see WowEditApp.h).
//
// As WoWEdit's: the document is the project, the data the editor works on, not a map. WoWEdit's menu bar starts with
// Project and its title names the data ("World Of Warcraft Editor - Data 4.0.0"); maps open from its World tool
// (WorldDlg.h). This port's project is the 3.3.5 client data, so its title is "World of Warcraft Editor - Data 3.3.5".
//
// The document wraps the editor session (WowEdit/Source/App/WowEditSession.h) once the engine has created it. Every
// editor command id (ID_WOWEDIT_FIRST..ID_WOWEDIT_LAST, and Edit > Undo / Redo) is routed here and handed to the
// session; its state comes back through ON_UPDATE_COMMAND_UI. The document's modified state is the session's unsaved
// area edits, so MFC's SaveModified asks to save them before another map opens or the editor closes.

#include "StdAfx.h"
#include <cstdint>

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

    BOOL IsModified() override;
    BOOL SaveModified() override;

    protected:
    BOOL DoFileSave() override;

    afx_msg void OnUpdateFileSave(CCmdUI* cmdUI);
    afx_msg void OnEditUndo();
    afx_msg void OnEditRedo();
    afx_msg void OnUpdateEditUndo(CCmdUI* cmdUI);
    afx_msg void OnUpdateEditRedo(CCmdUI* cmdUI);
    afx_msg void OnEditorCommand(UINT id);
    afx_msg void OnToolNone();
    afx_msg void OnUpdateToolNone(CCmdUI* cmdUI);
    afx_msg void OnUpdateEditorCommand(CCmdUI* cmdUI);
    DECLARE_MESSAGE_MAP()

    private:
    void PutDownTools(int32_t except);
    void UpdateCommand(CCmdUI* cmdUI, int32_t command);
    void UpdateUndoText(CCmdUI* cmdUI, const char* verb, const char* name, const char* key);

    CWowEditSession* m_session;
};

#endif
