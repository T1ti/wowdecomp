#ifndef WOW_SOURCE_WORLDCLIENT_TYPES_H
#define WOW_SOURCE_WORLDCLIENT_TYPES_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Services/Types.h"

// Input to CMap::ObjectCreate, separate from entity static/runtime flags.
enum MAP_OBJECT_CREATE_FLAGS : uint32_t {
    MAP_OBJECT_CREATE_FLAG_COLLIDABLE = 0x1,
    MAP_OBJECT_CREATE_FLAG_NO_BLOB_SHADOW = 0x2,
    MAP_OBJECT_CREATE_FLAG_ALWAYS_ANIMATE = 0x4,
    MAP_OBJECT_CREATE_FLAG_LINK_MULTIPLE_WMO_GROUPS = 0x8,
    MAP_OBJECT_CREATE_FLAG_USE_CHARACTER_AMBIENT = 0x10,
    MAP_OBJECT_CREATE_FLAG_UNKNOWN_5 = 0x20,
};

// Keep native allocation-bit extraction in its original shift/AND form.
constexpr int32_t MAP_OBJECT_CREATE_MULTIPLE_GROUPS_SHIFT = 3;

class CMapChunk;
class CMapChunkDoodadDefLink;
class CMapDoodadDef;
class CMapObjDef;
class CMapObjDefGroup;
class CMapObjDefMapObjDefGroupLink;

class CMapAreaTexture {
    public:
    /* 0000 */ char* m_texName;
    /* 0004 */ HTEXTURE m_texture;
};

class CMapChunkDoodadDefLink {
    public:
    /* 0000 */ uint32_t m_objectIndex;
    /* 0004 */ CMapDoodadDef* m_owner;
    /* 0008 */ CMapChunk* m_ref;
    /* 000C */ TSLink<CMapChunkDoodadDefLink> m_refLink;
    /* 0014 */ TSLink<CMapChunkDoodadDefLink> m_ownerLink;
};

class CMapObjDefMapObjDefGroupLink {
    public:
    /* 0000 */ uint32_t m_objectIndex;
    /* 0004 */ CMapObjDefGroup* m_owner;
    /* 0008 */ CMapObjDef* m_ref;
    /* 000C */ TSLink<CMapObjDefMapObjDefGroupLink> m_refLink;
    /* 0014 */ TSLink<CMapObjDefMapObjDefGroupLink> m_ownerLink;
};

