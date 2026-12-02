#include "StdAfx.h"
#include "DbEnums.h"
#include <algorithm>
#include "DatabaseDlgs.h"

// See DbEnums.h.

const char* DbEnumFind(const DbEnum& values, int64_t value) {
    for (int32_t i = 0; i < values.count; i++) {
        if (values.values[i].value == value) {
            return values.values[i].text;
        }
    }

    return nullptr;
}

CString DbEnumText(const DbEnum& values, int64_t value) {
    if (const char* text = DbEnumFind(values, value)) {
        return Utf8ToCString(text);
    }

    CString number;
    number.Format(_T("%lld"), value);
    return number;
}

// A name as an SQL string literal (the names are ours: plain text, quotes doubled).
static std::string Literal(const char* text) {
    std::string literal = "'";

    for (const char* c = text; *c; c++) {
        if (*c == '\'' || *c == '\\') {
            literal += *c;
        }

        literal += *c;
    }

    return literal + "'";
}

std::string DbEnumCase(const DbEnum& values, const std::string& expression) {
    if (!values.count) {
        return expression;
    }

    std::string sql = "CASE " + expression;

    for (int32_t i = 0; i < values.count; i++) {
        sql += " WHEN " + std::to_string(values.values[i].value) + " THEN " + Literal(values.values[i].text);
    }

    return sql + " ELSE CAST(" + expression + " AS CHAR) END";
}

std::vector<DbListChoice> DbEnumChoices(const DbEnum& values, const std::vector<std::string>& expressions,
    bool skipZero) {
    std::vector<const DbEnumValue*> sorted;

    for (int32_t i = 0; i < values.count; i++) {
        if (!skipZero || values.values[i].value) {
            sorted.push_back(&values.values[i]);
        }
    }

    std::sort(sorted.begin(), sorted.end(),
        [](const DbEnumValue* a, const DbEnumValue* b) { return _stricmp(a->text, b->text) < 0; });

    std::vector<DbListChoice> choices;

    for (const DbEnumValue* value : sorted) {
        choices.push_back(DbListChoice{ Utf8ToCString(value->text), DbAnyEquals(expressions, value->value) });
    }

    return choices;
}
