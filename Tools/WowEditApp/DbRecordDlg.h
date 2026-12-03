#ifndef TOOLS_WOWEDITAPP_DBRECORDDLG_H
#define TOOLS_WOWEDITAPP_DBRECORDDLG_H

// WowEdit application: a row's editor showing every column of its table, the one a list's Edit, Add and Copy open
// (CDbListDlg::EditRecord) until the table has an editor of its own. A field selected in the list is edited below it
// (a number checked against the column's type when another field is chosen or on Save: decimal, or 0x hexadecimal
// for flags); an enumerated field shows its value's name (DbEnums.h); a field referring to another table
// (DbTables.h) shows that row's name and picks another through the table's list (Pick..., "Selecting for Spell 133:
// effectTriggerSpell_0").
//
// Blizzard's editors track their unsaved changes: a changed field shows in blue until it is saved, and back as it was
// when its value is (typed back, or Revert). Save writes the changed columns (a new row: every column,
// DbRecord::Insert) and stays open; Save and Close, then closes; Close (Escape, the close box) with unsaved changes
// asks as theirs does: "This record contains unsaved changes. Do you want to save now?" (Save, Discard Changes,
// Cancel). Each save goes to the change log (ChangeLog.h). Wiki, History and Validate, at the bottom left as in their
// editors: History shows the row's change log (HistoryDlg.h), Validate checks the row as edited (ValidationDlg.h);
// Wiki is not there yet.
//
// The value is edited in a Unicode edit box: the database's text is UTF-8, which the ANSI windows of the application
// could not all hold.

#include "StdAfx.h"
#include <cstdint>
#include <string>
#include <vector>
#include "Tools/DbObject/DbObject.h"

struct DbEnum;

class CDbRecordDlg : public CDialog {
    public:
    CDbRecordDlg(CWnd* parent, int32_t database, DbRecord& record, bool isNew);

    protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnSave();
    afx_msg void OnRevert();
    afx_msg void OnHistory();
    afx_msg void OnValidate();
    afx_msg void OnCustomDrawFields(NMHDR* header, LRESULT* result);
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg void OnFieldChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnPick();
    DECLARE_MESSAGE_MAP()

    private:
    struct Child {
        HWND window;
        CRect rect;
    };

    void CreateValueEdit();
    // The edit box's text into the field shown. False (said in a message box) when it does not fit the column.
    bool CommitValue();
    void ShowField(int column);
    void UpdateRow(int column);
    // The referenced row's name, read again.
    void LookUpReference(int column);
    bool LookUpReferences(MySqlConnection& connection, int first, int last, std::string& error);
    CString GetCaption(const std::string& name) const;
    // Writes the row and logs it. False (said) when it could not.
    bool Save();
    // The edit box's text differs from its field's value.
    bool IsEditing() const;
    void UpdateRevert();

    int32_t m_database;
    DbRecord& m_record;
    bool m_isNew;
    bool m_savedOnce = false; // a Save wrote the row: the list refreshes even when closed with Close
    std::string m_name; // the row's, for the caption
    CListCtrl m_fields;
    HWND m_value = nullptr;
    int m_current = -1;
    bool m_currentLf = false; // the field's text breaks lines with \n alone: given back so
    bool m_reselecting = false;
    std::vector<const char*> m_targets; // per column, the referenced table or null
    std::vector<const DbEnum*> m_enums; // per column, its values' names or null
    std::vector<CString> m_references; // per column, the referenced row's name

    std::vector<Child> m_children;
    CSize m_initialClient;
    CSize m_minimumSize;
};

#endif