// CWorld::enables. The names come from the 0.5.3 symbols (CWorld::Enables), except where a bit's meaning changed by
// 3.3.5; the comments give the 0.5.3 name and use of those. "Unread in 3.3.5": no release code tests the bit (the cvar
// or command that sets it may remain); the port's debug and tool features may read it.
// The switches around the word, client by client:
// - 0.5.3 and 0.8: the CWorld::ConsoleCommand_* render modes (World_Debug.cpp), compiled in but never registered. The
//   Lua ToggleTris, TogglePortals, ToggleCollision and ToggleCollisionDisplay were already return-0 stubs (GameUI.cpp).
// - 0.9.1: the unregistered render modes are gone. The cvars lightMaps (CWorldParam::LightMapsCallback, a return-0
//   stub since 0.5.3), fullAlpha, doodadAnim, triangleStrips, trilinear and anisotropic still exist; 3.3.5 dropped
//   them. showSimpleDoodads sets CWorld::bShowSimpleDoodads, read by nothing in 0.5.3, 0.9.1 or 3.3.5.
// - 3.3.5: the commands left that switch this word are showDetailDoodads, showCull, showShadow, showLowDetail and
//   waterParticulates (CWorld::Initialize registers them, with showSimpleDoodads). The Lua debug toggles, the performance display and GetDebugStats fold
//   into one return-0 stub (0x008E5250). The bits CWorldParam::Initialize's cvars set are Lod, Shadow, Footprints,
//   ObjectFade, ObjectFadeZFill and Specular, plus PixelShaders from the hardware.
// - 4.1: no world console commands are left, and nothing but World::Initialize and four cvar callbacks sets the word.
//   World::s_enables (World::GetEnables/SetEnables, initial mask 0xB7FF) renumbers it and takes in enables2's switches.
//   Matched by their readers (World::GetEnables tests) and cvar callbacks, 4.1 bit = 3.3.5 bit:
//     0x1 Doodads (CWorldView::CullDoodads), 0x2 Chunks (CWorldScene::RenderChunks*), 0x10 Shadow
//     (CMapRenderChunk::AllocShadowTexture), 0x20 MapObjs (CWorldView::GatherMapObjDefGroup), 0x80 DetailDoodads
//     (CWorldScene::RenderDetailDoodads), 0x200 Water (GatherMapObjDefGroupLiquids, CullChunks), 0x400 Particulates
//     (CWorldView::UpdateViewerLiquid), 0x800 enables2 ProjectedTextures (ProjectedTexturesCallback), 0x1000 Culling
//     (gates CWorldView::UpdateOcclusion, as Enable_Culling does UpdateOcclusion in 3.3.5), 0x2000 ObjectFade
//     (ObjectFadeCallback, AddDoodadDefModelToModelScene), 0x4000 ObjectFadeZFill (CMapDoodadDef::UpdateBounds),
//     0x20000 enables2 HwPcf (HWPCFCallback, World::InitializeShaderEffects), 0x40000 Portals (CMapObj::RenderGroupDebug
//     draws CMapObj::RenderPortals), 0x100000 ShowOccluders, 0x1000000 CollisionDebug (CMap::TestQueryRender in
//     CWorldScene::Render), 0x2000000 Wireframe (World::Render turns polygon fill off), 0x4000000 ShowNormals
//     (RenderGroupDebug draws CMapObj::RenderNormals).
//   New in 4.1: 0x8000000 draws CWorldMap::RenderFlightBounds. Unmatched: 0x4 and 0x40 (GatherMapObjDefGroup,
//   CWorldView::RenderAlpha's draw-list flush) and 0x200000 (with a CWorldView flag, UpdateOcclusion). No 4.1 reader
//   tests the bits for the 3.3.5 Lod, Texture, Sky, Collision, MapObjLight, Footprints, MapObjTex, DebugBSP,
//   CrappyBatches, ZoneBounds, MapObjBSP, AABoxes, Trilinear, LowDetail, Specular, PixelShaders or Anisotropic.
//   4.1 has no separate debug switch system: its debug displays are these bits and CMapObj::s_renderMode (8 WMO
//   renderers, read by CMapObj::RenderGroupDebug, set by nothing). Its other debug code has no switch left:
//   CMapObjRender::RenderDebug is empty, DepthCache's depth-range dump keeps its own two floats that only World::Destroy
//   sets (DepthCache::SetDepthRangeDump), and CWorldMap::SetHitTestDebug runs only for a caller that passes
//   CWorldMap::VectorIntersect a World::HitTestDebugItem.
enum Enables : uint32_t {
    Enable_Doodads = 1,
    Enable_Chunks = 2,
    // 0.5.3 CMap::UpdateChunks and CMapChunk::Render, 0.9.1 CMapChunk::Update and Render read it. Unread in 3.3.5
    // (CWorldParam::LodCallback still sets it).
    Enable_Lod = 4,
    // Unread in 0.5.3, 0.9.1 and 3.3.5.
    Enable_Texture = 8,
    // Unread in 0.5.3, 0.9.1 and 3.3.5.
    Enable_Sky = 16,
    Enable_Culling = 32,
    Enable_Shadow = 64,
    // 0.5.3 CWorldScene::RenderDoodads and CGGameObject_C::ObjectPostAnimate drew the doodads' collision. Unread in 3.3.5.
    Enable_Collision = 128,
    Enable_MapObjs = 0x100,
    Enable_MapObjLight = 0x200,
    // 0.5.3 Enable_VertexLight: CMapObj::PrepareUpdate lit WMOs by vertex color instead of lightmaps
    // (CWorld::ConsoleCommand_MapObjLightMode). Repurposed by 0.9.1 for footprints (CWorldParam::ShowFootPrintsCallback,
    // CMap::RenderFootprints), as in 3.3.5.
    Enable_Footprints = 0x400,
    Enable_MapObjTex = 0x800,
    // The portal display: CMapObj::RenderGroup draws the WMO portals (0.5.3 CWorld::ConsoleCommand_ShowPortals).
    Enable_Portals = 0x1000,
    // 0.5.3 Enable_PortalVis: CWorld::ConsoleCommand_PortalVis ("Portal vis enabled/disabled.") toggled it, and nothing
    // in 0.5.3 or 0.8 read it; 0.9.1 dropped the command, and no client has a portal culling switch since. Repurposed
    // with the occluders (in 3.0.2, absent from 0.9.1): CWorldScene::UpdateOcclusion keeps the occluders it used for
    // CWorldScene::RenderOccluders to draw, and CWorldScene::RenderClipVolumes draws the occlusion volumes. Nothing in
    // 3.0.2 or 3.3.5 sets it; no name for the new use survives. 4.1 keeps it as 0x100000 (CWorldView::UpdateOcclusion,
    // CWorldScene::RenderClipVolumes), still never set. The port's showOccluders command sets it; portalVis is now a
    // port switch of its own (DebugEnable_NoPortalCulling).
    Enable_ShowOccluders = 0x2000,
    // 0.5.3 Enable_NoFullAlpha (CWorldParam::FullAlphaCallback; CMap::LoadDoodadModel). The same switch by 3.3.5, the
    // objectFade cvar (CWorldParam::ObjectFadeCallback; CWorldScene::AddDoodadDefModelToModelScene).
    Enable_ObjectFade = 0x4000,
    // 0.5.3 Enable_NoAnimation (CWorldParam::DoodadAnimCallback; nothing in 0.5.3 read it, 0.9.1 CMap::LoadDoodadModel
    // did). Repurposed in 3.3.5 for the objectFadeZFill cvar (CWorldParam::ObjectFadeZFillCallback; CMapDoodadDef::UpdateBounds).
    Enable_ObjectFadeZFill = 0x8000,
    // Set by 0.5.3 CWorld::ConsoleCommand_DebugBSP, read by nothing; 0.9.1 reads it as CMap::enableTriangleStrips
    // (CWorldParam::TriangleStripsCallback, CMap::Load). Unread in 3.3.5.
    Enable_DebugBSP = 0x10000,
    // Unread in 0.5.3 (only CWorld::ConsoleCommand_ShowCrappyBatches tests it) and in 3.3.5.
    Enable_CrappyBatches = 0x20000,
    // 0.5.3 CMapChunk::RenderLayers drew the zone display (CWorld::ConsoleCommand_DebugZones). Unread in 3.3.5.
    Enable_ZoneBounds = 0x40000,
    // 0.5.3 CMapObj::PrepareUpdate drew WMOs with RenderGroupBsp (CWorld::ConsoleCommand_ShowMapObjBSP). Unread in 3.3.5.
    Enable_MapObjBSP = 0x80000,
    Enable_DetailDoodads = 0x100000,
    // 0.5.3 Enable_ShowQuery (CWorld::ConsoleCommand_ShowQuery): the same use in 3.3.5 (CMapObjGroup::GetTrisFromQuery,
    // CMapChunk::Intersect, CWorldScene::Render).
    Enable_CollisionDebug = 0x200000,
    // 0.5.3 CWorldScene::RenderDoodads drew the doodads' boxes (CWorld::ConsoleCommand_ShowAABoxes). Unread in 3.3.5.
    Enable_AABoxes = 0x400000,
    // 0.5.3 CWorldParam::TrilinearCallback; 0.9.1 ObjectModelCreate and CMap::LoadDoodadModel read it. Unread in 3.3.5.
    Enable_Trilinear = 0x800000,
    Enable_Water = 0x1000000,
    Enable_Particulates = 0x2000000,
    Enable_LowDetail = 0x4000000,
    Enable_Specular = 0x8000000,
    Enable_PixelShaders = 0x10000000,
    // 0.5.3 Enable_ShowTris (CWorld::ConsoleCommand_ShowTris): the same use in 3.3.5 (CGWorldFrame::OnWorldRender).
    Enable_Wireframe = 0x20000000,
    Enable_ShowNormals = 0x40000000,
    // 0.5.3 CWorldParam::AnisotropicCallback; 0.5.3 and 0.9.1 read it when loading textures. Unread in 3.3.5.
    Enable_Anisotropic = 0xFFFFFFFF80000000,
    // 0.9.1's was 0x7100B73: 3.3.5 adds Enable_ObjectFade.
    Enable_InitialMask = 0x7104B73,
};

