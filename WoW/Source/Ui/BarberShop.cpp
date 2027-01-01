#include "BarberShop.h"
#include "WoW/Source/Game/GameClient/tables.h"
#include "WoW/Common/Types.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/Types.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Common/ComponentCore/Types.h"
#include "WoW/Source/DB/Rec/BarberShopStyleRec.h"
#include "WoW/Source/Object/ObjectClient/VisibleItem_C.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "Engine/Source/Model2/M2Model.h"
#include "WoW/Source/Net/Types.h"
#include "Engine/Source/Tempest/cmath.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/FrameXML/LoadXML.h"

// STATIC: 0x00BD19B8
uint8_t CGBarberShop::m_barberShopEnabled;

// STATIC: 0x00BD19B9
uint8_t CGBarberShop::m_helmHidden;

// STATIC: 0x00ACC784
int32_t CGBarberShop::m_prevView = CGCamera::VIEW_THIRD_PERSON_D;

// STATIC: 0x00ACC788
float CGBarberShop::m_minCameraDistance = 1.0f;

// STATIC: 0x00BD19BA
uint8_t CGBarberShop::m_initialized;

// STATIC: 0x00BD19BB
uint8_t CGBarberShop::m_resetPortrait;

// STATIC: 0x00BD19AC
STYLEREC* CGBarberShop::m_currentHairStyle;

// STATIC: 0x00BD19B0
STYLEREC* CGBarberShop::m_currentFacialStyle;

// STATIC: 0x00BD19B4
STYLEREC* CGBarberShop::m_currentSkinColor;

// STATIC: 0x00BD19C4
TSHashTable<USEABLESTYLE, HASHKEY_NONE> CGBarberShop::m_useableStyles;

// VERIFY: 28b6e499 auto
// OFFSET: 0x0052E480
float CGBarberShop::GetMinCameraDistance() {
    return CGBarberShop::m_minCameraDistance;
}

// VERIFY: 8a411dd0 auto
// OFFSET: 0x0052E490
const BarberShopStyleRec* CGBarberShop::GetCurrentStyle(BARBER_SHOP_STYLE_TYPE type) {
    switch (type) {
        case BARBER_SHOP_HAIR_STYLE:
            return CGBarberShop::m_currentHairStyle->m_rec;
        case BARBER_SHOP_FACIAL_HAIR:
            return CGBarberShop::m_currentFacialStyle->m_rec;
        case BARBER_SHOP_SKIN_COLOR:
            return CGBarberShop::m_currentSkinColor->m_rec;
    }

    return nullptr;
}

// VERIFY: 6b04b74f auto
// OFFSET: 0x0052E4D0
void CGBarberShop::AppearanceApplied() {
    Script_SendUniqueSignal(SCRIPT_EVENT_BARBER_SHOP_APPEARANCE_APPLIED);
    CGBarberShop::m_resetPortrait = 1;
}

// VERIFY: 1f780087 auto
// OFFSET: 0x0052E5B0
int32_t Packet_SMSG_BARBER_SHOP_RESULT(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t result = CGBarberShop::APPLY_RESULT::BARBER_RESULT_NOT_READ;
    msg->Get(result);

    switch (result) {
        case CGBarberShop::APPLY_RESULT::BARBER_SUCCESS:
            FrameScript_SignalEvent(SCRIPT_EVENT_BARBER_SHOP_SUCCESS, nullptr);
            break;
        case CGBarberShop::APPLY_RESULT::BARBER_UI_NOT_ENOUGH_MONEY_1:
        case CGBarberShop::APPLY_RESULT::BARBER_UI_NOT_ENOUGH_MONEY_3:
            CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
            break;
        case CGBarberShop::APPLY_RESULT::BARBER_UI_NOT_SITTING:
            CGGameUI::DisplayError(ERR_NOT_BARBER_SITTING);
            break;
        default:
            break;
    }

    return 1;
}

