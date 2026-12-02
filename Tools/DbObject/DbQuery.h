#ifndef TOOLS_DBOBJECT_DBQUERY_H
#define TOOLS_DBOBJECT_DBQUERY_H

// DbObject: a list's SELECT (DbQuery) and its rows (DbRows), with the conditions a list window builds from its
// filters (DbMatchText, DbEquals, DbAnyEquals, DbFlags) and the lookups that show a referenced row's name in place of
// its ID (DbLookup). See DbObject.h.
//
// The conditions are SQL text, each complete and parenthesized, ANDed by the query: a list window shows them as they
// run ("9 records where ..."), as Blizzard's list windows do. Every value in them is a number or quoted by the
// connection; the one place SQL is typed by hand is a list window's SQL Where, which the user writes.

#include <cstdint>
#include <string>
#include <vector>
#include "Tools/DbObject/DbObject.h"

// The rows of a query, as text (NULL reads as empty), in one block.
class DbRows {
    public:
    size_t GetNumRows() const {
        return this->m_numColumns ? this->m_offsets.size() / this->m_numColumns : 0;
    }
    size_t GetNumColumns() const {
        return this->m_numColumns;
    }
    const char* Get(size_t row, size_t column) const {
        return this->m_text.data() + this->m_offsets[row * this->m_numColumns + column];
    }
    int64_t GetInt(size_t row, size_t column) const;
    void Clear();

    private:
    std::string m_text;
    std::vector<size_t> m_offsets;
    size_t m_numColumns = 0;

    friend class DbQuery;
};

class DbQuery {
    public:
    explicit DbQuery(const DbTable& table) : m_table(&table) {
    }

    const DbTable& GetTable() const {
        return *this->m_table;
    }
    // A select expression; its index in the rows. DbReadExpression gives a column's.
    size_t AddColumn(const std::string& expression);
    // ANDed with the others; empty adds nothing.
    void AddCondition(const std::string& condition);
    void SetOrder(const std::string& expression, bool descending);
    // 0: every row.
    void SetLimit(uint64_t limit) {
        this->m_limit = limit;
    }

    bool HasConditions() const {
        return !this->m_conditions.empty();
    }
    // The conditions as the WHERE clause has them; empty without.
    std::string GetWhere() const;
    std::string GetSql() const;
    bool Run(MySqlConnection& connection, DbRows& rows, std::string& error) const;

    private:
    const DbTable* m_table;
    std::vector<std::string> m_columns;
    std::vector<std::string> m_conditions;
    std::string m_order;
    uint64_t m_limit = 0;
};

// The text filter of a list: 'pattern' in any of the expressions, ignoring case (the tables' collation). '*' stands
// for any text and '?' for one character, as in Blizzard's list filters ("raid*Evoker*T2*Black"); the pattern
// matches anywhere in the text. Empty for an empty pattern.
std::string DbMatchText(MySqlConnection& connection, const std::vector<std::string>& expressions,
    const std::string& pattern);
std::string DbEquals(const std::string& expression, int64_t value);
// Any of the expressions equals the value (a spell's three effects).
std::string DbAnyEquals(const std::vector<std::string>& expressions, int64_t value);

enum DBFLAGMATCH {
    DBFLAGMATCH_ALL, // every bit of the mask set
    DBFLAGMATCH_ANY, // at least one
    DBFLAGMATCH_NONE, // none
};

std::string DbFlags(const std::string& expression, uint64_t mask, DBFLAGMATCH match);

// The display of the 'target' row whose key is 'reference' (a qualified expression of the referencing table, as
// DbTable::Qualify gives): a subquery, NULL when no row has that key. 'display' names the target's columns bare
// ("name_lang_enUS", "CONCAT(base, ' ms')").
std::string DbLookup(const DbTable& target, const std::string& display, const std::string& reference);

#endif
