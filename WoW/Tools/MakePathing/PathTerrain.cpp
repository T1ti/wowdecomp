#include "PathTerrain.h"
#include <cfloat>
#include <cmath>
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "PathingRules.h"
#include "PathPolygon.h"
#include "WoW/Source/WorldClient/CMapChunk.h"

static const int32_t CELLS = PATHCELLS_PER_AREA_AXIS;
static const int32_t CHUNK_CELLS = PATHCELLS_PER_CHUNK_AXIS;

// ---- The ground

// The vertices of an ADT cell: a and b the first row's, c and d the second's, m the inner one
enum ADTCELL_VERTEX {
    ADTCELL_VERTEX_A,
    ADTCELL_VERTEX_B,
    ADTCELL_VERTEX_C,
    ADTCELL_VERTEX_D,
    ADTCELL_VERTEX_M,
};

static void GetAdtCell(const PATHTERRAIN& terrain, int32_t row, int32_t column, float (&heights)[5]) {
    heights[ADTCELL_VERTEX_A] = terrain.outer[row][column];
    heights[ADTCELL_VERTEX_B] = terrain.outer[row][column + 1];
    heights[ADTCELL_VERTEX_C] = terrain.outer[row + 1][column];
    heights[ADTCELL_VERTEX_D] = terrain.outer[row + 1][column + 1];
    heights[ADTCELL_VERTEX_M] = terrain.inner[row][column];
}

void MakePathGround(const PATHTERRAIN& terrain, PATHGROUND& ground) {
    // Every other point of a 5 x 5 lattice over an ADT cell, in rows, each the middle of two vertices. The bake takes b
    // for another vertex in three of them (marked): the third row starts with b c for a c, the fourth has b m for c m,
    // the last b d for c d. So the ground of six of the 16 cells is not the terrain's, and liquid, cover and contacts
    // all go by it.
    static const uint8_t s_points[13][4] = {
        { 0, 0, ADTCELL_VERTEX_A, ADTCELL_VERTEX_A }, { 0, 2, ADTCELL_VERTEX_A, ADTCELL_VERTEX_B }, { 0, 4, ADTCELL_VERTEX_B, ADTCELL_VERTEX_B },
        { 1, 1, ADTCELL_VERTEX_A, ADTCELL_VERTEX_M }, { 1, 3, ADTCELL_VERTEX_B, ADTCELL_VERTEX_M },
        { 2, 0, ADTCELL_VERTEX_B, ADTCELL_VERTEX_C }, // sic
        { 2, 2, ADTCELL_VERTEX_M, ADTCELL_VERTEX_M }, { 2, 4, ADTCELL_VERTEX_B, ADTCELL_VERTEX_D },
        { 3, 1, ADTCELL_VERTEX_B, ADTCELL_VERTEX_M }, // sic
        { 3, 3, ADTCELL_VERTEX_D, ADTCELL_VERTEX_M },
        { 4, 0, ADTCELL_VERTEX_C, ADTCELL_VERTEX_C },
        { 4, 2, ADTCELL_VERTEX_B, ADTCELL_VERTEX_D }, // sic
        { 4, 4, ADTCELL_VERTEX_D, ADTCELL_VERTEX_D },
    };

    for (int32_t row = 0; row < AREA_CELLS; row++) {
        for (int32_t column = 0; column < AREA_CELLS; column++) {
            float heights[5];
            float lattice[5][5] = {};
            GetAdtCell(terrain, row, column, heights);

            for (uint32_t i = 0; i < ARRSIZE(s_points); i++) {
                const uint8_t (&point)[4] = s_points[i];
                lattice[point[0]][point[1]] = (heights[point[2]] + heights[point[3]]) * 0.5f;
            }

            // A cell has the mean of the two points among its corners.
            for (int32_t i = 0; i < PATHCELLS_PER_ADT_CELL; i++) {
                for (int32_t j = 0; j < PATHCELLS_PER_ADT_CELL; j++) {
                    bool even = ((i + j) & 1) == 0;
                    float first = even ? lattice[i][j] : lattice[i][j + 1];
                    float second = even ? lattice[i + 1][j + 1] : lattice[i + 1][j];
                    ground.height[row * PATHCELLS_PER_ADT_CELL + i][column * PATHCELLS_PER_ADT_CELL + j] = (first + second) * 0.5f;
                }
            }
        }
    }
}

// The z of a triangle's normal, whichever way it faces
static float GetSlopeZ(const C3Vector& a, const C3Vector& b, const C3Vector& c) {
    float ux = b.x - a.x;
    float uy = b.y - a.y;
    float uz = b.z - a.z;
    float vx = c.x - a.x;
    float vy = c.y - a.y;
    float vz = c.z - a.z;
    double x = uy * vz - uz * vy;
    double y = uz * vx - ux * vz;
    double z = ux * vy - uy * vx;
    return static_cast<float>(fabs(z / sqrt(x * x + y * y + z * z)));
}

