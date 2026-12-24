#ifndef WOWEDIT_SOURCE_APP_WOWEDITLOWDETAILFILE_H
#define WOWEDIT_SOURCE_APP_WOWEDITLOWDETAILFILE_H

// WowEdit: the terrain on the horizon, World\Maps\<map>\<map>.wdl (port), which the client draws beyond the loaded
// tiles (CMapLowDetail). It is made from the ADTs. Blizzard's tool for it is not known; its rules come from comparing
// its files with the ADTs beside them (docs/Deployment.md has the figures):
//
// - The outer 17x17 heights are the corners of the tile's chunks: the first height of each chunk, and for the last
//   column and row the far corners of the tile's own last chunks.
// - The inner 16x16 heights are the mean of the chunk's 8x8 first outer heights: the last row and column, which belong
//   to the next chunks, and the inner heights are not in it. Summed as 32-bit floats.
// - Both are whole yards, with the fraction cut off towards zero.
// - A chunk is a hole (MAHO) only when all 16 of its hole bits are set.
// - The WMOs are those the tiles place that have a low detail version beside them, <name>_low.wmo: the same placement
//   (MODF) with the other name.
//
// Saving terrain or holes updates the edited tiles (CWowEditSession::SaveChanges); WowEditLowDetail.h rebuilds the
// whole file.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/WorldClient/CMap.h"

class C3Vector;
class CWowEditAdtView;

class CWowEditLowDetail {
    public:
    CWowEditLowDetail();

    // The open map's file as it is read now. False when there is none, or it is not one.
    bool Load();
    // From the ADTs of the open map's WDT. A tile that cannot be read keeps what the file loaded before has for it.
    // Returns how many could not.
    uint32_t Build();
    // One tile, from its ADT. WMOs are added or moved, not removed: another tile may place them too. False, with
    // nothing changed, when a chunk is missing from the ADT.
    bool SetTile(uint32_t tile, const CWowEditAdtView& adt);
    // Whether the calls above changed anything since Load.
    bool IsChanged() const {
        return this->m_changed;
    }
    void Write(TSGrowableArray<uint8_t>& data);
    // The height at the nearest chunk corner. False where the file has no terrain.
    bool GetHeight(const C3Vector& position, float& height) const;

    uint32_t GetTileCount() const;
    uint32_t GetMapObjCount() const {
        return this->m_mapObjDefs.Count();
    }

    private:
    struct Area {
        // As in the file: MARE, then MAHO.
        int16_t heights[LOW_DETAIL_VERTEX_COUNT];
        uint16_t holes[LOW_DETAIL_CELLS_PER_AXIS];
    };

    struct Name {
        char name[260];
    };

    void SetMapObj(const char* name, const SMMapObjDef& def);
    void Clear();

    TSGrowableArray<Area> m_areas; // MAP_AREA_COUNT
    bool m_hasArea[MAP_AREA_COUNT];
    TSGrowableArray<Name> m_names;
    TSGrowableArray<SMMapObjDef> m_mapObjDefs; // nameId: into m_names
    bool m_changed = false;
};

// The open map's file, in the client's layout.
void WowEditLowDetailPath(char (&path)[260]);
// The view takes the file again.
void WowEditLowDetailReload();

#endif

#endif
