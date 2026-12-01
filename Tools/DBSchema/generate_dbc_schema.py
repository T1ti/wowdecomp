#!/usr/bin/env python3
"""Generate DBC table definitions and MySQL/MariaDB schemas from the client's record classes.

The source is WoW/Source/DB/Rec/<Name>Rec.{h,cpp}:
  - Read() gives the on-disk columns in file order. String columns are read into temporaries
    (tempX[...] string offsets, tempX_langIndices[16] + tempX_flag for localized strings) and
    assigned to members afterwards; those assignments name the member.
  - The header gives each member's type, array length and comment (enum hints).
  - GetFilename() gives the table name; GetID() and NeedIDAssigned() the key (the member GetID()
    returns, or the row's place in the file when the file has no ID column).
  - GetNumColumns() and GetRowSize() are checks: the generated columns must add up to the class's
    own column count and row size.
Optionally (--dbc-dir) each table is also checked against a real WDBC file: its column count and
row size, and every string column's values must be string starts in the file's string block.

SQL naming: the member without m_; arrays get _<index> (0-based, as the code indexes them); localized
strings get one column per locale slot (_enUS ... _loc15) then _flags. Column names are unique ignoring
case, as MySQL compares them.

Outputs (default: next to this script):
  definitions/<Table>.json   one definition per table: columns in file order, types, arrays, enum hints
  dbc_schema.sql             CREATE TABLE statements for every table

Usage:
  python Tools/DBSchema/generate_dbc_schema.py [--dbc-dir <DBFilesClient>] [--out <dir>] [--check]

--check reports problems only and writes nothing. The exit code is 1 when a table fails a check.
"""

import argparse
import json
import os
import re
import struct
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
REC_DIR = os.path.join(REPO, "WoW", "Source", "DB", "Rec")

# The 16 locale string slots of a 3.3.5 localized column, in file order, then the flags column.
# Slots 0-8 follow the client's s_iniLocaleNames (WoW/Source/Client.cpp); the rest are unused here.
LOCALES = ["enUS", "koKR", "frFR", "deDE", "zhCN", "zhTW", "esES", "esMX", "ruRU",
           "loc9", "loc10", "loc11", "loc12", "loc13", "loc14", "loc15"]

# Member types by on-disk element size and SQL type. Enum-typed members (FLAGS, TYPES...) are 4-byte
# ints unless their enum declares another underlying type.
SCALARS = {
    "int32_t": ("int", 4), "uint32_t": ("uint", 4), "BOOL": ("int", 4), "float": ("float", 4),
    "int8_t": ("int8", 1), "uint8_t": ("uint8", 1), "int16_t": ("int16", 2), "uint16_t": ("uint16", 2),
}
SQL_TYPES = {
    "int": "INT NOT NULL DEFAULT 0", "uint": "INT UNSIGNED NOT NULL DEFAULT 0",
    "int8": "TINYINT NOT NULL DEFAULT 0", "uint8": "TINYINT UNSIGNED NOT NULL DEFAULT 0",
    "int16": "SMALLINT NOT NULL DEFAULT 0", "uint16": "SMALLINT UNSIGNED NOT NULL DEFAULT 0",
    "float": "FLOAT NOT NULL DEFAULT 0", "string": "TEXT NOT NULL", "locflags": "INT UNSIGNED NOT NULL DEFAULT 0",
}
# Structs whose fields Read() reads one by one (this->m_x.field).
STRUCT_FIELDS = {"CRange": {"l": "float", "h": "float"}}


class GenError(Exception):
    pass


# ---- Constants (array lengths such as NUM_SPELL_EFFECTS)

DEFINE = re.compile(r"^\s*#define\s+([A-Z_][A-Z0-9_]*)\s+\(?(\d+|0x[0-9A-Fa-f]+)\)?\s*(?://.*)?$", re.M)
CONST = re.compile(r"\b(?:constexpr|const)\s+[\w:]+\s+([A-Za-z_]\w*)\s*=\s*(\d+|0x[0-9A-Fa-f]+)\s*;")
ENUM = re.compile(r"\benum\b[^{;]*\{([^}]*)\}", re.S)


