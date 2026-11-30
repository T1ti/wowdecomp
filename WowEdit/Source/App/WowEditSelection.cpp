#include "WowEdit/Source/App/WowEditSelection.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cmath>
#include <cstring>
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/MapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"

// See WowEditSelection.h.

// What a pick hits: the WMOs' render faces and the M2s' render batches (as the game's mouse hit test,
// WORLD_QUERY_RENDER_HIT_TEST_MASK) of the selectable kinds, and the terrain, which always hides what is behind it.
static const CImVector SELECTION_BOX_COLOR(0xFF, 0xFF, 0xFF, 0xFF); // white
// The local axes, translucent (B, G, R, A): x red, y green, z blue, from the base, each this much longer than the box
// along it.
static const CImVector SELECTION_AXIS_COLORS[3] = {
    CImVector(0x30, 0x30, 0xFF, 0xA0),
    CImVector(0x30, 0xFF, 0x30, 0xA0),
    CImVector(0xFF, 0x60, 0x30, 0xA0),
};
static const float SELECTION_AXIS_OVERHANG = 5.0f; // yards, over the box's length

// One selected object. A copy of what it shows, not the map object, which the client frees when its tile streams out.
struct SelectionEntry {
    WOWEDITSELECTKIND kind;
    int32_t mapId;
    char name[260];
    C3Vector boxMin; // in the placement's space
    C3Vector boxMax;
    C44Matrix transform; // placement to world (row vectors)
};

struct PendingSelect {
    float x;
    float y;
    bool additive;
};

static TSGrowableArray<SelectionEntry> s_selection;
static TSGrowableArray<PendingSelect> s_pendingSelects;
static bool s_cursorMode;
static uint32_t s_toolSelectKinds;

uint32_t WowEditGetSelectKinds() {
    return (s_cursorMode ? WOWEDITSELECT_MAP_OBJECTS : 0) | s_toolSelectKinds;
}

static void RemoveEntry(uint32_t index) {
    for (uint32_t i = index + 1; i < s_selection.Count(); i++) {
        s_selection.m_data[i - 1] = s_selection.m_data[i];
    }

    s_selection.SetCount(s_selection.Count() - 1);
}

// The entries of kinds no longer selectable go.
static void DropUnselectable() {
    const uint32_t kinds = WowEditGetSelectKinds();

    for (uint32_t i = s_selection.Count(); i-- > 0;) {
        if (!(kinds & s_selection.m_data[i].kind)) {
            RemoveEntry(i);
        }
    }
}

void WowEditSetCursorMode(bool on) {
    s_cursorMode = on;
    DropUnselectable();
}

bool WowEditGetCursorMode() {
    return s_cursorMode;
}

void WowEditSetToolSelectKinds(uint32_t kinds) {
    s_toolSelectKinds = kinds;
    DropUnselectable();
}

void WowEditQueueSelect(float x, float y, bool additive) {
    if (WowEditGetSelectKinds() && x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f) {
        PendingSelect* pick = s_pendingSelects.New();
        pick->x = x;
        pick->y = y;
        pick->additive = additive;
    }
}

void WowEditCancelSelect() {
    s_pendingSelects.SetCount(0);
}

void WowEditClearSelection() {
    s_selection.SetCount(0);
}

uint32_t WowEditGetSelectionCount() {
    return s_selection.Count();
}

static const char* FileName(const char* path) {
    const char* name = path;

    for (const char* c = path; *c; c++) {
        if (*c == '\\' || *c == '/') {
            name = c + 1;
        }
    }

    return name;
}

// A WMO placement: the WMO's own box (MOHD) in the placement's matrix.
static bool DescribeMapObjDef(const CMapObjDef* def, int32_t mapId, SelectionEntry& entry) {
    if (!def || !def->mapObj) {
        return false;
    }

    entry.kind = WOWEDITSELECT_WMO;
    entry.mapId = mapId;
    SStrCopy(entry.name, def->mapObj->wmoName, sizeof(entry.name));
    entry.boxMin = def->mapObj->bbox.b;
    entry.boxMax = def->mapObj->bbox.t;
    entry.transform = def->mat;
    return true;
}