// The four triangles of an ADT cell, by the side they stand on
enum ADTCELL_SIDE {
    ADTCELL_SIDE_TOP,
    ADTCELL_SIDE_RIGHT,
    ADTCELL_SIDE_BOTTOM,
    ADTCELL_SIDE_LEFT,
};

// ---- Squares of cells

float GetTileBorder(int32_t tile, bool isHigh) {
    float low = static_cast<float>(tile) * MD_AREA_POLY_SIZE;
    return isHigh ? low + MD_AREA_POLY_SIZE : low;
}

static int32_t LimitTile(int32_t tile) {
    return tile < 0 ? 0 : tile < MAP_AREAS_PER_AXIS ? tile : MAP_AREAS_PER_AXIS - 1;
}

bool GetTileRange(const CAaBox& box, float reach, PATHTILERANGE& range) {
    // The frame's x runs over the rows of tiles, its y over the columns.
    range.firstX = static_cast<int32_t>(floorf((box.b.y - reach) / MD_AREA_POLY_SIZE));
    range.firstY = static_cast<int32_t>(floorf((box.b.x - reach) / MD_AREA_POLY_SIZE));
    range.lastX = static_cast<int32_t>(floorf((box.t.y + reach) / MD_AREA_POLY_SIZE));
    range.lastY = static_cast<int32_t>(floorf((box.t.x + reach) / MD_AREA_POLY_SIZE));

    if (range.lastX < 0 || range.lastY < 0 || range.firstX >= MAP_AREAS_PER_AXIS || range.firstY >= MAP_AREAS_PER_AXIS) {
        return false;
    }

    range.firstX = LimitTile(range.firstX);
    range.firstY = LimitTile(range.firstY);
    range.lastX = LimitTile(range.lastX);
    range.lastY = LimitTile(range.lastY);
    return true;
}

void GetCellRange(int32_t tile, int32_t first, int32_t size, float& low, float& high) {
    static const float s_chunkSize = static_cast<float>(PATH_AREA_SIZE / MAP_CHUNKS_PER_AREA_AXIS);
    int32_t chunk = first / CHUNK_CELLS;
    int32_t start = chunk * CHUNK_CELLS;
    low = static_cast<float>(tile) * MD_AREA_POLY_SIZE + static_cast<float>(chunk) * s_chunkSize;
    high = low + s_chunkSize;

    for (int32_t half = CHUNK_CELLS / 2; half >= size; half /= 2) {
        float middle = (low + high) * 0.5f;

        if (first >= start + half) {
            low = middle;
            start += half;
        } else {
            high = middle;
        }
    }
}

float GetCellCenter(int32_t tile, int32_t cell, int32_t first, int32_t size) {
    static const float s_cellSize = static_cast<float>(PATH_AREA_SIZE / CELLS);
    float low;
    float high;
    GetCellRange(tile, first, size, low, high);
    return low + static_cast<float>(cell - first) * s_cellSize + s_cellSize * 0.5f;
}

struct PATHSQUARE {
    int32_t row; // its first cell
    int32_t column;
    int32_t size;
    CAaBox box; // from its lowest ground to PATH_ROOM over its highest
};

// ---- The tile's cells

struct PATHCELLMAP {
    // What is known of a cell before the cover
    enum FLAGS : uint8_t {
        FLAG_DEEP = 0x01, // under liquid that is swum in
        FLAG_STEEP_SQUARE = 0x02, // one of the two triangles in its square of 2 x 2 cells is steep
        FLAG_STEEP = 0x04, // the triangle under it is
        FLAG_CLOSED = 0x08, // a hole or an impassable chunk
        // The cover's
        FLAG_WMO = 0x10,
        FLAG_M2 = 0x20,
        FLAG_SPLIT = 0x40, // the cover decided cell by cell
    };

    uint8_t flags[CELLS][CELLS];

    bool HasAny(const PATHSQUARE& square, uint8_t mask) const {
        for (int32_t row = square.row; row < square.row + square.size; row++) {
            for (int32_t column = square.column; column < square.column + square.size; column++) {
                if (this->flags[row][column] & mask) {
                    return true;
                }
            }
        }

        return false;
    }

    bool HasAll(const PATHSQUARE& square, uint8_t mask) const {
        for (int32_t row = square.row; row < square.row + square.size; row++) {
            for (int32_t column = square.column; column < square.column + square.size; column++) {
                if (!(this->flags[row][column] & mask)) {
                    return false;
                }
            }
        }

        return true;
    }
};

// A vertex of the terrain; row and column of the ADT's cells. Far from the world's corner a coordinate has steps of up to
// 2 mm, which decide triangles near the limit.
static C3Vector GetTerrainVertex(int32_t x, int32_t y, float row, float column, float height) {
    return C3Vector(static_cast<float>(y) * MD_AREA_POLY_SIZE + row * SMOLTILE_SIZE, static_cast<float>(x) * MD_AREA_POLY_SIZE + column * SMOLTILE_SIZE, height);
}

