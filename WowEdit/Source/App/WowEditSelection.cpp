#include "WowEdit/Source/App/WowEditSelection.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cmath>
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WowEdit/Source/App/WowEditLocationInfo.h"
#include "WowEdit/Source/App/WowEditPick.h"

// See WowEditSelection.h.

static const CImVector SELECTION_BOX_COLOR(0xFF, 0xFF, 0xFF, 0xFF); // white
// The local axes, translucent (B, G, R, A): x red, y green, z blue, from the base, each this much longer than the box
// along it.
static const CImVector SELECTION_AXIS_COLORS[3] = {
    CImVector(0x30, 0x30, 0xFF, 0xA0),
    CImVector(0x30, 0xFF, 0x30, 0xA0),
    CImVector(0xFF, 0x60, 0x30, 0xA0),
};
static const float SELECTION_AXIS_OVERHANG = 5.0f; // yards, over the box's length
static const uint32_t MAX_PROVIDERS = 8;

struct PendingSelect {
    float x;
    float y;
    bool additive;
};

static TSGrowableArray<WowEditSelectEntry> s_selection;
static TSGrowableArray<PendingSelect> s_pendingSelects;
static TSGrowableArray<C3Vector> s_groundClicks;
static bool s_groundClicksOn;
static const WowEditSelectProvider* s_providers[MAX_PROVIDERS];
static uint32_t s_providerCount;
static bool s_builtInRegistered;
static uint32_t s_serial;
static bool s_cursorMode;
static uint32_t s_toolSelectKinds;

// ---- The map objects' provider

// A WMO placement: the WMO's own box (MOHD) in the placement's matrix, keyed by its MODF unique ID.
static void DescribeMapObjDef(const CMapObjDef& def, WowEditSelectEntry& entry) {
    entry.kind = WOWEDITSELECT_WMO;
    entry.id = def.m_hashval;
    entry.parentKey = 0;
    SStrCopy(entry.name, def.mapObj->wmoName, sizeof(entry.name));
    entry.boxMin = def.mapObj->bbox.b;
    entry.boxMax = def.mapObj->bbox.t;
    entry.transform = def.mat;
}

// An M2 doodad: the model's bounds in the doodad's matrix, keyed as the client's doodadDefHash keys it (an ADT's by its
// MDDF unique ID, a WMO's by its index and its WMO's MODF unique ID plus one).
static bool DescribeDoodadDef(const CMapDoodadDef& doodad, WowEditSelectEntry& entry) {
    const CM2Model* model = doodad.model;

    if (!model || !model->m_shared || !model->m_shared->m_data) {
        return false;
    }

    entry.kind = WOWEDITSELECT_M2;
    entry.id = doodad.m_hashval;
    entry.parentKey = doodad.m_key.m_key;
    SStrCopy(entry.name, model->m_shared->m_fileName, sizeof(entry.name));
    entry.boxMin = model->m_shared->m_data->bounds.m_extent.b;
    entry.boxMax = model->m_shared->m_data->bounds.m_extent.t;
    entry.transform = doodad.mat;
    return true;
}

static bool PickMapObject(const C3Vector& start, const C3Vector& end, uint32_t kinds, float* distance, WowEditSelectEntry& entry) {
    WowEditMapObjectHit hit;

    if (!WowEditPickMapObject(start, end, (kinds & WOWEDITSELECT_WMO) != 0, (kinds & WOWEDITSELECT_M2) != 0, distance, hit)) {
        return false;
    }

    if (hit.doodad) {
        return DescribeDoodadDef(*static_cast<CMapDoodadDef*>(hit.doodad), entry);
    }

    if (!hit.mapObjDef->mapObj) {
        return false;
    }

    DescribeMapObjDef(*hit.mapObjDef, entry);
    return true;
}

// The loaded object with the entry's ID, if it is still the same file.
static bool RefreshMapObject(WowEditSelectEntry& entry) {
    WowEditSelectEntry live;

    if (entry.kind == WOWEDITSELECT_WMO) {
        const CMapObjDef* def = CMap::mapObjDefHash.Ptr(entry.id, CMap::s_mapObjDefHashKey);

        if (!def || !def->mapObj) {
            return false;
        }

        DescribeMapObjDef(*def, live);
    } else {
        const CMapDoodadDef* doodad = CMap::ToolFindDoodadDef(entry.id, entry.parentKey);

        if (!doodad || !DescribeDoodadDef(*doodad, live)) {
            return false;
        }
    }

    if (SStrCmpI(live.name, entry.name, sizeof(entry.name))) {
        return false;
    }

    live.mapId = entry.mapId;
    entry = live;
    return true;
}

static const WowEditSelectProvider s_mapObjectProvider = { WOWEDITSELECT_MAP_OBJECTS, PickMapObject, RefreshMapObject };

// ---- Providers and modes

static void RegisterBuiltInProviders();

