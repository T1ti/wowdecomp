#ifndef WOW_TOOLS_MAKEPATHING_PATHFLOORTREE_H
#define WOW_TOOLS_MAKEPATHING_PATHFLOORTREE_H

// The search that every step takes a floor's neighbors from: the cut, the merges, the links and the vertex pools. A k-d
// tree in whole yards. The first neighbor that will do wins, so the order it finds them in is part of the result.

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "PathFloor.h"

struct PATHFLOORSEARCH {
    // A search finds no more than this; what lies further in the tree is not seen. Verified on the most crowded tile of
    // the development map: the size of the array the results went to, as the client's BspQuery::testFaces (inferred).
    enum {
        MAX_FLOORS = 4096,
    };

    uint32_t count = 0;
    CPathFloor* floors[MAX_FLOORS];
    uint32_t numbers[MAX_FLOORS]; // CPathFloorTree::Add's
};

class CPathFloorTree {
    public:
    // The tree over a WMO is halved until no side of a node is longer than MODEL_LEAF_SIZE, a tile's tree TILE_DEPTH
    // times everywhere.
    enum KIND {
        KIND_MODEL,
        KIND_TILE,
    };

    static const int32_t MODEL_LEAF_SIZE = 2;
    static const int32_t TILE_DEPTH = 8;

    CPathFloorTree(KIND kind, const CAaBox& box);
    ~CPathFloorTree();
    CPathFloorTree(const CPathFloorTree&) = delete;
    CPathFloorTree& operator=(const CPathFloorTree&) = delete;

    // The number that floors are known by here, counted up from 0
    uint32_t Add(CPathFloor* floor);
    void Remove(uint32_t number);
    // The floor has another box now.
    void Move(uint32_t number);

    uint32_t Count() const {
        return this->m_entries.Count();
    }

    // The floors in the leaves that box touches, a yard larger on every side: leaf by leaf, in a leaf in the order they
    // were made, each once.
    void Find(const CAaBox& box, PATHFLOORSEARCH& search);
    // Whether a floor of this number or a later one is in those leaves
    bool HasNewer(const CAaBox& box, uint32_t number) const;

    // How many searches ended at MAX_FLOORS
    uint32_t GetFullSearches() const {
        return this->m_fullSearches;
    }

    private:
    // Whole yards, both ends included
    struct CELLS {
        int32_t low[3];
        int32_t high[3];
    };

    // A big WMO has millions, most of them leaves: they do not keep their cells, which follow from the root's.
    struct NODE {
        int32_t axis; // of the halving, -1 for a leaf
    };

    struct BRANCH : NODE {
        int32_t middle; // the last cell of the low half
        NODE* children[2]; // made when a floor gets there
    };

    struct LEAF : NODE {
        TSGrowableArray<uint32_t> floors; // by number
    };

    struct ENTRY {
        CPathFloor* floor;
        CELLS cells;
        uint32_t stamp; // the last search that found it
    };

    KIND m_kind;
    CELLS m_cells;
    NODE* m_root;
    TSGrowableArray<ENTRY> m_entries; // by number
    uint32_t m_stamp = 0;
    uint32_t m_fullSearches = 0;

    static CELLS GetCells(const CAaBox& box);
    static void DeleteNode(NODE* node);
    NODE* NewNode(const CELLS& cells, int32_t depth) const;
    // node, cells, depth: the place in the tree
    void InsertBelow(BRANCH* branch, uint32_t half, CELLS cells, int32_t depth, uint32_t number);
    void Insert(NODE* node, const CELLS& cells, int32_t depth, uint32_t number);
    void Erase(NODE* node, uint32_t number);
    bool Find(const NODE* node, const CELLS& cells, PATHFLOORSEARCH& search);
    bool HasNewer(const NODE* node, const CELLS& cells, uint32_t number) const;
};

#endif
