#include "PathFloorLinks.h"
#include <cmath>
#include "Engine/Source/Tempest/C2Vector.h"
#include "PathingRules.h"
#include "PathObjectDef.h"

// The other's edge is collinear when it is this near to the plane of the floor's edge.
static const float LINK_COLLINEAR_DISTANCE = 0.1f;
// Over a gap, how far in front of the edge the other's may be
static const float LINK_MAX_GAP = 1.0f;
// The sight of a floor starts one foot over its point ...
static const float LINK_EYE_HEIGHT = 0.33f;
// ... and an opening is a step when less than two of its corners are within two feet of the floor's plane.
static const float LINK_STEP_HEIGHT = 2.0f / 3.0f;
// A portal covers another one's middle that is this near to its edge's plane, and inside it, or outside by a cross
// product (square yards) of no more than this.
static const float LINK_COVER_DISTANCE = 0.05f;
static const double LINK_COVER_TOLERANCE = 0.01;

// A floor as its links see it. A wall stands on each of its edges, PATH_ROOM tall, under a liquid up to the surface;
// what of a neighbor's wall shows in the room over the floor is the opening between the two.
struct PATHLINKFLOOR {
    CPathFloor* floor;
    TSGrowableArray<C4Plane> planes; // of its edges
    TSGrowableArray<C2Vector> outward; // of each edge, a unit vector
    C4Plane plane; // GetPolygonPlane, with the file's normal
    C4Plane ceiling; // facing down

    void Set(CPathFloor* source);
    void GetWall(uint32_t edge, CPathPolygon& wall) const;
};

void PATHLINKFLOOR::Set(CPathFloor* source) {
    const CPathPolygon& polygon = source->m_polygon;
    const C3Vector& normal = source->m_plane.n;
    const C3Vector& origin = polygon[0];
    this->floor = source;
    GetEdgePlanes(polygon, RAISED_CORNER_FIRST, this->planes);
    this->plane = MakePlane(normal.x, normal.y, normal.z, -DotXZY(normal, origin));

    if (source->IsUnderLiquid()) {
        this->ceiling = MakePlane(0.0f, 0.0f, -1.0f, source->m_liquidHeight + PATH_ROOM_OVER_LIQUID);
    } else {
        this->ceiling = MakePlane(-normal.x, -normal.y, -normal.z, DotXZY(normal, C3Vector(origin.x, origin.y, origin.z + PATH_ROOM)));
    }

    double turn = 0.0;

    for (uint32_t i = 0; i < polygon.Count(); i++) {
        const C3Vector& p = polygon[i];
        const C3Vector& q = polygon.GetNext(i);
        turn += (static_cast<double>(p.x) - origin.x) * (static_cast<double>(q.y) - origin.y) - (static_cast<double>(q.x) - origin.x) * (static_cast<double>(p.y) - origin.y);
    }

    this->outward.SetCount(polygon.Count());

    for (uint32_t i = 0; i < polygon.Count(); i++) {
        double x = static_cast<double>(polygon.GetNext(i).x) - polygon[i].x;
        double y = static_cast<double>(polygon.GetNext(i).y) - polygon[i].y;
        double length = sqrt(x * x + y * y);
        double scale = (turn < 0.0 ? -1.0 : 1.0) / (length > 1e-9 ? length : 1e-9);
        this->outward[i].x = static_cast<float>(y * scale);
        this->outward[i].y = static_cast<float>(-x * scale);
    }
}

void PATHLINKFLOOR::GetWall(uint32_t edge, CPathPolygon& wall) const {
    const C3Vector& a = this->floor->m_polygon[edge];
    const C3Vector& b = this->floor->m_polygon.GetNext(edge);
    bool isUnderLiquid = this->floor->IsUnderLiquid();
    wall.SetCount(4);
    wall[0] = b;
    wall[1] = C3Vector(b.x, b.y, isUnderLiquid ? this->floor->m_liquidHeight : b.z + PATH_ROOM);
    wall[2] = C3Vector(a.x, a.y, isUnderLiquid ? this->floor->m_liquidHeight : a.z + PATH_ROOM);
    wall[3] = a;
}

