#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/WorldClient/World.h"
#include <cstdio>
#include "WoW/Source/Console/ConsoleCommand.h"
#include "WoW/Source/Console/IConsole.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/ObjectAlloc/ObjectAlloc.h"
#include "Engine/Source/Scrn/Perf.h"
#include "Engine/Source/SoundEngine/SoundEngine.h"
#include "WoW/Source/WorldClient/Types.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Os/Time.h"
#include "Engine/Source/Services/Texture.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowTerrain (0x00665860).
int32_t CWorld::ConsoleCommand_ShowTerrain(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_Chunks) {
        ConsoleWrite("Terrain disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_Chunks;
    } else {
        ConsoleWrite("Terrain enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_Chunks;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowDoodads (0x006658A0).
int32_t CWorld::ConsoleCommand_ShowDoodads(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_Doodads) {
        ConsoleWrite("Terrain doodads disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_Doodads;
    } else {
        ConsoleWrite("Terrain doodads enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_Doodads;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowCollision (0x00665930).
// Drawn through CM2Model::SetDebugWorldCollision: collision triangles and face normals on every drawn M2 with collision data.
int32_t CWorld::ConsoleCommand_ShowCollision(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_Collision) {
        ConsoleWrite("Terrain doodads collision visuals disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_Collision;
    } else {
        ConsoleWrite("Terrain doodads collision visuals enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_Collision;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowAABoxes (0x006658E0).
// Drawn through CM2Model::SetDebugWorldCollision: the collision box on every drawn M2 with collision data.
int32_t CWorld::ConsoleCommand_ShowAABoxes(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_AABoxes) {
        ConsoleWrite("Terrain doodads AA Box visuals disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_AABoxes;
    } else {
        ConsoleWrite("Terrain doodads AA Box visuals enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_AABoxes;
    }

    return 1;
}

// Port: the 3.3.5 WMO face renderers CMapObj::PrepareUpdate chooses by CMapObj::s_renderMode, which the release build
// keeps but never sets (always DEFAULT_RENDER), and two 4.1 ones. Their names here are the port's, after the
// renderers.
struct MapObjRenderModeName {
    const char* m_name;
    CMapObj::RENDER_MODE m_mode;
    const char* m_description;
};

static const MapObjRenderModeName s_mapObjRenderModes[] = {
    { "collision", CMapObj::RENDER_MODE::COLLISION_FACES, "collision faces, red (RenderGroupCollisionFaces)" },
    { "detail", CMapObj::RENDER_MODE::DETAIL_FACES, "detail faces, blue (RenderGroupDetailFaces)" },
    { "render", CMapObj::RENDER_MODE::RENDER_FACES, "render faces that are not detail faces, green (RenderGroupRenderFaces)" },
    { "transition", CMapObj::RENDER_MODE::TRANSPARENT_FACES, "transition faces that render, in their vertex colors (RenderGroupTransFaces)" },
    { "collidable", CMapObj::RENDER_MODE::COLLIDABLE, "collision faces and non-detail render faces, grey with a dark wireframe (RenderGroupCollidable)" },
    { "nocamcollide", CMapObj::RENDER_MODE::NO_CAM_COLLIDE_FACES, "faces the camera does not collide with, yellow (4.1 RenderGroupNoCamCollide)" },
    { "texture", CMapObj::RENDER_MODE::TEXTURE, "diffuse textures only, unlit (4.1 RenderGroupTexture)" },
    { "normal", CMapObj::RENDER_MODE::DEFAULT_RENDER, "normal rendering" },
};

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowMapObjBSP (0x006657C0): toggles Enable_MapObjBSP, which CMapObj::
// PrepareUpdate reads to draw every WMO group with CMapObj::RenderGroupBsp (render faces green, detail faces blue,
// collision faces red over them).
// Port addition: with an argument, draws the faces of one of the 3.3.5 face renderers (s_mapObjRenderModes) over the
// normal rendering (see CMapObj::RenderGroupFaceOverlay); "normal"
// goes back to normal rendering. Selecting one turns the BSP display off, and the BSP display, turned on, takes
// precedence over the mode.
int32_t CWorld::ConsoleCommand_ShowMapObjBSP(const char* command, const char* arguments) {
    if (arguments && *arguments) {
        for (const MapObjRenderModeName& mode : s_mapObjRenderModes) {
            if (!SStrCmpI(arguments, mode.m_name, STORM_MAX_STR)) {
                // The BSP display would take precedence (see CMapObj::PrepareUpdate): a mode replaces it.
                CWorld::enables &= ~Enables::Enable_MapObjBSP;
                CMapObj::s_renderMode = mode.m_mode;
                ConsoleWriteA("WMO render mode: %s.", DEFAULT_COLOR, mode.m_description);

                return 1;
            }
        }

        ConsoleWrite("Usage: showMapObjBSP [collision | detail | render | transition | collidable | nocamcollide | texture | normal]", DEFAULT_COLOR);
        return 1;
    }

    if (CWorld::enables & Enables::Enable_MapObjBSP) {
        ConsoleWrite("BSP render disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_MapObjBSP;
    } else {
        ConsoleWrite("BSP render enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_MapObjBSP;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_DebugBSP (0x00665810).
// Has no visible effect: no client reads Enable_DebugBSP. 0.5.3 sets it and nothing tests it; by 0.9.1 the bit had
// become CMap::enableTriangleStrips (read by CMap::Load), and 3.3.5 does not read it at all.
int32_t CWorld::ConsoleCommand_DebugBSP(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_DebugBSP) {
        ConsoleWrite("BSP debug disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_DebugBSP;
    } else {
        ConsoleWrite("BSP debug enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_DebugBSP;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowMapObjLight (0x00665AD0).
int32_t CWorld::ConsoleCommand_ShowMapObjLight(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_MapObjLight) {
        ConsoleWrite("MapObj lighting disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_MapObjLight;
    } else {
        ConsoleWrite("MapObj lighting enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_MapObjLight;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowMapObjTex (0x00665B50).
int32_t CWorld::ConsoleCommand_ShowMapObjTex(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_MapObjTex) {
        ConsoleWrite("MapObj textures disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_MapObjTex;
    } else {
        ConsoleWrite("MapObj textures enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_MapObjTex;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowCrappyBatches (0x00665B90).
// Has no visible effect: nothing in 0.5.3 reads Enable_CrappyBatches (only this command tests it), nor in 3.3.5.
int32_t CWorld::ConsoleCommand_ShowCrappyBatches(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_CrappyBatches) {
        ConsoleWrite("Crappy batches disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_CrappyBatches;
    } else {
        ConsoleWrite("Crappy batches enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_CrappyBatches;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowMapObjs (0x00665BE0).
// 3.3.5 also gates WMO hit tests (CWorld vector intersect) on this bit.
int32_t CWorld::ConsoleCommand_ShowMapObjs(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_MapObjs) {
        ConsoleWrite("Map objects disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_MapObjs;
    } else {
        ConsoleWrite("Map objects enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_MapObjs;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowPortals (0x00665C20).
int32_t CWorld::ConsoleCommand_ShowPortals(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_Portals) {
        ConsoleWrite("Portal display disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_Portals;
    } else {
        ConsoleWrite("Portal display enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_Portals;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_PortalVis (0x00665C60). 0.5.3 toggled enables bit 0x2000 (Enable_PortalVis),
// which nothing in 0.5.3 or 0.8 reads; whatever it switched was already gone, and 3.0 reused the bit for the occluder
// display (Enable_ShowOccluders, the port's showOccluders command). Port: the command switches the portal culling of
// WMO groups (CWorld::NoPortalCulling, on a port bit of its own), and nothing else, in the editor too: the editor's
// See-Through WMOs turns the same switch off and hides the exterior shells on top of it; turning the culling back on
// here ends See-Through WMOs as well. "Portal vis enabled" is the game's culling, as at start-up in the client; the
// editor starts from its PortalCulling setting (off by default; WowEdit/Source/App/WowEditRenderDistance.h).
int32_t CWorld::ConsoleCommand_PortalVis(const char* command, const char* arguments) {
    if (CWorld::NoPortalCulling()) {
        ConsoleWrite("Portal vis enabled.", DEFAULT_COLOR);
        CWorld::SetNoPortalCulling(false);
    } else {
        ConsoleWrite("Portal vis disabled: WMO groups draw without portal culling.", DEFAULT_COLOR);
        CWorld::SetNoPortalCulling(true);
    }

    return 1;
}

// Debug feature: world render mode.
// Port: no client has a command for Enable_ShowOccluders (nothing in 3.0.2, 3.3.5 or 4.1 sets the bit). It shows the
// occluders CWorldScene::UpdateOcclusion keeps for CWorldScene::RenderOccluders and the occlusion volumes
// CWorldScene::RenderClipVolumes draws. Modeled on the 0.5.3 render-mode commands.
int32_t CWorld::ConsoleCommand_ShowOccluders(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_ShowOccluders) {
        ConsoleWrite("Occluder display disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_ShowOccluders;
    } else {
        ConsoleWrite("Occluder display enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_ShowOccluders;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_WaterShow (0x00665CA0).
int32_t CWorld::ConsoleCommand_WaterShow(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_Water) {
        ConsoleWrite("Water disabled", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_Water;
    } else {
        ConsoleWrite("Water enabled", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_Water;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowTris (0x00665E20).
// Draws the world in wireframe (CGWorldFrame disables GxMasterEnable_PolygonFill).
int32_t CWorld::ConsoleCommand_ShowTris(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_Wireframe) {
        CWorld::enables &= ~Enables::Enable_Wireframe;
    } else {
        CWorld::enables |= Enables::Enable_Wireframe;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowNormals (0x00665E50).
int32_t CWorld::ConsoleCommand_ShowNormals(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_ShowNormals) {
        CWorld::enables &= ~Enables::Enable_ShowNormals;
    } else {
        CWorld::enables |= Enables::Enable_ShowNormals;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_ShowQuery (0x00665F60).
// Shows collision query facets (CMap::TestQueryAdd, CWorldScene::RenderCollisionDebug).
int32_t CWorld::ConsoleCommand_ShowQuery(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_CollisionDebug) {
        ConsoleWrite("show query disabled.", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_CollisionDebug;
    } else {
        ConsoleWrite("show query enabled.", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_CollisionDebug;
    }

    return 1;
}

// Debug feature: world render mode.
// 0.5.3 reference: CWorld::ConsoleCommand_DebugZones (0x00665E80).
// With Enable_ZoneBounds set, the terrain outside the player's zone draws plain white (see ZoneDebugIsInCurrentZone and
// CMapRenderChunk::RenderZoneDebug). 0.5.3 also sent a client message (opcode 10, the on/off byte) asking the server
// for its zone map (server message 11, filled by ZoneDebugInitialize's handler); that opcode does not map to 3.3.5, so the port
// uses the client's own area data and only the local bit is toggled.
int32_t CWorld::ConsoleCommand_DebugZones(const char* command, const char* arguments) {
    if (CWorld::enables & Enables::Enable_ZoneBounds) {
        ConsoleWrite("Zone boundary visuals disabled", DEFAULT_COLOR);
        CWorld::enables &= ~Enables::Enable_ZoneBounds;
    } else {
        ConsoleWrite("Zone boundary visuals enabled", DEFAULT_COLOR);
        CWorld::enables |= Enables::Enable_ZoneBounds;
    }

    return 1;
}

// Debug feature: normal projection toggle.
// 0.5.3 reference: CWorld::ConsoleCommand_Proj (0x00665DF0).
int32_t CWorld::ConsoleCommand_Proj(const char* command, const char* arguments) {
    GxMasterEnableSet(GxMasterEnable_NormalProjection, !GxMasterEnable(GxMasterEnable_NormalProjection));
    return 1;
}

// Debug feature: detail doodad test (read by CMapChunk detail doodad creation).
// 0.5.3 reference: CWorld::ConsoleCommand_DetailDoodadTest (0x00665FB0).
int32_t CWorld::ConsoleCommand_DetailDoodadTest(const char* command, const char* arguments) {
    if (CWorld::detailDoodadTest) {
        ConsoleWrite("Detail doodad debug test disabled.", DEFAULT_COLOR);
        CWorld::detailDoodadTest = 0;
    } else {
        ConsoleWrite("Detail doodad debug test enabled.", DEFAULT_COLOR);
        CWorld::detailDoodadTest = 1;
    }

    return 1;
}

// Debug feature: world console command.
// 0.5.3 reference: CWorld::ConsoleCommand_GroupOnly (0x00666040).
// 0.5.3 switched CMapObj::maxRLevel, the portal recursion limit CMapObj::RRenderThruPortals tests (level <=
// maxRLevel), between 0, the camera's group only, and CMapObj::DEFAULT_RLEVEL (10). 3.3.5 keeps the limit as
// s_maxPortalDepth (CMapObj::RenderThruPortals returns past it), also 10.
static const uint32_t DEFAULT_PORTAL_DEPTH = 10;

int32_t CWorld::ConsoleCommand_GroupOnly(const char* command, const char* arguments) {
    if (s_maxPortalDepth == DEFAULT_PORTAL_DEPTH) {
        s_maxPortalDepth = 0;
        ConsoleWrite("Rendering only current group", DEFAULT_COLOR);
    } else {
        s_maxPortalDepth = DEFAULT_PORTAL_DEPTH;
        ConsoleWrite("Rendering all visible groups (standard)", DEFAULT_COLOR);
    }

    return 1;
}

// Debug feature: world console command.
// 0.5.3 reference: CWorld::ConsoleCommand_MapObjLightMode (0x00665B10).
// 0.5.3 toggled enables bit 0x400, Enable_VertexLight ("MapObj vertex light enabled." / "MapObj lightmaps enabled."),
// which 0.5.3 CMapObj::PrepareUpdate read with Enable_MapObjLight to light WMOs by vertex color instead of their
// lightmaps. 3.3.5 WMOs have no lightmaps, and 0.9.1 already reused the bit as Enable_Footprints. The port keeps the
// switch and its messages on a flag of its own, with no visible effect, and leaves the footprints alone.
static bool s_mapObjVertexLight;

int32_t CWorld::ConsoleCommand_MapObjLightMode(const char* command, const char* arguments) {
    s_mapObjVertexLight = !s_mapObjVertexLight;
    ConsoleWrite(s_mapObjVertexLight ? "MapObj vertex light enabled." : "MapObj lightmaps enabled.", DEFAULT_COLOR);
    return 1;
}

// Debug feature: world console commands, the water settings.
// 0.5.3 references: CWorld::ConsoleCommand_WaterMaxLOD (0x00665CF0), ConsoleCommand_WaterWaves (0x00665D40),
// ConsoleCommand_WaterSpecular (0x00665D60). They read a number into CMapArea::ccWaterMaxLOD (clamped to 0..4),
// ccWaterWaves and ccWaterSpecular, and nothing in 0.5.3 reads those three: they had no effect there either. The
// 3.3.5 liquid system has nothing like them. The port keeps the values, with 0.5.3's clamp, and has no effect.
static int32_t s_waterMaxLOD;
static int32_t s_waterWaves;
static int32_t s_waterSpecular;

int32_t CWorld::ConsoleCommand_WaterMaxLOD(const char* command, const char* arguments) {
    s_waterMaxLOD = SStrToInt(arguments ? arguments : "0");
    s_waterMaxLOD = s_waterMaxLOD < 0 ? 0 : (s_waterMaxLOD > 4 ? 4 : s_waterMaxLOD);
    return 1;
}

int32_t CWorld::ConsoleCommand_WaterWaves(const char* command, const char* arguments) {
    s_waterWaves = SStrToInt(arguments ? arguments : "0");
    return 1;
}

int32_t CWorld::ConsoleCommand_WaterSpecular(const char* command, const char* arguments) {
    s_waterSpecular = SStrToInt(arguments ? arguments : "0");
    return 1;
}

// The log of the enumTextures commands: Logs\<name>_<time stamp>.log, or null without a name.
static HSLOG OpenTextureLog(const char* arguments) {
    if (!arguments || !*arguments) {
        ConsoleWrite("Must specify log file name.", DEFAULT_COLOR);
        return nullptr;
    }

    char timeStamp[256];
    char path[256];
    OsGetTimeStamp(timeStamp, sizeof(timeStamp));
    OsCreateDirectory("Logs", 0);
    SStrPrintf(path, sizeof(path), "Logs\\%s_%s.log", arguments, timeStamp);

    HSLOG log = nullptr;

    if (!SLogCreate(path, 0, &log)) {
        return nullptr;
    }

    return log;
}

// Debug feature: world console command.
// 0.9.1 reference: CWorld::ConsoleCommand_EnumTextures (0x0042B5C4); 0.5.3 (0x00666150) wrote beside the executable.
// Both ended the log with "Terrain Texture in Mbytes", CMap::GetTextureUseage over the chunks' layer and shadow
// textures; that line is missing here.
int32_t CWorld::ConsoleCommand_EnumTextures(const char* command, const char* arguments) {
    HSLOG log = OpenTextureLog(arguments);

    if (!log) {
        return 0;
    }

    TextureLogTextures(log);
    SLogClose(log);

    return 1;
}

// Debug feature: world console command.
// 0.9.1 reference: CWorld::ConsoleCommand_EnumTextureGxCache (0x0042C818); 0.5.3 (0x00666210).
int32_t CWorld::ConsoleCommand_EnumTextureGxCache(const char* command, const char* arguments) {
    HSLOG log = OpenTextureLog(arguments);

    if (!log) {
        return 0;
    }

    TextureLogGxCache(log);
    SLogClose(log);

    return 1;
}

// 0.5.3 reference: CWorld::GetCounts (0x00665080) / CMap::GetCounts (0x00679070): the map objects in use, then the
// free ones, by type. 0.5.3 counted them itself; the port reads the map's object heaps. 0.5.3's chunk layers and
// chunk textures have no heap in 3.3.5 and stay 0.
void CWorld::GetCounts(int32_t counts[MAP_COUNT_TYPES * 2]) {
    const uint32_t* heaps[MAP_COUNT_TYPES] = { CMap::areaHeap, CMap::doodadDefHeap, CMap::chunkHeap, nullptr, nullptr, CMap::mapObjDefHeap, CMap::mapObjDefGroupHeap, CMap::entityHeap, CMap::lightHeap, CMap::baseObjLinkHeap, CMap::cacheLightHeap };

    OBJALLOCGLOBALS* globals = GetObjAllocGlobals();
    STORM_ASSERT(globals);

    for (uint32_t i = 0; i < MAP_COUNT_TYPES; i++) {
        counts[i] = 0;
        counts[MAP_COUNT_TYPES + i] = 0;

        if (heaps[i] && *heaps[i] < globals->objects.Count()) {
            CObjectHeapList& list = globals->objects[*heaps[i]];
            counts[i] = list.BlocksAllocated();
            counts[MAP_COUNT_TYPES + i] = list.TotalHeaps() * list.GetObjectsPerBlock() - counts[i];
        }
    }

    ReleaseObjAllocGlobals();
}

// 0.5.3 reference: CWorld::QueryChunkName (0x00665090): the name of the WMO group the camera is in, or an empty
// string. 0.5.3's CWorldScene::LocateViewer3 copied it to currentChunkName; 3.3.5 keeps no copy.
const char* CWorld::QueryChunkName() {
    CMapObjDef* mapObjDef = CWorldScene::s_viewerMapObjDef;

    if (!mapObjDef || !mapObjDef->mapObj || !CWorldScene::s_viewerMapObjGroups.Count()) {
        return "";
    }

    const char* name = mapObjDef->mapObj->GetGroupName(CWorldScene::s_viewerMapObjGroups[0]);
    return name ? name : "";
}

// Port: the caller's line of the performance display (ScrnPerfSetTextFunction; no client installs one): what the
// world last drew, and FMOD's share of the CPU (0.5.3's "miles %d%%", on its totals line).
static void WorldPerfText(char* text, int32_t size, void* param) {
    SStrPrintf(text, size, "%5u chunks, %5u doodads, sound %u%%", CWorldScene::s_chunksRendered, CWorldScene::nDoodadsRendered, SndGetCPUPerformance());
}

// Port: the top-level zone of an area (its last m_parentAreaID ancestor), or 0 for no area.
static int32_t ZoneDebugTopZone(int32_t areaId) {
    // Bounded, in case of a parent loop in the data.
    for (int32_t depth = 0; areaId && depth < 8; depth++) {
        const AreaTableRec* area = g_areaTableDB.GetRecord(areaId);

        if (!area || !area->m_parentAreaID) {
            break;
        }

        areaId = area->m_parentAreaID;
    }

    return areaId;
}

// 0.5.3 reference: ZoneDebugIsInCurrentZone (0x0060F290); 0.9.1 ZoneDebugIsInCurrentZone (0x002B483C).
// 0.9.1 compared the zone numbers of the server map at (x, y) and at the active player's position, and returned true
// without a player. Port: compares the top-level zone of the terrain area at (x, y) (the MCNK area id, through
// CMap::QueryAreaIdTerrain) with that of the player's zone (CGGameUI::m_areaID, from CGGameUI::NewZoneFeedback). It
// returns true when either is unknown (no player zone yet, an unloaded chunk, a chunk without area), so that only the
// terrain known to be in another zone turns white.
bool ZoneDebugIsInCurrentZone(float x, float y) {
    int32_t playerZone = ZoneDebugTopZone(CGGameUI::m_areaID);

    if (!playerZone) {
        return true;
    }

    C3Vector position(x, y, 0.0f);
    int32_t zone = ZoneDebugTopZone(CMap::QueryAreaIdTerrain(&position));
    return !zone || zone == playerZone;
}

// Debug feature: registers the 0.5.3 CWorld::Initialize console commands missing from 3.3.5.
void CWorld::DebugRegisterConsoleCommands() {
    ScrnPerfSetTextFunction(WorldPerfText, nullptr);

    ConsoleCommandRegister("mapObjLightMode", CWorld::ConsoleCommand_MapObjLightMode, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("waterShow", CWorld::ConsoleCommand_WaterShow, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showWater", CWorld::ConsoleCommand_WaterShow, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("waterMaxLOD", CWorld::ConsoleCommand_WaterMaxLOD, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("waterWaves", CWorld::ConsoleCommand_WaterWaves, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("waterSpecular", CWorld::ConsoleCommand_WaterSpecular, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("enumTextures", CWorld::ConsoleCommand_EnumTextures, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("enumTextureGxCache", CWorld::ConsoleCommand_EnumTextureGxCache, CATEGORY_GRAPHICS, nullptr);

    // 0.5.3 compiled these handlers but never registered them, so no command name survives;
    // the names below are made up from the handler names.
    ConsoleCommandRegister("showTerrain", CWorld::ConsoleCommand_ShowTerrain, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showDoodads", CWorld::ConsoleCommand_ShowDoodads, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showCollision", CWorld::ConsoleCommand_ShowCollision, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showAABoxes", CWorld::ConsoleCommand_ShowAABoxes, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showMapObjBSP", CWorld::ConsoleCommand_ShowMapObjBSP, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("debugBSP", CWorld::ConsoleCommand_DebugBSP, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showMapObjLight", CWorld::ConsoleCommand_ShowMapObjLight, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showMapObjTex", CWorld::ConsoleCommand_ShowMapObjTex, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showCrappyBatches", CWorld::ConsoleCommand_ShowCrappyBatches, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showMapObjs", CWorld::ConsoleCommand_ShowMapObjs, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showPortals", CWorld::ConsoleCommand_ShowPortals, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("portalVis", CWorld::ConsoleCommand_PortalVis, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showTris", CWorld::ConsoleCommand_ShowTris, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showNormals", CWorld::ConsoleCommand_ShowNormals, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("showQuery", CWorld::ConsoleCommand_ShowQuery, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("debugZones", CWorld::ConsoleCommand_DebugZones, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("proj", CWorld::ConsoleCommand_Proj, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("detailDoodadTest", CWorld::ConsoleCommand_DetailDoodadTest, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("groupOnly", CWorld::ConsoleCommand_GroupOnly, CATEGORY_GRAPHICS, nullptr);

    // Port additions, with names of the port's.
    ConsoleCommandRegister("showOccluders", CWorld::ConsoleCommand_ShowOccluders, CATEGORY_GRAPHICS, nullptr);
}

#endif
