#ifndef WOW_TOOLS_MAKEPATHING_PATHINGRULES_H
#define WOW_TOOLS_MAKEPATHING_PATHINGRULES_H

// The numbers of the bake. Read off Blizzard's 3.3.5 files, where nearly all of them are sharp (docs/PM4.md); their
// names are inferred. In yards, unless they say otherwise.

#include <cstdint>

// The bake's own size of a tile, where it has it in double precision; in float MD_AREA_POLY_SIZE
static const double PATH_AREA_SIZE = 533.33333;

// ---- The character the floors are for

// Free height over a floor: what is lower over it cuts it, a neighbor's opening that shows in it is a link, and a way
// that runs through it crosses the floor.
static const float PATH_ROOM = 2.0f;
// Under a WMO's liquid the room ends this far over the surface.
static const float PATH_ROOM_OVER_LIQUID = 0.5f;
// Deeper water is swum in.
static const float PATH_WADE_DEPTH = 1.5f;
// Smallest z of a walkable normal: cos 53 degrees
static const float PATH_WALKABLE_Z = 0.601815f;
// ... of the faces of a WMO in the tool's version 1.0: cos 50 degrees
static const float PATH_WALKABLE_Z_1_0 = 0.642788f;
// ... of a floor under a WMO's liquid. A guess: the files have one of 0.2995 and lack one of 0.1447.
static const float PATH_SWIMMABLE_Z = 0.25f;

// ---- Every polygon

static const float POLYGON_MIN_EDGE = 0.1f;
static const float POLYGON_MIN_AREA = 0.01f; // square yards
// A triangle whose cross product is shorter (square yards) does not count for a made polygon's normal.
static const float FAN_MIN_CROSS = 0.001f;
// Vertices nearer than this on every axis are one.
static const float VERTEX_MERGE_DISTANCE = 0.01f;
// A vertex this near to a clipping plane is on it: portals, the tile's borders, the terrain's boxes, ways
static const float CLIP_EPSILON = 0.01f;

// ---- Objects

static const float M2_MIN_TRIANGLE_AREA = 1.0f; // smaller ones are no floors
// A narrower M2 (its header's box in x or y, before its scale) only blocks the sight.
static const float M2_MIN_WIDTH = 1.0f;
// A triangle of an M2 with a shorter edge (before its scale) does not block it.
static const float M2_MIN_SIGHT_EDGE = 0.1f;

// How far past a triangle's edges NTempest::Intersect still hits it, in barycentric units
static const float WMO_RAY_TOLERANCE = 0.01f;
static const float M2_RAY_TOLERANCE = 0.000001f;

// ---- The terrain's cover

static const float COVER_M2_MIN_HEIGHT = 0.1f; // an M2 has to reach this far over the ground beside it
static const float COVER_RAY_LENGTH = 1000.0f; // straight up from the ground

// ---- Contacts of ground and floors

static const float CONTACT_REACH = 2.0f; // from a leaf's square to a floor's box
static const float CONTACT_MAX_HEIGHT = 1.0f; // of a floor over or under the ground inside it
static const float CONTACT_EDGE_TOLERANCE = 0.05f; // a point this far outside a floor is inside
static const float CONTACT_MAX_STEP = 1.5f; // from the ground up or down to a floor's edge
static const float CONTACT_MAX_SIDE = 2.0f; // to a point on an edge, along the file's x only
static const float CONTACT_AIM_HEIGHT = 1.0f; // the way to a contact ends this far over it
static const float CONTACT_MERGE_DISTANCE = 0.1f;
static const uint32_t CONTACT_MAX_CROSSED_FLOORS = 3;
static const float CONTACT_MIN_WAY = 0.0005f; // a shorter way has no direction
static const double CONTACT_REDUNDANT_COS = 0.86602540378443871; // cos 30 degrees

#endif
