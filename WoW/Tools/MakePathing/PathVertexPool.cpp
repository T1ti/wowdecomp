#include "PathVertexPool.h"
#include <cmath>
#include <cstring>
#include "PathingRules.h"

CPathVertexHash::CPathVertexHash() {
    memset(this->m_slots, 0xFF, sizeof(this->m_slots));
}

void CPathVertexHash::Add(uint32_t hash) {
    uint32_t& slot = this->m_slots[hash % SLOTS];
    uint32_t index = this->m_next.Count();
    *NewElement(this->m_next) = slot;
    slot = index;
}

CPathVertexPool::CPathVertexPool(CPathFloorTree& tree) : m_tree(tree) {
}

void CPathVertexPool::SetFloor(const CPathFloor* floor) {
    this->m_floor = floor;
    this->m_hasSearched = false;
}

static int32_t GetCell(float value) {
    return static_cast<int32_t>(floor(static_cast<double>(value) / VERTEX_MERGE_DISTANCE));
}

// Of the entries of m_near, that of the floor found first; of one floor's the first
uint32_t CPathVertexPool::FindFirst() {
    if (!this->m_hasSearched) {
        this->m_tree.Find(this->m_floor->m_box, this->m_search);
        this->m_hasSearched = true;
    }

    for (uint32_t i = 0; i < this->m_search.count; i++) {
        uint32_t first = CPathVertexHash::END;

        for (uint32_t j = 0; j < this->m_near.Count(); j++) {
            if (this->m_entries[this->m_near[j]].floor == this->m_search.floors[i] && this->m_near[j] < first) {
                first = this->m_near[j];
            }
        }

        if (first != CPathVertexHash::END) {
            return first;
        }
    }

    return CPathVertexHash::END;
}

uint32_t CPathVertexPool::Add(const C3Vector& vertex) {
    int32_t x = GetCell(vertex.x);
    int32_t y = GetCell(vertex.y);
    int32_t z = GetCell(vertex.z);
    this->m_near.SetCount(0);

    for (int32_t cell = 0; cell < 27; cell++) {
        uint32_t entry = this->m_hash.First(CPathVertexHash::Hash(x + cell % 3 - 1, y + cell / 3 % 3 - 1, z + cell / 9 - 1));

        for (; entry != CPathVertexHash::END; entry = this->m_hash.Next(entry)) {
            const ENTRY& other = this->m_entries.m_data[entry];

            if (other.floor != this->m_floor && fabsf(other.vertex.x - vertex.x) < VERTEX_MERGE_DISTANCE && fabsf(other.vertex.y - vertex.y) < VERTEX_MERGE_DISTANCE
                && fabsf(other.vertex.z - vertex.z) < VERTEX_MERGE_DISTANCE) {
                *this->m_near.New() = entry;
            }
        }
    }

    uint32_t first = this->m_near.Count() ? this->FindFirst() : CPathVertexHash::END;
    ENTRY* entry = NewElement(this->m_entries);
    entry->vertex = vertex;
    entry->floor = this->m_floor;

    if (first != CPathVertexHash::END) {
        entry->place = this->m_entries[first].place;
    } else {
        entry->place = this->m_vertices.Count();
        *NewElement(this->m_vertices) = vertex;
    }

    this->m_hash.Add(CPathVertexHash::Hash(x, y, z));
    return entry->place;
}