void WowEditRegisterSelectProvider(const WowEditSelectProvider* provider) {
    RegisterBuiltInProviders();
    STORM_ASSERT(s_providerCount < MAX_PROVIDERS);

    for (uint32_t i = 0; i < s_providerCount; i++) {
        if (s_providers[i] == provider) {
            return;
        }
    }

    s_providers[s_providerCount++] = provider;
}

static void RegisterBuiltInProviders() {
    if (!s_builtInRegistered) {
        s_builtInRegistered = true;
        WowEditRegisterSelectProvider(&s_mapObjectProvider);
    }
}

static const WowEditSelectProvider* ProviderFor(WOWEDITSELECTKIND kind) {
    for (uint32_t i = 0; i < s_providerCount; i++) {
        if (s_providers[i]->kinds & kind) {
            return s_providers[i];
        }
    }

    return nullptr;
}

uint32_t WowEditGetSelectKinds() {
    return (s_cursorMode ? WOWEDITSELECT_MAP_OBJECTS : 0) | s_toolSelectKinds;
}

static void RemoveEntry(uint32_t index) {
    for (uint32_t i = index + 1; i < s_selection.Count(); i++) {
        s_selection.m_data[i - 1] = s_selection.m_data[i];
    }

    s_selection.SetCount(s_selection.Count() - 1);
    s_serial++;
}

void WowEditDeselectKinds(uint32_t kinds) {
    for (uint32_t i = s_selection.Count(); i-- > 0;) {
        if (kinds & s_selection.m_data[i].kind) {
            RemoveEntry(i);
        }
    }
}

// The entries of kinds no longer selectable go.
static void DropUnselectable() {
    WowEditDeselectKinds(~WowEditGetSelectKinds());
}

void WowEditSetCursorMode(bool on) {
    s_cursorMode = on;
    DropUnselectable();

    if (!on) {
        WowEditLocationInfoClear();
    }
}

bool WowEditGetCursorMode() {
    return s_cursorMode;
}

void WowEditSetToolSelectKinds(uint32_t kinds) {
    s_toolSelectKinds = kinds;
    DropUnselectable();
}

void WowEditSetGroundClicks(bool on) {
    s_groundClicksOn = on;

    if (!on) {
        s_groundClicks.SetCount(0);
    }
}

bool WowEditTakeGroundClick(float* point) {
    if (!s_groundClicks.Count()) {
        return false;
    }

    const C3Vector& click = s_groundClicks[0];
    point[0] = click.x;
    point[1] = click.y;
    point[2] = click.z;

    for (uint32_t i = 1; i < s_groundClicks.Count(); i++) {
        s_groundClicks[i - 1] = s_groundClicks[i];
    }

    s_groundClicks.SetCount(s_groundClicks.Count() - 1);
    return true;
}

// ---- The drag

static const float DRAG_TURN_STEP = 0.2617994f; // 15 degrees
static const float DRAG_TURN_FINE_STEP = 0.017453292f; // 1 degree

static bool s_dragOn;
static WowEditDrag s_drag;
static float s_dragX;
static float s_dragY;

void WowEditSetDragOn(bool on) {
    s_dragOn = on;

    if (!on && s_drag.active && !s_drag.released) {
        WowEditCancelDrag();
    }
}

bool WowEditGetDragOn() {
    return s_dragOn;
}

void WowEditBeginDrag(float x, float y) {
    if (!s_dragOn || (s_drag.active && !s_drag.released && !s_drag.cancelled)) {
        return;
    }

    s_drag = WowEditDrag();
    s_drag.active = true;
    s_dragX = x;
    s_dragY = y;
}

void WowEditDragCursor(float x, float y) {
    if (WowEditIsDragging() && (x != s_dragX || y != s_dragY)) {
        s_dragX = x;
        s_dragY = y;
        s_drag.moved = true;
    }
}

void WowEditDragWheel(float distance, bool fine) {
    if (WowEditIsDragging() && distance != 0.0f) {
        const float step = fine ? DRAG_TURN_FINE_STEP : DRAG_TURN_STEP;
        s_drag.turn += distance > 0.0f ? step : -step;
    }
}

void WowEditReleaseDrag() {
    if (WowEditIsDragging()) {
        s_drag.released = true;
    }
}

void WowEditCancelDrag() {
    if (WowEditIsDragging()) {
        s_drag.cancelled = true;
    }
}

bool WowEditIsDragging() {
    return s_drag.active && !s_drag.released && !s_drag.cancelled;
}

const WowEditDrag& WowEditGetDrag() {
    return s_drag;
}

void WowEditTakeDrag() {
    s_drag = WowEditDrag();
}

// The ground under the cursor, with the pick ray of this frame's projection.
static void UpdateDrag(const C3Vector& cameraPosition) {
    if (!WowEditIsDragging() || !s_drag.moved) {
        return;
    }

    C3Vector start;
    C3Vector end;
    s_drag.hasGround = WowEditPickRay(s_dragX, s_dragY, cameraPosition, start, end) && WowEditPickGround(start, end, s_drag.ground);
}

