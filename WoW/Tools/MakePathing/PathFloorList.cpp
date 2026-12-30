#include "PathFloorList.h"
#include <cmath>
#include <cstdlib>
#include "PathingRules.h"
#include "PathVertexPool.h"

// ---- Rules of the merge

// Corners nearer than this on every axis match.
static const float JOIN_DISTANCE = 0.005f;
// The donor's corners have to be this near to the receiver's plane.
static const float JOIN_PLANE_DISTANCE = 1.0f / 6.0f;
// A corner is measured by the length of the cross product of its two edges (square yards). A joint that bends inward by
// more than the first refuses the join; a corner of less than the second, whose square is 0.001, is straight and goes.
static const double JOIN_MAX_INWARD = 0.001;
static const double JOIN_STRAIGHT = 0.0316227766016838;

// ---- Rules of the cut

// A corner this near to a plane is on it.
static const float CUT_EPSILON = 0.05f;
// What is left of a cutter in the room cuts nothing when one of its edges is shorter; squared.
static const double CUT_MIN_EDGE_SQUARED = 0.001;
// How far a joined floor's plane can pass its own corners, rounded up (JOIN_PLANE_DISTANCE)
static const float CUT_BOX_MARGIN = 1.0f;

CPathFloorList::CPathFloorList(CPathFloorTree::KIND kind, const CAaBox& box, uint8_t joinMask, PATHTOOL_VERSION version) : m_tree(kind, box), m_cutMath(version) {
    this->m_joinMask = joinMask;
}

CPathFloorList::~CPathFloorList() {
    while (CPathFloor* floor = this->m_floors.Head()) {
        delete floor;
    }
}

void CPathFloorList::Link(CPathFloor* floor, uint32_t linkType, CPathFloor* other) {
    floor->UpdateBox();
    floor->m_number = this->m_tree.Add(floor);
    this->m_floors.LinkNode(floor, linkType, other);
    this->m_count++;
}

void CPathFloorList::Add(CPathFloor* floor) {
    this->Link(floor, TSLIST_LINK_BEFORE, nullptr);
}

void CPathFloorList::Delete(CPathFloor* floor) {
    this->m_tree.Remove(floor->m_number);
    this->m_count--;
    delete floor;
}

void CPathFloorList::Make() {
    this->Merge();
    this->Cut();
    this->Merge();
    this->Finish();
}

// ---- Merge

static bool IsMatching(const C3Vector& a, const C3Vector& b) {
    return fabsf(a.x - b.x) < JOIN_DISTANCE && fabsf(a.y - b.y) < JOIN_DISTANCE && fabsf(a.z - b.z) < JOIN_DISTANCE;
}

// The corners of a joined polygon are measured laid straight down on the receiver's plane.
static C3Vector LayOnPlane(const C4Plane& plane, const C3Vector& p) {
    return C3Vector(p.x, p.y, -(plane.n.x * p.x + plane.n.y * p.y + plane.d) * (1.0f / plane.n.z));
}

// The length of the cross product of a corner's two edges, negative when it bends inward
static double MeasureCorner(const CPathPolygon& polygon, uint32_t corner, const C4Plane& plane) {
    C3Vector p = LayOnPlane(plane, polygon.GetPrevious(corner));
    C3Vector q = LayOnPlane(plane, polygon[corner]);
    C3Vector r = LayOnPlane(plane, polygon.GetNext(corner));
    C3Vector cross = C3Vector::Cross(q - p, r - q);
    double length = sqrt(static_cast<double>(cross.x) * cross.x + static_cast<double>(cross.y) * cross.y + static_cast<double>(cross.z) * cross.z);
    return DotXYZ(cross, plane.n) < 0.0f ? -length : length;
}

// The first corner of donor's edge that runs along edge of a polygon, against it
static bool FindSharedEdge(const CPathPolygon& polygon, uint32_t edge, const CPathPolygon& donor, uint32_t& shared) {
    for (shared = 0; shared < donor.Count(); shared++) {
        if (IsMatching(donor[shared], polygon.GetNext(edge)) && IsMatching(donor.GetNext(shared), polygon[edge])) {
            return true;
        }
    }

    return false;
}

static bool HasMatch(const CPathPolygon& polygon, const C3Vector& vertex) {
    for (uint32_t i = 0; i < polygon.Count(); i++) {
        if (IsMatching(vertex, polygon[i])) {
            return true;
        }
    }

    return false;
}