// An M2 hit's owner: a doodad (the model's bounds in the doodad's matrix), or another static entity (its world box).
static bool DescribeEntity(CMapBaseObj* owner, int32_t mapId, SelectionEntry& entry) {
    if (!owner || !(owner->GetType() & (CMapBaseObj::Type_DoodadDef | CMapBaseObj::Type_Entity))) {
        return false;
    }

    CMapStaticEntity* entity = static_cast<CMapStaticEntity*>(owner);
    CM2Model* model = entity->model;
    const M2Data* data = model && model->m_shared ? model->m_shared->m_data : nullptr;

    entry.kind = WOWEDITSELECT_M2;
    entry.mapId = mapId;
    SStrCopy(entry.name, model && model->m_shared ? model->m_shared->m_fileName : "?", sizeof(entry.name));

    if ((owner->GetType() & CMapBaseObj::Type_DoodadDef) && data) {
        const CMapDoodadDef* doodad = static_cast<CMapDoodadDef*>(entity);
        entry.boxMin = data->bounds.m_extent.b;
        entry.boxMax = data->bounds.m_extent.t;
        entry.transform = doodad->mat;
    } else {
        entry.boxMin = entity->bbox.b;
        entry.boxMax = entity->bbox.t;
        entry.transform = C44Matrix();
    }

    return true;
}

// The same object: same kind, file and placement (the copies hold no pointer to compare).
static bool SameObject(const SelectionEntry& a, const SelectionEntry& b) {
    return a.kind == b.kind && a.mapId == b.mapId && !SStrCmpI(a.name, b.name, sizeof(a.name)) && !memcmp(&a.transform, &b.transform, sizeof(a.transform));
}

// CMap::Intersect's passes, keeping the object that was hit. The terrain pass only reports hits nearer than the
// object's, so terrain in front of it wins; it also tests the doodads of the chunks it crosses.
static bool PickObject(const PendingSelect& pick, const C3Vector& cameraPosition, int32_t mapId, SelectionEntry& entry) {
    const uint32_t kinds = WowEditGetSelectKinds();

    if (!(kinds & WOWEDITSELECT_MAP_OBJECTS)) {
        return false;
    }

    const uint32_t m2Flags = (kinds & WOWEDITSELECT_M2) ? WORLD_QUERY_M2_RENDER : 0;
    const uint32_t objectFlags = m2Flags | ((kinds & WOWEDITSELECT_WMO) ? WORLD_QUERY_WMO_RENDER : 0);

    C3Vector start;
    C3Vector end;
    CameraGetLineSegment(pick.x, pick.y, &start, &end);
    start += cameraPosition;
    end += cameraPosition;

    CMap::s_queryTag++;
    float distance = 1.0f;
    CMapBaseObj* hitEntity = nullptr;
    CMapObjDef* hitMapObjDef = nullptr;

    World::s_m2Scene->m_lastHit.m_model = nullptr;
    CMapObj* mapObj = nullptr;
    CMapObjDef* mapObjDef = nullptr;
    CMapObjDefGroup* mapObjDefGroup = nullptr;

    if (CMap::VectorIntersect(&start, &end, objectFlags, MAPOBJ_FLAG_NO_HITTEST, &distance, nullptr, &mapObj, &mapObjDef, &mapObjDefGroup)) {
        if (World::s_m2Scene->m_lastHit.m_model) {
            hitEntity = static_cast<CMapBaseObj*>(World::s_m2Scene->m_lastHitOwner);
        } else {
            hitMapObjDef = mapObjDef;
        }
    }

    World::s_m2Scene->m_lastHit.m_model = nullptr;

    if (CMap::VectorIntersectTerrain(&start, &end, &distance, m2Flags | WORLD_QUERY_TERRAIN, nullptr)) {
        // Something nearer: a doodad on the terrain's chunks, or the terrain itself.
        hitMapObjDef = nullptr;
        hitEntity = World::s_m2Scene->m_lastHit.m_model ? static_cast<CMapBaseObj*>(World::s_m2Scene->m_lastHitOwner) : nullptr;
    }

    return hitEntity ? DescribeEntity(hitEntity, mapId, entry) : DescribeMapObjDef(hitMapObjDef, mapId, entry);
}

