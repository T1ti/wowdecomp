#include "WoW/Source/WorldClient/WorldConstants.h"
#include "WoW/Common/Types.h"
#include "MinimapFrame.h"
#include "WoW/Source/Game/GameClient/Minimap.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Services/Texture.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include <new>
#include <typeinfo>
#include "Engine/Source/Base/Coordinate.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Frame/CRenderBatch.h"
#include "Engine/Source/Frame/CScriptObject.h"
#include "Engine/Source/Frame/CScriptRegion.h"
#include "Engine/Source/Frame/CSimpleTexture.h"
#include "Engine/Source/FrameXML/XMLTree.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/DB/Rec/AreaPOIRec.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/Types.h"
#include <cmath>
#include <cfloat>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Ui/CGWorldStateInfo.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Gx/Gx.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/Ui/WorldMap.h"
#include "WoW/Source/Ui/BattlefieldInfo.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/DB/Rec/VehicleRec.h"
#include "WoW/Source/Object/ObjectClient/Vehicle_C.h"
#include "WoW/Source/Object/ObjectClient/VehiclePassenger_C.h"
#include <ctime>
#include <malloc.h>
#include "WoW/Source/Ui/PartyFrame.h"
#include "WoW/Source/Object/GameObjectDef.h"
#include "WoW/Source/Ui/RaidInfo.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"
#include "Engine/Source/Event/CMouseEvent.h"
#include "Engine/Source/ShaderEffect/Types.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "WoW/Source/DB/Rec/SpellIconRec.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Ui/SpellBookFrame.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/Base/Handle.h"

static const float ICON_SIZE = 0.0125f;

// STATIC: 0x00ACEBAC
int32_t CGMinimapFrame::s_scaleChanged = 1;

// STATIC: 0x00ACEBB0
const char* CGMinimapFrame::s_objectTypeName = "Minimap";

// STATIC: 0x00ACEBB4
int32_t CGMinimapFrame::s_metatable = LUA_NOREF;

// STATIC: 0x00BEBA44
float CGMinimapFrame::s_blipSize4;

// STATIC: 0x00BEBA48
float CGMinimapFrame::s_blipHalfSize3;

// STATIC: 0x00BEBA4C
float CGMinimapFrame::s_blipSize3;

// STATIC: 0x00BEBA50
float CGMinimapFrame::s_blipHalfSize2;

// STATIC: 0x00BEBA54
float CGMinimapFrame::s_blipSize2;

// STATIC: 0x00BEBA58
float CGMinimapFrame::s_blipHalfSize1;

// STATIC: 0x00BEBA5C
float CGMinimapFrame::s_blipSize1;

// STATIC: 0x00BEBA60
int32_t CGMinimapFrame::s_objectType;

// STATIC: 0x00BEBA6C
int32_t CGMinimapFrame::s_rotateMinimap;

// STATIC: 0x00BEBA70
float CGMinimapFrame::s_facing;

// STATIC: 0x00BEBA8C
C2Vector CGMinimapFrame::s_pingPosition;

// STATIC: 0x00BEBA88
CGMinimapFrame* CGMinimapFrame::s_minimapFrame;

// STATIC: 0x00BEBA9C
CDataAllocator CGMinimapFrame::s_simpleMinimapHeap(sizeof(CGMinimapFrame), 1);

// STATIC: 0x00BF7FC8
C3Vector CGMinimapFrame::s_blipQuads[3][4];

// STATIC: 0x00BEBA64
const TrackingTypeInfo* CGMinimapFrame::s_trackingInfo;

// STATIC: 0x00BEBA68
int32_t CGMinimapFrame::s_trackingSpell;

// STATIC: 0x00BEBA04
static CTexture* s_vehicleBlipTextures[7];

// STATIC: 0x00BEBA20
static CTexture* s_arrowPartyTexture;

// STATIC: 0x00BEBA24
CTexture* s_arrowStaticTexture;

// STATIC: 0x00BEBA28
CTexture* s_arrowCorpseTexture;

// STATIC: 0x00BEBA2C
CTexture* s_arrowPOITexture;

// STATIC: 0x00BEBA30
CTexture* s_minimapMaskTexture;

// STATIC: 0x00BEBA34
CTexture* s_classBlipTexture;

// STATIC: 0x00BEBA38
CTexture* s_objectBlipTexture;

// STATIC: 0x00BEBA3C
CTexture* s_iconTexture;

// Icon cells in the minimap object icon atlas, a square grid (inferred name).
static const uint32_t NUM_MINIMAP_ICONS = 196;

// Cells in the class blip atlas, two rows of eight (inferred name).
static const uint32_t NUM_CLASS_BLIPS = 16;

// STATIC: 0x00BF6148
static C2Vector s_iconTexCoords[NUM_MINIMAP_ICONS][4];

// STATIC: 0x00BF79C8
static C2Vector s_classBlipTexCoords[NUM_CLASS_BLIPS][4];

// STATIC: 0x00BF7BC8
static C2Vector s_blipTexCoords[32][4];

// STATIC: 0x00BEBA40
static int32_t s_inWorld;

enum MINIMAP_OBJECT_TYPES : uint32_t {
    // Current native subdivisions of the five-type reference domain.
    MINIMAP_RAID = 0,
    MINIMAP_PARTY = 1,
    MINIMAP_PLAYER_HOSTILE = 2,
    MINIMAP_PLAYER_OTHER_FACTION = 3,
    MINIMAP_PLAYER_SAME_FACTION = 4,
    MINIMAP_MONSTER_HOSTILE = 5,
    MINIMAP_MONSTER_NEUTRAL = 6,
    MINIMAP_MONSTER_FRIENDLY = 7,
    MINIMAP_OBJECT = 8,
    MINIMAP_QUEST_AVAILABLE = 9,
    MINIMAP_QUEST_COMPLETE = 10,
    MINIMAP_QUEST_REPEATABLE = 11,
    MINIMAP_UNUSED_12 = 12, // No producer in the current native paths.
    MINIMAP_FLIGHTMASTER = 13,
    MINIMAP_UNUSED_14 = 14, // No producer in the current native paths.
    MINIMAP_PET = 15,
    MINIMAP_VEHICLE_GROUND_UNOCCUPIED = 16,
    MINIMAP_VEHICLE_GROUND_OCCUPIED = 17,
    MINIMAP_VEHICLE_AIR_UNOCCUPIED = 18,
    MINIMAP_VEHICLE_AIR_OCCUPIED = 19,
    MINIMAP_VEHICLE_UNUSED = 20, // No producer in the current native paths.
    MINIMAP_VEHICLE_AIR_HORDE = 21,
    MINIMAP_VEHICLE_AIR_ALLIANCE = 22,
    MINIMAP_NUM_TYPES = 23,
};

// STATIC: 0x00BEB9A8
static uint32_t s_hoverObjects[MINIMAP_NUM_TYPES];

// STATIC: 0x00BEBA74
static uint32_t s_hoverPOIs;

// STATIC: 0x00BEBA78
static uint32_t s_hoverPOIDirections;

// STATIC: 0x00BEBA7C
static uint32_t s_hoverParty;

// STATIC: 0x00BEBA80
static uint64_t s_hoverRaid;

// STATIC: 0x00A11C50
const TrackingTypeInfo CGMinimapFrame::s_trackingTypes[15] = {
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_REPAIR, "MINIMAP_TRACKING_REPAIR", "Repair", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_VENDOR_FOOD, "MINIMAP_TRACKING_VENDOR_FOOD", "Food", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_VENDOR_POISON, "MINIMAP_TRACKING_VENDOR_POISON", "Poisons", 1u << CLASS_ROGUE },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_VENDOR_AMMO, "MINIMAP_TRACKING_VENDOR_AMMO", "Ammunition", (1u << CLASS_WARRIOR) | (1u << CLASS_HUNTER) | (1u << CLASS_ROGUE) },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_VENDOR_REAGENT, "MINIMAP_TRACKING_VENDOR_REAGENT", "Reagents", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_INNKEEPER, "MINIMAP_TRACKING_INNKEEPER", "Innkeeper", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_FLIGHT_MASTER, "MINIMAP_TRACKING_FLIGHTMASTER", "FlightMaster", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_STABLE_MASTER, "MINIMAP_TRACKING_STABLEMASTER", "StableMaster", 1u << CLASS_HUNTER },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_BATTLEMASTER, "MINIMAP_TRACKING_BATTLEMASTER", "BattleMaster", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_TRAINER_CLASS, "MINIMAP_TRACKING_TRAINER_CLASS", "Class", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_TRAINER_PROFESSION, "MINIMAP_TRACKING_TRAINER_PROFESSION", "Profession", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_AUCTIONEER, "MINIMAP_TRACKING_AUCTIONEER", "Auctioneer", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_NPC_FLAGS, UNIT_NPC_FLAGS::UNIT_NPC_FLAG_BANKER, "MINIMAP_TRACKING_BANKER", "Banker", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_GAMEOBJECT, TYPE_MAILBOX, "MINIMAP_TRACKING_MAILBOX", "Mailbox", 0x0 },
    { TRACKING_TYPE::TRACKING_TYPE_TRIVIAL_QUESTS, 0x0, "MINIMAP_TRACKING_TRIVIAL_QUESTS", "TrivialQuests", 0x0 },
};

// STATIC: 0x00BEBAB0
static MINIMAPQUAD s_quads[4] = {
    { { 0.0f, 0.0f, 0.5f, 0.5f }, C2Vector(0.0f, 0.0f) },
    { { 0.5f, 0.0f, 1.0f, 0.5f }, C2Vector(1.0f, 0.0f) },
    { { 0.5f, 0.5f, 1.0f, 1.0f }, C2Vector(1.0f, 1.0f) },
    { { 0.0f, 0.5f, 0.5f, 1.0f }, C2Vector(0.0f, 1.0f) },
};

// STATIC: 0x00BEBB10
static MINIMAPTILE s_tiles[MAX_MINIMAP_TILES];

// STATIC: 0x00BF5F10
static MINIMAPINDOOR s_indoor;

// STATIC: 0x00BF5FB8
static TSGrowableArray<POIINFO> s_poiInfo;

// STATIC: 0x00BF8058
static TSGrowableArray<C3Vector> s_blipVertices;

// STATIC: 0x00BF8068
static TSGrowableArray<C2Vector> s_blipTexCoords2;

// STATIC: 0x00BF8078
static TSGrowableArray<uint16_t> s_blipIndices;

// STATIC: 0x00BF8098
static TSGrowableArray<OBJINFO> s_objInfo[MINIMAP_NUM_TYPES];

// STATIC: 0x00BF5FC8
static C2Vector s_poiArrowPositions[3];

// STATIC: 0x00BF5FE0
static C2Vector s_partyArrowPositions[5];

// STATIC: 0x00BF6008
static C2Vector s_raidArrowPositions[CGRaidInfo::MAX_RAID_MEMBERS];

// STATIC: 0x00BF8088
static TSGrowableArray<POIDIRECTIONDATA> s_poiDirections;

// STATIC: 0x00A11F7C
static uint16_t s_arrowIndices[4] = { 0, 2, 1, 3 };

// STATIC: 0x00ACEC64
static float s_arrowRotation = 2.3561945f;

// STATIC: 0x00BF8208
static MEMBERINFO s_partyMembers[5];

// STATIC: 0x00BF8398
static MEMBERINFO s_raidMembers[CGRaidInfo::MAX_RAID_MEMBERS];

// STATIC: 0x00ACECE4
static uint16_t s_quadIndices[4] = { 0, 1, 2, 3 };

// STATIC: 0x00ACECEC
static uint16_t s_insideQuadIndices[4] = { 0, 1, 3, 2 };

// STATIC: 0x00ACECF4
static uint16_t s_insideIndices[4] = { 0, 1, 3, 2 };

// STATIC: 0x00ACECFC
static float s_indoorTexScale = 0.33333334f;

// INLINED
void CGMinimapFrame::operator delete(void* ptr) {
    if (ptr) {
        CGMinimapFrame::s_simpleMinimapHeap.PutData(ptr, nullptr, 0);
    }
}

// INLINED
int32_t CGMinimapFrame::GetObjectType() {
    if (!CGMinimapFrame::s_objectType) {
        CGMinimapFrame::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CGMinimapFrame::s_objectType;
}

// INLINED
inline void* CGMinimapFrame::Alloc(size_t bytes) {
    STORM_ASSERT(bytes <= s_simpleMinimapHeap.BytesPerData());
    return s_simpleMinimapHeap.GetData(0, typeid(CGMinimapFrame).raw_name(), SLOG_OBJECT);
}

// VERIFY: 185b6554 auto
// OFFSET: 0x00514230
CSimpleFrame* CGMinimapFrame::Create(CSimpleFrame* parent) {
    void* data = CGMinimapFrame::Alloc(sizeof(CGMinimapFrame));
    return data ? new (data) CGMinimapFrame(parent) : nullptr;
}

// VERIFY: 9c7a5302 auto
// OFFSET: 0x0057BC90
bool CGMinimapFrame::UpdateScale(bool force) {
    if (!CSimpleFrame::UpdateScale(force)) {
        return false;
    }

    CGMinimapFrame::s_scaleChanged = 1;
    return true;
}

// VERIFY: e963994e auto
// OFFSET: 0x0057BCC0
void CGMinimapFrame::UpdateRotation(float facing) {
    this->m_facing = facing;
    CGMinimapFrame::s_facing = facing;

    if (this->m_playerTexture) {
        if (g_rotateMinimapCVar->m_intValue) {
            facing = 0.0f;
        }

        this->m_playerTexture->SetRotation(facing, 0.5f, 0.5f);
    }
}

// VERIFY: 2d4505b3 auto
// OFFSET: 0x0057BE80
const char* CGMinimapFrame::GetObjectTypeName() {
    return CGMinimapFrame::s_objectTypeName;
}

// VERIFY: 54d9ac95 auto
// OFFSET: 0x0057BE90
int32_t CGMinimapFrame::GetScriptMetaTable() {
    return CGMinimapFrame::s_metatable;
}

// VERIFY: b0c85a44 auto
// OFFSET: 0x0057BEA0
void CGMinimapFrame::PostLoadXML(XMLNode* node, CStatus* status) {
    CSimpleFrame::PostLoadXML(node, status);

    const char* playerTexture = node->GetAttributeByName("minimapPlayerTexture");

    if (!playerTexture) {
        playerTexture = "Interface\\Minimap\\MinimapArrow.tga";
    }

    if (!this->m_playerTexture->SetTexture(playerTexture, 0, 0, CSimpleTexture::s_textureFilterMode, ImageMode_Normal)) {
        status->Add(STATUS_WARNING, "Invalid minimapPlayerTexture in Minimap.xml");
    }

    CLayoutFrame* compass = this->GetLayoutFrameByName("MinimapCompassTexture");
    this->m_compassTexture = compass ? static_cast<CScriptRegion*>(compass) : nullptr;
}

// VERIFY: c9d382fd auto
// OFFSET: 0x0057C540
bool CGMinimapFrame::IsA(int32_t type) {
    return type == CGMinimapFrame::s_objectType || type == CSimpleFrame::s_objectType || type == CScriptRegion::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: af38ff6d auto
// OFFSET: 0x0057C580
bool CGMinimapFrame::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CGMinimapFrame::s_objectTypeName, STORM_MAX_STR) || CSimpleFrame::IsA(typeName);
}

