#include "PathInputs.h"
#include "PathBuildings.h"
#include "PathMapObj.h"
#include "PathObjectDef.h"
#include "PathTile.h"

// More than a floor's: a box is placed by its corners, not by the vertices in it, and rounded otherwise.
static const float OBJECT_REACH = PATHTILE_BORDER_REACH + 0.5f;

void CPathInputs::AddBox(const CAaBox& box, bool hasFloors) {
    PATHTILERANGE range;

    if (!GetTileRange(box, OBJECT_REACH, range)) {
        return;
    }

    if (range.firstX != this->m_x || range.firstY != this->m_y || range.lastX != this->m_x || range.lastY != this->m_y) {
        *this->m_reaches.New() = range;
    }

    for (int32_t i = 0; i < 9 && hasFloors; i++) {
        this->m_hasFloorsAt[i / 3][i % 3] |= range.IsInside(this->m_x + i % 3 - 1, this->m_y + i / 3 - 1);
    }
}

template <class T>
void CPathInputs::AddObject(const PATHRESOURCEINFO& info, const T& def) {
    for (uint32_t i = 0; i < info.boxes.m_count; i++) {
        this->AddBox(CPathObjectDef::PlaceBox(info.boxes.m_data[i], def), info.hasFloors);
    }
}

void CPathInputs::SetBorders(uint32_t objectsCrc, const PATHGROUNDEDGES* edges) {
    for (int32_t i = 0; i < 9; i++) {
        CPathCrc crc;
        crc.Add(this->m_hasFloorsAt[i / 3][i % 3] ? objectsCrc : 0);

        if (edges) {
            edges->AddTo(crc, i / 3 - 1, i % 3 - 1);
        }

        this->m_borderCrcs[i / 3][i % 3] = crc.Get();
    }
}

PATHAREA_RESULT CPathInputs::Load(CPathResources& resources, const char* map, int32_t x, int32_t y) {
    CPathArea area;
    char name[PATHDATA_MAX_NAME];
    this->m_x = x;
    this->m_y = y;
    PATHAREA_RESULT result = area.Load(map, x, y);

    if (result != PATHAREA_OK) {
        return result;
    }

    CPathCrc objects;
    bool isWhole = true;
    objects.Add(area.m_doodadDefs.m_defs.data, area.m_doodadDefs.m_defs.size);
    objects.Add(area.m_mapObjDefs.m_defs.data, area.m_mapObjDefs.m_defs.size);

    for (uint32_t row = 0; row < area.m_doodadDefs.Count(); row++) {
        if (!area.m_doodadDefs.GetName(row, name)) {
            objects.Add(0);
            isWhole = false;
            continue;
        }

        const PATHRESOURCEINFO& info = resources.GetModelInfo(name);
        objects.Add(info.crc);
        this->AddObject(info, area.m_doodadDefs.Get(row));
    }

    for (uint32_t row = 0; row < area.m_mapObjDefs.Count(); row++) {
        const SMMapObjDef& def = area.m_mapObjDefs.Get(row);

        if (!area.m_mapObjDefs.GetName(row, name)) {
            objects.Add(0);
            isWhole = false;
            continue;
        }

        const PATHRESOURCEINFO& info = resources.GetMapObjInfo(name);
        objects.Add(info.crc);
        this->AddObject(info, def);

        if (!(def.flags & SMMapObjDef::F_DESTROYABLE)) {
            continue;
        }

        PATHBUILDING building;
        PathGetBuildingStates(name, def, building);

        for (uint32_t state = 0; state < ARRSIZE(building.states); state++) {
            objects.Add(building.states[state], sizeof(building.states[state]));

            if (building.states[state][0]) {
                const PATHRESOURCEINFO& stateInfo = resources.GetMapObjInfo(building.states[state]);
                objects.Add(stateInfo.crc);
                this->AddObject(stateInfo, def);
            } else {
                objects.Add(0);
            }
        }
    }

    CPathCrc crc;
    crc.Add(PATH_GENERATOR_VERSION);
    crc.Add(area.m_crc);
    crc.Add(objects.Get());
    this->m_crc = crc.Get();

    // One without all names is broken: its neighbors are made as if it were missing.
    if (!isWhole) {
        return result;
    }

    PATHTERRAIN* terrain = area.TakeTerrain();
    PATHGROUNDEDGES edges;

    if (terrain) {
        PATHGROUND* ground = new PATHGROUND;
        MakePathGround(*terrain, *ground);
        edges.Set(*ground);
        delete ground;
    }

    this->SetBorders(objects.Get(), terrain ? &edges : nullptr);
    delete terrain;
    return result;
}

void CPathInputs::SetMapObj(CPathResources& resources, const CPathMapHeader& header) {
    CPathCrc crc;
    crc.Add(PATH_GENERATOR_VERSION);
    crc.Add(&header.m_mapObjDef, sizeof(header.m_mapObjDef));
    crc.Add(resources.GetMapObjInfo(header.m_mapObjName).crc);
    this->m_crc = crc.Get();
    *this->m_reaches.New() = { 0, 0, MAP_AREAS_PER_AXIS - 1, MAP_AREAS_PER_AXIS - 1 };

    for (int32_t i = 0; i < 9; i++) {
        this->m_borderCrcs[i / 3][i % 3] = this->m_crc;
    }
}
