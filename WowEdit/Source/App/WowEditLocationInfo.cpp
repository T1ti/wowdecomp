#include "WowEdit/Source/App/WowEditLocationInfo.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdarg>
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "WowEdit/Source/App/WowEditPick.h"
#include "WowEdit/Source/App/WowEditWorldView.h"

// See WowEditLocationInfo.h.

static const uint32_t MAX_LINES = 8;
static const float LINE_X = 0.02f;
// Screen text y runs down from the top of the view: under the Area List tool's status line.
static const float FIRST_LINE_Y = 0.18f;
static const float LINE_STEP = 0.025f;

// GxuDebugDrawText's text holds 128 characters.
static char s_lines[MAX_LINES][128];
static uint32_t s_lineCount;

static void AddLine(const char* format, ...) {
    if (s_lineCount >= MAX_LINES) {
        return;
    }

    va_list args;
    va_start(args, format);
    SStrVPrintf(s_lines[s_lineCount], sizeof(s_lines[0]), format, args);
    va_end(args);
    ConsolePrintf("WowEdit: %s", s_lines[s_lineCount]);
    s_lineCount++;
}

static const char* Name(const char* name) {
    return name && *name ? name : "?";
}

void WowEditLocationInfoClear() {
    s_lineCount = 0;
}

void WowEditLocationInfoReport(const C3Vector& start, const C3Vector& end) {
    WowEditLocationInfoClear();

    // Static: the hit-test debug info is about 2 KB.
    static WowEditLocation location;

    if (!WowEditPickLocation(start, end, location)) {
        AddLine("Location: nothing under the cursor");
        return;
    }

    AddLine("Location: %.2f %.2f %.2f", location.point.x, location.point.y, location.point.z);

    if (const CMapChunk* chunk = location.chunk) {
        // The chunk offsets run across the whole map; the ADT files are named by the area's X then Y.
        const int32_t x = chunk->cOffset.x;
        const int32_t y = chunk->cOffset.y;
        AddLine("ADT %d_%d, chunk %d %d", x / MAP_CHUNKS_PER_AREA_AXIS, y / MAP_CHUNKS_PER_AREA_AXIS, x % MAP_CHUNKS_PER_AREA_AXIS, y % MAP_CHUNKS_PER_AREA_AXIS);

        const int32_t areaId = WowEditWorldGetAreaId(*chunk);
        const AreaTableRec* area = areaId ? g_areaTableDB.GetRecord(areaId) : nullptr;
        const AreaTableRec* zone = area && area->m_parentAreaID ? g_areaTableDB.GetRecord(area->m_parentAreaID) : nullptr;

        if (zone) {
            AddLine("Area %s (%d), in %s (%d)", Name(area->m_AreaName_lang), areaId, Name(zone->m_AreaName_lang), zone->m_ID);
        } else {
            AddLine("Area %s (%d)", area ? Name(area->m_AreaName_lang) : "none", areaId);
        }
    }

    const World::HitTestDebug& model = location.model;

    // The models from the one hit out (an M2 and the models it is attached to, or a WMO group).
    for (uint32_t i = 0; i < model.m_numModels && i < 2; i++) {
        const World::HitTestDebug::Model& entry = model.m_models[i];

        if (model.m_type == World::HitTestDebug::TYPE_MAP_OBJ_GROUP) {
            AddLine("WMO %s, group %u %s", Name(entry.m_name), entry.m_groupNum, Name(entry.m_groupName));
        } else {
            AddLine("M2 %s", Name(entry.m_name));
        }
    }

    // What the object hangs from: WMO groups (a doodad set's M2) or chunks ("Terrain", with no group name).
    for (uint32_t i = 0; i < model.m_numParents && i < 2; i++) {
        const World::HitTestDebug::Parent& parent = model.m_parents[i];

        if (parent.m_groupName) {
            AddLine("in WMO %s, group %s", Name(parent.m_name), parent.m_groupName);
        } else {
            AddLine("on chunk %d %d", parent.m_chunkOffset.x, parent.m_chunkOffset.y);
        }
    }
}

void WowEditLocationInfoDraw() {
    for (uint32_t i = 0; i < s_lineCount; i++) {
        GxuDebugDrawText(s_lines[i], LINE_X, FIRST_LINE_Y + LINE_STEP * i, CImVector(0xFF, 0xFF, 0xC0, 0xFF));
    }
}

#endif
