#ifndef WOW_COMMON_PATHINGDEFS_H
#define WOW_COMMON_PATHINGDEFS_H

// The server's pathing files: PM4, one per map tile, and PD4, one per WMO. docs/PM4.md has the format and the evidence
// for every field; the client reads neither. The chunk names are the files', the names of structures, fields and flags
// are inferred. Shared by the tool that makes the files (WoW/Tools/MakePathing) and the editor's Pathing view
// (WowEdit/Source/App/WowEditPathing.h).
//
// Positions are (HALF_WORLD_SIZE - world x, HALF_WORLD_SIZE - world y, world z) in a PM4, but for contacts, which have
// the ADT placements' (HALF_WORLD_SIZE - world y, world z, HALF_WORLD_SIZE - world x). A PD4's are the WMO's own.

#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Source/Object/GameObject.h"

// Stored byte-reversed, like every IFF tag (SIffChunk).
enum PATHINGTOKEN : uint32_t {
    PATHINGTOKEN_MVER = 0x4D564552, // version
    PATHINGTOKEN_MCRC = 0x4D435243, // later files, PD4: 0 in both samples
    PATHINGTOKEN_MPRL = 0x4D50524C, // SMPathContact
    PATHINGTOKEN_MPRR = 0x4D505252, // SMPathCell
    PATHINGTOKEN_MDBH = 0x4D444248, // number of destructible buildings; for each an MDBI and three MDBF follow
    PATHINGTOKEN_MDBI = 0x4D444249, // the building's unique id (MODF)
    PATHINGTOKEN_MDBF = 0x4D444246, // the WMO of one of its other states
    PATHINGTOKEN_MSHD = 0x4D534844, // SMPathHeader
    PATHINGTOKEN_MSPV = 0x4D535056, // C3Vector: the portals' vertices
    PATHINGTOKEN_MSPI = 0x4D535049, // uint32_t: indices into them
    PATHINGTOKEN_MSCN = 0x4D53434E, // C3Vector: the path graph's points: one per surface, then one per connection
    PATHINGTOKEN_MSLK = 0x4D534C4B, // SMPathLink
    PATHINGTOKEN_MSVT = 0x4D535654, // C3Vector: the surfaces' vertices
    PATHINGTOKEN_MSVI = 0x4D535649, // uint32_t: indices into them
    PATHINGTOKEN_MSUR = 0x4D535552, // SMPathSurface
    PATHINGTOKEN_MDOS = 0x4D444F53, // SMPathBuildingState
    PATHINGTOKEN_MDSF = 0x4D445346, // SMPathBuildingSurface
};

enum PATHINGVERSION : uint32_t {
    PATHINGVERSION_3_3_5 = 0x3010, // the PM4 files of the development map, made between builds 12213 and 12340
    PATHINGVERSION_6_0 = 0x30, // the known PD4 files (Warlords of Draenor); they have an MCRC
};

// What a surface is. Not the bits of a cell (PATHCELL_FLAGS), though both have 0x01 to 0x10: an indoor floor is walkable
// without 0x02, and 0x04 is on level floors too.
enum PATHSURFACE_FLAGS : uint8_t {
    // The WMO group's MOGP flag 0x8000: it counts as outdoors, where one can mount, even when it is indoors (inferred,
    // docs/PM4.md "outdoors"). Every M2 has it.
    PATHSURFACE_MOUNTABLE = 0x01,
    PATHSURFACE_EXTERIOR = 0x02, // of an exterior group, an M2 or the walkable ground
    PATHSURFACE_UNDER_LIQUID = 0x04, // a floor under its own WMO's liquid, where one swims. Not under the terrain's
    PATHSURFACE_WMO = 0x10, // of a tile: a PD4 does not have it, nor the height

    PATHSURFACE_M2 = PATHSURFACE_MOUNTABLE | PATHSURFACE_EXTERIOR,
};

