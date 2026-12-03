#include "StdAfx.h"
#include "DbRecordDlg.h"
#include "resource.h"
#include "DbAccess.h"
#include "ChangeLog.h"
#include "DbEnums.h"
#include "HistoryDlg.h"
#include "ValidationDlg.h"
#include "DbTables.h"
#include "DatabaseDlgs.h"

// See DbRecordDlg.h.

#pragma comment(lib, "comctl32.lib")

// An unsaved field's colour, the blue of Blizzard's editors.
static const COLORREF UNSAVED_COLOR = RGB(200, 225, 255);

enum RECORDFIELDCOLUMN {
    RECORDFIELDCOLUMN_NAME = 0,
    RECORDFIELDCOLUMN_VALUE = 1,
    RECORDFIELDCOLUMN_REFERENCE = 2,
};

static std::string ToText(int64_t value) {
    char text[32];
    snprintf(text, sizeof(text), "%lld", value);
    return text;
}

static std::string Replace(std::string text, const char* from, const char* to) {
    const size_t fromLength = strlen(from);
    const size_t toLength = strlen(to);

    for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + toLength)) {
        text.replace(at, fromLength, to);
    }

    return text;
}

BEGIN_MESSAGE_MAP(CDbRecordDlg, CDialog)
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_RECORD_FIELDS, &CDbRecordDlg::OnFieldChanged)
    ON_BN_CLICKED(IDC_RECORD_PICK, &CDbRecordDlg::OnPick)
    ON_BN_CLICKED(IDC_RECORD_SAVE, &CDbRecordDlg::OnSave)
    ON_BN_CLICKED(IDC_RECORD_REVERT, &CDbRecordDlg::OnRevert)
    ON_BN_CLICKED(IDC_RECORD_HISTORY, &CDbRecordDlg::OnHistory)
    ON_BN_CLICKED(IDC_RECORD_VALIDATE, &CDbRecordDlg::OnValidate)
    ON_NOTIFY(NM_CUSTOMDRAW, IDC_RECORD_FIELDS, &CDbRecordDlg::OnCustomDrawFields)
END_MESSAGE_MAP()

CDbRecordDlg::CDbRecordDlg(CWnd* parent, int32_t database, DbRecord& record, bool isNew)
    : CDialog(IDD_DB_RECORD, parent), m_database(database), m_record(record), m_isNew(isNew) {
}

// "Spell 133: Fireball (Rank 1)", "New Spell 80001".
CString CDbRecordDlg::GetCaption(const std::string& name) const {
    const CString title = WowEditGetTableTitle(this->m_database, this->m_record.GetTable().GetName());
    CString caption;
    caption.Format(_T("%s%s %lld"), this->m_isNew ? _T("New ") : _T(""), static_cast<LPCTSTR>(title),
        this->m_record.GetId());

    if (!name.empty()) {
        caption += _T(": ") + Utf8ToCString(name);
    }

    return caption;
}

