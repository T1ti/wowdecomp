#include "StdAfx.h"
#include "DbListDlg.h"
#include <algorithm>
#include <map>
#include "resource.h"
#include "DbAccess.h"
#include "ChangeLog.h"
#include "DbEnums.h"
#include "HistoryDlg.h"
#include "ValidationDlg.h"
#include "DbRecordDlg.h"
#include "DbTables.h"
#include "DatabaseDlgs.h"
#include "GameVersion.h"

// See DbListDlg.h.

// The filter texts typed this session, per table, the latest first (the filter's drop-down).
static const size_t MAX_FILTER_HISTORY = 20;
static std::map<std::string, std::vector<CString>> s_filterHistory;

// A drop list longer than this can be searched (CDbListDlg::AddChoiceFilter).
static const size_t SEARCHABLE_CHOICES = 20;

// The browsing windows open.
static std::vector<CDbListDlg*> s_browsers;

static bool EqualsNoCase(const std::string& a, const std::string& b) {
    return a.size() == b.size() && !_stricmp(a.c_str(), b.c_str());
}

static CString FormatId(int64_t id) {
    CString text;
    text.Format(_T("%lld"), id);
    return text;
}

// ---- The SQL Where prompt

class CDbTextPromptDlg : public CDialog {
    public:
    CDbTextPromptDlg(CWnd* parent, const CString& caption, const CString& label, const std::string& text)
        : CDialog(IDD_DB_TEXT_PROMPT, parent), m_caption(caption), m_label(label), m_text(text) {
    }

    const std::string& GetText() const {
        return this->m_text;
    }

    protected:
    BOOL OnInitDialog() override {
        CDialog::OnInitDialog();
        this->SetWindowText(this->m_caption);
        this->SetDlgItemText(IDC_PROMPT_LABEL, this->m_label);
        SetWindowTextUtf8(this->GetDlgItem(IDC_PROMPT_TEXT)->GetSafeHwnd(), this->m_text);
        return TRUE;
    }

    void OnOK() override {
        this->m_text = GetWindowTextUtf8(this->GetDlgItem(IDC_PROMPT_TEXT)->GetSafeHwnd());
        CDialog::OnOK();
    }

    private:
    CString m_caption;
    CString m_label;
    std::string m_text;
};

// ---- The list

BEGIN_MESSAGE_MAP(CDbListDlg, CDialog)
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_BN_CLICKED(IDC_LIST_APPLY, &CDbListDlg::OnApply)
    ON_BN_CLICKED(IDC_LIST_CLEAR, &CDbListDlg::OnClearFilters)
    ON_BN_CLICKED(IDC_LIST_IDS_ONLY, &CDbListDlg::OnIdsOnly)
    ON_BN_CLICKED(IDC_LIST_SQL_WHERE, &CDbListDlg::OnSqlWhere)
    ON_BN_CLICKED(IDC_LIST_ADD, &CDbListDlg::OnAdd)
    ON_BN_CLICKED(IDC_LIST_EDIT, &CDbListDlg::OnEdit)
    ON_BN_CLICKED(IDC_LIST_COPY, &CDbListDlg::OnCopy)
    ON_BN_CLICKED(IDC_LIST_DELETE, &CDbListDlg::OnDelete)
    ON_BN_CLICKED(IDC_LIST_PREVIEW, &CDbListDlg::OnPreview)
    ON_BN_CLICKED(IDC_LIST_SELECT, &CDbListDlg::OnSelectRow)
    ON_BN_CLICKED(IDC_LIST_SELECT_NONE, &CDbListDlg::OnSelectNone)
    ON_BN_CLICKED(IDC_LIST_HISTORY, &CDbListDlg::OnHistory)
    ON_BN_CLICKED(IDC_LIST_VALIDATE, &CDbListDlg::OnValidate)
    ON_NOTIFY(BCN_DROPDOWN, IDC_LIST_VALIDATE, &CDbListDlg::OnValidateDropDown)
    ON_NOTIFY(LVN_GETDISPINFO, IDC_LIST_ROWS, &CDbListDlg::OnGetDispInfo)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_LIST_ROWS, &CDbListDlg::OnItemChanged)
    ON_NOTIFY(LVN_ODSTATECHANGED, IDC_LIST_ROWS, &CDbListDlg::OnItemChanged)
    ON_NOTIFY(NM_DBLCLK, IDC_LIST_ROWS, &CDbListDlg::OnActivateRow)
    ON_NOTIFY(NM_RETURN, IDC_LIST_ROWS, &CDbListDlg::OnActivateRow)
    ON_NOTIFY(LVN_COLUMNCLICK, IDC_LIST_ROWS, &CDbListDlg::OnColumnClick)
END_MESSAGE_MAP()

CDbListDlg::CDbListDlg(int32_t database, const std::string& table)
    : CDialog(IDD_DB_LIST), m_database(database), m_tableName(table) {
}

CDbListDlg::~CDbListDlg() {
}

CDbListDlg* CDbListDlg::FindBrowser(int32_t database, const std::string& table) {
    for (CDbListDlg* list : s_browsers) {
        if (list->m_database == database && EqualsNoCase(list->m_tableName, table)) {
            return list;
        }
    }

    return nullptr;
}

