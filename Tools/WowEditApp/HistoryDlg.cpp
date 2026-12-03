#include "StdAfx.h"
#include "HistoryDlg.h"
#include "resource.h"
#include "DbAccess.h"
#include "DatabaseDlgs.h"

// See HistoryDlg.h.

// The latest changes; older ones are left out (said in the status).
static const size_t HISTORY_LIMIT = 5000;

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

static const TCHAR* const s_actions[] = { _T("Added"), _T("Changed"), _T("Deleted") };
// An added or deleted row's column cell: its values are the whole row's.
static const TCHAR* const WHOLE_ROW = _T("(whole row)");

static CString ValueText(bool null, const std::string& value) {
    if (null) {
        return _T("NULL");
    }

    CString text = Utf8ToCString(value);
    text.Replace(_T("\r"), _T(""));
    text.Replace(_T("\n"), _T(" | "));
    return text;
}

BEGIN_MESSAGE_MAP(CHistoryDlg, CDialog)
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_BN_CLICKED(IDC_HISTORY_SESSION, &CHistoryDlg::OnSessionOnly)
    ON_NOTIFY(LVN_KEYDOWN, IDC_HISTORY_LIST, &CHistoryDlg::OnListKeyDown)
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

    CRect window;
    this->GetWindowRect(&window);
    this->m_minimumSize = CSize(window.Width() / 2, window.Height() / 2);
    this->Fill();
    return TRUE;
}

void CHistoryDlg::Fill() {
    CWaitCursor wait;
    std::vector<HistoryEntry>& entries = this->m_entries;
    std::string error;
    const bool sessionOnly = this->IsDlgButtonChecked(IDC_HISTORY_SESSION) == BST_CHECKED;
    const bool read = WowEditReadHistory(this->m_targets, sessionOnly, HISTORY_LIMIT, entries, error);

    this->m_list.SetRedraw(FALSE);
    this->m_list.DeleteAllItems();

    for (size_t i = 0; i < entries.size(); i++) {
        const HistoryEntry& entry = entries[i];
        const int item = this->m_list.InsertItem(static_cast<int>(i), Utf8ToCString(entry.time));
        CString row;
        row.Format(_T("%s %lld"), static_cast<LPCTSTR>(Utf8ToCString(entry.table)), entry.key);
        CString user = Utf8ToCString(entry.user);

        if (!entry.computer.empty()) {
            user += _T(" (") + Utf8ToCString(entry.computer) + _T(")");
        }

        this->m_list.SetItemText(item, HISTORYCOLUMN_USER, user);
        this->m_list.SetItemText(item, HISTORYCOLUMN_ACTION, s_actions[entry.action]);
        this->m_list.SetItemText(item, HISTORYCOLUMN_ROW, row);
        // An add of the first logs: no values at all.
        const bool wholeRow = entry.column.empty();
        const bool values = !wholeRow || !entry.oldNull || !entry.newNull;

        if (values) {
            this->m_list.SetItemText(item, HISTORYCOLUMN_COLUMN, wholeRow ? WHOLE_ROW : Utf8ToCString(entry.column));

            if (entry.action != CHANGEACTION_ADD) {
                this->m_list.SetItemText(item, HISTORYCOLUMN_OLD, ValueText(entry.oldNull, entry.oldValue));
            }

            if (entry.action != CHANGEACTION_DELETE) {
                this->m_list.SetItemText(item, HISTORYCOLUMN_NEW, ValueText(entry.newNull, entry.newValue));
            }
        }

        this->m_list.SetItemText(item, HISTORYCOLUMN_TOOL, Utf8ToCString(entry.tool));
    }

    this->m_list.SetRedraw(TRUE);
    this->m_list.Invalidate();

    CString status;

    if (!read) {
        status = _T("The change log cannot be read: ") + Utf8ToCString(error);
    } else if (entries.empty()) {
        status = sessionOnly ? _T("No changes this session.") : _T("No changes logged.");
    } else {
        status.Format(entries.size() >= HISTORY_LIMIT ? _T("The latest %u changes.")
                : entries.size() == 1                 ? _T("%u change.")
                                                      : _T("%u changes."),
            static_cast<uint32_t>(entries.size()));
    }

    this->SetDlgItemText(IDC_HISTORY_STATUS, status);
}

