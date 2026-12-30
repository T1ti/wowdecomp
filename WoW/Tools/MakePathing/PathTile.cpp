#include "PathTile.h"
#include <cfloat>
#include "PathBuildings.h"
#include "PathFloorLinks.h"
#include "PathingRules.h"
#include "PathSight.h"

// Floors join over objects, and whatever PATHSURFACE_0x01 is.
static const uint8_t TILE_JOIN_MASK = PATHSURFACE_EXTERIOR | PATHSURFACE_UNDER_LIQUID;
// Past a tile's border, more than the yard that a search looks round a floor
static const float BORDER_REACH = 2.0f;

CPathTile::~CPathTile() {
    delete this->m_floors;
    delete this->m_groundEdges;
    this->DropGround();

    for (uint32_t i = 0; i < this->m_objectDefs.Count(); i++) {
        delete this->m_objectDefs[i];
    }
}

void CPathTile::DropGround() {
    delete this->m_terrain;
    delete this->m_ground;
    this->m_terrain = nullptr;
    this->m_ground = nullptr;
}

// ---- Objects

void CPathTile::AddMapObj(CPathResources& resources, const char* name, const SMMapObjDef& def, bool isBuilding, uint32_t state) {
    CPathMapObj* mapObj = resources.GetMapObj(name);

    if (mapObj) {
        CPathObjectDef* objectDef = new CPathObjectDef(resources, mapObj, def);
        objectDef->m_isBuilding = isBuilding;
        objectDef->m_state = state;
        *this->m_objectDefs.New() = objectDef;
    }
}

void CPathTile::AddMapObjDef(CPathResources& resources, const char* name, const SMMapObjDef& def) {
    if (!(def.flags & SMMapObjDef::F_DESTROYABLE)) {
        this->AddMapObj(resources, name, def, false, 0);
        return;
    }

    // In each state it stands where the intact one does.
    PATHBUILDING* building = this->m_buildings.New();
    building->uniqueId = def.uniqueId;
    PathGetBuildingStates(name, *building);
    this->AddMapObj(resources, name, def, true, 0);

    for (uint32_t i = 0; i < ARRSIZE(building->states); i++) {
        if (building->states[i][0]) {
            this->AddMapObj(resources, building->states[i], def, true, i + 1);
        }
    }
}

bool CPathTile::SetArea(CPathResources& resources, CPathArea& area) {
    char name[PATHDATA_MAX_NAME];

    for (uint32_t i = 0; i < area.m_doodadDefs.Count(); i++) {
        if (!area.m_doodadDefs.GetName(i, name)) {
            PathReport("tile %d_%d: row %u of MDDF has no name", this->m_x, this->m_y, i);
            return false;
        }

        CPathModel* model = resources.GetModel(name);

        if (model) {
            *this->m_objectDefs.New() = new CPathObjectDef(resources, model, area.m_doodadDefs.Get(i));
        }
    }

    for (uint32_t i = 0; i < area.m_mapObjDefs.Count(); i++) {
        if (!area.m_mapObjDefs.GetName(i, name)) {
            PathReport("tile %d_%d: row %u of MODF has no name", this->m_x, this->m_y, i);
            return false;
        }

        this->AddMapObjDef(resources, name, area.m_mapObjDefs.Get(i));
    }

    this->m_terrain = area.TakeTerrain();

    if (this->m_terrain) {
        this->m_ground = new PATHGROUND;
        this->m_groundEdges = new PATHGROUNDEDGES;
        MakePathGround(*this->m_terrain, *this->m_ground);
        this->m_groundEdges->Set(*this->m_ground);
    }

    return true;
}

// Of everything placed on the tile, clipped to it: the root of every search on the tile, and MSHD's size. The whole tile
// and no height without objects.
void CPathTile::SetBox() {
    const C3Vector low(GetTileBorder(this->m_y, false), GetTileBorder(this->m_x, false), 0.0f);
    const C3Vector high(GetTileBorder(this->m_y, true), GetTileBorder(this->m_x, true), 0.0f);
    this->m_box = CAaBox(low, high);

    for (uint32_t i = 0; i < this->m_objectDefs.Count(); i++) {
        const CAaBox& box = this->m_objectDefs[i]->m_box;
        this->m_box = i ? this->m_box | box : box;
    }

    this->m_box.b.x = this->m_box.b.x < low.x ? low.x : this->m_box.b.x;
    this->m_box.b.y = this->m_box.b.y < low.y ? low.y : this->m_box.b.y;
    this->m_box.t.x = this->m_box.t.x > high.x ? high.x : this->m_box.t.x;
    this->m_box.t.y = this->m_box.t.y > high.y ? high.y : this->m_box.t.y;
}