def constants_in(text, known=None):
    """Integer constants in a piece of source: #define, constexpr/static const, and enum members with
    explicit or implicit values."""
    constants = {}
    known = known or {}
    for m in DEFINE.finditer(text):
        constants.setdefault(m.group(1), int(m.group(2), 0))
    for m in CONST.finditer(text):
        constants.setdefault(m.group(1), int(m.group(2), 0))
    for m in ENUM.finditer(text):
        body = re.sub(r"//[^\n]*|/\*.*?\*/", "", m.group(1), flags=re.S)
        value = -1
        for item in body.split(","):
            item = item.strip()
            if not item:
                continue
            em = re.match(r"([A-Za-z_]\w*)\s*(?:=\s*(.+))?$", item, re.S)
            if not em:
                break
            if em.group(2) is not None:
                ref = em.group(2).strip()
                try:
                    value = int(ref, 0)
                except ValueError:
                    if ref in constants:
                        value = constants[ref]
                    elif ref in known:
                        value = known[ref]
                    else:
                        break  # an expression: later implicit values are unknown
            else:
                value += 1
            constants.setdefault(em.group(1), value)
    return constants


def header_texts():
    texts = []
    for root in [os.path.join(REPO, "WoW"), os.path.join(REPO, "Engine")]:
        for dirpath, _, files in os.walk(root):
            for name in files:
                if name.endswith((".h", ".hpp")):
                    with open(os.path.join(dirpath, name), encoding="utf-8", errors="replace") as f:
                        texts.append(f.read())
    return texts


def load_constants(texts):
    constants = {}
    for text in texts:
        for name, value in constants_in(text, constants).items():
            constants.setdefault(name, value)
    return constants


def scoped_constant(scope, name, texts):
    """SCOPE::NAME: NAME declared inside enum (class) SCOPE or struct/class SCOPE."""
    opener = re.compile(r"\b(?:enum(?:\s+class)?|struct|class)\s+%s\b[^;{]*\{" % re.escape(scope))
    for text in texts:
        for m in opener.finditer(text):
            depth, i = 1, m.end()
            while i < len(text) and depth:
                depth += {"{": 1, "}": -1}.get(text[i], 0)
                i += 1
            block = text[m.end():i - 1]
            if text[m.start():m.end()].lstrip().startswith("enum"):
                block = "enum {" + block + "}"
            values = constants_in(block)
            if name in values:
                return values[name]
    return None


def enum_underlying_types(texts):
    """enum NAME : type { -> type, for enums with a declared underlying type."""
    result = {}
    pattern = re.compile(r"\benum\s+(?:class\s+)?([A-Za-z_]\w*)\s*:\s*([\w:]+)\s*\{")
    for text in texts:
        for m in pattern.finditer(text):
            result.setdefault(m.group(1), m.group(2))
    return result


def array_length(expr, constants):
    expr = expr.strip()
    if re.fullmatch(r"\d+", expr):
        return int(expr)
    if expr in constants:
        return constants[expr]
    m = re.fullmatch(r"(\w+)::(\w+)", expr)
    if m:
        value = scoped_constant(m.group(1), m.group(2), constants["__texts__"])
        if value is not None:
            constants[expr] = value
            return value
    m = re.fullmatch(r"(\w+)\s*([*+])\s*(\w+)", expr)
    if m:
        a, b = array_length(m.group(1), constants), array_length(m.group(3), constants)
        return a * b if m.group(2) == "*" else a + b
    raise GenError("unknown array length %s" % expr)


# ---- Parsing one record class

MEMBER = re.compile(r"^\s*/\*\s*([0-9A-Fa-f]+)\s*\*/\s*(const\s+char\s*\*|[\w:]+)\s+(m_\w+)\s*(?:\[([^\]]+)\])?\s*;\s*(?://\s*(.*))?$")


