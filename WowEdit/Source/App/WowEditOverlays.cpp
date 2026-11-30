#include "WowEdit/Source/App/WowEditOverlays.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Gx/CGxVertexPCT.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/Types.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/TaxiPathNodeRec.h"
#include "WoW/Source/DB/Rec/TaxiNodesRec.h"
#include "Engine/Source/Tempest/C3Spline_CatmullRom.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapArea.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldConstants.h"

// See WowEditOverlays.h.

static bool s_layerCount;
static bool s_deathPlane;
static bool s_taxiPaths;

void WowEditSetLayerCount(bool show) {
    s_layerCount = show;
}

bool WowEditGetLayerCount() {
    return s_layerCount;
}

void WowEditSetDeathPlane(bool show) {
    s_deathPlane = show;
}

bool WowEditGetDeathPlane() {
    return s_deathPlane;
}

void WowEditSetTaxiPaths(bool show) {
    s_taxiPaths = show;
}

bool WowEditGetTaxiPaths() {
    return s_taxiPaths;
}

static float DistanceSquared2D(const C3Vector& a, const C3Vector& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

static float DistanceSquared(const C3Vector& a, const C3Vector& b) {
    const float dz = a.z - b.z;
    return DistanceSquared2D(a, b) + dz * dz;
}

static C44Matrix SphereTransform(const C3Vector& position, float radius) {
    C44Matrix transform;
    transform.a0 = radius;
    transform.b1 = radius;
    transform.c2 = radius;
    transform.d0 = position.x;
    transform.d1 = position.y;
    transform.d2 = position.z;
    return transform;
}

// ---- Layer Count

// The chunk's center: the outer vertex in the middle of its 9 x 9 grid (row 4, column 4 of the 17-wide layout).
static const int32_t CHUNK_CENTER_VERTEX = 4 * 17 + 4;
// Up to this far from the camera the count is a number, then a dot up to the second distance (yards).
static const float LAYER_TEXT_DISTANCE = 300.0f;
static const float LAYER_DOT_DISTANCE = 1000.0f;
static const float LAYER_TEXT_HEIGHT = 2.5f; // yards
static const float LAYER_TEXT_LIFT = 1.5f; // yards above the ground
static const float LAYER_DOT_RADIUS = 1.5f; // yards
// The dots are flat discs facing the camera, drawn as debug triangles: they all go out in one or two batched draws,
// where a debug sphere is a draw call (two, translucent) and a ~1000-vertex upload of its own.
static const uint32_t LAYER_DOT_SEGMENTS = 12;
static const uint32_t MAX_LAYERS = 4;

// By layer count (B, G, R, A): dark gray, green, light turquoise, dark blue, yellow.
static const CImVector s_layerColors[MAX_LAYERS + 1] = {
    CImVector(0x50, 0x50, 0x50, 0xD0),
    CImVector(0x30, 0xC0, 0x30, 0xD0),
    CImVector(0xC8, 0xC0, 0x30, 0xD0),
    CImVector(0xB0, 0x30, 0x20, 0xD0),
    CImVector(0x20, 0xE0, 0xE8, 0xD0),
};

static void DrawDot(const C3Vector& position, const C3Vector& camera, float radius, const CImVector& color) {
    static C3Vector s_circle[LAYER_DOT_SEGMENTS];
    static bool s_circleReady;

    if (!s_circleReady) {
        for (uint32_t i = 0; i < LAYER_DOT_SEGMENTS; i++) {
            const float angle = static_cast<float>(i) / static_cast<float>(LAYER_DOT_SEGMENTS) * 6.2831853f;
            s_circle[i] = C3Vector(cosf(angle), sinf(angle), 0.0f);
        }

        s_circleReady = true;
    }

    // Two axes across the view direction.
    C3Vector view(position.x - camera.x, position.y - camera.y, position.z - camera.z);
    view.Normalize();
    const C3Vector across = fabsf(view.z) < 0.9f ? C3Vector(0.0f, 0.0f, 1.0f) : C3Vector(1.0f, 0.0f, 0.0f);
    C3Vector x(across.y * view.z - across.z * view.y, across.z * view.x - across.x * view.z, across.x * view.y - across.y * view.x);
    x.Normalize();
    const C3Vector y(view.y * x.z - view.z * x.y, view.z * x.x - view.x * x.z, view.x * x.y - view.y * x.x);

    C3Vector rim[LAYER_DOT_SEGMENTS];

    for (uint32_t i = 0; i < LAYER_DOT_SEGMENTS; i++) {
        const float u = s_circle[i].x * radius;
        const float v = s_circle[i].y * radius;
        rim[i] = C3Vector(position.x + x.x * u + y.x * v, position.y + x.y * u + y.y * v, position.z + x.z * u + y.z * v);
    }

    // A fan from the first rim vertex.
    for (uint32_t i = 1; i + 1 < LAYER_DOT_SEGMENTS; i++) {
        GxuDebugDrawTriangle(rim[0], rim[i], rim[i + 1], color, GXUDEBUGSTYLE_SURFACE);
    }
}

static void DrawLayerCount(const C3Vector& camera) {
    const float textDistance = LAYER_TEXT_DISTANCE * LAYER_TEXT_DISTANCE;
    const float dotDistance = LAYER_DOT_DISTANCE * LAYER_DOT_DISTANCE;

    for (CMapChunk* chunk = CMap::ToolChunkList().Head(); chunk; chunk = CMap::ToolChunkList().Next(chunk)) {
        if (!chunk->header) {
            continue;
        }

        C3Vector center;
        chunk->GetVertexPosition(CHUNK_CENTER_VERTEX, &center);
        const float distance = DistanceSquared(center, camera);

        if (distance > dotDistance) {
            continue;
        }

        const uint32_t layers = std::min<uint32_t>(chunk->header->nLayers, MAX_LAYERS);
        const CImVector& color = s_layerColors[layers];

        if (distance <= textDistance) {
            char text[4];
            snprintf(text, sizeof(text), "%u", layers);
            GxuDebugDrawText3DSized(text, C3Vector(center.x, center.y, center.z + LAYER_TEXT_LIFT), LAYER_TEXT_HEIGHT, color, true);
        } else {
            const C3Vector position(center.x, center.y, center.z + LAYER_DOT_RADIUS);
            DrawDot(position, camera, LAYER_DOT_RADIUS, color);
        }
    }
}

// ---- Death Plane

// The camera's floor where a tile has no flight bounds (CGCamera's default for World::GetFlightBoundsLower).
static const float DEFAULT_DEATH_PLANE = -500.0f;
static const CImVector DEATH_PLANE_FILL(0x30, 0x20, 0xD0, 0x50);
static const CImVector DEATH_PLANE_EDGE(0x30, 0x20, 0xFF, 0xC0);

// CMap::GetFlightBounds' 3 x 3 grid over a tile, from its top-left (maximum x and y) corner, and its 8 triangles.
static const float s_flightVertices[9][2] = {
    { 0.0f, 0.0f },
    { 0.0f, -MD_AREA_POLY_SIZE * 0.5f },
    { 0.0f, -MD_AREA_POLY_SIZE },
    { -MD_AREA_POLY_SIZE * 0.5f, 0.0f },
    { -MD_AREA_POLY_SIZE * 0.5f, -MD_AREA_POLY_SIZE * 0.5f },
    { -MD_AREA_POLY_SIZE * 0.5f, -MD_AREA_POLY_SIZE },
    { -MD_AREA_POLY_SIZE, 0.0f },
    { -MD_AREA_POLY_SIZE, -MD_AREA_POLY_SIZE * 0.5f },
    { -MD_AREA_POLY_SIZE, -MD_AREA_POLY_SIZE },
};

static const uint32_t s_flightTriangles[8][3] = {
    { 3, 0, 4 },
    { 0, 1, 4 },
    { 1, 2, 4 },
    { 2, 5, 4 },
    { 5, 8, 4 },
    { 8, 7, 4 },
    { 7, 6, 4 },
    { 6, 3, 4 },
};

// The lower plane's nine heights follow the upper plane's in the MFBO data.
static const uint32_t FLIGHT_BOUNDS_LOWER = 9;

// Debug triangles draw without culling, so one winding shows from above and from below. As one surface: where the
// plane covers itself on screen (tiles at different heights) it blends once, not once per layer.
static void DrawPlaneTriangle(const C3Vector& a, const C3Vector& b, const C3Vector& c) {
    GxuDebugDrawTriangle(a, b, c, DEATH_PLANE_FILL, GXUDEBUGSTYLE_SURFACE);
}

// One plane of a tile's flight bounds: its nine heights (one plane of flyingBbox), or a flat one at z without them.
// The outline is drawn before the fill (lines go first in their phase), so it shows through other planes in front.
static void DrawBoundsPlaneTile(float maxX, float maxY, const int16_t* heights, float z, const CImVector& fill, const CImVector& edge) {
    C3Vector corners[9];

    for (uint32_t i = 0; i < 9; i++) {
        corners[i] = C3Vector(maxX + s_flightVertices[i][0], maxY + s_flightVertices[i][1], heights ? static_cast<float>(heights[i]) : z);
    }

    for (const auto& triangle : s_flightTriangles) {
        GxuDebugDrawTriangle(corners[triangle[0]], corners[triangle[1]], corners[triangle[2]], fill, GXUDEBUGSTYLE_SURFACE);
    }

    // The tile's outline.
    static const uint32_t s_outline[] = { 0, 1, 2, 5, 8, 7, 6, 3, 0 };

    for (uint32_t i = 0; i + 1 < sizeof(s_outline) / sizeof(s_outline[0]); i++) {
        GxuDebugDrawLine(corners[s_outline[i]], corners[s_outline[i + 1]], edge, GXUDEBUGSTYLE_SURFACE);
    }
}

// Calls draw(maxX, maxY, ix, iy) for every map tile with a part within the far clip of the camera (on the ground
// plane), as far as the terrain is drawn. Tile indices as CMap::GetFlightBounds takes them: the first area index from
// y, the second from x.
template <class F>
static void ForEachTileInFarClip(const C3Vector& camera, F draw) {
    const float farClip = World::farClip;
    const int32_t tileFromX = static_cast<int32_t>((HALF_WORLD_SIZE - camera.x) / MD_AREA_POLY_SIZE);
    const int32_t tileFromY = static_cast<int32_t>((HALF_WORLD_SIZE - camera.y) / MD_AREA_POLY_SIZE);
    const int32_t radius = static_cast<int32_t>(farClip / MD_AREA_POLY_SIZE) + 1;

    for (int32_t ix = tileFromX - radius; ix <= tileFromX + radius; ix++) {
        for (int32_t iy = tileFromY - radius; iy <= tileFromY + radius; iy++) {
            if (ix < 0 || iy < 0 || ix >= MAP_AREAS_PER_AXIS || iy >= MAP_AREAS_PER_AXIS) {
                continue;
            }

            const float maxX = HALF_WORLD_SIZE - ix * MD_AREA_POLY_SIZE;
            const float maxY = HALF_WORLD_SIZE - iy * MD_AREA_POLY_SIZE;
            const float nearestX = std::min(std::max(camera.x, maxX - MD_AREA_POLY_SIZE), maxX);
            const float nearestY = std::min(std::max(camera.y, maxY - MD_AREA_POLY_SIZE), maxY);

            if (DistanceSquared2D(C3Vector(nearestX, nearestY, 0.0f), camera) <= farClip * farClip) {
                draw(maxX, maxY, ix, iy);
            }
        }
    }
}

// A loaded tile's flight bounds (MFBO), or null.
static const int16_t* TileFlightBounds(int32_t ix, int32_t iy) {
    const CMapArea* area = CMap::GetArea(iy, ix);
    return area && !area->asyncObject ? area->flyingBbox : nullptr;
}

static void DrawDeathPlane(const C3Vector& camera) {
    if (CMap::bDungeon) {
        // No tiles in a dungeon: a square out to the far clip.
        const float e = World::farClip;
        const C3Vector a(camera.x - e, camera.y - e, DEFAULT_DEATH_PLANE);
        const C3Vector b(camera.x + e, camera.y - e, DEFAULT_DEATH_PLANE);
        const C3Vector c(camera.x + e, camera.y + e, DEFAULT_DEATH_PLANE);
        const C3Vector d(camera.x - e, camera.y + e, DEFAULT_DEATH_PLANE);
        DrawPlaneTriangle(a, b, c);
        DrawPlaneTriangle(a, c, d);
        return;
    }

    // As World::GetFlightBoundsLower: a loaded tile's own lower plane, otherwise the camera's default.
    ForEachTileInFarClip(camera, [](float maxX, float maxY, int32_t ix, int32_t iy) {
        const int16_t* bounds = TileFlightBounds(ix, iy);
        DrawBoundsPlaneTile(maxX, maxY, bounds ? bounds + FLIGHT_BOUNDS_LOWER : nullptr, DEFAULT_DEATH_PLANE, DEATH_PLANE_FILL, DEATH_PLANE_EDGE);
    });
}

// ---- Flight Bounds (the Flight Bounds tool)
//
// Two styles (WowEditSetFlightBoundsStyle). The editor's, the default: each loaded tile's flight bounds (MFBO) as two
// translucent planes with their outlines, the upper one cyan and the lower one red as the Death Plane draws it, out to
// the far clip; tiles without flight bounds are left out (the client then holds no ceiling, and the Death Plane view
// shows the default floor). And 4.1's, as it shipped:
//
// TOOL: 4.1 0x00CD70D0 CMap::RenderFlightBounds(const C3Vector&), called by CWorldMap::RenderFlightBounds from
// CWorldScene::Render under a world enable. Over the 7 x 7 tiles around the camera, each loaded tile with flight bounds
// (MFBO) is drawn as its two 3 x 3 grids, the upper plane (flyingBbox[0..8]) and the lower one ([9..17]), with the 8
// triangles of CMap::GetFlightBounds (4.1 s_flightBoundsIndices and s_flightBoundsPoints, the Death Plane's tables),
// in one streamed PCT batch: a constant translucent color (0x8080FFFF) times the "XTextures\FX\LBTBarrier" barrier
// texture, which wraps twice across a tile. Depth tested without depth writes, no culling, alpha blended, unlit;
// nothing in dungeons (the map's flag 1). 4.1's world shader pair (DefaultShaders 22) is the fixed-function texture
// times vertex color here.

static bool s_flightBounds;

void WowEditSetFlightBounds(bool show) {
    s_flightBounds = show;
}

bool WowEditGetFlightBounds() {
    return s_flightBounds;
}

static WOWEDITFLIGHTBOUNDSSTYLE s_flightBoundsStyle = WOWEDITFLIGHTBOUNDS_EDITOR;

void WowEditSetFlightBoundsStyle(WOWEDITFLIGHTBOUNDSSTYLE style) {
    s_flightBoundsStyle = style;
}

WOWEDITFLIGHTBOUNDSSTYLE WowEditGetFlightBoundsStyle() {
    return s_flightBoundsStyle;
}

static const CImVector FLIGHT_CEILING_FILL(0xE0, 0xC0, 0x30, 0x50);
static const CImVector FLIGHT_CEILING_EDGE(0xFF, 0xE8, 0x40, 0xC0);

static void DrawFlightBoundsPlanes(const C3Vector& camera) {
    if (CMap::bDungeon) {
        return;
    }

    ForEachTileInFarClip(camera, [](float maxX, float maxY, int32_t ix, int32_t iy) {
        if (const int16_t* bounds = TileFlightBounds(ix, iy)) {
            DrawBoundsPlaneTile(maxX, maxY, bounds, 0.0f, FLIGHT_CEILING_FILL, FLIGHT_CEILING_EDGE);
            DrawBoundsPlaneTile(maxX, maxY, bounds + FLIGHT_BOUNDS_LOWER, 0.0f, DEATH_PLANE_FILL, DEATH_PLANE_EDGE);
        }
    });
}

static const int32_t FLIGHT_BOUNDS_RADIUS = 3; // tiles around the camera's
static const uint32_t FLIGHT_BOUNDS_MAX_TILES = (2 * FLIGHT_BOUNDS_RADIUS + 1) * (2 * FLIGHT_BOUNDS_RADIUS + 1);
static const uint32_t FLIGHT_BOUNDS_POINTS = 9; // per plane
static const CImVector FLIGHT_BOUNDS_COLOR(0xFF, 0xFF, 0x80, 0x80);

// 4.1 0x0155B2C0: the grid's texture coordinates, 0..2 across the tile.
static const C2Vector s_flightTexCoords[FLIGHT_BOUNDS_POINTS] = {
    C2Vector(0.0f, 0.0f), C2Vector(1.0f, 0.0f), C2Vector(2.0f, 0.0f),
    C2Vector(0.0f, 1.0f), C2Vector(1.0f, 1.0f), C2Vector(2.0f, 1.0f),
    C2Vector(0.0f, 2.0f), C2Vector(1.0f, 2.0f), C2Vector(2.0f, 2.0f),
};

static CTexture* s_flightBoundsTexture;

static void DrawFlightBounds41(const C3Vector& camera) {
    if (CMap::bDungeon) {
        return;
    }

    if (!s_flightBoundsTexture) {
        CStatus status;
        s_flightBoundsTexture = TextureCreate("XTextures\\FX\\LBTBarrier", CGxTexFlags(GxTex_LinearMipLinear, 1, 1), &status, 0);
    }

    CImVector color = FLIGHT_BOUNDS_COLOR;
    GxFormatColor(color);

    CGxDevice* device = g_theGxDevicePtr;
    CGxBuf* vertexBuf = device->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPCT), FLIGHT_BOUNDS_MAX_TILES * 2 * FLIGHT_BOUNDS_POINTS);
    CGxBuf* indexBuf = device->BufStream(GxPoolTarget_Index, sizeof(uint16_t), FLIGHT_BOUNDS_MAX_TILES * 2 * 8 * 3);
    CGxVertexPCT* vertices = reinterpret_cast<CGxVertexPCT*>(device->BufLock(vertexBuf));
    uint16_t* indices = reinterpret_cast<uint16_t*>(device->BufLock(indexBuf));
    uint32_t vertexCount = 0;
    uint32_t indexCount = 0;

    // Tile indices as the Death Plane takes them (CMap::GetArea: the first index from y, the second from x).
    const int32_t tileFromX = static_cast<int32_t>((HALF_WORLD_SIZE - camera.x) / MD_AREA_POLY_SIZE);
    const int32_t tileFromY = static_cast<int32_t>((HALF_WORLD_SIZE - camera.y) / MD_AREA_POLY_SIZE);

    for (int32_t ix = tileFromX - FLIGHT_BOUNDS_RADIUS; vertices && indices && ix <= tileFromX + FLIGHT_BOUNDS_RADIUS; ix++) {
        for (int32_t iy = tileFromY - FLIGHT_BOUNDS_RADIUS; iy <= tileFromY + FLIGHT_BOUNDS_RADIUS; iy++) {
            if (ix < 0 || iy < 0 || ix >= MAP_AREAS_PER_AXIS || iy >= MAP_AREAS_PER_AXIS) {
                continue;
            }

            const CMapArea* area = CMap::GetArea(iy, ix);

            if (!area || area->asyncObject || !area->flyingBbox) {
                continue;
            }

            const float maxX = HALF_WORLD_SIZE - ix * MD_AREA_POLY_SIZE;
            const float maxY = HALF_WORLD_SIZE - iy * MD_AREA_POLY_SIZE;

            // Upper plane, then lower: flyingBbox holds them in that order.
            for (uint32_t i = 0; i < 2 * FLIGHT_BOUNDS_POINTS; i++) {
                CGxVertexPCT& vertex = vertices[vertexCount + i];
                const uint32_t point = i % FLIGHT_BOUNDS_POINTS;
                vertex.p = C3Vector(maxX + s_flightVertices[point][0], maxY + s_flightVertices[point][1], static_cast<float>(area->flyingBbox[i]));
                vertex.c = color;
                vertex.tc = s_flightTexCoords[point];
            }

            for (uint32_t plane = 0; plane < 2; plane++) {
                for (const auto& triangle : s_flightTriangles) {
                    for (uint32_t corner : triangle) {
                        indices[indexCount++] = static_cast<uint16_t>(vertexCount + plane * FLIGHT_BOUNDS_POINTS + corner);
                    }
                }
            }

            vertexCount += 2 * FLIGHT_BOUNDS_POINTS;
        }
    }

    device->BufUnlock(vertexBuf, vertexCount * sizeof(CGxVertexPCT));
    vertexBuf->m_hasData = 1;
    device->BufUnlock(indexBuf, indexCount * sizeof(uint16_t));
    indexBuf->m_hasData = 1;

    if (!indexCount) {
        return;
    }

    device->RsPush();

    C44Matrix world;
    world.Translate(C3Vector(-CWorldScene::s_activeWorldView.x, -CWorldScene::s_activeWorldView.y, -CWorldScene::s_activeWorldView.z));
    device->XformPushAndSet(GxXform_World, world);

    device->RsSet(GxRs_BlendingMode, static_cast<int32_t>(GxBlend_Alpha));
    GxRsDefault(GxRs_AlphaRef);
    device->RsSet(GxRs_Lighting, 0);
    device->RsSet(GxRs_DepthWrite, 0);
    device->RsSet(GxRs_DepthTest, 1);
    device->RsSet(GxRs_Culling, 0);
    device->RsSet(GxRs_VertexShader, static_cast<void*>(nullptr));
    device->RsSet(GxRs_PixelShader, static_cast<void*>(nullptr));
    device->RsSet(GxRs_ColorOp0, GxTexOp_Mod);
    device->RsSet(GxRs_AlphaOp0, GxTexOp_Mod);
    device->RsSet(GxRs_Texture0, s_flightBoundsTexture ? static_cast<void*>(TextureGetGxTex(s_flightBoundsTexture, 1, nullptr)) : nullptr);

    GxPrimVertexPtr(vertexBuf, GxVBF_PCT);
    device->PrimIndexPtr(indexBuf);

    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = indexCount;
    batch.m_minIndex = 0;
    batch.m_maxIndex = static_cast<uint16_t>(vertexCount - 1);
    device->Draw(&batch, 1);

    GxXformPop(GxXform_World);
    device->RsPop();
}