// ---- Clicks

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
    if (s_selection.Count()) {
        s_selection.SetCount(0);
        s_serial++;
    }
}

void WowEditSetSelection(const WowEditSelectEntry* entries, uint32_t count) {
    const uint32_t kinds = WowEditGetSelectKinds();
    s_selection.SetCount(0);

    for (uint32_t i = 0; i < count; i++) {
        if (kinds & entries[i].kind) {
            *s_selection.New() = entries[i];
        }
    }

    s_serial++;
}

uint32_t WowEditGetSelectionSerial() {
    return s_serial;
}

uint32_t WowEditGetSelectionCount() {
    return s_selection.Count();
}

const WowEditSelectEntry* WowEditGetSelection(uint32_t index) {
    return index < s_selection.Count() ? &s_selection.m_data[index] : nullptr;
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

// "unique ID 1234" for a map object, "creature 1234" for a spawn (its GUID).
static const char* KeyName(const WowEditSelectEntry& entry) {
    switch (entry.kind) {
        case WOWEDITSELECT_CREATURE:
            return "creature";
        case WOWEDITSELECT_GAMEOBJECT:
            return "gameobject";
        default:
            return "unique ID";
    }
}

static bool SameObject(const WowEditSelectEntry& a, const WowEditSelectEntry& b) {
    return a.kind == b.kind && a.mapId == b.mapId && a.id == b.id && a.parentKey == b.parentKey;
}

// Each provider of a selectable kind is asked for a hit nearer than the nearest so far, starting from the terrain's:
// the nearest wins, and nothing behind the terrain does.
static bool Pick(const C3Vector& start, const C3Vector& end, int32_t mapId, uint32_t kinds, WowEditSelectEntry& entry) {
    float distance = WowEditPickTerrain(start, end);
    bool hit = false;

    for (uint32_t i = 0; i < s_providerCount; i++) {
        const WowEditSelectProvider* provider = s_providers[i];
        WowEditSelectEntry candidate;

        if ((provider->kinds & kinds) && provider->pick(start, end, provider->kinds & kinds, &distance, candidate)) {
            entry = candidate;
            hit = true;
        }
    }

    entry.mapId = mapId;
    return hit;
}

// A plain click replaces the selection with what it hits (nothing on terrain or sky); an additive one toggles what
// it hits in and out of the selection, and leaves it as it is on terrain or sky.
static void ApplySelect(const PendingSelect& pick, const C3Vector& cameraPosition, int32_t mapId) {
    C3Vector start;
    C3Vector end;

    if (!WowEditPickRay(pick.x, pick.y, cameraPosition, start, end)) {
        return;
    }

    if (s_cursorMode) {
        WowEditLocationInfoReport(start, end);
    }

    WowEditSelectEntry entry;

    // A ground click: the tool's kinds select, anything else is ground.
    if (s_groundClicksOn && !pick.additive) {
        if (Pick(start, end, mapId, s_toolSelectKinds, entry)) {
            s_selection.SetCount(0);
            *s_selection.New() = entry;
            s_serial++;
            ConsolePrintf("WowEdit: selected %s (%s %u)", FileName(entry.name), KeyName(entry), entry.id);
            return;
        }

        C3Vector ground;

        if (WowEditPickGround(start, end, ground)) {
            *s_groundClicks.New() = ground;
        }

        return;
    }

    const bool hit = Pick(start, end, mapId, WowEditGetSelectKinds(), entry);

    if (!pick.additive) {
        const bool had = s_selection.Count() != 0;
        s_selection.SetCount(0);

        if (hit) {
            *s_selection.New() = entry;
            s_serial++;
            ConsolePrintf("WowEdit: selected %s (%s %u)", FileName(entry.name), KeyName(entry), entry.id);
        } else if (had) {
            s_serial++;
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
    s_serial++;
    ConsolePrintf("WowEdit: added %s (%u selected)", FileName(entry.name), s_selection.Count());
}

void WowEditApplySelect(const C3Vector& cameraPosition, int32_t mapId) {
    RegisterBuiltInProviders();

    for (uint32_t i = 0; i < s_pendingSelects.Count(); i++) {
        ApplySelect(s_pendingSelects.m_data[i], cameraPosition, mapId);
    }

    s_pendingSelects.SetCount(0);
    UpdateDrag(cameraPosition);
}

// ---- Drawing

// The box, depth tested like the world around it, and the local axes from the base (the bottom face's center), each
// along its placement axis (the matrix rows) only, as long as the box along it plus the overhang: z goes up.
static void DrawEntry(const WowEditSelectEntry& entry) {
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
        WowEditSelectEntry& entry = s_selection.m_data[i];

        if (entry.mapId != mapId) {
            continue;
        }

        if (const WowEditSelectProvider* provider = ProviderFor(entry.kind)) {
            provider->refresh(entry);
        }

        DrawEntry(entry);
    }
}

#endif
