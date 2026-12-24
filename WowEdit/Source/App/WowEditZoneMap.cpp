#include "WowEdit/Source/App/WowEditZoneMap.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdio>
#include <cstring>
#include <windows.h>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"
#include "WowEdit/Source/App/WowEditAssets.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See WowEditZoneMap.h.

static const int32_t CELL_CHUNKS = MAP_CHUNKS_PER_AREA_AXIS / WOWEDIT_ZONE_MAP_TILE_CELLS;

// As CGWorldMap::InitializeGame: the continents are the WorldMapArea records without an area.
bool CWowEditZoneMap::GetPath(char (&path)[260]) {
    const int32_t mapId = WowEditWorldGetMapId();

    for (int32_t i = 0; i < g_worldMapAreaDB.GetNumRecords(); i++) {
        const WorldMapAreaRec* area = g_worldMapAreaDB.GetRecordByIndex(i);

        if (area && !area->m_areaID && area->m_mapID == mapId) {
            return snprintf(path, sizeof(path), "Interface\\WorldMap\\%s.zmp", area->m_areaName) < static_cast<int>(sizeof(path));
        }
    }

    return false;
}

bool CWowEditZoneMap::ReadTile(const CWowEditAdtView& adt, WowEditZoneMapTile& tile) {
    WowEditZoneMapTile read;

    for (int32_t y = 0; y < WOWEDIT_ZONE_MAP_TILE_CELLS; y++) {
        for (int32_t x = 0; x < WOWEDIT_ZONE_MAP_TILE_CELLS; x++) {
            WowEditAdtChunk chunk;

            if (!adt.GetChunk(x * CELL_CHUNKS, y * CELL_CHUNKS, chunk)) {
                return false;
            }

            read.areaIds[y][x] = static_cast<int32_t>(chunk.header->areaid);
        }
    }

    tile = read;
    return true;
}

CWowEditZoneMap::CWowEditZoneMap() {
    memset(this->m_areaIds, 0, sizeof(this->m_areaIds));
}

bool CWowEditZoneMap::Load() {
    memset(this->m_areaIds, 0, sizeof(this->m_areaIds));
    this->m_changed = false;

    char path[260];
    void* data = nullptr;
    uint32_t size = 0;

    if (!GetPath(path) || !SFileLoadFileEx(nullptr, path, &data, &size, 0, 0, nullptr)) {
        return false;
    }

    const bool valid = size == sizeof(this->m_areaIds);

    if (valid) {
        memcpy(this->m_areaIds, data, sizeof(this->m_areaIds));
    } else {
        ConsolePrintf("WowEdit: %s is not a zone map", path);
    }

    SFileUnloadFile(data);
    return valid;
}

void CWowEditZoneMap::UpdateTile(uint32_t tile, const WowEditZoneMapTile& before, const WowEditZoneMapTile& after) {
    const uint32_t cellX = tile % MAP_AREAS_PER_AXIS * WOWEDIT_ZONE_MAP_TILE_CELLS;
    const uint32_t cellY = tile / MAP_AREAS_PER_AXIS * WOWEDIT_ZONE_MAP_TILE_CELLS;

    for (int32_t y = 0; y < WOWEDIT_ZONE_MAP_TILE_CELLS; y++) {
        for (int32_t x = 0; x < WOWEDIT_ZONE_MAP_TILE_CELLS; x++) {
            int32_t& areaId = this->m_areaIds[cellY + y][cellX + x];

            if (areaId == before.areaIds[y][x] && areaId != after.areaIds[y][x]) {
                areaId = after.areaIds[y][x];
                this->m_changed = true;
            }
        }
    }
}

// The areas in the file, and whether a chunk of the map has them.
struct ZoneMapArea {
    int32_t areaId;
    bool onMap;
};

static ZoneMapArea* FindArea(TSGrowableArray<ZoneMapArea>& areas, int32_t areaId) {
    for (uint32_t i = 0; i < areas.Count(); i++) {
        if (areas[i].areaId == areaId) {
            return &areas[i];
        }
    }

    return nullptr;
}

