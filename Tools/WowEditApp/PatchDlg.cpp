#include "StdAfx.h"
#include "PatchDlg.h"
#include <afxdlgs.h>
#include "DatabaseDlgs.h"
#include "resource.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See PatchDlg.h.

static const UINT WM_PATCH_OUTPUT = WM_APP + 45;
static const UINT WM_PATCH_FINISHED = WM_APP + 46;

BEGIN_MESSAGE_MAP(CPatchDlg, CDialog)
    ON_BN_CLICKED(IDC_PATCH_ARCHIVE_BROWSE, &CPatchDlg::OnBrowseArchive)
    ON_BN_CLICKED(IDC_PATCH_KEYS_BROWSE, &CPatchDlg::OnBrowseKeys)
    ON_MESSAGE(WM_PATCH_OUTPUT, &CPatchDlg::OnOutput)
    ON_MESSAGE(WM_PATCH_FINISHED, &CPatchDlg::OnFinished)
END_MESSAGE_MAP()

CPatchDlg::CPatchDlg(CWnd* parent) : CDialog(IDD_PATCH, parent) {
}

CPatchDlg::~CPatchDlg() {
    this->CloseHandles();
}

CString CPatchDlg::GetToolPath() {
    return CString(WowEditGetSettings().m_exePath) + _T("MakePatch.exe");
}

bool CPatchDlg::IsAvailable() {
    return GetFileAttributes(GetToolPath()) != INVALID_FILE_ATTRIBUTES;
}

// A folder without its trailing backslash, which would escape the quote after it on a command line.
static CString FolderArgument(CString folder) {
    folder.TrimRight(_T("\\/"));

    // The root of a drive needs it.
    if (folder.Right(1) == _T(":")) {
        folder += _T("\\.");
    }

    return _T("\"") + folder + _T("\"");
}

BOOL CPatchDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    char archive[260];
    char keys[260];
    char project[260];
    WowEditGetPatchSettings(archive, sizeof(archive), keys, sizeof(keys));
    WowEditGetProjectPath(project, sizeof(project));
    CString path(archive);

    // Next to the project's folder: not in it, nor in the game's.
    if (path.IsEmpty()) {
        path = project;
        path.TrimRight(_T("\\/"));
        path = path.Left(path.ReverseFind(_T('\\')) + 1) + _T("patch-4.MPQ");
    }

    this->SetDlgItemText(IDC_PATCH_PROJECT, CString(project));
    this->SetDlgItemText(IDC_PATCH_ARCHIVE, path);
    this->SetDlgItemText(IDC_PATCH_KEYS, CString(keys));
    this->AppendLog(this->m_notes);
    return TRUE;
}

void CPatchDlg::OnBrowseArchive() {
    CString archive;
    this->GetDlgItemText(IDC_PATCH_ARCHIVE, archive);
    CFileDialog picker(FALSE, _T("MPQ"), archive, OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR, _T("Archives (*.MPQ)|*.MPQ||"), this);

    if (picker.DoModal() == IDOK) {
        this->SetDlgItemText(IDC_PATCH_ARCHIVE, picker.GetPathName());
    }
}

void CPatchDlg::OnBrowseKeys() {
    CFolderPickerDialog picker(nullptr, OFN_NOCHANGEDIR, this);

    if (picker.DoModal() == IDOK) {
        this->SetDlgItemText(IDC_PATCH_KEYS, picker.GetPathName());
    }
}

