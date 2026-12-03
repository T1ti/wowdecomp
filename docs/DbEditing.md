# Data table editing in WowEdit: list windows and editors

WowEdit edits the client's data tables (the DBC files, imported into MySQL/MariaDB) through list windows modelled on
Blizzard's: one shared list window that each table extends, a row editor, and a way for any tool to pick a row of
any table. This page describes the layers and walks through adding a list or an editor for a new table.

The Spell list (Spells > Spells) is the first one: ID, name, rank, level, schools, class set and cast time; filters by
school, class set, effect, aura (by readable names) and a level range.

## Layers

```
Tools/MySqlClient   MySqlConnection: the only code that knows the server's client library (loaded at run time)
      |
      +-- Tools/DbcSql     DBC files <-> SQL tables: import and export only (Project Settings > Database)
      |
      +-- Tools/DbObject   the database object interface: DbTable, DbRecord, DbQuery (standard C++, no MFC)
                |
Tools/WowEditApp    DbAccess      the UI thread's connection per database, the schema cache, retry on a dropped link
                    DbTables      what the editor knows of the tables: titles, row names, references, list windows
                    CDbListDlg    the shared list window (browse, or select for another tool)
                    CDbRecordDlg  the generic row editor (every column)
                    CSpellListDlg the Spell table's list
                    ChangeLog     every edit written, logged in the editor database (History, Modified By)
                    CHistoryDlg   a row's change log
                    CValidationDlg Validate's checks and their problems
```

### Why our own object interface (not an ORM, not SQL in each window)

A former Blizzard developer said their tools used "our own database object interface in C++", so moving to Oracle
"only required changing that one object". Their later .NET tools (DBrowser) used NHibernate, an ORM. An ORM maps one
class to each table, written or generated per table, and the C++ ones (ODB, sqlpp11) need the MySQL SDK and a code
generator at build time.

Here the server describes the columns (`SHOW COLUMNS`), so one set of objects covers all 241 DBC tables and the
emulator's world tables. Nothing has to be regenerated when a table changes. The editor windows never write
INSERT, UPDATE or DELETE themselves:

- `DbTable`: a table's columns and their types, its key (one INT primary key), and `Qualify` (`` `Spell`.`ID` ``).
  `DbSchema` caches them; `WowEditDbGetTable` reads them through the UI connection.
- `DbRecord`: one row. `Load(id)`, `SetValue` (checked against the column's type: an INT in range, decimal or `0x`
  hexadecimal, so a flags value like `0x80000000` lands in a signed INT as its bit pattern), `Insert`, `Update` (only
  the changed columns), `Delete`. FLOAT columns are read through DOUBLE and kept as float's shortest text, so a copied
  or saved row keeps every float bit for bit.