uint32_t CWowEditZoneMap::Build() {
    TSGrowableArray<ZoneMapArea> areas;

    for (int32_t y = 0; y < WOWEDIT_ZONE_MAP_SIZE; y++) {
        for (int32_t x = 0; x < WOWEDIT_ZONE_MAP_SIZE; x++) {
            if (!FindArea(areas, this->m_areaIds[y][x])) {
                ZoneMapArea* area = areas.New();
                area->areaId = this->m_areaIds[y][x];
                area->onMap = false;
            }
        }
    }

    // A tile the map does not have counts as area 0.
    TSGrowableArray<WowEditZoneMapTile> tiles;
    tiles.SetCount(MAP_AREA_COUNT);
    memset(&tiles[0], 0, MAP_AREA_COUNT * sizeof(WowEditZoneMapTile));
    bool unread[MAP_AREA_COUNT] = {};
    uint32_t failed = 0;

    for (uint32_t i = 0; i < MAP_AREA_COUNT; i++) {
        if (!(CMap::m_areaInfo[i].flags & SMAreaInfo::FLAG_EXISTS)) {
            continue;
        }

        char path[260];
        WowEditTilePath(i, path);
        void* data = nullptr;
        uint32_t size = 0;
        unread[i] = true;

        if (SFileLoadFileEx(nullptr, path, &data, &size, 0, 0, nullptr)) {
            CWowEditAdtView adt;

            if (adt.Open(data, size)) {
                unread[i] = !ReadTile(adt, tiles[i]);
                ZoneMapArea* last = nullptr;

                for (int32_t chunkIndex = 0; chunkIndex < MAP_CHUNKS_PER_AREA; chunkIndex++) {
                    WowEditAdtChunk chunk;

                    if (!adt.GetChunk(chunkIndex % MAP_CHUNKS_PER_AREA_AXIS, chunkIndex / MAP_CHUNKS_PER_AREA_AXIS, chunk)) {
                        continue;
                    }

                    // Neighbors mostly have the same area.
                    const auto areaId = static_cast<int32_t>(chunk.header->areaid);

                    if (!last || last->areaId != areaId) {
                        last = FindArea(areas, areaId);
                    }

                    if (last) {
                        last->onMap = true;
                    }
                }
            }

            SFileUnloadFile(data);
        }

        if (unread[i]) {
            ConsolePrintf("WowEdit: could not read the areas of %s", path);
            failed++;
        }
    }

    for (int32_t y = 0; y < WOWEDIT_ZONE_MAP_SIZE; y++) {
        for (int32_t x = 0; x < WOWEDIT_ZONE_MAP_SIZE; x++) {
            const int32_t tile = x / WOWEDIT_ZONE_MAP_TILE_CELLS + y / WOWEDIT_ZONE_MAP_TILE_CELLS * MAP_AREAS_PER_AXIS;
            const int32_t areaId = tiles[tile].areaIds[y % WOWEDIT_ZONE_MAP_TILE_CELLS][x % WOWEDIT_ZONE_MAP_TILE_CELLS];
            int32_t& cell = this->m_areaIds[y][x];

            if (cell != areaId && !unread[tile] && (!cell || FindArea(areas, cell)->onMap)) {
                cell = areaId;
                this->m_changed = true;
            }
        }
    }

    return failed;
}

// ---- The open map

WOWEDITZONEMAPRESULT WowEditZoneMapRebuild(uint32_t& failed) {
    failed = 0;
    WowEditAssetsUpdate();

    char path[260];
    if (!CWowEditZoneMap::GetPath(path)) {
        ConsolePrintf("WowEdit: the open map is not a continent of the world map");
        return WOWEDITZONEMAP_NO_CONTINENT;
    }

    char project[MAX_PATH];
    char target[MAX_PATH];
    WowEditGetProjectPath(project, sizeof(project));

    if (!project[0] || snprintf(target, sizeof(target), "%s%s", project, path) >= static_cast<int>(sizeof(target))) {
        ConsolePrintf("WowEdit: no project folder for %s, or its path is too long", path);
        return WOWEDITZONEMAP_FAILED;
    }

    CWowEditZoneMap zoneMap;
    zoneMap.Load();
    failed = zoneMap.Build();
    CWowEditTileWriter writer;

    if (!writer.Stage(target, zoneMap.GetData(), CWowEditZoneMap::GetSize()) || !writer.Publish()) {
        ConsolePrintf("WowEdit: could not write %s", target);
        return WOWEDITZONEMAP_FAILED;
    }

    ConsolePrintf("WowEdit: rebuilt %s: %u tiles could not be read", target, failed);
    return WOWEDITZONEMAP_REBUILT;
}

static int32_t CommandRebuildZoneMap(const char* command, const char* arguments) {
    uint32_t failed;
    WowEditZoneMapRebuild(failed);
    return 1;
}

void WowEditZoneMapInitialize() {
    ConsoleCommandRegister("rebuildZoneMap", CommandRebuildZoneMap, CATEGORY_DEBUG, "WowEdit: rebuildZoneMap: make the open continent's world map zones (.zmp) again from its tiles");
}

#endif