static void SetCellFlags(int32_t x, int32_t y, const PATHTERRAIN& terrain, const PATHGROUND& ground, PATHCELLMAP& map) {
    for (int32_t row = 0; row < AREA_CELLS; row++) {
        for (int32_t column = 0; column < AREA_CELLS; column++) {
            float heights[5];
            GetAdtCell(terrain, row, column, heights);
            float top = static_cast<float>(row);
            float left = static_cast<float>(column);
            C3Vector a = GetTerrainVertex(x, y, top, left, heights[ADTCELL_VERTEX_A]);
            C3Vector b = GetTerrainVertex(x, y, top, left + 1.0f, heights[ADTCELL_VERTEX_B]);
            C3Vector c = GetTerrainVertex(x, y, top + 1.0f, left, heights[ADTCELL_VERTEX_C]);
            C3Vector d = GetTerrainVertex(x, y, top + 1.0f, left + 1.0f, heights[ADTCELL_VERTEX_D]);
            C3Vector m = GetTerrainVertex(x, y, top + 0.5f, left + 0.5f, heights[ADTCELL_VERTEX_M]);
            bool steep[4];
            steep[ADTCELL_SIDE_TOP] = GetSlopeZ(a, b, m) < PATH_WALKABLE_Z;
            steep[ADTCELL_SIDE_RIGHT] = GetSlopeZ(b, d, m) < PATH_WALKABLE_Z;
            steep[ADTCELL_SIDE_BOTTOM] = GetSlopeZ(d, c, m) < PATH_WALKABLE_Z;
            steep[ADTCELL_SIDE_LEFT] = GetSlopeZ(c, a, m) < PATH_WALKABLE_Z;

            bool impassable = (terrain.chunkFlags[row / TERRAIN_TILES_PER_CHUNK_AXIS][column / TERRAIN_TILES_PER_CHUNK_AXIS] & SMChunk::IMPASSABLE) != 0;
            bool closed = terrain.holes[row][column] || impassable;

            for (int32_t i = 0; i < PATHCELLS_PER_ADT_CELL; i++) {
                for (int32_t j = 0; j < PATHCELLS_PER_ADT_CELL; j++) {
                    int32_t cellRow = row * PATHCELLS_PER_ADT_CELL + i;
                    int32_t cellColumn = column * PATHCELLS_PER_ADT_CELL + j;
                    uint8_t flags = closed ? PATHCELLMAP::FLAG_CLOSED : 0;

                    // A cell on a diagonal has the steeper one of its two triangles.
                    if ((steep[ADTCELL_SIDE_TOP] && i <= j && i <= 3 - j) || (steep[ADTCELL_SIDE_RIGHT] && j >= i && j >= 3 - i)
                        || (steep[ADTCELL_SIDE_BOTTOM] && i >= j && i >= 3 - j) || (steep[ADTCELL_SIDE_LEFT] && j <= i && j <= 3 - i)) {
                        flags |= PATHCELLMAP::FLAG_STEEP;
                    }

                    if (steep[i < 2 ? ADTCELL_SIDE_TOP : ADTCELL_SIDE_BOTTOM] || steep[j < 2 ? ADTCELL_SIDE_LEFT : ADTCELL_SIDE_RIGHT]) {
                        flags |= PATHCELLMAP::FLAG_STEEP_SQUARE;
                    }

                    if (terrain.wet[row][column] && terrain.liquidHeight[row][column] - ground.height[cellRow][cellColumn] > PATH_WADE_DEPTH) {
                        flags |= PATHCELLMAP::FLAG_DEEP;
                    }

                    map.flags[cellRow][cellColumn] = flags;
                }
            }
        }
    }
}

// ---- The cover: which cells lie under an object

// The squares are asked from the chunks down. One with an object near it, or whose middle is inside an object, or whose
// ground is not all walkable, is split into four; any other one is open as a whole, whatever stands farther up. What is
// left at the bottom is covered when it is near or inside itself. So a square in the middle of a big roof's shadow is
// open at once or not at all.
class CPathCover {
    public:
    CPathCover(int32_t x, int32_t y, const PATHGROUND& ground, const TSGrowableArray<CPathObjectDef*>& objectDefs, PATHCELLMAP& map);

    void Run();

    private:
    // A placed collision triangle
    struct TRIANGLE {
        C3Vector vertices[3];
        CAaBox box;
        const CPathObjectDef* objectDef;
        bool facesUp;
    };

    // What can matter for a square: handed down from the square around it
    struct CANDIDATES {
        TSGrowableArray<const CPathObjectDef*> mapObjs; // for the rays
        TSGrowableArray<uint32_t> mapObjTriangles; // for what is near
        TSGrowableArray<uint32_t> modelTriangles; // for both; by object, in the order of its file
    };

