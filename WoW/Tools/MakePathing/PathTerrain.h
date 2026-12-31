#ifndef WOW_TOOLS_MAKEPATHING_PATHTERRAIN_H
#define WOW_TOOLS_MAKEPATHING_PATHTERRAIN_H

// The ground of a tile: 512 x 512 cells, each with its height and what it is, and the quadtree of equal ones (MPRR).
// Cells are [row][column]: rows along the file's y, columns along its x.

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "PathArea.h"
#include "PathObjectDef.h"
#include "WoW/Common/PathingDefs.h"

// The bake's ground: one height a cell.
struct PATHGROUND {
    float height[PATHCELLS_PER_AREA_AXIS][PATHCELLS_PER_AREA_AXIS];
};

void MakePathGround(const PATHTERRAIN& terrain, PATHGROUND& ground);

struct PATHLEAF {
    uint32_t node; // in the tree
    uint8_t type; // PATHCELL_TYPE
    int32_t firstX;
    int32_t firstY;
    int32_t size; // cells a side
    float liquidHeight; // the leaf's surface, when type has PATHCELL_FLAG_LIQUID
};

struct PATHTREE {
    TSGrowableArray<SMPathCell> nodes; // the 256 chunks, then the rest of each depth first; without contacts yet
    TSGrowableArray<PATHLEAF> leaves; // depth first: the order of the contacts
};

// terrain null: the tile has no ground (inferred: covered all over, as a hole is).
void MakePathTree(int32_t x, int32_t y, const PATHTERRAIN* terrain, const PATHGROUND* ground, const TSGrowableArray<CPathObjectDef*>& objectDefs, PATHTREE& tree);

// A border of a tile along either axis, as the bake has it: the high side is the low one plus the rounded width, so two
// neighbors do not always share it.
float GetTileBorder(int32_t tile, bool isHigh);

// Tiles from corner to corner
struct PATHTILERANGE {
    int32_t firstX;
    int32_t firstY;
    int32_t lastX;
    int32_t lastY;

    bool IsInside(int32_t x, int32_t y) const {
        return x >= this->firstX && x <= this->lastX && y >= this->firstY && y <= this->lastY;
    }
};

// The tiles of the map that a box in the frame of the PM4 files stands on or comes closer to than reach. False without
// any
bool GetTileRange(const CAaBox& box, float reach, PATHTILERANGE& range);

// The ends of a square of cells along one axis of the frame, as the bake has them: the chunk's halved down
void GetCellRange(int32_t tile, int32_t first, int32_t size, float& low, float& high);
// The middle of a cell of that square
float GetCellCenter(int32_t tile, int32_t cell, int32_t first, int32_t size);

#endif