// VERIFY: 812aa182 manual
// OFFSET: 0x0057C6A0
void CGMinimapFrame::OnLayerUpdate(float elapsedSec) {
    CSimpleFrame::OnLayerUpdate(elapsedSec);

    CGCamera* camera = CGWorldFrame::GetActiveCamera();
    CGObject_C* target = ClntObjMgrObjectPtr(camera->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);

    if (target) {
        this->UpdateRotation(target->GetFacing());
    } else {
        this->UpdateRotation(camera->m_yaw);
    }
}

// VERIFY: 44ce878d auto
// OFFSET: 0x0057D580
void CGMinimapFrame::OnLayerCursorExit(int32_t motion, BOOL releaseMouse) {
    CGGameUI::m_gameTooltip->Hide();
    CSimpleFrame::OnLayerCursorExit(motion, releaseMouse);
}

// VERIFY: b41af30f auto
// OFFSET: 0x0057DCA0
CGMinimapFrame::CGMinimapFrame(CSimpleFrame* parent) : CSimpleFrame(parent) {
    this->m_facing = -10000.0f;
    this->m_lastUpdateTime = 0;
    CGMinimapFrame::s_rotateMinimap = g_rotateMinimapCVar->m_intValue;
    this->m_playerTexture = nullptr;

    if (!CGMinimapFrame::s_minimapFrame) {
        CGMinimapFrame::s_minimapFrame = this;
    }

    this->EnableEvent(SIMPLE_EVENT_MOUSE, -1);

    float scale = NDCToDDCHeight(1.0f) * 1.6666666f;
    CGMinimapFrame::s_blipSize1 = ICON_SIZE * scale;
    CGMinimapFrame::s_blipHalfSize1 = CGMinimapFrame::s_blipSize1 * 0.5f;
    CGMinimapFrame::s_blipSize2 = scale * 0.0375f;
    CGMinimapFrame::s_blipHalfSize2 = CGMinimapFrame::s_blipSize2 * 0.5f;
    CGMinimapFrame::s_blipSize3 = scale * 0.045f;
    CGMinimapFrame::s_blipHalfSize3 = 0.5f * CGMinimapFrame::s_blipSize3;
    CGMinimapFrame::s_blipSize4 = scale * 0.055f;

    float halfSizes[3] = { CGMinimapFrame::s_blipHalfSize1, CGMinimapFrame::s_blipHalfSize2, CGMinimapFrame::s_blipHalfSize3 };

    for (uint32_t i = 0; i < 3; i++) {
        float half = halfSizes[i];
        CGMinimapFrame::s_blipQuads[i][0] = C3Vector(-half, -half, 0.0f);
        CGMinimapFrame::s_blipQuads[i][1] = C3Vector(half, -half, 0.0f);
        CGMinimapFrame::s_blipQuads[i][2] = C3Vector(-half, half, 0.0f);
        CGMinimapFrame::s_blipQuads[i][3] = C3Vector(half, half, 0.0f);
    }

    this->m_blipFrameLevel = this->m_level + 3;

    void* data = CSimpleTexture::Allocate(sizeof(CSimpleTexture));
    CSimpleTexture* texture = data ? new (data) CSimpleTexture(this, 2, 1) : nullptr;
    this->m_playerTexture = texture;
    texture->SetPoint(FRAMEPOINT_CENTER, this, FRAMEPOINT_CENTER, 0.001f, 0.001f, 1);
    this->m_compassTexture = nullptr;
}

// VERIFY: eb33fe04 auto
// OFFSET: [0x0057C250, 0x0057DFD0]
CGMinimapFrame::~CGMinimapFrame() {
    if (CGMinimapFrame::s_minimapFrame == this) {
        CGMinimapFrame::s_minimapFrame = nullptr;
    }
}

// VERIFY: 6329f6cb auto
// OFFSET: 0x005832A0
void CGMinimapFrame::RenderCallback(void* param) {
    if (param) {
        static_cast<CGMinimapFrame*>(param)->Render();
    }
}

// VERIFY: a761a756 auto
// OFFSET: 0x005832C0
void CGMinimapFrame::OnFrameRender(CRenderBatch* batch, uint32_t layer) {
    CSimpleFrame::OnFrameRender(batch, layer);

    if (!layer) {
        batch->QueueCallback(CGMinimapFrame::RenderCallback, this);
    }
}

// VERIFY: 855d28c7 auto
// OFFSET: 0x005831C0
void CGMinimapFrame::EnterWorld() {
    s_inWorld = 1;
    MinimapInitialize(CGPlayer_C::GetNewContinentID());
    s_indoor.m_radius = 10.0f;
    EGxTexFormat format = GxTex_Unknown;

    if (g_theGxDevicePtr->Caps().m_rttFormat[GxTex_Argb8888]) {
        format = GxTex_Argb8888;
    } else if (g_theGxDevicePtr->Caps().m_rttFormat[GxTex_Abgr8888]) {
        format = GxTex_Abgr8888;
    } else if (g_theGxDevicePtr->Caps().m_rttFormat[GxTex_Rgb565]) {
        format = GxTex_Rgb565;
    } else {
        STORM_ASSERT(!("CGMinimapFrame::Initialize(): can't get render target for minimap"));
    }

    CGxTexFlags flags(GxTex_Linear, 0, 0, 0, 0, 1, 1, 0, 0, 0);
    s_indoor.m_texture = TextureCreate(256, 256, format, format, flags, nullptr, CGMinimapFrame::MinimapTextureCallback, "MinimapRenderTarget", 0);
    memset(s_hoverObjects, 0, sizeof(s_hoverObjects));
}