    int32_t m_x;
    int32_t m_y;
    const PATHGROUND& m_ground;
    PATHCELLMAP& m_map;
    TSGrowableArray<TRIANGLE> m_triangles;
    CANDIDATES m_chunks[MAP_CHUNKS_PER_AREA];
    CANDIDATES m_levels[PATHCELL_TREE_LEVELS];
    CPathPolygon m_polygon; // scratch
    CPathPolygon m_clipped;
    TSGrowableArray<uint16_t> m_faces;
    TSGrowableArray<uint16_t> m_met;

    void AddTriangle(const CPathObjectDef* objectDef, const C3Vector (&vertices)[3], bool facesUp);
    PATHSQUARE MakeSquare(int32_t row, int32_t column, int32_t size) const;
    void Visit(const PATHSQUARE& square, const CANDIDATES& around, int32_t level);
    bool IsNear(const PATHSQUARE& square, const TRIANGLE& triangle, float minHeight);
    bool IsAnyNear(const PATHSQUARE& square, const TSGrowableArray<uint32_t>& triangles, float minHeight);
    bool IsInsideMapObj(const PATHSQUARE& square, const CANDIDATES& candidates);
    bool IsInsideModel(const PATHSQUARE& square, const CANDIDATES& candidates) const;
};

static bool FacesUp(const C3Vector& a, const C3Vector& b, const C3Vector& c) {
    float ux = b.x - a.x;
    float uy = b.y - a.y;
    float vx = c.x - a.x;
    float vy = c.y - a.y;
    return ux * vy - uy * vx > 0.0f;
}

CPathCover::CPathCover(int32_t x, int32_t y, const PATHGROUND& ground, const TSGrowableArray<CPathObjectDef*>& objectDefs, PATHCELLMAP& map)
    : m_x(x), m_y(y), m_ground(ground), m_map(map) {
    for (uint32_t i = 0; i < objectDefs.m_count; i++) {
        const CPathObjectDef* objectDef = objectDefs.m_data[i];
        C3Vector vertices[3];

        // The ground under a destructible building is that of the intact one.
        if (objectDef->m_state) {
            continue;
        }

        if (objectDef->m_mapObj) {
            const TSFixedArray<CPathMapObjGroup>& groups = objectDef->m_mapObj->m_groups;

            for (uint32_t j = 0; j < groups.m_count; j++) {
                const CPathMapObjGroup& group = groups.m_data[j];

                for (uint32_t face = 0; face < group.m_polys.m_count; face++) {
                    if (group.IsCollidable(face)) {
                        for (uint32_t corner = 0; corner < 3; corner++) {
                            vertices[corner] = group.GetVertex(face, corner) * objectDef->m_mat;
                        }

                        this->AddTriangle(objectDef, vertices, false);
                    }
                }
            }

            for (int32_t chunk = 0; chunk < MAP_CHUNKS_PER_AREA; chunk++) {
                *this->m_chunks[chunk].mapObjs.New() = objectDef;
            }
        } else if (!objectDef->m_model->IsNarrow()) {
            const CPathModel* model = objectDef->m_model;

            for (uint32_t first = 0; first < model->m_indices.m_count; first += 3) {
                for (uint32_t corner = 0; corner < 3; corner++) {
                    vertices[corner] = objectDef->PlaceModelVertex(model->m_vertices.m_data[model->m_indices.m_data[first + corner]], true);
                }

                this->AddTriangle(objectDef, vertices, FacesUp(vertices[0], vertices[1], vertices[2]));
            }
        }
    }
}

// The chunk at a distance from the tile's corner, by a wide margin: every square asks again.
static int32_t GetChunk(float distance) {
    static const float s_chunkSize = MD_AREA_POLY_SIZE / MAP_CHUNKS_PER_AREA_AXIS;
    return static_cast<int32_t>(floor(distance / s_chunkSize));
}

void CPathCover::AddTriangle(const CPathObjectDef* objectDef, const C3Vector (&vertices)[3], bool facesUp) {
    CAaBox box = CAaBox::Bounding(vertices, 3);
    float cornerX = GetTileBorder(this->m_y, false);
    float cornerY = GetTileBorder(this->m_x, false);
    int32_t firstRow = GetChunk(box.b.x - cornerX - 0.1f);
    int32_t firstColumn = GetChunk(box.b.y - cornerY - 0.1f);
    int32_t lastRow = GetChunk(box.t.x - cornerX + 0.1f);
    int32_t lastColumn = GetChunk(box.t.y - cornerY + 0.1f);
    uint32_t index = this->m_triangles.Count();
    bool isOnTile = false;

    for (int32_t row = firstRow < 0 ? 0 : firstRow; row <= lastRow && row < MAP_CHUNKS_PER_AREA_AXIS; row++) {
        for (int32_t column = firstColumn < 0 ? 0 : firstColumn; column <= lastColumn && column < MAP_CHUNKS_PER_AREA_AXIS; column++) {
            CANDIDATES& chunk = this->m_chunks[row * MAP_CHUNKS_PER_AREA_AXIS + column];
            *NewElement(objectDef->m_mapObj ? chunk.mapObjTriangles : chunk.modelTriangles) = index;
            isOnTile = true;
        }
    }

    if (isOnTile) {
        TRIANGLE* triangle = NewElement(this->m_triangles);
        memcpy(static_cast<void*>(triangle->vertices), vertices, sizeof(triangle->vertices));
        triangle->box = box;
        triangle->objectDef = objectDef;
        triangle->facesUp = facesUp;
    }
}