bool CDbListDlg::CreateBrowser(CWnd* owner) {
    this->m_browser = true;

    if (!CDialog::Create(IDD_DB_LIST, owner)) {
        return false;
    }

    s_browsers.push_back(this);

    // It could not open (said already): closing.
    if (!this->m_table) {
        return true;
    }

    // Cascaded from the owner's top left, each list a step further.
    if (owner) {
        CRect area;
        owner->GetClientRect(&area);
        owner->ClientToScreen(&area);
        const int step = 24 * static_cast<int>(s_browsers.size() % 8);
        this->SetWindowPos(nullptr, area.left + 120 + step, area.top + 60 + step, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    }

    this->ShowWindow(SW_SHOW);
    return true;
}

bool CDbListDlg::Select(CWnd* parent, const CString& selectingFor, int64_t& id) {
    this->m_selecting = true;
    this->m_selectingFor = selectingFor;
    this->m_parentId = id;
    this->m_byParent = id != 0;
    this->m_pParentWnd = parent;

    if (this->DoModal() != IDOK) {
        return false;
    }

    id = this->m_selectedId;
    return true;
}

// ---- Setting up

void CDbListDlg::AddColumn(const CString& title, const std::string& expression, int width, int format, bool searched) {
    this->m_columns.push_back(Column{ title, expression, std::string(), width, format, searched });
}

bool CDbListDlg::AddTableColumn(const CString& title, const std::string& column, int width, int format, bool searched) {
    const int32_t index = this->m_table->FindColumn(column);

    if (index < 0) {
        return false;
    }

    this->AddColumn(title, DbReadExpression(*this->m_table, index), width, format, searched);
    return true;
}

bool CDbListDlg::AddReferenceColumn(MySqlConnection& connection, const CString& title, const std::string& column,
    int width, bool searched) {
    const int32_t index = this->m_table->FindColumn(column);

    if (index < 0) {
        return false;
    }

    const std::string reference = this->m_table->Qualify(index);
    const char* targetName = WowEditFindReference(this->m_database, this->m_tableName, column);
    std::string error;
    const DbTable* target = targetName ? WowEditDbGetTable(this->m_database, targetName, error) : nullptr;
    const std::string display = target ? WowEditGetDisplay(*target) : std::string();

    if (display.empty()) {
        this->AddColumn(title, reference, width, LVCFMT_RIGHT, searched);
        return true;
    }

    // 0 (or -1) refers to nothing; a key no row has shows as missing.
    const std::string expression = "IF(" + reference + " <= 0, '', COALESCE(" + DbLookup(*target, display, reference)
        + ", CONCAT(" + reference + ", ' (missing)')))";
    this->m_columns.push_back(Column{ title, expression, reference, width, LVCFMT_LEFT, searched });
    return true;
}

bool CDbListDlg::AddEnumColumn(const CString& title, const std::string& column, const DbEnum& values, int width) {
    const int32_t index = this->m_table->FindColumn(column);

    if (index < 0) {
        return false;
    }

    const std::string raw = this->m_table->Qualify(index);
    this->m_columns.push_back(Column{ title, DbEnumCase(values, raw), raw, width, LVCFMT_LEFT, false });
    return true;
}

void CDbListDlg::AddChoiceFilter(const CString& label, const std::vector<DbListChoice>& choices, int width) {
    std::unique_ptr<Filter> filter(new Filter());
    filter->kind = FILTERKIND_CHOICE;
    filter->labelText = label;
    filter->choices.push_back(DbListChoice{ _T("-NONE-"), std::string() });
    filter->choices.insert(filter->choices.end(), choices.begin(), choices.end());
    filter->searchable = choices.size() > SEARCHABLE_CHOICES;
    filter->width = width;
    this->m_filters.push_back(std::move(filter));
}

void CDbListDlg::AddRangeFilter(const CString& label, const std::string& expression, int width) {
    std::unique_ptr<Filter> filter(new Filter());
    filter->kind = FILTERKIND_RANGE;
    filter->labelText = label;
    filter->expression = expression;
    filter->width = width;
    this->m_filters.push_back(std::move(filter));
}

std::string CDbListDlg::GetFilterCondition(Filter& filter) const {
    if (filter.kind == FILTERKIND_CHOICE) {
        const int choice = filter.chosen;
        return choice > 0 && choice < static_cast<int>(filter.choices.size()) ? filter.choices[choice].condition
                                                                              : std::string();
    }

    // Each end when typed.
    CString from;
    CString to;
    filter.from.GetWindowText(from);
    filter.to.GetWindowText(to);
    from.Trim();
    to.Trim();
    std::string condition;

    if (!from.IsEmpty()) {
        condition = "(" + filter.expression + " >= " + std::to_string(_ttoi64(from)) + ")";
    }

    if (!to.IsEmpty()) {
        condition += (condition.empty() ? "" : " AND ") + std::string("(") + filter.expression
            + " <= " + std::to_string(_ttoi64(to)) + ")";
    }

    return condition.empty() ? condition : "(" + condition + ")";
}

void CDbListDlg::ClearFilter(Filter& filter) {
    if (filter.kind == FILTERKIND_CHOICE) {
        filter.chosen = 0;
        this->ShowChoice(filter);
    } else {
        filter.from.SetWindowText(_T(""));
        filter.to.SetWindowText(_T(""));
    }
}

CDbListDlg::Filter* CDbListDlg::FindChoiceFilter(UINT comboId) {
    for (std::unique_ptr<Filter>& filter : this->m_filters) {
        if (filter->kind == FILTERKIND_CHOICE && filter->combo.GetSafeHwnd()
            && static_cast<UINT>(filter->combo.GetDlgCtrlID()) == comboId) {
            return filter.get();
        }
    }

    return nullptr;
}

void CDbListDlg::FillChoices(Filter& filter, const CString& text) {
    CString search = text;
    search.Trim();
    search.MakeLower();
    this->m_fillingChoices = true;
    filter.combo.ResetContent();

    for (size_t i = 0; i < filter.choices.size(); i++) {
        CString name = filter.choices[i].text;
        name.MakeLower();

        if (search.IsEmpty() || name.Find(search) >= 0) {
            const int item = filter.combo.AddString(filter.choices[i].text);
            filter.combo.SetItemData(item, i);
        }
    }

    this->m_fillingChoices = false;
}

void CDbListDlg::ShowChoice(Filter& filter) {
    this->FillChoices(filter, CString());
    this->m_fillingChoices = true;
    filter.combo.SetCurSel(filter.chosen);
    this->m_fillingChoices = false;
}

bool CDbListDlg::SettleChoice(Filter& filter, bool picked) {
    CString text;
    filter.combo.GetWindowText(text);
    text.Trim();
    int chosen = filter.chosen;
    const int item = filter.combo.GetCurSel();

    if (picked && item >= 0) {
        // An item picked from the list.
        chosen = static_cast<int>(filter.combo.GetItemData(item));
    } else if (text.IsEmpty()) {
        chosen = 0;
    } else {
        // The typed text, when it is a choice's whole name.
        for (size_t i = 0; i < filter.choices.size(); i++) {
            if (!filter.choices[i].text.CompareNoCase(text)) {
                chosen = static_cast<int>(i);
                break;
            }
        }
    }

    const bool changed = chosen != filter.chosen;
    filter.chosen = chosen;
    this->ShowChoice(filter);
    return changed;
}

UINT CDbListDlg::AddHelperButton(const CString& text, int width) {
    std::unique_ptr<Helper> helper(new Helper());
    helper->text = text;
    helper->width = width;
    this->m_helpers.push_back(std::move(helper));
    return IDC_LIST_HELPER_FIRST + static_cast<UINT>(this->m_helpers.size() - 1);
}

bool CDbListDlg::OnInitList(MySqlConnection& connection, const DbTable& table, std::string& error) {
    const std::string display = WowEditGetDisplay(table);

    if (!display.empty()) {
        this->AddColumn(_T("Name"), display, 240, LVCFMT_LEFT, true);
        return true;
    }

    // Nothing names a row (SpellCategory, SpellVisual): its first columns tell the rows apart.
    const int32_t key = table.GetKeyColumn();
    int32_t shown = 0;

    for (size_t i = 0; i < table.GetNumColumns() && shown < 6; i++) {
        if (static_cast<int32_t>(i) == key) {
            continue;
        }

        const DbColumn& column = table.GetColumn(i);
        const bool number = column.type == DBCOLUMN_INT || column.type == DBCOLUMN_FLOAT;
        this->AddColumn(Utf8ToCString(column.name), DbReadExpression(table, i), number ? 48 : 100,
            number ? LVCFMT_RIGHT : LVCFMT_LEFT, !number);
        shown++;
    }

    return true;
}

bool CDbListDlg::Initialize() {
    std::string error;
    this->m_table = WowEditDbGetTable(this->m_database, this->m_tableName, error);

    if (this->m_table && this->m_table->GetKeyColumn() < 0) {
        error = this->m_tableName + " has no single key column: it has no list window.";
        this->m_table = nullptr;
    }

    // The ID first, then the table's own (set up again if the server had dropped the connection).
    const bool ok = this->m_table && WowEditDbRun(this->m_database, DBACCESS_READ, error,
        [&](MySqlConnection& connection, std::string& failure) {
            this->m_columns.clear();
            this->m_filters.clear();
            this->m_helpers.clear();
            this->m_hasPreview = false;
            this->AddColumn(_T("ID"), DbReadExpression(*this->m_table, this->m_table->GetKeyColumn()), 36,
                LVCFMT_RIGHT, true);
            return this->OnInitList(connection, *this->m_table, failure);
        });

    if (!ok) {
        WowEditDbReport(this->GetParent() ? this->GetParent() : AfxGetMainWnd(),
            _T("The ") + Utf8ToCString(this->m_tableName) + _T(" list cannot open:"), error);
        this->m_table = nullptr;
    }

    return ok;
}

void CDbListDlg::CreateCustomControls() {
    CFont* font = this->GetFont();
    int id = IDC_LIST_CUSTOM_FIRST;

    // In the tab order after the ID, in their order.
    CWnd* last = this->GetDlgItem(IDC_LIST_ID);
    auto follow = [&](CWnd& window) {
        window.SetFont(font);
        window.SetWindowPos(last, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        last = &window;
    };

    for (std::unique_ptr<Filter>& filter : this->m_filters) {
        if (id + 3 > IDC_LIST_CUSTOM_LAST) {
            break;
        }

        filter->label.Create(filter->labelText, WS_CHILD | WS_VISIBLE | SS_LEFT, CRect(0, 0, 10, 10), this, id++);
        follow(filter->label);

        if (filter->kind == FILTERKIND_CHOICE) {
            // A searchable one has an edit box to type into.
            const DWORD comboStyle = filter->searchable ? CBS_DROPDOWN | CBS_AUTOHSCROLL : CBS_DROPDOWNLIST;
            filter->combo.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | comboStyle, CRect(0, 0, 10, 200),
                this, id++);
            follow(filter->combo);
            this->ShowChoice(*filter);
        } else {
            // Whole numbers only (ES_NUMBER: digits, no sign).
            const DWORD editStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | ES_NUMBER;
            filter->from.CreateEx(WS_EX_CLIENTEDGE, _T("EDIT"), _T(""), editStyle, CRect(0, 0, 10, 10), this, id++);
            follow(filter->from);
            filter->toLabel.Create(_T("To"), WS_CHILD | WS_VISIBLE | SS_CENTER, CRect(0, 0, 10, 10), this, id++);
            follow(filter->toLabel);
            filter->to.CreateEx(WS_EX_CLIENTEDGE, _T("EDIT"), _T(""), editStyle, CRect(0, 0, 10, 10), this, id++);
            follow(filter->to);
        }
    }

    CWnd* previous = this->GetDlgItem(IDC_LIST_PREVIEW);

    for (size_t i = 0; i < this->m_helpers.size() && IDC_LIST_HELPER_FIRST + i <= IDC_LIST_HELPER_LAST; i++) {
        Helper& helper = *this->m_helpers[i];
        helper.button.Create(helper.text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, CRect(0, 0, 10, 10), this,
            static_cast<UINT>(IDC_LIST_HELPER_FIRST + i));
        helper.button.SetFont(font);
        helper.button.SetWindowPos(previous, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        previous = &helper.button;
    }
}

BOOL CDbListDlg::OnInitDialog() {
    CDialog::OnInitDialog();

    // "Spell List (3.3.5)", the game's version in Blizzard's place.
    CString caption;
    caption.Format(_T("%s List (%hs)"), static_cast<LPCTSTR>(WowEditGetTableTitle(this->m_database, this->m_tableName)),
        GAME_VERSION);
    this->SetWindowText(caption);

    if (!this->Initialize()) {
        // Out at once: a modal list says Cancel, a browser closes.
        if (this->m_browser) {
            this->PostMessage(WM_CLOSE);
        } else {
            this->EndDialog(IDCANCEL);
        }

        return TRUE;
    }

    this->m_list.SubclassDlgItem(IDC_LIST_ROWS, this);
    this->m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_HEADERDRAGDROP);

    // Single selection when picking a row for a tool.
    if (this->m_selecting) {
        this->m_list.ModifyStyle(0, LVS_SINGLESEL);
    }

    CRect unit(0, 0, 4, 8);
    this->MapDialogRect(&unit);

    for (size_t i = 0; i < this->m_columns.size(); i++) {
        const Column& column = this->m_columns[i];
        this->m_list.InsertColumn(static_cast<int>(i), column.title, column.format, MulDiv(column.width, unit.right, 4));
    }

    this->CreateCustomControls();

    for (int id : { IDC_LIST_SELECT_NONE, IDC_LIST_SELECT, IDCANCEL, IDC_LIST_SELECTING }) {
        this->GetDlgItem(id)->ShowWindow(this->m_selecting ? SW_SHOW : SW_HIDE);
    }

    if (this->m_selecting) {
        this->SetDlgItemText(IDC_LIST_SELECTING, _T("Selecting for ") + this->m_selectingFor);
    }

    this->GetDlgItem(IDC_LIST_PREVIEW)->EnableWindow(this->m_hasPreview);

    CComboBox* filter = static_cast<CComboBox*>(this->GetDlgItem(IDC_LIST_FILTER));

    for (const CString& text : s_filterHistory[this->m_tableName]) {
        filter->AddString(text);
    }

    if (this->m_byParent) {
        this->SetDlgItemText(IDC_LIST_ID, FormatId(this->m_parentId));
    }

    CRect window;
    this->GetWindowRect(&window);
    this->m_minimumSize = CSize(window.Width() * 3 / 4, window.Height() * 2 / 3);

    this->m_ready = true;
    this->Layout();
    this->Refresh(this->m_parentId);
    this->UpdateButtons();

    this->GotoDlgCtrl(this->GetDlgItem(this->m_byParent ? IDC_LIST_ROWS : IDC_LIST_FILTER));
    return FALSE;
}

// ---- Layout: rows from the top (the filters) and from the bottom (the buttons); the list takes what is between.

void CDbListDlg::Layout() {
    if (!this->m_ready) {
        return;
    }

    CRect client;
    this->GetClientRect(&client);
    CRect unit(0, 0, 4, 8);
    this->MapDialogRect(&unit);
    auto x = [&](int units) { return MulDiv(units, unit.right, 4); };
    auto y = [&](int units) { return MulDiv(units, unit.bottom, 8); };

    HDWP defer = BeginDeferWindowPos(64);
    auto place = [&](CWnd* window, int left, int top, int width, int height) {
        if (window && window->GetSafeHwnd() && defer) {
            defer = DeferWindowPos(defer, window->GetSafeHwnd(), nullptr, left, top, width, height,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
    };
    auto placeId = [&](int id, int left, int top, int width, int height) {
        place(this->GetDlgItem(id), left, top, width, height);
    };

    const int margin = x(6);
    const int gap = x(4);
    const int width = client.Width();
    const int buttonHeight = y(14);

    // The filter and the ID.
    int top = y(4);
    const int idWidth = x(50);
    placeId(IDC_LIST_FILTER_LABEL, margin, top, x(60), y(8));
    placeId(IDC_LIST_ID_LABEL, width - margin - idWidth, top, idWidth, y(8));
    top += y(9);
    placeId(IDC_LIST_FILTER, margin, top, std::max(x(40), width - 2 * margin - idWidth - gap), y(160));
    placeId(IDC_LIST_ID, width - margin - idWidth, top, idWidth, y(12));
    top += y(17);

    // The table's filters, a label over each drop list, as many to a line as fit.
    if (!this->m_filters.empty()) {
        int left = margin;

        for (std::unique_ptr<Filter>& filter : this->m_filters) {
            const int filterWidth = x(filter->width);

            if (left > margin && left + filterWidth > width - margin) {
                left = margin;
                top += y(25);
            }

            place(&filter->label, left, top, filterWidth, y(8));

            if (filter->kind == FILTERKIND_CHOICE) {
                place(&filter->combo, left, top + y(9), filterWidth, y(200));
            } else {
                // [from] To [to]
                const int edit = (filterWidth - x(16)) / 2;
                place(&filter->from, left, top + y(9), edit, y(12));
                place(&filter->toLabel, left + edit, top + y(11), x(16), y(8));
                place(&filter->to, left + edit + x(16), top + y(9), edit, y(12));
            }

            left += filterWidth + x(6);
        }

        top += y(27);
    }

    // The shared filter buttons: Clear Filters and the IDs box on the left, the rest on the right.
    placeId(IDC_LIST_CLEAR, margin, top, x(48), buttonHeight);
    placeId(IDC_LIST_IDS_ONLY, margin + x(52), top + y(2), x(116), y(10));
    int right = width - margin;
    right -= x(34);
    placeId(IDC_LIST_APPLY, right, top, x(34), buttonHeight);
    right -= gap + x(44);
    placeId(IDC_LIST_SQL_WHERE, right, top, x(44), buttonHeight);
    right -= gap + x(40);
    placeId(IDC_LIST_FLAG_FILTER, right, top, x(40), buttonHeight);
    right -= gap + x(36);
    placeId(IDC_LIST_MODIFIED, right, top + y(1), x(36), y(12));
    right -= x(42);
    placeId(IDC_LIST_MODIFIED_LABEL, right, top + y(3), x(40), y(8));
    top += buttonHeight + y(4);

    // From the bottom: History, Validate and the selecting buttons.
    int bottom = client.Height() - y(6) - buttonHeight;
    placeId(IDC_LIST_HISTORY, margin, bottom, x(40), buttonHeight);
    placeId(IDC_LIST_VALIDATE, margin + x(44), bottom, x(48), buttonHeight);
    right = width - margin - x(34);
    placeId(IDCANCEL, right, bottom, x(34), buttonHeight);
    right -= gap + x(36);
    placeId(IDC_LIST_SELECT, right, bottom, x(36), buttonHeight);
    right -= gap + x(50);
    placeId(IDC_LIST_SELECT_NONE, right, bottom, x(50), buttonHeight);

    if (this->m_selecting) {
        bottom -= y(11);
        placeId(IDC_LIST_SELECTING, margin, bottom, width - 2 * margin, y(8));
    }

    // The preview and the table's helpers.
    bottom -= y(4) + buttonHeight;
    placeId(IDC_LIST_PREVIEW_LABEL, margin, bottom + y(3), x(48), y(8));
    placeId(IDC_LIST_PREVIEW, margin + x(50), bottom, x(40), buttonHeight);
    int left = margin + x(50) + x(40) + x(8);

    for (std::unique_ptr<Helper>& helper : this->m_helpers) {
        place(&helper->button, left, bottom, x(helper->width), buttonHeight);
        left += x(helper->width) + gap;
    }

    // The record buttons.
    bottom -= y(4) + buttonHeight;
    left = margin;

    for (int id : { IDC_LIST_ADD, IDC_LIST_EDIT, IDC_LIST_COPY, IDC_LIST_DELETE, IDC_LIST_EXPORT, IDC_LIST_IMPORT }) {
        placeId(id, left, bottom, x(44), buttonHeight);
        left += x(44) + gap;
    }

    // The query's line, then the rows above it.
    bottom -= y(3) + y(10);
    placeId(IDC_LIST_STATUS, margin, bottom, width - 2 * margin, y(10));
    placeId(IDC_LIST_ROWS, margin, top, width - 2 * margin, std::max(y(20), bottom - y(2) - top));

    if (defer) {
        EndDeferWindowPos(defer);
    }

    this->Invalidate();
}

void CDbListDlg::OnSize(UINT type, int cx, int cy) {
    CDialog::OnSize(type, cx, cy);

    if (type != SIZE_MINIMIZED) {
        this->Layout();
    }
}

void CDbListDlg::OnGetMinMaxInfo(MINMAXINFO* info) {
    CDialog::OnGetMinMaxInfo(info);

    if (this->m_minimumSize.cx > 0) {
        info->ptMinTrackSize.x = this->m_minimumSize.cx;
        info->ptMinTrackSize.y = this->m_minimumSize.cy;
    }
}

// ---- The query

const std::string& CDbListDlg::GetShownExpression(const Column& column) const {
    const bool idsOnly = this->IsDlgButtonChecked(IDC_LIST_IDS_ONLY) != 0;
    return idsOnly && !column.idExpression.empty() ? column.idExpression : column.expression;
}

bool CDbListDlg::BuildQuery(MySqlConnection& connection, DbQuery& query, std::string& error) {
    std::vector<std::string> searched;

    for (const Column& column : this->m_columns) {
        const std::string& expression = this->GetShownExpression(column);
        query.AddColumn(expression);

        if (column.searched) {
            searched.push_back(expression);
        }
    }

    CString idText;
    this->GetDlgItemText(IDC_LIST_ID, idText);
    const int64_t id = _ttoi64(idText);

    if (id) {
        query.AddCondition(DbEquals(this->m_table->Qualify(this->m_table->GetKeyColumn()), id));
    }

    query.AddCondition(DbMatchText(connection, searched,
        GetWindowTextUtf8(this->GetDlgItem(IDC_LIST_FILTER)->GetSafeHwnd())));

    for (std::unique_ptr<Filter>& filter : this->m_filters) {
        query.AddCondition(this->GetFilterCondition(*filter));
    }

    if (!this->m_sqlWhere.empty()) {
        query.AddCondition("(" + this->m_sqlWhere + ")");
    }

    // Modified By: the rows the change log has that user changing.
    const std::string modifiedBy = GetWindowTextUtf8(this->GetDlgItem(IDC_LIST_MODIFIED)->GetSafeHwnd());

    if (modifiedBy.find_first_not_of(" \t") != std::string::npos) {
        std::vector<int64_t> keys;
        std::string logError;

        if (!WowEditFindModifiedBy(this->m_database, this->m_tableName, modifiedBy, keys, logError)) {
            error = "Modified By: the change log cannot be read: " + logError;
            return false;
        }

        std::string condition = keys.empty() ? std::string("FALSE")
                                              : this->m_table->Qualify(this->m_table->GetKeyColumn()) + " IN (";

        for (size_t i = 0; i < keys.size(); i++) {
            char key[32];
            snprintf(key, sizeof(key), "%s%lld", i ? "," : "", keys[i]);
            condition += key;
        }

        query.AddCondition(keys.empty() ? condition : condition + ")");
    }

    const size_t sort = static_cast<size_t>(this->m_sortColumn) < this->m_columns.size() ? this->m_sortColumn : 0;
    query.SetOrder(this->GetShownExpression(this->m_columns[sort]), this->m_sortDescending);
    return true;
}

int CDbListDlg::FindRow(int64_t id) const {
    for (size_t i = 0; i < this->m_rows.GetNumRows(); i++) {
        if (this->m_rows.GetInt(i, 0) == id) {
            return static_cast<int>(i);
        }
    }

    return -1;
}

void CDbListDlg::Refresh(int64_t select) {
    if (!this->m_table) {
        return;
    }

    std::vector<int64_t> keep = this->GetSelectedIds();

    if (select) {
        keep.assign(1, select);
    }

    CWaitCursor wait;
    std::string where;
    std::string error;
    const bool ok = WowEditDbRun(this->m_database, DBACCESS_READ, error,
        [&](MySqlConnection& connection, std::string& failure) {
            DbQuery query(*this->m_table);

            if (!this->BuildQuery(connection, query, failure)) {
                return false;
            }

            where = query.GetWhere();

            if (!query.Run(connection, this->m_rows, failure)) {
                failure = "The query failed: " + failure;
                return false;
            }

            return true;
        });

    if (!ok) {
        this->m_rows.Clear();
    }

    this->m_list.SetItemState(-1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    this->m_list.SetItemCountEx(static_cast<int>(this->m_rows.GetNumRows()), 0);
    this->m_list.Invalidate();

    // The rows' sort arrow.
    CHeaderCtrl* header = this->m_list.GetHeaderCtrl();

    for (int i = 0; header && i < header->GetItemCount(); i++) {
        HDITEM item = {};
        item.mask = HDI_FORMAT;
        header->GetItem(i, &item);
        item.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);

        if (i == this->m_sortColumn) {
            item.fmt |= this->m_sortDescending ? HDF_SORTDOWN : HDF_SORTUP;
        }

        header->SetItem(i, &item);
    }

    // The selection back, on the first row kept.
    bool first = true;

    for (int64_t id : keep) {
        const int row = this->FindRow(id);

        if (row >= 0) {
            this->m_list.SetItemState(row, LVIS_SELECTED | (first ? LVIS_FOCUSED : 0), LVIS_SELECTED | LVIS_FOCUSED);

            if (first) {
                this->m_list.EnsureVisible(row, FALSE);
            }

            first = false;
        }
    }

    // "9 records where ...", as Blizzard's lists show the query.
    CString status;

    if (!ok) {
        status = Utf8ToCString(error);
        ::MessageBeep(MB_ICONWARNING);
    } else if (this->m_byParent) {
        status.Format(_T("%u records selected by parent"), static_cast<uint32_t>(this->m_rows.GetNumRows()));
    } else {
        status.Format(_T("%u records"), static_cast<uint32_t>(this->m_rows.GetNumRows()));

        if (!where.empty()) {
            status += _T(" where ") + Utf8ToCString(where);
        }
    }

    this->SetDlgItemText(IDC_LIST_STATUS, status);
    this->UpdateButtons();
}

void CDbListDlg::RememberFilter(const CString& text) {
    CString trimmed = text;

    if (trimmed.Trim().IsEmpty()) {
        return;
    }

    std::vector<CString>& history = s_filterHistory[this->m_tableName];
    history.erase(std::remove(history.begin(), history.end(), text), history.end());
    history.insert(history.begin(), text);

    if (history.size() > MAX_FILTER_HISTORY) {
        history.resize(MAX_FILTER_HISTORY);
    }

    CComboBox* filter = static_cast<CComboBox*>(this->GetDlgItem(IDC_LIST_FILTER));
    const int found = filter->FindStringExact(-1, text);

    if (found >= 0) {
        filter->DeleteString(found);
    }

    filter->InsertString(0, text);
    filter->SetWindowText(text);
}

std::vector<int64_t> CDbListDlg::GetSelectedIds() const {
    std::vector<int64_t> ids;

    if (!this->m_list.GetSafeHwnd()) {
        return ids;
    }

    for (int row = this->m_list.GetNextItem(-1, LVNI_SELECTED); row >= 0;
         row = this->m_list.GetNextItem(row, LVNI_SELECTED)) {
        if (static_cast<size_t>(row) < this->m_rows.GetNumRows()) {
            ids.push_back(this->m_rows.GetInt(row, 0));
        }
    }

    return ids;
}

void CDbListDlg::UpdateButtons() {
    const UINT selected = this->m_list.GetSafeHwnd() ? this->m_list.GetSelectedCount() : 0;
    this->GetDlgItem(IDC_LIST_EDIT)->EnableWindow(selected == 1);
    this->GetDlgItem(IDC_LIST_COPY)->EnableWindow(selected == 1);
    this->GetDlgItem(IDC_LIST_DELETE)->EnableWindow(selected >= 1);
    this->GetDlgItem(IDC_LIST_SELECT)->EnableWindow(selected == 1);
}

// ---- The filters

void CDbListDlg::OnApply() {
    // What is typed in the searchable drop lists counts too.
    for (std::unique_ptr<Filter>& filter : this->m_filters) {
        if (filter->kind == FILTERKIND_CHOICE && filter->searchable) {
            this->SettleChoice(*filter, false);
        }
    }

    CString text;
    this->GetDlgItemText(IDC_LIST_FILTER, text);
    this->RememberFilter(text);
    this->m_byParent = false;
    this->Refresh();
}

// Enter: the default button, Filter (another button with the focus takes Enter itself).
void CDbListDlg::OnOK() {
    this->OnApply();
}

void CDbListDlg::OnClearFilters() {
    this->SetDlgItemText(IDC_LIST_FILTER, _T(""));
    this->SetDlgItemText(IDC_LIST_ID, _T(""));
    this->SetDlgItemText(IDC_LIST_MODIFIED, _T(""));

    for (std::unique_ptr<Filter>& filter : this->m_filters) {
        this->ClearFilter(*filter);
    }

    this->m_sqlWhere.clear();
    this->SetDlgItemText(IDC_LIST_SQL_WHERE, _T("SQL Where"));
    this->m_byParent = false;
    this->Refresh();
}

void CDbListDlg::OnIdsOnly() {
    this->Refresh();
}

void CDbListDlg::OnSqlWhere() {
    CDbTextPromptDlg prompt(this, _T("SQL Where"),
        _T("The rows where (SQL over the table's columns, with the other filters; empty for none):"), this->m_sqlWhere);

    if (prompt.DoModal() != IDOK) {
        return;
    }

    this->m_sqlWhere = prompt.GetText();
    // Shows it is on.
    this->SetDlgItemText(IDC_LIST_SQL_WHERE, this->m_sqlWhere.empty() ? _T("SQL Where") : _T("SQL Where *"));
    this->m_byParent = false;
    this->Refresh();
}

BOOL CDbListDlg::OnCommand(WPARAM wParam, LPARAM lParam) {
    const UINT id = LOWORD(wParam);
    const UINT code = HIWORD(wParam);

    Filter* filter = id >= IDC_LIST_CUSTOM_FIRST && id <= IDC_LIST_CUSTOM_LAST ? this->FindChoiceFilter(id) : nullptr;

    if (filter && !this->m_fillingChoices) {
        bool apply = false;

        if (!filter->searchable) {
            // A table's filter applies when chosen.
            if (code == CBN_SELCHANGE) {
                filter->chosen = std::max(0, filter->combo.GetCurSel());
                apply = true;
            }
        } else if (code == CBN_EDITCHANGE) {
            // Typing: the list narrows to the choices containing the text, open under it.
            CString text;
            filter->combo.GetWindowText(text);
            const DWORD selection = filter->combo.GetEditSel();
            this->FillChoices(*filter, text);
            this->m_fillingChoices = true;
            filter->combo.ShowDropDown(filter->combo.GetCount() > 0);
            filter->combo.SetWindowText(text);
            filter->combo.SetEditSel(LOWORD(selection), HIWORD(selection));
            this->m_fillingChoices = false;
            // Opening the list hides the cursor until the mouse moves.
            SetCursor(LoadCursor(nullptr, IDC_ARROW));
        } else if (code == CBN_SELENDOK || code == CBN_KILLFOCUS) {
            // Picked, or left: the choice it names, or back to the one in force.
            apply = this->SettleChoice(*filter, code == CBN_SELENDOK);
        }

        if (apply) {
            this->m_byParent = false;
            this->Refresh();
        }

        return TRUE;
    }

    if (id >= IDC_LIST_HELPER_FIRST && id <= IDC_LIST_HELPER_LAST && code == BN_CLICKED) {
        this->OnHelperButton(id);
        return TRUE;
    }

    return CDialog::OnCommand(wParam, lParam);
}

void CDbListDlg::OnColumnClick(NMHDR* header, LRESULT* result) {
    const NMLISTVIEW* view = reinterpret_cast<NMLISTVIEW*>(header);
    *result = 0;

    if (view->iSubItem == this->m_sortColumn) {
        this->m_sortDescending = !this->m_sortDescending;
    } else {
        this->m_sortColumn = view->iSubItem;
        this->m_sortDescending = false;
    }

    this->Refresh();
}

// ---- The rows

void CDbListDlg::OnGetDispInfo(NMHDR* header, LRESULT* result) {
    LVITEM& item = reinterpret_cast<NMLVDISPINFO*>(header)->item;
    *result = 0;

    if ((item.mask & LVIF_TEXT) && item.pszText && item.cchTextMax > 0) {
        if (static_cast<size_t>(item.iItem) < this->m_rows.GetNumRows()
            && static_cast<size_t>(item.iSubItem) < this->m_rows.GetNumColumns()) {
            Utf8ToAnsiBuffer(this->m_rows.Get(item.iItem, item.iSubItem), item.pszText, item.cchTextMax);
        } else {
            item.pszText[0] = '\0';
        }
    }
}

void CDbListDlg::OnItemChanged(NMHDR* header, LRESULT* result) {
    *result = 0;
    this->UpdateButtons();

    if (this->m_hasPreview && this->IsDlgButtonChecked(IDC_LIST_PREVIEW)) {
        const std::vector<int64_t> ids = this->GetSelectedIds();

        if (ids.size() == 1) {
            this->ShowPreview(ids[0]);
        }
    }
}

void CDbListDlg::OnActivateRow(NMHDR* header, LRESULT* result) {
    *result = 0;

    if (this->m_list.GetSelectedCount() != 1) {
        return;
    }

    if (this->m_selecting) {
        this->OnSelectRow();
    } else {
        this->OnEdit();
    }
}

void CDbListDlg::OnPreview() {
    const std::vector<int64_t> ids = this->GetSelectedIds();

    if (this->IsDlgButtonChecked(IDC_LIST_PREVIEW) && ids.size() == 1) {
        this->ShowPreview(ids[0]);
    }
}

// ---- The records

bool CDbListDlg::EditRecord(DbRecord& record, bool isNew) {
    CDbRecordDlg editor(this, this->m_database, record, isNew);
    return editor.DoModal() == IDOK;
}

void CDbListDlg::EditAndRefresh(DbRecord& record, bool isNew) {
    if (this->EditRecord(record, isNew)) {
        this->Refresh(record.GetId());
    }
}

void CDbListDlg::OnAdd() {
    DbRecord record(*this->m_table);
    record.SetDefaults();
    int64_t id = -1;
    std::string error;
    WowEditDbRun(this->m_database, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
        id = DbGetNextId(connection, *this->m_table, failure);
        return id >= 0;
    });

    if (id < 0) {
        WowEditDbReport(this, _T("No ID for a new row:"), error);
        return;
    }

    record.SetId(id);
    this->EditAndRefresh(record, true);
}

void CDbListDlg::OnEdit() {
    const std::vector<int64_t> ids = this->GetSelectedIds();

    if (ids.size() != 1) {
        return;
    }

    DbRecord record(*this->m_table);
    std::string error;

    if (!WowEditDbRun(this->m_database, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
            return record.Load(connection, ids[0], failure);
        })) {
        WowEditDbReport(this, _T("The row ") + FormatId(ids[0]) + _T(" cannot be read:"),
            error.empty() ? "It is no longer in the table." : error);
        this->Refresh();
        return;
    }

    this->EditAndRefresh(record, false);
}

// The row with a new ID, opened in its editor as a new row: saved, it is added.
void CDbListDlg::OnCopy() {
    const std::vector<int64_t> ids = this->GetSelectedIds();

    if (ids.size() != 1) {
        return;
    }

    DbRecord record(*this->m_table);
    int64_t id = -1;
    std::string error;
    WowEditDbRun(this->m_database, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
        if (!record.Load(connection, ids[0], failure)) {
            if (failure.empty()) {
                failure = "It is no longer in the table.";
            }

            return false;
        }

        id = DbGetNextId(connection, *this->m_table, failure);
        return id >= 0;
    });

    if (id < 0) {
        WowEditDbReport(this, _T("The row ") + FormatId(ids[0]) + _T(" cannot be copied:"), error);
        return;
    }

    record.Detach();
    record.SetId(id);
    this->EditAndRefresh(record, true);
}