// The template's edit box again as a Unicode window, in its place.
void CDbRecordDlg::CreateValueEdit() {
    CWnd* old = this->GetDlgItem(IDC_RECORD_VALUE);
    CRect rect;
    old->GetWindowRect(&rect);
    this->ScreenToClient(&rect);
    const DWORD style = old->GetStyle();
    const DWORD exStyle = old->GetExStyle();
    old->DestroyWindow();

    this->m_value = CreateWindowExW(exStyle, L"EDIT", L"", style, rect.left, rect.top, rect.Width(), rect.Height(),
        this->GetSafeHwnd(), reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_RECORD_VALUE)), AfxGetInstanceHandle(),
        nullptr);
    ::SendMessage(this->m_value, WM_SETFONT, reinterpret_cast<WPARAM>(this->GetFont()->GetSafeHandle()), FALSE);
    // In the tab order after the fields.
    ::SetWindowPos(this->m_value, this->m_fields.GetSafeHwnd(), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

BOOL CDbRecordDlg::OnInitDialog() {
    CDialog::OnInitDialog();

    const DbTable& table = this->m_record.GetTable();
    this->m_fields.SubclassDlgItem(IDC_RECORD_FIELDS, this);
    this->m_fields.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

    CRect unit(0, 0, 4, 8);
    this->MapDialogRect(&unit);
    this->m_fields.InsertColumn(RECORDFIELDCOLUMN_NAME, _T("Column"), LVCFMT_LEFT, MulDiv(110, unit.right, 4));
    this->m_fields.InsertColumn(RECORDFIELDCOLUMN_VALUE, _T("Value"), LVCFMT_LEFT, MulDiv(100, unit.right, 4));
    this->m_fields.InsertColumn(RECORDFIELDCOLUMN_REFERENCE, _T("Refers To"), LVCFMT_LEFT, MulDiv(90, unit.right, 4));
    this->CreateValueEdit();

    const int count = static_cast<int>(table.GetNumColumns());
    this->m_targets.assign(count, nullptr);
    this->m_enums.assign(count, nullptr);
    this->m_references.assign(count, CString());

    for (int i = 0; i < count; i++) {
        this->m_targets[i] = WowEditFindReference(this->m_database, table.GetName(), table.GetColumn(i).name);
        this->m_enums[i] = WowEditFindEnum(this->m_database, table.GetName(), table.GetColumn(i).name);
        this->m_fields.InsertItem(i, _T(""));
    }

    // The referenced rows' names, and the row's own for the caption.
    std::string name;
    std::string error;
    WowEditDbRun(this->m_database, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
        const std::string display = WowEditGetDisplay(table);

        if (!display.empty() && !this->m_isNew) {
            connection.QueryValue("SELECT " + display + " FROM " + table.GetIdentifier() + " WHERE "
                    + table.Qualify(table.GetKeyColumn()) + " = " + ToText(this->m_record.GetId()),
                name);
        }

        return this->LookUpReferences(connection, 0, count - 1, failure);
    });

    for (int i = 0; i < count; i++) {
        this->UpdateRow(i);
    }

    this->m_name = name;
    this->SetWindowText(this->GetCaption(name));
    // A new row has no log yet.
    this->GetDlgItem(IDC_RECORD_HISTORY)->EnableWindow(!this->m_isNew);

    // The layout it grows from.
    CRect client;
    this->GetClientRect(&client);
    this->m_initialClient = client.Size();
    CRect window;
    this->GetWindowRect(&window);
    this->m_minimumSize = CSize(window.Width() * 2 / 3, window.Height() * 2 / 3);

    for (CWnd* child = this->GetWindow(GW_CHILD); child; child = child->GetWindow(GW_HWNDNEXT)) {
        Child entry;
        entry.window = child->GetSafeHwnd();
        child->GetWindowRect(&entry.rect);
        this->ScreenToClient(&entry.rect);
        this->m_children.push_back(entry);
    }

    // The first field after the key.
    const int first = count > 1 ? (table.GetKeyColumn() == 0 ? 1 : 0) : 0;
    this->m_fields.SetItemState(first, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    this->ShowField(first);
    return TRUE;
}

bool CDbRecordDlg::LookUpReferences(MySqlConnection& connection, int first, int last, std::string& error) {
    for (int i = first; i <= last; i++) {
        this->m_references[i].Empty();

        // An enumerated value: its name.
        if (this->m_enums[i] && !this->m_record.IsNull(i)) {
            this->m_references[i] = DbEnumText(*this->m_enums[i], _strtoi64(this->m_record.GetValue(i).c_str(), nullptr, 10));
            continue;
        }

        if (!this->m_targets[i] || this->m_record.IsNull(i)
            || !WowEditReferenceApplies(this->m_database, this->m_record, i)) {
            continue;
        }

        // 0 (or -1, as equippedItemClass has it) refers to nothing.
        const int64_t id = _strtoi64(this->m_record.GetValue(i).c_str(), nullptr, 10);

        if (id <= 0) {
            continue;
        }

        std::string failure;
        const DbTable* target = WowEditDbGetTable(this->m_database, this->m_targets[i], failure);
        const CString title = WowEditGetTableTitle(this->m_database, this->m_targets[i]);

        if (!target || target->GetKeyColumn() < 0) {
            this->m_references[i] = title + _T(": ?");
            continue;
        }

        const std::string display = WowEditGetDisplay(*target);
        std::string value;
        const std::string sql = "SELECT " + (display.empty() ? std::string("''") : display) + " FROM "
            + target->GetIdentifier() + " WHERE " + target->Qualify(target->GetKeyColumn()) + " = " + ToText(id);
        MySqlResult result;

        if (!connection.Query(sql, result)) {
            error = connection.GetError();
            return false;
        }

        // A row with nothing naming it shows as its table and ID.
        if (result.Next()) {
            const char* field = result.GetField(0);
            this->m_references[i] = display.empty() ? title + _T(" ") + Utf8ToCString(ToText(id))
                                                    : title + _T(": ") + Utf8ToCString(field ? field : "");
        } else {
            this->m_references[i] = title + _T(": missing");
        }

        result.Free();
    }

    return true;
}

void CDbRecordDlg::LookUpReference(int column) {
    // The column, and those it says whether they refer (effect_1: effectItemType_1).
    const DbTable& table = this->m_record.GetTable();
    std::vector<int> columns(1, column);

    for (int i = 0; i < static_cast<int>(table.GetNumColumns()); i++) {
        DbReferenceCondition condition;

        if (i != column
            && WowEditFindReferenceCondition(this->m_database, table.GetName(), table.GetColumn(i).name, condition)
            && table.FindColumn(condition.column) == column) {
            columns.push_back(i);
        }
    }

    std::string error;
    WowEditDbRun(this->m_database, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
        for (int i : columns) {
            if (!this->LookUpReferences(connection, i, i, failure)) {
                return false;
            }
        }

        return true;
    });

    for (int i : columns) {
        this->UpdateRow(i);
    }
}