def parse_header(path, constants, enum_types):
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    cls = re.search(r"\bclass\s+(\w+Rec)\s*(?::[^{]*)?\{", text)
    if not cls:
        raise GenError("no record class")
    members = {}
    for line in text[cls.end():].splitlines():
        m = MEMBER.match(line)
        if not m:
            continue
        ctype = re.sub(r"\s+", "", m.group(2))
        length = array_length(m.group(4), constants) if m.group(4) else None
        members[m.group(3)] = {"ctype": ctype, "length": length, "comment": (m.group(5) or "").strip()}

    def method_value(name):
        mm = re.search(r"\b%s\(\)\s*(?:const\s*)?\{\s*return\s+([^;]+);" % name, text)
        return mm.group(1).strip() if mm else None

    columns = method_value("GetNumColumns")
    rowsize = method_value("GetRowSize")
    need_id = method_value("NeedIDAssigned")
    id_member = method_value("GetID")
    return cls.group(1), members, {
        "columns": int(columns) if columns else None,
        "rowSize": int(rowsize) if rowsize else None,
        "needIdAssigned": need_id == "true",
        "idMember": id_member.replace("this->", "") if id_member else None,
    }


def scalar_kind(ctype, enum_types):
    if ctype in SCALARS:
        return SCALARS[ctype]
    if ctype in enum_types and enum_types[ctype] in SCALARS:
        return SCALARS[enum_types[ctype]]
    if re.fullmatch(r"[A-Z][A-Za-z0-9_]*", ctype) and ctype not in STRUCT_FIELDS:
        return ("int", 4)  # an enum without a declared underlying type
    raise GenError("unknown member type %s" % ctype)