// VERIFY: 80924c98 manual
// OFFSET: 0x0052F7D0
void CGBarberShop::Reset() {
    if (!CGBarberShop::m_barberShopEnabled) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !player->m_characterComponent) {
        return;
    }

    HASHKEY_NONE key;

    while (player->m_player->hairStyleID != CGBarberShop::m_currentHairStyle->m_rec->m_data) {
        STYLEREC* style = CGBarberShop::m_currentHairStyle;
        USEABLESTYLE* useable = CGBarberShop::m_useableStyles.Ptr(style->m_rec->m_type, key);
        STYLEREC* next = style->Next();

        if (!next) {
            next = useable->m_styles.Head();
        }

        CGBarberShop::m_currentHairStyle = next;
    }

    while (player->m_player->facialHairStyleID != CGBarberShop::m_currentFacialStyle->m_rec->m_data) {
        STYLEREC* style = CGBarberShop::m_currentFacialStyle;
        USEABLESTYLE* useable = CGBarberShop::m_useableStyles.Ptr(style->m_rec->m_type, key);
        STYLEREC* next = style->Next();

        if (!next) {
            next = useable->m_styles.Head();
        }

        CGBarberShop::m_currentFacialStyle = next;
    }

    CGBarberShop::ResetAppearance();
}

// VERIFY: 054a94e9 manual
// OFFSET: 0x0052F9B0
int32_t CGBarberShop::Packet_SMSG_ENABLE_BARBER_SHOP(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return 1;
    }

    CCharacterComponent* component = player->m_characterComponent;

    if (!component) {
        return 1;
    }

    if (!(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_HIDE_HELM)) {
        if (player->CanEquipItemsInThisForm()) {
            component->RemoveItemBySlot(INVSLOT_HEAD);
        }

        CGBarberShop::m_helmHidden = 1;
    }

    component->RemoveItemBySlot(INVSLOT_SHOULDER);
    VisibleItem_C* offhand = const_cast<VisibleItem_C*>(player->GetVisibleItem(INVSLOT_OFFHAND));

    if (offhand->GetDisplayID() && offhand->GetInventoryType() == INVTYPE_SHIELD) {
        const CGUnitVirtualItem* ranged = player->GetVirtualItem(VIRTUAL_MONSTER_SLOT_RANGED, false);

        if ((!ranged || (ranged->m_inventoryType != INVTYPE_RANGEDRIGHT && ranged->m_inventoryType != INVTYPE_THROWN)) && player->m_unit->sheatheState == WEAPONMODE_RANGEDMODE) {
            CM2Model* attached = nullptr;

            for (CM2Model* child = player->m_worldModel->m_attachList; child; child = child->m_attachNext) {
                if (child->m_attachmentId == MODEL_ATTACHMENT_ID::ATTACH_HANDL) {
                    child->m_refCount++;
                    attached = child;
                    attached->DetachFromParent();
                    break;
                }
            }

            CCharacterComponent::RemoveHandItem(attached, INVSLOT_OFFHAND, offhand->GetSheatheType(), offhand->GetInventoryType() == INVTYPE_SHIELD);

            if (attached) {
                attached->AttachToParent(attached, MODEL_ATTACHMENT_ID::ATTACH_HANDL, nullptr, 0);
                attached->Release();
            }
        } else {
            CM2Model* model = player->m_worldModel;
            CCharacterComponent::RemoveHandItem(model, INVSLOT_OFFHAND, offhand->GetSheatheType(), offhand->GetInventoryType() == INVTYPE_SHIELD);
        }
    }

    component->AddItemBySlot(INVSLOT_TABARD, 54559, 0);
    CGBarberShop::m_currentHairStyle = CGBarberShop::GetStyle(BARBER_SHOP_HAIR_STYLE, player->m_unit->raceID, player->m_player->sex, player->m_player->hairStyleID);
    STORM_ASSERT(m_currentHairStyle);
    CGBarberShop::m_currentFacialStyle = CGBarberShop::GetStyle(BARBER_SHOP_FACIAL_HAIR, player->m_unit->raceID, player->m_player->sex, player->m_player->facialHairStyleID);
    STORM_ASSERT(m_currentFacialStyle);
    CGBarberShop::m_currentSkinColor = CGBarberShop::GetStyle(BARBER_SHOP_SKIN_COLOR, player->m_unit->raceID, player->m_player->sex, component->m_data.preferences.m_skinID);
    CGBarberShop::m_barberShopEnabled = 1;
    FrameScript_SignalEvent(SCRIPT_EVENT_BARBER_SHOP_OPEN, nullptr);
    CGBarberShop::m_minCameraDistance = 1.0f;
    M2SequenceInfo info;
    info.m_bounds.b = C3Vector();
    info.m_bounds.t = C3Vector();
    info.m_center = C3Vector();
    info.m_radius = 0.0f;
    CM2Model* model = player->m_worldModel;

    if (model && model->IsLoaded(0, 0)) {
        model->GetSequenceInfo(player->GetCurrentTorsoAnimId(), 0, info);
        CGBarberShop::m_minCameraDistance = info.m_radius;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (camera) {
        CGBarberShop::m_prevView = camera->m_viewIndex;
        float distance;

        if (player->m_unit->raceID == RACE_GNOME) {
            distance = CGBarberShop::m_minCameraDistance * 3.0f;
        } else {
            distance = CGBarberShop::m_minCameraDistance + CGBarberShop::m_minCameraDistance;
        }

        camera->BarberShopSetView(distance, PI, 0.0f);
    }

    return 1;
}