// VERIFY: 7d4e4155 manual
// OFFSET: 0x005832F0
void CGMinimapFrame::InitializeGame() {
    CStatus status;

    s_minimapMaskTexture = TextureCreate("Textures\\MinimapMask", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    STORM_ASSERT(s_minimapMaskTexture);
    s_iconTexture = TextureCreate("Interface\\Minimap\\POIIcons", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    STORM_ASSERT(s_iconTexture);
    s_objectBlipTexture = TextureCreate("Interface\\Minimap\\ObjectIcons", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    STORM_ASSERT(s_objectBlipTexture);
    s_classBlipTexture = TextureCreate("Interface\\Minimap\\PartyRaidBlips", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    STORM_ASSERT(s_classBlipTexture);
    s_vehicleBlipTextures[0] = TextureCreate("Interface\\Minimap\\Vehicle-Ground-Unoccupied", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    s_vehicleBlipTextures[1] = TextureCreate("Interface\\Minimap\\Vehicle-Ground-Occupied", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    s_vehicleBlipTextures[2] = TextureCreate("Interface\\Minimap\\Vehicle-Air-Unoccupied", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    s_vehicleBlipTextures[3] = TextureCreate("Interface\\Minimap\\Vehicle-Air-Occupied", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    s_vehicleBlipTextures[4] = TextureCreate("Interface\\Minimap\\Vehicle-Ground-Unoccupied", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    s_vehicleBlipTextures[5] = TextureCreate("Interface\\Minimap\\Vehicle-Air-Horde", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    s_vehicleBlipTextures[6] = TextureCreate("Interface\\Minimap\\Vehicle-Air-Alliance", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);

#if defined(WOWDECOMP_ASSERTIONS)
    for (uint32_t i = 0; i < ARRSIZE(s_vehicleBlipTextures); i++) {
        STORM_ASSERT(s_vehicleBlipTextures[i]);
    }
#endif

    s_arrowStaticTexture = TextureCreate("Interface\\Minimap\\Rotating-MinimapArrow", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    STORM_ASSERT(s_arrowStaticTexture);
    s_arrowPOITexture = TextureCreate("Interface\\Minimap\\Rotating-MinimapGuideArrow", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    STORM_ASSERT(s_arrowPOITexture);
    s_arrowCorpseTexture = TextureCreate("Interface\\Minimap\\Rotating-MinimapCorpseArrow", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    STORM_ASSERT(s_arrowCorpseTexture);
    s_arrowPartyTexture = TextureCreate("Interface\\Minimap\\Rotating-MinimapGroupArrow", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    STORM_ASSERT(s_arrowPartyTexture);

    uint32_t width = 256;
    uint32_t height = 256;
    TextureGetDimensions(s_iconTexture, &width, &height, 1);

    uint32_t columns = CMath::sqrt_(NUM_MINIMAP_ICONS);
    float texel = 1.0f / width;
    float size = texel * 18.0f;

    for (uint32_t i = 0; i < NUM_MINIMAP_ICONS; i++) {
        float left = (i % columns) * size + texel;
        float right = left + size - texel;
        float top = (i / columns) * size + texel;
        float bottom = top + size - texel;

        s_iconTexCoords[i][0].x = left;
        s_iconTexCoords[i][0].y = bottom;
        s_iconTexCoords[i][1].x = right;
        s_iconTexCoords[i][1].y = bottom;
        s_iconTexCoords[i][2].x = left;
        s_iconTexCoords[i][2].y = top;
        s_iconTexCoords[i][3].x = right;
        s_iconTexCoords[i][3].y = top;
    }

    for (uint32_t i = 0; i < NUM_CLASS_BLIPS; i++) {
        float left = (i & 7) * 0.125f;
        float bottom = ((i >> 3) + 1) * 0.5f;
        float right = ((i & 7) + 1) * 0.125f;
        float top = (i >> 3) * 0.5f;

        s_classBlipTexCoords[i][0].x = left;
        s_classBlipTexCoords[i][0].y = bottom;
        s_classBlipTexCoords[i][1].x = right;
        s_classBlipTexCoords[i][1].y = bottom;
        s_classBlipTexCoords[i][2].x = left;
        s_classBlipTexCoords[i][2].y = top;
        s_classBlipTexCoords[i][3].x = right;
        s_classBlipTexCoords[i][3].y = top;
    }

    for (uint32_t i = 0; i < 32; i++) {
        float left = (i & 7) * 0.125f;
        float bottom = ((i >> 3) + 1) * 0.25f;
        float right = ((i & 7) + 1) * 0.125f;
        float top = (i >> 3) * 0.25f;

        s_blipTexCoords[i][0].x = left;
        s_blipTexCoords[i][0].y = bottom;
        s_blipTexCoords[i][1].x = right;
        s_blipTexCoords[i][1].y = bottom;
        s_blipTexCoords[i][2].x = left;
        s_blipTexCoords[i][2].y = top;
        s_blipTexCoords[i][3].x = right;
        s_blipTexCoords[i][3].y = top;
    }

    CGMinimapFrame::s_trackingSpell = 0;
    CGMinimapFrame::s_trackingInfo = nullptr;
}

// VERIFY: 78b3bb60 manual
// OFFSET: 0x0057E980
int32_t CGMinimapFrame::CountAvailableTrackingTypes() {
    int32_t count = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    uint32_t classMask = player ? 1 << player->m_unit->classId : 0;

    for (uint32_t i = 0; i < sizeof(CGMinimapFrame::s_trackingTypes) / sizeof(CGMinimapFrame::s_trackingTypes[0]); i++) {
        uint32_t mask = CGMinimapFrame::s_trackingTypes[i].m_classMask;

        if (!mask || (mask & classMask)) {
            count++;
        }
    }

    return count;
}

// VERIFY: 9e30c5ed manual
// OFFSET: 0x0057EB00
const TrackingTypeInfo* CGMinimapFrame::GetTrackingTypeByIndex(int32_t index) {
    int32_t count = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    uint32_t classMask = player ? 1 << player->m_unit->classId : 0;

    for (uint32_t i = 0; i < sizeof(CGMinimapFrame::s_trackingTypes) / sizeof(CGMinimapFrame::s_trackingTypes[0]); i++) {
        uint32_t mask = CGMinimapFrame::s_trackingTypes[i].m_classMask;

        if (mask && !(mask & classMask)) {
            continue;
        }

        if (count == index) {
            return &CGMinimapFrame::s_trackingTypes[i];
        }

        count++;
    }

    return nullptr;
}

// VERIFY: 23614ed9 manual
// OFFSET: 0x0057EA30
void CGMinimapFrame::SetTrackingSpell(int32_t spellId) {
    CGMinimapFrame::s_trackingSpell = spellId;

    if (spellId) {
        CGMinimapFrame::LoadTrackingInfo(0);
    } else {
        Script_SendUniqueSignal(SCRIPT_EVENT_MINIMAP_UPDATE_TRACKING);
    }
}

// VERIFY: 6111fd37 manual
// OFFSET: 0x0057C260
static uint32_t ColorToLuminance(CImVector color) {
    return (77 * color.r + 151 * color.g + 28 * color.b) >> 8;
}

// VERIFY: f5253e26 auto
// OFFSET: 0x0057D5B0
void CGMinimapFrame::SetCompassRotation(float rotation) {
    CSimpleTexture* compass = static_cast<CSimpleTexture*>(this->m_compassTexture);

    if (compass && (compass->m_visible)) {
        compass->SetRotation(rotation, 0.5f, 0.5f);
    }
}

// VERIFY: 7d85819d manual
// OFFSET: 0x0057D5F0
void MINIMAPTILE::BuildQuad(const CRect& rect, uint32_t index, const C2Vector* centerPoint, float radius, const CRect& maskBox, float layoutScale, float width) {
    STORM_ASSERT((centerPoint->x + radius) <= 1.0f);  // 12213: "( centerPoint.x + radius ) <= 1.0f"
    STORM_ASSERT((centerPoint->y + radius) <= 1.0f);  // 12213: "( centerPoint.y + radius ) <= 1.0f"
    STORM_ASSERT(centerPoint->x >= radius);  // 12213: "centerPoint.x >= radius"
    STORM_ASSERT(centerPoint->y >= radius);  // 12213: "centerPoint.y >= radius"
    STORM_ASSERT(rect.minX >= maskBox.minX);  // 12213: "rect.minx >= maskBox.minx"
    STORM_ASSERT(rect.maxX <= maskBox.maxX);  // 12213: "rect.maxx <= maskBox.maxx"
    STORM_ASSERT(rect.minY >= maskBox.minY);  // 12213: "rect.miny >= maskBox.miny"
    STORM_ASSERT(rect.maxY <= maskBox.maxY);  // 12213: "rect.maxy <= maskBox.maxy"

    float size = radius * 2.0f;
    float inv = 1.0f / size;
    this->m_maskCoords[0].x = (rect.minX - maskBox.minX) * inv;
    this->m_maskCoords[0].y = (rect.maxY - maskBox.minY) * inv;
    this->m_maskCoords[1].x = (rect.maxX - maskBox.minX) * inv;
    this->m_maskCoords[1].y = (rect.maxY - maskBox.minY) * inv;
    this->m_maskCoords[2].x = (rect.minX - maskBox.minX) * inv;
    this->m_maskCoords[2].y = (rect.minY - maskBox.minY) * inv;
    this->m_maskCoords[3].x = (rect.maxX - maskBox.minX) * inv;
    this->m_maskCoords[3].y = (rect.minY - maskBox.minY) * inv;

    STORM_ASSERT(index < ARRSIZE(s_quads)); // 12213: "quad < MAX_QUADDATA"
    const CRect& quad = s_quads[index].m_rect;
    this->m_texCoords[0].x = (rect.minX - quad.minY) * 2.0f;
    this->m_texCoords[0].y = (rect.maxY - quad.minX) * 2.0f;
    this->m_texCoords[1].x = (rect.maxX - quad.minY) * 2.0f;
    this->m_texCoords[1].y = (rect.maxY - quad.minX) * 2.0f;
    this->m_texCoords[2].x = (rect.minX - quad.minY) * 2.0f;
    this->m_texCoords[2].y = (rect.minY - quad.minX) * 2.0f;
    this->m_texCoords[3].x = (rect.maxX - quad.minY) * 2.0f;
    this->m_texCoords[3].y = (rect.minY - quad.minX) * 2.0f;

    float vertexInv = 1.0f / size;
    float extent = layoutScale * width;
    float left = (rect.minX - maskBox.minX) * vertexInv * extent;
    float right = vertexInv * (rect.maxX - maskBox.minX) * extent;
    float top = extent - vertexInv * (rect.maxY - maskBox.minY) * extent;
    float bottom = extent - (rect.minY - maskBox.minY) * vertexInv * extent;
    this->m_vertices[0].x = left;
    this->m_vertices[0].y = top;
    this->m_vertices[0].z = 0.0f;
    this->m_vertices[1].x = right;
    this->m_vertices[1].y = top;
    this->m_vertices[1].z = 0.0f;
    this->m_vertices[2].x = left;
    this->m_vertices[2].y = bottom;
    this->m_vertices[2].z = 0.0f;
    this->m_vertices[3].x = right;
    this->m_vertices[3].y = bottom;
    this->m_vertices[3].z = 0.0f;
}

// VERIFY: 92f7692a auto
// OFFSET: 0x0057E540
void MINIMAPTILE::Render(uint32_t index, const CImVector* color) {
    if (!(this->m_flags & MINIMAPTILE::FLAGS::QUAD_BUILT) || !this->m_texture) {
        return;
    }

    CGxTex* gxTex = TextureGetGxTex(this->m_texture, 0, nullptr);

    if (!gxTex) {
        return;
    }

    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    GxRsSet(GxRs_ColorOp0, GxTexOp_Mod);
    GxRsSet(GxRs_AlphaOp0, GxTexOp_Mod);
    g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(s_minimapMaskTexture, 1, nullptr));
    GxRsSet(GxRs_ColorOp1, GxTexOp_Mod);
    GxRsSet(GxRs_AlphaOp1, GxTexOp_Mod);
    C3Vector normal(0.0f, 0.0f, 1.0f);
    GxPrimLockVertexPtrs(4, this->m_vertices, sizeof(C3Vector), &normal, 0, color, 0, nullptr, 0, this->m_texCoords, sizeof(C2Vector), this->m_maskCoords, sizeof(C2Vector));
    GxDrawLockedElements(GxPrim_TriangleStrip, 4, s_quadIndices);
    GxPrimUnlockVertexPtrs();
    GxRsSet(GxRs_Texture1, 0);
}

// VERIFY: e8182a5d manual
// OFFSET: 0x0057E630
void MINIMAPTILE::UpdateQuad(uint32_t index, C2Vector center, float scale, float layoutScale, float width) {
    STORM_ASSERT(index < ARRSIZE(s_quads)); // 12213: "quad < MAX_QUADDATA"
    this->m_flags &= ~MINIMAPTILE::FLAGS::QUAD_BUILT;

    if (index >= 4) {
        return;
    }

    CRect bounds;
    bounds.minY = center.y - scale;
    bounds.minX = center.x - scale;
    bounds.maxY = center.y + scale;
    bounds.maxX = center.x + scale;

    float minY = bounds.minY;
    float minX = bounds.minX;
    float maxY = bounds.maxY;
    float maxX = bounds.maxX;
    const CRect& quad = s_quads[index].m_rect;

    if (maxX >= quad.maxY) {
        maxX = quad.maxY;
    }

    if (quad.maxX <= maxY) {
        maxY = quad.maxX;
    }

    if (quad.minY >= minX) {
        minX = quad.minY;
    }

    if (quad.minX >= minY) {
        minY = quad.minX;
    }

    CRect rect;
    rect.minY = minY;
    rect.minX = minX;
    rect.maxY = maxY;
    rect.maxX = maxX;

    if (quad.minX < maxY && quad.maxX > minY && maxX > quad.minY && quad.maxY > minX) {
        this->BuildQuad(rect, index, &center, scale, bounds, layoutScale, width);
        this->m_flags |= MINIMAPTILE::FLAGS::QUAD_BUILT;
    }
}

// VERIFY: 2aace7b1 auto
// OFFSET: 0x0057E780
void CGMinimapFrame::UpdateQuads(const C2Vector& center, float scale) {
    for (uint32_t i = 0; i < MAX_MINIMAP_TILES; i++) {
        s_tiles[i].UpdateQuad(i, center, scale, this->m_layoutScale, this->GetWidth());
    }
}

// VERIFY: 49439d70 manual
// OFFSET: 0x00581E80
void CGMinimapFrame::Render() {
    if (!s_minimapMaskTexture || !(this->m_layoutFlags & CLayoutFrame::LayoutFlags::LAYOUT_RECT_VALID) || !s_inWorld) {
        return;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();
    CGObject_C* target = ClntObjMgrObjectPtr(camera->m_targetGUID, TYPE_OBJECT, __FILE__, __LINE__);
    C3Vector position = target ? target->GetPosition() : camera->m_position;
    CMapEntity* worldObject;

    if (target) {
        worldObject = target->m_worldObject;
    } else {
        CGPlayer_C* playerPtr = ClntObjMgrGetActivePlayerObj();

        if (!playerPtr) {
            return;
        }

        worldObject = playerPtr->m_worldObject;
    }

    CRect viewRect;
    viewRect.minY = 0.0f;
    viewRect.minX = 0.0f;
    viewRect.maxY = 0.0f;
    viewRect.maxX = 0.0f;

    if (!this->GetRect(&viewRect)) {
        return;
    }

    C44Matrix savedProjection;
    C44Matrix savedView;
    savedProjection = g_theGxDevicePtr->m_projection;
    GxXformView(savedView);
    float viewportMinX;
    float viewportMaxX;
    float viewportMinY;
    float viewportMaxY;
    float viewportMinZ;
    float viewportMaxZ;
    GxXformViewport(viewportMinX, viewportMaxX, viewportMinY, viewportMaxY, viewportMinZ, viewportMaxZ);
    C2Vector offset;
    offset.x = viewRect.minX;
    offset.y = viewRect.minY;
    CameraSetupScreenProjection(viewRect, offset, 0.0f, 1);
    DDCToNDC(viewRect.minX, viewRect.minY, &viewRect.minX, &viewRect.minY);
    DDCToNDC(viewRect.maxX, viewRect.maxY, &viewRect.maxX, &viewRect.maxY);
    GxXformSetViewport(viewRect.minX, viewRect.maxX, viewRect.minY, viewRect.maxY, 0.0f, 1.0f);

    C44Matrix view;
    GxXformView(view);
    C3Vector translation(view.d0, view.d1, view.d2);
    C44Matrix rotatedView;

    if (g_rotateMinimapCVar->m_intValue) {
        this->SetCompassRotation(-this->m_facing);
        rotatedView.Translate(translation);
        C3Vector axis(0.0f, 0.0f, 1.0f);
        rotatedView *= C44Matrix::Rotation(-this->m_facing, axis, true);
        C44Matrix untranslate;
        untranslate.Translate(C3Vector(-translation.x, -translation.y, -translation.z));
        rotatedView *= untranslate;
        rotatedView *= view;
        GxXformSetView(rotatedView);
    } else {
        this->SetCompassRotation(0.0f);
    }

    C2Vector center(0.0f, 0.0f);
    float scale;
    int32_t updated = MinimapUpdate(worldObject, CGPlayer_C::GetNewContinentID(), &position, &center, &scale, s_tiles, &s_indoor, s_scaleChanged);

    if ((updated || s_scaleChanged) && !s_indoor.m_active) {
        STORM_ASSERT(scale >= 0.0f);  // 12213: "radius >= 0.0f"
        this->UpdateQuads(center, scale);
        s_scaleChanged = 0;
    }

    static C3Vector s_normal(0.0f, 0.0f, 1.0f);

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_DepthTest, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);

    DayNight::DNInfo* dnInfo = DayNight::GetInfo();
    CImVector diffuse = dnInfo->light0.diffuse;
    CImVector ambient = dnInfo->light0.ambient;
    CImVector white;
    white.b = 0xFF;
    white.g = 0xFF;
    white.r = 0xFF;
    white.a = 0xFF;
    uint32_t luminance = static_cast<uint8_t>(ColorToLuminance(ambient)) + 96;

    if (luminance > 0xFF) {
        luminance = 0xFF;
    }

    CImVector target2 = white;
    ambient.InterpColorRGB(luminance, &target2);
    target2 = ambient;
    diffuse.InterpColorRGB(192, &target2);
    diffuse.a = this->GetEffectiveAlpha();

    if (s_indoor.m_active) {
        C44Matrix savedIndoorView;
        GxXformView(savedIndoorView);
        C44Matrix identity;
        GxXformSetView(identity);

        if (GxIsWindowVisible() && GxHasContext()) {
            if (s_indoor.m_dirty) {
                GxTexUpdate(TextureGetGxTex(s_indoor.m_texture, 1, nullptr), 0, 0, 0, 0, 0);
                s_indoor.m_dirty = 0;
            }

            C3Vector direction(s_indoor.m_position.x - s_indoor.m_center.x, s_indoor.m_position.y - s_indoor.m_center.y, s_indoor.m_position.z - s_indoor.m_center.z);
            C3Vector local = TransformDirection(direction, s_indoor.m_invMatrix);
            direction = TransformDirection(local, s_indoor.m_matrix);
            float inv = 1.0f / s_indoor.m_radius;
            CImVector color;
            color.b = 0xFF;
            color.g = 0xFF;
            color.r = 0xFF;
            color.a = diffuse.a;
            C2Vector indoorCenter;
            indoorCenter.x = direction.x * inv * s_indoorTexScale + 0.5f;
            indoorCenter.y = inv * direction.y * s_indoorTexScale + 0.5f;
            this->RenderInside(s_indoor.m_radius, &indoorCenter, &color);
            GxXformSetView(savedIndoorView);
        }
    } else {
        for (uint32_t i = 0; i < 4; i++) {
            s_tiles[i].Render(i, &diffuse);
        }
    }

    if (g_rotateMinimapCVar->m_intValue) {
        g_theGxDevicePtr->XformSetView(view);
    }

    int32_t poisChanged;
    TSGrowableArray<AreaPOIRec*>* pois = MinimapGetPOI(&poisChanged);

    if (poisChanged) {
        s_poiInfo.SetCount(pois->m_count);

        for (uint32_t i = 0; i < s_poiInfo.m_count; i++) {
            AreaPOIRec* poi = pois->m_data[i];
            uint32_t state = 0;

            if (poi->m_worldStateID) {
                state = GetWorldState(poi->m_worldStateID) - 1;

                if (static_cast<int32_t>(state) < 0 || state >= 9) {
                    state = 0;
                }
            }

            s_poiInfo.m_data[i].icon = pois->m_data[i]->m_icon[state];
            s_poiInfo.m_data[i].name = pois->m_data[i]->m_name_lang;
        }
    }

    CImVector iconColor;
    iconColor.b = 0xFF;
    iconColor.g = 0xFF;
    iconColor.r = 0xFF;
    iconColor.a = 0xFF;
    float viewRadius = MinimapGetViewRadius();
    C44Matrix rotation;

    if (g_rotateMinimapCVar->m_intValue) {
        rotation.Translate(translation);
        C3Vector axis(0.0f, 0.0f, 1.0f);
        rotation *= C44Matrix::Rotation(-this->m_facing, axis, true);
        C44Matrix untranslate;
        untranslate.Translate(C3Vector(-translation.x, -translation.y, -translation.z));
        rotation *= untranslate;
    }

    for (uint32_t i = 0; i < s_poiInfo.m_count; i++) {
        if (static_cast<uint32_t>(s_poiInfo.m_data[i].icon) > 195) {
            continue;
        }

        C3Vector origin = position;
        AreaPOIRec* poi = pois->m_data[i];
        float poiX = poi->m_pos[0];
        float poiY = poi->m_pos[1];
        float half = this->GetWidth() * this->m_layoutScale * 0.5f;
        float inv = 1.0f / viewRadius;
        C3Vector point;
        point.x = half - (poiY - origin.y) * half * inv;
        point.y = (poiX - origin.x) * half * inv + half;
        point.z = 0.0f;

        if (g_rotateMinimapCVar->m_intValue) {
            point *= rotation;
        }

        s_poiInfo.m_data[i].position.x = point.x;
        s_poiInfo.m_data[i].position.y = point.y;

        C3Vector vertices[4];
        uint16_t base = static_cast<uint16_t>(s_blipVertices.m_count);

        for (uint32_t j = 0; j < 4; j++) {
            vertices[j].x = CGMinimapFrame::s_blipQuads[0][j].x * this->m_layoutScale + point.x;
            vertices[j].y = CGMinimapFrame::s_blipQuads[0][j].y * this->m_layoutScale + point.y;
            vertices[j].z = CGMinimapFrame::s_blipQuads[0][j].z * this->m_layoutScale + point.z;
        }

        s_blipVertices.Add(4, vertices);
        uint16_t indices[6];
        indices[2] = base + 2;
        indices[3] = base + 2;
        indices[0] = base;
        indices[1] = base + 1;
        indices[4] = base + 1;
        indices[5] = base + 3;
        s_blipIndices.Add(6, indices);

        C2Vector texCoords[4];

        for (uint32_t j = 0; j < 4; j++) {
            texCoords[j] = s_iconTexCoords[s_poiInfo.m_data[i].icon][j];
        }

        s_blipTexCoords2.Add(4, texCoords);
    }

    if (s_iconTexture) {
        CGxTex* gxTex = TextureGetGxTex(s_iconTexture, 0, nullptr);

        if (gxTex && s_blipVertices.m_count) {
            g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
            GxPrimLockVertexPtrs(s_blipVertices.m_count, s_blipVertices.m_data, sizeof(C3Vector), &s_normal, 0, &iconColor, 0, nullptr, 0, s_blipTexCoords2.m_data, sizeof(C2Vector), nullptr, 0);
            GxPrimLockIndexPtr(GxPrim_Triangles, s_blipIndices.m_count, s_blipIndices.m_data);
            GxDrawLockedElements();
            GxPrimUnlockVertexPtrs();
            s_blipVertices.SetCount(0);
            s_blipTexCoords2.SetCount(0);
            s_blipIndices.m_count = 0;
        }
    }

    uint32_t lastUpdate = this->m_lastUpdateTime;
    bool expired = OsGetAsyncTimeMs() - lastUpdate >= 1000;

    if (updated || s_rotateMinimap != g_rotateMinimapCVar->m_intValue || !lastUpdate || expired) {
        uint32_t now = OsGetAsyncTimeMs();
        this->m_lastUpdateTime = now;

        if (!now) {
            this->m_lastUpdateTime = 1;
        }

        for (uint32_t i = 0; i < MINIMAP_NUM_TYPES; i++) {
            s_objInfo[i].SetCount(0);
        }

        int32_t wmoId = 0;
        int32_t wmoHash = 0;
        int32_t groupNum;

        if (World::QueryObjectInside(worldObject)) {
            World::QueryMapObjIDs(worldObject, &wmoId, &wmoHash, &groupNum);
        }

        MINIMAPENUMPARAM param;
        param.m_position = C3Vector(0.0f, 0.0f, 0.0f);
        param.m_player = ClntObjMgrGetActivePlayerObj();
        param.m_radius = viewRadius;
        param.m_scale = this->m_layoutScale;
        param.m_position = position;
        param.m_wmoId = wmoId;
        param.m_wmoHash = wmoHash;
        param.m_frame = this;
        ClntObjMgrEnumVisibleObjects(CGMinimapFrame::ObjectEnumProc, &param);

        CImVector vehicleColor;
        vehicleColor.b = 0xFF;
        vehicleColor.g = 0xFF;
        vehicleColor.r = 0xFF;
        vehicleColor.a = 0xAA;
        CImVector* playerColor;

        if (param.m_player->m_vehiclePassenger && param.m_player->m_vehiclePassenger->m_state) {
            playerColor = &vehicleColor;
        } else {
            playerColor = &iconColor;
        }

        for (uint32_t i = 0; i < CGBattlefieldInfo::m_numVehicles; i++) {
            WOWGUID vehicleGuid = i < CGBattlefieldInfo::m_numVehicles ? CGBattlefieldInfo::m_vehicleGuids[i] : WOWGUID();
            CGUnit_C* vehicle = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(vehicleGuid, TYPE_UNIT, __FILE__, __LINE__));

            if (!vehicle || vehicle->IsDeadOrGhost()) {
                continue;
            }

            C3Vector vehiclePosition = vehicle->GetPosition();
            float dx = vehiclePosition.x - position.x;
            float dy = vehiclePosition.y - position.y;
            float dz = vehiclePosition.z - position.z;
            float limit = viewRadius * 0.8f;

            if (dy * dy + dz * dz + dx * dx > limit * limit) {
                continue;
            }

            WOWGUID playerGuid = param.m_player->m_obj->m_guid;
            CGUnitData* unitData = vehicle->m_unit;

            if (unitData->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_POSSESSED) {
                const WOWGUID& controller = unitData->unitFieldCharmedby ? unitData->unitFieldCharmedby : unitData->unitFieldCreatedby;

                if (playerGuid == controller) {
                    playerColor = &iconColor;
                    continue;
                }
            }

            VehicleRec* vehicleRec = vehicle->m_vehicle ? vehicle->m_vehicle->m_vehicleRec : nullptr;

            if (!vehicleRec || !(vehicleRec->m_flags & VehicleRec::FLAGS::BATTLEFIELD_VEHICLE)) {
                continue;
            }

            TSGrowableArray<OBJINFO>* list;

            switch (vehicleRec->m_uiLocomotionType) {
                case VEHICLE_UI_LOCOMOTION_DRIVE:
                    list = (vehicle->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_POSSESSED) ? &s_objInfo[MINIMAP_VEHICLE_GROUND_OCCUPIED] : &s_objInfo[MINIMAP_VEHICLE_GROUND_UNOCCUPIED];
                    break;

                case VEHICLE_UI_LOCOMOTION_FLY:
                    list = (vehicle->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_POSSESSED) ? &s_objInfo[MINIMAP_VEHICLE_AIR_OCCUPIED] : &s_objInfo[MINIMAP_VEHICLE_AIR_UNOCCUPIED];
                    break;

                case VEHICLE_UI_LOCOMOTION_AIRSHIP_HORDE:
                    list = &s_objInfo[MINIMAP_VEHICLE_AIR_HORDE];
                    break;

                case VEHICLE_UI_LOCOMOTION_AIRSHIP_ALLIANCE:
                    list = &s_objInfo[MINIMAP_VEHICLE_AIR_ALLIANCE];
                    break;

                default:
                    continue;
            }

            OBJINFO* info2 = list->New();
            info2->guid = vehicleGuid;
            info2->otherFloor = 0;
            C3Vector blipPosition = vehicle->GetPosition();
            float radius = param.m_radius;
            float half = this->GetWidth() * param.m_scale * 0.5f;
            float inv = 1.0f / radius;
            float x = half - (blipPosition.y - param.m_position.y) * half * inv;
            info2->position.x = x;
            info2->rotated.x = x;
            float y = half + (blipPosition.x - param.m_position.x) * half * inv;
            info2->position.y = y;
            info2->rotated.y = y;
            info2->facing = vehicle->GetFacing();
        }

        this->m_playerTexture->SetVertexColor(*playerColor);

        for (uint32_t i = 0; i < 5; i++) {
            if (!s_partyMembers[i].m_onMap) {
                continue;
            }

            OBJINFO* info2 = s_objInfo[MINIMAP_PARTY].New();
            info2->guid = s_partyMembers[i].m_guid;
            info2->otherFloor = 0;
            float radius = param.m_radius;
            float half = this->GetWidth() * param.m_scale * 0.5f;
            float inv = 1.0f / radius;
            float x = half - (s_partyMembers[i].m_position.y - param.m_position.y) * half * inv;
            info2->position.x = x;
            info2->rotated.x = x;
            float y = half + (s_partyMembers[i].m_position.x - param.m_position.x) * half * inv;
            info2->position.y = y;
            info2->rotated.y = y;
            info2->icon = s_partyMembers[i].m_class;
        }

        for (uint32_t i = 0; i < CGRaidInfo::MAX_RAID_MEMBERS; i++) {
            if (!s_raidMembers[i].m_onMap) {
                continue;
            }

            OBJINFO* info2 = s_objInfo[MINIMAP_RAID].New();
            info2->guid = s_raidMembers[i].m_guid;
            info2->otherFloor = 0;
            float radius = param.m_radius;
            float half = this->GetWidth() * param.m_scale * 0.5f;
            float inv = 1.0f / radius;
            float x = half - (s_raidMembers[i].m_position.y - param.m_position.y) * half * inv;
            info2->position.x = x;
            info2->rotated.x = x;
            float y = half + (s_raidMembers[i].m_position.x - param.m_position.x) * half * inv;
            info2->position.y = y;
            info2->rotated.y = y;
            info2->icon = s_raidMembers[i].m_class;
        }
    }

    this->RenderGroupBlips(rotation);
    this->RenderVehicleBlips(rotation);
    this->RenderObjectBlips(rotation, false);
    this->RenderObjectBlips(rotation, true);
    this->RenderOverlay(rotation);
    this->RenderPartyBlips(rotation);
    this->RenderRaidArrows(rotation);
    g_theGxDevicePtr->RsPop();
    g_theGxDevicePtr->XformSetProjection(savedProjection);
    g_theGxDevicePtr->XformSetView(savedView);
    GxXformSetViewport(viewportMinX, viewportMaxX, viewportMinY, viewportMaxY, viewportMinZ, viewportMaxZ);
    CShaderEffect::UpdateProjMatrix();
    s_rotateMinimap = g_rotateMinimapCVar->m_intValue;
}

// VERIFY: cabffc62 auto
// OFFSET: 0x0057BF30
bool CGMinimapFrame::IsTrackingTrivialQuests() {
    return CGMinimapFrame::s_trackingInfo && CGMinimapFrame::s_trackingInfo->m_type == TRACKING_TYPE::TRACKING_TYPE_TRIVIAL_QUESTS;
}

// VERIFY: 6d24deb9 auto
// OFFSET: 0x0057C660
C2Vector CGMinimapFrame::WorldPosToMinimapFrameCoords(C3Vector center, float radius, float x, float y, float scale, float width) {
    float inv = 1.0f / radius;
    float half = scale * width * 0.5f;
    C2Vector coords;
    coords.x = half - (y - center.y) * half * inv;
    coords.y = (x - center.x) * half * inv + half;
    return coords;
}

// VERIFY: 43050227 manual
// OFFSET: 0x0057EB80
void CGMinimapFrame::SetPingPosition(const WOWGUID& guid, const C2Vector& position) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    CGMinimapFrame::s_pingPosition = position;
    char unit[32] = "player";

    if (guid != player->m_obj->m_guid) {
        bool found = false;

        for (uint32_t i = 0; i < CGPartyInfo::GetNumPartyMembers(); i++) {
            if (guid == CGGameUI::GetPartyMember(i)) {
                SStrPrintf(unit, sizeof(unit), "party%d", i + 1);
                found = true;
                break;
            }
        }

        if (!found) {
            for (uint32_t j = 0; j < CGRaidInfo::m_numMembers; j++) {
                if (guid == GetRaidMemberGUID(j)) {
                    SStrPrintf(unit, sizeof(unit), "raid%d", j + 1);
                    break;
                }
            }
        }
    }

    C2Vector playerPosition(player->GetPosition());
    C2Vector offset;
    offset.x = position.x - playerPosition.x;
    offset.y = position.y - playerPosition.y;

    if (g_rotateMinimapCVar->m_intValue) {
        C44Matrix rotation = C44Matrix::Rotation(-CGMinimapFrame::s_facing, C3Vector(0.0f, 0.0f, 1.0f), true);
        C2Vector rotated;
        rotated.x = rotation.c0 * 0.0f + rotation.a0 * offset.x + rotation.b0 * offset.y;
        rotated.y = offset.y * rotation.b1 + offset.x * rotation.a1 + 0.0f * rotation.c1;
        offset = rotated;
    }

    float radius = MinimapGetViewRadius();
    FrameScript_SignalEvent(SCRIPT_EVENT_MINIMAP_PING, "%s%f%f", unit, -(1.0 / (radius + radius) * offset.y), offset.x * (1.0 / (radius + radius)));
}

// VERIFY: 7e3ce000 manual
// OFFSET: 0x0057F7F0
int32_t CGMinimapFrame::ObjectEnumProc(WOWGUID guid, void* param) {
    MINIMAPENUMPARAM* info = static_cast<MINIMAPENUMPARAM*>(param);
    STORM_ASSERT(info);

    if (guid == ClntObjMgrGetActivePlayer()) {
        return 1;
    }

    CGPlayer_C* player = info->m_player;
    CGObject_C* object = ClntObjMgrObjectPtr(guid, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object) {
        return 1;
    }

    C3Vector position = object->GetPosition();
    float centerX = info->m_position.x;
    float centerY = info->m_position.y;
    float radius = info->m_radius;

    if (radius * 0.8f * (radius * 0.8f) < (position.x - centerX) * (position.x - centerX) + (position.y - centerY) * (position.y - centerY)) {
        return 1;
    }

    uint8_t tracked = 0;
    uint8_t questGiver = 0;
    uint32_t type;
    uint32_t objectType = object->m_obj->m_type;

    if (objectType == HEIR_TYPE_GAMEOBJECT) {
        CGGameObject_C* gameObject = static_cast<CGGameObject_C*>(object);

        if (gameObject->IsTracked() && static_cast<CGUnit_C*>(player)->CanInteract(gameObject)) {
            type = MINIMAP_OBJECT;
        } else {
            uint32_t status = gameObject->m_questStatus;

            if (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_10) {
                type = MINIMAP_QUEST_COMPLETE;
            } else if (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_8 || (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_2 && CGMinimapFrame::IsTrackingTrivialQuests())) {
                type = MINIMAP_QUEST_AVAILABLE;
            } else if (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_7 || (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_4 && CGMinimapFrame::IsTrackingTrivialQuests())) {
                type = MINIMAP_QUEST_REPEATABLE;
            } else {
                if (!player->CanTrackObject(gameObject)) {
                    return 1;
                }

                type = MINIMAP_OBJECT;
            }
        }
    } else {
        if (objectType == (TYPE_PLAYER | TYPE_UNIT | TYPE_OBJECT)) {
            if (CGGameUI::IsInParty(guid) || CGGameUI::IsPartyMember(guid)) {
                return 1;
            }
        } else if (objectType != (TYPE_UNIT | TYPE_OBJECT)) {
            return 1;
        }

        CGUnit_C* unit = static_cast<CGUnit_C*>(object);
        const WOWGUID& controller = unit->m_unit->unitFieldCharmedby ? unit->m_unit->unitFieldCharmedby : unit->m_unit->unitFieldSummonedby;

        if (controller == ClntObjMgrGetActivePlayer()) {
            type = MINIMAP_PET;
        } else {
            if (unit->m_unit->unitFieldHealth <= 0 && !unit->CanInteractWhileDead()) {
                return 1;
            }

            if (unit->IsTracked() && player->CanInteract(unit)) {
                const TrackingTypeInfo* info = CGMinimapFrame::s_trackingInfo;
                STORM_ASSERT(info);

                if (info->m_npcFlags & UNIT_NPC_FLAGS::UNIT_NPC_FLAG_TRAINER_PROFESSION) {
                    tracked = 1;
                }

                type = MINIMAP_OBJECT;
            } else {
                uint32_t status = unit->m_questStatus;

                if (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_10) {
                    type = MINIMAP_QUEST_COMPLETE;
                } else if (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_8 || (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_2 && CGMinimapFrame::IsTrackingTrivialQuests())) {
                    type = MINIMAP_QUEST_AVAILABLE;
                } else if (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_7 || (status == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_4 && CGMinimapFrame::IsTrackingTrivialQuests())) {
                    type = MINIMAP_QUEST_REPEATABLE;
                } else if (unit->m_interactIconType) {
                    type = MINIMAP_FLIGHTMASTER;
                    questGiver = 1; // The native tooltip flag identifies a flight master.
                } else {
                    if (!player->CanTrackUnit(unit)) {
                        return 1;
                    }

                    if (unit->m_obj->m_type & TYPE_PLAYER) {
                        if (player->CanAttack(unit)) {
                            type = MINIMAP_PLAYER_HOSTILE;
                        } else {
                            int32_t faction = static_cast<CGPlayer_C*>(unit)->GetPVPFactionIndex();
                            type = MINIMAP_PLAYER_SAME_FACTION - (faction != player->GetPVPFactionIndex());
                        }
                    } else {
                        UNIT_REACTION reaction = unit->UnitReaction(player);

                        if (reaction < UNIT_REACTION_FRIENDLY) {
                            type = (reaction > UNIT_REACTION_HOSTILE) + MINIMAP_MONSTER_HOSTILE;
                        } else {
                            type = MINIMAP_MONSTER_FRIENDLY;
                        }
                    }
                }
            }
        }
    }

    int32_t wmoId = 0;
    int32_t wmoHash = 0;
    int32_t groupNum;

    if (World::QueryObjectInside(object->m_worldObject)) {
        World::QueryMapObjIDs(object->m_worldObject, &wmoId, &wmoHash, &groupNum);
    }

    if (!info->m_wmoId || (wmoId == info->m_wmoId && wmoHash == info->m_wmoHash)) {
        OBJINFO* objInfo = s_objInfo[type].New();
        C3Vector objectPosition = object->GetPosition();
        float width = info->m_frame->GetWidth();
        C2Vector coords = CGMinimapFrame::WorldPosToMinimapFrameCoords(info->m_position, info->m_radius, objectPosition.x, objectPosition.y, info->m_scale, width);
        objInfo->guid = guid;
        objInfo->rotated.x = coords.x;
        objInfo->rotated.y = coords.y;
        objInfo->position.y = coords.y;
        objInfo->position.x = coords.x;
        objInfo->otherFloor = wmoId != info->m_wmoId;
        objInfo->tracked = tracked;
        objInfo->questGiver = questGiver;
    }

    return 1;
}

// VERIFY: ede40460 manual
// OFFSET: 0x0057D860
void CGMinimapFrame::RenderOverlay(const C44Matrix& rotation) {
    C2Vector texCoords[4];
    C3Vector vertices[4];
    static C3Vector s_normal(0.0f, 0.0f, 1.0f);

    MinimapBuildPOIDirectionData(&s_poiDirections);

    for (uint32_t i = 0; i < s_poiDirections.m_count; i++) {
        POIDIRECTIONDATA* direction = &s_poiDirections.m_data[i];

        if (s_indoor.m_active && !direction->alwaysShow) {
            continue;
        }

        CTexture* texture;

        if (direction->dynamicIndex == DYNAMIC_POI_CORPSE) {
            texture = s_arrowCorpseTexture;
        } else if (direction->dynamicIndex == DYNAMIC_POI_NONE) {
            texture = s_arrowStaticTexture;
        } else {
            texture = s_arrowPOITexture;
        }

        if (!texture) {
            continue;
        }

        CGxTex* gxTex = TextureGetGxTex(texture, 0, nullptr);

        if (!gxTex) {
            continue;
        }

        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        CImVector color;
        color.b = 0xFF;
        color.g = 0xFF;
        color.r = 0xFF;
        color.a = 0xFF;
        float facing = direction->facing;
        float cosine = std::cos(facing);
        float sine = std::sin(facing);
        float width = this->GetWidth();
        float height = this->GetHeight();
        C3Vector point;
        point.x = width * this->m_layoutScale * 0.5f + CGMinimapFrame::s_blipSize4 * sine * -0.8f * this->m_layoutScale;
        point.y = height * this->m_layoutScale * 0.5f + CGMinimapFrame::s_blipSize4 * cosine * 0.8f * this->m_layoutScale;
        point.z = 0.0f;

        if (g_rotateMinimapCVar->m_intValue) {
            facing = facing - this->m_facing;
            point *= rotation;
        }

        facing = facing - s_arrowRotation;
        cosine = std::cos(facing);
        sine = std::sin(facing);
        texCoords[0].x = sine + 0.5f;
        texCoords[0].y = 0.5f - cosine;
        texCoords[1].x = 0.5f - cosine;
        texCoords[1].y = 0.5f - sine;
        texCoords[2].x = cosine + 0.5f;
        texCoords[2].y = sine + 0.5f;
        texCoords[3].x = 0.5f - sine;
        texCoords[3].y = cosine + 0.5f;
        s_poiArrowPositions[i].x = point.x;
        s_poiArrowPositions[i].y = point.y;

        for (uint32_t j = 0; j < 4; j++) {
            vertices[j].x = CGMinimapFrame::s_blipQuads[2][j].x * this->m_layoutScale + point.x;
            vertices[j].y = CGMinimapFrame::s_blipQuads[2][j].y * this->m_layoutScale + point.y;
            vertices[j].z = CGMinimapFrame::s_blipQuads[2][j].z * this->m_layoutScale + point.z;
        }

        GxPrimLockVertexPtrs(4, vertices, sizeof(C3Vector), &s_normal, 0, &color, 0, nullptr, 0, texCoords, sizeof(C2Vector), nullptr, 0);
        GxDrawLockedElements(GxPrim_TriangleStrip, 4, s_arrowIndices);
        GxPrimUnlockVertexPtrs();
    }
}

// VERIFY: 596d6a8a manual
// OFFSET: 0x0057FBD0
void CGMinimapFrame::LeaveWorld() {
    MinimapShutdown();

    for (uint32_t i = 0; i < MAX_MINIMAP_TILES; i++) {
        if (s_tiles[i].m_texture) {
            HandleClose(reinterpret_cast<HOBJECT>(s_tiles[i].m_texture));
            s_tiles[i].m_texture = nullptr;
        }

        s_tiles[i].m_flags = 0;
        s_tiles[i].m_tileCoords.x = -1;
        s_tiles[i].m_tileCoords.y = -1;
    }

    if (s_indoor.m_texture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_indoor.m_texture));
    }

    s_indoor.m_texture = nullptr;
    s_poiInfo.Clear();

    for (uint32_t i = 0; i < MINIMAP_NUM_TYPES; i++) {
        s_objInfo[i].Clear();
    }

    s_inWorld = 0;
}

// VERIFY: 5b02e890 manual
// OFFSET: 0x0057FF70
void CGMinimapFrame::RenderGroupBlips(const C44Matrix& rotation) {
    if (!s_classBlipTexture) {
        return;
    }

    for (uint32_t list = MINIMAP_RAID; list < MINIMAP_PLAYER_HOSTILE; list++) {
        for (uint32_t i = 0; i < s_objInfo[list].m_count; i++) {
            OBJINFO* info = &s_objInfo[list].m_data[i];

            if (info->otherFloor) {
                continue;
            }

            C3Vector point(info->position.x, info->position.y, 0.0f);

            if (g_rotateMinimapCVar->m_intValue) {
                point = C3Vector(info->rotated.x, info->rotated.y, 0.0f);
                point *= rotation;
                info->position.x = point.x;
                info->position.y = point.y;
            }

            uint16_t base = static_cast<uint16_t>(s_blipVertices.m_count);
            C3Vector vertices[4];

            for (uint32_t j = 0; j < 4; j++) {
                vertices[j].x = this->m_layoutScale * CGMinimapFrame::s_blipQuads[0][j].x + point.x;
                vertices[j].y = this->m_layoutScale * CGMinimapFrame::s_blipQuads[0][j].y + point.y;
                vertices[j].z = 0.0f;
            }

            s_blipVertices.Add(4, vertices);
            uint16_t indices[6];
            indices[2] = base + 2;
            indices[3] = base + 2;
            indices[0] = base;
            indices[1] = base + 1;
            indices[4] = base + 1;
            indices[5] = base + 3;
            s_blipIndices.Add(6, indices);

            int32_t icon = info->icon - 1;

            if (!list) { // Raid classes use the second half of the class atlas.
                icon += 16;
            }

            s_blipTexCoords2.Add(4, s_blipTexCoords[icon]);
        }
    }

    if (!s_blipVertices.m_count || !s_blipIndices.m_count) {
        return;
    }

    CGxTex* gxTex = TextureGetGxTex(s_classBlipTexture, 0, nullptr);

    if (!gxTex) {
        return;
    }

    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    static CImVector s_color(0xFF, 0xFF, 0xFF, 0xFF);
    static C3Vector s_normal(0.0f, 0.0f, 1.0f);
    GxPrimLockVertexPtrs(s_blipVertices.m_count, s_blipVertices.m_data, sizeof(C3Vector), &s_normal, 0, &s_color, 0, nullptr, 0, s_blipTexCoords2.m_data, sizeof(C2Vector), nullptr, 0);
    GxPrimLockIndexPtr(GxPrim_Triangles, s_blipIndices.m_count, s_blipIndices.m_data);
    GxDrawLockedElements();
    GxPrimUnlockVertexPtrs();
    s_blipVertices.SetCount(0);
    s_blipTexCoords2.SetCount(0);
    s_blipIndices.SetCount(0);
}

// VERIFY: a2aea681 manual
// OFFSET: 0x00580380
void CGMinimapFrame::RenderObjectBlips(const C44Matrix& rotation, bool otherFloor) {
    if (!s_objectBlipTexture) {
        return;
    }

    for (uint32_t list = MINIMAP_PLAYER_HOSTILE; list < MINIMAP_VEHICLE_GROUND_UNOCCUPIED; list++) {
        for (uint32_t i = 0; i < s_objInfo[list].m_count; i++) {
            OBJINFO* info = &s_objInfo[list].m_data[i];

            if (info->otherFloor != otherFloor) {
                continue;
            }

            C3Vector point(info->position.x, info->position.y, 0.0f);

            if (g_rotateMinimapCVar->m_intValue) {
                point = C3Vector(info->rotated.x, info->rotated.y, 0.0f);
                point *= rotation;
                info->position.x = point.x;
                info->position.y = point.y;
            }

            uint16_t base = static_cast<uint16_t>(s_blipVertices.m_count);
            C3Vector vertices[4];

            for (uint32_t j = 0; j < 4; j++) {
                vertices[j].x = CGMinimapFrame::s_blipQuads[0][j].x * this->m_layoutScale + point.x;
                vertices[j].y = CGMinimapFrame::s_blipQuads[0][j].y * this->m_layoutScale + point.y;
                vertices[j].z = 0.0f;
            }

            s_blipVertices.Add(4, vertices);
            uint16_t indices[6];
            indices[2] = base + 2;
            indices[3] = base + 2;
            indices[0] = base;
            indices[1] = base + 1;
            indices[4] = base + 1;
            indices[5] = base + 3;
            s_blipIndices.Add(6, indices);
            s_blipTexCoords2.Add(4, s_classBlipTexCoords[list]);
        }
    }

    if (!s_blipVertices.m_count) {
        return;
    }

    CGxTex* gxTex = TextureGetGxTex(s_objectBlipTexture, 0, nullptr);

    if (!gxTex) {
        return;
    }

    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    static CImVector s_color(0xFF, 0xFF, 0xFF, 0xFF);
    static CImVector s_otherFloorColor(0xB0, 0xB0, 0xB0, 0xFF);
    static C3Vector s_normal(0.0f, 0.0f, 1.0f);
    GxPrimLockVertexPtrs(s_blipVertices.m_count, s_blipVertices.m_data, sizeof(C3Vector), &s_normal, 0, otherFloor ? &s_otherFloorColor : &s_color, 0, nullptr, 0, s_blipTexCoords2.m_data, sizeof(C2Vector), nullptr, 0);
    GxPrimLockIndexPtr(GxPrim_Triangles, s_blipIndices.m_count, s_blipIndices.m_data);
    GxDrawLockedElements();
    GxPrimUnlockVertexPtrs();
    s_blipVertices.SetCount(0);
    s_blipTexCoords2.SetCount(0);
    s_blipIndices.m_count = 0;
}

// VERIFY: a016d4c5 manual
// OFFSET: 0x00580720
void CGMinimapFrame::RenderVehicleBlips(const C44Matrix& rotation) {
    for (uint32_t list = MINIMAP_VEHICLE_GROUND_UNOCCUPIED; list < MINIMAP_NUM_TYPES; list++) {
        CTexture* texture = s_vehicleBlipTextures[list - MINIMAP_VEHICLE_GROUND_UNOCCUPIED];

        if (!s_objInfo[list].m_count || !texture) {
            continue;
        }

        for (uint32_t i = 0; i < s_objInfo[list].m_count; i++) {
            OBJINFO* info = &s_objInfo[list].m_data[i];

            if (info->otherFloor) {
                continue;
            }

            C3Vector point(info->position.x, info->position.y, 0.0f);

            if (g_rotateMinimapCVar->m_intValue) {
                point = C3Vector(info->rotated.x, info->rotated.y, 0.0f);
                point *= rotation;
                info->position.x = point.x;
                info->position.y = point.y;
            }

            uint16_t base = static_cast<uint16_t>(s_blipVertices.m_count);
            C3Vector vertices[4];

            for (uint32_t j = 0; j < 4; j++) {
                vertices[j].x = CGMinimapFrame::s_blipQuads[1][j].x * this->m_layoutScale + point.x;
                vertices[j].y = CGMinimapFrame::s_blipQuads[1][j].y * this->m_layoutScale + point.y;
                vertices[j].z = 0.0f;
            }

            s_blipVertices.Add(4, vertices);
            uint16_t indices[6];
            indices[2] = base + 2;
            indices[3] = base + 2;
            indices[0] = base;
            indices[1] = base + 1;
            indices[4] = base + 1;
            indices[5] = base + 3;
            s_blipIndices.Add(6, indices);

            float facing = info->facing - s_arrowRotation;
            float cosine = std::cos(facing);
            float sine = std::sin(facing);
            C2Vector texCoords[4];
            texCoords[0].x = sine + 0.5f;
            texCoords[0].y = 0.5f - cosine;
            texCoords[1].x = 0.5f - cosine;
            texCoords[1].y = 0.5f - sine;
            texCoords[2].x = cosine + 0.5f;
            texCoords[2].y = sine + 0.5f;
            texCoords[3].x = 0.5f - sine;
            texCoords[3].y = cosine + 0.5f;
            s_blipTexCoords2.Add(4, texCoords);
        }

        if (!s_blipVertices.m_count) {
            return;
        }

        CGxTex* gxTex = TextureGetGxTex(texture, 0, nullptr);

        if (!gxTex) {
            return;
        }

        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        static CImVector s_color(0xFF, 0xFF, 0xFF, 0xFF);
        static C3Vector s_normal(0.0f, 0.0f, 1.0f);
        GxPrimLockVertexPtrs(s_blipVertices.m_count, s_blipVertices.m_data, sizeof(C3Vector), &s_normal, 0, &s_color, 0, nullptr, 0, s_blipTexCoords2.m_data, sizeof(C2Vector), nullptr, 0);
        GxPrimLockIndexPtr(GxPrim_Triangles, s_blipIndices.m_count, s_blipIndices.m_data);
        GxDrawLockedElements();
        GxPrimUnlockVertexPtrs();
        s_blipVertices.SetCount(0);
        s_blipTexCoords2.SetCount(0);
        s_blipIndices.m_count = 0;
    }
}

// VERIFY: 6699a7c8 manual
// OFFSET: 0x00580AE0
void CGMinimapFrame::RenderPartyBlips(const C44Matrix& rotation) {
    static C3Vector s_normal(0.0f, 0.0f, 1.0f);

    if (!s_arrowPartyTexture) {
        return;
    }

    MinimapGetPartyMembers(s_partyMembers);

    for (uint32_t i = 0; i < 5; i++) {
        if (!s_partyMembers[i].m_offMap) {
            continue;
        }

        float facing = s_partyMembers[i].m_facing;
        float cosine = std::cos(facing);
        float sine = std::sin(facing);
        C3Vector point;
        point.x = this->GetWidth() * this->m_layoutScale * 0.5f + this->m_layoutScale * CGMinimapFrame::s_blipSize4 * sine * -0.8f;
        point.y = this->GetWidth() * this->m_layoutScale * 0.5f + this->m_layoutScale * CGMinimapFrame::s_blipSize4 * cosine * 0.8f;
        point.z = 0.0f;

        if (g_rotateMinimapCVar->m_intValue) {
            facing = facing - this->m_facing;
            point *= rotation;
        }

        s_partyArrowPositions[i].x = point.x;
        s_partyArrowPositions[i].y = point.y;
        uint16_t base = static_cast<uint16_t>(s_blipVertices.m_count);
        C3Vector vertices[4];

        for (uint32_t j = 0; j < 4; j++) {
            vertices[j].x = CGMinimapFrame::s_blipQuads[2][j].x * this->m_layoutScale + point.x;
            vertices[j].y = CGMinimapFrame::s_blipQuads[2][j].y * this->m_layoutScale + point.y;
            vertices[j].z = CGMinimapFrame::s_blipQuads[2][j].z * this->m_layoutScale + point.z;
        }

        s_blipVertices.Add(4, vertices);
        uint16_t indices[6];
        indices[2] = base + 2;
        indices[3] = base + 2;
        indices[0] = base;
        indices[1] = base + 1;
        indices[4] = base + 1;
        indices[5] = base + 3;
        s_blipIndices.Add(6, indices);

        facing = facing - s_arrowRotation;
        cosine = std::cos(facing);
        sine = std::sin(facing);
        C2Vector texCoords[4];
        texCoords[0].x = sine + 0.5f;
        texCoords[0].y = 0.5f - cosine;
        texCoords[1].x = 0.5f - cosine;
        texCoords[1].y = 0.5f - sine;
        texCoords[2].x = cosine + 0.5f;
        texCoords[2].y = sine + 0.5f;
        texCoords[3].x = 0.5f - sine;
        texCoords[3].y = cosine + 0.5f;
        s_blipTexCoords2.Add(4, texCoords);
    }

    if (!s_blipVertices.m_count) {
        return;
    }

    CGxTex* gxTex = TextureGetGxTex(s_arrowPartyTexture, 0, nullptr);

    if (!gxTex) {
        return;
    }

    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    static CImVector s_color(0xFF, 0xFF, 0xFF, 0xFF);
    GxPrimLockVertexPtrs(s_blipVertices.m_count, s_blipVertices.m_data, sizeof(C3Vector), &s_normal, 0, &s_color, 0, nullptr, 0, s_blipTexCoords2.m_data, sizeof(C2Vector), nullptr, 0);
    GxPrimLockIndexPtr(GxPrim_Triangles, s_blipIndices.m_count, s_blipIndices.m_data);
    GxDrawLockedElements();
    GxPrimUnlockVertexPtrs();
    s_blipVertices.SetCount(0);
    s_blipTexCoords2.SetCount(0);
    s_blipIndices.m_count = 0;
}

// VERIFY: d41dccb8 manual
// OFFSET: 0x00580EC0
void CGMinimapFrame::RenderRaidArrows(const C44Matrix& rotation) {
    if (!s_arrowPartyTexture) {
        return;
    }

    MinimapGetRaidMembers(s_raidMembers);

    for (uint32_t i = 0; i < CGRaidInfo::MAX_RAID_MEMBERS; i++) {
        if (!s_raidMembers[i].m_offMap) {
            continue;
        }

        float facing = s_raidMembers[i].m_facing;
        float cosine = std::cos(facing);
        float sine = std::sin(facing);
        C3Vector point;
        point.x = this->GetWidth() * this->m_layoutScale * 0.5f + CGMinimapFrame::s_blipSize4 * sine * this->m_layoutScale * -0.8f;
        point.y = this->GetHeight() * this->m_layoutScale * 0.5f + CGMinimapFrame::s_blipSize4 * cosine * this->m_layoutScale * 0.8f;
        point.z = 0.0f;

        if (g_rotateMinimapCVar->m_intValue) {
            facing = facing - this->m_facing;
            point *= rotation;
        }

        s_raidArrowPositions[i].x = point.x;
        s_raidArrowPositions[i].y = point.y;
        uint16_t base = static_cast<uint16_t>(s_blipVertices.m_count);
        C3Vector vertices[4];

        for (uint32_t j = 0; j < 4; j++) {
            vertices[j].x = CGMinimapFrame::s_blipQuads[2][j].x * this->m_layoutScale + point.x;
            vertices[j].y = CGMinimapFrame::s_blipQuads[2][j].y * this->m_layoutScale + point.y;
            vertices[j].z = CGMinimapFrame::s_blipQuads[2][j].z * this->m_layoutScale + point.z;
        }

        s_blipVertices.Add(4, vertices);
        uint16_t indices[6];
        indices[2] = base + 2;
        indices[3] = base + 2;
        indices[0] = base;
        indices[1] = base + 1;
        indices[4] = base + 1;
        indices[5] = base + 3;
        s_blipIndices.Add(6, indices);

        facing = facing - s_arrowRotation;
        cosine = std::cos(facing);
        sine = std::sin(facing);
        C2Vector texCoords[4];
        texCoords[0].x = sine + 0.5f;
        texCoords[0].y = 0.5f - cosine;
        texCoords[1].x = 0.5f - cosine;
        texCoords[1].y = 0.5f - sine;
        texCoords[2].x = cosine + 0.5f;
        texCoords[2].y = sine + 0.5f;
        texCoords[3].x = 0.5f - sine;
        texCoords[3].y = cosine + 0.5f;
        s_blipTexCoords2.Add(4, texCoords);
    }

    if (!s_blipVertices.m_count) {
        return;
    }

    CGxTex* gxTex = TextureGetGxTex(s_arrowPartyTexture, 0, nullptr);

    if (!gxTex) {
        return;
    }

    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    static C3Vector s_normal(0.0f, 0.0f, 1.0f);
    static CImVector s_color(0xFF, 0xFF, 0xFF, 0xFF);
    GxPrimLockVertexPtrs(s_blipVertices.m_count, s_blipVertices.m_data, sizeof(C3Vector), &s_normal, 0, &s_color, 0, nullptr, 0, s_blipTexCoords2.m_data, sizeof(C2Vector), nullptr, 0);
    GxPrimLockIndexPtr(GxPrim_Triangles, s_blipIndices.m_count, s_blipIndices.m_data);
    GxDrawLockedElements();
    GxPrimUnlockVertexPtrs();
    s_blipVertices.SetCount(0);
    s_blipTexCoords2.SetCount(0);
    s_blipIndices.m_count = 0;
}

// VERIFY: b168ac00 manual
// OFFSET: 0x0057BD10
void CGMinimapFrame::RenderInsideSortQuads(MINIMAPTILE** head) {
    for (uint32_t i = 0; i < MAX_MINIMAP_TILES; i++) {
        MINIMAPTILE* tile = &s_tiles[i];

        if (!(tile->m_flags & MINIMAPTILE::FLAGS::IN_USE) || !tile->m_texture) {
            continue;
        }

        MINIMAPTILE** link = head;

        for (MINIMAPTILE* current = *head; current; current = current->m_nextSorted) {
            if (current->m_depth >= tile->m_depth) {
                break;
            }

            link = &current->m_nextSorted;
        }

        tile->m_nextSorted = *link;
        *link = tile;
    }
}

// VERIFY: 3e4f29c8 manual
// OFFSET: 0x0057E7F0
void CGMinimapFrame::RenderInsideQuad(MINIMAPTILE* tile, const CImVector* color) {
    C3Vector vertices[4];
    vertices[0] = C3Vector(tile->m_bounds.b.x, tile->m_bounds.b.y, 0.0f);
    vertices[1] = C3Vector(tile->m_bounds.t.x, tile->m_bounds.b.y, 0.0f);
    vertices[2] = C3Vector(tile->m_bounds.t.x, tile->m_bounds.t.y, 0.0f);
    vertices[3] = C3Vector(tile->m_bounds.b.x, tile->m_bounds.t.y, 0.0f);
    CGxTex* gxTex = TextureGetGxTex(tile->m_texture, 0, nullptr);

    if (!gxTex) {
        return;
    }

    CGxTexParms parms;
    GxTexParameters(gxTex, parms);
    float halfX = 0.5f / parms.width;
    float halfY = 0.5f / parms.height;
    C2Vector texCoords[4];
    texCoords[0] = C2Vector(halfX, 1.0f - halfY);
    texCoords[1] = C2Vector(1.0f - halfX, 1.0f - halfY);
    texCoords[2] = C2Vector(1.0f - halfX, halfY);
    texCoords[3] = C2Vector(halfX, halfY);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    GxRsSet(GxRs_DepthTest, 0);
    GxPrimLockVertexPtrs(4, vertices, sizeof(C3Vector), nullptr, 0, color, 0, nullptr, 0, texCoords, sizeof(C2Vector), nullptr, 0);
    GxDrawLockedElements(GxPrim_TriangleStrip, 4, s_insideQuadIndices);
    GxPrimUnlockVertexPtrs();
}

// VERIFY: 9d3272fd manual
// OFFSET: 0x00581290
void CGMinimapFrame::RenderInsideTexture(const CImVector* color) {
    C44Matrix savedProjection;
    savedProjection = g_theGxDevicePtr->m_projection;
    C44Matrix ortho;
    float extent = s_indoor.m_radius * 1.5f;
    GxuXformCreateOrtho(-extent, extent, -extent, extent, -2500.0f, 2500.0f, ortho);
    g_theGxDevicePtr->XformSetProjection(ortho);

    C44Matrix savedView;
    CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    savedView = viewStack.m_mtx[viewStack.m_level];
    C44Matrix identity;
    g_theGxDevicePtr->XformSetView(identity);

    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->RsInit();
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_DepthTest, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_BlendingMode, GxBlend_AlphaKey);
    GxRsDefault(GxRs_AlphaRef);

    g_theGxDevicePtr->XformPush(GxXform_World);
    CGxMatrixStack& world = g_theGxDevicePtr->m_xforms[GxXform_World];
    world.Identity();
    world.m_dirty = 1;
    world.m_flags[world.m_level] &= ~1u;
    world.m_mtx[world.m_level] *= s_indoor.m_matrix;
    C3Vector center = s_indoor.m_center * s_indoor.m_invMatrix;
    GxXformTranslate(GxXform_World, C3Vector(-center.x, -center.y, -center.z));

    MINIMAPTILE* head = nullptr;
    CGMinimapFrame::RenderInsideSortQuads(&head);

    for (MINIMAPTILE* tile = head; tile; tile = tile->m_nextSorted) {
        CGMinimapFrame::RenderInsideQuad(tile, color);
    }

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->XformSetView(savedView);
    g_theGxDevicePtr->XformSetProjection(savedProjection);
    CShaderEffect::UpdateProjMatrix();
    g_theGxDevicePtr->RsPop();
}

// VERIFY: e449b7d7 manual
// OFFSET: 0x00581CD0
void CGMinimapFrame::MinimapTextureCallback(EGxTexCommand command, uint32_t width, uint32_t height, uint32_t d, uint32_t mipLevel, void* userArg, uint32_t& texelStrideInBytes, const void*& texels) {
    if (command != GxTex_Latch) {
        return;
    }

    float minX = g_theGxDevicePtr->m_viewport.x.l;
    float maxX = g_theGxDevicePtr->m_viewport.x.h;
    float minY = g_theGxDevicePtr->m_viewport.y.l;
    float maxY = g_theGxDevicePtr->m_viewport.y.h;
    float minZ = g_theGxDevicePtr->m_viewport.z.l;
    float maxZ = g_theGxDevicePtr->m_viewport.z.h;
    CGxTex* target = TextureGetGxTex(s_indoor.m_texture, 1, nullptr);
    GxRsSet(GxRs_ScissorTest, 0);
    g_theGxDevicePtr->DeviceSetRenderTarget(GxBuffers_Color, target, 0);
    GxXformSetViewport(0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f);
    uint8_t alpha;

    if (CGMinimapFrame::s_minimapFrame) {
        alpha = CGMinimapFrame::s_minimapFrame->m_alpha * CGMinimapFrame::s_minimapFrame->m_parentAlpha / 255;
    } else {
        alpha = 0xFF;
    }

    GxSceneClear(GxBufferBit_Color, CImVector(0, 0, 0, alpha));
    CImVector saveClearColor(0xFF, 0xFF, 0xFF, alpha);
    CGMinimapFrame::RenderInsideTexture(&saveClearColor);
    GxRsSet(GxRs_ScissorTest, 0);
    g_theGxDevicePtr->DeviceSetRenderTarget(GxBuffers_Color, nullptr, 0);
    GxXformSetViewport(minX, maxX, minY, maxY, minZ, maxZ);
}

// VERIFY: c51a3f7b manual
// OFFSET: 0x00581740
void CGMinimapFrame::RenderInside(float scale, const C2Vector* center, const CImVector* color) {
    g_theGxDevicePtr->RsSet(GxRs_VertexShader, static_cast<void*>(nullptr));
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, static_cast<void*>(nullptr));
    C44Matrix savedProjection;
    savedProjection = g_theGxDevicePtr->m_projection;
    C44Matrix ortho;
    float half = scale * 0.5f;
    GxuXformCreateOrtho(-half, half, -half, half, -1000.0f, 1000.0f, ortho);
    g_theGxDevicePtr->XformSetProjection(ortho);
    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_TextureShader0, 1);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, TextureGetGxTex(s_indoor.m_texture, 1, nullptr));
    g_theGxDevicePtr->XformPush(GxXform_Tex0);

    C44Matrix texMatrix;
    texMatrix.Translate(C3Vector(0.0f, 1.0f, 0.0f));
    texMatrix.Scale(C3Vector(1.0f, -1.0f, 1.0f));
    texMatrix.Translate(C3Vector(center->x, center->y, 0.0f));
    texMatrix.Scale(0.33333334f);

    if (g_rotateMinimapCVar->m_intValue) {
        texMatrix.RotateAroundZ(this->m_facing);
    }

    GxXformSet(GxXform_Tex0, texMatrix);
    GxRsSet(GxRs_TextureShader1, 1);
    g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(s_minimapMaskTexture, 1, nullptr));
    g_theGxDevicePtr->XformPush(GxXform_Tex1);
    GxXformTranslate(GxXform_Tex1, C3Vector(0.0f, 1.0f, 0.0f));
    GxXformScale(GxXform_Tex1, C3Vector(1.0f, -1.0f, 1.0f));
    GxXformTranslate(GxXform_Tex1, C3Vector(0.5f, 0.5f, 0.0f));
    GxXformScale(GxXform_Tex1, C3Vector(0.5f, 0.5f, 0.5f));
    g_theGxDevicePtr->XformPush(GxXform_World);
    GxXformScale(GxXform_World, C3Vector(half, half, half));

    static C3Vector s_positions[4] = { C3Vector(-1.0f, -1.0f, 0.0f), C3Vector(-1.0f, 1.0f, 0.0f), C3Vector(1.0f, 1.0f, 0.0f), C3Vector(1.0f, -1.0f, 0.0f) };
    static C2Vector s_texCoords[4] = { C2Vector(-1.0f, -1.0f), C2Vector(-1.0f, 1.0f), C2Vector(1.0f, 1.0f), C2Vector(1.0f, -1.0f) };

    GxPrimLockVertexPtrs(4, s_positions, sizeof(C3Vector), nullptr, 0, color, 0, nullptr, 0, s_texCoords, sizeof(C2Vector), s_texCoords, sizeof(C2Vector));
    GxDrawLockedElements(GxPrim_TriangleStrip, 4, s_insideIndices);
    GxPrimUnlockVertexPtrs();
    g_theGxDevicePtr->XformSetProjection(savedProjection);
    CShaderEffect::UpdateProjMatrix();
    GxXformPop(GxXform_World);
    GxXformPop(GxXform_Tex1);
    GxXformPop(GxXform_Tex0);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 2325fb71 manual
// OFFSET: 0x0057E020
static int32_t UpdateObjectInteractIcon(WOWGUID guid, void* param) {
    CGObject_C* object = ClntObjMgrObjectPtr(guid, TYPE_OBJECT, __FILE__, __LINE__);

    if (object && (object->m_questStatus == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_2 || object->m_questStatus == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_3 || object->m_questStatus == QUEST_GIVER_STATUS::QUEST_GIVER_UNKNOWN_4)) {
        object->UpdateInteractIcon();
    }

    return 1;
}

// VERIFY: b1b39bd3 auto
// OFFSET: 0x0057E070
void CGMinimapFrame::LoadTrackingInfo(const TrackingTypeInfo* info) {
    bool wasQuestTracking = CGMinimapFrame::s_trackingInfo ? CGMinimapFrame::s_trackingInfo->m_type == TRACKING_TYPE::TRACKING_TYPE_TRIVIAL_QUESTS : false;
    CGMinimapFrame::s_trackingInfo = info;
    CVar* var = CVar::Lookup("minimapTrackedInfo");

    if (var) {
        if (info) {
            var->Set(info->m_name, true, false, false, true);
        } else {
            var->Set("", true, false, false, true);
        }
    }

    bool isQuestTracking = CGMinimapFrame::s_trackingInfo ? CGMinimapFrame::s_trackingInfo->m_type == TRACKING_TYPE::TRACKING_TYPE_TRIVIAL_QUESTS : false;

    if (wasQuestTracking != isQuestTracking) {
        ClntObjMgrEnumVisibleObjects(UpdateObjectInteractIcon, nullptr);
    }

    Script_SendUniqueSignal(SCRIPT_EVENT_MINIMAP_UPDATE_TRACKING);
}

// VERIFY: 0d1f704a manual
// OFFSET: 0x0057C720
int32_t CGMinimapFrame::OnLayerTrackUpdate(const CMouseEvent& evt) {
    if (!CSimpleFrame::OnLayerTrackUpdate(evt)) {
        bool anyObject = false;

        for (uint32_t i = 0; i < MINIMAP_NUM_TYPES; i++) {
            if (s_hoverObjects[i]) {
                anyObject = true;
                break;
            }
        }

        if (s_hoverPOIs || s_hoverPOIDirections || s_hoverParty || s_hoverRaid || anyObject) {
            s_hoverPOIs = 0;
            memset(s_hoverObjects, 0, sizeof(s_hoverObjects));
            s_hoverPOIDirections = 0;
            s_hoverParty = 0;
            s_hoverRaid = 0;
            CGGameUI::m_gameTooltip->Hide();
        }

        return 0;
    }

    float mouseX = evt.m_data.m_mousePosition.x;
    float mouseY = evt.m_data.m_mousePosition.y;
    CRect baseRect;
    this->GetRect(&baseRect);
    float half = CGMinimapFrame::s_blipHalfSize1;
    uint32_t pois = 0;

    for (uint32_t i = 0; i < s_poiInfo.Count(); i++) {
        float x = s_poiInfo[i].position.x + baseRect.minX;
        float y = s_poiInfo[i].position.y + baseRect.minY;

        if (x - half <= mouseX && x + half >= mouseX && half + y >= mouseY && y - half <= mouseY) {
            pois |= 1 << i;
        }
    }

    uint32_t objects[MINIMAP_NUM_TYPES];
    memset(objects, 0, sizeof(objects));

    for (uint32_t i = 0; i < MINIMAP_NUM_TYPES; i++) {
        for (uint32_t j = 0; j < s_objInfo[i].Count(); j++) {
            OBJINFO& info = s_objInfo[i][j];
            float x = info.position.x + baseRect.minX;
            float y = info.position.y + baseRect.minY;

            if (x - half > mouseX || x + half < mouseX || half + y < mouseY || y - half > mouseY) {
                continue;
            }

            const char* name;
            CGObject_C* object = ClntObjMgrObjectPtr(info.guid, TYPE_OBJECT, __FILE__, __LINE__);

            if (object) {
                name = object->GetObjectName();
            } else {
                WOWGUID requester = WOWGUID();
                NameCache* record = g_nameDBCache.GetRecord(info.guid.m_guid, requester, nullptr, nullptr, false);
                name = record ? record->m_name : nullptr;
            }

            if (name) {
                objects[i] |= 1 << j;
            }
        }
    }

    float tolerance = this->m_layoutScale * 0.005f;
    uint32_t directions = 0;

    for (uint32_t i = 0; i < s_poiDirections.Count(); i++) {
        if ((!s_indoor.m_active || s_poiDirections[i].alwaysShow) && std::fabs(mouseX - (s_poiArrowPositions[i].x + baseRect.minX)) < tolerance && std::fabs(mouseY - (s_poiArrowPositions[i].y + baseRect.minY)) < tolerance) {
            directions |= 1 << i;
        }
    }

    uint32_t party = 0;

    for (uint32_t i = 0; i < 5; i++) {
        if (s_partyMembers[i].m_offMap && std::fabs(mouseX - (s_partyArrowPositions[i].x + baseRect.minX)) < tolerance && std::fabs(mouseY - (s_partyArrowPositions[i].y + baseRect.minY)) < tolerance) {
            party |= 1 << i;
        }
    }

    uint64_t raid = 0;

    for (uint32_t i = 0; i < CGRaidInfo::MAX_RAID_MEMBERS; i++) {
        if (s_raidMembers[i].m_offMap && std::fabs(mouseX - (s_raidArrowPositions[i].x + baseRect.minX)) < tolerance && std::fabs(mouseY - (s_raidArrowPositions[i].y + baseRect.minY)) < tolerance) {
            raid |= 1ull << i;
        }
    }

    bool objectsChanged = false;

    for (uint32_t i = 0; i < MINIMAP_NUM_TYPES; i++) {
        if (s_hoverObjects[i] != objects[i]) {
            objectsChanged = true;
            break;
        }
    }

    if (s_hoverPOIs == pois && !objectsChanged && s_hoverPOIDirections == directions && s_hoverParty == party && s_hoverRaid == raid) {
        return 1;
    }

    s_hoverPOIs = pois;
    s_hoverPOIDirections = directions;
    s_hoverParty = party;
    s_hoverRaid = raid;
    bool anyObject = false;

    for (uint32_t i = 0; i < MINIMAP_NUM_TYPES; i++) {
        s_hoverObjects[i] = objects[i];

        if (objects[i]) {
            anyObject = true;
        }
    }

    int32_t colorblind = 0;
    CVar* colorblindVar = CVar::Lookup("colorblindMode");

    if (colorblindVar && colorblindVar->m_intValue) {
        colorblind = 1;
    }

    CGTooltip* tooltip = CGGameUI::m_gameTooltip;

    if (!tooltip) {
        return 1;
    }

    if (!s_hoverPOIs && !anyObject && !s_hoverPOIDirections && !s_hoverParty && !s_hoverRaid) {
        tooltip->Hide();
        return 1;
    }

    tooltip->SetOwner(this, ANCHOR_CURSOR, 0.0f, 0.0f);
    bool first = true;
    char text[4096];
    text[0] = 0;

    if (s_hoverPOIDirections) {
        for (uint32_t i = 0; i < 3; i++) {
            if (s_hoverPOIDirections & (1 << i)) {
                if (!first) {
                    SStrPack(text, "\n", sizeof(text));
                }

                first = false;
                SStrPack(text, s_poiDirections.m_data[i].name, sizeof(text));
            }
        }
    }

    if (s_hoverParty) {
        for (uint32_t i = 0; i < 5; i++) {
            if (s_hoverParty & (1 << i)) {
                if (!first) {
                    SStrPack(text, "\n", sizeof(text));
                }

                first = false;
                SStrPack(text, s_partyMembers[i].m_name, sizeof(text));
            }
        }
    }

    if (s_hoverRaid) {
        for (uint32_t i = 0; i < CGRaidInfo::MAX_RAID_MEMBERS; i++) {
            if (s_hoverRaid & (1ull << i)) {
                if (!first) {
                    SStrPack(text, "\n", sizeof(text));
                }

                first = false;
                SStrPack(text, s_raidMembers[i].m_name, sizeof(text));
            }
        }
    }

    if (s_hoverPOIs) {
        for (uint32_t i = 0; i < s_poiInfo.Count(); i++) {
            if (s_hoverPOIs & (1 << i)) {
                if (!first) {
                    SStrPack(text, "\n", sizeof(text));
                }

                first = false;
                SStrPack(text, s_poiInfo[i].name, sizeof(text));
            }
        }
    }

    for (uint32_t i = 0; i < MINIMAP_NUM_TYPES; i++) {
        for (uint32_t j = 0; j < s_objInfo[i].Count(); j++) {
            if (!(s_hoverObjects[i] & (1 << j))) {
                continue;
            }

            const char* name;
            CGObject_C* object = ClntObjMgrObjectPtr(s_objInfo[i][j].guid, TYPE_OBJECT, __FILE__, __LINE__);

            if (object) {
                name = object->GetObjectName();
            } else {
                WOWGUID requester = WOWGUID();
                NameCache* record = g_nameDBCache.GetRecord(s_objInfo[i][j].guid.m_guid, requester, nullptr, nullptr, false);
                name = record ? record->m_name : nullptr;
            }

            if (!name) {
                continue;
            }

            if (!first) {
                SStrPack(text, "\n", sizeof(text));
            }

            first = false;

            if (s_objInfo[i][j].otherFloor) {
                SStrPack(text, "|cffb0b0b0", sizeof(text));
            }

            SStrPack(text, name, sizeof(text));

            if (s_objInfo[i][j].questGiver && colorblind) {
                uint32_t length = SStrLen(text);
                SStrPrintf(&text[length], sizeof(text) - length, "\n <%s>", FrameScript_GetText("MINIMAP_TRACKING_FLIGHTMASTER", -1, GENDER_NOT_APPLICABLE));
            }

            if (s_objInfo[i][j].tracked && object) {
                STORM_ASSERT(object->IsA(TYPE_UNIT));
                const char* title = static_cast<CGUnit_C*>(object)->GetUnitTitle();

                if (title) {
                    uint32_t length = SStrLen(text);
                    SStrPrintf(&text[length], sizeof(text) - length, "\n <%s>", title);
                }
            }

            if (s_objInfo[i][j].otherFloor) {
                SStrPack(text, "|r", sizeof(text));
            }
        }
    }

    tooltip->AddLine(text, nullptr, 0);
    tooltip->Show();
    return 1;
}

// VERIFY: ac080634 manual
// OFFSET: 0x0057BD90
void CGMinimapFrame::ShutdownGame() {
    if (s_minimapMaskTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_minimapMaskTexture));
    }

    s_minimapMaskTexture = nullptr;

    if (s_iconTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_iconTexture));
    }

    s_iconTexture = nullptr;

    if (s_objectBlipTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_objectBlipTexture));
    }

    s_objectBlipTexture = nullptr;

    if (s_classBlipTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_classBlipTexture));
    }

    s_classBlipTexture = nullptr;

    for (uint32_t i = 0; i < 7; i++) {
        HandleClose(reinterpret_cast<HOBJECT>(s_vehicleBlipTextures[i]));
        s_vehicleBlipTextures[i] = nullptr;
    }

    if (s_arrowStaticTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_arrowStaticTexture));
    }

    s_arrowStaticTexture = nullptr;

    if (s_arrowPOITexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_arrowPOITexture));
    }

    s_arrowPOITexture = nullptr;

    if (s_arrowCorpseTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_arrowCorpseTexture));
    }

    s_arrowCorpseTexture = nullptr;

    if (s_arrowPartyTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_arrowPartyTexture));
    }

    s_arrowPartyTexture = nullptr;
}

