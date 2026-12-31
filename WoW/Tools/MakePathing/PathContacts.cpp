#include "PathContacts.h"
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include "PathingRules.h"
#include "PathObjectDef.h"
#include "PathVertexPool.h"

static const int32_t CELLS = PATHCELLS_PER_AREA_AXIS;
static const double CELL_SIZE = PATH_AREA_SIZE / CELLS;

// ---- The ground around the tile

void PATHGROUNDEDGES::Set(const PATHGROUND& ground) {
    for (int32_t i = 0; i < CELLS; i++) {
        this->rows[0][i] = ground.height[0][i];
        this->rows[1][i] = ground.height[CELLS - 1][i];
        this->columns[0][i] = ground.height[i][0];
        this->columns[1][i] = ground.height[i][CELLS - 1];
    }
}

void PATHGROUNDEDGES::AddTo(CPathCrc& crc, int32_t row, int32_t column) const {
    if (row && column) {
        const float corner = this->rows[row > 0][column > 0 ? CELLS - 1 : 0];
        crc.Add(&corner, sizeof(corner));
    } else if (row) {
        crc.Add(this->rows[row > 0], sizeof(this->rows[0]));
    } else if (column) {
        crc.Add(this->columns[column > 0], sizeof(this->columns[0]));
    }
}

static int32_t Limit(int32_t value, int32_t low, int32_t high) {
    return value < low ? low : value > high ? high : value;
}

void PATHGROUNDBORDER::Set(const PATHGROUND& ground, const PATHGROUNDEDGES* const (&neighbors)[3][3]) {
    for (int32_t side = 0; side < 2; side++) {
        // Beyond a high side lies the neighbor's first row or column, beyond a low one its last.
        int32_t beyond = side * 2;
        int32_t facing = 1 - side;
        int32_t own = side ? CELLS - 1 : 0;

        for (int32_t i = -1; i <= CELLS; i++) {
            int32_t along = i < 0 ? 0 : i < CELLS ? 1 : 2; // the tile beside, or one of the two at the corners
            int32_t there = (i + CELLS) % CELLS;
            int32_t nearest = Limit(i, 0, CELLS - 1);
            const PATHGROUNDEDGES* rowNeighbor = neighbors[beyond][along];
            const PATHGROUNDEDGES* columnNeighbor = neighbors[along][beyond];
            this->rows[side][i + 1] = rowNeighbor ? rowNeighbor->rows[facing][there] : ground.height[own][nearest];
            this->columns[side][i + 1] = columnNeighbor ? columnNeighbor->columns[facing][there] : ground.height[nearest][own];
        }
    }
}

// ---- Clips

// Keeps the part of a line where its ends' distances are not negative. False when no end is in front.
static bool ClipLine(C3Vector (&line)[2], float first, float second) {
    first = fabsf(first) < CLIP_EPSILON ? 0.0f : first;
    second = fabsf(second) < CLIP_EPSILON ? 0.0f : second;

    if (first <= 0.0f && second <= 0.0f) {
        return false;
    }

    if (first < 0.0f || second < 0.0f) {
        line[first < 0.0f ? 0 : 1] = GetCrossing(line[0], first, line[1], second);
    }

    return true;
}

// ---- The contacts

class CPathContactMaker {
    public:
    CPathContactMaker(int32_t x, int32_t y, const PATHTREE& tree, const PATHGROUND& ground, const PATHGROUNDBORDER& border, CPathFloorList& floors, CPathTileSight& sight);
    ~CPathContactMaker();

    // Those of a building's state, or of all floors that are of none, by themselves
    void AddState(const CPathObjectDef* building, TSGrowableArray<PATHCONTACT>& contacts);

    private:
    struct FLOOR {
        const CPathFloor* floor;
        TSGrowableArray<C4Plane> planes; // of its edges
        bool hasAllPlanes;
        float ceiling; // n . p of its plane, raised by its room
        uint32_t stamp; // the last leaf it is near to
    };

    // A contact while the list is made
    struct CANDIDATE {
        PATHCONTACT contact;
        uint32_t floor;
        float wayX; // from the middle of the leaf to the contact
        float wayY;
        uint32_t crossed[CONTACT_MAX_CROSSED_FLOORS]; // the floors its way crosses
        uint32_t crossedCount;
        bool isMarked; // it goes
        bool isOut; // ... and does not count for those after it