// VERIFY: 09bc12d2 manual
// OFFSET: 0x0052FC80
void CGBarberShop::SetNextBarberShopStyle(BARBER_SHOP_STYLE_TYPE type, bool backward) {
    if (!CGBarberShop::m_barberShopEnabled) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    CCharacterComponent* component = player->m_characterComponent;

    if (!component) {
        return;
    }

    switch (type) {
        case BARBER_SHOP_HAIR_STYLE:
            if (!backward) {
                component->SetNextHairStyle(COMPONENT_CONTEXT_BARBER_SHOP);
            } else {
                component->SetPrevHairStyle(COMPONENT_CONTEXT_BARBER_SHOP);
            }

            CGBarberShop::m_currentHairStyle = CGBarberShop::GetStyle(BARBER_SHOP_HAIR_STYLE, player->m_unit->raceID, player->m_unit->sex, component->m_data.preferences.m_hairStyleId);
            STORM_ASSERT(m_currentHairStyle);
            break;
        case BARBER_SHOP_HAIR_COLOR:
            if (!backward) {
                component->SetNextHairColor(COMPONENT_CONTEXT_BARBER_SHOP);
            } else {
                component->SetPrevHairColor(COMPONENT_CONTEXT_BARBER_SHOP);
            }

            break;
        case BARBER_SHOP_FACIAL_HAIR:
            if (!backward) {
                component->SetNextFacialFeature(COMPONENT_CONTEXT_BARBER_SHOP);
            } else {
                component->SetPrevFacialFeature(COMPONENT_CONTEXT_BARBER_SHOP);
            }

            CGBarberShop::m_currentFacialStyle = CGBarberShop::GetStyle(BARBER_SHOP_FACIAL_HAIR, player->m_unit->raceID, player->m_unit->sex, component->m_data.preferences.m_facialHairId);
            STORM_ASSERT(m_currentFacialStyle);
            break;
        case BARBER_SHOP_SKIN_COLOR:
            if (!backward) {
                component->SetNextSkin(COMPONENT_CONTEXT_BARBER_SHOP);
            } else {
                component->SetPrevSkin(COMPONENT_CONTEXT_BARBER_SHOP);
            }

            CGBarberShop::m_currentSkinColor = CGBarberShop::GetStyle(BARBER_SHOP_SKIN_COLOR, player->m_unit->raceID, player->m_unit->sex, component->m_data.preferences.m_skinID);
            break;
        default:
            break;
    }

    component->m_data.model2->IsDrawable(1, 1);
    component->RenderPrep(1);
}