int32_t Script_SetMaskTexture(lua_State* L);
int32_t Script_SetIconTexture(lua_State* L);
int32_t Script_SetBlipTexture(lua_State* L);
int32_t Script_SetClassBlipTexture(lua_State* L);
int32_t Script_SetPOIArrowTexture(lua_State* L);
int32_t Script_SetStaticPOIArrowTexture(lua_State* L);
int32_t Script_SetCorpsePOIArrowTexture(lua_State* L);
int32_t Script_SetPlayerTexture(lua_State* L);
int32_t Script_SetZoom(lua_State* L);
int32_t Script_PingLocation(lua_State* L);
int32_t Script_GetPingPosition(lua_State* L);

// VERIFY: 756048df auto
// OFFSET: 0x0057C060
void CGMinimapFrame::DestroyScriptMetaTable() {
    luaL_unref(FrameScript_GetContext(), LUA_REGISTRYINDEX, CGMinimapFrame::s_metatable);
    CGMinimapFrame::s_metatable = LUA_NOREF;
}

// VERIFY: 6485707d auto
// OFFSET: 0x0057E340
void CGMinimapFrame::CreateScriptMetaTable() {
    CGMinimapFrame::s_metatable = FrameScript_Object::CreateScriptMetaTable(FrameScript_GetContext(), &CGMinimapFrame::RegisterScriptMethods);
}