// The portals a floor has so far
class CPathPortalCover {
    public:
    void Clear() {
        this->m_portals.SetCount(0);
        this->m_sides.SetCount(0);
    }

    // plane: of the floor's edge that the portal belongs to; target: where it leads
    void Add(const CPathPolygon& portal, const C4Plane& plane, const CPathFloor* target);
    // Between two floors of one state of a building, or of none, only portals to that state cover.
    bool IsCovered(const C3Vector& middle, const CPathFloor* from, const CPathFloor* to) const;

    private:
    // Seen along the larger axis of the plane
    struct SIDE {
        double u;
        double z;
        double du;
        double dz;
    };

    struct PORTAL {
        C4Plane plane;
        const CPathFloor* target;
        bool isAlongX;
        double sign;
        uint32_t firstSide;
        uint32_t sideCount;

        double GetU(const C3Vector& p) const {
            return this->isAlongX ? p.x : p.y;
        }
    };

    TSGrowableArray<PORTAL> m_portals;
    TSGrowableArray<SIDE> m_sides;
};

void CPathPortalCover::Add(const CPathPolygon& portal, const C4Plane& plane, const CPathFloor* target) {
    PORTAL* entry = this->m_portals.New();
    entry->plane = plane;
    entry->target = target;
    entry->isAlongX = fabsf(plane.n.x) < fabsf(plane.n.y);
    entry->firstSide = this->m_sides.Count();
    entry->sideCount = portal.Count();
    double turn = 0.0;

    for (uint32_t i = 0; i < portal.Count(); i++) {
        SIDE* side = this->m_sides.New();
        side->u = entry->GetU(portal[i]);
        side->z = portal[i].z;
        side->du = entry->GetU(portal.GetNext(i)) - side->u;
        side->dz = static_cast<double>(portal.GetNext(i).z) - side->z;
        turn += (side->u - entry->GetU(portal[0])) * side->dz - (side->z - portal[0].z) * side->du;
    }

    entry->sign = turn >= 0.0 ? 1.0 : -1.0;
}

bool CPathPortalCover::IsCovered(const C3Vector& middle, const CPathFloor* from, const CPathFloor* to) const {
    bool isSameState = from->IsSameState(*to);

    for (uint32_t i = 0; i < this->m_portals.m_count; i++) {
        const PORTAL& portal = this->m_portals.m_data[i];

        if (!(fabsf(GetPlaneDistance(portal.plane, middle)) < LINK_COVER_DISTANCE) || (isSameState && !portal.target->IsSameState(*from))) {
            continue;
        }

        uint32_t inside = 0;

        for (; inside < portal.sideCount; inside++) {
            const SIDE& side = this->m_sides.m_data[portal.firstSide + inside];

            if (!(portal.sign * (side.du * (middle.z - side.z) - side.dz * (portal.GetU(middle) - side.u)) >= -LINK_COVER_TOLERANCE)) {
                break;
            }
        }

        if (inside == portal.sideCount) {
            return true;
        }
    }

    return false;
}

class CPathFloorLinker {
    public:
    CPathFloorLinker(CPathFloorList& floors, const TSGrowableArray<CPathFloor*>* borderFloors, CPathSight& sight);
    ~CPathFloorLinker();
    void MakeLinks();

    private:
    CPathFloorList& m_floors;
    CPathSight& m_sight;
    uint32_t m_firstBorderFloor; // its number in the tree
    TSFixedArray<PATHLINKFLOOR*> m_linkFloors; // by number, null for one that has gone
    PATHFLOORSEARCH m_search;
    TSGrowableArray<const PATHLINKFLOOR*> m_near; // floors found that are not linked yet
    TSGrowableArray<const PATHLINKFLOOR*> m_atEdge; // ... and in reach of an edge
    TSGrowableArray<C4Plane> m_front; // round the rectangle in front of an edge
    CPathPortalCover m_cover;
    CPathPolygon m_portal;
    CPathPolygon m_clipped;

