#include "WowEdit/Source/App/WowEditSpawns.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <algorithm>
#include <cmath>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Quaternion.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/LockRec.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldView.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"
#include "WowEdit/Source/App/WowEditModels.h"
#include "WowEdit/Source/App/WowEditPick.h"
#include "WowEdit/Source/App/WowEditSelection.h"
#include "WowEdit/Source/WowEditDraw.h"

// See WowEditSpawns.h.

// ---- State

enum SPAWNMODEL : uint8_t {
    SPAWNMODEL_NONE = 0, // not made (out of range, or models off)
    SPAWNMODEL_MADE = 1,
    SPAWNMODEL_FAILED = 2, // nothing to show: not tried again until the points are given again
};

struct SpawnPoint {
    C3Vector position;
    float facing;
    C4Quaternion rotation;
    bool rotated; // a game object turned by its quaternion
    float scale;
    int32_t displayId;
    uint32_t guid;
    WOWEDITSPAWNKIND kind;
    uint8_t flags;
    bool selected;
    uint8_t modelState; // SPAWNMODEL
    uint32_t name; // offset in s_names
    WowEditModel model;
    float modelScale; // the display's
    bool modelShown; // the model drawn this frame (made, loaded, and within its fade distance), else the marker
    bool groundKnown; // the ground's normal under the point looked for (the disc at a near creature's feet)
    C3Vector groundNormal;
};

static int32_t s_spawnMapId = -1;
static int32_t s_viewMapId = -1; // the map the world view last drew
static TSGrowableArray<SpawnPoint> s_points;
static TSGrowableArray<uint32_t> s_byKey; // the points' indices by kind, then GUID
static TSGrowableArray<char> s_names;
static TSGrowableArray<C3Vector> s_pathPoints;
static TSGrowableArray<uint32_t> s_pathCounts;
static bool s_showModels = true;
static uint32_t s_selectionSerial;

static const CImVector SPAWN_COLOR_GAMEOBJECT(0x20, 0xC0, 0xFF, 0x90); // B G R A: translucent gold
static const CImVector SPAWN_COLOR_SELECTED(0xFF, 0xFF, 0xFF, 0xC0);
static const float SPAWN_PATH_LIFT = 0.5f;
static const float SPAWN_MARKER_RADIUS = 0.6f;
static const float SPAWN_SELECTED_MARKER_SCALE = 1.5f;
// A far model's marker: this much of the model's size, from the plain marker's radius up to this.
static const float SPAWN_MARKER_SIZE_RATIO = 0.25f;
static const float SPAWN_MARKER_MAX_RADIUS = 5.0f;
// The selected spawn's ring: around the model's feet up close, and this many yards wide per yard away beyond, so it
// stays as easy to see far off.
static const float SPAWN_RING_PER_DISTANCE = 0.035f;
static const float SPAWN_FOOT_MIN_RADIUS = 0.4f;
static const float SPAWN_FOOT_MAX_RADIUS = 4.0f;
// The disc at the feet of creatures this near.
static const float SPAWN_DISC_RANGE = 50.0f;
// A dot between the feet, a fifth of a yard across.
static const float SPAWN_DISC_RADIUS = 0.1f;
// A selected creature's axes, from its base out to its ring (x along the facing is the ring's facing line), drawn
// over everything: y green, z blue (B, G, R, A), as the selection's.
static const CImVector SPAWN_AXIS_Y_COLOR(0x30, 0xFF, 0x30, 0xE0);
static const CImVector SPAWN_AXIS_Z_COLOR(0xFF, 0x60, 0x30, 0xE0);
// A model is let go this far past the draw range, so one at the edge is not made again and again.
static const float SPAWN_MODEL_KEEP_RANGE = WOWEDIT_SPAWN_DRAW_RANGE + 50.0f;
// Models made a frame at most: a city's thousand come in over a second or so, not in one long frame.
static const uint32_t SPAWN_MODELS_PER_FRAME = 24;
// A unit quaternion's squared length, give or take.
static const float SPAWN_UNIT_TOLERANCE = 0.001f;

static bool KeyLess(uint32_t a, uint32_t b) {
    const SpawnPoint& l = s_points[a];
    const SpawnPoint& r = s_points[b];
    return l.kind != r.kind ? l.kind < r.kind : l.guid < r.guid;
}

