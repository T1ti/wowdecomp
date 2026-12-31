#include "StdAfx.h"
#include "PathingGenerateDlg.h"
#include <shlobj.h>
#include <string>
#include "DatabaseDlgs.h"
#include "DbAccess.h"
#include "resource.h"
#include "Tools/DbObject/DbQuery.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WoW/Source/Object/GameObjectDef.h"

// See PathingGenerateDlg.h.

static const TCHAR s_tool[] = _T("MakePathing.exe");

static const struct {
    const TCHAR* name; // MakePathing's -v
    const TCHAR* text;
} s_versions[] = {
    { _T("3.3.5"), _T("3.3.5: WMO floors up to 53 degrees") },
    { _T("1.0"), _T("1.0: WMO floors up to 50 degrees") },
};

BEGIN_MESSAGE_MAP(CPathingGenerateDlg, CToolRunDlg)
    ON_CBN_SELCHANGE(IDC_GENERATE_VERSION, &CPathingGenerateDlg::OnVersionChanged)
END_MESSAGE_MAP()

CPathingGenerateDlg::CPathingGenerateDlg(int32_t mapId, const CString& map, int32_t tileX, int32_t tileY, CWnd* parent)
    : CToolRunDlg(IDD_PATHING_GENERATE, s_tool, IDC_GENERATE_LOG, parent), m_mapId(mapId), m_map(map), m_tileX(tileX), m_tileY(tileY) {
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
    text.Format(_T("The &tile under the camera (%d, %d) and those that its objects reach"), this->m_tileX, this->m_tileY);
    this->SetDlgItemText(IDC_GENERATE_TILE, text);
    this->CheckRadioButton(IDC_GENERATE_TILE, IDC_GENERATE_MAP, IDC_GENERATE_TILE);
    CComboBox* versions = static_cast<CComboBox*>(this->GetDlgItem(IDC_GENERATE_VERSION));

    for (const auto& version : s_versions) {
        versions->AddString(version.text);
    }

    versions->SetCurSel(0);
    this->m_settings.SubclassDlgItem(IDC_GENERATE_SETTINGS, this);
    this->m_settings.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_INFOTIP | LVS_EX_LABELTIP);
    this->m_settings.EnableGroupView(TRUE);
    CRect list;
    this->m_settings.GetClientRect(&list);
    const int width = list.Width() - GetSystemMetrics(SM_CXVSCROLL);
    this->m_settings.InsertColumn(0, _T("Setting"), LVCFMT_LEFT, width * 28 / 100);
    this->m_settings.InsertColumn(1, _T("Value"), LVCFMT_LEFT, width * 23 / 100);
    this->m_settings.InsertColumn(2, _T("What it is"), LVCFMT_LEFT, width * 49 / 100);
    this->FillSettings();
    return TRUE;
}

CString CPathingGenerateDlg::GetVersionArgument() {
    return CString(_T(" -v ")) + s_versions[static_cast<CComboBox*>(this->GetDlgItem(IDC_GENERATE_VERSION))->GetCurSel()].name;
}

// A line with a section's name, then its entries: a tab, the name, a tab, the value, a tab, what it is (PathConfig.h).
void CPathingGenerateDlg::FillSettings() {
    const CString text = this->GetToolOutput(_T("-c") + this->GetVersionArgument());
    this->m_settings.SetRedraw(FALSE);
    this->m_settings.DeleteAllItems();
    this->m_settings.RemoveAllGroups();
    int group = -1;
    int start = 0;

    for (CString line = text.Tokenize(_T("\r\n"), start); start != -1; line = text.Tokenize(_T("\r\n"), start)) {
        if (line[0] != _T('\t')) {
            CStringW header(line);
            LVGROUP entry = { sizeof(entry) };
            entry.mask = LVGF_HEADER | LVGF_GROUPID;
            entry.pszHeader = header.GetBuffer();
            entry.iGroupId = ++group;
            this->m_settings.InsertGroup(group, &entry);
            continue;
        }

        int item = -1;

        for (int column = 0; column < 3; column++) {
            CString field;
            AfxExtractSubString(field, line, column + 1, _T('\t'));

            if (column) {
                this->m_settings.SetItemText(item, column, field);
            } else {
                LVITEM entry = {};
                entry.mask = LVIF_TEXT | LVIF_GROUPID;
                entry.iItem = this->m_settings.GetItemCount();
                entry.pszText = field.GetBuffer();
                entry.iGroupId = group;
                item = this->m_settings.InsertItem(&entry);
                field.ReleaseBuffer();
            }
        }
    }

    this->m_settings.SetRedraw(TRUE);
}

void CPathingGenerateDlg::OnVersionChanged() {
    this->FillSettings();
}

