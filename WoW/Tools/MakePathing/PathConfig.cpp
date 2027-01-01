#include "PathConfig.h"
#include <cmath>
#include <cstdio>
#include "PathBuildings.h"
#include "PathFloorTree.h"
#include "PathMapObj.h"
#include "PathPolygon.h"
#include "PathTile.h"
#include "PathingRules.h"
#include "WoW/Common/PathingDefs.h"

static void PrintSection(const char* name) {
    printf("%s\n", name);
}

static void Print(const char* name, double value, const char* unit, const char* text) {
    printf("\t%s\t%.7g%s%s\t%s\n", name, value, unit[0] ? " " : "", unit, text);
}

// Of a slope, by the z of its normal or the cosine of its angle
static void PrintAngle(const char* name, double cosine, const char* text) {
    printf("\t%s\t%.4g degrees (cos %.6g)\t%s\n", name, acos(cosine) * (180.0 / 3.14159265358979323846), cosine, text);
}

#define PRINT(name, unit, text) Print(#name, static_cast<double>(name), unit, text)
#define PRINT_ANGLE(name, text) PrintAngle(#name, name, text)

void PathConfigPrint(uint32_t threads) {
    PrintSection("Character");
    PRINT(PATH_ROOM, "yards", "Free height over a floor: what is lower over it cuts it");
    PRINT(PATH_ROOM_OVER_LIQUID, "yards", "Under a WMO's liquid the room ends this far over the surface");
    PRINT(PATH_WADE_DEPTH, "yards", "Deeper water is swum in");
    PRINT_ANGLE(PATH_WALKABLE_Z, "Steepest walkable ground and M2");
    PrintAngle("PATH_WALKABLE_Z (WMO)", CPathMapObj::GetWalkableZ(), "Steepest walkable face of a WMO; depends on the version");
    PRINT_ANGLE(PATH_SWIMMABLE_Z, "Steepest floor under a WMO's liquid (a guess)");

    PrintSection("Polygons");
    PRINT(POLYGON_MIN_EDGE, "yards", "Shortest edge");
    PRINT(POLYGON_MIN_AREA, "square yards", "Smallest area");
    PRINT(VERTEX_MERGE_DISTANCE, "yards", "Vertices nearer than this on every axis are one");
    PRINT(CLIP_EPSILON, "yards", "A vertex this near to a clipping plane is on it");
    PRINT(FAN_MIN_CROSS, "square yards", "A triangle with a shorter cross product does not count for a polygon's normal");
    PRINT(CPathPolygon::MAX_VERTICES, "", "Most vertices while one is made");

    PrintSection("Objects");
    PRINT(PATHTILE_BORDER_REACH, "yards", "How far past its border a tile looks at its neighbors' floors");
    PRINT(M2_MIN_TRIANGLE_AREA, "square yards", "Smaller triangles of an M2 are no floors");
    PRINT(M2_MIN_WIDTH, "yards", "A narrower M2 only blocks the sight");
    PRINT(M2_MIN_SIGHT_EDGE, "yards", "An M2's triangle with a shorter edge does not block the sight");
    PRINT(WMO_RAY_TOLERANCE, "of the triangle", "How far past a WMO's triangle a ray still hits it");
    PRINT(M2_RAY_TOLERANCE, "of the triangle", "... past an M2's");
    PRINT(SIGHT_NO_TOLERANCE, "of the triangle", "... for the links of a WMO's own floors");
    PRINT(WMO_BSP_ON_PLANE, "yards", "The end of a line this near to a plane of a WMO's BSP tree is in both halves");
    PRINT(SIGHT_SQUARE_SIZE, "yards", "Side of the squares that the objects of a tile are looked up in");
    PRINT(BUILDING_SPAWN_DISTANCE, "yards", "A destructible building's game object is this near to its placement");

    PrintSection("Floor tree (k-d tree)");
    PRINT(CPathFloorTree::TILE_DEPTH, "halvings", "Depth of a tile's tree, its longest side halved each time");
    Print("1 << TILE_DEPTH", 1 << CPathFloorTree::TILE_DEPTH, "leaves", "Most leaves of a tile's tree");
    PRINT(CPathFloorTree::MODEL_LEAF_SIZE, "yards", "A WMO's tree is halved until no side of a node is longer");
    PRINT(FLOOR_SEARCH_MARGIN, "yards", "A search looks this far round its box");
    PRINT(PATHFLOORSEARCH::MAX_FLOORS, "floors", "Most that a search finds");

    PrintSection("Cut of the floors");
    PRINT(CUT_EPSILON, "yards", "A corner this near to a plane is on it");
    PRINT(CUT_MIN_EDGE_SQUARED, "square yards", "What is left of a cutter in the room cuts nothing when an edge's square is smaller");
    PRINT(CUT_BOX_MARGIN, "yards", "How far a joined floor's plane can pass its own corners");

    PrintSection("Merge of the floors");
    PRINT(JOIN_DISTANCE, "yards", "Corners nearer than this on every axis match");
    PRINT(JOIN_PLANE_DISTANCE, "yards", "The corners of a floor that joins another are this near to its plane");
    PRINT(JOIN_MAX_INWARD, "square yards", "A joint that bends inward by more refuses the join");
    PRINT(JOIN_STRAIGHT, "square yards", "A corner that bends by less is straight and goes");

    PrintSection("Links");
    PRINT(LINK_COLLINEAR_DISTANCE, "yards", "Edges this near are in line");
    PRINT(LINK_MAX_GAP, "yards", "Widest gap between two edges");
    PRINT(LINK_EYE_HEIGHT, "yards", "The sight of a floor starts this far over its point");
    PRINT(LINK_STEP_HEIGHT, "yards", "An opening with less than two corners this near to the floor's plane is a step");
    PRINT(LINK_COVER_DISTANCE, "yards", "A portal covers another whose middle is this near to its plane ...");
    PRINT(LINK_COVER_TOLERANCE, "square yards", "... and outside it by a cross product of no more");
    PRINT(LINK_LINE_LENGTH, "yards", "Line from a portal's corner to the plane of the other edge");
    PRINT(LINK_BOX_MARGIN, "yards", "Added to the boxes of the portals, against rounding");

    PrintSection("Terrain tree (quadtree)");
    PRINT(PATHCELLS_PER_ADT_CELL, "cells", "On the side of an ADT cell");
    PRINT(PATHCELLS_PER_CHUNK_AXIS, "cells", "On the side of a chunk: the largest leaf");
    PRINT(PATHCELLS_PER_AREA_AXIS, "cells", "On the side of a tile");
    PRINT(PATHCELL_SIZE, "yards", "Side of a cell: the smallest leaf");
    PRINT(PATHCELL_TREE_LEVELS, "levels", "Squares of 32, 16, 8, 4, 2 and 1 cells, each split in four");
    Print("MAP_CHUNKS_PER_AREA", MAP_CHUNKS_PER_AREA, "trees", "One for each chunk of a tile");
    PRINT(MD_AREA_POLY_SIZE, "yards", "Side of a tile");

    PrintSection("Cover of the terrain");
    PRINT(COVER_M2_MIN_HEIGHT, "yards", "An M2 reaches this far over the ground beside it to cover it");
    PRINT(COVER_RAY_LENGTH, "yards", "Straight up from the ground, to find a WMO over it");

    PrintSection("Contacts of ground and floors");
    PRINT(CONTACT_REACH, "yards", "From a leaf's square to a floor's box");
    PRINT(CONTACT_MAX_HEIGHT, "yards", "Of a floor over or under the ground inside it");
    PRINT(CONTACT_EDGE_TOLERANCE, "yards", "A point this far outside a floor is inside");
    PRINT(CONTACT_MAX_STEP, "yards", "From the ground up or down to a floor's edge");
    PRINT(CONTACT_MAX_SIDE, "yards", "From the ground to a point on an edge, along one axis");
    PRINT(CONTACT_AIM_HEIGHT, "yards", "The way to a contact ends this far over it");
    PRINT(CONTACT_MERGE_DISTANCE, "yards", "Contacts nearer than this are one");
    PRINT(CONTACT_MAX_CROSSED_FLOORS, "floors", "Most that the way to a contact crosses");
    PRINT(CONTACT_MIN_WAY, "yards", "A shorter way has no direction");
    PRINT_ANGLE(CONTACT_REDUNDANT_COS, "A contact in the direction of another within this angle goes");
    PRINT(CONTACT_SEARCH_SQUARES, "squares", "On the side of a tile, to look up the floors near a leaf");

    PrintSection("Limits of the files");
    PRINT(PATHSURFACE_MAX_VERTICES, "", "Vertices of a floor (a byte)");
    PRINT(PATHSURFACE_MAX_LINKS, "", "Links of a floor (a byte)");
    PRINT(PATHSURFACE_MAX_SURFACES, "", "Floors of a tile (30 bits)");
    PRINT(PATHCELL_MAX_CONTACTS, "", "Contacts of a tile (a word)");
    PRINT(PATHCELL_MAX_LEAF_CONTACTS, "", "Contacts of a leaf (a byte)");
    PRINT(NUM_DESTRUCTIBLE_STATES, "", "States of a destructible building");
    printf("\tPATHINGVERSION_3_3_5\t0x%X\tVersion of the PM4 files\n", PATHINGVERSION_3_3_5);
    printf("\tPATHINGVERSION_6_0\t0x%X\tVersion of the PD4 files\n", PATHINGVERSION_6_0);

    PrintSection("Run");
    PRINT(PATH_GENERATOR_VERSION, "", "Files of another one are made anew");
    Print("-j", threads, "threads", "By default all of the processor's but two");
    PRINT(PATH_MAX_THREADS, "threads", "Most that -j takes");
    Print("PATH_MODEL_MEMORY", static_cast<double>(PATH_MODEL_MEMORY / (1024 * 1024)), "MB", "Kept of models that no tile needs right now");
}