    // Shared edges first, then the collinear links, then those over a gap; each edge by edge, and on an edge the other
    // floors as the search finds them. The first opening that both floors see makes the link of the two.
    void LinkFloor(const PATHLINKFLOOR& from);
    void FindFloorsAtEdge(const C4Plane& plane);
    void GetFrontPlanes(const PATHLINKFLOOR& from, uint32_t edge);
    bool LinkSharedEdge(const PATHLINKFLOOR& from, uint32_t edge);
    void LinkCollinearEdges(const PATHLINKFLOOR& from, uint32_t edge);
    void LinkOverGap(const PATHLINKFLOOR& from, uint32_t edge);
    bool ClipPortal(const C4Plane& plane);
    bool ClipPortalToRoom(const PATHLINKFLOOR& from);
    bool GetCollinearPortal(const PATHLINKFLOOR& from, uint32_t edge, const PATHLINKFLOOR& to, uint32_t toEdge);
    bool GetGapPortal(const PATHLINKFLOOR& from, uint32_t edge, const PATHLINKFLOOR& to, uint32_t toEdge);
    bool TryPortal(const PATHLINKFLOOR& from, uint32_t edge, const PATHLINKFLOOR& to, uint8_t kind);
    void AddLink(const PATHLINKFLOOR& from, uint32_t edge, const PATHLINKFLOOR& to, uint8_t flags, const CPathPolygon& portal);
    void DropOneWayLinks();
};

CPathFloorLinker::CPathFloorLinker(CPathFloorList& floors, const TSGrowableArray<CPathFloor*>* borderFloors, CPathSight& sight) : m_floors(floors), m_sight(sight) {
    CPathFloorTree& tree = floors.GetTree();
    this->m_firstBorderFloor = tree.Count();

    for (uint32_t i = 0; borderFloors && i < borderFloors->m_count; i++) {
        tree.Add(borderFloors->m_data[i]);
    }

    this->m_linkFloors.SetCount(tree.Count());

    for (uint32_t i = 0; i < tree.Count(); i++) {
        this->m_linkFloors[i] = nullptr;
    }

    for (CPathFloor* floor = floors.Head(); floor; floor = floors.Next(floor)) {
        this->m_linkFloors[floor->m_number] = new PATHLINKFLOOR;
        this->m_linkFloors[floor->m_number]->Set(floor);
    }

    for (uint32_t i = this->m_firstBorderFloor; i < tree.Count(); i++) {
        this->m_linkFloors[i] = new PATHLINKFLOOR;
        this->m_linkFloors[i]->Set(borderFloors->m_data[i - this->m_firstBorderFloor]);
    }
}

CPathFloorLinker::~CPathFloorLinker() {
    for (uint32_t i = 0; i < this->m_linkFloors.Count(); i++) {
        delete this->m_linkFloors[i];

        if (i >= this->m_firstBorderFloor) {
            this->m_floors.GetTree().Remove(i);
        }
    }
}

// The clip of walls: unlike the other one (ClipPolygon) it starts with the edge from the last corner to the first,
// reckons a crossing from the corner it comes to, and leaves a wall that lies in the plane whole.
bool CPathFloorLinker::ClipPortal(const C4Plane& plane) {
    CPathPolygon& wall = this->m_portal;
    float distances[CPathPolygon::MAX_VERTICES];
    uint32_t count = wall.Count();
    bool front = false;
    bool behind = false;
    STORM_ASSERT_FATAL(count <= CPathPolygon::MAX_VERTICES);

    for (uint32_t i = 0; i < count; i++) {
        float distance = GetPlaneDistance(plane, wall[i]);

        if (distance < CLIP_EPSILON && distance > -CLIP_EPSILON) {
            distance = 0.0f;
        }

        distances[i] = distance;
        front |= distance > 0.0f;
        behind |= distance < 0.0f;
    }

    if (!behind || !front) {
        return !behind;
    }

    this->m_clipped.SetCount(0);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t previous = i ? i - 1 : count - 1;

        if ((distances[i] > 0.0f && distances[previous] < 0.0f) || (distances[i] < 0.0f && distances[previous] > 0.0f)) {
            this->m_clipped.AddVertex(GetCrossing(wall[i], distances[i], wall[previous], distances[previous]));
        }

        if (distances[i] >= 0.0f) {
            this->m_clipped.AddVertex(wall[i]);
        }
    }

    wall.Swap(this->m_clipped);
    return true;
}