- `DbQuery`: a list's SELECT (expressions, ANDed conditions, order) and `DbRows` (its rows as text). The condition
  helpers are `DbMatchText` (the `*`/`?` filter), `DbEquals`, `DbAnyEquals`, `DbFlags`, and `DbLookup` (a referenced
  row's name as a subquery).

Every value in a condition is a number or quoted by the connection. The only hand-typed SQL is a list's
**SQL Where**, which the user writes on purpose.

DbObject is standard C++ (std::string, std::vector), like DbcSql and the MFC dialogs (see the Storm-vs-std rule):
Storm has no database layer and Blizzard's SQL tooling was a separate stack.

## The list window (`CDbListDlg`)

The layout follows Blizzard's ItemAppearance and CreatureDisplayInfo lists:

| Row | Shared or per table | What |
|---|---|---|
| Filter, ID | shared | the text in any *searched* column (`*` any text, `?` one character, matched anywhere, ignoring case), with a history; the ID exactly |
| table filters | per table | `AddChoiceFilter`: a label over a drop list, `-NONE-` first, applied when chosen; a list of more than 20 choices (effects, auras) is searchable: typing narrows the list to the names containing the text, and picking one, or Enter/Tab on an exact name, applies it (an empty box is `-NONE-`, anything else snaps back); `AddRangeFilter`: a label over `[from] To [to]` (whole numbers, either end optional), applied with Filter |
| Clear Filters, Show IDs Only for Foreign Keys, Modified By, Flag Filter, SQL Where, Filter | shared | Filter is the default button (Enter) |
| rows | per table | `AddColumn` / `AddTableColumn` / `AddReferenceColumn` / `AddEnumColumn`; the ID is always first; a header click sorts on the server |
| status | shared | `N records where <the WHERE clause as it ran>`, `1 records selected by parent`, or the query's error |
| Add, Edit, Copy, Delete, Export, Import | shared | Add and Copy take `MAX(ID)+1`; Delete asks first and takes several rows |
| Show Preview, helpers | per table | `EnablePreview` + `ShowPreview(id)`; `AddHelperButton` + `OnHelperButton(id)` |
| Selecting for … | shared | only when another tool asked for a row |
| History, Validate, Select None, Select, Cancel | shared | the last three only when selecting |

Two modes:

- **Browse** (`WowEditShowList`): a modeless window, one per table (asking again brings it forward). Double-click or
  Edit opens the row's editor.
- **Select** (`WowEditPickRecord(parent, database, table, "Spell 133: effectTriggerSpell_0", id)`): modal. It opens on
  the caller's current row ("1 records selected by parent"); Select or a double-click returns the row, Select None
  returns 0.

**Modified By** lists the rows a user changed (the Windows user name as the change log has it). **History** shows the
selected rows' change log, or the whole table's with none selected. **Validate** checks the selected rows (all those
listed with none selected); its drop-down has Validate Selected and Validate All Listed (the whole Spell table takes
about 4 seconds against a local server: past 1000 rows the keys go into a temporary table, a query per column, or in
batches of 1000 when the server will not make one).

Not there yet, shown disabled: Flag Filter, Export/Import. The preview is disabled too unless a table supplies one.

### References ("foreign keys")

The database has no SQL foreign keys (rows may point at rows that are not there). `DbTables.cpp` lists the
references instead (`s_references`: table, column, target; a trailing `#` matches an array index, as in
`effectTriggerSpell_#`). They come from the column names and the client's lookups. A reference may hold only for
some values of another column of the row (`when`: `effectItemType_#` is an Item only when `effect_#` is a create-item
or Enchant Item effect; for auras it is a mask): Validate skips the other rows, and the record editor shows no target
for them (`WowEditReferenceApplies`). One list serves:

- the list's reference columns (the target row's name; with **Show IDs Only for Foreign Keys**, the raw ID; a key no
  row has shows as `N (missing)`),
- the row editor's **Refers To** column and its **Pick...** button.

A row's name comes from `s_tables` (an SQL expression over the table's bare columns, e.g. Spell's
`name (rank)`), or else is guessed: the first text column with "name" in it (the enUS one of a localized string),
otherwise the first text column. A table with nothing to name its rows shows its first columns in the generic list.

### Readable enum names

The editor shows enumerated values by readable names, not by the code's enumerators: "School Damage", not
`SPELL_EFFECT_SCHOOL_DAMAGE`. That is how Blizzard's tools named them, first with tables such as
SpellEffectNames.dbc, later with their EnumeratedString table. `DbEnumNames.cpp` keeps one table per enum,
`{ code enumerator, "Readable Name" }`. Because each entry uses the code's enumerator, a renamed enumerator stops
the build instead of drifting:

- spell effects: Blizzard's own SpellEffectNames names (an earlier client's table) where the effect still means the
  same in 3.3.5; the effects added or reassigned since get names made from the code's (`TITAN_GRIP`: "Titan Grip")
- spell auras: made from the code's names (no Blizzard table survives for them)
- schools: the client's `SPELL_SCHOOL<n>_CAP` strings; class sets: the ChrClasses names, the rest inferred

The tables were generated once from `SpellEnums.h` and the SpellEffectNames CSV; keep them in step with the code's
enums by hand. Use them through `DbEnums.h`:

- `AddEnumColumn(title, column, names, width)`: the column by name, or its number with Show IDs Only for Foreign
  Keys (an SQL `CASE`).
