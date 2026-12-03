#include "StdAfx.h"
#include "ValidationDlg.h"
#include <algorithm>
#include "resource.h"
#include "DbAccess.h"
#include "DbEnums.h"
#include "DbTables.h"
#include "DatabaseDlgs.h"

// See ValidationDlg.h.

static std::string ToText(int64_t value) {
    char text[32];
    snprintf(text, sizeof(text), "%lld", value);
    return text;
}

CString WowEditRowName(int32_t database, const std::string& table, int64_t key) {
    CString name;
    name.Format(_T("%s %lld"), static_cast<LPCTSTR>(WowEditGetTableTitle(database, table)), key);
    return name;
}

static CString MissingProblem(int32_t database, const char* target, int64_t value) {
    CString problem;
    problem.Format(_T("Refers to %s %lld, which is not there."),
        static_cast<LPCTSTR>(WowEditGetTableTitle(database, target)), value);
    return problem;
}

static CString EnumProblem(const DbEnum& values, int64_t value) {
    CString problem;
    problem.Format(_T("%lld is not a %s value the client knows."), value, static_cast<LPCTSTR>(CString(values.name)));
    return problem;
}

bool WowEditValidateRows(MySqlConnection& connection, int32_t database, const DbTable& table,
    const std::vector<int64_t>& keys, std::vector<ValidationIssue>& issues, std::string& error) {
    if (table.GetKeyColumn() < 0 || keys.empty()) {
        return true;
    }

    const std::string key = table.Qualify(table.GetKeyColumn());
    static const size_t BATCH = 1000;
    static const char* const KEYS_TABLE = "`wowedit_validate_keys`";

    // The rows' keys: in a temporary table when many (a query per column, not one per column and thousand rows: a
    // whole Spell list, 50,000 rows, in seconds); else, or when the server will not make one, in batches.
    std::vector<std::string> filters;

    const bool temporary = keys.size() > BATCH
        && connection.Execute(std::string("CREATE TEMPORARY TABLE IF NOT EXISTS ") + KEYS_TABLE
            + " (`k` BIGINT NOT NULL PRIMARY KEY) ENGINE=MEMORY");

    if (temporary) {
        bool filled = connection.Execute(std::string("DELETE FROM ") + KEYS_TABLE);

        for (size_t start = 0; filled && start < keys.size(); start += BATCH) {
            std::string sql = std::string("INSERT IGNORE INTO ") + KEYS_TABLE + " VALUES ";

            for (size_t i = start; i < keys.size() && i < start + BATCH; i++) {
                sql += (i != start ? ",(" : "(") + ToText(keys[i]) + ")";
            }

            filled = connection.Execute(sql);
        }

        if (filled) {
            filters.push_back(std::string("IN (SELECT `k` FROM ") + KEYS_TABLE + ")");
        }
    }

    if (filters.empty()) {
        for (size_t start = 0; start < keys.size(); start += BATCH) {
            std::string filter = "IN (";

            for (size_t i = start; i < keys.size() && i < start + BATCH; i++) {
                filter += (i != start ? "," : "") + ToText(keys[i]);
            }

            filters.push_back(filter + ")");
        }
    }

    struct DropKeys {
        MySqlConnection& connection;
        bool made;
        ~DropKeys() {
            if (made) {
                this->connection.Execute(std::string("DROP TEMPORARY TABLE IF EXISTS ") + KEYS_TABLE);
            }
        }
    } dropKeys = { connection, temporary };

    for (size_t column = 0; column < table.GetNumColumns(); column++) {
        const std::string& name = table.GetColumn(column).name;
        const char* targetName = WowEditFindReference(database, table.GetName(), name);
        const DbEnum* values = WowEditFindEnum(database, table.GetName(), name);
        const DbTable* target = nullptr;

        if (targetName) {
            target = WowEditDbGetTable(database, targetName, error);

            if (!target || target->GetKeyColumn() < 0) {
                error.clear();
                continue;
            }
        } else if (!values) {
            continue;
        }

        const std::string value = table.Qualify(column);
        std::string condition;

        if (target) {
            condition = value + " > 0 AND NOT EXISTS (SELECT 1 FROM " + target->GetIdentifier() + " WHERE "
                + target->Qualify(target->GetKeyColumn()) + " = " + value + ")";
            DbReferenceCondition when;

            // Only the rows where the column refers (Spell's effectItemType_1 for create-item effects).
            if (WowEditFindReferenceCondition(database, table.GetName(), name, when)) {
                const int32_t whenColumn = table.FindColumn(when.column);

                if (whenColumn < 0 || !when.count) {
                    continue;
                }

                condition += " AND " + table.Qualify(whenColumn) + " IN (";

                for (int32_t i = 0; i < when.count; i++) {
                    condition += (i ? "," : "") + ToText(when.values[i]);
                }

                condition += ")";
            }
        } else {
            condition = value + " <> 0 AND " + value + " NOT IN (";

            for (int32_t i = 0; i < values->count; i++) {
                condition += (i ? "," : "") + ToText(values->values[i].value);
            }

            condition += values->count ? ")" : "0)";
        }

        for (const std::string& filter : filters) {
            const std::string sql = "SELECT " + key + ", " + value + " FROM " + table.GetIdentifier() + " WHERE " + key
                + " " + filter + " AND " + condition;
            MySqlResult result;

            if (!connection.Query(sql, result)) {
                error = table.GetName() + ": " + connection.GetError();
                return false;
            }

            while (result.Next()) {
                const int64_t row = _strtoi64(result.GetField(0) ? result.GetField(0) : "0", nullptr, 10);
                const int64_t found = _strtoi64(result.GetField(1) ? result.GetField(1) : "0", nullptr, 10);
                ValidationIssue issue;
                issue.severity = target ? VALIDATION_ERROR : VALIDATION_WARNING;
                issue.row = WowEditRowName(database, table.GetName(), row);
                issue.column = Utf8ToCString(name);
                issue.problem = target ? MissingProblem(database, targetName, found) : EnumProblem(*values, found);
                issue.key = row;
                issue.columnIndex = static_cast<int32_t>(column);
                issue.tag = 0;
                issues.push_back(issue);
            }
        }
    }

    // In row order, then column order.
    std::stable_sort(issues.begin(), issues.end(), [](const ValidationIssue& a, const ValidationIssue& b) {
        return a.key != b.key ? a.key < b.key : a.columnIndex < b.columnIndex;
    });
    return true;
}

