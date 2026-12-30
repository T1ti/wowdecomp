#ifndef WOW_TOOLS_MAKEPATHING_PATHFLOORLINKS_H
#define WOW_TOOLS_MAKEPATHING_PATHFLOORLINKS_H

// The ways from floor to floor (MSLK), and the portals they lead through (MSPV).

#include "PathFloorList.h"
#include "PathSight.h"

// Gives the floors of a list their links, in the file's order. borderFloors: those of the neighbor tiles at the border,
// null for a WMO. A link to one of them needs no counterpart, as each tile is made on its own.
void MakeFloorLinks(CPathFloorList& floors, const TSGrowableArray<CPathFloor*>* borderFloors, CPathSight& sight);

// The path graph's point of a floor's link
C3Vector GetLinkPoint(const CPathFloor* floor, const PATHFLOORLINK& link);

#endif
