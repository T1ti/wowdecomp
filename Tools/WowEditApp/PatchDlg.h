#ifndef TOOLS_WOWEDITAPP_PATCHDLG_H
#define TOOLS_WOWEDITAPP_PATCHDLG_H

// WowEdit application: Project > Export Patch (port addition).
//
// Makes a patch archive of the project's folder, as the game loads it: MakePatch.exe (WoW/Tools/MakePatch), next to
// WowEdit64.exe, does the work in a process of its own, and its output goes to the log here. The project is what is
// staged for one patch: every export makes the archive anew from all of it. docs/Deployment.md.
//
// The archive's path and the signing keys' folder are kept in WowEdit.ini ([Patch] Archive, Keys).

#include "StdAfx.h"
#include <string>

class CPatchDlg : public CDialog {
    public:
    CPatchDlg(CWnd* parent);
    ~CPatchDlg() override;

    // MakePatch.exe is there (WOWDECOMP_DEPLOY_TOOLS builds it).
    static bool IsAvailable();
    // A line for the log before the export.
    void AddNote(const CString& note) {
        this->m_notes += note + _T("\r\n");
    }

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnBrowseArchive();
    afx_msg void OnBrowseKeys();
    afx_msg LRESULT OnOutput(WPARAM, LPARAM text);
    afx_msg LRESULT OnFinished(WPARAM exitCode, LPARAM);
    DECLARE_MESSAGE_MAP()

    private:
    static CString GetToolPath();
    static DWORD WINAPI Work(void* param);
    void Read();
    void AppendLog(const CString& text);
    void SetRunning(bool running);
    void CloseHandles();

    CString m_notes;
    CString m_archive;
    HANDLE m_process = nullptr;
    HANDLE m_output = nullptr; // the read end of its output
    HANDLE m_thread = nullptr;
    bool m_cancelled = false;
};

#endif