        double GetWayLength() const {
            return sqrt(static_cast<double>(this->wayX) * this->wayX + static_cast<double>(this->wayY) * this->wayY);
        }
    };

    int32_t m_x;
    int32_t m_y;
    const PATHTREE& m_tree;
    const PATHGROUND& m_ground;
    const PATHGROUNDBORDER& m_border;
    CPathTileSight& m_sight;
    TSFixedArray<FLOOR> m_floors; // in the file's order
    TSGrowableArray<uint32_t> m_squares[CONTACT_SEARCH_SQUARES][CONTACT_SEARCH_SQUARES];
    const CPathObjectDef* m_building = nullptr;
    TSGrowableArray<uint32_t> m_near; // the floors near the leaf
    uint32_t m_stamp = 0;
    TSGrowableArray<CANDIDATE> m_candidates;

    static int32_t GetSquare(float distance);
    float GetGround(int32_t row, int32_t column) const;
    void FindNear(const CAaBox& box);
    void AddLeaf(uint32_t index);
    bool MeetFloor(const PATHLEAF& leaf, const CAaBox& square, const C3Vector& from, CANDIDATE& candidate) const;
    bool IsInside(const FLOOR& floor, const C3Vector& p) const;
    bool FindWaterline(const PATHLEAF& leaf, const CAaBox& square, const CPathPolygon& floor, C3Vector& point) const;
    bool IsCrossing(const FLOOR& floor, const C3Vector& start, const C3Vector& end) const;
    bool IsTouching(uint32_t firstLeaf, uint32_t secondLeaf) const;
    void KeepOnePerPlace();
    void DropRedundant();
    void DropMarked();
};

int32_t CPathContactMaker::GetSquare(float distance) {
    return Limit(static_cast<int32_t>(floor(distance * (CONTACT_SEARCH_SQUARES / MD_AREA_POLY_SIZE))), 0, CONTACT_SEARCH_SQUARES - 1);
}

CPathContactMaker::CPathContactMaker(int32_t x, int32_t y, const PATHTREE& tree, const PATHGROUND& ground, const PATHGROUNDBORDER& border, CPathFloorList& floors, CPathTileSight& sight)
    : m_x(x), m_y(y), m_tree(tree), m_ground(ground), m_border(border), m_sight(sight) {
    float cornerX = GetTileBorder(y, false);
    float cornerY = GetTileBorder(x, false);
    uint32_t index = 0;
    this->m_floors.SetCount(floors.Count());

    for (CPathFloor* source = floors.Head(); source; source = floors.Next(source), index++) {
        const C3Vector& first = source->m_polygon[0];
        const CAaBox& box = source->m_box;
        FLOOR& floor = this->m_floors[index];
        floor.floor = source;
        floor.hasAllPlanes = true;
        floor.ceiling = DotXZY(source->m_plane.n, C3Vector(first.x, first.y, first.z + PATH_ROOM));
        floor.stamp = 0;
        GetEdgePlanes(source->m_polygon, RAISED_CORNER_FIRST, floor.planes);

        for (uint32_t i = 0; i < floor.planes.Count(); i++) {
            floor.hasAllPlanes &= HasEdgePlane(floor.planes[i]);
        }

        for (int32_t row = GetSquare(box.b.x - cornerX); row <= GetSquare(box.t.x - cornerX); row++) {
            for (int32_t column = GetSquare(box.b.y - cornerY); column <= GetSquare(box.t.y - cornerY); column++) {
                *NewElement(this->m_squares[row][column]) = index;
            }
        }
    }
}

CPathContactMaker::~CPathContactMaker() {
    this->m_sight.SetBuildings(nullptr, nullptr);
}

float CPathContactMaker::GetGround(int32_t row, int32_t column) const {
    if (row >= 0 && row < CELLS && column >= 0 && column < CELLS) {
        return this->m_ground.height[row][column];
    }

    if (row < 0 || row >= CELLS) {
        return this->m_border.rows[row < 0 ? 0 : 1][Limit(column, -1, CELLS) + 1];
    }

    return this->m_border.columns[column < 0 ? 0 : 1][row + 1];
}

static int32_t CompareIndices(const void* a, const void* b) {
    uint32_t left = *static_cast<const uint32_t*>(a);
    uint32_t right = *static_cast<const uint32_t*>(b);
    return left < right ? -1 : left > right;
}