// What of a wall is over the floor and under the ceiling of its room; fewer than 4 corners are no portal.
bool CPathFloorLinker::ClipPortalToRoom(const PATHLINKFLOOR& from) {
    return this->ClipPortal(from.plane) && this->ClipPortal(from.ceiling) && this->m_portal.Count() >= 4;
}

static bool IsOnPlane(const C4Plane& plane, const C3Vector& p) {
    return fabsf(GetPlaneDistance(plane, p)) < LINK_COLLINEAR_DISTANCE;
}

// The opening between an edge and a collinear one of another floor: what of the wall on that one is between the planes
// of the edges beside the first, in the room. It stays where it is.
bool CPathFloorLinker::GetCollinearPortal(const PATHLINKFLOOR& from, uint32_t edge, const PATHLINKFLOOR& to, uint32_t toEdge) {
    const C4Plane& plane = from.planes.m_data[edge];
    const CPathPolygon& other = to.floor->m_polygon;

    if (!IsOnPlane(plane, other[toEdge]) || !IsOnPlane(plane, other.GetNext(toEdge))) {
        return false;
    }

    uint32_t count = from.planes.m_count;
    const C4Plane& previous = from.planes.m_data[edge ? edge - 1 : count - 1];
    const C4Plane& next = from.planes.m_data[edge + 1 == count ? 0 : edge + 1];
    to.GetWall(toEdge, this->m_portal);

    if ((HasEdgePlane(previous) && !this->ClipPortal(previous)) || (HasEdgePlane(next) && !this->ClipPortal(next)) || !this->ClipPortalToRoom(from)) {
        return false;
    }

    // The clip rounds the corners anew: they have to be on the plane, too.
    for (uint32_t i = 0; i < this->m_portal.Count(); i++) {
        if (!IsOnPlane(plane, this->m_portal[i])) {
            return false;
        }
    }

    return true;
}

void CPathFloorLinker::GetFrontPlanes(const PATHLINKFLOOR& from, uint32_t edge) {
    const C3Vector& a = from.floor->m_polygon[edge];
    const C3Vector& b = from.floor->m_polygon.GetNext(edge);
    const C4Plane& plane = from.planes.m_data[edge];
    float x = plane.n.x * LINK_MAX_GAP;
    float y = plane.n.y * LINK_MAX_GAP;
    const C3Vector vertices[4] = { a, b, C3Vector(b.x - x, b.y - y, b.z), C3Vector(a.x - x, a.y - y, a.z) };
    CPathPolygon rectangle;
    rectangle.SetVertices(ARRSIZE(vertices), vertices);
    GetEdgePlanes(rectangle, RAISED_CORNER_SECOND, this->m_front);
}

// The same over a gap: what of the wall is in the rectangle LINK_MAX_GAP deep in front of the edge, moved onto its plane
bool CPathFloorLinker::GetGapPortal(const PATHLINKFLOOR& from, uint32_t edge, const PATHLINKFLOOR& to, uint32_t toEdge) {
    const C4Plane& plane = from.planes.m_data[edge];
    to.GetWall(toEdge, this->m_portal);

    for (uint32_t i = 0; i < this->m_front.Count(); i++) {
        if (HasEdgePlane(this->m_front[i]) && !this->ClipPortal(this->m_front[i])) {
            return false;
        }
    }

    if (!this->ClipPortalToRoom(from)) {
        return false;
    }

    // To where a line of 10 yards square to the plane crosses it
    static const float LINE_LENGTH = 10.0f;

    for (uint32_t i = 0; i < this->m_portal.Count(); i++) {
        C3Vector& p = this->m_portal[i];
        C3Vector end(p.x + plane.n.x * LINE_LENGTH, p.y + plane.n.y * LINE_LENGTH, p.z);
        C3Vector crossing = GetCrossing(p, GetPlaneDistance(plane, p), end, GetPlaneDistance(plane, end));
        p.x = crossing.x;
        p.y = crossing.y;
    }

    return true;
}

