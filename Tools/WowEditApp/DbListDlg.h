#ifndef TOOLS_WOWEDITAPP_DBLISTDLG_H
#define TOOLS_WOWEDITAPP_DBLISTDLG_H

// WowEdit application: a table's list window, after Blizzard's (the ItemAppearance and CreatureDisplayInfo lists of
// their later tools, the Item List and Creature Spells of the early WoWEdit): one window shared by every table, which
// a table's own list (CSpellListDlg...) extends with its columns, its filters and its helpers. From the top:
//
//   Filter: [text, with its history]                         ID: [   ]   the text in any searched column ('*' any
//                                                                        text, '?' one character); the ID exactly
//   [the table's own filters: a label over a drop list or a range each]  AddChoiceFilter, AddRangeFilter
//   [Clear Filters] [x Show IDs Only for Foreign Keys] Modified By: [ ] [Flag Filter] [SQL Where] [Filter]
//                                                      (the rows a user changed, by the change log: ChangeLog.h)
//   | ID | the table's columns ...                                       AddColumn, AddTableColumn, AddReferenceColumn
//   9 records where (...)                                                the query that gave the rows, as it ran
//   [Add] [Edit] [Copy] [Delete] [Export] [Import]
//   Show Preview: [Preview]   [the table's helpers]                      EnablePreview, AddHelperButton
//                                          Selecting for <tool>          only when another tool asked for a row
//   [History] [Validate v]                 [Select None] [Select] [Cancel]   (Select* and Cancel: the same)
//
// Two ways out:
//   - browsing (WowEditShowList, Spells > Spells): a modeless window; Edit (or a double click) opens the row's editor,
//     Add, Copy and Delete change the table.
//   - selecting for another tool (WowEditPickRecord): modal, "Selecting for <tool>", opened on the tool's current row
//     ("1 records selected by parent"); Select (or a double click) gives the row, Select None gives 0.
//
// Every query goes through the database object interface (Tools/DbObject): the columns are SQL expressions over the
// table's columns, the filters conditions (DbQuery.h). A reference column shows the referenced row's name (a
// subquery, DbLookup), or its ID with Show IDs Only for Foreign Keys. A row's editor is CDbRecordDlg (every column)
// until the table has its own (EditRecord).
//
// History shows the selected rows' change log (the whole table's with none selected: HistoryDlg.h). Validate checks
// the selected rows (ValidationDlg.h); its drop-down checks all the rows listed instead. Add, Copy, Delete and the
// row editor's saves go to the change log.
//
// Not there yet (shown disabled, as the editor's other pending commands): Flag Filter, Export and Import, and the
// preview where a table has none.
//
// A table's list: derive from CDbListDlg, set the columns, filters and helpers up in OnInitList, and name it in
// DbTables.cpp's list windows. docs/DbEditing.md walks through it.

#include "StdAfx.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "Tools/DbObject/DbQuery.h"

struct DbEnum;

// A choice of a table's own filter: its text, and the condition it adds (empty: no filter).
struct DbListChoice {
    CString text;
    std::string condition;
};

class CDbListDlg : public CDialog {
    public:
    CDbListDlg(int32_t database, const std::string& table);
    ~CDbListDlg() override;

    // Browsing: a modeless window owned by 'owner', deleted when closed.
    bool CreateBrowser(CWnd* owner);
    // Selecting for another tool: modal. True when a row was chosen (id; 0 for Select None).
    bool Select(CWnd* parent, const CString& selectingFor, int64_t& id);

    int32_t GetDatabase() const {
        return this->m_database;
    }
    const std::string& GetTableName() const {
        return this->m_tableName;
    }
    // The browsing window of the table, if one is open.
    static CDbListDlg* FindBrowser(int32_t database, const std::string& table);

    protected:
    // ---- A table's list sets itself up here, with the database open (it may read other tables for its filters).
    // The ID column is there already. The base shows the row's name (WowEditGetDisplay). False with the reason to
    // give up.
    virtual bool OnInitList(MySqlConnection& connection, const DbTable& table, std::string& error);

    // A column: an SQL expression over the table (DbTable::Qualify names its columns), its width in dialog units.
    // 'searched': the filter text matches it.
    void AddColumn(const CString& title, const std::string& expression, int width, int format = LVCFMT_LEFT,
        bool searched = false);
    // A column of the table, as it is. False when the table has no such column (the list goes on without it).
    bool AddTableColumn(const CString& title, const std::string& column, int width, int format = LVCFMT_LEFT,
        bool searched = false);
    // A column referring to another table (DbTables.h): the referenced row's name, or its ID with Show IDs Only for
    // Foreign Keys.
    bool AddReferenceColumn(MySqlConnection& connection, const CString& title, const std::string& column, int width,
        bool searched = false);
    // An enumerated column by its readable names (DbEnums.h), or its number with Show IDs Only for Foreign Keys.
    bool AddEnumColumn(const CString& title, const std::string& column, const DbEnum& values, int width);
    // The table's own filter: a label over a drop list, "-NONE-" first. Applies when chosen. A long one (more than
    // SEARCHABLE_CHOICES) can be searched: typing narrows the list to the choices containing the text, anywhere in
    // them, ignoring case; a choice is taken when picked, on Enter, or when the text is a choice's whole name.
    void AddChoiceFilter(const CString& label, const std::vector<DbListChoice>& choices, int width = 90);
    // A range: a label over "[from] To [to]" (the old Item List's Level), each end optional; 'expression' between
    // them, inclusive. Applies with Filter (or Enter).
    void AddRangeFilter(const CString& label, const std::string& expression, int width = 60);
    // A helper button, after the preview; its command comes to OnHelperButton.
    UINT AddHelperButton(const CString& text, int width = 60);
    // The table has a preview: the Preview button shows the selected row (ShowPreview).
    void EnablePreview() {
        this->m_hasPreview = true;
    }