// VERIFY: 36da42d2 auto
// OFFSET: 0x0057F170
static int32_t Script_GetNumTrackingTypes(lua_State* L) {
    uint32_t spells = s_trackingSpells.Count();
    lua_pushnumber(L, spells + CGMinimapFrame::CountAvailableTrackingTypes());
    return 1;
}

// VERIFY: e7934d4c auto
// OFFSET: 0x0057F4F0
static int32_t Script_GetTrackingTexture(lua_State* L) {
    char texture[260];

    if (CGMinimapFrame::s_trackingInfo) {
        SStrPrintf(texture, sizeof(texture), "%s\\%s", "Interface\\Minimap\\Tracking", CGMinimapFrame::s_trackingInfo->m_texture);
    } else {
        SpellRec spell;

        if (g_spellDB.GetRecord(CGMinimapFrame::s_trackingSpell, &spell)) {
            SpellIconRec* icon = g_spellIconDB.GetRecord(spell.m_activeIconID ? spell.m_activeIconID : spell.m_spellIconID);

            if (icon) {
                lua_pushstring(L, icon->m_textureFilename);
                return 1;
            }
        }

        SStrPrintf(texture, sizeof(texture), "%s\\%s", "Interface\\Minimap\\Tracking", "None");
    }

    lua_pushstring(L, texture);
    return 1;
}

