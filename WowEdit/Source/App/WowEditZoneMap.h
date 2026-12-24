#ifndef WOWEDIT_SOURCE_APP_WOWEDITZONEMAP_H
#define WOWEDIT_SOURCE_APP_WOWEDITZONEMAP_H

// WowEdit: the zones of a continent on the world map, Interface\WorldMap\<continent>.zmp (port). The client names the
// zone under the cursor with it (CGWorldMap::InitializeGame, WorldMapContinentInfo::m_zoneMap).
//
// The file is 128x128 area IDs over the whole map, a row for each step south: a cell for 8x8 chunks, a quarter of a
// tile, with the area ID of its first (north-west) chunk. Blizzard's tool for it is not known; this comes from
// comparing its files with the ADTs (docs/Deployment.md has the figures).
//
// Some cells of Blizzard's were set by hand. The zones of the blood elves and the draenei are on the Expansion01 map,
// but shown on Azeroth and Kalimdor (WorldMapArea's m_displayMapID); their cells there are blocks around the picture.
// A few cities are in too that no chunk has the area of. Such cells stay:
//
// - Saving area edits changes a cell only when it had the area its chunk had before.
// - A rebuild keeps a cell when no chunk of the map has its area.
//
// Console: rebuildZoneMap rebuilds the open map's.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class CWowEditAdtView;

static const int32_t WOWEDIT_ZONE_MAP_SIZE = 128;
static const int32_t WOWEDIT_ZONE_MAP_TILE_CELLS = 2; // along each side of a tile

// The area IDs of a tile's cells.
struct WowEditZoneMapTile {
    int32_t areaIds[WOWEDIT_ZONE_MAP_TILE_CELLS][WOWEDIT_ZONE_MAP_TILE_CELLS];
};

class CWowEditZoneMap {
    public:
    // The open map's file, in the client's layout. False when the map is not a continent of the world map.
    static bool GetPath(char (&path)[260]);
    // False, with nothing changed, when a chunk is missing from the ADT.
    static bool ReadTile(const CWowEditAdtView& adt, WowEditZoneMapTile& tile);

    CWowEditZoneMap();
    // The open map's file as it is read now. False when there is none, or it has another size.
    bool Load();
    // From the ADTs of the open map's WDT, over what the file loaded before has. Returns how many tiles could not be
    // read; their cells stay.
    uint32_t Build();
    // A tile whose area IDs were edited.
    void UpdateTile(uint32_t tile, const WowEditZoneMapTile& before, const WowEditZoneMapTile& after);
    // Whether the calls above changed anything since Load.
    bool IsChanged() const {
        return this->m_changed;
    }
    const void* GetData() const {
        return this->m_areaIds;
    }
    static uint32_t GetSize() {
        return sizeof(m_areaIds);
    }

    private:
    int32_t m_areaIds[WOWEDIT_ZONE_MAP_SIZE][WOWEDIT_ZONE_MAP_SIZE];
    bool m_changed = false;
};

enum WOWEDITZONEMAPRESULT {
    WOWEDITZONEMAP_REBUILT,
    WOWEDITZONEMAP_NO_CONTINENT, // the open map is not on the world map
    WOWEDITZONEMAP_FAILED, // the console tells why
};

// Rebuilds the open map's file into the project, from its tiles as they are saved.
WOWEDITZONEMAPRESULT WowEditZoneMapRebuild(uint32_t& failed);
void WowEditZoneMapInitialize();

#endif

#endif
