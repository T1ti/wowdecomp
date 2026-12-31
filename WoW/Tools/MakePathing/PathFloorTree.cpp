#include "PathFloorTree.h"
#include "PathingRules.h"
#include <cstring>

CPathFloorTree::CPathFloorTree(KIND kind, const CAaBox& box) {
    for (int32_t axis = 0; axis < 3; axis++) {
        this->m_cells.low[axis] = static_cast<int32_t>((&box.b.x)[axis]);
        this->m_cells.high[axis] = static_cast<int32_t>((&box.t.x)[axis]);
    }

    this->m_kind = kind;
    this->m_root = this->NewNode(this->m_cells, 0);
}

CPathFloorTree::~CPathFloorTree() {
    DeleteNode(this->m_root);
}

CPathFloorTree::CELLS CPathFloorTree::GetCells(const CAaBox& box) {
    // The margin more, then cut to whole yards toward zero
    CELLS cells;

    for (int32_t axis = 0; axis < 3; axis++) {
        cells.low[axis] = static_cast<int32_t>((&box.b.x)[axis] - FLOOR_SEARCH_MARGIN);
        cells.high[axis] = static_cast<int32_t>((&box.t.x)[axis] + FLOOR_SEARCH_MARGIN);
    }

    return cells;
}

void CPathFloorTree::DeleteNode(NODE* node) {
    if (node && node->axis >= 0) {
        BRANCH* branch = static_cast<BRANCH*>(node);
        DeleteNode(branch->children[0]);
        DeleteNode(branch->children[1]);
        delete branch;
    } else if (node) {
        delete static_cast<LEAF*>(node);
    }
}

CPathFloorTree::NODE* CPathFloorTree::NewNode(const CELLS& cells, int32_t depth) const {
    // The longest axis; of equal ones y before z before x
    static const int32_t s_order[3] = { 1, 2, 0 };
    int32_t axis = s_order[0];

    for (int32_t i = 1; i < 3; i++) {
        if (cells.high[s_order[i]] - cells.low[s_order[i]] > cells.high[axis] - cells.low[axis]) {
            axis = s_order[i];
        }
    }

    int32_t size = cells.high[axis] - cells.low[axis];

    if (this->m_kind == KIND_MODEL ? size <= MODEL_LEAF_SIZE : size <= 0 || depth >= TILE_DEPTH) {
        LEAF* leaf = new LEAF;
        leaf->axis = -1;
        return leaf;
    }

    BRANCH* branch = new BRANCH;
    branch->axis = axis;
    branch->middle = (cells.low[axis] + cells.high[axis]) >> 1;
    branch->children[0] = nullptr;
    branch->children[1] = nullptr;
    return branch;
}

void CPathFloorTree::InsertBelow(BRANCH* branch, uint32_t half, CELLS cells, int32_t depth, uint32_t number) {
    (half ? cells.low : cells.high)[branch->axis] = branch->middle + half;

    if (!branch->children[half]) {
        branch->children[half] = this->NewNode(cells, depth + 1);
    }

    this->Insert(branch->children[half], cells, depth + 1, number);
}

void CPathFloorTree::Insert(NODE* node, const CELLS& cells, int32_t depth, uint32_t number) {
    if (node->axis >= 0) {
        BRANCH* branch = static_cast<BRANCH*>(node);
        const CELLS floorCells = this->m_entries[number].cells;

        if (floorCells.low[branch->axis] <= branch->middle) {
            this->InsertBelow(branch, 0, cells, depth, number);
        }

        if (floorCells.high[branch->axis] > branch->middle) {
            this->InsertBelow(branch, 1, cells, depth, number);
        }

        return;
    }

    // Last, but for one that moved
    TSGrowableArray<uint32_t>& floors = static_cast<LEAF*>(node)->floors;
    uint32_t place = floors.Count();
    TSNewElement(floors);

    for (; place && floors[place - 1] > number; place--) {
        floors[place] = floors[place - 1];
    }

    floors[place] = number;
}