// ---- Floors

static bool HasVertex(const CPathPolygon& polygon, const C3Vector& vertex) {
    for (uint32_t i = 0; i < polygon.Count(); i++) {
        if (polygon[i] == vertex) {
            return true;
        }
    }

    return false;
}

// The part of a floor on the tile. A corner near a border is on it and stays where it is, also outside.
bool CPathTile::ClipToTile(CPathPolygon& polygon) const {
    // Round the square
    const C4Plane planes[4] = {
        MakePlane(1.0f, 0.0f, 0.0f, -GetTileBorder(this->m_y, false)),
        MakePlane(0.0f, -1.0f, 0.0f, GetTileBorder(this->m_x, true)),
        MakePlane(-1.0f, 0.0f, 0.0f, GetTileBorder(this->m_y, true)),
        MakePlane(0.0f, 1.0f, 0.0f, -GetTileBorder(this->m_x, false)),
    };

    CPathPolygon clipped;
    bool isClipped = false;

    for (uint32_t i = 0; i < ARRSIZE(planes); i++) {
        const C4Plane& plane = planes[i];
        PATHCLIP_RESULT result = ClipPolygon(polygon, plane, CLIP_EPSILON, clipped);

        if (result == PATHCLIP_INSIDE) {
            continue;
        }

        if (result != PATHCLIP_CUT) {
            return false;
        }

        // The new corners are on the border, whatever the rounding.
        for (uint32_t j = 0; j < clipped.Count(); j++) {
            if (!HasVertex(polygon, clipped[j])) {
                (plane.n.x != 0.0f ? clipped[j].x : clipped[j].y) = plane.n.x + plane.n.y > 0.0f ? -plane.d : plane.d;
            }
        }

        polygon.Swap(clipped);
        isClipped = true;
    }

    if (!isClipped) {
        return true;
    }

    // Finished like every polygon, but by a loop of its own: each corner is compared with the last one kept, and a
    // short closing edge loses the last corner.
    CPathPolygon left;

    for (uint32_t i = 0; i < polygon.Count(); i++) {
        if (!left.Count() || GetVertexDistance(polygon[i], left[left.Count() - 1]) >= POLYGON_MIN_EDGE) {
            left.AddVertex(polygon[i]);
        }
    }

    while (left.Count() > 1 && GetVertexDistance(left[left.Count() - 1], left[0]) < POLYGON_MIN_EDGE) {
        left.RemoveVertex(left.Count() - 1);
    }

    if (left.Count() < 3 || GetPolygonArea(left) < POLYGON_MIN_AREA) {
        return false;
    }

    // No diagonal of its fan is short either.
    for (uint32_t i = 2; i + 1 < left.Count(); i++) {
        if (GetVertexDistance(left[0], left[i]) < POLYGON_MIN_EDGE) {
            return false;
        }
    }

    polygon.Swap(left);
    return true;
}

// Takes the floor.
void CPathTile::AddFloor(CPathFloor* floor) {
    if (floor->IsWalkable() && this->ClipToTile(floor->m_polygon)) {
        floor->m_tile = 0xFFFF0000 | PathTileId(this->m_x, this->m_y);
        this->m_floors->Add(floor);
    } else {
        delete floor;
    }
}

