#ifndef WOW_TOOLS_MAKEPATHING_PATHVERTEXPOOL_H
#define WOW_TOOLS_MAKEPATHING_PATHVERTEXPOOL_H

// Vertices nearer than VERTEX_MERGE_DISTANCE on every axis are one: the floors', the portals' and the points of the
// connections, each in a pool of their own.

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "PathFloorTree.h"

// Vertices by the place they are at: finds those of one place without looking at the others.
class CPathVertexHash {
    public:
    static const uint32_t END = 0xFFFFFFFF;

    CPathVertexHash();

    // Of one place: the last vertex added there, then the one before it. Some come from other places too.
    uint32_t First(uint32_t hash) const {
        return this->m_slots[hash % SLOTS];
    }

    uint32_t Next(uint32_t index) const {
        return this->m_next.m_data[index];
    }

    // Vertices are known by their order.
    void Add(uint32_t hash);

    static uint32_t Hash(uint32_t x, uint32_t y, uint32_t z) {
        return x * 0x9E3779B1 ^ y * 0x85EBCA77 ^ z * 0xC2B2AE3D;
    }

    private:
    enum {
        SLOTS = 0x4000 - 3, // a prime
    };

    uint32_t m_slots[SLOTS];
    TSGrowableArray<uint32_t> m_next;
};

class CPathVertexPool {
    public:
    // tree: of all the floors whose vertices will come. Of several vertices near a new one it takes that of the floor
    // that a search with the new one's floor finds first, and none of a floor that this does not find.
    explicit CPathVertexPool(CPathFloorTree& tree);

    // The floor whose vertices come next. They are never merged among themselves.
    void SetFloor(const CPathFloor* floor);
    // The place of a vertex
    uint32_t Add(const C3Vector& vertex);

    const TSGrowableArray<C3Vector>& GetVertices() const {
        return this->m_vertices;
    }

    private:
    // A vertex as it came: later ones are compared with this, not with its place, so near ones can chain.
    struct ENTRY {
        C3Vector vertex;
        uint32_t place;
        const CPathFloor* floor;
    };

    CPathFloorTree& m_tree;
    TSGrowableArray<C3Vector> m_vertices;
    TSGrowableArray<ENTRY> m_entries;
    CPathVertexHash m_hash;
    const CPathFloor* m_floor = nullptr;
    PATHFLOORSEARCH m_search; // of m_floor, when a vertex needed it
    bool m_hasSearched = false;
    TSGrowableArray<uint32_t> m_near;

    uint32_t FindFirst();
};

#endif