// Port: CWorld::debugEnables, the switches of the debug and tool builds that CWorld::enables has no bit for.
enum DebugEnables : uint32_t {
    // Portal culling off: WMO groups draw without being culled to the portals the camera sees them through (the portalVis
    // command; the editor's See-Through WMOs builds on it); see CWorld::debugEnables.
    DebugEnable_NoPortalCulling = 1,
};

// CWorld::enables2 is a separate feature word.
enum Enables2 {
    Enable_VertexShader = 1,
    Enable_HwPcf = 2,
    Enable_ProjectedTextures = 4,
};

enum MapObjFlag {
    MAPOBJ_FLAG_NONE = 0,
    MAPOBJ_FLAG_UNPLACED = 1,
    MAPOBJ_FLAG_INTERIOR = 2,
    MAPOBJ_FLAG_EXTERIOR = 4,
    MAPOBJ_FLAG_REFS_CREATED = 8,
    MAPOBJ_FLAG_GROUP_INIT = 16,
    MAPOBJ_FLAG_DISABLED = 32,
    MAPOBJ_FLAG_IMPASSABLE = 64,
    MAPOBJ_FLAG_PREPARED = 128,
    MAPOBJ_FLAG_NO_HITTEST = 0x100,
    MAPOBJ_FLAG_IN_MAPOBJ = 0x200,
    MAPOBJ_FLAG_NO_DEPTH_SORT = 0x400,
    MAPOBJ_FLAG_BIODOME = 0x800,
    MAPOBJ_FLAG_PROJ_TEX = 0x1000,
    MAPOBJ_FLAG_NO_MAPOBJ_LINK = 0x2000,
    MAPOBJ_FLAG_ALL_LOADED = 0x4000,
    MAPOBJ_FLAG_INT_FOG = 0x8000,
    MAPOBJ_FLAG_MAPOBJDEF = 0x10000,
    MAPOBJ_FLAG_SHADOW_20000 = 0x20000,
};