def parse_cpp(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    filename = re.search(r"GetFilename\(\)\s*\{\s*return\s+\"([^\"]+)\"", text)
    read = re.search(r"::Read\(SFileImpl\*\s*\w+,\s*const char\*\s*(\w+)\)\s*\{(.*?)\n\}", text, re.S)
    if not filename or not read:
        raise GenError("no GetFilename or Read")
    body = read.group(2)
    reads = re.findall(r"SFileReadTyped\(\s*\w+,\s*&([^)]+)\)", body)
    # temp string offsets -> members: this->m_X = &buf[tempY[i]] / this->m_X[k] = &buf[tempY[k]]
    assigns = {}
    for m in re.finditer(r"this->(m_\w+)(?:\[(\d+)\])?\s*=\s*&\w+\[(temp\w+)\[(s_locale|\d+)\]\]", body):
        member, index, temp, slot = m.groups()
        if slot == "s_locale":
            assigns[temp] = ("loc", member)
        else:
            assigns.setdefault(temp, ("str", member, {}))[2][int(slot)] = int(index) if index else None
    return filename.group(1).replace("\\\\", "\\"), [r.strip() for r in reads], assigns


def column_name(member):
    return member[2:] if member.startswith("m_") else member


def build_table(rec_name, constants, enum_types):
    cls, members, meta = parse_header(os.path.join(REC_DIR, rec_name + ".h"), constants, enum_types)
    dbc_path, reads, assigns = parse_cpp(os.path.join(REC_DIR, rec_name + ".cpp"))
    table = os.path.splitext(os.path.basename(dbc_path.replace("\\", "/")))[0]
    columns = []
    seen_loc = set()

    for target in reads:
        m = re.fullmatch(r"this->(m_\w+)(?:\.(\w+))?(?:\[(\d+)\])?", target)
        if m:
            member, field, index = m.groups()
            if member not in members:
                raise GenError("Read() member %s not in the header" % member)
            info = members[member]
            if field:
                ftype = STRUCT_FIELDS.get(info["ctype"], {}).get(field)
                if not ftype:
                    raise GenError("unknown field %s.%s" % (member, field))
                kind, size = SCALARS[ftype]
                columns.append({"name": "%s_%s" % (column_name(member), field), "member": "%s.%s" % (member, field),
                                "type": kind, "size": size})
                continue
            if info["ctype"] == "constchar*":
                raise GenError("string member %s read directly" % member)
            kind, size = scalar_kind(info["ctype"], enum_types)
            hint = info["ctype"] if info["ctype"] not in SCALARS else None
            if not hint and re.fullmatch(r"[A-Z][A-Z0-9_]+", info["comment"].split(" ")[0] if info["comment"] else ""):
                hint = info["comment"].split(" ")[0]
            # A whole array read at once (&this->m_x with T[N]) or one element (&this->m_x[i]).
            elements = [None] if (info["length"] is None or index is not None) else list(range(info["length"]))
            for e in elements:
                i = int(index) if index is not None else e
                col = {"name": column_name(member) if i is None else "%s_%d" % (column_name(member), i),
                       "member": member if i is None else "%s[%d]" % (member, i), "type": kind, "size": size}
                if hint:
                    col["enum"] = hint
                if info["comment"] and info["comment"] != hint:
                    col["comment"] = info["comment"]
                columns.append(col)
            continue

        m = re.fullmatch(r"(temp\w+?)(_langIndices|_flag)?(?:\[(\d+)\])?", target)
        if not m:
            raise GenError("unhandled read target %s" % target)
        temp, suffix, slot = m.groups()
        if suffix == "_langIndices":
            mapped = assigns.get(temp + "_langIndices")
            if not mapped or mapped[0] != "loc":
                raise GenError("localized string %s has no member" % temp)
            columns.append({"name": "%s_%s" % (column_name(mapped[1]), LOCALES[int(slot)]),
                            "member": mapped[1], "type": "string", "size": 4, "locale": LOCALES[int(slot)]})
            seen_loc.add(mapped[1])
        elif suffix == "_flag":
            mapped = assigns.get(temp + "_langIndices")
            if not mapped:
                raise GenError("locale flag %s has no member" % temp)
            columns.append({"name": "%s_flags" % column_name(mapped[1]), "member": mapped[1],
                            "type": "locflags", "size": 4})
        else:
            mapped = assigns.get(temp)
            if not mapped or mapped[0] != "str" or int(slot) not in mapped[2]:
                raise GenError("string %s[%s] has no member" % (temp, slot))
            member, index = mapped[1], mapped[2][int(slot)]
            columns.append({"name": column_name(member) if index is None else "%s_%d" % (column_name(member), index),
                            "member": member if index is None else "%s[%d]" % (member, index),
                            "type": "string", "size": 4})

    names = [c["name"].lower() for c in columns]  # MySQL column names ignore case
    dupes = {n for n in names if names.count(n) > 1}
    if dupes:
        raise GenError("duplicate column names %s" % ", ".join(sorted(dupes)))

    # The ID is the member GetID() returns, read from the file unless NeedIDAssigned() (then the row index).
    id_columns = [c["name"] for c in columns if c["member"] == meta["idMember"]]
    has_id = not meta["needIdAssigned"] and len(id_columns) == 1
    return {
        "table": table,
        "file": dbc_path,
        "record": cls,
        "idColumn": id_columns[0] if has_id else None,
        "numColumns": len(columns),
        "rowSize": sum(c["size"] for c in columns),
        "declaredColumns": meta["columns"],
        "declaredRowSize": meta["rowSize"],
        "columns": [{k: v for k, v in c.items()} for c in columns],
    }


# ---- Checks

def read_wdbc(path):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 20 or data[:4] != b"WDBC":
        return None
    _, records, fields, record_size, string_size = struct.unpack_from("<4s4I", data)
    return {"records": records, "fields": fields, "recordSize": record_size, "data": data,
            "strings": data[20 + records * record_size:]}


def check_strings(table, wdbc):
    """Each string column's values must be the start of a string in the string block: a check on the
    column order that the header's counts cannot give."""
    offset, positions = 0, []
    for c in table["columns"]:
        if c["type"] == "string":
            positions.append((c["name"], offset))
        offset += c["size"]
    strings = wdbc["strings"]
    for row in range(wdbc["records"]):
        base = 20 + row * wdbc["recordSize"]
        for name, pos in positions:
            value = struct.unpack_from("<I", wdbc["data"], base + pos)[0]
            if value >= len(strings) or (value and strings[value - 1] != 0):
                return "row %d: %s = %d is not a string offset" % (row, name, value)
    return None


CHECKED_FILES = []  # the tables checked against a WDBC file


def check(table, dbc_dir):
    problems = []
    if table["declaredColumns"] is not None and table["declaredColumns"] != table["numColumns"]:
        problems.append("%d columns, GetNumColumns() says %d" % (table["numColumns"], table["declaredColumns"]))
    if table["declaredRowSize"] is not None and table["declaredRowSize"] != table["rowSize"]:
        problems.append("%d bytes a row, GetRowSize() says %d" % (table["rowSize"], table["declaredRowSize"]))
    if dbc_dir:
        path = os.path.join(dbc_dir, os.path.basename(table["file"].replace("\\", "/")))
        if os.path.exists(path):
            CHECKED_FILES.append(table["table"])
            wdbc = read_wdbc(path)
            if not wdbc:
                problems.append("%s is not a WDBC file" % path)
            else:
                if wdbc["fields"] != table["numColumns"]:
                    problems.append("%d columns, the file has %d" % (table["numColumns"], wdbc["fields"]))
                if wdbc["recordSize"] != table["rowSize"]:
                    problems.append("%d bytes a row, the file has %d" % (table["rowSize"], wdbc["recordSize"]))
                if not problems:
                    bad = check_strings(table, wdbc)
                    if bad:
                        problems.append(bad)
    return problems


# ---- SQL

def sql_for(table):
    lines = []
    if table["idColumn"] is None:
        # No ID column on disk (NeedIDAssigned): the row's place in the file is its identity.
        lines.append("  `_RowIndex` INT UNSIGNED NOT NULL COMMENT 'row order in the file (no ID column)'")
    for c in table["columns"]:
        sql = SQL_TYPES[c["type"]]
        notes = [n for n in (c.get("enum"), c.get("comment") if c.get("comment") != c.get("enum") else None) if n]
        comment = " COMMENT '%s'" % "; ".join(notes).replace("\\", "\\\\").replace("'", "''")[:1024] if notes else ""
        lines.append("  `%s` %s%s" % (c["name"], sql, comment))
    lines.append("  PRIMARY KEY (`%s`)" % (table["idColumn"] or "_RowIndex"))
    return ("-- %s (%s, %s): %d columns, %d bytes a row\n"
            "CREATE TABLE IF NOT EXISTS `%s` (\n%s\n) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_bin;\n"
            % (table["table"], table["file"], table["record"], table["numColumns"], table["rowSize"],
               table["table"], ",\n".join(lines)))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--dbc-dir", help="a DBFilesClient folder of extracted WDBC files to check against")
    parser.add_argument("--out", default=os.path.dirname(os.path.abspath(__file__)), help="output folder")
    parser.add_argument("--check", action="store_true", help="report problems only, write nothing")
    args = parser.parse_args()

    texts = header_texts()
    constants = load_constants(texts)
    constants["__texts__"] = texts
    enum_types = enum_underlying_types(texts)
    recs = sorted(f[:-4] for f in os.listdir(REC_DIR)
                  if f.endswith("Rec.cpp") and os.path.exists(os.path.join(REC_DIR, f[:-4] + ".h")))

    tables, failed = [], 0
    for rec in recs:
        try:
            table = build_table(rec, constants, enum_types)
        except GenError as e:
            print("%s: %s" % (rec, e))
            failed += 1
            continue
        problems = check(table, args.dbc_dir)
        if problems:
            print("%s (%s): %s" % (rec, table["table"], "; ".join(problems)))
            failed += 1
            continue
        tables.append(table)

    print("%d tables generated, %d failed" % (len(tables), failed))
    if args.dbc_dir:
        print("%d checked against the WDBC files in %s" % (len(CHECKED_FILES), args.dbc_dir))
    if args.check:
        return 1 if failed else 0

    definitions = os.path.join(args.out, "definitions")
    os.makedirs(definitions, exist_ok=True)
    for table in tables:
        out = {k: v for k, v in table.items() if k not in ("declaredColumns", "declaredRowSize")}
        with open(os.path.join(definitions, table["table"] + ".json"), "w", newline="\n") as f:
            json.dump(out, f, indent=2)
            f.write("\n")
    with open(os.path.join(args.out, "dbc_schema.sql"), "w", newline="\n") as f:
        f.write("-- Generated by Tools/DBSchema/generate_dbc_schema.py from WoW/Source/DB/Rec. Do not edit.\n"
                "-- One table per DBC file, columns in file order. Localized strings: one column per locale slot,\n"
                "-- then <Name>_flags. Tables without an ID column are keyed by _RowIndex, their order in the file.\n\n")
        for table in tables:
            f.write(sql_for(table) + "\n")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