// VERIFY: daed492b auto
// OFFSET: 0x0057E1C0
static int32_t Script_SetPlayerTextureHeight(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isnumber(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetPlayerTextureHeight(height)", name ? name : "<unnamed>");
        return 0;
    }

    float height = lua_tonumber(L, 2);
    height = NDCToDDCWidth(height / (CoordinateGetAspectCompensation() * 1024.0f));

    if (minimap->m_playerTexture) {
        minimap->m_playerTexture->SetHeight(height);
    }

    return 0;
}

// VERIFY: e965c33d auto
// OFFSET: 0x0057E280
static int32_t Script_SetPlayerTextureWidth(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isnumber(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetPlayerTextureWidth(Width)", name ? name : "<unnamed>");
        return 0;
    }

    float width = lua_tonumber(L, 2);
    width = NDCToDDCWidth(width / (CoordinateGetAspectCompensation() * 1024.0f));

    if (minimap->m_playerTexture) {
        minimap->m_playerTexture->SetWidth(width);
    }

    return 0;
}

// VERIFY: c8962cb4 manual
// OFFSET: 0x0057F1B0
static int32_t Script_GetTrackingInfo(lua_State* L) {
    int32_t index = static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 1))) - 1;

    // The original uses an unsigned JNB, rejecting negative indices as well.
    if (static_cast<uint32_t>(index) >= s_trackingSpells.Count()) {
        const TrackingTypeInfo* info = CGMinimapFrame::GetTrackingTypeByIndex(index - s_trackingSpells.Count());

        if (!info) {
            return 0;
        }

        lua_pushstring(L, FrameScript_GetText(info->m_name, -1, GENDER_NOT_APPLICABLE));
        char texture[128];
        SStrPrintf(texture, sizeof(texture), "%s\\%s", "Interface\\Minimap\\Tracking", info->m_texture);
        lua_pushstring(L, texture);

        if (CGMinimapFrame::s_trackingInfo == info) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }

        lua_pushstring(L, "other");
        return 4;
    }

    SpellRec spell;

    if (!g_spellDB.GetRecord(s_trackingSpells.m_data[index], &spell)) {
        return 0;
    }

    bool active = CGMinimapFrame::s_trackingSpell == spell.m_ID;
    lua_pushstring(L, spell.m_name_lang);
    SpellIconRec* icon = g_spellIconDB.GetRecord(active && spell.m_activeIconID ? spell.m_activeIconID : spell.m_spellIconID);

    if (icon) {
        lua_pushstring(L, icon->m_textureFilename);
    } else {
        lua_pushnil(L);
    }

    if (active) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    lua_pushstring(L, "spell");
    return 4;
}

