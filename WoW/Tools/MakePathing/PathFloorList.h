#ifndef WOW_TOOLS_MAKEPATHING_PATHFLOORLIST_H
#define WOW_TOOLS_MAKEPATHING_PATHFLOORLIST_H

// The floors of a WMO, or of a tile: both are made by the same steps. A WMO goes through them once in its own space
// (CPathMapObj), a tile, made of its objects' floors, once more (CPathTile).
//
// The order of the list is that of a Storm list that is changed while it is walked: a joined floor takes the place of
// the first of its two, the parts of a cut one go to the head, where the walk does not come any more.

#include <cstdint>
#include "PathCutMath.h"
#include "PathFloor.h"
#include "PathFloorTree.h"

class CPathFloorList {
    public:
    // joinMask: the PATHSURFACE_FLAGS that two floors have to share to be joined; version: whose cut it has
    CPathFloorList(CPathFloorTree::KIND kind, const CAaBox& box, uint8_t joinMask, PATHTOOL_VERSION version);
    ~CPathFloorList();

    // Takes the floor.
    void Add(CPathFloor* floor);
    void Delete(CPathFloor* floor);

    // From loose triangles to floors with their planes and points: merge, cut, merge, finish
    void Make();
    // One vertex for those that are near. A floor with less than 3 left goes, and the links to it; the others get their
    // place in the file.
    void MakeSurfaces();

    CPathFloor* Head() const {
        return this->m_floors.Head();
    }

    CPathFloor* Next(CPathFloor* floor) const {
        return this->m_floors.Next(floor);
    }

    uint32_t Count() const {
        return this->m_count;
    }

    CPathFloorTree& GetTree() {
        return this->m_tree;
    }

    private:
    TSList<CPathFloor> m_floors;
    uint32_t m_count = 0;
    CPathFloorTree m_tree;
    PATHFLOORSEARCH m_search;
    uint8_t m_joinMask;
    CPathCutMath m_cutMath;

    // Each floor in turn takes in neighbors with a common edge while the polygon stays flat and convex.
    void Merge();
    // Takes from the floors what has less than PATH_ROOM under another one.
    void Cut();
    // FinishPolygon for all; what is no floor any more goes.
    void Finish();
    void Link(CPathFloor* floor, uint32_t linkType, CPathFloor* other);
    bool RemoveDoubleVertices(CPathFloor* floor);
    CPathFloor* FindPartner(const CPathFloor* receiver, CPathPolygon& joined);
    bool CutFloor(CPathFloor* floor);
};

#endif
