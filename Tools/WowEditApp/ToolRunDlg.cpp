#include "StdAfx.h"
#include "ToolRunDlg.h"
#include <string>
#include "DatabaseDlgs.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See ToolRunDlg.h.

static const UINT WM_TOOL_OUTPUT = WM_APP + 45;
static const UINT WM_TOOL_FINISHED = WM_APP + 46;

BEGIN_MESSAGE_MAP(CToolRunDlg, CDialog)
    ON_MESSAGE(WM_TOOL_OUTPUT, &CToolRunDlg::OnOutput)
    ON_MESSAGE(WM_TOOL_FINISHED, &CToolRunDlg::OnFinished)
END_MESSAGE_MAP()

CToolRunDlg::CToolRunDlg(UINT dialog, const TCHAR* tool, int log, CWnd* parent) : CDialog(dialog, parent), m_tool(tool), m_log(log) {
}

CToolRunDlg::~CToolRunDlg() {
    this->CloseHandles();
}

CString CToolRunDlg::GetToolPath(const TCHAR* tool) {
    return CString(WowEditGetSettings().m_exePath) + tool;
}

bool CToolRunDlg::IsToolAvailable(const TCHAR* tool) {
    return GetFileAttributes(GetToolPath(tool)) != INVALID_FILE_ATTRIBUTES;
}

// Without its trailing backslash, which would escape the quote after it on a command line.
CString CToolRunDlg::FolderArgument(CString folder) {
    folder.TrimRight(_T("\\/"));

    // The root of a drive needs it.
    if (folder.Right(1) == _T(":")) {
        folder += _T("\\.");
    }

    return _T("\"") + folder + _T("\"");
}

BOOL CToolRunDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    static_cast<CEdit*>(this->GetDlgItem(this->m_log))->SetLimitText(0);
    return TRUE;
}

bool CToolRunDlg::Start(const CString& arguments, HANDLE& process, HANDLE& output) const {
    CString command = _T("\"") + GetToolPath(this->m_tool) + _T("\" ") + arguments;
    SECURITY_ATTRIBUTES inherited = { sizeof(inherited), nullptr, TRUE };
    HANDLE write = nullptr;

    if (!CreatePipe(&output, &write, &inherited, 0)) {
        output = nullptr;
        return false;
    }

    SetHandleInformation(output, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFO startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = write;
    startup.hStdError = write;
    PROCESS_INFORMATION information = {};
    const BOOL started = CreateProcess(nullptr, command.GetBuffer(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &information);
    command.ReleaseBuffer();
    CloseHandle(write);

    if (!started) {
        CloseHandle(output);
        output = nullptr;
        return false;
    }

    CloseHandle(information.hThread);
    process = information.hProcess;
    return true;
}

CString CToolRunDlg::GetToolOutput(const CString& arguments) const {
    HANDLE process = nullptr;
    HANDLE output = nullptr;
    std::string text;

    if (this->Start(arguments, process, output)) {
        char buffer[512];
        DWORD size;

        while (ReadFile(output, buffer, sizeof(buffer), &size, nullptr) && size) {
            text.append(buffer, size);
        }

        CloseHandle(output);
        CloseHandle(process);
    }

    return Utf8ToCString(text);
}

void CToolRunDlg::Run(const CString& arguments, const CString& title) {
    if (this->Start(arguments, this->m_process, this->m_output)) {
        this->m_cancelled = false;
        this->m_thread = CreateThread(nullptr, 0, Work, this, 0, nullptr);
    }

    if (!this->m_thread) {
        if (this->m_process) {
            TerminateProcess(this->m_process, 1);
        }

        this->CloseHandles();
        this->AppendLog(CString(_T("Could not start ")) + this->m_tool + _T(".\r\n"));
        return;
    }

    this->AppendLog(title);
    this->SetRunning(true);
}

DWORD WINAPI CToolRunDlg::Work(void* param) {
    static_cast<CToolRunDlg*>(param)->Read();
    return 0;
}

// The worker: the tool's output, a line at a time, until it is done.
void CToolRunDlg::Read() {
    std::string line;
    char buffer[512];
    DWORD size;
    HWND window = this->m_hWnd;

    while (ReadFile(this->m_output, buffer, sizeof(buffer), &size, nullptr) && size) {
        line.append(buffer, size);
        const size_t end = line.rfind('\n');

        if (end != std::string::npos) {
            std::string* text = new std::string(line, 0, end + 1);
            line.erase(0, end + 1);

            if (!::PostMessage(window, WM_TOOL_OUTPUT, 0, reinterpret_cast<LPARAM>(text))) {
                delete text;
            }
        }
    }

    WaitForSingleObject(this->m_process, INFINITE);
    DWORD exitCode = 1;
    GetExitCodeProcess(this->m_process, &exitCode);
    ::PostMessage(window, WM_TOOL_FINISHED, exitCode, 0);
}

LRESULT CToolRunDlg::OnOutput(WPARAM, LPARAM text) {
    std::string* output = reinterpret_cast<std::string*>(text);
    CString lines = Utf8ToCString(*output);
    lines.Remove(_T('\r'));
    lines.Replace(_T("\n"), _T("\r\n"));
    this->AppendLog(lines);
    delete output;
    return 0;
}

LRESULT CToolRunDlg::OnFinished(WPARAM exitCode, LPARAM) {
    this->CloseHandles();
    this->SetRunning(false);
    this->OnDone(this->m_cancelled, static_cast<DWORD>(exitCode));
    return 0;
}

void CToolRunDlg::OnCancel() {
    if (!this->m_process) {
        CDialog::OnCancel();
        return;
    }

    this->m_cancelled = true;
    TerminateProcess(this->m_process, 1);
}

void CToolRunDlg::AppendLog(const CString& text) {
    CEdit* log = static_cast<CEdit*>(this->GetDlgItem(this->m_log));
    const int end = log->GetWindowTextLength();
    log->SetSel(end, end);
    log->ReplaceSel(text);
}

void CToolRunDlg::SetRunning(bool running) {
    if (running) {
        this->GetDlgItem(IDCANCEL)->SetFocus();
    }

    this->OnRunning(running);
    this->SetDlgItemText(IDCANCEL, running ? _T("Cancel") : _T("Close"));
}

void CToolRunDlg::CloseHandles() {
    if (this->m_thread) {
        WaitForSingleObject(this->m_thread, INFINITE);
    }

    for (HANDLE* handle : { &this->m_thread, &this->m_process, &this->m_output }) {
        if (*handle) {
            CloseHandle(*handle);
            *handle = nullptr;
        }
    }
}