void CPathFloorTree::Erase(NODE* node, uint32_t number) {
    if (node->axis >= 0) {
        BRANCH* branch = static_cast<BRANCH*>(node);
        const CELLS& cells = this->m_entries[number].cells;

        if (cells.low[branch->axis] <= branch->middle) {
            this->Erase(branch->children[0], number);
        }

        if (cells.high[branch->axis] > branch->middle) {
            this->Erase(branch->children[1], number);
        }

        return;
    }

    TSGrowableArray<uint32_t>& floors = static_cast<LEAF*>(node)->floors;
    uint32_t low = 0;

    for (uint32_t high = floors.Count(); low < high;) {
        uint32_t middle = (low + high) / 2;

        if (floors[middle] < number) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    STORM_ASSERT(low < floors.Count() && floors[low] == number);
    floors.m_count--;
    memmove(&floors.m_data[low], &floors.m_data[low + 1], (floors.m_count - low) * sizeof(uint32_t));
}

uint32_t CPathFloorTree::Add(CPathFloor* floor) {
    uint32_t number = this->m_entries.Count();
    ENTRY* entry = TSNewElement(this->m_entries);
    entry->floor = floor;
    entry->cells = GetCells(floor->m_box);
    entry->stamp = 0;
    this->Insert(this->m_root, this->m_cells, 0, number);
    return number;
}

void CPathFloorTree::Remove(uint32_t number) {
    this->Erase(this->m_root, number);
    this->m_entries[number].floor = nullptr;
}

void CPathFloorTree::Move(uint32_t number) {
    ENTRY& entry = this->m_entries[number];
    this->Erase(this->m_root, number);
    entry.cells = GetCells(entry.floor->m_box);
    this->Insert(this->m_root, this->m_cells, 0, number);
}

bool CPathFloorTree::Find(const NODE* node, const CELLS& cells, PATHFLOORSEARCH& search) {
    if (node->axis >= 0) {
        const BRANCH* branch = static_cast<const BRANCH*>(node);

        if (cells.low[branch->axis] <= branch->middle && branch->children[0] && !this->Find(branch->children[0], cells, search)) {
            return false;
        }

        return cells.high[branch->axis] <= branch->middle || !branch->children[1] || this->Find(branch->children[1], cells, search);
    }

    const TSGrowableArray<uint32_t>& floors = static_cast<const LEAF*>(node)->floors;

    for (uint32_t i = 0; i < floors.m_count; i++) {
        ENTRY& entry = this->m_entries.m_data[floors.m_data[i]];

        if (entry.stamp == this->m_stamp) {
            continue;
        }

        if (search.count == PATHFLOORSEARCH::MAX_FLOORS) {
            return false;
        }

        entry.stamp = this->m_stamp;
        search.floors[search.count] = entry.floor;
        search.numbers[search.count++] = floors.m_data[i];
    }

    return true;
}

void CPathFloorTree::Find(const CAaBox& box, PATHFLOORSEARCH& search) {
    search.count = 0;
    this->m_stamp++;

    if (!this->Find(this->m_root, GetCells(box), search)) {
        this->m_fullSearches++;
    }
}

bool CPathFloorTree::HasNewer(const NODE* node, const CELLS& cells, uint32_t number) const {
    if (node->axis < 0) {
        const TSGrowableArray<uint32_t>& floors = static_cast<const LEAF*>(node)->floors;
        return floors.m_count && floors.m_data[floors.m_count - 1] >= number;
    }

    const BRANCH* branch = static_cast<const BRANCH*>(node);
    return (cells.low[branch->axis] <= branch->middle && branch->children[0] && this->HasNewer(branch->children[0], cells, number))
        || (cells.high[branch->axis] > branch->middle && branch->children[1] && this->HasNewer(branch->children[1], cells, number));
}

bool CPathFloorTree::HasNewer(const CAaBox& box, uint32_t number) const {
    return this->HasNewer(this->m_root, GetCells(box), number);
}