- `DbEnumChoices(names, { expressions })`: a filter's choices, sorted by name, matching any of the expressions
  (a spell's three effects).
- `s_enumColumns` in `DbTables.cpp`: an enumerated column, so the row editor shows the value's name beside it.

When a better source turns up (a Blizzard table, the client's strings), replace the names in the table; the code
does not change.

## The row editor (`CDbRecordDlg`)

This is the generic editor every table gets until it has its own. It lists every column with its value and what it
refers to. The selected field is edited below in a Unicode edit box (the app is ANSI; the data is UTF-8). A value is
checked when another field is chosen or on Save. The key (ID) is never edited: its box is read-only, and a new row's
ID comes from the list's Add or Copy (`MAX(ID)+1`).

As in Blizzard's editors, unsaved changes are tracked: a changed field is drawn blue until it is saved, and goes back
to normal when its value does (typed back, or **Revert**). `DbRecord` keeps the values it was loaded or last written
with, so "modified" means "differs from the saved value". The bottom row follows their editors:
`[Wiki] [History] [Validate] ... [Save] [Save and Close] [Close]`. Save writes only the changed columns (a new row:
all of them) and stays open. Close with unsaved changes asks "This record contains unsaved changes. Do you want to
save now?" (Save, Discard Changes, Cancel). Validate checks the row as edited, unsaved values included; double-click
a problem to select its field. Wiki is not there yet.

## Change log, History and Validate

Blizzard's tools logged every edit: "there was a DB table that every time someone did anything, it wrote a record to
that table" (a developer of the tools). WowEdit writes its log to the **editor database** (Project Settings >
Database > Editor database, `wowedit` by default), made with its tables when missing (the Test button or the first
edit). It is kept apart from the DBC and emulator databases so those stay as their own tools make them, and so
several users or projects can share one log. The editor's other data (the terrain objects' unique IDs...) belongs
there too.

`change_log`: one row per changed column, with the server's time, the Windows user and computer, the session (one
editor run) and edit number (the rows of one Save, Move or Undo), the tool ("Spell: Save", "Spawn Tool: Move",
"Spawn Tool: Undo Move"), the edited database, table and row, the action, and the value before and after. An added
or deleted row logs one row without a column: the whole row as a JSON object (`{"ID": "7", "name_lang_enUS":
"Suicide", ...}`, values as text, `null` for NULL) as its new value (added) or old value (deleted), so a deleted row
can be read back (`JSON_EXTRACT(old_value, '$.name_lang_enUS')`, or `WowEditParseRowValues`). History is by row key: a
key deleted and added again keeps the log of the row it had before, with the delete and the add in between.

The History window lists the entries, the latest first; a column header sorts by it (again: the other way). Below, the
selected entry's values: every column of an added or deleted row ("(whole row)" in the list), or the changed column,
and beside them the selected value whole, as the lists cut long text. Ctrl+A selects every entry, Ctrl+C copies the
selected ones (tab-separated, values whole, Unicode). The Validation window sorts the same way, and copies too.

A session keeps one entry per change, from the value before the session to the latest, so testing the same edit
again and again (ten Moves of a creature, a field typed over and over) logs one line:
- a column changed again updates its entry (time, tool, new value); back to its value before the session, the entry
  is removed;
- a row added this session: its later changes go into the add's JSON; deleted again, its entries are removed;
- a row changed this session, then deleted: one delete, its JSON holding the values from before the session.

Other sessions' entries are never touched: History still shows who changed what, session by session.

The editor database's tables are compressed (`ROW_FORMAT=COMPRESSED`, made with `innodb_strict_mode` on so a server
that cannot compress refuses rather than rebuilding each start); tables made before are converted once. A server that
cannot (MariaDB 10.6.0-10.6.5 keep compressed tables read-only) keeps them uncompressed. Code writes it with
`CWowEditChange`:

```cpp
CWowEditChange change("Spell: Save");
change.AddUpdate(database, record);   // before record.Update(): the changed columns
// ... write ...
change.Write(this);                   // after the write succeeded
```

The edit is made even if the log cannot be written; that is said once per session.