// The mean of a portal's corners, summed from the last one to the first: what the sight lines aim at. GetLinkPoint sums
// the other way round.
static C3Vector GetPortalMiddle(const CPathPolygon& portal) {
    C3Vector sum;

    for (uint32_t i = portal.Count(); i; i--) {
        sum += portal[i - 1];
    }

    float count = static_cast<float>(portal.Count());
    return C3Vector(sum.x / count, sum.y / count, sum.z / count);
}

static bool IsStep(const PATHLINKFLOOR& from, const CPathPolygon& portal) {
    uint32_t level = 0;

    for (uint32_t i = 0; i < portal.Count(); i++) {
        level += fabsf(portal[i].z - GetPlaneHeight(from.plane, portal[i].x, portal[i].y)) <= LINK_STEP_HEIGHT;
    }

    return level < 2;
}

static bool IsSamePoint(const C3Vector& a, const C3Vector& b) {
    return fabsf(a.x - b.x) < VERTEX_MERGE_DISTANCE && fabsf(a.y - b.y) < VERTEX_MERGE_DISTANCE && fabsf(a.z - b.z) < VERTEX_MERGE_DISTANCE;
}

void CPathFloorLinker::AddLink(const PATHLINKFLOOR& from, uint32_t edge, const PATHLINKFLOOR& to, uint8_t flags, const CPathPolygon& portal) {
    PATHFLOORLINK* link = from.floor->m_links.New();
    link->flags = flags;
    link->edge = static_cast<uint8_t>(edge);
    link->target = to.floor;
    link->portal = portal;

    if (from.floor->GetBuilding() && to.floor->GetBuilding()) {
        link->flags |= PATHLINK_BUILDING;
    }
}

// Those with something between LINK_MAX_GAP in front of the edge's plane and the tolerance of a collinear link behind it
void CPathFloorLinker::FindFloorsAtEdge(const C4Plane& plane) {
    static const float MARGIN = 0.05f; // of these boxes, against rounding
    this->m_atEdge.SetCount(0);

    for (uint32_t i = 0; i < this->m_near.Count(); i++) {
        const CAaBox& box = this->m_near[i]->floor->m_box;
        C3Vector middle((box.b.x + box.t.x) * 0.5f, (box.b.y + box.t.y) * 0.5f, 0.0f);
        float reach = fabsf(plane.n.x) * (box.t.x - box.b.x) * 0.5f + fabsf(plane.n.y) * (box.t.y - box.b.y) * 0.5f + MARGIN;
        float distance = GetPlaneDistance(plane, middle);

        if (distance - reach <= LINK_COLLINEAR_DISTANCE && distance + reach >= -LINK_MAX_GAP) {
            *this->m_atEdge.New() = this->m_near[i];
        }
    }
}

bool CPathFloorLinker::LinkSharedEdge(const PATHLINKFLOOR& from, uint32_t edge) {
    const C3Vector& a = from.floor->m_polygon[edge];
    const C3Vector& b = from.floor->m_polygon.GetNext(edge);

    for (uint32_t i = 0; i < this->m_atEdge.Count(); i++) {
        const PATHLINKFLOOR& to = *this->m_atEdge[i];
        const CPathPolygon& other = to.floor->m_polygon;

        for (uint32_t j = 0; j < other.Count() && from.floor->IsSameState(*to.floor); j++) {
            if (HasEdgePlane(to.planes.m_data[j]) && IsSamePoint(other[j], b) && IsSamePoint(other.GetNext(j), a)) {
                // Two floors have one link, also in the odd case that they share two edges.
                if (!from.floor->HasLinkTo(to.floor)) {
                    this->AddLink(from, edge, to, PATHLINK_SHARED_EDGE, CPathPolygon());
                }

                return true;
            }
        }
    }

    return false;
}