// A cell's type, SMPathCell::type, is made of these.
enum PATHCELL_FLAGS : uint8_t {
    PATHCELL_FLAG_0x01 = 0x01, // every cell: a type of 0 tells an inner node from a leaf
    PATHCELL_FLAG_WALKABLE = 0x02,
    PATHCELL_FLAG_STEEP = 0x04,
    PATHCELL_FLAG_LIQUID = 0x08, // deep enough to swim; the slope of its ground is not told
    PATHCELL_FLAG_CLOSED = 0x10, // no way over the ground: covered by an object, a hole or an impassable chunk. No contacts
    // With 0x08: an object is in the water, but the cell stays open and has contacts, as the water's edge on an iceberg. It
    // is an M2 in every file; a WMO there closes the cell.
    PATHCELL_FLAG_OBSTACLE = 0x20,
};

// The only combinations in the files
enum PATHCELL_TYPE : uint8_t {
    PATHCELL_WALKABLE = PATHCELL_FLAG_0x01 | PATHCELL_FLAG_WALKABLE,
    PATHCELL_STEEP = PATHCELL_FLAG_0x01 | PATHCELL_FLAG_STEEP,
    PATHCELL_LIQUID = PATHCELL_FLAG_0x01 | PATHCELL_FLAG_LIQUID,
    PATHCELL_CLOSED = PATHCELL_FLAG_0x01 | PATHCELL_FLAG_CLOSED,
    PATHCELL_LIQUID_CLOSED = PATHCELL_LIQUID | PATHCELL_FLAG_CLOSED, // by a WMO or a hole
    PATHCELL_LIQUID_OBSTACLE = PATHCELL_LIQUID | PATHCELL_FLAG_OBSTACLE,
};

enum PATHLINK_FLAGS : uint8_t {
    PATHLINK_SHARED_EDGE = 0x01, // both ends of the edge are the target's, no portal
    PATHLINK_COLLINEAR = 0x02, // the target's edge lies in the plane of the surface's
    PATHLINK_GAP = 0x04, // it lies in front of it
    PATHLINK_STEP = 0x08, // with one of the last two: the portal opens over a step
    PATHLINK_BUILDING = 0x10, // both surfaces are of a destructible building

    PATHLINK_KIND_MASK = PATHLINK_SHARED_EDGE | PATHLINK_COLLINEAR | PATHLINK_GAP,
};

// The terrain's grid: 512 cells a tile side.
static const int PATHCELLS_PER_ADT_CELL = 4;
static const int PATHCELLS_PER_CHUNK_AXIS = PATHCELLS_PER_ADT_CELL * TERRAIN_TILES_PER_CHUNK_AXIS;
static const int PATHCELLS_PER_AREA_AXIS = PATHCELLS_PER_CHUNK_AXIS * MAP_CHUNKS_PER_AREA_AXIS;
static const float PATHCELL_SIZE = MD_AREA_POLY_SIZE / PATHCELLS_PER_AREA_AXIS; // yards
static const float OO_COORD_TO_PATHCELL = 0.96f; // of the map's, as OO_COORD_TO_SUBCHUNK

// SMPathSurface::vertexCount and linkCount are a byte.
static const uint32_t PATHSURFACE_MAX_VERTICES = 0xFF;
static const uint32_t PATHSURFACE_MAX_LINKS = 0xFF;
// SMPathRef::index
static const uint32_t PATHSURFACE_MAX_SURFACES = 0x3FFFFFFF;
// SMPathCell::Leaf::firstContact is a word, contactCount a byte.
static const uint32_t PATHCELL_MAX_CONTACTS = 0xFFFF;
static const uint32_t PATHCELL_MAX_LEAF_CONTACTS = 0xFF;

static const uint32_t PATHLINK_NO_PORTAL = 0xFFFFFF;

// SMPathRef::tile of a PD4, which has none
static const uint32_t PATHREF_NO_TILE = 0xFFFFFFFF;

// SMPathRef::type
enum PATHREF_TYPE : uint32_t {
    PATHREF_SURFACE = 2, // the only one in the files: index is a MSUR
};

// As the file's name has its x and y, the other bytes as in PATHREF_NO_TILE
inline uint32_t PathTileId(int32_t x, int32_t y) {
    return 0xFFFF0000 | y << 8 | x;
}