void CHistoryDlg::OnSessionOnly() {
    this->Fill();
}

void CHistoryDlg::OnListKeyDown(NMHDR* header, LRESULT* result) {
    *result = 0;
    const NMLVKEYDOWN* key = reinterpret_cast<const NMLVKEYDOWN*>(header);

    if (key->wVKey != 'C' || GetKeyState(VK_CONTROL) >= 0) {
        return;
    }

    // A line per selected entry, its cells tab-separated, the values whole (the list cuts them); Unicode, as the log
    // is (the list shows it in the app's code page).
    static const char* const actions[] = { "Added", "Changed", "Deleted" };
    std::string text;

    for (int item = this->m_list.GetNextItem(-1, LVNI_SELECTED); item >= 0;
         item = this->m_list.GetNextItem(item, LVNI_SELECTED)) {
        const HistoryEntry& entry = this->m_entries[item];
        auto value = [](bool null, const std::string& raw) {
            return null ? std::string("NULL") : raw;
        };
        char key[32];
        snprintf(key, sizeof(key), " %lld", entry.key);
        text += entry.time + "\t" + entry.user + (entry.computer.empty() ? "" : " (" + entry.computer + ")") + "\t"
            + actions[entry.action] + "\t" + entry.table + key + "\t"
            + (entry.column.empty() ? std::string("(whole row)") : entry.column) + "\t"
            + (entry.action == CHANGEACTION_ADD ? std::string() : value(entry.oldNull, entry.oldValue)) + "\t"
            + (entry.action == CHANGEACTION_DELETE ? std::string() : value(entry.newNull, entry.newValue)) + "\t"
            + entry.tool + "\r\n";
    }

    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);

    if (text.empty() || length <= 0 || !this->OpenClipboard()) {
        return;
    }

    EmptyClipboard();

    if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, length * sizeof(wchar_t))) {
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, static_cast<wchar_t*>(GlobalLock(memory)), length);
        GlobalUnlock(memory);

        if (!SetClipboardData(CF_UNICODETEXT, memory)) {
            GlobalFree(memory);
        }
    }

    CloseClipboard();
}

void CHistoryDlg::OnSize(UINT type, int cx, int cy) {
    CDialog::OnSize(type, cx, cy);

    if (!this->m_list.GetSafeHwnd() || type == SIZE_MINIMIZED) {
        return;
    }

    CRect unit(0, 0, 6, 14);
    this->MapDialogRect(&unit);
    const int margin = unit.right;
    const int buttonHeight = unit.bottom;
    const int bottom = cy - margin - buttonHeight;

    auto place = [&](int id, int x, int y, int width, int height) {
        if (CWnd* control = this->GetDlgItem(id)) {
            control->SetWindowPos(nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    };

    CRect close;
    this->GetDlgItem(IDCANCEL)->GetWindowRect(&close);
    CRect session;
    this->GetDlgItem(IDC_HISTORY_SESSION)->GetWindowRect(&session);
    this->m_list.SetWindowPos(nullptr, margin, margin, cx - 2 * margin, bottom - 2 * margin, SWP_NOZORDER | SWP_NOACTIVATE);
    place(IDCANCEL, cx - margin - close.Width(), bottom, close.Width(), close.Height());
    place(IDC_HISTORY_SESSION, margin, bottom + (buttonHeight - session.Height()) / 2, session.Width(), session.Height());
    place(IDC_HISTORY_STATUS, margin * 2 + session.Width(), bottom + (buttonHeight - session.Height()) / 2,
        cx - margin * 4 - session.Width() - close.Width(), session.Height());
}

void CHistoryDlg::OnGetMinMaxInfo(MINMAXINFO* info) {
    CDialog::OnGetMinMaxInfo(info);

    if (this->m_minimumSize.cx > 0) {
        info->ptMinTrackSize.x = this->m_minimumSize.cx;
        info->ptMinTrackSize.y = this->m_minimumSize.cy;
    }
}