// VERIFY: 1a363132 auto
// OFFSET: 0x0052FE60
void CGBarberShop::InitializeGame() {
    ClientServices::SetMessageHandler(SMSG_ENABLE_BARBER_SHOP, Packet_SMSG_ENABLE_BARBER_SHOP, nullptr);
    ClientServices::SetMessageHandler(SMSG_BARBER_SHOP_RESULT, Packet_SMSG_BARBER_SHOP_RESULT, nullptr);
    CGBarberShop::m_initialized = 0;
}

// VERIFY: d45ddf6d manual
// OFFSET: 0x0052F760
STYLEREC* CGBarberShop::GetStyle(BARBER_SHOP_STYLE_TYPE type, int32_t race, int32_t sex, int32_t data) {
    HASHKEY_NONE key;
    USEABLESTYLE* useable = CGBarberShop::m_useableStyles.Ptr(type, key);

    if (!useable) {
        return nullptr;
    }

    for (STYLEREC* style = useable->m_styles.Head(); !useable->m_styles.IsEnd(style); style = useable->m_styles.RawNext(style)) {
        const BarberShopStyleRec* rec = style->m_rec;

        if (rec->m_race == race && (rec->m_sex == sex || rec->m_sex == -1) && rec->m_data == data) {
            return style;
        }
    }

    return nullptr;
}

// VERIFY: fdac6219 manual
// OFFSET: 0x0052FE90
void CGBarberShop::EnterWorld() {
    if (CGBarberShop::m_initialized) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    int32_t race = player->m_unit->raceID;
    int32_t sex = player->m_player->sex;

    for (int32_t i = 0; i < g_barberShopStyleDB.GetNumRecords(); i++) {
        BarberShopStyleRec* rec = g_barberShopStyleDB.GetRecordByIndex(i);

        if (!rec || rec->m_race != race || (rec->m_sex != sex && rec->m_sex != -1)) {
            continue;
        }

        HASHKEY_NONE key;
        USEABLESTYLE* useable = CGBarberShop::m_useableStyles.Ptr(rec->m_type, key);

        if (!useable) {
            useable = CGBarberShop::m_useableStyles.New(rec->m_type, key, 0, 0);
        }

        STYLEREC* style = useable->m_styles.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        style->m_rec = rec;
    }

    CGBarberShop::m_currentHairStyle = CGBarberShop::GetStyle(BARBER_SHOP_HAIR_STYLE, player->m_unit->raceID, player->m_player->sex, player->m_player->hairStyleID);
    CGBarberShop::m_currentFacialStyle = CGBarberShop::GetStyle(BARBER_SHOP_FACIAL_HAIR, player->m_unit->raceID, player->m_player->sex, player->m_player->facialHairStyleID);
    CGBarberShop::m_currentSkinColor = CGBarberShop::GetStyle(BARBER_SHOP_SKIN_COLOR, player->m_unit->raceID, player->m_player->sex, player->m_player->skinID);
}

// VERIFY: 066af30d manual
// OFFSET: 0x0052E630
void CGBarberShop::ResetAppearance() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    CCharacterComponent* component = player->m_characterComponent;

    if (!component) {
        return;
    }

    component->SetHairStyle(player->m_player->hairStyleID, nullptr);
    component->SetHairColor(player->m_player->hairColorID, true, nullptr);
    component->SetBeardStyle(player->m_player->facialHairStyleID, true, nullptr);
    component->SetSkinColor(player->m_player->skinID, true, true, nullptr);
    component->m_data.model2->IsDrawable(1, 1);
}