// The polygon that a receiver and a donor make over a shared edge, whose corners stay the receiver's
static bool JoinPolygons(const CPathPolygon& polygon, uint32_t edge, const CPathPolygon& donor, uint32_t shared, const C4Plane& plane, CPathPolygon& joined) {
    // They have those two corners in common and no other.
    uint32_t matching = 0;

    for (uint32_t i = 0; i < polygon.Count(); i++) {
        matching += HasMatch(donor, polygon[i]);
    }

    if (matching != 2) {
        return false;
    }

    for (uint32_t i = 0; i < donor.Count(); i++) {
        if (fabsf(GetPlaneDistance(plane, donor[i])) > JOIN_PLANE_DISTANCE) {
            return false;
        }
    }

    uint32_t extra = donor.Count() - 2;
    joined.SetCount(0);

    for (uint32_t i = 0; i < polygon.Count(); i++) {
        joined.AddVertex(polygon[i]);

        for (uint32_t j = 0; i == edge && j < extra; j++) {
            joined.AddVertex(donor[(shared + 2 + j) % donor.Count()]);
        }
    }

    if (MeasureCorner(joined, edge, plane) < -JOIN_MAX_INWARD || MeasureCorner(joined, (edge + extra + 1) % joined.Count(), plane) < -JOIN_MAX_INWARD) {
        return false;
    }

    // One walk drops the straight corners, the first one's turn last, each measured between those that are left.
    uint32_t corner = 1;

    for (uint32_t left = joined.Count(); left; left--) {
        corner %= joined.Count();

        if (joined.Count() > 3 && MeasureCorner(joined, corner, plane) < JOIN_STRAIGHT) {
            joined.RemoveVertex(corner);
        } else {
            corner++;
        }
    }

    return joined.Count() <= PATHSURFACE_MAX_VERTICES;
}

static int32_t CompareNumbers(const void* a, const void* b) {
    uint32_t left = (*static_cast<CPathFloor* const*>(a))->m_number;
    uint32_t right = (*static_cast<CPathFloor* const*>(b))->m_number;
    return left < right ? -1 : left > right;
}

// The first neighbor that joins, edge by edge; on an edge the one made first
CPathFloor* CPathFloorList::FindPartner(const CPathFloor* receiver, CPathPolygon& joined) {
    PATHFLOORSEARCH& search = this->m_search;
    this->m_tree.Find(receiver->m_box, search);
    uint32_t left = 0;

    for (uint32_t i = 0; i < search.count; i++) {
        CPathFloor* floor = search.floors[i];

        if (floor != receiver && !((floor->m_flags ^ receiver->m_flags) & this->m_joinMask) && floor->IsSameState(*receiver)
            && floor->m_box.Intersects(receiver->m_box)) {
            search.floors[left++] = floor;
        }
    }

    search.count = left;
    qsort(search.floors, search.count, sizeof(search.floors[0]), CompareNumbers);
    C4Plane plane;
    bool hasPlane = false;

    for (uint32_t edge = 0; edge < receiver->m_polygon.Count(); edge++) {
        for (uint32_t i = 0; i < search.count; i++) {
            CPathFloor* donor = search.floors[i];
            uint32_t shared;

            if (!FindSharedEdge(receiver->m_polygon, edge, donor->m_polygon, shared)) {
                continue;
            }

            if (!hasPlane && !GetSurfacePlane(receiver->m_polygon, receiver->m_made, plane)) {
                return nullptr;
            }

            hasPlane = true;

            if (JoinPolygons(receiver->m_polygon, edge, donor->m_polygon, shared, plane, joined)) {
                return donor;
            }
        }
    }

    return nullptr;
}

// Corners that match are one. False when no polygon is left.
bool CPathFloorList::RemoveDoubleVertices(CPathFloor* floor) {
    CPathPolygon& polygon = floor->m_polygon;
    CPathPolygon left;

    for (uint32_t i = 0; i < polygon.Count(); i++) {
        if (!IsMatching(polygon[i], polygon.GetPrevious(i))) {
            left.AddVertex(polygon[i]);
        }
    }

    if (left.Count() < 3) {
        return false;
    }

    if (left.Count() != polygon.Count()) {
        // The floor stays where it is in the tree.
        polygon.Swap(left);
        floor->UpdateBox();
    }

    return true;
}

void CPathFloorList::Merge() {
    for (CPathFloor *floor = this->Head(), *next; floor; floor = next) {
        next = this->Next(floor);

        if (!this->RemoveDoubleVertices(floor)) {
            this->Delete(floor);
        }
    }

    CPathPolygon joined;

    // A joined floor goes on where its receiver stood; once it is through, later ones can still take it.
    for (CPathFloor* floor = this->Head(); floor; floor = this->Next(floor)) {
        while (CPathFloor* partner = this->FindPartner(floor, joined)) {
            CPathFloor* both = floor->MakeLike();
            both->m_polygon.Swap(joined);
            this->Link(both, TSLIST_LINK_BEFORE, floor);
            this->Delete(floor);
            this->Delete(partner);
            floor = both;
        }
    }
}

