#ifndef WOW_TOOLS_MAKEPATHING_PATHFLOOR_H
#define WOW_TOOLS_MAKEPATHING_PATHFLOOR_H

// A floor of a WMO or of a tile, from its first triangle to its surface in the file (MSUR).

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "PathPolygon.h"
#include "WoW/Common/PathingDefs.h"

class CPathFloor;
class CPathObjectDef;

// A way to another floor (MSLK)
struct PATHFLOORLINK {
    uint8_t flags; // PATHLINK_FLAGS
    uint8_t edge;
    const CPathFloor* target; // of the same model or tile, or of a neighbor tile
    CPathPolygon portal; // empty when the whole edge is shared
};

class CPathFloor : public TSLinkedNode<CPathFloor> {
    public:
    static const uint32_t NO_SURFACE = 0xFFFFFFFF; // m_surface of a floor that goes

    CPathPolygon m_polygon;
    CPathPolygon m_vertices; // once they were merged with those of other floors: what the file has
    CAaBox m_box; // of m_polygon
    C4Plane m_plane; // GetSurfacePlane
    C3Vector m_point; // GetSurfacePoint
    bool m_made = false; // by a merge or a cut
    uint8_t m_flags = 0; // PATHSURFACE_FLAGS
    const CPathObjectDef* m_objectDef = nullptr; // of a tile's floor: the object it comes from, of a joined one the receiver's
    float m_liquidHeight = 0.0f; // with PATHSURFACE_UNDER_LIQUID
    float m_height = 0.0f; // SMPathSurface::height
    uint32_t m_number = 0; // counts up as floors are made (CPathFloorTree)
    uint32_t m_checked = 0; // CPathFloorList::Cut: no floor before this number cuts it
    uint32_t m_tile = PATHLINK_NO_TILE; // SMPathLink::tile
    uint32_t m_surface = 0; // index in the file (CPathFloorList::MakeSurfaces)
    TSGrowableArray<PATHFLOORLINK> m_links;

    bool IsUnderLiquid() const {
        return (this->m_flags & PATHSURFACE_UNDER_LIQUID) != 0;
    }

    // Not too steep for a floor
    bool IsWalkable() const;
    // The state of a destructible building that the floor is of, else null
    const CPathObjectDef* GetBuilding() const;
    // Whether both are of the same state of a building, or of none
    bool IsSameState(const CPathFloor& other) const;
    // Whether they are of two states of one building, which are never there together
    bool IsOtherState(const CPathFloor& other) const;
    bool HasLinkTo(const CPathFloor* target) const;
    // Those to floors that have no place in the file, and those without flags
    void DropDeadLinks();
    // The top of the room over it, facing down. normal: of its plane as the caller has it
    C4Plane GetCeiling(const C3Vector& normal) const;
    // A new floor with all but the polygon of this one
    CPathFloor* MakeLike() const;
    void UpdateBox();
    void UpdatePlane();
};

#endif