struct SIffChunk {
    // Chunk tags the client compares; the file stores each tag byte-reversed, so the dword reads as the tag.
    enum TOKEN : uint32_t {
        TOKEN_MAHO = 0x4D41484F, // 'MAHO'
        TOKEN_MAOF = 0x4D414F46, // 'MAOF'
        TOKEN_MARE = 0x4D415245, // 'MARE'
        TOKEN_MCAL = 0x4D43414C, // 'MCAL'
        TOKEN_MCCV = 0x4D434356, // 'MCCV'
        TOKEN_MCLQ = 0x4D434C51, // 'MCLQ'
        TOKEN_MCLY = 0x4D434C59, // 'MCLY'
        TOKEN_MCNK = 0x4D434E4B, // 'MCNK'
        TOKEN_MCNR = 0x4D434E52, // 'MCNR'
        TOKEN_MCRF = 0x4D435246, // 'MCRF'
        TOKEN_MCSE = 0x4D435345, // 'MCSE'
        TOKEN_MCSH = 0x4D435348, // 'MCSH'
        TOKEN_MCVP = 0x4D435650, // 'MCVP'
        TOKEN_MCVT = 0x4D435654, // 'MCVT'
        TOKEN_MHDR = 0x4D484452, // 'MHDR'
        TOKEN_MH2O = 0x4D48324F, // 'MH2O'
        TOKEN_MTXF = 0x4D545846, // 'MTXF'
        TOKEN_MCIN = 0x4D43494E, // 'MCIN'
        TOKEN_MTEX = 0x4D544558, // 'MTEX'
        TOKEN_MMDX = 0x4D4D4458, // 'MMDX'
        TOKEN_MMID = 0x4D4D4944, // 'MMID'
        TOKEN_MWID = 0x4D574944, // 'MWID'
        TOKEN_MDDF = 0x4D444446, // 'MDDF'
        TOKEN_MFBO = 0x4D46424F, // 'MFBO'
        TOKEN_MVER = 0x4D564552, // 'MVER'
        TOKEN_MPHD = 0x4D504844, // 'MPHD'
        TOKEN_MAIN = 0x4D41494E, // 'MAIN'
        TOKEN_MODF = 0x4D4F4446, // 'MODF'
        TOKEN_MWMO = 0x4D574D4F, // 'MWMO'
    };