// VERIFY: fb38ad28 manual
// OFFSET: 0x0052E790
bool CGBarberShop::IsCurrentStyle(BARBER_SHOP_STYLE_TYPE type) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    CCharacterComponent* component = player->m_characterComponent;

    if (!component) {
        return true;
    }

    switch (type) {
        case BARBER_SHOP_HAIR_STYLE:
            return player->m_player->hairStyleID == CGBarberShop::m_currentHairStyle->m_rec->m_data;
        case BARBER_SHOP_HAIR_COLOR:
            return player->m_player->hairColorID == component->m_data.preferences.m_hairColorId;
        case BARBER_SHOP_FACIAL_HAIR:
            return player->m_player->facialHairStyleID == CGBarberShop::m_currentFacialStyle->m_rec->m_data;
        case BARBER_SHOP_SKIN_COLOR:
            return player->m_player->skinID == component->m_data.preferences.m_skinID;
        default:
            return false;
    }
}

// VERIFY: 436b6807 manual
// OFFSET: 0x0052E9F0
void CGBarberShop::DisableBarberShop() {
    if (!CGBarberShop::m_barberShopEnabled) {
        return;
    }

    CGBarberShop::m_barberShopEnabled = 0;
    FrameScript_SignalEvent(SCRIPT_EVENT_BARBER_SHOP_CLOSE, nullptr);
    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (camera) {
        camera->SetView(CGBarberShop::m_prevView, CGCamera::VIEW_BLEND_SMOOTH, CGCamera::VIEW_TRANSITION_NONE);
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    player->ChangeStandState(UNIT_STANDING);
    CCharacterComponent* component = player->m_characterComponent;

    if (!component || player->m_unit->unitFieldDisplayid != player->m_unit->unitFieldNativedisplayid) {
        return;
    }

    CGBarberShop::ResetAppearance();

    if (CGBarberShop::m_helmHidden) {
        VisibleItem_C* head = const_cast<VisibleItem_C*>(player->GetVisibleItem(INVSLOT_HEAD));

        if (head && head->GetDisplayID() && player->CanEquipItemsInThisForm()) {
            component->AddItemBySlot(INVSLOT_HEAD, head->GetDisplayID(), 0);
        }

        CGBarberShop::m_helmHidden = 0;
    }

    VisibleItem_C* shoulder = const_cast<VisibleItem_C*>(player->GetVisibleItem(INVSLOT_SHOULDER));

    if (shoulder->GetDisplayID()) {
        component->AddItemBySlot(INVSLOT_SHOULDER, shoulder->GetDisplayID(), 0);
    }

    VisibleItem_C* offhand = const_cast<VisibleItem_C*>(player->GetVisibleItem(INVSLOT_OFFHAND));

    if (offhand->GetDisplayID() && offhand->GetInventoryType() == INVTYPE_SHIELD) {
        player->EquipVisibleItem(offhand, INVSLOT_OFFHAND);
    }

    VisibleItem_C* tabard = const_cast<VisibleItem_C*>(player->GetVisibleItem(INVSLOT_TABARD));

    if (tabard && tabard->GetDisplayID()) {
        player->LoadGuildTextures(tabard->GetDisplayID());
    } else {
        component->RemoveItemBySlot(INVSLOT_TABARD);
    }

    if (CGBarberShop::m_resetPortrait) {
        WOWGUID guid = ClntObjMgrGetActivePlayer();
        CGGameUI::UnitModelUpdate(guid, UI_MODEL_UPDATE_ALL);
        CGBarberShop::m_resetPortrait = 0;
    }
}

// VERIFY: ba4d94bb manual
// OFFSET: 0x0052EBA0
int32_t CGBarberShop::GetTotalCost() {
    if (!CGBarberShop::m_barberShopEnabled) {
        return 0;
    }

    int32_t cost = 0;
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player->m_characterComponent) {
        return 0;
    }

    float base = GetGameTableValue(GAME_TABLE_BARBER_SHOP_COST_BASE, player->m_unit->unitFieldLevel - 1, 0);
    int32_t baseCost = static_cast<int32_t>(base);

    if (!CGBarberShop::IsCurrentStyle(BARBER_SHOP_HAIR_STYLE)) {
        float value = baseCost * CGBarberShop::m_currentHairStyle->m_rec->m_costModifier;
        cost = static_cast<int32_t>(value);
    } else if (!CGBarberShop::IsCurrentStyle(BARBER_SHOP_HAIR_COLOR)) {
        float value = baseCost * 0.5f;
        cost = static_cast<int32_t>(value);
    }

    if (!CGBarberShop::IsCurrentStyle(BARBER_SHOP_FACIAL_HAIR)) {
        float value = baseCost * CGBarberShop::m_currentFacialStyle->m_rec->m_costModifier;
        cost += static_cast<int32_t>(value);
    }

    if (!CGBarberShop::IsCurrentStyle(BARBER_SHOP_SKIN_COLOR)) {
        float value = baseCost * CGBarberShop::m_currentSkinColor->m_rec->m_costModifier;
        cost += static_cast<int32_t>(value);
    }

    return cost;
}

