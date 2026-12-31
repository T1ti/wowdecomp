#ifndef WOW_TOOLS_MAKEPATHING_PATHAREA_H
#define WOW_TOOLS_MAKEPATHING_PATHAREA_H

// The map's files, as far as the bake needs them: a WDT, and the ADT of an area (a tile), as CMap and CMapArea read
// them.

#include <cstdint>
#include "PathData.h"
#include "WoW/Common/IffFile.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/WorldClient/CMap.h"

static const int32_t AREA_CELLS = TERRAIN_TILES_PER_CHUNK_AXIS * MAP_CHUNKS_PER_AREA_AXIS; // 128 ADT cells a side

// The ground. Rows run along world -x (the file's y), columns along world -y (its x).
struct PATHTERRAIN {
    float outer[AREA_CELLS + 1][AREA_CELLS + 1];
    float inner[AREA_CELLS][AREA_CELLS];
    bool holes[AREA_CELLS][AREA_CELLS];
    uint32_t chunkFlags[MAP_CHUNKS_PER_AREA_AXIS][MAP_CHUNKS_PER_AREA_AXIS]; // SMChunk::flags
    bool wet[AREA_CELLS][AREA_CELLS];
    // A wet cell's: the mean of its vertices, but for those whose own cell (the one they are the first vertex of) is
    // dry. A vertex on a chunk's far sides always counts.
    float liquidHeight[AREA_CELLS][AREA_CELLS];
};

enum PATHAREA_RESULT {
    PATHAREA_OK,
    PATHAREA_MISSING,
    PATHAREA_BROKEN, // reported
};

// The rows of MODF or MDDF with their names
template <class T>
class CPathDefs {
    public:
    IFFCHUNK m_names; // MWMO, MMDX
    IFFCHUNK m_nameOffsets; // MWID, MMID
    IFFCHUNK m_defs;

    uint32_t Count() const {
        return this->m_defs.size / sizeof(T);
    }

    const T& Get(uint32_t row) const {
        return *this->m_defs.Get<T>(row * sizeof(T));
    }

    // Its name as SFile and the PD4s have it: an M2's with .m2, whatever the ADT says. False without one
    bool GetName(uint32_t row, char* name) const;
};

class CPathArea {
    public:
    CPathDefs<SMMapObjDef> m_mapObjDefs;
    CPathDefs<SMDoodadDef> m_doodadDefs;
    uint32_t m_crc = 0; // of its files

    CPathArea() = default;
    ~CPathArea();

    // An ADT of 3.3.5, or a later one split into a root and an _obj0
    PATHAREA_RESULT Load(const char* map, int32_t x, int32_t y);
    // Null without a root file (only the split ADTs of the development map have none), or when it is broken
    PATHTERRAIN* TakeTerrain();

    private:
    CPathData m_root;
    CPathData m_objects; // _obj0
    PATHTERRAIN* m_terrain = nullptr;

    bool ReadChunks(const CPathData& file, IFFCHUNK* mcnks, uint32_t& mcnkCount, IFFCHUNK& mh2o);
};

class CPathMapHeader {
    public:
    bool m_tiles[MAP_AREAS_PER_AXIS][MAP_AREAS_PER_AXIS] = {}; // [y][x]
    // A map that is one WMO and has no tiles: an instance
    bool m_hasMapObj = false;
    char m_mapObjName[PATHDATA_MAX_NAME] = {};
    SMMapObjDef m_mapObjDef; // moved to where an ADT has its rows
    uint32_t m_crc = 0;

    bool Load(const char* map);
};

#endif
