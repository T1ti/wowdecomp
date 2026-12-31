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
// ... of a WMO's faces in the first version of the tool: cos 50 degrees
static const float PATH_WALKABLE_Z_1_0 = 0.642788f;
// ... of a floor under a WMO's liquid. A guess: the files have one of 0.2995 and lack one of 0.1447.
static const float PATH_SWIMMABLE_Z = 0.25f;

// ---- Every polygon

static const float POLYGON_MIN_EDGE = 0.1f;
static const float POLYGON_MIN_AREA = 0.01f; // square yards
// Vertices nearer than this on every axis are one.
static const float VERTEX_MERGE_DISTANCE = 0.01f;
// A vertex this near to a clipping plane is on it: portals, the tile's borders, the terrain's boxes, ways
static const float CLIP_EPSILON = 0.01f;
// A triangle whose cross product is shorter (square yards) does not count for a made polygon's normal.
static const float FAN_MIN_CROSS = 0.001f;

// ---- Objects

static const float M2_MIN_TRIANGLE_AREA = 1.0f; // smaller ones are no floors
// A narrower M2 (its header's box in x or y, before its scale) only blocks the sight.
static const float M2_MIN_WIDTH = 1.0f;
// A triangle of an M2 with a shorter edge (before its scale) does not block it.
static const float M2_MIN_SIGHT_EDGE = 0.1f;

// How far past a triangle's edges NTempest::Intersect still hits it, in barycentric units
static const float WMO_RAY_TOLERANCE = 0.01f;
static const float M2_RAY_TOLERANCE = 0.000001f;
// Too small to matter: the links of a WMO's own floors
static const float SIGHT_NO_TOLERANCE = 1e-9f;
// The end of a line this near to a plane of a WMO's BSP tree is on both sides of it.
static const float WMO_BSP_ON_PLANE = 0.01f;
// Of the squares that a tile's objects are looked up in; for speed alone
static const float SIGHT_SQUARE_SIZE = 16.0f;

// ---- The floor tree (CPathFloorTree, which has the depths)

// A search looks this far round its box.
static const float FLOOR_SEARCH_MARGIN = 1.0f;

// ---- The cut

// A corner this near to a plane is on it.
static const float CUT_EPSILON = 0.05f;
// What is left of a cutter in the room cuts nothing when one of its edges is shorter; squared.
static const double CUT_MIN_EDGE_SQUARED = 0.001;
// How far a joined floor's plane can pass its own corners, rounded up (JOIN_PLANE_DISTANCE)
static const float CUT_BOX_MARGIN = 1.0f;

// ---- The merge

// Corners nearer than this on every axis match.
static const float JOIN_DISTANCE = 0.005f;
// The donor's corners have to be this near to the receiver's plane.
static const float JOIN_PLANE_DISTANCE = 1.0f / 6.0f;
// A corner is measured by the length of the cross product of its two edges (square yards). A joint that bends inward by
// more than the first refuses the join; a corner of less than the second, whose square is 0.001, is straight and goes.
static const double JOIN_MAX_INWARD = 0.001;
static const double JOIN_STRAIGHT = 0.0316227766016838;

// ---- The links

// The other's edge is collinear when it is this near to the plane of the floor's edge.
static const float LINK_COLLINEAR_DISTANCE = 0.1f;
// Over a gap, how far in front of the edge the other's may be
static const float LINK_MAX_GAP = 1.0f;
// The sight of a floor starts one foot over its point ...
static const float LINK_EYE_HEIGHT = 0.33f;
// ... and an opening is a step when less than two of its corners are within two feet of the floor's plane.
static const float LINK_STEP_HEIGHT = 2.0f / 3.0f;
// A portal covers another one's middle that is this near to its edge's plane, and inside it, or outside by a cross
// product (square yards) of no more than this.
static const float LINK_COVER_DISTANCE = 0.05f;
static const double LINK_COVER_TOLERANCE = 0.01;
// Of the line that goes square from an edge to where it crosses the other's plane
static const float LINK_LINE_LENGTH = 10.0f;
// Of the portals' boxes, against rounding
static const float LINK_BOX_MARGIN = 0.05f;

// ---- The terrain's cover

static const float COVER_M2_MIN_HEIGHT = 0.1f; // an M2 has to reach this far over the ground beside it
static const float COVER_RAY_LENGTH = 1000.0f; // straight up from the ground
static const uint32_t PATHCELL_TREE_LEVELS = 6; // squares of 32, 16, 8, 4, 2 and 1 cells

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
static const int32_t CONTACT_SEARCH_SQUARES = 64; // a side: where to look for the floors near a leaf; for speed alone

#endif
