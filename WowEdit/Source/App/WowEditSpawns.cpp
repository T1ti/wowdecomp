#include "WowEdit/Source/App/WowEditSpawns.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cmath>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/LockRec.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"
#include "WowEdit/Source/WowEditDraw.h"

// See WowEditSpawns.h.

// ---- Points

struct SpawnPoint {
    C3Vector position;
    float facing;
    WOWEDITSPAWNKIND kind;
    uint8_t flags;
    uint32_t name; // offset in s_names
};

static int32_t s_spawnMapId = -1;
static TSGrowableArray<SpawnPoint> s_points;
static TSGrowableArray<char> s_names;
static TSGrowableArray<C3Vector> s_pathPoints;
static TSGrowableArray<uint32_t> s_pathCounts;

static const CImVector SPAWN_COLOR_GAMEOBJECT(0x20, 0xC0, 0xFF, 0x90); // B G R A: translucent gold
static const CImVector SPAWN_COLOR_SELECTED(0xFF, 0xFF, 0xFF, 0xC0);
static const float SPAWN_PATH_LIFT = 0.5f;

void WowEditSetSpawnPoints(int32_t mapId, const WowEditSpawnPoint* points, uint32_t count) {
    s_spawnMapId = mapId;
    s_points.SetCount(count);
    s_names.SetCount(0);

    for (uint32_t i = 0; i < count; i++) {
        SpawnPoint& point = s_points[i];
        point.position = C3Vector(points[i].x, points[i].y, points[i].z);
        point.facing = points[i].facing;
        point.kind = points[i].kind;
        point.flags = points[i].flags;
        point.name = s_names.Count();

        const char* name = points[i].name ? points[i].name : "";
        const uint32_t length = static_cast<uint32_t>(strlen(name)) + 1;
        const uint32_t at = s_names.Count();
        s_names.SetCount(at + length);
        memcpy(&s_names[at], name, length);
    }
}

void WowEditSetSpawnFlags(uint32_t index, uint8_t flags) {
    if (index < s_points.Count()) {
        s_points[index].flags = flags;
    }
}

void WowEditClearSpawnPoints() {
    s_spawnMapId = -1;
    s_points.SetCount(0);
    s_names.SetCount(0);
    WowEditClearSpawnPaths();
}

void WowEditClearSpawnPaths() {
    s_pathPoints.SetCount(0);
    s_pathCounts.SetCount(0);
}

void WowEditAddSpawnPath(const C3Vector* points, uint32_t count) {
    if (!count) {
        return;
    }

    const uint32_t at = s_pathPoints.Count();
    s_pathPoints.SetCount(at + count);

    // Waypoints are on the ground: lifted, so the lines between them stay over it.
    for (uint32_t i = 0; i < count; i++) {
        s_pathPoints[at + i] = C3Vector(points[i].x, points[i].y, points[i].z + SPAWN_PATH_LIFT);
    }

    *s_pathCounts.New() = count;
}

void WowEditDrawSpawnPoints(const C3Vector& camera, int32_t mapId) {
    if (mapId != s_spawnMapId) {
        return;
    }

    const float range = WOWEDIT_SPAWN_DRAW_RANGE * WOWEDIT_SPAWN_DRAW_RANGE;

    for (uint32_t i = 0; i < s_points.Count(); i++) {
        const SpawnPoint& point = s_points[i];

        if (!(point.flags & WOWEDITSPAWN_SHOWN)) {
            continue;
        }

        const float dx = point.position.x - camera.x;
        const float dy = point.position.y - camera.y;
        const float dz = point.position.z - camera.z;

        if (dx * dx + dy * dy + dz * dz > range) {
            continue;
        }

        // At the spawn's own height: the server's position is on the ground already, and probing the ground for
        // hundreds of markers each frame costs more than it shows.
        if (point.flags & WOWEDITSPAWN_SELECTED) {
            WowEditDrawSpawn(point.position, point.facing, 0.9f, SPAWN_COLOR_SELECTED, WOWEDIT_PLACE_AS_GIVEN);
            WowEditDrawOrientation(point.position, point.facing, 2.0f, WOWEDIT_COLOR_ORIENTATION, WOWEDIT_COLOR_FACING,
                WOWEDIT_PLACE_AS_GIVEN);
            const C3Vector label(point.position.x, point.position.y, point.position.z + 2.5f);
            GxuDebugDrawText3D(&s_names[point.name], label, SPAWN_COLOR_SELECTED);
        } else {
            const CImVector& color = point.kind == WOWEDITSPAWN_GAMEOBJECT ? SPAWN_COLOR_GAMEOBJECT : WOWEDIT_COLOR_SPAWN;
            WowEditDrawSpawn(point.position, point.facing, 0.6f, color, WOWEDIT_PLACE_AS_GIVEN);
        }
    }

    uint32_t first = 0;

    for (uint32_t i = 0; i < s_pathCounts.Count(); i++) {
        WowEditDrawPath(&s_pathPoints[first], s_pathCounts[i], 0.4f, WOWEDIT_COLOR_PATH_POINT, WOWEDIT_COLOR_PATH_LINE,
            WOWEDIT_PLACE_AS_GIVEN);
        first += s_pathCounts[i];
    }
}

// ---- Places

