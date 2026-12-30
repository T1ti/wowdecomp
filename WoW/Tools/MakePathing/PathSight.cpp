#include "PathSight.h"
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "PathFloor.h"
#include "PathMapObj.h"
#include "PathModel.h"
#include "PathObjectDef.h"
#include "PathPolygon.h"
#include "PathingRules.h"

static const float SIGHT_SQUARE_SIZE = 16.0f;
// Too small to matter: the links of a WMO's own floors
static const float SIGHT_NO_TOLERANCE = 1e-9f;

static bool IsHit(const C3Ray& ray, const C3Vector* vertices, const uint16_t* indices, float tolerance) {
    float t;
    return NTempest::Intersect(ray, vertices, indices, &t, nullptr, tolerance) && t >= 0.0f && t <= 1.0f;
}

bool CPathSight::IsMapObjBlocking(const CPathMapObj* mapObj, const C3Vector& start, const C3Vector& end, float tolerance, bool useGroupBoxes) {
    C3Segment segment;
    segment.start = start;
    segment.end = end;
    C3Ray ray = C3Ray::FromStartEnd(start, end, false);

    for (uint32_t i = 0; i < mapObj->m_groups.m_count; i++) {
        const CPathMapObjGroup& group = mapObj->m_groups.m_data[i];
        CAaBox box = group.m_box;

        if (!useGroupBoxes) {
            // For speed alone: no triangle blocks a line further away from it.
            box = group.m_vertexBox;
            box.Expand(0.1f);
        }

        if (!IsSegmentInBox(segment, box)) {
            continue;
        }

        group.QueryFaces(segment, this->m_faces);

        for (uint32_t j = 0; j < this->m_faces.m_count; j++) {
            if (IsHit(ray, group.m_vertices.m_data, &group.m_indices.m_data[this->m_faces.m_data[j] * 3], tolerance)) {
                return true;
            }
        }
    }

    return false;
}

bool CPathMapObjSight::IsBlocked(const C3Vector& start, const C3Vector& end) {
    return this->IsMapObjBlocking(this->m_mapObj, start, end, SIGHT_NO_TOLERANCE, false);
}

void CPathTileSight::AddObjects(const TSGrowableArray<CPathObjectDef*>& objects) {
    for (uint32_t i = 0; i < objects.m_count; i++) {
        const CPathObjectDef* objectDef = objects.m_data[i];

        if (objectDef->m_collisionBox.b.x <= objectDef->m_collisionBox.t.x) {
            NewElement(this->m_entries)->objectDef = objectDef;
        }
    }
}

int32_t CPathTileSight::GetColumn(float x) const {
    int32_t column = static_cast<int32_t>(floor((x - this->m_corner.x) / SIGHT_SQUARE_SIZE));
    return column < 0 ? 0 : column < this->m_columns ? column : this->m_columns - 1;
}

int32_t CPathTileSight::GetRow(float y) const {
    int32_t row = static_cast<int32_t>(floor((y - this->m_corner.y) / SIGHT_SQUARE_SIZE));
    return row < 0 ? 0 : row < this->m_rows ? row : this->m_rows - 1;
}

void CPathTileSight::Build() {
    // Those of the tile itself come first, then the neighbors': two that are one follow each other in the end.
    if (!this->m_entries.Count()) {
        return;
    }

    struct COMPARE {
        static int32_t UniqueIds(const void* a, const void* b) {
            const CPathObjectDef* left = static_cast<const ENTRY*>(a)->objectDef;
            const CPathObjectDef* right = static_cast<const ENTRY*>(b)->objectDef;

            if (left->m_uniqueId != right->m_uniqueId) {
                return left->m_uniqueId < right->m_uniqueId ? -1 : 1;
            }

            return left->m_state < right->m_state ? -1 : left->m_state > right->m_state;
        }
    };

    qsort(this->m_entries.Ptr(), this->m_entries.Count(), sizeof(ENTRY), COMPARE::UniqueIds);
    uint32_t left = 1;

    for (uint32_t i = 1; i < this->m_entries.Count(); i++) {
        if (!this->m_entries[i].objectDef->IsSame(*this->m_entries[left - 1].objectDef)) {
            this->m_entries[left++] = this->m_entries[i];
        }
    }

    this->m_entries.SetCount(left);
    CAaBox box = this->m_entries[0].objectDef->m_collisionBox;

    for (uint32_t i = 1; i < left; i++) {
        box.b.Minimize(this->m_entries[i].objectDef->m_collisionBox.b);
        box.t.Maximize(this->m_entries[i].objectDef->m_collisionBox.t);
    }

    this->m_corner = box.b;
    this->m_columns = static_cast<int32_t>((box.t.x - box.b.x) / SIGHT_SQUARE_SIZE) + 1;
    this->m_rows = static_cast<int32_t>((box.t.y - box.b.y) / SIGHT_SQUARE_SIZE) + 1;
    this->m_squares.SetCount(this->m_columns * this->m_rows);

    for (uint32_t i = 0; i < left; i++) {
        // A line is stopped a little beside a WMO's faces too.
        ENTRY& entry = this->m_entries[i];
        const CAaBox& collision = entry.objectDef->m_collisionBox;
        entry.firstColumn = this->GetColumn(collision.b.x - 1.0f);
        entry.firstRow = this->GetRow(collision.b.y - 1.0f);
        entry.lastColumn = this->GetColumn(collision.t.x + 1.0f);
        entry.lastRow = this->GetRow(collision.t.y + 1.0f);

        for (int32_t row = entry.firstRow; row <= entry.lastRow; row++) {
            for (int32_t column = entry.firstColumn; column <= entry.lastColumn; column++) {
                *this->m_squares[row * this->m_columns + column].New() = i;
            }
        }
    }
}