static int32_t FindPoint(WOWEDITSPAWNKIND kind, uint32_t guid) {
    uint32_t low = 0;
    uint32_t high = s_byKey.Count();

    while (low < high) {
        const uint32_t middle = (low + high) / 2;
        const SpawnPoint& point = s_points[s_byKey[middle]];

        if (point.kind < kind || (point.kind == kind && point.guid < guid)) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    if (low < s_byKey.Count()) {
        const SpawnPoint& point = s_points[s_byKey[low]];

        if (point.kind == kind && point.guid == guid) {
            return static_cast<int32_t>(s_byKey[low]);
        }
    }

    return -1;
}

static void ReleaseModel(SpawnPoint& point) {
    WowEditReleaseModel(point.model);
    point.modelShown = false;

    if (point.modelState == SPAWNMODEL_MADE) {
        point.modelState = SPAWNMODEL_NONE;
    }
}

static void ReleaseModels() {
    for (uint32_t i = 0; i < s_points.Count(); i++) {
        ReleaseModel(s_points[i]);
    }
}

// The model is drawn in place of the marker once it has loaded.
static bool HasModel(const SpawnPoint& point) {
    return point.model.model && (point.model.model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED);
}

// The loaded model's box: its stand animation's (the pose the spawns are shown in), which is close around it, rather
// than the model's own, which covers every animation (a dwarf's reaches yards under its feet). The model's when it has
// no stand.
static const CAaBox& ModelBox(const SpawnPoint& point) {
    const M2Data* data = point.model.model->m_shared->m_data;

    for (uint32_t i = 0; i < data->sequences.count; i++) {
        const M2Sequence& sequence = data->sequences[i];
        const CAaBox& box = sequence.bounds.m_extent;

        if (sequence.id == ANIM_STAND && box.t.x > box.b.x && box.t.y > box.b.y && box.t.z > box.b.z) {
            return box;
        }
    }

    return data->bounds.m_extent;
}

// The model's largest extent in yards, as placed; 0 before it has loaded.
static float ModelSize(const SpawnPoint& point) {
    if (!HasModel(point)) {
        return 0.0f;
    }

    const CAaBox& box = ModelBox(point);
    const float size = std::max(box.t.x - box.b.x, std::max(box.t.y - box.b.y, box.t.z - box.b.z));
    return size * point.scale * point.modelScale;
}

// How far the model is drawn before its marker takes over: the distance the world fades a doodad of its size out at
// (CMapDoodadDef's fade level, CWorldScene's fade distances, which the view's render distance scales).
static float ModelFadeDistance(float size) {
    uint32_t fadeLevel;

    for (fadeLevel = 0; fadeLevel < 4; fadeLevel++) {
        if (size <= CWorldView::s_fadeSize[fadeLevel]) {
            break;
        }
    }

    // The smallest level unscaled, as the game keeps it (CWorldScene::ScaleFadeDist): small models are their larger
    // markers soon, so they are easy to see and pick from afar.
    return fadeLevel == 0 ? CWorldScene::s_fadeDistDefault[0] : CWorldScene::s_fadeDist[fadeLevel];
}

// The marker grows with the model, so a far giant is not a speck.
static float MarkerRadius(const SpawnPoint& point) {
    return std::min(std::max(SPAWN_MARKER_RADIUS, ModelSize(point) * SPAWN_MARKER_SIZE_RATIO), SPAWN_MARKER_MAX_RADIUS);
}

// Half the model's width (x, y) as placed: the disc at its feet, the ring up close; the marker's radius without one.
static float FootRadius(const SpawnPoint& point) {
    if (!HasModel(point)) {
        return SPAWN_MARKER_RADIUS;
    }

    const CAaBox& box = ModelBox(point);
    const float width = std::max(box.t.x - box.b.x, box.t.y - box.b.y) * 0.5f * point.scale * point.modelScale;
    return std::min(std::max(width, SPAWN_FOOT_MIN_RADIUS), SPAWN_FOOT_MAX_RADIUS);
}

// The model's placement: as CGGameObject_C::UpdateWorldObject builds a game object's, a unit's turned by its facing.
static C44Matrix ModelTransform(const SpawnPoint& point) {
    C44Matrix matrix;
    matrix.Identity();
    matrix.Translate(point.position);

    if (point.rotated) {
        matrix.Rotate(point.rotation);
    } else {
        matrix.RotateAroundZ(point.facing);
    }

    matrix.Scale(point.scale * point.modelScale);
    return matrix;
}

static WOWEDITSELECTKIND SelectKind(WOWEDITSPAWNKIND kind) {
    return kind == WOWEDITSPAWN_GAMEOBJECT ? WOWEDITSELECT_GAMEOBJECT : WOWEDITSELECT_CREATURE;
}

static void ForgetSelection() {
    WowEditDeselectKinds(WOWEDITSELECT_SPAWNS);
    // Marked again on the next draw.
    s_selectionSerial = WowEditGetSelectionSerial() - 1;
}

// ---- Selection

// The model's bounds in its placement, or the marker's box.
static void DescribeSpawn(uint32_t index, WowEditSelectEntry& entry) {
    const SpawnPoint& point = s_points[index];
    entry.kind = SelectKind(point.kind);
    entry.mapId = s_spawnMapId;
    entry.id = point.guid;
    entry.parentKey = 0;
    SStrCopy(entry.name, &s_names[point.name], sizeof(entry.name));

    if (HasModel(point)) {
        entry.boxMin = ModelBox(point).b;
        entry.boxMax = ModelBox(point).t;
        entry.transform = ModelTransform(point);
        return;
    }

    const float radius = SPAWN_MARKER_RADIUS * SPAWN_SELECTED_MARKER_SCALE;
    entry.boxMin = C3Vector(-radius, -radius, -radius);
    entry.boxMax = C3Vector(radius, radius, radius);
    entry.transform.Identity();
    entry.transform.Translate(point.position);
    entry.transform.RotateAroundZ(point.facing);
}

// Where the ray enters the sphere, as a fraction of the ray; < 0 when it misses.
static float IntersectSphere(const C3Vector& start, const C3Vector& ray, const C3Vector& center, float radius) {
    const C3Vector offset = start - center;
    const float a = ray.x * ray.x + ray.y * ray.y + ray.z * ray.z;
    const float b = 2.0f * (ray.x * offset.x + ray.y * offset.y + ray.z * offset.z);
    const float c = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z - radius * radius;
    const float discriminant = b * b - 4.0f * a * c;

    if (a <= 0.0f || discriminant < 0.0f) {
        return -1.0f;
    }

    const float t = (-b - sqrtf(discriminant)) / (2.0f * a);
    // From inside the sphere, at the camera.
    return t < 0.0f && c <= 0.0f ? 0.0f : t;
}

static bool IsPickable(const SpawnPoint& point, uint32_t kinds, const C3Vector& camera) {
    if (!(point.flags & WOWEDITSPAWN_SHOWN) || !(kinds & SelectKind(point.kind))) {
        return false;
    }

    const C3Vector offset = point.position - camera;
    const float range = WOWEDIT_SPAWN_DRAW_RANGE;
    return offset.x * offset.x + offset.y * offset.y + offset.z * offset.z <= range * range;
}

// The shown spawns near the camera: the drawn models by their triangles first, then the markers of the others.
static bool PickSpawn(const C3Vector& start, const C3Vector& end, uint32_t kinds, float* distance, WowEditSelectEntry& entry) {
    if (s_viewMapId != s_spawnMapId || !s_points.Count()) {
        return false;
    }

    int32_t best = -1;
    WowEditBeginModelPick();

    for (uint32_t i = 0; i < s_points.Count(); i++) {
        const SpawnPoint& point = s_points[i];

        if (point.modelShown && IsPickable(point, kinds, start)) {
            WowEditAddModelPick(point.model.model, reinterpret_cast<void*>(static_cast<uintptr_t>(i) + 1));
        }
    }

    if (void* owner = WowEditEndModelPick(start, end, distance)) {
        best = static_cast<int32_t>(reinterpret_cast<uintptr_t>(owner) - 1);
    }

    const C3Vector ray = end - start;

    for (uint32_t i = 0; i < s_points.Count(); i++) {
        const SpawnPoint& point = s_points[i];

        if (point.modelShown || !IsPickable(point, kinds, start)) {
            continue;
        }

        const float t = IntersectSphere(start, ray, point.position, MarkerRadius(point));

        if (t >= 0.0f && t < *distance) {
            *distance = t;
            best = static_cast<int32_t>(i);
        }
    }

    if (best < 0) {
        return false;
    }

    DescribeSpawn(static_cast<uint32_t>(best), entry);
    return true;
}

static bool RefreshSpawn(WowEditSelectEntry& entry) {
    if (entry.mapId != s_spawnMapId) {
        return false;
    }

    const int32_t index = FindPoint(entry.kind == WOWEDITSELECT_GAMEOBJECT ? WOWEDITSPAWN_GAMEOBJECT : WOWEDITSPAWN_CREATURE, entry.id);

    if (index < 0) {
        return false;
    }

    DescribeSpawn(static_cast<uint32_t>(index), entry);
    return true;
}

static const WowEditSelectProvider s_spawnProvider = { WOWEDITSELECT_SPAWNS, PickSpawn, RefreshSpawn };

void WowEditSelectSpawns(const uint32_t* indices, uint32_t count) {
    TSGrowableArray<WowEditSelectEntry> entries;

    for (uint32_t i = 0; i < count; i++) {
        if (indices[i] < s_points.Count()) {
            DescribeSpawn(indices[i], *entries.New());
        }
    }

    WowEditSetSelection(entries.Count() ? &entries[0] : nullptr, entries.Count());
}

// The points' selected marks, from the selection when it has changed.
static void MarkSelection() {
    const uint32_t serial = WowEditGetSelectionSerial();

    if (serial == s_selectionSerial) {
        return;
    }

    s_selectionSerial = serial;

    for (uint32_t i = 0; i < s_points.Count(); i++) {
        s_points[i].selected = false;
    }

    for (uint32_t i = 0; i < WowEditGetSelectionCount(); i++) {
        const WowEditSelectEntry* entry = WowEditGetSelection(i);

        if (entry->mapId != s_spawnMapId || !(entry->kind & WOWEDITSELECT_SPAWNS)) {
            continue;
        }

        const int32_t index = FindPoint(entry->kind == WOWEDITSELECT_GAMEOBJECT ? WOWEDITSPAWN_GAMEOBJECT : WOWEDITSPAWN_CREATURE, entry->id);

        if (index >= 0) {
            s_points[index].selected = true;
        }
    }
}

// ---- The points

static void PlacePoint(SpawnPoint& point, float x, float y, float z, float facing) {
    point.position = C3Vector(x, y, z);
    point.facing = facing;
    point.groundKnown = false;
}

void WowEditSetSpawnPoints(int32_t mapId, const WowEditSpawnPoint* points, uint32_t count) {
    WowEditRegisterSelectProvider(&s_spawnProvider);
    ReleaseModels();
    ForgetSelection();

    s_spawnMapId = mapId;
    s_points.SetCount(count);
    s_byKey.SetCount(count);
    s_names.SetCount(0);

    for (uint32_t i = 0; i < count; i++) {
        const WowEditSpawnPoint& given = points[i];
        SpawnPoint& point = s_points[i];
        PlacePoint(point, given.x, given.y, given.z, given.facing);
        point.rotation.x = given.rotation[0];
        point.rotation.y = given.rotation[1];
        point.rotation.z = given.rotation[2];
        point.rotation.w = given.rotation[3];
        const float rotationLength = given.rotation[0] * given.rotation[0] + given.rotation[1] * given.rotation[1]
            + given.rotation[2] * given.rotation[2] + given.rotation[3] * given.rotation[3];
        point.rotated = given.kind == WOWEDITSPAWN_GAMEOBJECT && fabsf(rotationLength - 1.0f) < SPAWN_UNIT_TOLERANCE;
        point.scale = given.scale > 0.0f ? given.scale : 1.0f;
        point.displayId = given.displayId;
        point.guid = given.guid;
        point.kind = given.kind;
        point.flags = given.flags;
        point.selected = false;
        point.modelState = SPAWNMODEL_NONE;
        point.model = WowEditModel();
        point.modelScale = 1.0f;
        point.modelShown = false;
        point.name = s_names.Count();
        s_byKey[i] = i;

        const char* name = given.name ? given.name : "";
        const uint32_t length = static_cast<uint32_t>(strlen(name)) + 1;
        const uint32_t at = s_names.Count();
        s_names.SetCount(at + length);
        memcpy(&s_names[at], name, length);
    }

    if (count) {
        std::sort(&s_byKey[0], &s_byKey[0] + count, KeyLess);
    }
}

void WowEditSetSpawnFlags(uint32_t index, uint8_t flags) {
    if (index < s_points.Count()) {
        s_points[index].flags = flags;
    }
}

void WowEditMoveSpawnPoint(uint32_t index, float x, float y, float z, float facing, const float* rotation) {
    if (index < s_points.Count()) {
        SpawnPoint& point = s_points[index];
        PlacePoint(point, x, y, z, facing);

        if (rotation) {
            point.rotation.x = rotation[0];
            point.rotation.y = rotation[1];
            point.rotation.z = rotation[2];
            point.rotation.w = rotation[3];
        }
    }
}

void WowEditClearSpawnPoints() {
    ReleaseModels();
    ForgetSelection();
    s_spawnMapId = -1;
    s_points.SetCount(0);
    s_byKey.SetCount(0);
    s_names.SetCount(0);
    WowEditClearSpawnPaths();
}

void WowEditSetSpawnModels(bool on) {
    s_showModels = on;

    if (!on) {
        ReleaseModels();
    }
}

bool WowEditGetSpawnModels() {
    return s_showModels;
}

void WowEditReleaseSpawnModels() {
    ReleaseModels();

    // Tried again: the files may be there now (and the ground under them).
    for (uint32_t i = 0; i < s_points.Count(); i++) {
        s_points[i].modelState = SPAWNMODEL_NONE;
        s_points[i].groundKnown = false;
    }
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

// ---- Drawing

static void MakeModel(SpawnPoint& point) {
    float scale = 1.0f;
    const bool made = point.kind == WOWEDITSPAWN_CREATURE ? WowEditCreateCreatureModel(point.displayId, point.model, &scale)
                                                          : WowEditCreateGameObjectModel(point.displayId, point.model);
    point.modelScale = scale;
    point.modelState = made ? SPAWNMODEL_MADE : SPAWNMODEL_FAILED;
}

void WowEditUpdateSpawnModels(const C3Vector& camera, int32_t mapId) {
    s_viewMapId = mapId;

    const float range = WOWEDIT_SPAWN_DRAW_RANGE * WOWEDIT_SPAWN_DRAW_RANGE;
    const float keep = SPAWN_MODEL_KEEP_RANGE * SPAWN_MODEL_KEEP_RANGE;
    const bool onMap = mapId == s_spawnMapId;
    uint32_t budget = SPAWN_MODELS_PER_FRAME;
    MarkSelection();

    for (uint32_t i = 0; i < s_points.Count(); i++) {
        SpawnPoint& point = s_points[i];
        const C3Vector offset = point.position - camera;
        const float distance = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;

        // With the models off, the selected spawns still show theirs.
        if (!(s_showModels || point.selected) || !onMap || !(point.flags & WOWEDITSPAWN_SHOWN) || point.displayId <= 0 || distance > keep) {
            ReleaseModel(point);
            continue;
        }

        point.modelShown = false;

        if (distance > range) {
            continue;
        }

        // The selection's first, not waiting for the budget.
        if (point.modelState == SPAWNMODEL_NONE && (budget || point.selected)) {
            budget -= budget ? 1 : 0;
            MakeModel(point);
        }

        if (!point.model.model) {
            continue;
        }

        // Past its fade distance a model is its marker, but a selected one; one still loading is shown, so it loads
        // and its size is known.
        if (HasModel(point)) {
            const float fade = ModelFadeDistance(ModelSize(point));

            if (!point.selected && distance > fade * fade) {
                continue;
            }

            point.modelShown = true;
        }

        point.model.model->SetWorldTransform(ModelTransform(point));
        WowEditShowModel(point.model);
    }
}

// Over the model's top, or over the marker.
static C3Vector LabelPosition(const SpawnPoint& point) {
    float height = 2.5f;

    if (point.modelShown) {
        height = ModelBox(point).t.z * point.scale * point.modelScale + 0.75f;
    }

    return C3Vector(point.position.x, point.position.y, point.position.z + height);
}

// The ground under a near creature, looked for once (three ground picks) and kept until it moves.
static const C3Vector& GroundNormal(SpawnPoint& point) {
    if (!point.groundKnown) {
        C3Vector ground;
        WowEditGetGround(point.position, &ground, &point.groundNormal);
        point.groundKnown = true;
    }

    return point.groundNormal;
}

void WowEditDrawSpawnPoints(const C3Vector& camera, int32_t mapId) {
    if (mapId != s_spawnMapId) {
        return;
    }

    MarkSelection();
    const float range = WOWEDIT_SPAWN_DRAW_RANGE * WOWEDIT_SPAWN_DRAW_RANGE;
    const float discRange = SPAWN_DISC_RANGE * SPAWN_DISC_RANGE;

    for (uint32_t i = 0; i < s_points.Count(); i++) {
        SpawnPoint& point = s_points[i];

        if (!(point.flags & WOWEDITSPAWN_SHOWN)) {
            continue;
        }

        const float dx = point.position.x - camera.x;
        const float dy = point.position.y - camera.y;
        const float dz = point.position.z - camera.z;
        const float distance = dx * dx + dy * dy + dz * dz;

        if (distance > range) {
            continue;
        }

        const bool model = point.modelShown;

        // At the spawn's own height: the server's position is on the ground already, and probing the ground for
        // hundreds of markers each frame costs more than it shows. The near creatures' discs probe it once each.
        if (point.kind == WOWEDITSPAWN_CREATURE && model && !point.selected && distance <= discRange) {
            WowEditDrawGroundDisc(point.position, GroundNormal(point), SPAWN_DISC_RADIUS, WOWEDIT_COLOR_GROUND_DISC);
        }

        if (point.selected) {
            if (!model) {
                WowEditDrawSpawn(point.position, point.facing, MarkerRadius(point) * SPAWN_SELECTED_MARKER_SCALE,
                    SPAWN_COLOR_SELECTED, WOWEDIT_PLACE_AS_GIVEN);
            }

            const float ring = std::max(FootRadius(point), sqrtf(distance) * SPAWN_RING_PER_DISTANCE);
            WowEditDrawRingOnTop(point.position, point.facing, ring, WOWEDIT_COLOR_SELECTION_RING, WOWEDIT_COLOR_FACING);

            if (point.kind == WOWEDITSPAWN_CREATURE) {
                const C3Vector& base = point.position;
                const C3Vector side(base.x - sinf(point.facing) * ring, base.y + cosf(point.facing) * ring, base.z);
                GxuDebugDrawLine(base, side, SPAWN_AXIS_Y_COLOR, GXUDEBUGSTYLE_SOLID_NODEPTH);
                GxuDebugDrawLine(base, C3Vector(base.x, base.y, base.z + ring), SPAWN_AXIS_Z_COLOR, GXUDEBUGSTYLE_SOLID_NODEPTH);
            }
            GxuDebugDrawText3D(&s_names[point.name], LabelPosition(point), SPAWN_COLOR_SELECTED);
        } else if (!model) {
            const CImVector& color = point.kind == WOWEDITSPAWN_GAMEOBJECT ? SPAWN_COLOR_GAMEOBJECT : WOWEDIT_COLOR_SPAWN;
            WowEditDrawSpawn(point.position, point.facing, MarkerRadius(point), color, WOWEDIT_PLACE_AS_GIVEN);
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

// A spawn moved with others keeps its height over theirs: its ground is looked for from this far over that height
// (a step up), down to this far under it (a slope down).
static const float GROUND_ABOVE = 5.0f;
static const float GROUND_BELOW = 50.0f;

bool WowEditGetGroundNear(float x, float y, float z, float* ground) {
    return WowEditGetGroundBetween(x, y, z + GROUND_ABOVE, z - GROUND_BELOW, ground);
}

bool WowEditGetGroundBetween(float x, float y, float top, float bottom, float* ground) {
    C3Vector point;

    if (!WowEditPickGround(C3Vector(x, y, top), C3Vector(x, y, bottom), point)) {
        return false;
    }

    *ground = point.z;
    return true;
}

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
