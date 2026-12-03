#include "StdAfx.h"
#include "HistoryDlg.h"
#include <algorithm>
#include "resource.h"
#include "DbAccess.h"
#include "DatabaseDlgs.h"

// See HistoryDlg.h.

// The latest changes; older ones are left out (said in the status).
static const size_t HISTORY_LIMIT = 5000;

// The values pane's controls, made with the window (beside IDD_HISTORY's own ids).
static const UINT IDC_HISTORY_VALUES = IDC_HISTORY_STATUS + 1;
static const UINT IDC_HISTORY_VALUE = IDC_HISTORY_STATUS + 2;

enum HISTORYCOLUMN {
    HISTORYCOLUMN_TIME,
    HISTORYCOLUMN_USER,
    HISTORYCOLUMN_ACTION,
    HISTORYCOLUMN_ROW,
    HISTORYCOLUMN_COLUMN,
    HISTORYCOLUMN_OLD,
    HISTORYCOLUMN_NEW,
    HISTORYCOLUMN_TOOL,
};

enum VALUESCOLUMN {
    VALUESCOLUMN_COLUMN,
    VALUESCOLUMN_OLD,
    VALUESCOLUMN_NEW,
};

static const TCHAR* const s_actions[] = { _T("Added"), _T("Changed"), _T("Deleted") };
// An added or deleted row's column cell: its values are the whole row's.
static const TCHAR* const WHOLE_ROW = _T("(whole row)");

// A value on one line, as a list shows it.
static CString ValueText(bool null, const std::string& value) {
    if (null) {
        return _T("NULL");
    }

    CString text = Utf8ToCString(value);
    text.Replace(_T("\r"), _T(""));
    text.Replace(_T("\n"), _T(" | "));
    return text;
}

static std::string UserText(const HistoryEntry& entry) {
    return entry.computer.empty() ? entry.user : entry.user + " (" + entry.computer + ")";
}

static bool HasValues(const HistoryEntry& entry) {
    // The first adds logged none.
    return !entry.column.empty() || !entry.oldNull || !entry.newNull;
}

BEGIN_MESSAGE_MAP(CHistoryDlg, CDialog)
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_BN_CLICKED(IDC_HISTORY_SESSION, &CHistoryDlg::OnSessionOnly)
    ON_NOTIFY(LVN_KEYDOWN, IDC_HISTORY_LIST, &CHistoryDlg::OnListKeyDown)
    ON_NOTIFY(LVN_COLUMNCLICK, IDC_HISTORY_LIST, &CHistoryDlg::OnListColumnClick)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_HISTORY_LIST, &CHistoryDlg::OnListItemChanged)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_HISTORY_VALUES, &CHistoryDlg::OnValuesItemChanged)
END_MESSAGE_MAP()

CHistoryDlg::CHistoryDlg(CWnd* parent, const CString& caption, const std::vector<HistoryTarget>& targets)
    : CDialog(IDD_HISTORY, parent), m_caption(caption), m_targets(targets) {
}