// ---- Taxi Paths
//
// The curves are the client's own: TaxiPathNode.dbc's paths split into legs as the transports' path builder
// (ShipPath::BuildLegs) splits them, in the table's order, starting a new leg on another map or after a teleport node,
// and each leg's nodes in a C3Spline_CatmullRom as ShipPath::AddLeg sets them (C3Spline::SetPoints). The legs are
// sampled by arc length, as the DebugTargetPath display samples a ship's path. Speed and acceleration only time a
// transport along the curve (ShipPath::GetPosition), not its shape.
//
// ShipPath itself is not used: C3Spline_CatmullRom::ISetPoints asserts more than 3 points (its segment count is the
// point count minus 3, unsigned), which the client's transport paths always have, but some taxi paths have legs of 1
// to 3 nodes; those are drawn as straight lines between their nodes.

static const float TAXI_SAMPLE_STEP = 4.0f; // yards between curve samples
static const uint32_t TAXI_MAX_LEG_SAMPLES = 8192;
// Each path node is a cone pointing to the path's next node (the last one, along the path from the node before it);
// taxi nodes (TaxiNodes.dbc, the flight masters' points) are spheres. All drawn out to the far clip.
static const float TAXI_NODE_CONE_RADIUS = 1.0f;
static const float TAXI_NODE_CONE_LENGTH = 3.0f;
static const float TAXI_STOP_CONE_RADIUS = 2.0f;
static const float TAXI_STOP_CONE_LENGTH = 5.0f;
static const float TAXI_NODE_SPHERE_RADIUS = 3.0f;
static const CImVector TAXI_PATH_LINE(0x20, 0xE0, 0xFF, 0xFF); // yellow
static const CImVector TAXI_PATH_CONE(0xF0, 0xE0, 0x30, 0x90); // translucent cyan
static const CImVector TAXI_NODE_SPHERE(0xFF, 0x50, 0x20, 0xFF); // blue