// The game objects of destructible buildings: "spawn", the place, and what both kinds of line have; "template" for each
// kind of them, wherever it stands. Then the display ID of the intact model, the row, the entry and the phases.
static bool ReadBuildings(MySqlConnection& connection, int32_t mapId, std::string& text, size_t& spawns, std::string& error) {
    const DbTable* gameObject = WowEditDbGetTable(WOWEDITDATABASE_EMULATOR, "gameobject", error);
    const DbTable* gameObjectTemplate = gameObject ? WowEditDbGetTable(WOWEDITDATABASE_EMULATOR, "gameobject_template", error) : nullptr;

    if (!gameObjectTemplate) {
        return false;
    }

    const std::string row = "Data" + std::to_string(CGameObjectDef::GetPropNum(TYPE_DESTRUCTIBLE_BUILDING, CGameObjectDef::PROP_DESTRUCTIBLE_DATA));
    const std::string entry = gameObject->Qualify("id");
    DbQuery spawnQuery(*gameObject);

    for (const char* axis : { "position_x", "position_y", "position_z" }) {
        spawnQuery.AddColumn(DbReadExpression(*gameObject, gameObject->FindColumn(axis)));
    }

    spawnQuery.AddColumn(DbLookup(*gameObjectTemplate, "displayId", entry));
    spawnQuery.AddColumn(DbLookup(*gameObjectTemplate, row, entry));
    spawnQuery.AddColumn(entry);
    spawnQuery.AddColumn(gameObject->Qualify("phaseMask"));
    spawnQuery.AddCondition(DbEquals(gameObject->Qualify("map"), mapId));
    spawnQuery.AddCondition(DbEquals(DbLookup(*gameObjectTemplate, "type", entry), TYPE_DESTRUCTIBLE_BUILDING));
    spawnQuery.SetOrder(gameObject->Qualify("guid"), false);

    DbQuery templateQuery(*gameObjectTemplate);
    templateQuery.AddColumn(gameObjectTemplate->Qualify("displayId"));
    templateQuery.AddColumn(gameObjectTemplate->Qualify(row));
    templateQuery.AddColumn(gameObjectTemplate->Qualify("entry"));
    templateQuery.AddCondition(DbEquals(gameObjectTemplate->Qualify("type"), TYPE_DESTRUCTIBLE_BUILDING));
    templateQuery.SetOrder(gameObjectTemplate->Qualify("entry"), false);

    const struct {
        const char* name;
        const DbQuery& query;
    } queries[] = { { "spawn", spawnQuery }, { "template", templateQuery } };

    text.clear();

    for (const auto& kind : queries) {
        DbRows rows;

        if (!kind.query.Run(connection, rows, error)) {
            return false;
        }

        spawns = &kind == queries ? rows.GetNumRows() : spawns;

        for (size_t i = 0; i < rows.GetNumRows(); i++) {
            text += kind.name;

            for (size_t column = 0; column < rows.GetNumColumns(); column++) {
                text += std::string("\t") + rows.Get(i, column);
            }

            text += "\r\n";
        }
    }

    return true;
}

CString CPathingGenerateDlg::WriteBuildings(const CString& project) {
    std::string text;
    std::string error;
    size_t spawns = 0;

    if (!WowEditDbRun(WOWEDITDATABASE_EMULATOR, DBACCESS_READ, error,
            [&](MySqlConnection& connection, std::string& failure) { return ReadBuildings(connection, this->m_mapId, text, spawns, failure); })) {
        return _T("The server's destructible buildings could not be read, so those of the last time or the models' names are used: ") + Utf8ToCString(error) + _T("\r\n");
    }

    const CString folder = project + _T("World\\Maps\\") + this->m_map;
    const CString path = folder + _T("\\") + this->m_map + _T(".buildings");
    SHCreateDirectoryEx(nullptr, folder, nullptr);
    CFile file;

    if (!file.Open(path, CFile::modeCreate | CFile::modeWrite)) {
        return _T("Could not write ") + path + _T(".\r\n");
    }

    file.Write(text.data(), static_cast<UINT>(text.size()));
    CString line;
    line.Format(_T("Destructible buildings of the server on this map: %u.\r\n"), static_cast<uint32_t>(spawns));
    return line;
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

    arguments += this->GetVersionArgument();

    if (this->IsDlgButtonChecked(IDC_GENERATE_TILE)) {
        CString tile;
        tile.Format(_T(" -n -t %d_%d"), this->m_tileX, this->m_tileY);
        arguments += tile;
    }

    if (this->IsDlgButtonChecked(IDC_GENERATE_ALL)) {
        arguments += _T(" -f");
    }

    CWaitCursor wait;
    this->AppendLog(this->WriteBuildings(project));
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