PATHSQUARE CPathCover::MakeSquare(int32_t row, int32_t column, int32_t size) const {
    PATHSQUARE square;
    square.row = row;
    square.column = column;
    square.size = size;
    GetCellRange(this->m_y, row, size, square.box.b.x, square.box.t.x);
    GetCellRange(this->m_x, column, size, square.box.b.y, square.box.t.y);
    float lowest = FLT_MAX;
    float highest = -FLT_MAX;

    for (int32_t i = row; i < row + size; i++) {
        for (int32_t j = column; j < column + size; j++) {
            float height = this->m_ground.height[i][j];
            lowest = height < lowest ? height : lowest;
            highest = height > highest ? height : highest;
        }
    }

    square.box.b.z = lowest;
    square.box.t.z = highest + PATH_ROOM;
    return square;
}

// An object covers only what its own box touches: not the ground far under a bridge, a crown or a roof.
static bool IsReached(const PATHSQUARE& square, const CPathObjectDef* objectDef) {
    return square.box.b.z <= objectDef->m_top && square.box.t.z >= objectDef->m_bottom;
}

void CPathCover::Run() {
    for (int32_t row = 0; row < MAP_CHUNKS_PER_AREA_AXIS; row++) {
        for (int32_t column = 0; column < MAP_CHUNKS_PER_AREA_AXIS; column++) {
            this->Visit(this->MakeSquare(row * CHUNK_CELLS, column * CHUNK_CELLS, CHUNK_CELLS), this->m_chunks[row * MAP_CHUNKS_PER_AREA_AXIS + column], 0);
        }
    }
}

void CPathCover::Visit(const PATHSQUARE& square, const CANDIDATES& around, int32_t level) {
    CANDIDATES& candidates = this->m_levels[level];
    candidates.mapObjs.SetCount(0);
    candidates.mapObjTriangles.SetCount(0);
    candidates.modelTriangles.SetCount(0);

    for (uint32_t i = 0; i < around.mapObjs.m_count; i++) {
        const CPathObjectDef* objectDef = around.mapObjs.m_data[i];

        if (objectDef->m_box.IntersectsXY(square.box) && IsReached(square, objectDef)) {
            *candidates.mapObjs.New() = objectDef;
        }
    }

    for (uint32_t i = 0; i < around.mapObjTriangles.m_count; i++) {
        uint32_t index = around.mapObjTriangles.m_data[i];

        if (this->m_triangles[index].box.Intersects(square.box)) {
            *NewElement(candidates.mapObjTriangles) = index;
        }
    }

    for (uint32_t i = 0; i < around.modelTriangles.m_count; i++) {
        uint32_t index = around.modelTriangles.m_data[i];
        const CAaBox& box = this->m_triangles[index].box;

        if (box.IntersectsXY(square.box) && box.t.z >= square.box.b.z) {
            *NewElement(candidates.modelTriangles) = index;
        }
    }

    // Of a square under liquid a WMO near it does not matter, only one that it is inside of; it splits the larger ones.
    if (square.size == 1) {
        uint8_t& flags = this->m_map.flags[square.row][square.column];
        flags |= PATHCELLMAP::FLAG_SPLIT;

        if ((!(flags & PATHCELLMAP::FLAG_DEEP) && this->IsAnyNear(square, candidates.mapObjTriangles, 0.0f)) || this->IsInsideMapObj(square, candidates)) {
            flags |= PATHCELLMAP::FLAG_WMO;
        }

        if (this->IsAnyNear(square, candidates.modelTriangles, COVER_M2_MIN_HEIGHT) || this->IsInsideModel(square, candidates)) {
            flags |= PATHCELLMAP::FLAG_M2;
        }

        return;
    }

    // Whatever the ground, nothing is covered without objects.
    if (!candidates.mapObjs.Count() && !candidates.mapObjTriangles.Count() && !candidates.modelTriangles.Count()) {
        return;
    }

    // Steep or deep ground keeps a square going, but for the smallest, which have one type.
    bool split = square.size > 2 && this->m_map.HasAny(square, PATHCELLMAP::FLAG_DEEP | PATHCELLMAP::FLAG_STEEP_SQUARE);

    split = split || this->IsAnyNear(square, candidates.modelTriangles, COVER_M2_MIN_HEIGHT)
        || ((square.size > 2 || !this->m_map.HasAll(square, PATHCELLMAP::FLAG_DEEP)) && this->IsAnyNear(square, candidates.mapObjTriangles, 0.0f))
        || this->IsInsideModel(square, candidates) || this->IsInsideMapObj(square, candidates);

    if (!split) {
        return;
    }

    int32_t half = square.size / 2;

    for (int32_t row = 0; row < 2; row++) {
        for (int32_t column = 0; column < 2; column++) {
            this->Visit(this->MakeSquare(square.row + row * half, square.column + column * half, half), candidates, level + 1);
        }
    }
}