// The current map's path nodes ordered by path then node index, its taxi nodes, and its legs' curves as line strips
// (s_taxiStripEnds: the end of each strip in s_taxiSamples; s_taxiStripBounds: its box, min then max, so strips out
// of range are skipped whole); rebuilt when the map changes.
static TSGrowableArray<const TaxiPathNodeRec*> s_taxiNodes;
static TSGrowableArray<const TaxiNodesRec*> s_taxiStations;
static TSGrowableArray<C3Vector> s_taxiSamples;
static TSGrowableArray<uint32_t> s_taxiStripEnds;
static TSGrowableArray<C3Vector> s_taxiStripBounds;
static int32_t s_taxiMap = -1;

// The checks C3Spline_CatmullRom::ISetPoints asserts: more than 3 points, and no two equal neighbors inside.
static bool IsValidCatmullRom(const C3Vector* points, uint32_t count) {
    if (count <= 3) {
        return false;
    }

    for (uint32_t i = 1; i + 2 < count; i++) {
        if ((points[i + 1] - points[i]).SquaredMag() == 0.0f) {
            return false;
        }
    }

    return true;
}

// Closes the strip that starts at begin in s_taxiSamples.
static void EndTaxiStrip(uint32_t begin) {
    *s_taxiStripEnds.New() = s_taxiSamples.m_count;
    C3Vector minimum = s_taxiSamples.m_data[begin];
    C3Vector maximum = minimum;

    for (uint32_t i = begin + 1; i < s_taxiSamples.m_count; i++) {
        const C3Vector& p = s_taxiSamples.m_data[i];
        minimum = C3Vector(std::min(minimum.x, p.x), std::min(minimum.y, p.y), std::min(minimum.z, p.z));
        maximum = C3Vector(std::max(maximum.x, p.x), std::max(maximum.y, p.y), std::max(maximum.z, p.z));
    }

    *s_taxiStripBounds.New() = minimum;
    *s_taxiStripBounds.New() = maximum;
}

