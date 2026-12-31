#include "PathFloor.h"
#include "PathingRules.h"
#include "PathObjectDef.h"

bool CPathFloor::IsWalkable() const {
    return GetPolygonNormalZ(this->m_polygon) >= (this->IsUnderLiquid() ? PATH_SWIMMABLE_Z : PATH_WALKABLE_Z);
}

const CPathObjectDef* CPathFloor::GetBuilding() const {
    return this->m_objectDef && this->m_objectDef->m_isBuilding ? this->m_objectDef : nullptr;
}

bool CPathFloor::IsSameState(const CPathFloor& other) const {
    const CPathObjectDef* building = this->GetBuilding();
    const CPathObjectDef* otherBuilding = other.GetBuilding();
    return building == otherBuilding || (building && otherBuilding && building->IsSame(*otherBuilding));
}

bool CPathFloor::IsOtherState(const CPathFloor& other) const {
    const CPathObjectDef* building = this->GetBuilding();
    const CPathObjectDef* otherBuilding = other.GetBuilding();
    return building && otherBuilding && building->m_uniqueId == otherBuilding->m_uniqueId && building->m_state != otherBuilding->m_state;
}

bool CPathFloor::HasLinkTo(const CPathFloor* target) const {
    for (uint32_t i = 0; i < this->m_links.m_count; i++) {
        if (this->m_links.m_data[i].target == target) {
            return true;
        }
    }

    return false;
}

void CPathFloor::DropDeadLinks() {
    uint32_t left = 0;

    for (uint32_t i = 0; i < this->m_links.Count(); i++) {
        PATHFLOORLINK& link = this->m_links[i];

        if (!link.flags || link.target->m_surface == CPathFloor::NO_SURFACE) {
            continue;
        }

        if (left != i) {
            PATHFLOORLINK& place = this->m_links[left];
            place.flags = link.flags;
            place.edge = link.edge;
            place.target = link.target;
            place.portal.Swap(link.portal);
        }

        left++;
    }

    this->m_links.SetCount(left);
}

CPathFloor* CPathFloor::MakeLike() const {
    CPathFloor* floor = new CPathFloor;
    floor->m_made = true;
    floor->m_flags = this->m_flags;
    floor->m_objectDef = this->m_objectDef;
    floor->m_liquidHeight = this->m_liquidHeight;
    floor->m_tile = this->m_tile;
    return floor;
}

void CPathFloor::UpdateBox() {
    this->m_box = CAaBox::Bounding(this->m_polygon.m_data, this->m_polygon.m_count);
}

void CPathFloor::UpdatePlane() {
    if (!GetSurfacePlane(this->m_polygon, this->m_made, this->m_plane) || !GetSurfacePoint(this->m_polygon, this->m_made, this->m_point)) {
        this->m_plane = MakePlane(0.0f, 0.0f, 1.0f, -this->m_polygon[0].z);
        this->m_point = this->m_polygon[0];
    }
}

C4Plane CPathFloor::GetCeiling(const C3Vector& normal) const {
    if (this->IsUnderLiquid()) {
        return MakePlane(0.0f, 0.0f, -1.0f, this->m_liquidHeight + PATH_ROOM_OVER_LIQUID);
    }

    return GetRoomCeiling(normal, this->m_polygon[0]);
}
