#ifndef WOW_TOOLS_MAKEPATHING_PATHTILE_H
#define WOW_TOOLS_MAKEPATHING_PATHTILE_H

// A tile and its PM4, made in two steps: its floors, which hang on nothing but the tile, then all that needs its
// neighbors.

#include <cstdint>
#include "PathArea.h"
#include "PathContacts.h"
#include "PathFile.h"
#include "PathFloorList.h"
#include "PathObjectDef.h"
#include "PathResources.h"
#include "PathTerrain.h"

// How far past its border a tile looks at its neighbors' floors: more than the yard that a search looks round one
static const float PATHTILE_BORDER_REACH = 2.0f;

class CPathTile {
    public:
    const int32_t m_x;
    const int32_t m_y;

    CPathTile(int32_t x, int32_t y) : m_x(x), m_y(y) {
    }

    ~CPathTile();
    CPathTile(const CPathTile&) = delete;
    CPathTile& operator=(const CPathTile&) = delete;

    // First the objects: of an ADT, all of them, and its ground; or the WMO that a map consists of. A missing model
    // leaves its object out. False when the ADT is broken, which is reported.
    bool SetArea(CPathResources& resources, CPathArea& area);
    void AddMapObjDef(CPathResources& resources, const char* name, const SMMapObjDef& def);
    // The floors of all objects in one list, cut by one another
    void MakeFloors();

    // neighbors: [row + 1][column + 1] around the tile, null for a missing one; with their floors. Reports why when it
    // returns false.
    bool MakeFile(const CPathTile* const (&neighbors)[3][3], CPathFile& file);
    // What no neighbor needs
    void DropGround();

    bool HasFloors() const {
        return this->m_floors && this->m_floors->Count();
    }

    // Whether there are places with more floors than a search finds
    bool IsCrowded() const {
        return this->m_isCrowded;
    }

    private:
    TSGrowableArray<CPathObjectDef*> m_objectDefs; // MDDF's, then MODF's; those without a model are not in it
    TSGrowableArray<PATHBUILDING> m_buildings;
    CAaBox m_box; // of all its objects
    CPathFloorList* m_floors = nullptr;
    PATHTERRAIN* m_terrain = nullptr; // null without ground
    PATHGROUND* m_ground = nullptr;
    PATHGROUNDEDGES* m_groundEdges = nullptr;
    bool m_isCrowded = false;

    void AddMapObj(CPathResources& resources, const char* name, const SMMapObjDef& def, bool isBuilding, uint32_t state);
    void SetBox();
    void AddFloor(CPathFloor* floor);
    void AddModelFloors(const CPathObjectDef* objectDef);
    void AddMapObjFloors(const CPathObjectDef* objectDef);
    bool ClipToTile(CPathPolygon& polygon) const;
    bool IsNear(const CPathFloor* floor) const;
    bool SetGround(const CPathTile* const (&neighbors)[3][3], CPathFile& file);
    void SetBuildings(CPathFile& file) const;
};

#endif