// VERIFY: 1c20fe76 manual
// OFFSET: 0x0052EDA0
void CGBarberShop::ApplyAppearanceChange() {
    if (!CGBarberShop::m_barberShopEnabled) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    CCharacterComponent* component = player->m_characterComponent;

    if (!component) {
        return;
    }

    if (player->m_player->hairColorID == component->m_data.preferences.m_hairColorId && player->m_player->hairStyleID == CGBarberShop::m_currentHairStyle->m_rec->m_data && player->m_player->facialHairStyleID == CGBarberShop::m_currentFacialStyle->m_rec->m_data && (!CGBarberShop::m_currentSkinColor || player->m_player->skinID == CGBarberShop::m_currentSkinColor->m_rec->m_data)) {
        return;
    }

    uint32_t coinage = player->GetCoinage();

    if (static_cast<uint32_t>(CGBarberShop::GetTotalCost()) > coinage) {
        CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_ALTER_APPEARANCE));
    msg.Put(static_cast<uint32_t>(CGBarberShop::m_currentHairStyle->m_rec->m_id));
    msg.Put(static_cast<uint32_t>(component->m_data.preferences.m_hairColorId));
    msg.Put(static_cast<uint32_t>(CGBarberShop::m_currentFacialStyle->m_rec->m_id));

    if (CGBarberShop::m_currentSkinColor) {
        msg.Put(static_cast<uint32_t>(CGBarberShop::m_currentSkinColor->m_rec->m_id));
    } else {
        msg.Put(static_cast<uint32_t>(0));
    }

    msg.Finalize();
    ClientServices::SendPacket(&msg);
}

// VERIFY: 51a462fe auto
// OFFSET: 0x0052F060
void CGBarberShop::ShutdownGame() {
    CGBarberShop::m_initialized = 0;
    CGBarberShop::m_useableStyles.InternalClear(0);
    ClientServices::ClearMessageHandler(SMSG_ENABLE_BARBER_SHOP);
    ClientServices::ClearMessageHandler(SMSG_BARBER_SHOP_RESULT);
}

// VERIFY: a8bfef3b manual
// OFFSET: 0x0052F190
USEABLESTYLE::~USEABLESTYLE() {
    this->m_styles.Clear();
}

// VERIFY: 350bfeb0 auto
// OFFSET: 0x0052E4F0
static int32_t Script_CanAlterSkin(lua_State* L) {
    lua_pushboolean(L, CGBarberShop::HasSkinColorStyle());
    return 1;
}

