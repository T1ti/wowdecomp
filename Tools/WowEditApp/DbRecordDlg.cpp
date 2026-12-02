#include "StdAfx.h"
#include "DbRecordDlg.h"
#include "resource.h"
#include "DbAccess.h"
#include "DbEnums.h"
#include "DbTables.h"
#include "DatabaseDlgs.h"

// See DbRecordDlg.h.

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

    this->SetWindowText(this->GetCaption(name));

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

        if (!this->m_targets[i] || this->m_record.IsNull(i)) {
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
    std::string error;
    WowEditDbRun(this->m_database, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
        return this->LookUpReferences(connection, column, column, failure);
    });

    this->UpdateRow(column);
}

void CDbRecordDlg::UpdateRow(int column) {
    const DbColumn& info = this->m_record.GetTable().GetColumn(column);
    CString name = Utf8ToCString(info.name);

    // A changed field shows it.
    if (this->m_record.IsModified(column) && !this->m_isNew) {
        name += _T(" *");
    }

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

    this->GetDlgItem(IDC_RECORD_PICK)->EnableWindow(this->m_targets[column] != nullptr);
    this->SetDlgItemText(IDC_RECORD_REFERENCE, this->m_references[column]);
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

    // Unchanged: nothing to check (a NULL stays NULL).
    if (text == this->m_record.GetValue(column)) {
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

// Save: the changed columns, or the whole row when it is new.
void CDbRecordDlg::OnOK() {
    if (!this->CommitValue()) {
        return;
    }

    std::string error;
    const bool saved = WowEditDbRun(this->m_database, DBACCESS_WRITE, error,
        [&](MySqlConnection& connection, std::string& failure) {
            return this->m_isNew ? this->m_record.Insert(connection, failure)
                                 : this->m_record.Update(connection, failure);
        });

    if (!saved) {
        WowEditDbReport(this, _T("The row could not be saved:"), error);
        return;
    }

    CDialog::OnOK();
}

void CDbRecordDlg::OnCancel() {
    std::string text = GetWindowTextUtf8(this->m_value);

    if (this->m_currentLf) {
        text = Replace(text, "\r\n", "\n");
    }

    const bool editing = this->m_current >= 0 && text != this->m_record.GetValue(this->m_current);

    if ((this->m_record.IsModified() || editing) && !this->m_isNew
        && this->MessageBox(_T("Close without saving the changes?"), _T("WowEdit"), MB_YESNO | MB_ICONQUESTION)
            != IDYES) {
        return;
    }

    CDialog::OnCancel();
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