bool WowEditValidateRecord(MySqlConnection& connection, int32_t database, const DbRecord& record,
    std::vector<ValidationIssue>& issues, std::string& error) {
    const DbTable& table = record.GetTable();

    for (size_t column = 0; column < table.GetNumColumns(); column++) {
        if (record.IsNull(column)) {
            continue;
        }

        const std::string& name = table.GetColumn(column).name;
        const int64_t value = _strtoi64(record.GetValue(column).c_str(), nullptr, 10);
        ValidationIssue issue;
        issue.row = WowEditRowName(database, table.GetName(), record.GetId());
        issue.column = Utf8ToCString(name);
        issue.key = record.GetId();
        issue.columnIndex = static_cast<int32_t>(column);
        issue.tag = 0;

        if (const char* targetName = WowEditFindReference(database, table.GetName(), name)) {
            if (!WowEditReferenceApplies(database, record, column)) {
                continue;
            }

            const DbTable* target = value > 0 ? WowEditDbGetTable(database, targetName, error) : nullptr;

            if (!target || target->GetKeyColumn() < 0) {
                error.clear();
                continue;
            }

            std::string count;

            if (!connection.QueryValue("SELECT COUNT(*) FROM " + target->GetIdentifier() + " WHERE "
                        + target->Qualify(target->GetKeyColumn()) + " = " + ToText(value),
                    count)) {
                error = connection.GetError();
                return false;
            }

            if (count == "0") {
                issue.severity = VALIDATION_ERROR;
                issue.problem = MissingProblem(database, targetName, value);
                issues.push_back(issue);
            }
        } else if (const DbEnum* values = WowEditFindEnum(database, table.GetName(), name)) {
            if (value && !DbEnumFind(*values, value)) {
                issue.severity = VALIDATION_WARNING;
                issue.problem = EnumProblem(*values, value);
                issues.push_back(issue);
            }
        }
    }

    return true;
}

