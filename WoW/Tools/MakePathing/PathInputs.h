#ifndef WOW_TOOLS_MAKEPATHING_PATHINPUTS_H
#define WOW_TOOLS_MAKEPATHING_PATHINPUTS_H

// What a tile is made from, and what of it the tiles round it are made from: known without making any floors, so which
// tiles a change touches is known before the work starts.
//
// Two things of a tile go into its neighbors' files: the links to its floors at their border, and the height of its
// ground along it. A link names a floor by its number, and every object with floors counts in these numbers. So a
// neighbor needs either all of the tile's objects, when one of them reaches over the border, or none.

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "PathArea.h"
#include "PathContacts.h"
#include "PathData.h"
#include "PathResources.h"
#include "PathTerrain.h"

class CPathInputs {
    public:
    // The CRC of all that the tile alone is made from: its ADT and its models. 0 when it is missing or broken
    uint32_t m_crc = 0;
    // Where those of its objects stand that are solid and reach other tiles
    TSGrowableArray<PATHTILERANGE> m_reaches;

    PATHAREA_RESULT Load(CPathResources& resources, const char* map, int32_t x, int32_t y);
    // Of a map that is one WMO: every tile hangs on it.
    void SetMapObj(CPathResources& resources, const CPathMapHeader& header);

    // The CRC of what the tile that lies row and column (-1 to 1) from this one needs of it
    uint32_t GetBorderCrc(int32_t row, int32_t column) const {
        return this->m_borderCrcs[row + 1][column + 1];
    }

    private:
    int32_t m_x = 0;
    int32_t m_y = 0;
    bool m_hasFloorsAt[3][3] = {}; // [row + 1][column + 1]: within reach of the tile there
    uint32_t m_borderCrcs[3][3] = {};

    // def: SMMapObjDef or SMDoodadDef, the row that places the model
    template <class T>
    void AddObject(const PATHRESOURCEINFO& info, const T& def);
    void AddBox(const CAaBox& box, bool hasFloors);
    void SetBorders(uint32_t objectsCrc, const PATHGROUNDEDGES* edges);
};

#endif