// A link of two floors that both see the portal's middle, unless a portal that the floor has covers one over a gap
bool CPathFloorLinker::TryPortal(const PATHLINKFLOOR& from, uint32_t edge, const PATHLINKFLOOR& to, uint8_t kind) {
    C3Vector middle = GetPortalMiddle(this->m_portal);

    if (kind == PATHLINK_GAP && this->m_cover.IsCovered(middle, from.floor, to.floor)) {
        return false;
    }

    const CPathFloor* floors[2] = { from.floor, to.floor };
    this->m_sight.SetFloors(from.floor, to.floor);

    for (uint32_t i = 0; i < ARRSIZE(floors); i++) {
        C3Vector eye = floors[i]->m_point;
        eye.z += LINK_EYE_HEIGHT;

        if (this->m_sight.IsBlocked(eye, middle)) {
            return false;
        }
    }

    this->m_cover.Add(this->m_portal, from.planes.m_data[edge], to.floor);
    this->AddLink(from, edge, to, kind | (IsStep(from, this->m_portal) ? PATHLINK_STEP : 0), this->m_portal);
    return true;
}

void CPathFloorLinker::LinkCollinearEdges(const PATHLINKFLOOR& from, uint32_t edge) {
    const C2Vector& out = from.outward.m_data[edge];

    for (uint32_t i = 0; i < this->m_atEdge.Count(); i++) {
        const PATHLINKFLOOR& to = *this->m_atEdge[i];

        if (from.floor->HasLinkTo(to.floor)) {
            continue;
        }

        // The largest first; of equal ones the first edge's
        TSGrowableArray<CPathPolygon> portals;
        TSGrowableArray<double> areas;

        for (uint32_t j = 0; j < to.planes.m_count; j++) {
            const C2Vector& other = to.outward.m_data[j];

            // Against the edge or square to it
            if (!HasEdgePlane(to.planes.m_data[j]) || !(out.x * other.x + out.y * other.y <= 1e-6f) || !this->GetCollinearPortal(from, edge, to, j)) {
                continue;
            }

            double area = GetPolygonArea(this->m_portal);
            uint32_t place = portals.Count();
            portals.New();
            areas.New();

            for (; place && areas[place - 1] < area; place--) {
                portals[place].Swap(portals[place - 1]);
                areas[place] = areas[place - 1];
            }

            portals[place] = this->m_portal;
            areas[place] = area;
        }

        for (uint32_t j = 0; j < portals.Count(); j++) {
            this->m_portal.Swap(portals[j]);

            if (this->TryPortal(from, edge, to, PATHLINK_COLLINEAR)) {
                break;
            }
        }
    }
}

void CPathFloorLinker::LinkOverGap(const PATHLINKFLOOR& from, uint32_t edge) {
    const C2Vector& out = from.outward.m_data[edge];
    bool hasFront = false;

    for (uint32_t i = 0; i < this->m_atEdge.Count(); i++) {
        const PATHLINKFLOOR& to = *this->m_atEdge[i];

        const CPathObjectDef* building = from.floor->GetBuilding();
        const CPathObjectDef* otherBuilding = to.floor->GetBuilding();

        // None between two states of a building
        if (from.floor->HasLinkTo(to.floor) || (building && otherBuilding && building->m_uniqueId == otherBuilding->m_uniqueId && building->m_state != otherBuilding->m_state)) {
            continue;
        }

        // The edge most opposed to this one
        uint32_t opposed = 0;
        float least = 0.0f;

        for (uint32_t j = 0; j < to.planes.m_count; j++) {
            float dot = out.x * to.outward.m_data[j].x + out.y * to.outward.m_data[j].y;

            if (HasEdgePlane(to.planes.m_data[j]) && dot < least) {
                least = dot;
                opposed = j;
            }
        }

        if (!(least < 0.0f)) {
            continue;
        }

        if (!hasFront) {
            this->GetFrontPlanes(from, edge);
            hasFront = true;
        }

        if (this->GetGapPortal(from, edge, to, opposed)) {
            this->TryPortal(from, edge, to, PATHLINK_GAP);
        }
    }
}