void CPathTile::AddModelFloors(const CPathObjectDef* objectDef) {
    const CPathModel* model = objectDef->m_model;

    if (model->IsNarrow()) {
        return;
    }

    for (uint32_t i = 0; i < model->m_indices.m_count; i += 3) {
        // Placed corner by corner: one vertex can have two heights a float's step apart.
        CPathFloor* floor = new CPathFloor;

        for (uint32_t corner = 0; corner < 3; corner++) {
            floor->m_polygon.AddVertex(objectDef->PlaceModelVertex(model->m_vertices.m_data[model->m_indices.m_data[i + corner]], corner == 0));
        }

        floor->m_flags = PATHSURFACE_M2;
        floor->m_objectDef = objectDef;

        if (GetPolygonArea(floor->m_polygon) >= M2_MIN_TRIANGLE_AREA) {
            this->AddFloor(floor);
        } else {
            delete floor;
        }
    }
}

void CPathTile::AddMapObjFloors(const CPathObjectDef* objectDef) {
    const CPathFile* source = objectDef->m_mapObj->GetFloors();
    CPathPolygon placed;

    for (uint32_t i = 0; source && i < source->m_surfaces.m_count; i++) {
        const SMPathSurface& surface = source->m_surfaces.m_data[i];
        placed.SetCount(0);

        for (uint32_t j = 0; j < surface.vertexCount; j++) {
            placed.AddVertex(source->m_vertices.m_data[source->m_indices.m_data[surface.firstIndex + j]] * objectDef->m_mat);
        }

        // As triangles from the first corner: a new diagonal can make one too steep.
        for (uint32_t j = 1; j + 1 < placed.Count(); j++) {
            const C3Vector vertices[3] = { placed[0], placed[j], placed[j + 1] };
            CPathFloor* floor = new CPathFloor;
            CPathPolygon whole;
            floor->m_polygon.SetVertices(ARRSIZE(vertices), vertices);
            floor->m_flags = surface.flags | PATHSURFACE_WMO;
            floor->m_objectDef = objectDef;

            if (floor->IsUnderLiquid()) {
                floor->m_liquidHeight = objectDef->m_position.z + surface.height;
            }

            whole = floor->m_polygon;

            if (FinishPolygon(whole, false)) {
                this->AddFloor(floor);
            } else {
                delete floor;
            }
        }
    }
}

void CPathTile::MakeFloors() {
    this->SetBox();
    this->m_floors = new CPathFloorList(CPathFloorTree::KIND_TILE, this->m_box, TILE_JOIN_MASK, PATHTOOL_3_3_5);

    for (uint32_t i = 0; i < this->m_objectDefs.Count(); i++) {
        if (this->m_objectDefs[i]->m_model) {
            this->AddModelFloors(this->m_objectDefs[i]);
        } else {
            this->AddMapObjFloors(this->m_objectDefs[i]);
        }
    }

    this->m_floors->Make();
    this->m_floors->MakeSurfaces();
    this->m_isCrowded = this->m_floors->GetTree().GetFullSearches() != 0;

    for (CPathFloor* floor = this->m_floors->Head(); floor; floor = this->m_floors->Next(floor)) {
        if (floor->IsUnderLiquid()) {
            floor->m_height = floor->m_liquidHeight;
        } else if (floor->m_objectDef->m_mapObj) {
            floor->m_height = floor->m_objectDef->m_position.z;
        }
    }
}

// ---- The file

// Whether a floor of a neighbor is within reach of this tile's
bool CPathTile::IsNear(const CPathFloor* floor) const {
    const CAaBox& box = floor->m_box;
    return box.t.x >= GetTileBorder(this->m_y, false) - BORDER_REACH && box.b.x <= GetTileBorder(this->m_y, true) + BORDER_REACH
        && box.t.y >= GetTileBorder(this->m_x, false) - BORDER_REACH && box.b.y <= GetTileBorder(this->m_x, true) + BORDER_REACH;
}