// The floors whose box touches this one seen from above, in their order. Other states of the same building are not
// there, and to the ground's own floors no building is.
void CPathContactMaker::FindNear(const CAaBox& box) {
    float cornerX = GetTileBorder(this->m_y, false);
    float cornerY = GetTileBorder(this->m_x, false);
    this->m_near.SetCount(0);
    this->m_stamp++;

    for (int32_t row = GetSquare(box.b.x - cornerX); row <= GetSquare(box.t.x - cornerX); row++) {
        for (int32_t column = GetSquare(box.b.y - cornerY); column <= GetSquare(box.t.y - cornerY); column++) {
            const TSGrowableArray<uint32_t>& square = this->m_squares[row][column];

            for (uint32_t i = 0; i < square.m_count; i++) {
                FLOOR& floor = this->m_floors[square.m_data[i]];
                const CPathObjectDef* building = floor.floor->GetBuilding();

                if (floor.stamp == this->m_stamp || !floor.floor->m_box.IntersectsXY(box)
                    || (building && building != this->m_building && (!this->m_building || building->m_uniqueId == this->m_building->m_uniqueId))) {
                    continue;
                }

                floor.stamp = this->m_stamp;
                *NewElement(this->m_near) = square.m_data[i];
            }
        }
    }

    qsort(this->m_near.Ptr(), this->m_near.Count(), sizeof(uint32_t), CompareIndices);
}

void CPathContactMaker::AddState(const CPathObjectDef* building, TSGrowableArray<PATHCONTACT>& contacts) {
    this->m_building = building;
    this->m_sight.SetBuildings(building, building);
    this->m_candidates.SetCount(0);

    for (uint32_t i = 0; i < this->m_tree.leaves.m_count; i++) {
        if (!(this->m_tree.leaves.m_data[i].type & PATHCELL_FLAG_COVERED)) {
            this->AddLeaf(i);
        }
    }

    this->KeepOnePerPlace();
    this->DropRedundant();

    for (uint32_t i = 0; i < this->m_candidates.Count(); i++) {
        if (this->m_candidates[i].contact.floor->GetBuilding() == building) {
            *NewElement(contacts) = this->m_candidates[i].contact;
        }
    }
}

void CPathContactMaker::AddLeaf(uint32_t index) {
    const PATHLEAF& leaf = this->m_tree.leaves.m_data[index];
    CAaBox square;
    GetCellRange(this->m_y, leaf.firstY, leaf.size, square.b.x, square.t.x);
    GetCellRange(this->m_x, leaf.firstX, leaf.size, square.b.y, square.t.y);
    CAaBox reach = square;
    reach.b.x -= CONTACT_REACH;
    reach.b.y -= CONTACT_REACH;
    reach.t.x += CONTACT_REACH;
    reach.t.y += CONTACT_REACH;
    this->FindNear(reach);

    if (!this->m_near.Count()) {
        return;
    }

    float centersX[PATHCELLS_PER_CHUNK_AXIS];
    float centersY[PATHCELLS_PER_CHUNK_AXIS];

    for (int32_t i = 0; i < leaf.size; i++) {
        centersX[i] = GetCellCenter(this->m_y, leaf.firstY + i, leaf.firstY, leaf.size);
        centersY[i] = GetCellCenter(this->m_x, leaf.firstX + i, leaf.firstX, leaf.size);
    }

    float middleX = (square.b.x + square.t.x) * 0.5f;
    float middleY = (square.b.y + square.t.y) * 0.5f;

    for (uint32_t place = 0; place < this->m_near.Count(); place++) {
        // From the leaf's cell nearest to the floor's graph point
        const CPathFloor* floor = this->m_floors[this->m_near[place]].floor;
        const C3Vector& point = floor->m_point;
        double nearest = DBL_MAX;
        C3Vector from;

        for (int32_t i = 0; i < leaf.size; i++) {
            double x = static_cast<double>(centersX[i]) - point.x;

            for (int32_t j = 0; j < leaf.size; j++) {
                float height = this->m_ground.height[leaf.firstY + i][leaf.firstX + j];
                double y = static_cast<double>(centersY[j]) - point.y;
                double z = static_cast<double>(height) - point.z;
                double distance = x * x + y * y + z * z;

                if (distance < nearest) {
                    nearest = distance;
                    from = C3Vector(centersX[i], centersY[j], height);
                }
            }
        }

        CANDIDATE candidate;
        candidate.contact.leaf = index;
        candidate.contact.floor = floor;
        candidate.contact.edge = -1;
        candidate.floor = this->m_near[place];
        candidate.crossedCount = 0;
        candidate.isMarked = false;
        candidate.isOut = false;

        if (this->MeetFloor(leaf, square, from, candidate)) {
            candidate.wayX = candidate.contact.position.x - middleX;
            candidate.wayY = candidate.contact.position.y - middleY;
            *NewElement(this->m_candidates) = candidate;
        }
    }
}