void CPathFloorLinker::LinkFloor(const PATHLINKFLOOR& from) {
    const CPathPolygon& polygon = from.floor->m_polygon;
    uint32_t count = polygon.Count();
    TSGrowableArray<bool> isShared;
    isShared.SetCount(count);
    this->m_floors.GetTree().Find(from.floor->m_box, this->m_search);
    this->m_near.SetCount(0);
    this->m_cover.Clear();

    for (uint32_t i = 0; i < this->m_search.count; i++) {
        if (this->m_search.floors[i] != from.floor) {
            *this->m_near.New() = this->m_linkFloors[this->m_search.numbers[i]];
        }
    }

    for (uint32_t edge = 0; edge < count; edge++) {
        isShared[edge] = false;

        if (!HasEdgePlane(from.planes.m_data[edge])) {
            continue;
        }

        this->FindFloorsAtEdge(from.planes.m_data[edge]);
        isShared[edge] = this->LinkSharedEdge(from, edge);

        if (isShared[edge]) {
            // Its opening covers others like a portal.
            const C3Vector& a = polygon[edge];
            const C3Vector& b = polygon.GetNext(edge);
            const C3Vector opening[4] = { a, b, C3Vector(b.x, b.y, b.z + PATH_ROOM), C3Vector(a.x, a.y, a.z + PATH_ROOM) };
            this->m_portal.SetVertices(ARRSIZE(opening), opening);
            this->m_cover.Add(this->m_portal, from.planes.m_data[edge], from.floor); // to a floor of the same state
        }
    }

    // Floors with a shared edge take no other link.
    uint32_t left = 0;

    for (uint32_t i = 0; i < this->m_near.Count(); i++) {
        if (!from.floor->HasLinkTo(this->m_near[i]->floor)) {
            this->m_near[left++] = this->m_near[i];
        }
    }

    this->m_near.SetCount(left);

    for (uint32_t gap = 0; gap < 2; gap++) {
        for (uint32_t edge = 0; edge < count; edge++) {
            if (!HasEdgePlane(from.planes.m_data[edge]) || isShared[edge]) {
                continue;
            }

            this->FindFloorsAtEdge(from.planes.m_data[edge]);

            if (gap) {
                this->LinkOverGap(from, edge);
            } else {
                this->LinkCollinearEdges(from, edge);
            }
        }
    }
}

// A link without one back, of whatever kind, goes; until here it covered others all the same.
void CPathFloorLinker::DropOneWayLinks() {
    for (uint32_t i = 0; i < this->m_firstBorderFloor; i++) {
        if (!this->m_linkFloors[i]) {
            continue;
        }

        TSGrowableArray<PATHFLOORLINK>& links = this->m_linkFloors[i]->floor->m_links;

        for (uint32_t j = 0; j < links.Count(); j++) {
            const CPathFloor* target = links[j].target;
            bool isBorder = target->m_tile != this->m_linkFloors[i]->floor->m_tile;

            // The target of one marked here may still look for it.
            if (!isBorder && !target->HasLinkTo(this->m_linkFloors[i]->floor)) {
                links[j].flags = 0;
            }
        }
    }

    for (CPathFloor* floor = this->m_floors.Head(); floor; floor = this->m_floors.Next(floor)) {
        floor->DropDeadLinks();
    }
}

void CPathFloorLinker::MakeLinks() {
    for (CPathFloor* floor = this->m_floors.Head(); floor; floor = this->m_floors.Next(floor)) {
        this->LinkFloor(*this->m_linkFloors[floor->m_number]);
    }

    this->DropOneWayLinks();
}

void MakeFloorLinks(CPathFloorList& floors, const TSGrowableArray<CPathFloor*>* borderFloors, CPathSight& sight) {
    CPathFloorLinker(floors, borderFloors, sight).MakeLinks();
}

C3Vector GetLinkPoint(const CPathFloor* floor, const PATHFLOORLINK& link) {
    if (!link.portal.Count()) {
        // The middle of the edge; under liquid half-way from there to the surface
        const C3Vector& a = floor->m_polygon[link.edge];
        const C3Vector& b = floor->m_polygon.GetNext(link.edge);
        C3Vector point((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f);

        if (floor->IsUnderLiquid()) {
            point.z = (point.z + floor->m_liquidHeight) * 0.5f;
        }

        return point;
    }

    C3Vector sum;

    for (uint32_t i = 0; i < link.portal.Count(); i++) {
        sum += link.portal[i];
    }

    float count = static_cast<float>(link.portal.Count());
    C3Vector point(sum.x / count, sum.y / count, sum.z / count);

    if (!floor->IsUnderLiquid()) {
        point.z = GetPlaneHeight(floor->m_plane, point.x, point.y);
    }

    return point;
}