    /* 0000 */ uint32_t token; // TOKEN
    /* 0004 */ uint32_t size;
    /* 0008 */ void* data;
};

struct SMLayer {
    enum LAYER_FLAGS : int32_t {
        NONE = 0,
        ANIMATION_DIRECTION_MASK = 7,
        ANIMATION_SPEED_INDEX_MASK = 7,
        ANIMATED = 0x40,
        OVERBRIGHT = 0x80,
        USE_ALPHA_MAP = 0x100,
        ALPHA_MAP_COMPRESSED = 0x200,
        USE_CUBE_MAP_REFLECTION = 0x400,
        ANIMATED_OR_OVERBRIGHT = 0xC0,
        BIG_ALPHA_MERGE_BLOCK_MASK = 0x4C0,
    };

    enum LAYER_BITS : int32_t {
        ANIMATION_SPEED_SHIFT = 3,
    };

    /* 0000 */ uint32_t textureId;
    /* 0004 */ uint32_t flags;
    /* 0008 */ uint32_t offsetInMCAL;
    /* 000C */ uint32_t effectId; // GroundEffectTexture ID; remains 32-bit in 3.3.5.
};

struct SMOPoly {
    enum FLAGS : uint8_t {
        F_TRANSITION = 0x01,
        F_NOCAMCOLLIDE = 0x02,
        F_DETAIL = 0x04,
        F_COLLISION = 0x08,
        F_HINT = 0x10, // 0.5.3 name; no 3.3.5 reader found.
        F_RENDER = 0x20,
        UNKNOWN_0x40 = 0x40,
        F_COLLIDE_HIT = 0x80, // Temporary BSP-query mark, cleared after the query.
    };

    // Face ignore bits above the flag byte, tested against the face material by the segment BSP queries.
    enum IGNORE_FLAGS : uint16_t {
        IGNORE_BLENDED = 0x100,
        IGNORE_OPAQUE = 0x200,
    };

    /* 0000 */ uint8_t flags;
    /* 0001 */ uint8_t materialId;
};

struct SMOPortalRef {
    /* 0000 */ uint16_t portalIndex;
    /* 0002 */ uint16_t groupIndex;
    /* 0004 */ int16_t side;
    /* 0006 */ uint16_t filler;
};

typedef float DepthCoordTable[256];

#endif