Validate is a check of the data, not a commit: Blizzard's editors have it beside Save. Every table gets
`WowEditValidateRows` / `WowEditValidateRecord`: a reference (`DbTables.cpp`) to a row that is not there, and an
enumerated value without a name. A tool adds its own (the Spawn Tool's). Problems go to a modeless Validation window
owned by the tool, where a double-click shows the row.

## Adding a list for a table

1. Derive from `CDbListDlg` and set the table up in `OnInitList` (the database is open: you may read other tables
   to fill your filters, as the Spell list reads ChrClasses for its Class Set names):

   ```cpp
   class CItemDisplayInfoListDlg : public CDbListDlg {
       public:
       CItemDisplayInfoListDlg() : CDbListDlg(WOWEDITDATABASE_DBC, "ItemDisplayInfo") {}

       protected:
       bool OnInitList(MySqlConnection& connection, const DbTable& table, std::string& error) override {
           this->AddTableColumn(_T("Model"), "modelName_0", 120, LVCFMT_LEFT, true);   // searched by the filter
           this->AddTableColumn(_T("Icon"), "inventoryIcon_0", 100);
           this->AddReferenceColumn(connection, _T("Visual"), "spellVisualID", 80);   // needs an s_references entry
           this->AddChoiceFilter(_T("Geoset:"), { { _T("Has geosets"), "(" + table.Qualify("geosetGroup_0") + " <> 0)" } });
           this->AddRangeFilter(_T("Flags:"), table.Qualify("flags"));                // [from] To [to]
           const UINT clearId = this->AddHelperButton(_T("Clear Appearances"), 70);  // OnHelperButton(clearId)
           this->EnablePreview();                                                     // ShowPreview(id)
           return true;
       }
   };
   ```

   Write expressions through `table.Qualify(...)` / `DbReadExpression(...)`, and conditions through the `Db*`
   helpers, so values are always numbers or quoted.

2. Name it in `DbTables.cpp`'s `s_listWindows` (with a `Create...` function). Every `WowEditShowList` /
   `WowEditPickRecord` for that table then uses it.
3. Add the table's references to `s_references`, and a title or row name to `s_tables` if the guess is wrong.
4. If a menu or toolbar command opens it, replace its `ID_PENDING_*` id with a real one (`ID_LIST_SPELLS` is the
   example: `resource.h`, `WowEdit.rc`'s menu and string table, `MainFrm.cpp`'s toolbar table and message map).

## Adding an editor for a table

Override `EditRecord(DbRecord& record, bool isNew)` in the table's list. Show your own dialog over the record: read
it with `GetInt` / `GetText` / `GetValue`, change it with `SetValue` / `SetInt`, then save it through `WowEditDbRun`:

```cpp
std::string error;
const bool saved = WowEditDbRun(WOWEDITDATABASE_DBC, DBACCESS_WRITE, error,
    [&](MySqlConnection& connection, std::string& failure) {
        return isNew ? record.Insert(connection, failure) : record.Update(connection, failure);
    });
```

Return true when it saved, and the list refreshes onto the row. For a field that refers to another table, let the
user pick it with `WowEditPickRecord(this, database, target, _T("<Editor>: <field>"), id)`, as Blizzard's Creature
Spells editor does with its spell buttons.

## The Spawn Tool (`CSpawnToolDlg`)

The Spawn Tool (Spawning > Spawn Tool, the main toolbar's third button) is not a list window: it shows the server's
spawns of the open map (the emulator database's `creature` and `gameobject`) as a tree, after Blizzard's. It reads
the map's spawns when a map opens (about 50,000 on a continent, a few seconds), and draws the checked ones in the
world near the camera (`WowEditSpawns.h`), out to 500 yards: as their models with Show Spawn Models (on at first),
else as markers, cyan for creatures and gold for game objects. A creature shows its display (`creature.modelid`, else
the first of its template's `modelid1`-`4`) at its template's scale, dressed as the game dresses it (a humanoid NPC's
baked skin, hair and items); a game object its `displayId` at its `size`, turned by its `rotation0`-`3`. A spawn
with no M2 to show (no display, a WMO display, a missing file) keeps its marker. It opens on the region the camera is
in, expanded.

The Spawn Tool is one of the editor's tools: picking it up puts the others (the terrain brush, Area List...) down
and puts its window out; picking another up, Esc, or closing the window puts it down. While it is up, a left click in
the world selects a spawn (by the model's triangles, or the marker), Shift+click adds or removes one, and a click on
the ground or the sky clears the selection. The selection is the editor's own (`WowEditSelection.h`, shared with
Location Info's map objects): the tree opens to a clicked spawn, and choosing a group or a spawn in the tree selects
its spawns. The selected spawns show their box, orientation ring and name.

Blizzard's server stores regions, folders and spawn groups; TrinityCore's world database has no regions or folders,
so `SpawnTree` makes them from what is there:

| Level | Made from |
|---|---|
| region | a designer's `spawn_group_template` group (not a system one), else the area: `areaId` when the server filled it, else the terrain's MCNK area under the spawn (read from the map's ADT files); on a continent its zone ("Elwynn Forest", Northshire in it), in an instance the area ("Zone - Area"); else the map |
| folder | Herbs, Mining or Fishing Pools for gathering nodes (the lock's skill), else the creature type or game object type (readable names, `DbEnumNames.cpp`) |
| group | a pool (`pool_members`: one location at a time, Blizzard's random locations), else a formation (`creature_formations`: Blizzard's squads), else one spawn; named "Name (count) Pose 000"; a pool of several kinds is named after its gathering folder ("Herbs (164) Random 000": a zone's herb pool) or its `pool_template` description |

Spawns that are not always there get regions of their own next to their place's, unchecked (not drawn) at first:
a game event's ("Stormwind City - Hallow's End", from `game_event_creature`, `game_event_gameobject` or the pool's
`game_event_pool` with a positive entry; a negative entry only removes a spawn during the event, so it stays with
the others), and a quest phase's ("Dragonblight - Phase 2", a `phaseMask` without the normal phase's bit 1).
Check a region to see its spawns.

The pose comes from the movement type (Patrol, Wander) or `creature_addon.StandState` (Sitting, Sleeping, Kneeling...).
A group goes in its first spawn's region: a herb pool whose locations span zones shows in one of them. The tree's
icons tell a group of several (a figure, a stack of boxes) from a single spawn (a creature, a crate). WMO interiors have no terrain area of their own here (WMOAreaTable is not read), so their spawns go to the terrain's
area around them, or to the map.

What works: the filter (names, region and folder names, or a GUID), Show Empty Regions, check boxes (show or hide
spawns in the world), Check/Uncheck All, Expand/Collapse All, Snap Camera (also on select, or a middle click on an entry), Show Paths (the selected
creatures' `waypoint_data` path, through `creature_addon.path_id`), and Edit Selection (one spawn's row in the row
editor). The rest is disabled until it exists: tree edits (regions and folders need a table of their own), copy,
delete, the live server buttons, the Copy and Face click actions, the radii and the other displays.

**Move** (Left-click in world action): with spawns selected, a click on the ground (terrain, a WMO floor, a doodad)
moves them there: the first selected spawn to the point, the others keeping their places around it, each set on the
ground near its height. A click on a spawn still selects it; clear the selection from the tree or with the action
None. The rows' `position_x`, `_y`, `_z` are written at once (not the facing, the area columns or a creature's
waypoints). Each move is a step of the editor's undo stack: Edit > Undo, Ctrl+Z, or the Spawn Tool's Undo button
while the next step is a spawn edit write the rows back, and Redo writes them again. Moves, undos, redos and Edit
Selection's saves go to the change log.

**History** shows the selected spawns' change log; a Move logs the position as one change, "position" with "x, y, z"
before and after (`CWowEditChange::AddNamed`), as it always changes the three together, and the facing and rotation
as their columns. **Validate** checks the selected spawns, or the checked ones with
none selected:

| | |
|---|---|
| errors | no template; `spawnMask` or `phaseMask` 0; no display, or a display without a model file; a path (`creature_addon.path_id`) without waypoints |
| warnings | a creature over 4 yards above the ground unless it flies (`creature_movement_override` / `creature_template_movement` Flight, where they exist); under the ground (a surface over it and none under it: also what a cave the editor has not loaded looks like); waypoint movement without a path; a game object rotation that is not a unit quaternion; another spawn of the same entry in the same place and region |

The ground is only checked within 500 yards of the camera (the spawns' draw range), where the buildings and models
are loaded; the others are counted in the status. Double-click a problem to select the spawn and bring the camera to
it.

## Connections and threads

`DbAccess` keeps one connection per database for the UI thread. It reconnects when WowEdit.ini's settings change or
the server dropped the link (`WowEditDbRun` retries a read once; a write is reported, not retried, because it may
have run). An import calls `WowEditDbForget`, so recreated tables are read again. Queries run on the UI thread: the
whole Spell table (about 50,000 rows with its lookups) loads in well under a second from a local server. The engine
does not draw while a query runs or while a modal editor is open. With **DBC files only** as the data source, the
list commands offer Project Settings > Database instead.