bool CPathContactMaker::IsInside(const FLOOR& floor, const C3Vector& p) const {
    for (uint32_t i = 0; i < floor.planes.m_count; i++) {
        if (!(GetPlaneDistance(floor.planes.m_data[i], p) >= -CONTACT_EDGE_TOLERANCE)) {
            return false;
        }
    }

    return true;
}

// Where the ground at a cell's center meets a floor. In a liquid leaf at the line of the floor in the surface, when it
// has one; else at the center itself when it is inside the floor, or square on the last of the edges that it is
// outside of and whose foot is on the floor.
bool CPathContactMaker::MeetFloor(const PATHLEAF& leaf, const CAaBox& square, const C3Vector& from, CANDIDATE& candidate) const {
    const FLOOR& floor = this->m_floors.m_data[candidate.floor];
    const C4Plane& plane = floor.floor->m_plane;
    C3Vector& position = candidate.contact.position;

    if ((leaf.type & PATHCELL_FLAG_LIQUID) && this->FindWaterline(leaf, square, floor.floor->m_polygon, position)) {
        return true;
    }

    if (!floor.hasAllPlanes || fabsf(plane.n.z) <= 1e-9f) {
        return false;
    }

    if (this->IsInside(floor, from)) {
        // The only place where the bake multiplies by the reciprocal
        float height = -(plane.n.x * from.x + plane.n.y * from.y + plane.d) * (1.0f / plane.n.z);

        if (!(fabs(static_cast<double>(from.z) - height) <= CONTACT_MAX_HEIGHT)) {
            return false;
        }

        position = C3Vector(from.x, from.y, height > from.z ? height : from.z);
        return true;
    }

    int32_t edge = floor.planes.m_count - 1;

    for (; edge >= 0; edge--) {
        const C4Plane& edgePlane = floor.planes.m_data[edge];
        float distance = GetPlaneDistance(edgePlane, from);

        if (distance < 0.0f) {
            position = C3Vector(from.x - edgePlane.n.x * distance, from.y - edgePlane.n.y * distance, 0.0f);

            if (this->IsInside(floor, position)) {
                break;
            }
        }
    }

    if (edge < 0) {
        return false;
    }

    int32_t row = static_cast<int32_t>(::floor((position.x - this->m_y * PATH_AREA_SIZE) / CELL_SIZE));
    int32_t column = static_cast<int32_t>(::floor((position.y - this->m_x * PATH_AREA_SIZE) / CELL_SIZE));
    float height = GetPlaneHeight(plane, position.x, position.y);
    float ground = this->GetGround(row, column);
    position.z = ground > height ? ground : height;
    candidate.contact.edge = edge;

    // How far the point is counts along one axis only, most likely an oversight.
    if (!(fabs(static_cast<double>(height) - from.z) <= CONTACT_MAX_STEP && static_cast<double>(position.z) - from.z <= CONTACT_MAX_STEP
            && fabs(static_cast<double>(position.y) - from.y) <= CONTACT_MAX_SIDE)) {
        return false;
    }

    C3Vector aim(position.x, position.y, position.z + CONTACT_AIM_HEIGHT);

    for (uint32_t i = 0; i < this->m_near.m_count; i++) {
        uint32_t other = this->m_near.m_data[i];

        if (other != candidate.floor && this->IsCrossing(this->m_floors.m_data[other], from, aim)) {
            if (candidate.crossedCount == CONTACT_MAX_CROSSED_FLOORS) {
                return false;
            }

            candidate.crossed[candidate.crossedCount++] = other;
        }
    }

    return !this->m_sight.IsBlocked(from, aim);
}