void CDbRecordDlg::UpdateRow(int column) {
    const DbColumn& info = this->m_record.GetTable().GetColumn(column);
    const CString name = Utf8ToCString(info.name);
    CString value = this->m_record.IsNull(column) ? CString(_T("NULL")) : Utf8ToCString(this->m_record.GetValue(column));
    value.Replace(_T("\r"), _T(""));
    value.Replace(_T("\n"), _T(" | "));
    this->m_fields.SetItemText(column, RECORDFIELDCOLUMN_NAME, name);
    this->m_fields.SetItemText(column, RECORDFIELDCOLUMN_VALUE, value);
    this->m_fields.SetItemText(column, RECORDFIELDCOLUMN_REFERENCE, this->m_references[column]);
}

void CDbRecordDlg::ShowField(int column) {
    this->m_current = column;

    if (column < 0) {
        return;
    }

    const DbColumn& info = this->m_record.GetTable().GetColumn(column);
    CString label;
    label.Format(_T("%s (%s%s%s):"), static_cast<LPCTSTR>(Utf8ToCString(info.name)),
        static_cast<LPCTSTR>(Utf8ToCString(info.sqlType)), info.key ? _T(", key") : _T(""),
        this->m_targets[column] ? static_cast<LPCTSTR>(_T(", refers to ") + Utf8ToCString(this->m_targets[column]))
                                : _T(""));
    this->SetDlgItemText(IDC_RECORD_FIELD_LABEL, label);

    // The edit box breaks lines with \r\n; text with \n alone gets it back on the way out.
    const std::string& value = this->m_record.GetValue(column);
    this->m_currentLf = value.find('\n') != std::string::npos && value.find('\r') == std::string::npos;
    SetWindowTextUtf8(this->m_value, this->m_currentLf ? Replace(value, "\n", "\r\n") : value);

    // The key is never edited: a new row's comes from the list (the next free ID, or Copy's).
    ::SendMessage(this->m_value, EM_SETREADONLY, info.key, 0);
    this->GetDlgItem(IDC_RECORD_PICK)->EnableWindow(this->m_targets[column] != nullptr && !info.key);
    this->SetDlgItemText(IDC_RECORD_REFERENCE, this->m_references[column]);
    this->UpdateRevert();
}

void CDbRecordDlg::UpdateRevert() {
    this->GetDlgItem(IDC_RECORD_REVERT)->EnableWindow(this->m_current >= 0 && this->m_record.IsModified(this->m_current));
}

// Revert: the field back to its saved value.
void CDbRecordDlg::OnRevert() {
    const int column = this->m_current;

    if (column < 0) {
        return;
    }

    this->m_record.Revert(column);
    this->ShowField(column);

    if (this->m_targets[column] || this->m_enums[column]) {
        this->LookUpReference(column);
        this->SetDlgItemText(IDC_RECORD_REFERENCE, this->m_references[column]);
    } else {
        this->UpdateRow(column);
    }
}

void CDbRecordDlg::OnCustomDrawFields(NMHDR* header, LRESULT* result) {
    NMLVCUSTOMDRAW* draw = reinterpret_cast<NMLVCUSTOMDRAW*>(header);
    *result = CDRF_DODEFAULT;

    if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) {
        *result = CDRF_NOTIFYITEMDRAW;
    } else if (draw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
        const size_t column = static_cast<size_t>(draw->nmcd.dwItemSpec);

        if (column < this->m_record.GetTable().GetNumColumns() && this->m_record.IsModified(column)) {
            draw->clrTextBk = UNSAVED_COLOR;
        }
    }
}