bool CPathCover::IsAnyNear(const PATHSQUARE& square, const TSGrowableArray<uint32_t>& triangles, float minHeight) {
    for (uint32_t i = 0; i < triangles.m_count; i++) {
        const TRIANGLE& triangle = this->m_triangles[triangles.m_data[i]];

        if (triangle.box.Intersects(square.box) && this->IsNear(square, triangle, minHeight)) {
            return true;
        }
    }

    return false;
}

// Something of the triangle is left in the square's box, and reaches minHeight over its bottom. The sides go round the
// square, then bottom and top. A triangle that lies on a side stays.
bool CPathCover::IsNear(const PATHSQUARE& square, const TRIANGLE& triangle, float minHeight) {
    const CAaBox& box = square.box;
    const C4Plane sides[6] = {
        MakePlane(0.0f, 1.0f, 0.0f, -box.b.y), MakePlane(1.0f, 0.0f, 0.0f, -box.b.x), MakePlane(0.0f, -1.0f, 0.0f, box.t.y),
        MakePlane(-1.0f, 0.0f, 0.0f, box.t.x), MakePlane(0.0f, 0.0f, 1.0f, -box.b.z), MakePlane(0.0f, 0.0f, -1.0f, box.t.z),
    };

    CPathPolygon& polygon = this->m_polygon;
    polygon.SetVertices(3, triangle.vertices);

    for (uint32_t i = 0; i < ARRSIZE(sides); i++) {
        PATHCLIP_RESULT result = ClipPolygon(polygon, sides[i], CLIP_EPSILON, this->m_clipped);

        if (result == PATHCLIP_OUTSIDE) {
            return false;
        }

        if (result == PATHCLIP_CUT) {
            polygon.Swap(this->m_clipped);
        }
    }

    for (uint32_t i = 0; i < polygon.Count(); i++) {
        if (minHeight <= 0.0f || static_cast<double>(polygon[i].z) >= static_cast<double>(box.b.z) + minHeight) {
            return true;
        }
    }

    return false;
}

// The middle of the bottom of the square's box: where its halves meet
static C3Vector GetRayStart(const PATHSQUARE& square) {
    return C3Vector((square.box.b.x + square.box.t.x) * 0.5f, (square.box.b.y + square.box.t.y) * 0.5f, square.box.b.z);
}

// The frame of the ADT's placements: the file's x, height, the file's y
static C3Vector ToPlacementFrame(const C3Vector& p) {
    return C3Vector(p.y, p.z, p.x);
}

// Inside an M2: straight up the first of its triangles is met from behind. Of two at one distance the first of the file
// counts, and one that the ray starts on does not.
bool CPathCover::IsInsideModel(const PATHSQUARE& square, const CANDIDATES& candidates) const {
    // Asked in the frame of the ADT's placements: only there do the terms of NTempest::Intersect's distance add up as
    // the bake's.
    static const uint16_t s_indices[3] = { 0, 1, 2 };
    C3Ray ray;
    ray.origin = ToPlacementFrame(GetRayStart(square));
    ray.dir = C3Vector(0.0f, 1.0f, 0.0f);
    const CPathObjectDef* objectDef = nullptr;
    float nearest = COVER_RAY_LENGTH;
    bool isInside = false;

    for (uint32_t i = 0; i < candidates.modelTriangles.m_count; i++) {
        const TRIANGLE& triangle = this->m_triangles.m_data[candidates.modelTriangles.m_data[i]];

        if (triangle.objectDef != objectDef) {
            if (isInside) {
                return true;
            }

            objectDef = triangle.objectDef;
            nearest = COVER_RAY_LENGTH;
        }

        if (!IsReached(square, objectDef)) {
            continue;
        }

        const C3Vector vertices[3] = { ToPlacementFrame(triangle.vertices[0]), ToPlacementFrame(triangle.vertices[1]), ToPlacementFrame(triangle.vertices[2]) };
        float t;

        if (NTempest::Intersect(ray, vertices, s_indices, &t, nullptr, M2_RAY_TOLERANCE) && t > 0.0f && t < nearest) {
            nearest = t;
            isInside = triangle.facesUp;
        }
    }

    return isInside;
}

// Where a segment crosses a triangle's plane, as a share of its length. The two distances add their terms in different
// orders, as the bake does.
static float GetPlaneCrossing(const C3Vector& a, const C3Vector& b, const C3Vector& c, const C3Segment& segment) {
    C3Vector normal = C3Vector::Cross(b - a, c - a);
    double x = normal.x;
    double y = normal.y;
    double z = normal.z;
    normal = normal * static_cast<float>(1.0 / sqrt(x * x + y * y + z * z));
    float distance = -(normal.y * a.y + normal.z * a.z + normal.x * a.x);
    float start = DotXYZ(normal, segment.start) + distance;
    float end = DotXZY(normal, segment.end) + distance;
    return start / (start - end);
}