void CPathTileSight::SetBuildings(const CPathObjectDef* first, const CPathObjectDef* second) {
    this->m_buildings[0] = first;
    this->m_buildings[1] = second;
}

void CPathTileSight::SetFloors(const CPathFloor* first, const CPathFloor* second) {
    this->SetBuildings(first->GetBuilding(), second->GetBuilding());
}

bool CPathTileSight::IsThere(const CPathObjectDef* objectDef) const {
    return !objectDef->m_isBuilding || (this->m_buildings[0] && objectDef->IsSame(*this->m_buildings[0])) || (this->m_buildings[1] && objectDef->IsSame(*this->m_buildings[1]));
}

// A triangle with a short edge does not block (M2_MIN_SIGHT_EDGE).
static bool HasShortEdge(const C3Vector* vertices, const uint16_t* indices) {
    for (uint32_t i = 0; i < 3; i++) {
        if (GetVertexDistance(vertices[indices[i]], vertices[indices[(i + 1) % 3]]) < M2_MIN_SIGHT_EDGE) {
            return true;
        }
    }

    return false;
}

bool CPathTileSight::IsModelBlocking(const CPathObjectDef* objectDef, const C3Vector& start, const C3Vector& end) const {
    // Seen from above the line has to meet the box of what the M2 draws, whatever the height: a few models collide
    // where they draw nothing.
    C3Segment segment;
    segment.start = start;
    segment.end = end;
    CAaBox drawn = objectDef->m_box;
    drawn.b.z = -FLT_MAX;
    drawn.t.z = FLT_MAX;

    if (!IsSegmentInBox(segment, drawn)) {
        return false;
    }

    const CPathModel* model = objectDef->m_model;
    C3Ray ray = C3Ray::FromStartEnd(objectDef->ToModel(start), objectDef->ToModel(end), false);

    for (uint32_t i = 0; i < model->m_indices.m_count; i += 3) {
        const uint16_t* indices = &model->m_indices.m_data[i];

        if (IsHit(ray, model->m_vertices.m_data, indices, M2_RAY_TOLERANCE) && !HasShortEdge(model->m_vertices.m_data, indices)) {
            return true;
        }
    }

    return false;
}

bool CPathTileSight::IsBlocked(const C3Vector& start, const C3Vector& end) {
    if (!this->m_entries.Count()) {
        return false;
    }

    CAaBox line(C3Vector::Min(start, end), C3Vector::Max(start, end));
    line.Expand(1.0f);
    int32_t firstColumn = this->GetColumn(line.b.x);
    int32_t firstRow = this->GetRow(line.b.y);
    int32_t lastColumn = this->GetColumn(line.t.x);
    int32_t lastRow = this->GetRow(line.t.y);

    for (int32_t row = firstRow; row <= lastRow; row++) {
        for (int32_t column = firstColumn; column <= lastColumn; column++) {
            const TSGrowableArray<uint32_t>& square = this->m_squares[row * this->m_columns + column];

            for (uint32_t i = 0; i < square.m_count; i++) {
                const ENTRY& entry = this->m_entries[square.m_data[i]];
                const CPathObjectDef* objectDef = entry.objectDef;

                // Of the squares that it shares with the line only the first one asks it.
                if (column != (entry.firstColumn > firstColumn ? entry.firstColumn : firstColumn) || row != (entry.firstRow > firstRow ? entry.firstRow : firstRow)
                    || !objectDef->m_collisionBox.Intersects(line) || !this->IsThere(objectDef)) {
                    continue;
                }

                if (objectDef->m_mapObj ? this->IsMapObjBlocking(objectDef->m_mapObj, objectDef->ToModel(start), objectDef->ToModel(end), WMO_RAY_TOLERANCE, true)
                                        : this->IsModelBlocking(objectDef, start, end)) {
                    return true;
                }
            }
        }
    }

    return false;
}