// What links and contacts lead to: eight bytes that both have alike. That index has 30 bits and the rest is a type is
// inferred: SMPathContact::edge has its -1 in 30 bits too.
struct SMPathRef {
    /* 0000 */ uint32_t tile; // PathTileId
    /* 0004 */ uint32_t index : 30;
    uint32_t type : 2; // PATHREF_TYPE
};

// MSHD
struct SMPathHeader {
    /* 0000 */ uint32_t size[3]; // the box of everything placed on the tile, or of the WMO, in whole yards: y, height, x
    /* 000C */ uint32_t unused[5];
};

// MSUR
struct SMPathSurface {
    /* 0000 */ uint8_t flags; // PATHSURFACE_FLAGS
    /* 0001 */ uint8_t vertexCount;
    /* 0002 */ uint8_t linkCount;
    /* 0003 */ uint8_t unused_0003;
    /* 0004 */ C3Vector normal; // normal . p + distance = 0
    /* 0010 */ float distance;
    /* 0014 */ uint32_t firstIndex; // MSVI
    /* 0018 */ uint32_t firstLink; // MSLK
    /* 001C */ float height; // the WMO's height (MODF), 0 of an M2; under liquid the liquid's surface
};

// MSLK
struct SMPathLink {
    /* 0000 */ uint8_t flags; // PATHLINK_FLAGS
    /* 0001 */ uint8_t edge; // of the surface that has the link: from this vertex to the next
    /* 0002 */ uint16_t unused_0002;
    /* 0004 */ uint32_t connection; // its point is MSCN[number of surfaces + connection]
    /* 0008 */ uint32_t firstPortalIndex : 24; // MSPI, or PATHLINK_NO_PORTAL
    uint32_t portalVertexCount : 8;
    /* 000C */ SMPathRef target;
};

// MPRL: where a cell of the ground meets a surface
struct SMPathContact {
    /* 0000 */ SMPathRef target; // of the same tile
    /* 0008 */ C3Vector position;
    /* 0014 */ int32_t edge : 30; // -1 inside the surface
    int32_t unused_0014 : 2; // 0
};

// MPRR: a node of the terrain's quadtree. The first 256 are the tile's chunks, row by row.
struct SMPathCell {
    struct Leaf {
        /* 0000 */ uint16_t firstContact; // MPRL
        /* 0002 */ uint8_t contactCount;
        /* 0003 */ uint8_t type; // PATHCELL_TYPE
        /* 0004 */ int16_t liquidHeight; // in quarter yards, -1 without liquid
        /* 0006 */ uint16_t unused_0006;
        /* 0008 */ uint16_t firstX; // cells, both ends included; x along the file's x, y along its y
        /* 000A */ uint16_t firstY;
        /* 000C */ uint16_t lastX;
        /* 000E */ uint16_t lastY;
    };

    union {
        /* 0000 */ Leaf leaf;
        /* 0000 */ uint32_t children[4]; // (0, 0), (1, 0), (1, 1), (0, 1)
    };

    bool IsLeaf() const {
        return this->leaf.type != 0;
    }
};

// MDOS: a state of a destructible building, whose intact model is the MODF's and whose others are its three MDBF. Entry 0
// is (0, 0).
struct SMPathBuildingState {
    /* 0000 */ uint32_t uniqueId; // MODF
    /* 0004 */ uint32_t state; // DESTRUCTIBLE_STATE
};

// MDSF: a surface of such a state, in the order of the surfaces
struct SMPathBuildingSurface {
    /* 0000 */ uint32_t surface;
    /* 0004 */ uint32_t state; // MDOS
};

static_assert(sizeof(SMPathHeader) == 0x20, "MSHD");
static_assert(sizeof(SMPathSurface) == 0x20, "MSUR");
static_assert(sizeof(SMPathRef) == 0x8, "MSLK, MPRL");
static_assert(sizeof(SMPathLink) == 0x14, "MSLK");
static_assert(sizeof(SMPathContact) == 0x18, "MPRL");
static_assert(sizeof(SMPathCell) == 0x10, "MPRR");

#endif
