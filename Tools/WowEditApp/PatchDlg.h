#ifndef TOOLS_WOWEDITAPP_PATCHDLG_H
#define TOOLS_WOWEDITAPP_PATCHDLG_H

// WowEdit application: Project > Export Patch (port addition).
//
// Makes a patch archive of the project's folder, as the game loads it: MakePatch.exe (WoW/Tools/MakePatch), next to
// WowEdit64.exe, does the work (ToolRunDlg.h). The project is what is staged for one patch: every export makes the archive
// anew from all of it. docs/Deployment.md.
//
// The archive's path and the signing keys' folder are kept in WowEdit.ini ([Patch] Archive, Keys).

#include "StdAfx.h"
#include "ToolRunDlg.h"

class CPatchDlg : public CToolRunDlg {
    public:
    CPatchDlg(CWnd* parent);

    // MakePatch.exe is there (WOWDECOMP_DEPLOY_TOOLS builds it).
    static bool IsAvailable();
    // A line for the log before the export.
    void AddNote(const CString& note) {
        this->m_notes += note + _T("\r\n");
    }

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnRunning(bool running) override;
    void OnDone(bool cancelled, DWORD exitCode) override;
    afx_msg void OnBrowseArchive();
    afx_msg void OnBrowseKeys();
    DECLARE_MESSAGE_MAP()

    private:
    CString m_notes;
    CString m_archive;
};

#endif
