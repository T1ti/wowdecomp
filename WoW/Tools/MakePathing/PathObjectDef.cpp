#include "PathObjectDef.h"
#include <cfloat>
#include <cmath>
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/WorldClient/CMap.h"

static CAaBox MakeEmptyBox() {
    return CAaBox(C3Vector(FLT_MAX, FLT_MAX, FLT_MAX), C3Vector(-FLT_MAX, -FLT_MAX, -FLT_MAX));
}

static void AddPoint(CAaBox& box, const C3Vector& point) {
    box.b.Minimize(point);
    box.t.Maximize(point);
}

// C44Matrix::RotationAroundX and its two companions, but with the cosine and sine in double precision: that is what
// their cosf and sinf are in a 32-bit build, and those of a 64-bit one now and then end one bit away.
static C44Matrix GetRotation(float angle, int32_t axis) {
    int32_t next = (axis + 1) % 3;
    int32_t last = (axis + 2) % 3;
    float c = static_cast<float>(cos(static_cast<double>(angle)));
    float s = static_cast<float>(sin(static_cast<double>(angle)));
    C44Matrix rotation;
    float* cells = &rotation.a0;
    cells[next * 4 + next] = c;
    cells[next * 4 + last] = s;
    cells[last * 4 + next] = -s;
    cells[last * 4 + last] = c;
    return rotation;
}

// The client's order (CMap::CreateMapObjDef, CMap::CreateDoodadDef), without its half turn: the PM4 frame's axes point
// the other way.
static C44Matrix GetPlacement(const C3Vector& pos, const C3Vector& rot, float scale) {
    C44Matrix mat;
    mat.d0 = pos.z;
    mat.d1 = pos.x;
    mat.d2 = pos.y;
    mat = GetRotation(rot.y * DEG_TO_RAD, 2) * mat;
    mat = GetRotation(rot.x * DEG_TO_RAD, 1) * mat;
    mat = GetRotation(rot.z * DEG_TO_RAD, 0) * mat;
    mat.Scale(scale);
    return mat;
}

void CPathObjectDef::SetMatrix(const C3Vector& pos, const C3Vector& rot, float scale) {
    this->m_position = C3Vector(pos.z, pos.x, pos.y);
    this->m_mat = GetPlacement(pos, rot, scale);
    this->m_invMat = this->m_mat.AffineInverse(scale);

    // Not AffineInverse's sums: two more places of the original that put a point into a model.
    const C44Matrix& inverse = this->m_invMat;
    const C3Vector move(-this->m_position.x, -this->m_position.y, -this->m_position.z);
    const C3Vector x(inverse.a0, inverse.b0, inverse.c0);
    const C3Vector y(inverse.a1, inverse.b1, inverse.c1);
    const C3Vector z(inverse.a2, inverse.b2, inverse.c2);
    this->m_modelOffset = C3Vector(DotXZY(x, move), DotXZY(y, move), DotXZY(z, move));
    this->m_coverOffset = C3Vector(DotXYZ(x, move), DotXYZ(y, move), DotXYZ(z, move));
}

CPathObjectDef::CPathObjectDef(CPathResources& resources, CPathMapObj* mapObj, const SMMapObjDef& def) : m_resources(resources) {
    this->m_mapObj = mapObj;
    this->m_uniqueId = def.uniqueId;
    this->SetMatrix(def.pos, def.rot, 1.0f);
    this->m_box = CAaBox(C3Vector(def.extents.b.z, def.extents.b.x, def.extents.b.y), C3Vector(def.extents.t.z, def.extents.t.x, def.extents.t.y));
    this->m_bottom = this->m_box.b.z;
    this->m_top = this->m_box.t.z;
    this->m_collisionBox = MakeEmptyBox();

    for (uint32_t i = 0; i < mapObj->m_groups.Count(); i++) {
        const CPathMapObjGroup& group = mapObj->m_groups[i];

        for (uint32_t face = 0; face < group.m_polys.m_count; face++) {
            for (uint32_t corner = 0; corner < 3 && group.IsCollidable(face); corner++) {
                AddPoint(this->m_collisionBox, group.GetVertex(face, corner) * this->m_mat);
            }
        }
    }
}

// The scale as the bake read it: printed with six decimals and read back, so its placements came as text.
static float GetScale(uint16_t scale) {
    uint64_t millionths = (static_cast<uint64_t>(scale) * 1000000 + 512) / 1024;
    return static_cast<float>(millionths / 1e6);
}

