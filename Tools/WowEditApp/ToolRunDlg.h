#ifndef TOOLS_WOWEDITAPP_TOOLRUNDLG_H
#define TOOLS_WOWEDITAPP_TOOLRUNDLG_H

// WowEdit application: a dialog that runs one of the project's command-line tools (port addition; PatchDlg.h,
// PathingGenerateDlg.h). The tool lies next to WowEdit64.exe and runs in a process of its own; what it prints goes to
// the dialog's log. Its button Close is Cancel while the tool runs.

#include "StdAfx.h"

class CToolRunDlg : public CDialog {
    public:
    ~CToolRunDlg() override;

    static bool IsToolAvailable(const TCHAR* tool);

    protected:
    // tool: "MakePatch.exe"; log: the edit control that gets its output
    CToolRunDlg(UINT dialog, const TCHAR* tool, int log, CWnd* parent);

    // A folder as an argument
    static CString FolderArgument(CString folder);

    // What the tool prints, waited for: for a call that is done at once. Empty when it cannot be started.
    CString GetToolOutput(const CString& arguments) const;
    // Reports to the log when the tool cannot be started.
    void Run(const CString& arguments, const CString& title);
    bool IsRunning() const {
        return this->m_process != nullptr;
    }

    void AppendLog(const CString& text);

    // Enables or disables the dialog's controls; Cancel is done here.
    virtual void OnRunning(bool running) = 0;
    virtual void OnDone(bool cancelled, DWORD exitCode) = 0;

    // Stops the tool while it runs, and closes the window otherwise.
    void OnCancel() override;
    BOOL OnInitDialog() override;
    afx_msg LRESULT OnOutput(WPARAM, LPARAM text);
    afx_msg LRESULT OnFinished(WPARAM exitCode, LPARAM);
    DECLARE_MESSAGE_MAP()

    private:
    static CString GetToolPath(const TCHAR* tool);
    // The process, and the read end of its output
    bool Start(const CString& arguments, HANDLE& process, HANDLE& output) const;
    static DWORD WINAPI Work(void* param);
    void Read();
    void SetRunning(bool running);
    void CloseHandles();

    const TCHAR* m_tool;
    int m_log;
    HANDLE m_process = nullptr;
    HANDLE m_output = nullptr; // the read end of its output
    HANDLE m_thread = nullptr;
    bool m_cancelled = false;
};

#endif