// VERIFY: edda00c4 manual
// OFFSET: 0x0052E850
static int32_t Script_GetBarberShopStyleInfo(lua_State* L) {
    if (!CGBarberShop::IsEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetBarberShopInfo(type)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index > BARBER_SHOP_SKIN_COLOR) {
        return 0;
    }

    if (index == BARBER_SHOP_SKIN_COLOR && !CGBarberShop::HasSkinColorStyle()) {
        return 0;
    }

    int32_t cost;

    if (index == BARBER_SHOP_HAIR_COLOR) {
        lua_pushnil(L);
        lua_pushnil(L);
        float value = GetGameTableValue(GAME_TABLE_BARBER_SHOP_COST_BASE, ClntObjMgrGetActivePlayerObj()->m_unit->unitFieldLevel - 1, 0) * 0.5f;
        cost = static_cast<int32_t>(value);
    } else {
        const BarberShopStyleRec* style = CGBarberShop::GetCurrentStyle(static_cast<BARBER_SHOP_STYLE_TYPE>(index));
        lua_pushstring(L, style->m_displayName);
        lua_pushstring(L, style->m_description);
        float value = GetGameTableValue(GAME_TABLE_BARBER_SHOP_COST_BASE, ClntObjMgrGetActivePlayerObj()->m_unit->unitFieldLevel - 1, 0) * style->m_costModifier;
        cost = static_cast<int32_t>(value);
    }

    lua_pushinteger(L, cost);

    if (CGBarberShop::IsCurrentStyle(static_cast<BARBER_SHOP_STYLE_TYPE>(index))) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 4;
}

// VERIFY: 1b6918c6 auto
// OFFSET: 0x0052ED60
static int32_t Script_GetBarberShopTotalCost(lua_State* L) {
    lua_pushinteger(L, CGBarberShop::GetTotalCost());
    return 1;
}

// VERIFY: ed3c2281 auto
// OFFSET: 0x0052ED80
static int32_t Script_CancelBarberShop(lua_State* L) {
    CGBarberShop::DisableBarberShop();
    return 0;
}

// VERIFY: 8d6f7910 auto
// OFFSET: 0x0052EEF0
static int32_t Script_ApplyBarberShopStyle(lua_State* L) {
    CGBarberShop::ApplyAppearanceChange();
    return 0;
}

// VERIFY: 600e509f auto
// OFFSET: 0x0052F900
static int32_t Script_BarberShopReset(lua_State* L) {
    CGBarberShop::Reset();
    return 1;
}

// VERIFY: 969003f7 manual
// OFFSET: 0x0052FDD0
static int32_t Script_SetNextBarberShopStyle(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetNextBarberShopStyle(type[, backward])");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index <= BARBER_SHOP_SKIN_COLOR && (index != BARBER_SHOP_SKIN_COLOR || CGBarberShop::HasSkinColorStyle())) {
        bool backward = StringToBOOL(L, 2, 0) != 0;
        CGBarberShop::SetNextBarberShopStyle(static_cast<BARBER_SHOP_STYLE_TYPE>(index), backward);
    }

    return 0;
}

// VERIFY: 270ee40e auto
// OFFSET: 0x0052E9B0
static int32_t Script_GetHairCustomization(lua_State* L) {
    lua_pushstring(L, CGPlayer_C::GetHairCustomizationName());
    return 1;
}

// VERIFY: eceedfeb auto
// OFFSET: 0x0052E9D0
static int32_t Script_GetFacialHairCustomization(lua_State* L) {
    lua_pushstring(L, CGPlayer_C::GetFacialHairCustomizationName());
    return 1;
}

// STATIC: 0x00ACC790
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetBarberShopStyleInfo", &Script_GetBarberShopStyleInfo },
    { "SetNextBarberShopStyle", &Script_SetNextBarberShopStyle },
    { "GetBarberShopTotalCost", &Script_GetBarberShopTotalCost },
    { "ApplyBarberShopStyle", &Script_ApplyBarberShopStyle },
    { "CancelBarberShop", &Script_CancelBarberShop },
    { "GetHairCustomization", &Script_GetHairCustomization },
    { "GetFacialHairCustomization", &Script_GetFacialHairCustomization },
    { "BarberShopReset", &Script_BarberShopReset },
    { "CanAlterSkin", &Script_CanAlterSkin },
};

// VERIFY: 5397546f auto
// OFFSET: 0x0052E520
void CGBarberShop::RegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 86a5e76c auto
// OFFSET: 0x0052E550
void CGBarberShop::UnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
