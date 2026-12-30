#ifndef WOW_TOOLS_MAKEPATHING_PATHSIGHT_H
#define WOW_TOOLS_MAKEPATHING_PATHSIGHT_H

// What stands in the way of a straight line: the collision triangles of a model, or of the objects of a tile and its
// neighbors, from both sides. Each object is asked in its model, with NTempest::Intersect.

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Vector.h"

class CPathFloor;
class CPathMapObj;
class CPathObjectDef;

class CPathSight {
    public:
    virtual ~CPathSight() = default;
    // For lines between two floors
    virtual void SetFloors(const CPathFloor* first, const CPathFloor* second) {
    }

    virtual bool IsBlocked(const C3Vector& start, const C3Vector& end) = 0;

    protected:
    TSGrowableArray<uint16_t> m_faces; // those of a group that a line can meet

    // The triangles of a WMO, by points in its model. tolerance: how far past their edges they block.
    // useGroupBoxes: only the groups whose box the line enters.
    bool IsMapObjBlocking(const CPathMapObj* mapObj, const C3Vector& start, const C3Vector& end, float tolerance, bool useGroupBoxes);
};

// For the links of a WMO's own floors
class CPathMapObjSight : public CPathSight {
    public:
    explicit CPathMapObjSight(const CPathMapObj* mapObj) : m_mapObj(mapObj) {
    }

    bool IsBlocked(const C3Vector& start, const C3Vector& end) override;

    private:
    const CPathMapObj* m_mapObj;
};

// For the links and contacts of a tile
class CPathTileSight : public CPathSight {
    public:
    // The objects have to outlive it. One of two tiles, which both list it, is asked once.
    void AddObjects(const TSGrowableArray<CPathObjectDef*>& objects);
    // After the last of them
    void Build();
    // Of destructible buildings only these two block, each in its state; null for none
    void SetBuildings(const CPathObjectDef* first, const CPathObjectDef* second);
    void SetFloors(const CPathFloor* first, const CPathFloor* second) override;
    bool IsBlocked(const C3Vector& start, const C3Vector& end) override;

    private:
    struct ENTRY {
        const CPathObjectDef* objectDef;
        int32_t firstColumn; // the squares its triangles stand in
        int32_t firstRow;
        int32_t lastColumn;
        int32_t lastRow;
    };

    TSGrowableArray<ENTRY> m_entries;
    TSFixedArray<TSGrowableArray<uint32_t> > m_squares; // the entries by squares of the ground
    int32_t m_columns = 0;
    int32_t m_rows = 0;
    C3Vector m_corner;
    const CPathObjectDef* m_buildings[2] = {};

    int32_t GetColumn(float x) const;
    int32_t GetRow(float y) const;
    bool IsThere(const CPathObjectDef* objectDef) const;
    bool IsModelBlocking(const CPathObjectDef* objectDef, const C3Vector& start, const C3Vector& end) const;
};

#endif