// A plain click replaces the selection with what it hits (nothing on terrain or sky); an additive one toggles what
// it hits in and out of the selection, and leaves it as it is on terrain or sky.
static void ApplySelect(const PendingSelect& pick, const C3Vector& cameraPosition, int32_t mapId) {
    SelectionEntry entry;
    const bool hit = PickObject(pick, cameraPosition, mapId, entry);

    if (!pick.additive) {
        const bool had = s_selection.Count() != 0;
        s_selection.SetCount(0);

        if (hit) {
            *s_selection.New() = entry;
            ConsolePrintf("WowEdit: selected %s", FileName(entry.name));
        } else if (had) {
            ConsolePrintf("WowEdit: selection cleared");
        }

        return;
    }

    if (!hit) {
        return;
    }

    for (uint32_t i = 0; i < s_selection.Count(); i++) {
        if (SameObject(s_selection.m_data[i], entry)) {
            RemoveEntry(i);
            ConsolePrintf("WowEdit: deselected %s (%u selected)", FileName(entry.name), s_selection.Count());
            return;
        }
    }

    *s_selection.New() = entry;
    ConsolePrintf("WowEdit: added %s (%u selected)", FileName(entry.name), s_selection.Count());
}

void WowEditApplySelect(const C3Vector& cameraPosition, int32_t mapId) {
    for (uint32_t i = 0; i < s_pendingSelects.Count(); i++) {
        ApplySelect(s_pendingSelects.m_data[i], cameraPosition, mapId);
    }

    s_pendingSelects.SetCount(0);
}

// The box, depth tested like the world around it, and the local axes from the base
// (the bottom face's center), each along its placement axis (the matrix rows) only, as long as the box along it plus
// the overhang: z goes up.
static void DrawEntry(const SelectionEntry& entry) {
    GxuDebugDrawBoxLines(entry.boxMin, entry.boxMax, entry.transform, SELECTION_BOX_COLOR, GXUDEBUGSTYLE_SOLID);

    const C3Vector localBase((entry.boxMin.x + entry.boxMax.x) * 0.5f, (entry.boxMin.y + entry.boxMax.y) * 0.5f, entry.boxMin.z);
    const C3Vector base = localBase * entry.transform;
    const C44Matrix& m = entry.transform;
    const C3Vector rows[3] = { C3Vector(m.a0, m.a1, m.a2), C3Vector(m.b0, m.b1, m.b2), C3Vector(m.c0, m.c1, m.c2) };
    const float extents[3] = { entry.boxMax.x - entry.boxMin.x, entry.boxMax.y - entry.boxMin.y, entry.boxMax.z - entry.boxMin.z };

    for (uint32_t axis = 0; axis < 3; axis++) {
        const C3Vector& row = rows[axis];
        const float scale = sqrtf(row.x * row.x + row.y * row.y + row.z * row.z);

        if (scale <= 0.0f) {
            continue;
        }

        const float length = extents[axis] * scale + SELECTION_AXIS_OVERHANG;
        const C3Vector tip(base.x + row.x / scale * length, base.y + row.y / scale * length, base.z + row.z / scale * length);
        GxuDebugDrawLine(base, tip, SELECTION_AXIS_COLORS[axis], GXUDEBUGSTYLE_SOLID);
    }
}

void WowEditDrawSelection(int32_t mapId) {
    for (uint32_t i = 0; i < s_selection.Count(); i++) {
        if (s_selection.m_data[i].mapId == mapId) {
            DrawEntry(s_selection.m_data[i]);
        }
    }
}

#endif