// ---- Cut

// The room over a floor: the prism between the upright planes of its edges, its plane and its ceiling
class CPathFloorRoom {
    public:
    CPathFloorRoom(const CPathFloor* floor, const CPathCutMath& math);

    // The floor without what is under cutter: the parts, in the order they are split off. False when it does not cut.
    bool Cut(const CPathPolygon& cutter, TSGrowableArray<CPathPolygon>& parts);

    private:
    const CPathFloor* m_floor;
    const CPathCutMath& m_math;
    bool m_hasArea;
    C4Plane m_plane;
    C4Plane m_ceiling; // facing down
    TSGrowableArray<C4Plane> m_edges;
    TSGrowableArray<C4Plane> m_shadowEdges;
    CPathPolygon m_shadow; // what of the cutter is in the room
    CPathPolygon m_clipped;

    bool ClipShadow(const C4Plane& plane);
    bool GetShadow(const CPathPolygon& cutter);
};

CPathFloorRoom::CPathFloorRoom(const CPathFloor* floor, const CPathCutMath& math) : m_math(math) {
    const CPathPolygon& polygon = floor->m_polygon;
    this->m_floor = floor;
    this->m_hasArea = math.GetPlane(polygon, floor->m_made, this->m_plane);

    if (!this->m_hasArea) {
        return;
    }

    math.GetEdges(polygon, true, this->m_edges);

    if (floor->IsUnderLiquid()) {
        this->m_ceiling = MakePlane(0.0f, 0.0f, -1.0f, floor->m_liquidHeight + PATH_ROOM_OVER_LIQUID);
    } else {
        C3Vector raised(polygon[0].x, polygon[0].y, polygon[0].z + PATH_ROOM);
        this->m_ceiling = MakePlane(-this->m_plane.n.x, -this->m_plane.n.y, -this->m_plane.n.z, math.GetDotXZY(this->m_plane.n, raised));
    }
}

bool CPathFloorRoom::ClipShadow(const C4Plane& plane) {
    PATHCLIP_RESULT result = this->m_math.Clip(this->m_shadow, plane, CUT_EPSILON, this->m_clipped);

    if (result == PATHCLIP_CUT) {
        this->m_shadow.Swap(this->m_clipped);
    }

    return result == PATHCLIP_CUT || result == PATHCLIP_INSIDE;
}

bool CPathFloorRoom::GetShadow(const CPathPolygon& cutter) {
    this->m_shadow = cutter;

    for (uint32_t i = 0; i < this->m_edges.Count(); i++) {
        if (HasEdgePlane(this->m_edges[i]) && !this->ClipShadow(this->m_edges[i])) {
            return false;
        }
    }

    if (!this->ClipShadow(this->m_plane) || !this->ClipShadow(this->m_ceiling)) {
        return false;
    }

    for (uint32_t i = 0; i < this->m_shadow.Count(); i++) {
        double length = GetVertexDistance(this->m_shadow.GetNext(i), this->m_shadow[i]);

        if (length * length < CUT_MIN_EDGE_SQUARED) {
            return false;
        }
    }

    return true;
}

bool CPathFloorRoom::Cut(const CPathPolygon& cutter, TSGrowableArray<CPathPolygon>& parts) {
    parts.SetCount(0);

    if (!this->m_hasArea || !this->GetShadow(cutter)) {
        return false;
    }

    this->m_math.GetEdges(this->m_shadow, false, this->m_shadowEdges);
    CPathPolygon rest = this->m_floor->m_polygon;
    CPathPolygon outside;

    for (uint32_t i = 0; i < this->m_shadowEdges.Count(); i++) {
        const C4Plane& plane = this->m_shadowEdges[i];

        if (!HasEdgePlane(plane)) {
            continue;
        }

        PATHCLIP_RESULT result = this->m_math.Clip(rest, plane, CUT_EPSILON, this->m_clipped);

        if (result == PATHCLIP_OUTSIDE || result == PATHCLIP_ON_PLANE) {
            return false;
        }

        if (result == PATHCLIP_INSIDE) {
            continue;
        }

        if (this->m_math.Clip(rest, GetOpposite(plane), CUT_EPSILON, outside) == PATHCLIP_CUT && FinishPolygon(outside, true)) {
            *parts.New() = outside;
        }

        rest.Swap(this->m_clipped);
    }

    return true;
}

