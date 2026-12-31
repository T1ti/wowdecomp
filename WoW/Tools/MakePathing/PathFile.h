#ifndef WOW_TOOLS_MAKEPATHING_PATHFILE_H
#define WOW_TOOLS_MAKEPATHING_PATHFILE_H

// A pathing file, PM4 or PD4 (WoW/Common/PathingDefs.h).

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "PathData.h"
#include "PathFloorList.h"
#include "WoW/Common/PathingDefs.h"

struct PATHBUILDING {
    uint32_t uniqueId;
    char states[NUM_DESTRUCTIBLE_STATES - 1][PATHDATA_MAX_NAME]; // MDBF, from DESTRUCTIBLE_STATE_DAMAGED on: empty for none
};

class CPathFile {
    public:
    uint32_t m_version = PATHINGVERSION_3_3_5;
    uint32_t m_crc = 0; // MCRC, in the files of versions that have one
    bool m_isTile = false; // PM4: it has the next five
    TSGrowableArray<SMPathContact> m_contacts;
    TSGrowableArray<SMPathCell> m_cells;
    TSGrowableArray<PATHBUILDING> m_buildings;
    TSGrowableArray<SMPathBuildingState> m_buildingStates;
    TSGrowableArray<SMPathBuildingSurface> m_buildingSurfaces;
    SMPathHeader m_header = {};
    TSGrowableArray<C3Vector> m_portalVertices;
    TSGrowableArray<uint32_t> m_portalIndices;
    TSGrowableArray<C3Vector> m_graphPoints;
    TSGrowableArray<SMPathLink> m_links;
    TSGrowableArray<C3Vector> m_vertices;
    TSGrowableArray<uint32_t> m_indices;
    TSGrowableArray<SMPathSurface> m_surfaces;

    // MSHD to MSUR: the same of a tile and of a model. box: of everything in the file. False when there are more
    // surfaces than a link can name. Of a surface's links the first PATHSURFACE_MAX_LINKS stay.
    bool SetSurfaces(CPathFloorList& floors, const CAaBox& box);
    // Without links, portals and points: what a tile needs of a model
    void KeepSurfaces();
    // That much of a file. False when it is broken
    bool ReadSurfaces(const uint8_t* data, uint32_t size);
    // Under another name first: what is there under this one is always whole. crc: of the bytes, when not null
    bool Save(const char* project, const char* name, uint32_t* crc) const;

    private:
    void Write(TSGrowableArray<uint8_t>& data) const;
};

#endif