static void SampleTaxiLeg(const C3Vector* points, uint32_t count) {
    const uint32_t begin = s_taxiSamples.m_count;

    if (IsValidCatmullRom(points, count)) {
        C3Spline_CatmullRom spline;
        spline.SetPoints(points, count);

        if (spline.cachedLength > 0.0f) {
            float step = TAXI_SAMPLE_STEP / spline.cachedLength;

            if (step < 1.0f / TAXI_MAX_LEG_SAMPLES) {
                step = 1.0f / TAXI_MAX_LEG_SAMPLES;
            }

            for (float t = 0.0f; t < 1.0f; t += step) {
                spline.Pos(t, *s_taxiSamples.New(), C3Spline::EVAL_ARCLENGTH);
            }

            spline.Pos(1.0f, *s_taxiSamples.New(), C3Spline::EVAL_ARCLENGTH);
            EndTaxiStrip(begin);
            return;
        }
    }

    for (uint32_t i = 0; i < count; i++) {
        *s_taxiSamples.New() = points[i];
    }

    EndTaxiStrip(begin);
}

static void BuildTaxiPaths(int32_t mapId) {
    s_taxiMap = mapId;
    s_taxiNodes.SetCount(0);
    s_taxiStations.SetCount(0);
    s_taxiSamples.SetCount(0);
    s_taxiStripEnds.SetCount(0);
    s_taxiStripBounds.SetCount(0);

    // Legs, as ShipPath::BuildLegs walks a path's records.
    TSGrowableArray<C3Vector> leg;
    int32_t legMap = -1;
    int32_t legPath = -1;
    bool teleport = false;

    for (int32_t i = 0; i <= g_taxiPathNodeDB.GetNumRecords(); i++) {
        const TaxiPathNodeRec* node = i < g_taxiPathNodeDB.GetNumRecords() ? &g_taxiPathNodeDB.m_records[i] : nullptr;

        if (!node || node->m_pathID != legPath || node->m_continentID != legMap || teleport) {
            if (leg.m_count && legMap == mapId) {
                SampleTaxiLeg(leg.m_data, leg.m_count);
            }

            leg.SetCount(0);

            if (!node) {
                break;
            }

            legPath = node->m_pathID;
            legMap = node->m_continentID;
        }

        *leg.New() = C3Vector(node->m_loc[0], node->m_loc[1], node->m_loc[2]);
        teleport = (node->m_flags & TAXI_PATH_NODE_FLAG_TELEPORT) != 0;

        if (node->m_continentID == mapId) {
            *s_taxiNodes.New() = node;
        }
    }

    std::sort(s_taxiNodes.m_data, s_taxiNodes.m_data + s_taxiNodes.m_count, [](const TaxiPathNodeRec* a, const TaxiPathNodeRec* b) {
        return a->m_pathID != b->m_pathID ? a->m_pathID < b->m_pathID : a->m_nodeIndex < b->m_nodeIndex;
    });

    for (int32_t i = 0; i < g_taxiNodesDB.GetNumRecords(); i++) {
        const TaxiNodesRec* station = &g_taxiNodesDB.m_records[i];

        if (station->m_continentID == mapId) {
            *s_taxiStations.New() = station;
        }
    }
}

