#ifndef WOW_TOOLS_MAKEPATHING_PATHOBJECTDEF_H
#define WOW_TOOLS_MAKEPATHING_PATHOBJECTDEF_H

// An object of a tile, as the client's CMapObjDef and CMapDoodadDef: a model, and where it stands in the frame of the
// PM4 files (WoW/Common/PathingDefs.h).

#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "PathResources.h"

struct SMDoodadDef;
struct SMMapObjDef;

class CPathObjectDef {
    public:
    CPathMapObj* m_mapObj = nullptr; // one of the two
    CPathModel* m_model = nullptr;
    uint32_t m_uniqueId = 0;
    bool m_isBuilding = false; // a destructible building in one of its states, each an object of its own
    uint32_t m_state = 0; // SMPathBuildingState::state
    C3Vector m_position;
    C44Matrix m_mat;
    C44Matrix m_invMat;
    CAaBox m_box; // what it draws: a WMO's MODF extents, the box round an M2's placed header box
    CAaBox m_collisionBox; // round the placed collision triangles; b over t without any
    float m_bottom = 0.0f; // where it covers ground: a WMO's box, the box round an M2's placed collision box
    float m_top = 0.0f;

    // resources: they have to outlive it.
    CPathObjectDef(CPathResources& resources, CPathMapObj* mapObj, const SMMapObjDef& def);
    CPathObjectDef(CPathResources& resources, CPathModel* model, const SMDoodadDef& def);
    ~CPathObjectDef();
    CPathObjectDef(const CPathObjectDef&) = delete;
    CPathObjectDef& operator=(const CPathObjectDef&) = delete;

    // Round a box of a model as an ADT's row places it; without the model
    static CAaBox PlaceBox(const CAaBox& box, const SMMapObjDef& def);
    static CAaBox PlaceBox(const CAaBox& box, const SMDoodadDef& def);

    // The same object, on another tile
    bool IsSame(const CPathObjectDef& other) const;

    // A vertex of an M2. isLateHeight: of the first corner of a floor's triangle, and of all corners of the cover's and
    // the sight's, whose height is summed like a WMO's vertex. That one is vertex * m_mat.
    C3Vector PlaceModelVertex(const C3Vector& vertex, bool isLateHeight) const;

    // A point in the model: for sight lines
    C3Vector ToModel(const C3Vector& point) const;
    // The same in another order of the sums: for the rays of the ground's cover
    C3Vector ToModelForCover(const C3Vector& point) const;

    private:
    CPathResources& m_resources;
    C3Vector m_modelOffset; // m_invMat's d as the two functions above have it
    C3Vector m_coverOffset;

    void SetMatrix(const C3Vector& pos, const C3Vector& rot, float scale);
    CAaBox PlaceModelBox(const CAaBox& box) const;
};

#endif