bool CPathTile::SetGround(const CPathTile* const (&neighbors)[3][3], CPathFile& file) {
    PATHTREE tree;
    MakePathTree(this->m_x, this->m_y, this->m_terrain, this->m_ground, this->m_objectDefs, tree);
    TSGrowableArray<PATHCONTACT> contacts;

    if (this->m_ground) {
        const PATHGROUNDEDGES* edges[3][3];

        for (int32_t i = 0; i < 9; i++) {
            const CPathTile* neighbor = neighbors[i / 3][i % 3];
            edges[i / 3][i % 3] = neighbor ? neighbor->m_groundEdges : nullptr;
        }

        // The contacts see the tile's own objects only.
        PATHGROUNDBORDER border;
        CPathTileSight sight;
        border.Set(*this->m_ground, edges);
        sight.AddObjects(this->m_objectDefs);
        sight.Build();
        MakePathContacts(this->m_x, this->m_y, tree, *this->m_ground, border, *this->m_floors, sight, contacts);
    }

    if (contacts.Count() > PATHCELL_MAX_CONTACTS) {
        PathReport("tile %d_%d: more contacts of ground and floors than a cell can name", this->m_x, this->m_y);
        return false;
    }

    for (uint32_t i = 0; i < contacts.Count(); i++) {
        const PATHCONTACT& contact = contacts[i];
        SMPathCell::Leaf& leaf = tree.nodes[tree.leaves[contact.leaf].node].leaf;

        if (!leaf.contactCount) {
            leaf.firstContact = static_cast<uint16_t>(file.m_contacts.Count());
        }

        if (leaf.contactCount == PATHCELL_MAX_LEAF_CONTACTS) {
            continue;
        }

        leaf.contactCount++;
        SMPathContact* entry = NewElement(file.m_contacts);
        entry->tile = PathTileId(this->m_x, this->m_y);
        entry->unknown_0002 = -1;
        entry->surface = static_cast<uint16_t>(contact.floor->m_surface);
        entry->unknown_0006 = 0x8000;
        entry->position = C3Vector(contact.position.y, contact.position.z, contact.position.x);
        entry->edge = static_cast<int16_t>(contact.edge);
        entry->unknown_0016 = contact.edge < 0 ? 0x3FFF : 0;
    }

    file.m_cells.Add(tree.nodes.Count(), tree.nodes.Ptr());
    return true;
}

// MDBH, and which surfaces are of which state. The states are listed as the surfaces use them.
void CPathTile::SetBuildings(CPathFile& file) const {
    SMPathBuildingState* none = file.m_buildingStates.New();
    none->uniqueId = 0;
    none->state = 0;
    file.m_buildings.Add(this->m_buildings.m_count, this->m_buildings.m_data);

    for (CPathFloor* floor = this->m_floors->Head(); floor; floor = this->m_floors->Next(floor)) {
        const CPathObjectDef* building = floor->GetBuilding();

        if (!building) {
            continue;
        }

        uint32_t state = 1;

        while (state < file.m_buildingStates.Count() && (file.m_buildingStates[state].uniqueId != building->m_uniqueId || file.m_buildingStates[state].state != building->m_state)) {
            state++;
        }

        if (state == file.m_buildingStates.Count()) {
            SMPathBuildingState* entry = file.m_buildingStates.New();
            entry->uniqueId = building->m_uniqueId;
            entry->state = building->m_state;
        }

        SMPathBuildingSurface* surface = NewElement(file.m_buildingSurfaces);
        surface->surface = floor->m_surface;
        surface->state = state;
    }
}

bool CPathTile::MakeFile(const CPathTile* const (&neighbors)[3][3], CPathFile& file) {
    CPathTileSight sight;
    TSGrowableArray<CPathFloor*> borderFloors;
    sight.AddObjects(this->m_objectDefs);

    // By tile, its x first
    for (int32_t i = 0; i < 9; i++) {
        const CPathTile* neighbor = neighbors[i % 3][i / 3];

        if (!neighbor || neighbor == this) {
            continue;
        }

        uint32_t before = borderFloors.Count();

        for (CPathFloor* floor = neighbor->m_floors->Head(); floor; floor = neighbor->m_floors->Next(floor)) {
            if (this->IsNear(floor)) {
                *NewElement(borderFloors) = floor;
            }
        }

        // Only lines to its floors run past its objects.
        if (borderFloors.Count() != before) {
            sight.AddObjects(neighbor->m_objectDefs);
        }
    }

    sight.Build();
    MakeFloorLinks(*this->m_floors, &borderFloors, sight);
    file.m_isTile = true;

    if (!file.SetSurfaces(*this->m_floors, this->m_box)) {
        PathReport("tile %d_%d: more floors than a link can name", this->m_x, this->m_y);
        return false;
    }

    this->SetBuildings(file);
    return this->SetGround(neighbors, file);
}