// VERIFY: e417bf52 manual
// OFFSET: 0x0057BF50
static int32_t Script_GetZoomLevels(lua_State* L) {
    lua_pushnumber(L, static_cast<uint32_t>(MinimapGetZoomLevels()));
    return 1;
}

// VERIFY: de4c09b0 manual
// OFFSET: 0x0057BF90
static int32_t Script_GetZoom(lua_State* L) {
    lua_pushnumber(L, static_cast<uint32_t>(MinimapGetZoom()));
    return 1;
}

// VERIFY: e16a0b62 manual
// OFFSET: 0x0057BFD0
static int32_t Script_SetZoom(lua_State* L) {
    if (!lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SetZoom(level)");
        return 0;
    }

    MinimapSetZoom(static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(L, 2))));
    return 0;
}

// VERIFY: 3937ee2d manual
// OFFSET: 0x0057E100
static int32_t Script_SetPlayerTexture(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isstring(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetPlayerTexture(\"file\")", name ? name : "<unnamed>");
    }

    if (!minimap->m_playerTexture->SetTexture(lua_tolstring(L, 2, nullptr), 0, 0, CSimpleTexture::s_textureFilterMode, ImageMode_Normal)) {
        const char* name = minimap->GetName();
        luaL_error(L, "%s:SetPlayerTexture(): Couldn't load the file %s", name ? name : "<unnamed>", lua_tolstring(L, 2, nullptr));
    }

    return 0;
}