// Export
void CPatchDlg::OnOK() {
    if (this->m_process) {
        return;
    }

    CString keys;
    this->GetDlgItemText(IDC_PATCH_ARCHIVE, this->m_archive);
    this->GetDlgItemText(IDC_PATCH_KEYS, keys);
    this->m_archive.Trim();
    keys.Trim();

    // An absolute path: a relative one would go by the working directory, which is the game's.
    if (PathIsRelative(this->m_archive) || this->m_archive.FindOneOf(_T("\"*?<>|")) >= 0 || !this->m_archive.CompareNoCase(PathFindExtension(this->m_archive))
        || CString(PathFindExtension(this->m_archive)).CompareNoCase(_T(".MPQ"))) {
        AfxMessageBox(_T("Give the archive's whole path, ending in .MPQ."), MB_OK | MB_ICONEXCLAMATION);
        return;
    }

    if (keys.FindOneOf(_T("\"*?<>|")) >= 0) {
        AfxMessageBox(_T("The signing keys' folder is not a path."), MB_OK | MB_ICONEXCLAMATION);
        return;
    }

    if (GetFileAttributes(this->m_archive) != INVALID_FILE_ATTRIBUTES
        && AfxMessageBox(this->m_archive + _T(" is there already. Replace it?"), MB_YESNO | MB_ICONQUESTION) != IDYES) {
        return;
    }

    WowEditSetPatchSettings(CStringA(this->m_archive), CStringA(keys));
    char project[260];
    char data[260];
    WowEditGetProjectPath(project, sizeof(project));
    WowEditGetClientDataPath(data, sizeof(data));
    CString command = _T("\"") + GetToolPath() + _T("\" ") + FolderArgument(CString(project)) + _T(" \"") + this->m_archive + _T("\" -g ") + FolderArgument(CString(data));

    if (!keys.IsEmpty()) {
        command += _T(" -k ") + FolderArgument(keys);
    }

    SECURITY_ATTRIBUTES inherited = { sizeof(inherited), nullptr, TRUE };
    HANDLE write = nullptr;

    if (!CreatePipe(&this->m_output, &write, &inherited, 0)) {
        this->AppendLog(_T("Could not start MakePatch.exe.\r\n"));
        return;
    }

    SetHandleInformation(this->m_output, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFO startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = write;
    startup.hStdError = write;
    PROCESS_INFORMATION process = {};
    const BOOL started = CreateProcess(nullptr, command.GetBuffer(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);
    command.ReleaseBuffer();
    CloseHandle(write);

    if (started) {
        CloseHandle(process.hThread);
        this->m_process = process.hProcess;
        this->m_cancelled = false;
        this->m_thread = CreateThread(nullptr, 0, Work, this, 0, nullptr);
    }

    if (!this->m_thread) {
        if (this->m_process) {
            TerminateProcess(this->m_process, 1);
        }

        this->CloseHandles();
        this->AppendLog(_T("Could not start MakePatch.exe.\r\n"));
        return;
    }

    this->AppendLog(_T("Making ") + this->m_archive + _T("...\r\n"));
    this->SetRunning(true);
}

DWORD WINAPI CPatchDlg::Work(void* param) {
    static_cast<CPatchDlg*>(param)->Read();
    return 0;
}

// The worker: MakePatch's output, a line at a time, until it is done.
void CPatchDlg::Read() {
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

            if (!::PostMessage(window, WM_PATCH_OUTPUT, 0, reinterpret_cast<LPARAM>(text))) {
                delete text;
            }
        }
    }

    WaitForSingleObject(this->m_process, INFINITE);
    DWORD exitCode = 1;
    GetExitCodeProcess(this->m_process, &exitCode);
    ::PostMessage(window, WM_PATCH_FINISHED, exitCode, 0);
}

LRESULT CPatchDlg::OnOutput(WPARAM, LPARAM text) {
    std::string* output = reinterpret_cast<std::string*>(text);
    CString lines = Utf8ToCString(*output);
    lines.Remove(_T('\r'));
    lines.Replace(_T("\n"), _T("\r\n"));
    this->AppendLog(lines);
    delete output;
    return 0;
}

LRESULT CPatchDlg::OnFinished(WPARAM exitCode, LPARAM) {
    this->CloseHandles();
    this->SetRunning(false);

    if (this->m_cancelled) {
        DeleteFile(this->m_archive + _T(".tmp"));
        this->AppendLog(_T("Cancelled. An archive that was there is unchanged.\r\n"));
    } else if (exitCode) {
        this->AppendLog(_T("The patch was not made. An archive that was there is unchanged. One that the game or the editor has open cannot be replaced: export it elsewhere, then copy it with them closed.\r\n"));
    } else {
        this->AppendLog(_T("Done. The game reads it from its Data folder at the next start.\r\n"));
    }

    return 0;
}

// Stops the export while there is one, and closes the window otherwise.
void CPatchDlg::OnCancel() {
    if (!this->m_process) {
        CDialog::OnCancel();
        return;
    }

    this->m_cancelled = true;
    TerminateProcess(this->m_process, 1);
}

void CPatchDlg::AppendLog(const CString& text) {
    CEdit* log = static_cast<CEdit*>(this->GetDlgItem(IDC_PATCH_LOG));
    const int end = log->GetWindowTextLength();
    log->SetSel(end, end);
    log->ReplaceSel(text);
}

void CPatchDlg::SetRunning(bool running) {
    static const int s_controls[] = { IDC_PATCH_ARCHIVE, IDC_PATCH_ARCHIVE_BROWSE, IDC_PATCH_KEYS, IDC_PATCH_KEYS_BROWSE, IDOK };

    if (running) {
        this->GetDlgItem(IDCANCEL)->SetFocus();
    }

    for (int control : s_controls) {
        this->GetDlgItem(control)->EnableWindow(!running);
    }

    this->SetDlgItemText(IDCANCEL, running ? _T("Cancel") : _T("Close"));
}

void CPatchDlg::CloseHandles() {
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
