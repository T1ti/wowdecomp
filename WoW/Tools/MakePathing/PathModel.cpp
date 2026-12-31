#include "PathModel.h"
#include <cstddef>
#include "Engine/Source/Model2/M2Data.h"
#include "PathData.h"
#include "PathingRules.h"

static_assert(offsetof(M2Data, bounds) == 0xA0 && offsetof(M2Data, collisionBounds) == 0xBC && offsetof(M2Data, collisionIndices) == 0xD8, "MD20");

bool CPathModel::IsNarrow() const {
    // In double precision: a width just under the limit must not round up to it.
    return static_cast<double>(this->m_box.t.x) - this->m_box.b.x < M2_MIN_WIDTH || static_cast<double>(this->m_box.t.y) - this->m_box.b.y < M2_MIN_WIDTH;
}

template <class T>
static bool SetArray(TSFixedArray<T>& array, const CPathData& file, const M2Array<T>& source) {
    if (source.count && (source.offset > file.m_size || source.count > (file.m_size - source.offset) / sizeof(T))) {
        return false;
    }

    array.Set(source.count, reinterpret_cast<const T*>(file.m_data + source.offset));
    return true;
}

bool CPathModel::Load() {
    CPathData file;
    CPathCrc crc;
    this->m_info = PATHRESOURCEINFO();

    if (!file.Load(this->m_name)) {
        PathReport("%s: no such file", this->m_name);
        return false;
    }

    // Only the part of the header up to the collision is read, which every M2 of the version has.
    const M2Data* header = reinterpret_cast<const M2Data*>(file.m_data);

    if (file.m_size < offsetof(M2Data, collisionFaceNormals) || header->magic != M2Data::MAGIC || header->version != M2Data::VERSION) {
        PathReport("%s: not an M2 of version %u", this->m_name, static_cast<uint32_t>(M2Data::VERSION));
        return false;
    }

    this->m_box = header->bounds.m_extent;
    this->m_collisionBox = header->collisionBounds.m_extent;
    bool isSound = SetArray(this->m_indices, file, header->collisionIndices) && SetArray(this->m_vertices, file, header->collisionPositions) && this->m_indices.Count() % 3 == 0;

    for (uint32_t i = 0; isSound && i < this->m_indices.Count(); i++) {
        isSound = this->m_indices[i] < this->m_vertices.Count();
    }

    if (!isSound) {
        PathReport("%s: its collision is broken", this->m_name);
        this->Unload();
        return false;
    }

    if (this->m_indices.Count()) {
        CAaBox& box = *this->m_info.boxes.New();

        for (uint32_t i = 0; i < this->m_indices.Count(); i++) {
            PATHRESOURCEINFO::AddVertex(box, this->m_vertices[this->m_indices[i]], !i);
        }
    }

    crc.Add(file.m_data, file.m_size);
    this->m_info.crc = crc.Get();
    this->m_info.hasFloors = this->m_info.boxes.Count() && !this->IsNarrow();
    this->m_memory = sizeof(CPathModel) + this->m_vertices.Count() * sizeof(C3Vector) + this->m_indices.Count() * sizeof(uint16_t);
    return true;
}

void CPathModel::Unload() {
    this->m_vertices.Clear();
    this->m_indices.Clear();
}