// The cone shape (apex at z = +0.5, base at z = -0.5) turned so +z runs along direction, centered on position.
static C44Matrix ConeTransform(const C3Vector& position, const C3Vector& direction, float radius, float length) {
    C3Vector z = direction;
    z.Normalize();
    // Any axis across the direction; straight up unless the direction is close to vertical.
    C3Vector across = fabsf(z.z) < 0.9f ? C3Vector(0.0f, 0.0f, 1.0f) : C3Vector(1.0f, 0.0f, 0.0f);
    C3Vector x(across.y * z.z - across.z * z.y, across.z * z.x - across.x * z.z, across.x * z.y - across.y * z.x);
    x.Normalize();
    const C3Vector y(z.y * x.z - z.z * x.y, z.z * x.x - z.x * x.z, z.x * x.y - z.y * x.x);

    C44Matrix transform;
    transform.a0 = x.x * radius;
    transform.a1 = x.y * radius;
    transform.a2 = x.z * radius;
    transform.b0 = y.x * radius;
    transform.b1 = y.y * radius;
    transform.b2 = y.z * radius;
    transform.c0 = z.x * length;
    transform.c1 = z.y * length;
    transform.c2 = z.z * length;
    transform.d0 = position.x;
    transform.d1 = position.y;
    transform.d2 = position.z;
    return transform;
}

