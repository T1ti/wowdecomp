#ifndef WOW_TOOLS_MAKEPATHING_PATHBUILDINGS_H
#define WOW_TOOLS_MAKEPATHING_PATHBUILDINGS_H

// Destructible buildings: the WMOs that stand in a building's place when it is damaged, destroyed or rebuilt. They are
// a row of DestructibleModelData.dbc, which the building's game object names on the server; the ADT has only the intact
// WMO and a flag. Inferred: the first row whose damaged WMO has the intact one's name (WG_Gate01, WG_Gate01C) stands in
// for the server's. Of the ten buildings that Blizzard's 00_00 of the development map has that gives nine, of three of
// them for the first of several rows; the tenth, a WG_Wall03 that breaks into WG_Wall02D, has no row by name.

#include <cstdint>
#include "PathFile.h"

// The game's tables, before any other call. Without them no building has other states.
void PathBuildingsLoad();
void PathBuildingsUnload();
// The WMOs of the building's other states, empty for none
void PathGetBuildingStates(const char* mapObjName, PATHBUILDING& building);

#endif