// The first floor the search finds that cuts this one. The states of destructible buildings do not cut each other, those
// of two buildings neither.
bool CPathFloorList::CutFloor(CPathFloor* floor) {
    CAaBox reach = floor->m_box;

    if (floor->IsUnderLiquid() && reach.t.z < floor->m_liquidHeight + PATH_ROOM_OVER_LIQUID) {
        reach.t.z = floor->m_liquidHeight + PATH_ROOM_OVER_LIQUID;
    }

    // Polygons never change: those that did not cut it need no second look, but for a floor whose search was full,
    // where others can move up.
    uint32_t checked = floor->m_checked;

    if (checked && !this->m_tree.HasNewer(reach, checked)) {
        return false;
    }

    PATHFLOORSEARCH& search = this->m_search;
    this->m_tree.Find(reach, search);
    floor->m_checked = search.count < PATHFLOORSEARCH::MAX_FLOORS ? this->m_tree.Count() : 0;
    CAaBox room = reach;
    room.b.z -= CUT_BOX_MARGIN;
    room.t.z = (reach.t.z > floor->m_box.t.z + PATH_ROOM ? reach.t.z : floor->m_box.t.z + PATH_ROOM) + CUT_BOX_MARGIN;
    uint32_t left = 0;

    for (uint32_t i = 0; i < search.count; i++) {
        CPathFloor* other = search.floors[i];

        if (other->m_number >= checked && other != floor && other->m_box.Intersects(room)
            && (!floor->GetBuilding() || !other->GetBuilding() || other->IsSameState(*floor))) {
            search.floors[left++] = other;
        }
    }

    if (!left) {
        return false;
    }

    CPathFloorRoom floorRoom(floor, this->m_cutMath);
    TSGrowableArray<CPathPolygon> parts;
    uint32_t cutter = 0;

    while (!floorRoom.Cut(search.floors[cutter]->m_polygon, parts)) {
        if (++cutter == left) {
            return false;
        }
    }

    for (uint32_t i = 0; i < parts.Count(); i++) {
        CPathFloor* part = floor->MakeLike();
        part->m_polygon.Swap(parts[i]);

        // The corners of a cut are rounded: a part of a floor near the limit can be too steep.
        if (part->IsWalkable()) {
            this->Link(part, TSLIST_LINK_AFTER, nullptr);
        } else {
            delete part;
        }
    }

    this->Delete(floor);
    return true;
}

// Passes over the list until nothing cuts, each with one cutter per floor
void CPathFloorList::Cut() {
    for (CPathFloor* floor = this->Head(); floor; floor = this->Next(floor)) {
        floor->m_checked = 0;
    }

    bool isCut = true;

    while (isCut) {
        isCut = false;

        for (CPathFloor *floor = this->Head(), *next; floor; floor = next) {
            next = this->Next(floor);
            isCut |= this->CutFloor(floor);
        }
    }
}

// ---- Finish

void CPathFloorList::Finish() {
    for (CPathFloor *floor = this->Head(), *next; floor; floor = next) {
        next = this->Next(floor);
        uint32_t vertices = floor->m_polygon.Count();

        if (!FinishPolygon(floor->m_polygon, false) || !floor->IsWalkable()) {
            this->Delete(floor);
            continue;
        }

        if (floor->m_polygon.Count() != vertices) {
            floor->UpdateBox();
            this->m_tree.Move(floor->m_number);
        }

        floor->UpdatePlane();
    }
}

void CPathFloorList::MakeSurfaces() {
    CPathVertexPool pool(this->m_tree);
    TSGrowableArray<uint32_t> places;

    for (CPathFloor* floor = this->Head(); floor; floor = this->Next(floor)) {
        pool.SetFloor(floor);
        places.SetCount(0);

        for (uint32_t i = 0; i < floor->m_polygon.Count(); i++) {
            *places.New() = pool.Add(floor->m_polygon[i]);
        }

        floor->m_vertices.SetCount(0);

        for (uint32_t i = 0; i < places.Count(); i++) {
            if (places[i] != places[i ? i - 1 : places.Count() - 1]) {
                floor->m_vertices.AddVertex(pool.GetVertices().m_data[places[i]]);
            }
        }
    }

    uint32_t surface = 0;

    for (CPathFloor* floor = this->Head(); floor; floor = this->Next(floor)) {
        floor->m_surface = floor->m_vertices.Count() < 3 ? CPathFloor::NO_SURFACE : surface++;
    }

    for (CPathFloor* floor = this->Head(); floor; floor = this->Next(floor)) {
        floor->DropDeadLinks();
    }

    for (CPathFloor *floor = this->Head(), *next; floor; floor = next) {
        next = this->Next(floor);

        if (floor->m_surface == CPathFloor::NO_SURFACE) {
            this->Delete(floor);
        }
    }
}