// ---- The window

enum VALIDATIONCOLUMN {
    VALIDATIONCOLUMN_SEVERITY,
    VALIDATIONCOLUMN_ROW,
    VALIDATIONCOLUMN_COLUMN,
    VALIDATIONCOLUMN_PROBLEM,
};

// The windows open, one per tool.
static std::vector<CValidationDlg*> s_windows;

BEGIN_MESSAGE_MAP(CValidationDlg, CDialog)
    ON_WM_SIZE()
    ON_NOTIFY(NM_DBLCLK, IDC_VALIDATION_LIST, &CValidationDlg::OnActivateIssue)
    ON_NOTIFY(NM_RETURN, IDC_VALIDATION_LIST, &CValidationDlg::OnActivateIssue)
    ON_NOTIFY(LVN_KEYDOWN, IDC_VALIDATION_LIST, &CValidationDlg::OnListKeyDown)
    ON_NOTIFY(LVN_COLUMNCLICK, IDC_VALIDATION_LIST, &CValidationDlg::OnListColumnClick)
END_MESSAGE_MAP()

CValidationDlg::CValidationDlg() : CDialog(IDD_VALIDATION) {
}

void CValidationDlg::Show(CWnd* owner, const CString& what, std::vector<ValidationIssue>&& issues, size_t checked,
    Activate activate, const CString& note) {
    CValidationDlg* window = nullptr;

    for (CValidationDlg* open : s_windows) {
        if (open->m_owner == owner->GetSafeHwnd()) {
            window = open;
        }
    }

    if (!window) {
        window = new CValidationDlg();

        if (!window->Create(IDD_VALIDATION, owner)) {
            delete window;
            return;
        }

        window->m_owner = owner->GetSafeHwnd();
        s_windows.push_back(window);
        window->m_list.SubclassDlgItem(IDC_VALIDATION_LIST, window);
        window->m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        // Several selected, to copy them.
        window->m_list.ModifyStyle(LVS_SINGLESEL, 0);
        CRect unit(0, 0, 4, 8);
        window->MapDialogRect(&unit);
        auto width = [&](int units) {
            return MulDiv(units, unit.right, 4);
        };
        window->m_list.InsertColumn(VALIDATIONCOLUMN_SEVERITY, _T("Severity"), LVCFMT_LEFT, width(36));
        window->m_list.InsertColumn(VALIDATIONCOLUMN_ROW, _T("Row"), LVCFMT_LEFT, width(100));
        window->m_list.InsertColumn(VALIDATIONCOLUMN_COLUMN, _T("Column"), LVCFMT_LEFT, width(70));
        window->m_list.InsertColumn(VALIDATIONCOLUMN_PROBLEM, _T("Problem"), LVCFMT_LEFT, width(170));

        // Beside the tool: on its right, else on its left, else over it; on its screen.
        CRect ownerRect;
        owner->GetWindowRect(&ownerRect);
        CRect rect;
        window->GetWindowRect(&rect);
        MONITORINFO monitor = { sizeof(monitor) };
        GetMonitorInfo(MonitorFromWindow(owner->GetSafeHwnd(), MONITOR_DEFAULTTONEAREST), &monitor);
        const CRect work(monitor.rcWork);
        int x = ownerRect.right;

        if (x + rect.Width() > work.right) {
            x = ownerRect.left - rect.Width() >= work.left ? ownerRect.left - rect.Width() : work.right - rect.Width();
        }

        const int y = std::max<int>(work.top, std::min<int>(ownerRect.top, work.bottom - rect.Height()));
        window->SetWindowPos(nullptr, std::max<int>(x, work.left), y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    window->Fill(what, std::move(issues), checked, activate, note);
    window->ShowWindow(SW_SHOW);
    window->SetForegroundWindow();
}

void CValidationDlg::Fill(const CString& what, std::vector<ValidationIssue>&& issues, size_t checked,
    Activate activate, const CString& note) {
    this->m_issues = std::move(issues);
    this->m_activate = activate;
    this->SetWindowText(_T("Validation - ") + what);

    this->m_list.SetRedraw(FALSE);
    this->m_list.DeleteAllItems();

    for (size_t i = 0; i < this->m_issues.size(); i++) {
        const ValidationIssue& issue = this->m_issues[i];
        const int item = this->m_list.InsertItem(static_cast<int>(i),
            issue.severity == VALIDATION_ERROR ? _T("Error") : _T("Warning"));
        this->m_list.SetItemData(item, i);
        this->m_list.SetItemText(item, VALIDATIONCOLUMN_ROW, issue.row);
        this->m_list.SetItemText(item, VALIDATIONCOLUMN_COLUMN, issue.column);
        this->m_list.SetItemText(item, VALIDATIONCOLUMN_PROBLEM, issue.problem);
    }

    this->Sort();
    this->m_list.SetRedraw(TRUE);
    this->m_list.Invalidate();

    CString status;

    if (this->m_issues.empty()) {
        status.Format(checked == 1 ? _T("No problems found in 1 row.") : _T("No problems found in %u rows."),
            static_cast<uint32_t>(checked));
    } else {
        status.Format(_T("%u %s in %u %s checked; double-click one to show it."),
            static_cast<uint32_t>(this->m_issues.size()), this->m_issues.size() == 1 ? _T("problem") : _T("problems"),
            static_cast<uint32_t>(checked), checked == 1 ? _T("row") : _T("rows"));
    }

    if (!note.IsEmpty()) {
        status += _T(" ") + note;
    }

    this->SetDlgItemText(IDC_VALIDATION_STATUS, status);
}

void CValidationDlg::OnActivateIssue(NMHDR* header, LRESULT* result) {
    *result = 0;
    const int item = this->m_list.GetNextItem(-1, LVNI_FOCUSED);

    if (item >= 0 && this->m_activate && ::IsWindow(this->m_owner)) {
        // A copy: showing the row may validate again, refilling this.
        const ValidationIssue issue = this->m_issues[this->m_list.GetItemData(item)];
        this->m_activate(issue);
    }
}

void CValidationDlg::Sort() {
    this->m_list.SortItems(
        [](LPARAM a, LPARAM b, LPARAM data) -> int {
            const CValidationDlg* dialog = reinterpret_cast<CValidationDlg*>(data);
            const ValidationIssue& first = dialog->m_issues[a];
            const ValidationIssue& second = dialog->m_issues[b];
            int order = 0;

            switch (dialog->m_sortColumn) {
                case VALIDATIONCOLUMN_SEVERITY:
                    order = static_cast<int>(first.severity) - static_cast<int>(second.severity);
                    break;
                case VALIDATIONCOLUMN_ROW:
                    // The tool's kind of row (the Spawn Tool's spawn type), then the key.
                    order = first.tag != second.tag ? (first.tag < second.tag ? -1 : 1)
                        : first.key != second.key   ? (first.key < second.key ? -1 : 1)
                                                    : 0;
                    break;
                case VALIDATIONCOLUMN_COLUMN:
                    order = first.column.CompareNoCase(second.column);
                    break;
                case VALIDATIONCOLUMN_PROBLEM:
                    order = first.problem.CompareNoCase(second.problem);
                    break;
            }

            // Then as found.
            order = order ? order : (a < b ? -1 : a > b);
            return dialog->m_sortAscending ? order : -order;
        },
        reinterpret_cast<LPARAM>(this));

    CHeaderCtrl* header = this->m_list.GetHeaderCtrl();

    for (int i = 0; i < header->GetItemCount(); i++) {
        HDITEM item = { HDI_FORMAT };
        header->GetItem(i, &item);
        item.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);

        if (i == this->m_sortColumn) {
            item.fmt |= this->m_sortAscending ? HDF_SORTUP : HDF_SORTDOWN;
        }

        header->SetItem(i, &item);
    }
}

void CValidationDlg::OnListColumnClick(NMHDR* header, LRESULT* result) {
    *result = 0;
    const int column = reinterpret_cast<NMLISTVIEW*>(header)->iSubItem;
    this->m_sortAscending = column == this->m_sortColumn ? !this->m_sortAscending : true;
    this->m_sortColumn = column;
    this->Sort();
}

void CValidationDlg::OnListKeyDown(NMHDR* header, LRESULT* result) {
    *result = 0;
    const NMLVKEYDOWN* key = reinterpret_cast<const NMLVKEYDOWN*>(header);

    if (GetKeyState(VK_CONTROL) >= 0) {
        return;
    }

    if (key->wVKey == 'A') {
        this->m_list.SetItemState(-1, LVIS_SELECTED, LVIS_SELECTED);
        return;
    }

    if (key->wVKey != 'C') {
        return;
    }

    // The selected problems, in the list's order: severity, row, column, problem.
    std::string text;

    for (int item = this->m_list.GetNextItem(-1, LVNI_SELECTED); item >= 0;
         item = this->m_list.GetNextItem(item, LVNI_SELECTED)) {
        const ValidationIssue& issue = this->m_issues[this->m_list.GetItemData(item)];
        text += std::string(issue.severity == VALIDATION_ERROR ? "Error" : "Warning") + "\t"
            + CStringToUtf8(issue.row) + "\t" + CStringToUtf8(issue.column) + "\t" + CStringToUtf8(issue.problem)
            + "\r\n";
    }

    WowEditCopyText(this, text);
}

void CValidationDlg::OnSize(UINT type, int cx, int cy) {
    CDialog::OnSize(type, cx, cy);

    if (!this->m_list.GetSafeHwnd() || type == SIZE_MINIMIZED) {
        return;
    }

    CRect unit(0, 0, 6, 14);
    this->MapDialogRect(&unit);
    const int margin = unit.right;
    const int bottom = cy - margin - unit.bottom;
    CRect close;
    this->GetDlgItem(IDCANCEL)->GetWindowRect(&close);
    CRect status;
    this->GetDlgItem(IDC_VALIDATION_STATUS)->GetWindowRect(&status);
    this->m_list.SetWindowPos(nullptr, margin, margin, cx - 2 * margin, bottom - 2 * margin, SWP_NOZORDER | SWP_NOACTIVATE);
    this->GetDlgItem(IDCANCEL)->SetWindowPos(nullptr, cx - margin - close.Width(), bottom, close.Width(), close.Height(),
        SWP_NOZORDER | SWP_NOACTIVATE);
    this->GetDlgItem(IDC_VALIDATION_STATUS)->SetWindowPos(nullptr, margin, bottom + (unit.bottom - status.Height()) / 2,
        cx - 3 * margin - close.Width(), status.Height(), SWP_NOZORDER | SWP_NOACTIVATE);
}

void CValidationDlg::OnOK() {
}

void CValidationDlg::OnCancel() {
    this->DestroyWindow();
}

void CValidationDlg::PostNcDestroy() {
    CDialog::PostNcDestroy();
    s_windows.erase(std::remove(s_windows.begin(), s_windows.end(), this), s_windows.end());
    delete this;
}