static C3Vector TransformPoint(const C44Matrix& m, float x, float y, float z) {
    return C3Vector(m.d0 + m.a0 * x + m.b0 * y + m.c0 * z, m.d1 + m.a1 * x + m.b1 * y + m.c1 * z, m.d2 + m.a2 * x + m.b2 * y + m.c2 * z);
}

// The cone shape (GxuConeShapeFactory: apex at z = +0.5, a 12-segment base at z = -0.5) as debug triangles, so the
// cones go out in batched draws instead of a draw call each (two when translucent). GXUDEBUGSTYLE_SURFACE gives them
// the depth pre-pass the shape drawer makes for a translucent shape: only their nearest surface blends.
static const uint32_t TAXI_CONE_SEGMENTS = 12;

static void DrawCone(const C44Matrix& transform, const CImVector& color) {
    static float s_circle[TAXI_CONE_SEGMENTS][2];
    static bool s_circleReady;

    if (!s_circleReady) {
        for (uint32_t i = 0; i < TAXI_CONE_SEGMENTS; i++) {
            const float angle = static_cast<float>(i) / static_cast<float>(TAXI_CONE_SEGMENTS) * 6.2831853f;
            s_circle[i][0] = cosf(angle);
            s_circle[i][1] = sinf(angle);
        }

        s_circleReady = true;
    }

    const C3Vector apex = TransformPoint(transform, 0.0f, 0.0f, 0.5f);
    const C3Vector base = TransformPoint(transform, 0.0f, 0.0f, -0.5f);
    C3Vector rim[TAXI_CONE_SEGMENTS];

    for (uint32_t i = 0; i < TAXI_CONE_SEGMENTS; i++) {
        rim[i] = TransformPoint(transform, s_circle[i][0], s_circle[i][1], -0.5f);
    }

    for (uint32_t i = 0; i < TAXI_CONE_SEGMENTS; i++) {
        const C3Vector& a = rim[i];
        const C3Vector& b = rim[(i + 1) % TAXI_CONE_SEGMENTS];
        GxuDebugDrawTriangle(apex, a, b, color, GXUDEBUGSTYLE_SURFACE);
        GxuDebugDrawTriangle(base, b, a, color, GXUDEBUGSTYLE_SURFACE);
    }
}