bool CDbRecordDlg::CommitValue() {
    if (this->m_current < 0) {
        return true;
    }

    std::string text = GetWindowTextUtf8(this->m_value);

    if (this->m_currentLf) {
        text = Replace(text, "\r\n", "\n");
    }

    const int column = this->m_current;

    // Unchanged: nothing to check (a NULL stays NULL). The key is read-only.
    if (text == this->m_record.GetValue(column) || this->m_record.GetTable().GetColumn(column).key) {
        return true;
    }

    std::string error;

    if (!this->m_record.SetValue(column, text, error)) {
        WowEditDbReport(this, _T("The value does not fit the column:"), error);
        return false;
    }

    if (this->m_targets[column] || this->m_enums[column]) {
        this->LookUpReference(column);
        this->SetDlgItemText(IDC_RECORD_REFERENCE, this->m_references[column]);
    }

    this->UpdateRow(column);
    this->UpdateRevert();
    return true;
}

void CDbRecordDlg::OnFieldChanged(NMHDR* header, LRESULT* result) {
    const NMLISTVIEW* view = reinterpret_cast<NMLISTVIEW*>(header);
    *result = 0;

    if (this->m_reselecting || !(view->uChanged & LVIF_STATE) || !(view->uNewState & LVIS_SELECTED)
        || view->iItem == this->m_current) {
        return;
    }

    // A value that does not fit keeps its field selected.
    if (!this->CommitValue()) {
        this->m_reselecting = true;
        this->m_fields.SetItemState(this->m_current, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        this->m_fields.EnsureVisible(this->m_current, FALSE);
        this->m_reselecting = false;
        ::SetFocus(this->m_value);
        return;
    }

    this->ShowField(view->iItem);
}

void CDbRecordDlg::OnPick() {
    const int column = this->m_current;

    if (column < 0 || !this->m_targets[column] || !this->CommitValue()) {
        return;
    }

    const DbTable& table = this->m_record.GetTable();
    CString selectingFor;
    selectingFor.Format(_T("%s %lld: %s"),
        static_cast<LPCTSTR>(WowEditGetTableTitle(this->m_database, table.GetName())), this->m_record.GetId(),
        static_cast<LPCTSTR>(Utf8ToCString(table.GetColumn(column).name)));
    int64_t id = _strtoi64(this->m_record.GetValue(column).c_str(), nullptr, 10);

    if (!WowEditPickRecord(this, this->m_database, this->m_targets[column], selectingFor, id)) {
        return;
    }

    std::string error;

    if (!this->m_record.SetValue(column, ToText(id), error)) {
        WowEditDbReport(this, _T("The value does not fit the column:"), error);
        return;
    }

    this->ShowField(column);
    this->LookUpReference(column);
    this->SetDlgItemText(IDC_RECORD_REFERENCE, this->m_references[column]);
}

// The changed columns, or the whole row when it is new; then the change log.
bool CDbRecordDlg::Save() {
    if (!this->CommitValue()) {
        return false;
    }

    // Nothing to write.
    if (!this->m_isNew && !this->m_record.IsModified()) {
        return true;
    }

    const CString title = WowEditGetTableTitle(this->m_database, this->m_record.GetTable().GetName());
    CWowEditChange change(CStringToUtf8(title) + (this->m_isNew ? ": Add" : ": Save"));

    if (!this->m_isNew) {
        change.AddUpdate(this->m_database, this->m_record);
    }

    std::string error;
    const bool saved = WowEditDbRun(this->m_database, DBACCESS_WRITE, error,
        [&](MySqlConnection& connection, std::string& failure) {
            return this->m_isNew ? this->m_record.Insert(connection, failure)
                                 : this->m_record.Update(connection, failure);
        });

    if (!saved) {
        WowEditDbReport(this, _T("The row could not be saved:"), error);
        return false;
    }

    if (this->m_isNew) {
        change.AddInsert(this->m_database, this->m_record);
    }

    change.Write(this);
    this->m_isNew = false;
    this->m_savedOnce = true;
    this->SetWindowText(this->GetCaption(this->m_name));
    this->GetDlgItem(IDC_RECORD_HISTORY)->EnableWindow(TRUE);
    this->m_fields.Invalidate();
    this->UpdateRevert();
    return true;
}

void CDbRecordDlg::OnSave() {
    this->Save();
}

// Save and Close (Enter).
void CDbRecordDlg::OnOK() {
    if (this->Save()) {
        CDialog::OnOK();
    }
}

bool CDbRecordDlg::IsEditing() const {
    std::string text = GetWindowTextUtf8(this->m_value);

    if (this->m_currentLf) {
        text = Replace(text, "\r\n", "\n");
    }

    return this->m_current >= 0 && text != this->m_record.GetValue(this->m_current);
}

// Close, Escape or the close box: with unsaved changes, Blizzard's question.
void CDbRecordDlg::OnCancel() {
    if (this->m_isNew || this->m_record.IsModified() || this->IsEditing()) {
        static const int SAVE = 100;
        static const int DISCARD = 101;
        const TASKDIALOG_BUTTON buttons[] = {
            { SAVE, L"Save" },
            { DISCARD, L"Discard Changes" },
            { IDCANCEL, L"Cancel" },
        };
        CString caption;
        this->GetWindowText(caption);
        const CStringW title(caption);
        TASKDIALOGCONFIG config = {};
        config.cbSize = sizeof(config);
        config.hwndParent = this->GetSafeHwnd();
        config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        config.pszWindowTitle = title.GetString();
        config.pszMainIcon = TD_INFORMATION_ICON;
        config.pszContent = L"This record contains unsaved changes. Do you want to save now?";
        config.pButtons = buttons;
        config.cButtons = 3;
        config.nDefaultButton = SAVE;
        int choice = IDCANCEL;

        if (FAILED(TaskDialogIndirect(&config, &choice, nullptr, nullptr)) || choice == IDCANCEL) {
            return;
        }

        if (choice == SAVE) {
            if (this->Save()) {
                CDialog::OnOK();
            }

            return;
        }
    }

    // Saved before: the list shows the row as it is.
    this->EndDialog(this->m_savedOnce ? IDOK : IDCANCEL);
}

void CDbRecordDlg::OnHistory() {
    if (this->m_isNew) {
        return;
    }

    HistoryTarget target = { this->m_database, this->m_record.GetTable().GetName(), { this->m_record.GetId() } };
    CString caption;
    this->GetWindowText(caption);
    CHistoryDlg history(this, caption, { target });
    history.DoModal();
}

// The row as edited, unsaved changes included.
void CDbRecordDlg::OnValidate() {
    if (!this->CommitValue()) {
        return;
    }

    std::vector<ValidationIssue> issues;
    std::string error;

    if (!WowEditDbRun(this->m_database, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
            return WowEditValidateRecord(connection, this->m_database, this->m_record, issues, failure);
        })) {
        WowEditDbReport(this, _T("The row could not be validated:"), error);
        return;
    }

    CString caption;
    this->GetWindowText(caption);
    CValidationDlg::Show(this, caption, std::move(issues), 1, [this](const ValidationIssue& issue) {
        if (issue.columnIndex >= 0 && issue.columnIndex < this->m_fields.GetItemCount()) {
            this->m_fields.SetItemState(issue.columnIndex, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            this->m_fields.EnsureVisible(issue.columnIndex, FALSE);
            this->SetForegroundWindow();
        }
    });
}

void CDbRecordDlg::OnSize(UINT type, int cx, int cy) {
    CDialog::OnSize(type, cx, cy);

    if (this->m_children.empty() || type == SIZE_MINIMIZED) {
        return;
    }

    // The fields take the room; the value and its labels the width; the buttons keep to the right.
    const int dx = cx - this->m_initialClient.cx;
    const int dy = cy - this->m_initialClient.cy;
    HDWP positions = BeginDeferWindowPos(static_cast<int>(this->m_children.size()));

    for (const Child& child : this->m_children) {
        CRect rect = child.rect;

        switch (::GetDlgCtrlID(child.window)) {
        case IDC_RECORD_FIELDS:
            rect.right += dx;
            rect.bottom += dy;
            break;
        case IDC_RECORD_FIELD_LABEL:
        case IDC_RECORD_VALUE:
        case IDC_RECORD_REFERENCE:
            rect.right += dx;
            rect.OffsetRect(0, dy);
            break;
        // Wiki, History and Validate keep to the left.
        case IDC_RECORD_WIKI:
        case IDC_RECORD_HISTORY:
        case IDC_RECORD_VALIDATE:
            rect.OffsetRect(0, dy);
            break;
        default:
            rect.OffsetRect(dx, dy);
            break;
        }

        if (positions) {
            positions = DeferWindowPos(positions, child.window, nullptr, rect.left, rect.top, rect.Width(),
                rect.Height(), SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    if (positions) {
        EndDeferWindowPos(positions);
    }
}

void CDbRecordDlg::OnGetMinMaxInfo(MINMAXINFO* info) {
    CDialog::OnGetMinMaxInfo(info);

    if (this->m_minimumSize.cx > 0) {
        info->ptMinTrackSize.x = this->m_minimumSize.cx;
        info->ptMinTrackSize.y = this->m_minimumSize.cy;
    }
}
