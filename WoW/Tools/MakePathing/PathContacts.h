#ifndef WOW_TOOLS_MAKEPATHING_PATHCONTACTS_H
#define WOW_TOOLS_MAKEPATHING_PATHCONTACTS_H

// Where the ground's leaves meet the floors (MPRL).

#include "PathData.h"
#include "PathFloorList.h"
#include "PathSight.h"
#include "PathTerrain.h"

// The outer cells of a tile's ground: what its neighbors need of it.
struct PATHGROUNDEDGES {
    float rows[2][PATHCELLS_PER_AREA_AXIS]; // the first and the last row
    float columns[2][PATHCELLS_PER_AREA_AXIS];

    void Set(const PATHGROUND& ground);
    // Those that the tile lying row and column (-1 to 1) from this one has beyond its border
    void AddTo(CPathCrc& crc, int32_t row, int32_t column) const;
};

// The ground of the cells beyond a tile's borders, one cell wide: a contact on an edge can lie a little outside.
struct PATHGROUNDBORDER {
    float rows[2][PATHCELLS_PER_AREA_AXIS + 2]; // rows -1 and 512, columns -1 to 512
    float columns[2][PATHCELLS_PER_AREA_AXIS + 2]; // columns -1 and 512, rows -1 to 512

    // neighbors: [row + 1][column + 1] around the tile, null for a missing one, whose cells get the height of the
    // nearest one of the tile
    void Set(const PATHGROUND& ground, const PATHGROUNDEDGES* const (&neighbors)[3][3]);
};

struct PATHCONTACT {
    uint32_t leaf; // index in PATHTREE::leaves
    const CPathFloor* floor;
    int32_t edge; // -1 inside
    C3Vector position; // the PM4 vertices' frame
};

// The contacts in the file's order: by leaf, then by floor. sight: of the tile's own objects
void MakePathContacts(int32_t x, int32_t y, const PATHTREE& tree, const PATHGROUND& ground, const PATHGROUNDBORDER& border, CPathFloorList& floors, CPathTileSight& sight, TSGrowableArray<PATHCONTACT>& contacts);

#endif