// The area IDs of a tile's 256 chunks, read from its file once per map (row by row: chunk x + chunk y * 16).
struct TileAreas {
    uint32_t area[MAP_CHUNKS_PER_AREA];
};

static char s_areaMapPath[256];
static TileAreas* s_tileAreas[MAP_AREAS_PER_AXIS * MAP_AREAS_PER_AXIS];

static void ForgetTileAreas() {
    for (TileAreas*& tile : s_tileAreas) {
        delete tile;
        tile = nullptr;
    }
}

static const TileAreas& ReadTileAreas(uint32_t tile) {
    TileAreas*& areas = s_tileAreas[tile];

    if (areas) {
        return *areas;
    }

    areas = new TileAreas();
    memset(areas, 0, sizeof(*areas));

    char path[260];
    WowEditTilePath(tile, path);
    void* file = nullptr;
    uint32_t size = 0;

    if (!SFileLoadFileEx(nullptr, path, &file, &size, 0, 0, nullptr)) {
        return *areas;
    }

    CWowEditAdtView view;

    if (view.Open(file, size)) {
        for (int32_t y = 0; y < MAP_CHUNKS_PER_AREA_AXIS; y++) {
            for (int32_t x = 0; x < MAP_CHUNKS_PER_AREA_AXIS; x++) {
                WowEditAdtChunk chunk;

                if (view.GetChunk(x, y, chunk)) {
                    areas->area[x + y * MAP_CHUNKS_PER_AREA_AXIS] = chunk.header->areaid;
                }
            }
        }
    }

    SFileUnloadFile(file);
    return *areas;
}

int32_t WowEditGetTerrainArea(float x, float y) {
    if (!CMap::mapPath[0]) {
        return 0;
    }

    // Another map since the tiles were read.
    if (SStrCmpI(s_areaMapPath, CMap::mapPath, sizeof(s_areaMapPath))) {
        ForgetTileAreas();
        SStrCopy(s_areaMapPath, CMap::mapPath, sizeof(s_areaMapPath));
    }

    // CMap::PrepareArea: chunk x runs down world y from the map's corner, chunk y down world x.
    const float chunkSize = HALF_WORLD_SIZE * 2.0f / MAP_CHUNKS_PER_MAP_AXIS;
    const int32_t chunkX = static_cast<int32_t>(floorf((HALF_WORLD_SIZE - y) / chunkSize));
    const int32_t chunkY = static_cast<int32_t>(floorf((HALF_WORLD_SIZE - x) / chunkSize));

    if (chunkX < 0 || chunkY < 0 || chunkX >= MAP_CHUNKS_PER_MAP_AXIS || chunkY >= MAP_CHUNKS_PER_MAP_AXIS) {
        return 0;
    }

    const uint32_t key = WowEditChunkKey(chunkX, chunkY);
    const TileAreas& areas = ReadTileAreas(WowEditChunkTile(key));
    return static_cast<int32_t>(
        areas.area[(chunkX % MAP_CHUNKS_PER_AREA_AXIS) + (chunkY % MAP_CHUNKS_PER_AREA_AXIS) * MAP_CHUNKS_PER_AREA_AXIS]);
}

bool WowEditGetAreaTitle(int32_t areaId, char* title, size_t size) {
    const AreaTableRec* area = areaId > 0 ? g_areaTableDB.GetRecord(areaId) : nullptr;

    if (!area || !area->m_AreaName_lang) {
        return false;
    }

    const AreaTableRec* zone = area->m_parentAreaID > 0 ? g_areaTableDB.GetRecord(area->m_parentAreaID) : nullptr;

    if (zone && zone->m_AreaName_lang && zone->m_AreaName_lang[0]) {
        SStrPrintf(title, size, "%s - %s", zone->m_AreaName_lang, area->m_AreaName_lang);
    } else {
        SStrCopy(title, area->m_AreaName_lang, size);
    }

    return true;
}

int32_t WowEditGetZoneOf(int32_t areaId) {
    const AreaTableRec* area = areaId > 0 ? g_areaTableDB.GetRecord(areaId) : nullptr;

    // A few levels at most; the bound only guards against a loop in edited data.
    for (int32_t depth = 0; area && area->m_parentAreaID > 0 && depth < 8; depth++) {
        const AreaTableRec* parent = g_areaTableDB.GetRecord(area->m_parentAreaID);

        if (!parent) {
            break;
        }

        area = parent;
    }

    return area ? area->m_ID : 0;
}

bool WowEditIsContinent(int32_t mapId) {
    const MapRec* map = mapId >= 0 ? g_mapDB.GetRecord(mapId) : nullptr;
    return map && map->m_instanceType == MAP_INSTANCE_TYPE_NOT_INSTANCED;
}

const char* WowEditGetMapName(int32_t mapId) {
    const MapRec* map = mapId >= 0 ? g_mapDB.GetRecord(mapId) : nullptr;
    return map && map->m_MapName_lang ? map->m_MapName_lang : "";
}

int32_t WowEditGetLockSkill(int32_t lockId) {
    const LockRec* lock = lockId > 0 ? g_lockDB.GetRecord(lockId) : nullptr;

    if (!lock) {
        return 0;
    }

    for (int32_t i = 0; i < NUM_LOCK_KEYS; i++) {
        if (lock->m_type[i] == LOCK_KEY_SKILL) {
            return lock->m_Index[i];
        }
    }

    return 0;
}

#endif
