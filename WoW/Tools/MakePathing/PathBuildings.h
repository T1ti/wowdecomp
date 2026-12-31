#ifndef WOW_TOOLS_MAKEPATHING_PATHBUILDINGS_H
#define WOW_TOOLS_MAKEPATHING_PATHBUILDINGS_H

// Destructible buildings: the WMOs that stand in a building's place when it is damaged, destroyed or rebuilt. They are
// a row of DestructibleModelData.dbc, which the building's game object names on the server; the ADT has only the intact
// WMO and a flag. A building without other models has the flag, too, when it is there in some phases only.
//
// World\Maps\<map>\<map>.buildings has the server's game objects, a line each with tabs between:
//   spawn <x> <y> <z> <display> <row> <entry> <phases>    one on this map, in the game's coordinates
//   template <display> <row> <entry>                      a kind of building, wherever it stands
// WowEdit writes it from the server's database (Tools/WowEditApp/PathingGenerateDlg.h). A placement is the spawn of the
// same model at its place, else the first template of its model that names a row; the entry and the phases are for who
// reads the file. The file and its use are inferred, not Blizzard's.
//
// Without either the first row whose damaged WMO has the intact one's name (WG_Gate01, WG_Gate01C) stands in. Of the ten
// buildings that Blizzard's 00_00 of the development map has that gives nine, of three of them for the first of several
// rows; the tenth, a WG_Wall03 that breaks into WG_Wall02D, has no row by name.

#include <cstdint>
#include "PathFile.h"

struct SMMapObjDef;

// How far a building's game object can stand from its placement: all do within 0.22 yards, nearly all within 0.02.
inline constexpr float BUILDING_SPAWN_DISTANCE = 1.0f;

// The game's tables and the map's game objects, before any other call. Without the tables no building has other states.
void PathBuildingsLoad(const char* map);
void PathBuildingsUnload();
// The WMOs of the building's other states, empty for none
void PathGetBuildingStates(const char* mapObjName, const SMMapObjDef& def, PATHBUILDING& building);

#endif
