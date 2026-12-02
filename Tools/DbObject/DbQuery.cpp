#include "Tools/DbObject/DbQuery.h"
#include <charconv>
#include <cstdlib>

// See DbQuery.h.

static std::string ToText(int64_t value) {
    char text[32];
    return std::string(text, std::to_chars(text, text + sizeof(text), value).ptr);
}

int64_t DbRows::GetInt(size_t row, size_t column) const {
    return _strtoi64(this->Get(row, column), nullptr, 10);
}

void DbRows::Clear() {
    this->m_text.clear();
    this->m_offsets.clear();
    this->m_numColumns = 0;
}

size_t DbQuery::AddColumn(const std::string& expression) {
    this->m_columns.push_back(expression);
    return this->m_columns.size() - 1;
}

void DbQuery::AddCondition(const std::string& condition) {
    if (!condition.empty()) {
        this->m_conditions.push_back(condition);
    }
}

void DbQuery::SetOrder(const std::string& expression, bool descending) {
    this->m_order = expression.empty() ? std::string() : expression + (descending ? " DESC" : " ASC");
}

std::string DbQuery::GetWhere() const {
    std::string where;

    for (const std::string& condition : this->m_conditions) {
        if (!where.empty()) {
            where += " AND ";
        }

        where += condition;
    }

    return where;
}

std::string DbQuery::GetSql() const {
    std::string sql = "SELECT ";

    for (size_t i = 0; i < this->m_columns.size(); i++) {
        if (i) {
            sql += ", ";
        }

        sql += this->m_columns[i];
    }

    sql += " FROM " + this->m_table->GetIdentifier();

    if (!this->m_conditions.empty()) {
        sql += " WHERE " + this->GetWhere();
    }

    if (!this->m_order.empty()) {
        sql += " ORDER BY " + this->m_order;
    }

    if (this->m_limit) {
        sql += " LIMIT " + ToText(static_cast<int64_t>(this->m_limit));
    }

    return sql;
}

bool DbQuery::Run(MySqlConnection& connection, DbRows& rows, std::string& error) const {
    rows.Clear();
    MySqlResult result;

    if (!connection.Query(this->GetSql(), result)) {
        error = connection.GetError();
        return false;
    }

    rows.m_numColumns = result.GetNumFields();

    while (result.Next()) {
        for (uint32_t i = 0; i < rows.m_numColumns; i++) {
            size_t length = 0;
            const char* field = result.GetField(i, &length);
            rows.m_offsets.push_back(rows.m_text.size());

            if (field) {
                rows.m_text.append(field, length);
            }

            rows.m_text += '\0';
        }
    }

    if (connection.GetErrorNumber()) {
        error = connection.GetError();
        rows.Clear();
        return false;
    }

    return true;
}

std::string DbMatchText(MySqlConnection& connection, const std::vector<std::string>& expressions,
    const std::string& pattern) {
    // LIKE's own wildcards and escape typed literally; '*' and '?' become them.
    std::string like = "%";
    bool any = false;

    for (char c : pattern) {
        switch (c) {
        case '%':
        case '_':
        case '\\':
            like += '\\';
            like += c;
            break;
        case '*':
            like += '%';
            break;
        case '?':
            like += '_';
            break;
        default:
            like += c;
            break;
        }

        any = any || (c != ' ' && c != '\t');
    }

    if (!any || expressions.empty()) {
        return std::string();
    }

    like += '%';
    std::string quoted;
    connection.AppendQuoted(quoted, like.data(), like.size());
    std::string condition = "(";

    for (size_t i = 0; i < expressions.size(); i++) {
        if (i) {
            condition += " OR ";
        }

        condition += expressions[i] + " LIKE " + quoted;
    }

    return condition + ")";
}

std::string DbEquals(const std::string& expression, int64_t value) {
    return "(" + expression + " = " + ToText(value) + ")";
}

std::string DbAnyEquals(const std::vector<std::string>& expressions, int64_t value) {
    if (expressions.empty()) {
        return std::string();
    }

    // value IN (a, b, c): true when any of them equals it.
    std::string condition = "(" + ToText(value) + " IN (";

    for (size_t i = 0; i < expressions.size(); i++) {
        if (i) {
            condition += ", ";
        }

        condition += expressions[i];
    }

    return condition + "))";
}

std::string DbFlags(const std::string& expression, uint64_t mask, DBFLAGMATCH match) {
    char text[32];
    const std::string bits(text, std::to_chars(text, text + sizeof(text), mask).ptr);

    switch (match) {
    case DBFLAGMATCH_ALL:
        return "((" + expression + " & " + bits + ") = " + bits + ")";
    case DBFLAGMATCH_ANY:
        return "((" + expression + " & " + bits + ") <> 0)";
    default:
        return "((" + expression + " & " + bits + ") = 0)";
    }
}

std::string DbLookup(const DbTable& target, const std::string& display, const std::string& reference) {
    if (target.GetKeyColumn() < 0) {
        return "NULL";
    }

    // The target under an alias: a table referencing itself (a spell's triggered spell) names the outer row by its
    // table, which the subquery's own row would otherwise hide. The display's bare column names are the target's.
    std::string key;
    MySqlConnection::AppendIdentifier(key, target.GetColumn(target.GetKeyColumn()).name.c_str());
    return "(SELECT " + display + " FROM " + target.GetIdentifier() + " AS `_lookup` WHERE `_lookup`." + key + " = "
        + reference + " LIMIT 1)";
}