BOOL CHistoryDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    this->SetWindowText(_T("History - ") + this->m_caption);
    this->m_list.SubclassDlgItem(IDC_HISTORY_LIST, this);
    this->m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);

    CRect unit(0, 0, 4, 8);
    this->MapDialogRect(&unit);
    auto width = [&](int units) {
        return MulDiv(units, unit.right, 4);
    };

    this->m_list.InsertColumn(HISTORYCOLUMN_TIME, _T("Time"), LVCFMT_LEFT, width(76));
    this->m_list.InsertColumn(HISTORYCOLUMN_USER, _T("User"), LVCFMT_LEFT, width(80));
    this->m_list.InsertColumn(HISTORYCOLUMN_ACTION, _T("Action"), LVCFMT_LEFT, width(34));
    this->m_list.InsertColumn(HISTORYCOLUMN_ROW, _T("Row"), LVCFMT_LEFT, width(60));
    this->m_list.InsertColumn(HISTORYCOLUMN_COLUMN, _T("Column"), LVCFMT_LEFT, width(60));
    this->m_list.InsertColumn(HISTORYCOLUMN_OLD, _T("Old Value"), LVCFMT_LEFT, width(60));
    this->m_list.InsertColumn(HISTORYCOLUMN_NEW, _T("New Value"), LVCFMT_LEFT, width(60));
    this->m_list.InsertColumn(HISTORYCOLUMN_TOOL, _T("Tool"), LVCFMT_LEFT, width(70));

    // The values pane, placed by OnSize.
    CFont* font = this->GetFont();
    this->m_values.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL
            | LVS_SHOWSELALWAYS,
        CRect(0, 0, 10, 10), this, IDC_HISTORY_VALUES);
    this->m_values.SetFont(font);
    this->m_values.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    this->m_values.InsertColumn(VALUESCOLUMN_COLUMN, _T("Column"), LVCFMT_LEFT, width(80));
    this->m_values.InsertColumn(VALUESCOLUMN_OLD, _T("Old Value"), LVCFMT_LEFT, width(90));
    this->m_values.InsertColumn(VALUESCOLUMN_NEW, _T("New Value"), LVCFMT_LEFT, width(90));
    // Unicode, as the values are (the app is ANSI).
    this->m_value = CreateWindowExW(0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
        0, 0, 10, 10, this->GetSafeHwnd(), reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_HISTORY_VALUE)),
        AfxGetInstanceHandle(), nullptr);
    ::SendMessage(this->m_value, WM_SETFONT, reinterpret_cast<WPARAM>(font->GetSafeHandle()), FALSE);
    // In the tab order after the list.
    ::SetWindowPos(this->m_values.GetSafeHwnd(), this->m_list.GetSafeHwnd(), 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    ::SetWindowPos(this->m_value, this->m_values.GetSafeHwnd(), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    // Taller than the resource, for the values pane.
    CRect window;
    this->GetWindowRect(&window);
    this->m_minimumSize = CSize(window.Width() / 2, window.Height() * 3 / 4);
    this->SetWindowPos(nullptr, 0, 0, window.Width(), window.Height() * 3 / 2, SWP_NOMOVE | SWP_NOZORDER);
    this->CenterWindow();
    this->Fill();
    return TRUE;
}

void CHistoryDlg::Fill() {
    CWaitCursor wait;
    std::string error;
    const bool sessionOnly = this->IsDlgButtonChecked(IDC_HISTORY_SESSION) == BST_CHECKED;
    const bool read = WowEditReadHistory(this->m_targets, sessionOnly, HISTORY_LIMIT, this->m_entries, error);

    this->m_list.SetRedraw(FALSE);
    this->m_list.DeleteAllItems();

    for (size_t i = 0; i < this->m_entries.size(); i++) {
        const HistoryEntry& entry = this->m_entries[i];
        const int item = this->m_list.InsertItem(static_cast<int>(i), Utf8ToCString(entry.time));
        this->m_list.SetItemData(item, i);
        CString row;
        row.Format(_T("%s %lld"), static_cast<LPCTSTR>(Utf8ToCString(entry.table)), entry.key);
        this->m_list.SetItemText(item, HISTORYCOLUMN_USER, Utf8ToCString(UserText(entry)));
        this->m_list.SetItemText(item, HISTORYCOLUMN_ACTION, s_actions[entry.action]);
        this->m_list.SetItemText(item, HISTORYCOLUMN_ROW, row);

        if (HasValues(entry)) {
            this->m_list.SetItemText(item, HISTORYCOLUMN_COLUMN,
                entry.column.empty() ? WHOLE_ROW : Utf8ToCString(entry.column));

            if (entry.action != CHANGEACTION_ADD) {
                this->m_list.SetItemText(item, HISTORYCOLUMN_OLD, ValueText(entry.oldNull, entry.oldValue));
            }

            if (entry.action != CHANGEACTION_DELETE) {
                this->m_list.SetItemText(item, HISTORYCOLUMN_NEW, ValueText(entry.newNull, entry.newValue));
            }
        }

        this->m_list.SetItemText(item, HISTORYCOLUMN_TOOL, Utf8ToCString(entry.tool));
    }

    this->Sort();
    this->m_list.SetRedraw(TRUE);
    this->m_list.Invalidate();

    // The latest selected, its values shown.
    if (this->m_list.GetItemCount()) {
        this->m_list.SetItemState(0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }

    this->ShowEntry();
    CString status;

    if (!read) {
        status = _T("The change log cannot be read: ") + Utf8ToCString(error);
    } else if (this->m_entries.empty()) {
        status = sessionOnly ? _T("No changes this session.") : _T("No changes logged.");
    } else {
        status.Format(this->m_entries.size() >= HISTORY_LIMIT ? _T("The latest %u changes.")
                : this->m_entries.size() == 1                 ? _T("%u change.")
                                                              : _T("%u changes."),
            static_cast<uint32_t>(this->m_entries.size()));
    }

    this->SetDlgItemText(IDC_HISTORY_STATUS, status);
}

void CHistoryDlg::Sort() {
    struct Context {
        CHistoryDlg* dialog;
    } context = { this };

    this->m_list.SortItems(
        [](LPARAM a, LPARAM b, LPARAM data) -> int {
            const CHistoryDlg* dialog = reinterpret_cast<Context*>(data)->dialog;
            const HistoryEntry& first = dialog->m_entries[a];
            const HistoryEntry& second = dialog->m_entries[b];
            int order = 0;

            switch (dialog->m_sortColumn) {
                case HISTORYCOLUMN_USER:
                    order = _stricmp(UserText(first).c_str(), UserText(second).c_str());
                    break;
                case HISTORYCOLUMN_ACTION:
                    order = static_cast<int>(first.action) - static_cast<int>(second.action);
                    break;
                case HISTORYCOLUMN_ROW:
                    order = _stricmp(first.table.c_str(), second.table.c_str());
                    order = order ? order : (first.key < second.key ? -1 : first.key > second.key);
                    break;
                case HISTORYCOLUMN_COLUMN:
                    order = _stricmp(first.column.c_str(), second.column.c_str());
                    break;
                case HISTORYCOLUMN_OLD:
                    order = first.oldValue.compare(second.oldValue);
                    break;
                case HISTORYCOLUMN_NEW:
                    order = first.newValue.compare(second.newValue);
                    break;
                case HISTORYCOLUMN_TOOL:
                    order = _stricmp(first.tool.c_str(), second.tool.c_str());
                    break;
            }

            // Then by time: the log's order (the latest first).
            order = order ? order : (b < a ? -1 : b > a);
            return dialog->m_sortAscending ? order : -order;
        },
        reinterpret_cast<LPARAM>(&context));

    // The sorted column's header arrow.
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

void CHistoryDlg::OnListColumnClick(NMHDR* header, LRESULT* result) {
    *result = 0;
    const int column = reinterpret_cast<NMLISTVIEW*>(header)->iSubItem;
    // A new column sorts up, but Time the latest first; the same one the other way.
    this->m_sortAscending = column == this->m_sortColumn ? !this->m_sortAscending : column != HISTORYCOLUMN_TIME;
    this->m_sortColumn = column;
    this->Sort();
    const int selected = this->m_list.GetNextItem(-1, LVNI_SELECTED);

    if (selected >= 0) {
        this->m_list.EnsureVisible(selected, FALSE);
    }
}

void CHistoryDlg::OnListItemChanged(NMHDR* header, LRESULT* result) {
    *result = 0;
    const NMLISTVIEW* view = reinterpret_cast<NMLISTVIEW*>(header);

    if ((view->uChanged & LVIF_STATE) && ((view->uNewState ^ view->uOldState) & LVIS_SELECTED)) {
        this->ShowEntry();
    }
}

// The values pane: the selected entry's (the first selected), a line per column.
void CHistoryDlg::ShowEntry() {
    this->m_values.SetRedraw(FALSE);
    this->m_values.DeleteAllItems();
    this->m_shown.clear();
    const int item = this->m_list.GetNextItem(-1, LVNI_SELECTED);

    if (item >= 0) {
        const HistoryEntry& entry = this->m_entries[this->m_list.GetItemData(item)];
        const bool added = entry.action == CHANGEACTION_ADD;
        const bool deleted = entry.action == CHANGEACTION_DELETE;

        // A column (a change; an add or delete as the log kept them before whole rows: one side only).
        if (!entry.column.empty()) {
            this->m_shown.push_back({ entry.column, !added, entry.oldNull, entry.oldValue, !deleted, entry.newNull,
                entry.newValue });
        } else if (HasValues(entry)) {
            RowValues values;

            if (WowEditParseRowValues(added ? entry.newValue : entry.oldValue, values)) {
                for (const RowValue& value : values) {
                    this->m_shown.push_back({ value.column, !added, value.null, value.value, added, value.null,
                        value.value });
                }
            }
        }
    }

    for (size_t i = 0; i < this->m_shown.size(); i++) {
        const Shown& shown = this->m_shown[i];
        const int line = this->m_values.InsertItem(static_cast<int>(i), Utf8ToCString(shown.column));

        if (shown.hasOld) {
            this->m_values.SetItemText(line, VALUESCOLUMN_OLD, ValueText(shown.oldNull, shown.oldValue));
        }

        if (shown.hasNew) {
            this->m_values.SetItemText(line, VALUESCOLUMN_NEW, ValueText(shown.newNull, shown.newValue));
        }
    }

    if (!this->m_shown.empty()) {
        this->m_values.SetItemState(0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }

    this->m_values.SetRedraw(TRUE);
    this->m_values.Invalidate();
    this->ShowValue();
}

void CHistoryDlg::OnValuesItemChanged(NMHDR* header, LRESULT* result) {
    *result = 0;
    const NMLISTVIEW* view = reinterpret_cast<NMLISTVIEW*>(header);

    if ((view->uChanged & LVIF_STATE) && (view->uNewState & LVIS_SELECTED)) {
        this->ShowValue();
    }
}

// The selected value whole: before, then after.
void CHistoryDlg::ShowValue() {
    const int line = this->m_values.GetNextItem(-1, LVNI_SELECTED);
    std::string text;

    if (line >= 0 && static_cast<size_t>(line) < this->m_shown.size()) {
        const Shown& shown = this->m_shown[line];
        auto value = [](bool null, const std::string& value) {
            return null ? std::string("NULL") : value;
        };
        text = shown.column + ":";

        if (shown.hasOld) {
            text += "\n\nOld value:\n" + value(shown.oldNull, shown.oldValue);
        }

        if (shown.hasNew) {
            text += "\n\nNew value:\n" + value(shown.newNull, shown.newValue);
        }

        // The edit box breaks lines with \r\n.
        std::string lines;

        for (size_t i = 0; i < text.size(); i++) {
            if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r')) {
                lines += '\r';
            }

            lines += text[i];
        }

        text = lines;
    }

    SetWindowTextUtf8(this->m_value, text);
}

void CHistoryDlg::OnSessionOnly() {
    this->Fill();
}

void CHistoryDlg::OnListKeyDown(NMHDR* header, LRESULT* result) {
    *result = 0;
    const NMLVKEYDOWN* key = reinterpret_cast<const NMLVKEYDOWN*>(header);

    if (GetKeyState(VK_CONTROL) >= 0) {
        return;
    }

    if (key->wVKey == 'A') {
        this->m_list.SetItemState(-1, LVIS_SELECTED, LVIS_SELECTED);
    } else if (key->wVKey == 'C') {
        this->Copy();
    }
}

// The selected lines, in the list's order, a line each, its cells tab-separated, the values whole (the list cuts
// them); Unicode, as the log is (the list shows it in the app's code page).
void CHistoryDlg::Copy() {
    static const char* const actions[] = { "Added", "Changed", "Deleted" };
    std::string text;

    for (int item = this->m_list.GetNextItem(-1, LVNI_SELECTED); item >= 0;
         item = this->m_list.GetNextItem(item, LVNI_SELECTED)) {
        const HistoryEntry& entry = this->m_entries[this->m_list.GetItemData(item)];
        auto value = [](bool null, const std::string& raw) {
            return null ? std::string("NULL") : raw;
        };
        char key[32];
        snprintf(key, sizeof(key), " %lld", entry.key);
        text += entry.time + "\t" + UserText(entry) + "\t" + actions[entry.action] + "\t" + entry.table + key + "\t"
            + (entry.column.empty() ? std::string("(whole row)") : entry.column) + "\t"
            + (entry.action == CHANGEACTION_ADD ? std::string() : value(entry.oldNull, entry.oldValue)) + "\t"
            + (entry.action == CHANGEACTION_DELETE ? std::string() : value(entry.newNull, entry.newValue)) + "\t"
            + entry.tool + "\r\n";
    }

    WowEditCopyText(this, text);
}

void CHistoryDlg::OnSize(UINT type, int cx, int cy) {
    CDialog::OnSize(type, cx, cy);

    if (!this->m_values.GetSafeHwnd() || type == SIZE_MINIMIZED) {
        return;
    }

    CRect unit(0, 0, 6, 14);
    this->MapDialogRect(&unit);
    const int margin = unit.right;
    const int buttonHeight = unit.bottom;
    const int bottom = cy - margin - buttonHeight;

    auto place = [&](HWND control, int x, int y, int width, int height) {
        ::SetWindowPos(control, nullptr, x, y, std::max(width, 0), std::max(height, 0), SWP_NOZORDER | SWP_NOACTIVATE);
    };

    CRect close;
    this->GetDlgItem(IDCANCEL)->GetWindowRect(&close);
    CRect session;
    this->GetDlgItem(IDC_HISTORY_SESSION)->GetWindowRect(&session);
    // The entries above, their values below: the column list on the left, the selected value on the right.
    const int height = bottom - 3 * margin;
    const int listHeight = height * 3 / 5;
    const int valuesTop = margin * 2 + listHeight;
    const int valuesHeight = height - listHeight;
    const int valuesWidth = (cx - 3 * margin) * 3 / 5;
    place(this->m_list.GetSafeHwnd(), margin, margin, cx - 2 * margin, listHeight);
    place(this->m_values.GetSafeHwnd(), margin, valuesTop, valuesWidth, valuesHeight);
    place(this->m_value, margin * 2 + valuesWidth, valuesTop, cx - 3 * margin - valuesWidth, valuesHeight);
    place(this->GetDlgItem(IDCANCEL)->GetSafeHwnd(), cx - margin - close.Width(), bottom, close.Width(), close.Height());
    place(this->GetDlgItem(IDC_HISTORY_SESSION)->GetSafeHwnd(), margin,
        bottom + (buttonHeight - session.Height()) / 2, session.Width(), session.Height());
    place(this->GetDlgItem(IDC_HISTORY_STATUS)->GetSafeHwnd(), margin * 2 + session.Width(),
        bottom + (buttonHeight - session.Height()) / 2, cx - margin * 4 - session.Width() - close.Width(),
        session.Height());
}

void CHistoryDlg::OnGetMinMaxInfo(MINMAXINFO* info) {
    CDialog::OnGetMinMaxInfo(info);

    if (this->m_minimumSize.cx > 0) {
        info->ptMinTrackSize.x = this->m_minimumSize.cx;
        info->ptMinTrackSize.y = this->m_minimumSize.cy;
    }
}