// VERIFY: cf4a0724 manual
// OFFSET: 0x0057ED70
static int32_t Script_PingLocation(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 0;
    }

    float x = 0.0f;
    float y = 0.0f;
    float radius = MinimapGetViewRadius();
    float diameter = radius + radius;

    if (lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));
        y = lua_tonumber(L, 2);
        y = -NDCToDDCWidth(y / (CoordinateGetAspectCompensation() * 1024.0f));
        x = lua_tonumber(L, 3);
        x = NDCToDDCWidth(x / (CoordinateGetAspectCompensation() * 1024.0f));
        x = x / minimap->GetWidth() * diameter;
        y = y / minimap->GetHeight() * diameter;

        if (g_rotateMinimapCVar->m_intValue) {
            C44Matrix matrix;
            matrix *= C44Matrix::Rotation(CGMinimapFrame::s_facing, C3Vector(0.0f, 0.0f, 1.0f), true);
            C3Vector rotated = TransformDirection(C3Vector(x, y, 0.0f), matrix);
            x = rotated.x;
            y = rotated.y;
        }
    }

    x = player->GetPosition().x + x;
    y = player->GetPosition().y + y;

    if (CGPartyInfo::m_members[0] || CGRaidInfo::m_numMembers) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(MSG_MINIMAP_PING));
        msg.Put(x);
        msg.Put(y);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    WOWGUID guid = ClntObjMgrGetActivePlayer();
    C2Vector position;
    position.x = x;
    position.y = y;
    CGMinimapFrame::SetPingPosition(guid, position);
    return 0;
}

// VERIFY: fa6140d8 manual
// OFFSET: 0x0057EFE0
static int32_t Script_GetPingPosition(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return 2;
    }

    float radius = MinimapGetViewRadius();
    float diameter = radius + radius;
    C2Vector position(player->GetPosition());
    float x = CGMinimapFrame::s_pingPosition.x - position.x;
    float y = CGMinimapFrame::s_pingPosition.y - position.y;

    if (g_rotateMinimapCVar->m_intValue) {
        C44Matrix matrix;
        matrix *= C44Matrix::Rotation(-CGMinimapFrame::s_facing, C3Vector(0.0f, 0.0f, 1.0f), true);
        C3Vector rotated = C3Vector(x, y, 0.0f) * matrix;
        x = rotated.x;
        y = rotated.y;
    }

    double scale = 1.0 / diameter;
    x = x * scale;
    lua_pushnumber(L, -(scale * y));
    lua_pushnumber(L, x);
    return 2;
}

// VERIFY: 77953830 manual
// OFFSET: 0x0057F380
static int32_t Script_SetTracking(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        int32_t spellId = CGMinimapFrame::s_trackingSpell;

        if (spellId) {
            SpellRec spell;

            if (g_spellDB.GetRecord(spellId, &spell)) {
                Spell_C_CancelAura(&spell, ClntObjMgrGetActivePlayerObj(), -1);
                CGMinimapFrame::s_trackingSpell = 0;
                Script_SendUniqueSignal(SCRIPT_EVENT_MINIMAP_UPDATE_TRACKING);
            }
        }

        CGMinimapFrame::LoadTrackingInfo(nullptr);
        return 0;
    }

    int32_t index = static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 1))) - 1;

    // The original uses an unsigned JNB to skip this array access.
    if (static_cast<uint32_t>(index) < s_trackingSpells.Count()) {
        Spell_C::CastSpell(s_trackingSpells.m_data[index], nullptr, WOWGUID(), false);
        return 0;
    }

    const TrackingTypeInfo* info = CGMinimapFrame::GetTrackingTypeByIndex(index - s_trackingSpells.Count());

    if (!info) {
        return 0;
    }

    int32_t spellId = CGMinimapFrame::s_trackingSpell;

    if (spellId) {
        SpellRec spell;

        if (g_spellDB.GetRecord(spellId, &spell)) {
            Spell_C_CancelAura(&spell, ClntObjMgrGetActivePlayerObj(), -1);
        }
    }

    CGMinimapFrame::LoadTrackingInfo(info);
    return 0;
}

// VERIFY: 2a971c41 manual
// OFFSET: 0x00583860
static int32_t Script_SetMaskTexture(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isstring(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetMaskTexture(\"file\")", name ? name : "<unnamed>");
    }

    CStatus status;

    if (s_minimapMaskTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_minimapMaskTexture));
    }

    s_minimapMaskTexture = TextureCreate(lua_tolstring(L, 2, nullptr), CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 3);

    if (status.m_highestSeverity >= STATUS_ERROR) {
        const char* name = minimap->GetName();
        luaL_error(L, "%s:SetMaskTexture(): Couldn't load the file %s", name ? name : "<unnamed>", lua_tolstring(L, 2, nullptr));
    }

    return 0;
}

// VERIFY: 481d932d manual
// OFFSET: 0x00583980
static int32_t Script_SetPOIArrowTexture(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isstring(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetPOITexture(\"file\")", name ? name : "<unnamed>");
    }

    CStatus status;

    if (s_arrowPOITexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_arrowPOITexture));
    }

    s_arrowPOITexture = TextureCreate(lua_tolstring(L, 2, nullptr), CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 3);

    if (status.m_highestSeverity >= STATUS_ERROR) {
        const char* name = minimap->GetName();
        luaL_error(L, "%s:SetPOITexture(): Couldn't load the file %s", name ? name : "<unnamed>", lua_tolstring(L, 2, nullptr));
    }

    return 0;
}

// VERIFY: 3c5ea1bd manual
// OFFSET: 0x00583AA0
static int32_t Script_SetStaticPOIArrowTexture(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isstring(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetStaticPOITexture(\"file\")", name ? name : "<unnamed>");
    }

    CStatus status;

    if (s_arrowStaticTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_arrowStaticTexture));
    }

    s_arrowStaticTexture = TextureCreate(lua_tolstring(L, 2, nullptr), CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 3);

    if (status.m_highestSeverity >= STATUS_ERROR) {
        const char* name = minimap->GetName();
        luaL_error(L, "%s:SetStaticPOITexture(): Couldn't load the file %s", name ? name : "<unnamed>", lua_tolstring(L, 2, nullptr));
    }

    return 0;
}

// VERIFY: 3a47b4f3 manual
// OFFSET: 0x00583BC0
static int32_t Script_SetCorpsePOIArrowTexture(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isstring(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetCorpsePOITexture(\"file\")", name ? name : "<unnamed>");
    }

    CStatus status;

    if (s_arrowCorpseTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_arrowCorpseTexture));
    }

    s_arrowCorpseTexture = TextureCreate(lua_tolstring(L, 2, nullptr), CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 3);

    if (status.m_highestSeverity >= STATUS_ERROR) {
        const char* name = minimap->GetName();
        luaL_error(L, "%s:SetCorspePOITexture(): Couldn't load the file %s", name ? name : "<unnamed>", lua_tolstring(L, 2, nullptr));
    }

    return 0;
}

// VERIFY: 0c522adf manual
// OFFSET: 0x00583CE0
static int32_t Script_SetIconTexture(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isstring(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetIconTexture(\"file\")", name ? name : "<unnamed>");
    }

    CStatus status;

    if (s_iconTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_iconTexture));
    }

    s_iconTexture = TextureCreate(lua_tolstring(L, 2, nullptr), CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 3);

    if (status.m_highestSeverity >= STATUS_ERROR) {
        const char* name = minimap->GetName();
        luaL_error(L, "%s:SetIconTexture(): Couldn't load the file %s", name ? name : "<unnamed>", lua_tolstring(L, 2, nullptr));
    }

    return 0;
}

// VERIFY: 41ead87f manual
// OFFSET: 0x00583E00
static int32_t Script_SetBlipTexture(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isstring(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetBlipTexture(\"file\")", name ? name : "<unnamed>");
    }

    const char* fileName = lua_tolstring(L, 2, nullptr);

    if (!fileName || !*fileName) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetBlipTexture(\"file\")", name ? name : "<unnamed>");
    }

    CStatus status;

    if (s_objectBlipTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_objectBlipTexture));
    }

    s_objectBlipTexture = TextureCreate(fileName, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 3);

    if (status.m_highestSeverity >= STATUS_ERROR) {
        const char* name = minimap->GetName();
        luaL_error(L, "%s:SetBlipTexture(): Couldn't load the file %s", name ? name : "<unnamed>", fileName);
    }

    return 0;
}

// VERIFY: dfb626e3 manual
// OFFSET: 0x00583F60
static int32_t Script_SetClassBlipTexture(lua_State* L) {
    CGMinimapFrame* minimap = static_cast<CGMinimapFrame*>(FrameScript_GetObjectThis(L, CGMinimapFrame::GetObjectType()));

    if (!lua_isstring(L, 2)) {
        const char* name = minimap->GetName();
        luaL_error(L, "Usage: %s:SetClassBlipTexture(\"file\")", name ? name : "<unnamed>");
    }

    CStatus status;

    if (s_classBlipTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(s_classBlipTexture));
    }

    s_classBlipTexture = TextureCreate(lua_tolstring(L, 2, nullptr), CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 3);

    if (status.m_highestSeverity >= STATUS_ERROR) {
        const char* name = minimap->GetName();
        luaL_error(L, "%s:SetClassBlipTexture(): Couldn't load the file %s", name ? name : "<unnamed>", lua_tolstring(L, 2, nullptr));
    }

    return 0;
}

// STATIC: 0x00ACEBB8
static FrameScript_Method s_ScriptMethods[] = {
    { "SetMaskTexture", &Script_SetMaskTexture },
    { "SetIconTexture", &Script_SetIconTexture },
    { "SetBlipTexture", &Script_SetBlipTexture },
    { "SetClassBlipTexture", &Script_SetClassBlipTexture },
    { "SetPOIArrowTexture", &Script_SetPOIArrowTexture },
    { "SetStaticPOIArrowTexture", &Script_SetStaticPOIArrowTexture },
    { "SetCorpsePOIArrowTexture", &Script_SetCorpsePOIArrowTexture },
    { "SetPlayerTexture", &Script_SetPlayerTexture },
    { "SetPlayerTextureHeight", &Script_SetPlayerTextureHeight },
    { "SetPlayerTextureWidth", &Script_SetPlayerTextureWidth },
    { "GetZoomLevels", &Script_GetZoomLevels },
    { "GetZoom", &Script_GetZoom },
    { "SetZoom", &Script_SetZoom },
    { "PingLocation", &Script_PingLocation },
    { "GetPingPosition", &Script_GetPingPosition },
};

// VERIFY: acea5034 auto
// OFFSET: 0x0057C040
void CGMinimapFrame::RegisterScriptMethods(lua_State* L) {
    CSimpleFrame::RegisterScriptMethods(L);
    FrameScript_Object::FillScriptMethodTable(L, s_ScriptMethods, sizeof(s_ScriptMethods) / sizeof(s_ScriptMethods[0]));
}

// STATIC: 0x00ACEC30
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetNumTrackingTypes", &Script_GetNumTrackingTypes },
    { "GetTrackingInfo", &Script_GetTrackingInfo },
    { "SetTracking", &Script_SetTracking },
    { "GetTrackingTexture", &Script_GetTrackingTexture },
};

// VERIFY: 41ea4a09 auto
// OFFSET: 0x0057C090
void MinimapRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 8113deb2 auto
// OFFSET: 0x0057C0C0
void MinimapUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