    // ---- What the table's list does.
    // Edits the row (loaded, or new: the defaults, or a copy, with a free ID). The default editor shows every column.
    // True when it saved the row.
    virtual bool EditRecord(DbRecord& record, bool isNew);
    virtual void OnHelperButton(UINT id) {
    }
    virtual void ShowPreview(int64_t id) {
    }

    // The keys of the selected rows, in list order.
    std::vector<int64_t> GetSelectedIds() const;
    // Runs the query again; selects 'select' when it is in the rows, else keeps the selection.
    void Refresh(int64_t select = 0);
    const DbTable& GetTable() const {
        return *this->m_table;
    }

    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    void PostNcDestroy() override;
    BOOL OnCommand(WPARAM wParam, LPARAM lParam) override;
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg void OnApply();
    afx_msg void OnClearFilters();
    afx_msg void OnIdsOnly();
    afx_msg void OnSqlWhere();
    afx_msg void OnAdd();
    afx_msg void OnEdit();
    afx_msg void OnCopy();
    afx_msg void OnDelete();
    afx_msg void OnPreview();
    afx_msg void OnSelectRow();
    afx_msg void OnSelectNone();
    afx_msg void OnHistory();
    afx_msg void OnValidate();
    afx_msg void OnValidateDropDown(NMHDR* header, LRESULT* result);
    afx_msg void OnGetDispInfo(NMHDR* header, LRESULT* result);
    afx_msg void OnItemChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnActivateRow(NMHDR* header, LRESULT* result);
    afx_msg void OnColumnClick(NMHDR* header, LRESULT* result);
    DECLARE_MESSAGE_MAP()

    private:
    struct Column {
        CString title;
        std::string expression;
        std::string idExpression; // a reference's ID, shown with Show IDs Only for Foreign Keys
        int width;
        int format;
        bool searched;
    };

    enum FILTERKIND {
        FILTERKIND_CHOICE,
        FILTERKIND_RANGE,
    };

    struct Filter {
        FILTERKIND kind;
        CString labelText;
        std::vector<DbListChoice> choices; // a choice
        bool searchable = false;
        int chosen = 0; // the choice in force (0: -NONE-)
        std::string expression; // a range
        int width;
        CStatic label;
        CComboBox combo;
        CEdit from;
        CStatic toLabel;
        CEdit to;
    };

    // The condition the filter adds; empty for none.
    std::string GetFilterCondition(Filter& filter) const;
    void ClearFilter(Filter& filter);
    Filter* FindChoiceFilter(UINT comboId);
    // A searchable choice's list: the choices containing 'text' (all of them for empty text).
    void FillChoices(Filter& filter, const CString& text);
    // A searchable choice settled: the item picked from its list ('picked'), else the choice its text names, else
    // back to the one in force. True when the choice changed.
    bool SettleChoice(Filter& filter, bool picked);
    // The choice in force, shown (and the whole list back).
    void ShowChoice(Filter& filter);
    bool m_fillingChoices = false;

    struct Helper {
        CString text;
        int width;
        CButton button;
    };

    bool Initialize();
    void CreateCustomControls();
    void Layout();
    void UpdateButtons();
    void FinishSelecting(int64_t id);
    void Close();
    const std::string& GetShownExpression(const Column& column) const;
    bool BuildQuery(MySqlConnection& connection, DbQuery& query, std::string& error);
    void RememberFilter(const CString& text);
    int FindRow(int64_t id) const;
    // A row's editor, then the list again, on the saved row.
    void EditAndRefresh(DbRecord& record, bool isNew);
    // Validate: these rows' checks, in the Validation window.
    void ValidateRows(const std::vector<int64_t>& ids, const CString& what);

    int32_t m_database;
    std::string m_tableName;
    const DbTable* m_table = nullptr;
    std::vector<Column> m_columns;
    std::vector<std::unique_ptr<Filter>> m_filters;
    std::vector<std::unique_ptr<Helper>> m_helpers;
    bool m_hasPreview = false;
    std::string m_sqlWhere;
    int m_sortColumn = 0;
    bool m_sortDescending = false;

    CListCtrl m_list;
    DbRows m_rows;
    CString m_dispText;

    // Selecting for another tool.
    bool m_selecting = false;
    CString m_selectingFor;
    int64_t m_parentId = 0;
    bool m_byParent = false; // the rows are the parent's row, not yet filtered otherwise
    int64_t m_selectedId = 0;

    bool m_browser = false;
    bool m_ready = false;
    CSize m_minimumSize;
};

#endif