CPathObjectDef::CPathObjectDef(CPathResources& resources, CPathModel* model, const SMDoodadDef& def) : m_resources(resources) {
    this->m_model = model;
    this->m_uniqueId = def.uniqueId;
    this->SetMatrix(def.pos, def.rot, GetScale(def.scale));
    this->m_box = this->PlaceModelBox(model->m_box);
    CAaBox collision = this->PlaceModelBox(model->m_collisionBox);
    this->m_bottom = collision.b.z;
    this->m_top = collision.t.z;
    this->m_collisionBox = MakeEmptyBox();

    for (uint32_t i = 0; i < model->m_indices.Count(); i++) {
        AddPoint(this->m_collisionBox, this->PlaceModelVertex(model->m_vertices[model->m_indices[i]], true));
    }
}

CPathObjectDef::~CPathObjectDef() {
    if (this->m_mapObj) {
        this->m_resources.Release(this->m_mapObj);
    }

    if (this->m_model) {
        this->m_resources.Release(this->m_model);
    }
}

bool CPathObjectDef::IsSame(const CPathObjectDef& other) const {
    return this->m_uniqueId == other.m_uniqueId && this->m_mapObj == other.m_mapObj && this->m_model == other.m_model && this->m_state == other.m_state
        && this->m_mat == other.m_mat;
}

C3Vector CPathObjectDef::PlaceModelVertex(const C3Vector& vertex, bool isLateHeight) const {
    const C44Matrix& mat = this->m_mat;
    float x = mat.a2 * vertex.x;
    float y = mat.b2 * vertex.y;
    float z = mat.c2 * vertex.z;
    return C3Vector(DotXYZ(C3Vector(mat.a0, mat.b0, mat.c0), vertex) + mat.d0, DotXYZ(C3Vector(mat.a1, mat.b1, mat.c1), vertex) + mat.d1,
        (isLateHeight ? y + z + x : x + y + z) + mat.d2);
}

static C3Vector GetCorner(const CAaBox& box, int32_t corner) {
    return C3Vector(corner & 4 ? box.t.x : box.b.x, corner & 2 ? box.t.y : box.b.y, corner & 1 ? box.t.z : box.b.z);
}

// Round the eight corners of a box of the model, as they stand on the tile
CAaBox CPathObjectDef::PlaceModelBox(const CAaBox& box) const {
    CAaBox placed = MakeEmptyBox();

    for (int32_t i = 0; i < 8; i++) {
        AddPoint(placed, this->PlaceModelVertex(GetCorner(box, i), false));
    }

    return placed;
}

static CAaBox PlaceCorners(const CAaBox& box, const C44Matrix& mat) {
    CAaBox placed = MakeEmptyBox();

    for (int32_t i = 0; i < 8; i++) {
        AddPoint(placed, GetCorner(box, i) * mat);
    }

    return placed;
}

CAaBox CPathObjectDef::PlaceBox(const CAaBox& box, const SMMapObjDef& def) {
    return PlaceCorners(box, GetPlacement(def.pos, def.rot, 1.0f));
}

CAaBox CPathObjectDef::PlaceBox(const CAaBox& box, const SMDoodadDef& def) {
    return PlaceCorners(box, GetPlacement(def.pos, def.rot, GetScale(def.scale)));
}

C3Vector CPathObjectDef::ToModel(const C3Vector& point) const {
    const C44Matrix& inverse = this->m_invMat;
    return C3Vector(inverse.b0 * point.y + inverse.c0 * point.z + inverse.a0 * point.x + this->m_modelOffset.x,
        inverse.a1 * point.x + inverse.c1 * point.z + inverse.b1 * point.y + this->m_modelOffset.y,
        inverse.b2 * point.y + inverse.c2 * point.z + inverse.a2 * point.x + this->m_modelOffset.z);
}

C3Vector CPathObjectDef::ToModelForCover(const C3Vector& point) const {
    const C44Matrix& inverse = this->m_invMat;
    return C3Vector(DotXYZ(C3Vector(inverse.a0, inverse.b0, inverse.c0), point) + this->m_coverOffset.x,
        DotXYZ(C3Vector(inverse.a1, inverse.b1, inverse.c1), point) + this->m_coverOffset.y, DotXYZ(C3Vector(inverse.a2, inverse.b2, inverse.c2), point) + this->m_coverOffset.z);
}
