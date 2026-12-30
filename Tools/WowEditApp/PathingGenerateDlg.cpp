#include "StdAfx.h"
#include "PathingGenerateDlg.h"
#include "resource.h"
#include "WoW/Common/MapDefs.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See PathingGenerateDlg.h.

static const TCHAR s_tool[] = _T("MakePathing.exe");

static const struct {
    const TCHAR* name; // MakePathing's -v
    const TCHAR* text;
} s_versions[] = {
    { _T("3.3.5"), _T("3.3.5: WMO floors up to 53 degrees") },
    { _T("1.0"), _T("1.0: WMO floors up to 50 degrees") },
};

CPathingGenerateDlg::CPathingGenerateDlg(const CString& map, int32_t tileX, int32_t tileY, CWnd* parent)
    : CToolRunDlg(IDD_PATHING_GENERATE, s_tool, IDC_GENERATE_LOG, parent), m_map(map), m_tileX(tileX), m_tileY(tileY) {
}

bool CPathingGenerateDlg::IsAvailable() {
    return IsToolAvailable(s_tool);
}

BOOL CPathingGenerateDlg::OnInitDialog() {
    CToolRunDlg::OnInitDialog();
    char project[260];
    WowEditGetProjectPath(project, sizeof(project));
    CString folder;
    folder = CString(project) + _T("World\\Maps\\") + this->m_map;
    this->SetDlgItemText(IDC_GENERATE_FOLDER, folder);
    CString text;
    text.Format(_T("The &tile under the camera (%d, %d) and those around it"), this->m_tileX, this->m_tileY);
    this->SetDlgItemText(IDC_GENERATE_TILE, text);
    this->CheckRadioButton(IDC_GENERATE_TILE, IDC_GENERATE_MAP, IDC_GENERATE_TILE);
    CComboBox* versions = static_cast<CComboBox*>(this->GetDlgItem(IDC_GENERATE_VERSION));

    for (const auto& version : s_versions) {
        versions->AddString(version.text);
    }

    versions->SetCurSel(0);
    return TRUE;
}

// Generate
void CPathingGenerateDlg::OnOK() {
    if (this->IsRunning()) {
        return;
    }

    char project[260];
    char data[260];
    WowEditGetProjectPath(project, sizeof(project));
    WowEditGetClientDataPath(data, sizeof(data));
    CString game(data);
    game.TrimRight(_T("\\/"));
    game = game.Left(game.ReverseFind(_T('\\')));
    CString arguments = _T("\"") + this->m_map + _T("\" -g ") + FolderArgument(game) + _T(" -o ") + FolderArgument(CString(project));

    arguments += CString(_T(" -v ")) + s_versions[static_cast<CComboBox*>(this->GetDlgItem(IDC_GENERATE_VERSION))->GetCurSel()].name;

    if (this->IsDlgButtonChecked(IDC_GENERATE_TILE)) {
        const auto limit = [](int32_t tile) { return tile < 0 ? 0 : tile < MAP_AREAS_PER_AXIS ? tile : MAP_AREAS_PER_AXIS - 1; };
        CString tiles;
        tiles.Format(_T(" -t %d_%d-%d_%d"), limit(this->m_tileX - 1), limit(this->m_tileY - 1), limit(this->m_tileX + 1), limit(this->m_tileY + 1));
        arguments += tiles;
    }

    if (this->IsDlgButtonChecked(IDC_GENERATE_ALL)) {
        arguments += _T(" -f");
    }

    this->m_hasRun = true;
    this->Run(arguments, _T("Making the pathing files of ") + this->m_map + _T("...\r\n"));
}

void CPathingGenerateDlg::OnDone(bool cancelled, DWORD exitCode) {
    this->AppendLog(cancelled ? _T("Cancelled. The tiles made so far stay, and the next run goes on from there.\r\n")
                              : exitCode ? _T("Some tiles were not made; the lines above say why.\r\n") : _T("Done.\r\n"));
}

void CPathingGenerateDlg::OnRunning(bool running) {
    static const int s_controls[] = { IDC_GENERATE_TILE, IDC_GENERATE_MAP, IDC_GENERATE_ALL, IDC_GENERATE_VERSION, IDOK };

    for (int control : s_controls) {
        this->GetDlgItem(control)->EnableWindow(!running);
    }
}