// Inside a WMO: the same, in its model. Group by group, of those whose box the ray enters, in the order of the group's
// tree; of two faces at one distance the last counts. A face that stands exactly upright in the model does not face up.
bool CPathCover::IsInsideMapObj(const PATHSQUARE& square, const CANDIDATES& candidates) {
    C3Vector start = GetRayStart(square);
    C3Vector end(start.x, start.y, start.z + COVER_RAY_LENGTH);

    for (uint32_t i = 0; i < candidates.mapObjs.m_count; i++) {
        const CPathObjectDef* objectDef = candidates.mapObjs.m_data[i];
        const TSFixedArray<CPathMapObjGroup>& groups = objectDef->m_mapObj->m_groups;
        C3Segment segment;
        segment.start = objectDef->ToModelForCover(start);
        segment.end = objectDef->ToModelForCover(end);
        // The way up in the model
        C3Ray ray;
        ray.origin = segment.start;
        ray.dir = C3Vector(objectDef->m_invMat.c0, objectDef->m_invMat.c1, objectDef->m_invMat.c2);
        float nearest = 1.0f;
        bool isInside = false;

        for (uint32_t j = 0; j < groups.m_count; j++) {
            const CPathMapObjGroup& group = groups.m_data[j];

            if (!IsSegmentInBox(segment, group.m_box)) {
                continue;
            }

            // The faces met at the nearest distance: one of several leaves counts where it came first.
            this->m_met.SetCount(0);
            group.QueryFaces(segment, this->m_faces);

            for (uint32_t k = 0; k < this->m_faces.Count(); k++) {
                uint16_t face = this->m_faces[k];

                if (!NTempest::Intersect(ray, group.m_vertices.m_data, &group.m_indices.m_data[face * 3], nullptr, nullptr, WMO_RAY_TOLERANCE)) {
                    continue;
                }

                const C3Vector& a = group.GetVertex(face, 0);
                const C3Vector& b = group.GetVertex(face, 1);
                const C3Vector& c = group.GetVertex(face, 2);
                float t = GetPlaneCrossing(a, b, c, segment);

                if (!(t >= 0.0f && t <= nearest)) {
                    continue;
                }

                if (t < nearest) {
                    this->m_met.SetCount(0);
                }

                uint32_t met = 0;

                while (met < this->m_met.Count() && this->m_met[met] != face) {
                    met++;
                }

                if (met == this->m_met.Count()) {
                    *this->m_met.New() = face;
                    nearest = t;
                    isInside = FacesUp(a, b, c);
                }
            }
        }

        if (isInside) {
            return true;
        }
    }

    return false;
}

// ---- The tree

class CPathTreeBuilder {
    public:
    CPathTreeBuilder(const PATHTERRAIN* terrain, const uint8_t (&types)[CELLS][CELLS], PATHTREE& tree) : m_terrain(terrain), m_types(types), m_tree(tree) {
    }

    void Build(uint32_t node, int32_t row, int32_t column, int32_t size);

    private:
    const PATHTERRAIN* m_terrain;
    const uint8_t (&m_types)[CELLS][CELLS];
    PATHTREE& m_tree;

    bool IsUniform(int32_t row, int32_t column, int32_t size) const;
    // The mean over the leaf's ADT cells, times scale, which is applied to every term
    float GetLiquidHeight(int32_t row, int32_t column, int32_t size, double scale) const;
};

bool CPathTreeBuilder::IsUniform(int32_t row, int32_t column, int32_t size) const {
    uint8_t type = this->m_types[row][column];

    for (int32_t i = row; i < row + size; i++) {
        for (int32_t j = column; j < column + size; j++) {
            if (this->m_types[i][j] != type) {
                return false;
            }
        }
    }

    return true;
}

float CPathTreeBuilder::GetLiquidHeight(int32_t row, int32_t column, int32_t size, double scale) const {
    int32_t cells = size > PATHCELLS_PER_ADT_CELL ? size / PATHCELLS_PER_ADT_CELL : 1;
    int32_t firstRow = row / PATHCELLS_PER_ADT_CELL;
    int32_t firstColumn = column / PATHCELLS_PER_ADT_CELL;
    float total = 0.0f;

    for (int32_t i = firstRow; i < firstRow + cells; i++) {
        for (int32_t j = firstColumn; j < firstColumn + cells; j++) {
            total = static_cast<float>(total + scale * this->m_terrain->liquidHeight[i][j]);
        }
    }

    return total / static_cast<float>(cells * cells);
}