// The middle of the floor's line in the liquid's surface, as far as CONTACT_REACH around the leaf
bool CPathContactMaker::FindWaterline(const PATHLEAF& leaf, const CAaBox& square, const CPathPolygon& floor, C3Vector& point) const {
    const C4Plane sides[] = {
        MakePlane(0.0f, 1.0f, 0.0f, -(square.b.y - CONTACT_REACH)),
        MakePlane(1.0f, 0.0f, 0.0f, -(square.b.x - CONTACT_REACH)),
        MakePlane(0.0f, -1.0f, 0.0f, square.t.y + CONTACT_REACH),
        MakePlane(-1.0f, 0.0f, 0.0f, square.t.x + CONTACT_REACH),
        MakePlane(0.0f, 0.0f, -1.0f, leaf.liquidHeight),
    };

    CPathPolygon polygon = floor;
    CPathPolygon clipped;

    for (uint32_t i = 0; i < ARRSIZE(sides); i++) {
        PATHCLIP_RESULT result = ClipPolygon(polygon, sides[i], CLIP_EPSILON, clipped);

        if (result == PATHCLIP_OUTSIDE) {
            return false;
        }

        if (result == PATHCLIP_CUT) {
            polygon.Swap(clipped);
        }
    }

    const C3Vector* first = nullptr;
    const C3Vector* last = nullptr;

    for (uint32_t i = 0; i < polygon.Count(); i++) {
        if (fabs(static_cast<double>(polygon[i].z) - leaf.liquidHeight) <= CLIP_EPSILON) {
            first = first ? first : &polygon[i];
            last = &polygon[i];
        }
    }

    if (!first) {
        return false;
    }

    point = (*first + *last) * 0.5f;
    return true;
}

// Whether the line runs through the room over a floor
bool CPathContactMaker::IsCrossing(const FLOOR& floor, const C3Vector& start, const C3Vector& end) const {
    if (!floor.floor->m_box.IntersectsXY(CAaBox(C3Vector::Min(start, end), C3Vector::Max(start, end)))) {
        return false;
    }

    C3Vector line[2] = { start, end };

    for (uint32_t i = 0; i < floor.planes.m_count; i++) {
        const C4Plane& plane = floor.planes.m_data[i];

        if (HasEdgePlane(plane) && !ClipLine(line, GetPlaneDistance(plane, line[0]), GetPlaneDistance(plane, line[1]))) {
            return false;
        }
    }

    const C4Plane& plane = floor.floor->m_plane;
    return ClipLine(line, floor.ceiling - DotXYZ(plane.n, line[0]), floor.ceiling - DotXYZ(plane.n, line[1]))
        && ClipLine(line, GetPlaneDistance(plane, line[0]), GetPlaneDistance(plane, line[1]));
}

bool CPathContactMaker::IsTouching(uint32_t firstLeaf, uint32_t secondLeaf) const {
    const PATHLEAF& first = this->m_tree.leaves.m_data[firstLeaf];
    const PATHLEAF& second = this->m_tree.leaves.m_data[secondLeaf];
    return first.firstX <= second.firstX + second.size && second.firstX <= first.firstX + first.size && first.firstY <= second.firstY + second.size
        && second.firstY <= first.firstY + first.size;
}

void CPathContactMaker::DropMarked() {
    uint32_t left = 0;

    for (uint32_t i = 0; i < this->m_candidates.Count(); i++) {
        if (!this->m_candidates[i].isMarked) {
            this->m_candidates[left++] = this->m_candidates[i];
        }
    }

    this->m_candidates.SetCount(left);
}

// Of the contacts at one place, of one leaf or of two that touch, one stays. Each looks for the first one before it:
// when the way to that one is shorter it stays out, else that one goes, but keeps others out until the end.
void CPathContactMaker::KeepOnePerPlace() {
    CPathVertexHash places; // by square yards; one that stayed out has a place of its own
    static const uint32_t NOWHERE = 0;

    for (uint32_t i = 0; i < this->m_candidates.Count(); i++) {
        CANDIDATE& candidate = this->m_candidates[i];
        const C3Vector& position = candidate.contact.position;
        int32_t x = static_cast<int32_t>(floor(position.x));
        int32_t y = static_cast<int32_t>(floor(position.y));
        uint32_t first = CPathVertexHash::END;

        for (int32_t cell = 0; cell < 9; cell++) {
            uint32_t other = places.First(CPathVertexHash::Hash(x + cell % 3 - 1, y + cell / 3 - 1, 1));

            for (; other != CPathVertexHash::END; other = places.Next(other)) {
                const CANDIDATE& there = this->m_candidates[other];

                if (other < first && !there.isOut && GetVertexDistance(position, there.contact.position) < CONTACT_MERGE_DISTANCE && this->IsTouching(candidate.contact.leaf, there.contact.leaf)) {
                    first = other;
                }
            }
        }

        if (first != CPathVertexHash::END) {
            candidate.isOut = !(candidate.GetWayLength() <= this->m_candidates[first].GetWayLength());
            (candidate.isOut ? candidate : this->m_candidates[first]).isMarked = true;
        }

        places.Add(candidate.isOut ? NOWHERE : CPathVertexHash::Hash(x, y, 1));
    }

    this->DropMarked();
}