static C3Vector NodePosition(const TaxiPathNodeRec* node) {
    return C3Vector(node->m_loc[0], node->m_loc[1], node->m_loc[2]);
}

static void DrawTaxiPaths(const C3Vector& camera, int32_t mapId) {
    if (mapId != s_taxiMap) {
        BuildTaxiPaths(mapId);
    }

    const float distance = World::farClip * World::farClip;

    for (uint32_t i = 0; i < s_taxiNodes.m_count; i++) {
        const TaxiPathNodeRec* node = s_taxiNodes.m_data[i];
        const C3Vector position = NodePosition(node);

        if (DistanceSquared(position, camera) > distance) {
            continue;
        }

        const TaxiPathNodeRec* next = i + 1 < s_taxiNodes.m_count ? s_taxiNodes.m_data[i + 1] : nullptr;
        const TaxiPathNodeRec* prev = i ? s_taxiNodes.m_data[i - 1] : nullptr;
        C3Vector direction(0.0f, 0.0f, 0.0f);

        if (next && next->m_pathID == node->m_pathID && !(node->m_flags & TAXI_PATH_NODE_FLAG_TELEPORT)) {
            direction = NodePosition(next) - position;
        } else if (prev && prev->m_pathID == node->m_pathID && !(prev->m_flags & TAXI_PATH_NODE_FLAG_TELEPORT)) {
            direction = position - NodePosition(prev);
        }

        if (direction.x == 0.0f && direction.y == 0.0f && direction.z == 0.0f) {
            continue;
        }

        const bool stop = (node->m_flags & TAXI_PATH_NODE_FLAG_STOP) != 0;
        const C44Matrix cone = stop ? ConeTransform(position, direction, TAXI_STOP_CONE_RADIUS, TAXI_STOP_CONE_LENGTH)
                                    : ConeTransform(position, direction, TAXI_NODE_CONE_RADIUS, TAXI_NODE_CONE_LENGTH);
        DrawCone(cone, TAXI_PATH_CONE);
    }

    for (uint32_t i = 0; i < s_taxiStations.m_count; i++) {
        const TaxiNodesRec* station = s_taxiStations.m_data[i];
        const C3Vector position(station->m_pos[0], station->m_pos[1], station->m_pos[2]);

        if (DistanceSquared(position, camera) <= distance) {
            GxuDebugDrawShape(GXUDEBUGSHAPE_SPHERE, SphereTransform(position, TAXI_NODE_SPHERE_RADIUS), TAXI_NODE_SPHERE, GXUDEBUGSTYLE_SOLID);
        }
    }

    uint32_t begin = 0;

    for (uint32_t s = 0; s < s_taxiStripEnds.m_count; s++) {
        const uint32_t end = s_taxiStripEnds.m_data[s];
        const C3Vector& minimum = s_taxiStripBounds.m_data[2 * s];
        const C3Vector& maximum = s_taxiStripBounds.m_data[2 * s + 1];
        const C3Vector nearest(std::min(std::max(camera.x, minimum.x), maximum.x), std::min(std::max(camera.y, minimum.y), maximum.y),
                               std::min(std::max(camera.z, minimum.z), maximum.z));

        if (DistanceSquared(nearest, camera) > distance) {
            begin = end;
            continue;
        }

        for (uint32_t i = begin + 1; i < end; i++) {
            const C3Vector& a = s_taxiSamples.m_data[i - 1];
            const C3Vector& b = s_taxiSamples.m_data[i];

            if (DistanceSquared(a, camera) <= distance || DistanceSquared(b, camera) <= distance) {
                GxuDebugDrawLine(a, b, TAXI_PATH_LINE);
            }
        }

        begin = end;
    }
}

// ----

void WowEditDrawOverlays(const C3Vector& camera, int32_t mapId) {
    if (s_layerCount) {
        DrawLayerCount(camera);
    }

    if (s_deathPlane) {
        DrawDeathPlane(camera);
    }

    if (s_taxiPaths) {
        DrawTaxiPaths(camera, mapId);
    }

    if (s_flightBounds) {
        if (s_flightBoundsStyle == WOWEDITFLIGHTBOUNDS_4_1) {
            DrawFlightBounds41(camera);
        } else {
            DrawFlightBoundsPlanes(camera);
        }
    }
}

#endif