void CPathTreeBuilder::Build(uint32_t node, int32_t row, int32_t column, int32_t size) {
    if (this->IsUniform(row, column, size)) {
        uint8_t type = this->m_types[row][column];
        bool liquid = (type & PATHCELL_FLAG_LIQUID) != 0;
        SMPathCell::Leaf leaf = {};
        leaf.type = type;
        // Quarter yards, cut toward 0
        leaf.liquidHeight = liquid ? static_cast<int16_t>(static_cast<int32_t>(this->GetLiquidHeight(row, column, size, 4.0))) : int16_t(-1);
        leaf.firstX = static_cast<uint16_t>(column);
        leaf.firstY = static_cast<uint16_t>(row);
        leaf.lastX = static_cast<uint16_t>(column + size - 1);
        leaf.lastY = static_cast<uint16_t>(row + size - 1);
        this->m_tree.nodes[node].leaf = leaf;
        PATHLEAF* entry = NewElement(this->m_tree.leaves);
        entry->node = node;
        entry->type = type;
        entry->firstX = column;
        entry->firstY = row;
        entry->size = size;
        entry->liquidHeight = liquid ? this->GetLiquidHeight(row, column, size, 1.0) : 0.0f;
        return;
    }

    static const int32_t s_quadrants[4][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } }; // row, column
    int32_t half = size / 2;

    // Each child is followed by all that is under it.
    for (int32_t i = 0; i < 4; i++) {
        uint32_t child = this->m_tree.nodes.Count();
        NewElement(this->m_tree.nodes);
        this->m_tree.nodes[node].children[i] = child;
        this->Build(child, row + s_quadrants[i][0] * half, column + s_quadrants[i][1] * half, half);
    }
}

static uint8_t GetCellType(bool liquid, bool wmo, bool covered, bool steep) {
    if (liquid) {
        return wmo ? PATHCELL_LIQUID_WMO : covered ? PATHCELL_LIQUID_M2 : PATHCELL_LIQUID;
    }

    return covered ? PATHCELL_COVERED : steep ? PATHCELL_STEEP : PATHCELL_WALKABLE;
}

// A square of 2 x 2 cells, one corner of an ADT cell, has one type: liquid where all of it is deep, steep where one of
// its two triangles is. One that the cover split, or with a hole, has a type per cell.
static void MakeCellTypes(const PATHCELLMAP& map, uint8_t (&types)[CELLS][CELLS]) {
    static const uint8_t COVERED = PATHCELLMAP::FLAG_CLOSED | PATHCELLMAP::FLAG_WMO | PATHCELLMAP::FLAG_M2;

    for (int32_t row = 0; row < CELLS; row += 2) {
        for (int32_t column = 0; column < CELLS; column += 2) {
            uint8_t all = map.flags[row][column] & map.flags[row][column + 1] & map.flags[row + 1][column] & map.flags[row + 1][column + 1];
            uint8_t any = map.flags[row][column] | map.flags[row][column + 1] | map.flags[row + 1][column] | map.flags[row + 1][column + 1];
            bool split = (any & (PATHCELLMAP::FLAG_SPLIT | COVERED)) != 0;

            for (int32_t i = row; i < row + 2; i++) {
                for (int32_t j = column; j < column + 2; j++) {
                    uint8_t flags = map.flags[i][j];
                    bool liquid = ((split ? flags : all) & PATHCELLMAP::FLAG_DEEP) != 0;
                    bool steep = (flags & (split ? PATHCELLMAP::FLAG_STEEP : PATHCELLMAP::FLAG_STEEP_SQUARE)) != 0;
                    types[i][j] = GetCellType(liquid, (flags & PATHCELLMAP::FLAG_WMO) != 0, (flags & COVERED) != 0, steep);
                }
            }
        }
    }
}

void MakePathTree(int32_t x, int32_t y, const PATHTERRAIN* terrain, const PATHGROUND* ground, const TSGrowableArray<CPathObjectDef*>& objectDefs, PATHTREE& tree) {
    typedef uint8_t CELLTYPES[CELLS][CELLS];
    TSFixedArray<uint8_t> typeMemory;
    typeMemory.SetCount(sizeof(CELLTYPES));
    CELLTYPES& types = *reinterpret_cast<CELLTYPES*>(typeMemory.Ptr());

    if (terrain) {
        PATHCELLMAP* map = new PATHCELLMAP;
        SetCellFlags(x, y, *terrain, *ground, *map);
        CPathCover* cover = new CPathCover(x, y, *ground, objectDefs, *map);
        cover->Run();
        delete cover;
        MakeCellTypes(*map, types);
        delete map;
    } else {
        memset(types, PATHCELL_COVERED, sizeof(types));
    }

    tree.leaves.SetCount(0);
    tree.nodes.SetCount(MAP_CHUNKS_PER_AREA);
    CPathTreeBuilder builder(terrain, types, tree);

    for (int32_t chunk = 0; chunk < MAP_CHUNKS_PER_AREA; chunk++) {
        builder.Build(chunk, chunk / MAP_CHUNKS_PER_AREA_AXIS * CHUNK_CELLS, chunk % MAP_CHUNKS_PER_AREA_AXIS * CHUNK_CELLS, CHUNK_CELLS);
    }
}