// A contact is redundant when its way crosses another floor that has a contact in about the same direction: who stands
// on that floor is led that way already. They go one by one; one that is gone makes no other redundant, and the one
// that made another redundant stays.
void CPathContactMaker::DropRedundant() {
    enum STATE {
        STATE_NONE, // it has no direction, or has gone
        STATE_THERE,
        STATE_NEEDED,
    };

    struct DIRECTION {
        double x;
        double y;
        STATE state;
        uint32_t next; // of the same floor
    };

    static const uint32_t NONE = 0xFFFFFFFF;
    uint32_t count = this->m_candidates.Count();
    TSFixedArray<DIRECTION> directions;
    TSFixedArray<uint32_t> ofFloor; // the first of each
    directions.SetCount(count);
    ofFloor.SetCount(this->m_floors.Count());

    for (uint32_t i = 0; i < ofFloor.Count(); i++) {
        ofFloor[i] = NONE;
    }

    for (uint32_t i = count; i; i--) {
        const CANDIDATE& candidate = this->m_candidates[i - 1];
        DIRECTION& direction = directions[i - 1];
        double length = candidate.GetWayLength();
        direction.state = STATE_NONE;

        if (length > CONTACT_MIN_WAY) {
            direction.x = candidate.wayX / length;
            direction.y = candidate.wayY / length;
            direction.state = STATE_THERE;
            direction.next = ofFloor[candidate.floor];
            ofFloor[candidate.floor] = i - 1;
        }
    }

    for (uint32_t i = 0; i < count; i++) {
        CANDIDATE& candidate = this->m_candidates[i];
        DIRECTION& direction = directions[i];

        for (uint32_t j = 0; j < candidate.crossedCount && direction.state == STATE_THERE; j++) {
            for (uint32_t other = ofFloor[candidate.crossed[j]]; other != NONE; other = directions[other].next) {
                DIRECTION& there = directions[other];

                if (there.state != STATE_NONE && direction.x * there.x + direction.y * there.y > CONTACT_REDUNDANT_COS) {
                    there.state = STATE_NEEDED;
                    direction.state = STATE_NONE;
                    candidate.isMarked = true;
                    break;
                }
            }
        }
    }

    this->DropMarked();
}

static int32_t CompareContacts(const void* a, const void* b) {
    const PATHCONTACT* left = static_cast<const PATHCONTACT*>(a);
    const PATHCONTACT* right = static_cast<const PATHCONTACT*>(b);

    if (left->leaf != right->leaf) {
        return left->leaf < right->leaf ? -1 : 1;
    }

    return left->floor->m_surface < right->floor->m_surface ? -1 : left->floor->m_surface > right->floor->m_surface;
}

void MakePathContacts(int32_t x, int32_t y, const PATHTREE& tree, const PATHGROUND& ground, const PATHGROUNDBORDER& border, CPathFloorList& floors, CPathTileSight& sight, TSGrowableArray<PATHCONTACT>& contacts) {
    if (!floors.Count()) {
        return;
    }

    CPathContactMaker* maker = new CPathContactMaker(x, y, tree, ground, border, floors, sight);
    TSGrowableArray<const CPathObjectDef*> buildings;

    for (CPathFloor* floor = floors.Head(); floor; floor = floors.Next(floor)) {
        const CPathObjectDef* building = floor->GetBuilding();
        uint32_t known = 0;

        while (known < buildings.Count() && buildings[known] != building) {
            known++;
        }

        if (building && known == buildings.Count()) {
            *buildings.New() = building;
        }
    }

    maker->AddState(nullptr, contacts);

    for (uint32_t i = 0; i < buildings.Count(); i++) {
        maker->AddState(buildings[i], contacts);
    }

    if (buildings.Count()) {
        qsort(contacts.Ptr(), contacts.Count(), sizeof(PATHCONTACT), CompareContacts);
    }

    delete maker;
}