void CDbListDlg::OnDelete() {
    const std::vector<int64_t> ids = this->GetSelectedIds();

    if (ids.empty()) {
        return;
    }

    CString list;

    for (size_t i = 0; i < ids.size() && i < 10; i++) {
        list += (i ? _T(", ") : _T("")) + FormatId(ids[i]);
    }

    if (ids.size() > 10) {
        list += _T(", ...");
    }

    CString question;
    question.Format(_T("Delete %u %s from %s (%s)?\n\nThis cannot be undone."), static_cast<uint32_t>(ids.size()),
        ids.size() == 1 ? _T("row") : _T("rows"), static_cast<LPCTSTR>(Utf8ToCString(this->m_tableName)),
        static_cast<LPCTSTR>(list));

    if (this->MessageBox(question, _T("WowEdit"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        return;
    }

    std::string error;
    // The rows as they were, for the change log.
    CWowEditChange change(CStringToUtf8(WowEditGetTableTitle(this->m_database, this->m_tableName)) + ": Delete");

    if (!WowEditDbRun(this->m_database, DBACCESS_WRITE, error, [&](MySqlConnection& connection, std::string& failure) {
            for (int64_t id : ids) {
                DbRecord record(*this->m_table);

                if (record.Load(connection, id, failure)) {
                    change.AddDelete(this->m_database, record);
                } else if (!failure.empty()) {
                    return false;
                }
            }

            return DbDeleteRows(connection, *this->m_table, ids, nullptr, failure);
        })) {
        WowEditDbReport(this, _T("The rows could not be deleted:"), error);
    } else {
        change.Write(this);
    }

    this->Refresh();
}

// ---- History and Validate

void CDbListDlg::OnHistory() {
    const std::vector<int64_t> ids = this->GetSelectedIds();
    const CString title = WowEditGetTableTitle(this->m_database, this->m_tableName);
    CString caption = title;

    if (ids.size() == 1) {
        caption = WowEditRowName(this->m_database, this->m_tableName, ids[0]);
    } else if (!ids.empty()) {
        caption.Format(_T("%u %s rows"), static_cast<uint32_t>(ids.size()), static_cast<LPCTSTR>(title));
    }

    CHistoryDlg history(this, caption, { HistoryTarget{ this->m_database, this->m_tableName, ids } });
    history.DoModal();
}

void CDbListDlg::ValidateRows(const std::vector<int64_t>& ids, const CString& what) {
    std::vector<ValidationIssue> issues;
    std::string error;
    CWaitCursor wait;

    if (!WowEditDbRun(this->m_database, DBACCESS_READ, error, [&](MySqlConnection& connection, std::string& failure) {
            return WowEditValidateRows(connection, this->m_database, *this->m_table, ids, issues, failure);
        })) {
        WowEditDbReport(this, _T("The rows could not be validated:"), error);
        return;
    }

    CValidationDlg::Show(this, what, std::move(issues), ids.size(), [this](const ValidationIssue& issue) {
        int row = this->FindRow(issue.key);

        // Filtered out: the row alone.
        if (row < 0) {
            this->OnClearFilters();
            this->SetDlgItemText(IDC_LIST_ID, FormatId(issue.key));
            this->Refresh();
            row = this->FindRow(issue.key);
        }

        if (row >= 0) {
            this->m_list.SetItemState(-1, 0, LVIS_SELECTED);
            this->m_list.SetItemState(row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            this->m_list.EnsureVisible(row, FALSE);
        }
    });
}

// The button: the selected rows (all those listed with none selected).
void CDbListDlg::OnValidate() {
    std::vector<int64_t> ids = this->GetSelectedIds();
    const CString title = WowEditGetTableTitle(this->m_database, this->m_tableName);

    if (ids.empty()) {
        for (size_t i = 0; i < this->m_rows.GetNumRows(); i++) {
            ids.push_back(this->m_rows.GetInt(i, 0));
        }
    }

    CString what;
    what.Format(_T("%u %s rows"), static_cast<uint32_t>(ids.size()), static_cast<LPCTSTR>(title));
    this->ValidateRows(ids, ids.size() == 1 ? WowEditRowName(this->m_database, this->m_tableName, ids[0]) : what);
}

void CDbListDlg::OnValidateDropDown(NMHDR* header, LRESULT* result) {
    *result = 0;
    enum { VALIDATE_SELECTED = 1, VALIDATE_LISTED = 2 };
    CMenu menu;
    menu.CreatePopupMenu();
    menu.AppendMenu(MF_STRING | (this->m_list.GetSelectedCount() ? 0 : MF_GRAYED), VALIDATE_SELECTED,
        _T("Validate Selected"));
    menu.AppendMenu(MF_STRING | (this->m_rows.GetNumRows() ? 0 : MF_GRAYED), VALIDATE_LISTED,
        _T("Validate All Listed"));
    CRect button;
    this->GetDlgItem(IDC_LIST_VALIDATE)->GetWindowRect(&button);
    const UINT choice = menu.TrackPopupMenu(TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_NONOTIFY, button.left,
        button.bottom, this);

    if (choice == VALIDATE_SELECTED) {
        this->OnValidate();
    } else if (choice == VALIDATE_LISTED) {
        std::vector<int64_t> ids;

        for (size_t i = 0; i < this->m_rows.GetNumRows(); i++) {
            ids.push_back(this->m_rows.GetInt(i, 0));
        }

        CString what;
        what.Format(_T("%u %s rows"), static_cast<uint32_t>(ids.size()),
            static_cast<LPCTSTR>(WowEditGetTableTitle(this->m_database, this->m_tableName)));
        this->ValidateRows(ids, what);
    }
}

// ---- Selecting for another tool

void CDbListDlg::FinishSelecting(int64_t id) {
    this->m_selectedId = id;
    this->EndDialog(IDOK);
}

void CDbListDlg::OnSelectRow() {
    const std::vector<int64_t> ids = this->GetSelectedIds();

    if (this->m_selecting && ids.size() == 1) {
        this->FinishSelecting(ids[0]);
    }
}

void CDbListDlg::OnSelectNone() {
    if (this->m_selecting) {
        this->FinishSelecting(0);
    }
}

// ---- Closing

void CDbListDlg::Close() {
    if (this->m_browser) {
        this->DestroyWindow();
    } else {
        this->EndDialog(IDCANCEL);
    }
}

// Cancel, Esc or the close box.
void CDbListDlg::OnCancel() {
    this->Close();
}

void CDbListDlg::PostNcDestroy() {
    CDialog::PostNcDestroy();
    s_browsers.erase(std::remove(s_browsers.begin(), s_browsers.end(), this), s_browsers.end());

    if (this->m_browser) {
        delete this;
    }
}
