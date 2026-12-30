#include "StdAfx.h"
#include "PatchDlg.h"
#include <afxdlgs.h>
#include "resource.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See PatchDlg.h.

BEGIN_MESSAGE_MAP(CPatchDlg, CToolRunDlg)
    ON_BN_CLICKED(IDC_PATCH_ARCHIVE_BROWSE, &CPatchDlg::OnBrowseArchive)
    ON_BN_CLICKED(IDC_PATCH_KEYS_BROWSE, &CPatchDlg::OnBrowseKeys)
END_MESSAGE_MAP()

static const TCHAR s_tool[] = _T("MakePatch.exe");

CPatchDlg::CPatchDlg(CWnd* parent) : CToolRunDlg(IDD_PATCH, s_tool, IDC_PATCH_LOG, parent) {
}

bool CPatchDlg::IsAvailable() {
    return IsToolAvailable(s_tool);
}

BOOL CPatchDlg::OnInitDialog() {
    CToolRunDlg::OnInitDialog();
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
    if (this->IsRunning()) {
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
    CString arguments = FolderArgument(CString(project)) + _T(" \"") + this->m_archive + _T("\" -g ") + FolderArgument(CString(data));

    if (!keys.IsEmpty()) {
        arguments += _T(" -k ") + FolderArgument(keys);
    }

    this->Run(arguments, _T("Making ") + this->m_archive + _T("...\r\n"));
}

void CPatchDlg::OnDone(bool cancelled, DWORD exitCode) {
    if (cancelled) {
        DeleteFile(this->m_archive + _T(".tmp"));
        this->AppendLog(_T("Cancelled. An archive that was there is unchanged.\r\n"));
    } else if (exitCode) {
        this->AppendLog(_T("The patch was not made. An archive that was there is unchanged. One that the game or the editor has open cannot be replaced: export it elsewhere, then copy it with them closed.\r\n"));
    } else {
        this->AppendLog(_T("Done. The game reads it from its Data folder at the next start.\r\n"));
    }
}

void CPatchDlg::OnRunning(bool running) {
    static const int s_controls[] = { IDC_PATCH_ARCHIVE, IDC_PATCH_ARCHIVE_BROWSE, IDC_PATCH_KEYS, IDC_PATCH_KEYS_BROWSE, IDOK };

    for (int control : s_controls) {
        this->GetDlgItem(control)->EnableWindow(!running);
    }
}
