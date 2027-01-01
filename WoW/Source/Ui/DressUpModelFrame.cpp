#include "DressUpModelFrame.h"
#include "WoW/Common/Types.h"
#include <new>
#include <typeinfo>
#include "Engine/Source/Frame/CScriptObject.h"
#include "Engine/Source/Frame/CScriptRegion.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/Model2/M2Model.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "Engine/Source/Frame/CSimpleModel.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/CreatureStats_C.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/VisibleItem_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Game/GameClient/CDrawBowString.h"
#include "WoW/Source/Ui/GameUI.h"
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "WoW/Source/UIUtil/Tooltip.h"

// STATIC: 0x00ACF54C
const char* CGDressUpModelFrame::s_objectTypeName = "DressUpModel";

// STATIC: 0x00ACF568
int32_t CGDressUpModelFrame::s_metatable = LUA_NOREF;

// STATIC: 0x00C0E4F4
int32_t CGDressUpModelFrame::s_objectType;

// STATIC: 0x00C0E500
CDataAllocator CGDressUpModelFrame::s_dressUpModelHeap(sizeof(CGDressUpModelFrame), 5);

// INLINED
void CGDressUpModelFrame::operator delete(void* ptr) {
    if (ptr) {
        CGDressUpModelFrame::s_dressUpModelHeap.PutData(ptr, nullptr, 0);
    }
}

// INLINED
int32_t CGDressUpModelFrame::GetObjectType() {
    if (!CGDressUpModelFrame::s_objectType) {
        CGDressUpModelFrame::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CGDressUpModelFrame::s_objectType;
}

// VERIFY: 3888121b auto
// OFFSET: 0x00514300
CSimpleFrame* CGDressUpModelFrame::Create(CSimpleFrame* parent) {
    STORM_ASSERT_FATAL(sizeof(CGDressUpModelFrame) <= CGDressUpModelFrame::s_dressUpModelHeap.m_bytesPerData); // 3.0: "bytes <= s_dressUpModelHeap.BytesPerData()"

    void* data = CGDressUpModelFrame::s_dressUpModelHeap.GetData(0, typeid(CGDressUpModelFrame).raw_name(), SLOG_OBJECT);
    return data ? new (data) CGDressUpModelFrame(parent) : nullptr;
}

// VERIFY: 62525612 auto
// OFFSET: 0x00597B50
CGDressUpModelFrame::CGDressUpModelFrame(CSimpleFrame* parent) : CGCharacterModelBase(parent) {
    this->m_component = nullptr;
}

// VERIFY: cc335fc2 auto
// OFFSET: 0x00597B80
const char* CGDressUpModelFrame::GetObjectTypeName() {
    return CGDressUpModelFrame::s_objectTypeName;
}

// VERIFY: 44b27d0d auto
// OFFSET: 0x00597B90
int32_t CGDressUpModelFrame::GetScriptMetaTable() {
    return CGDressUpModelFrame::s_metatable;
}

// VERIFY: 76453306 manual
// OFFSET: [0x00597D10, 0x00597DB0]
CGDressUpModelFrame::~CGDressUpModelFrame() {
    if (this->m_component) {
        CCharacterComponent::FreeComponent(this->m_component);
        this->m_component = nullptr;
    }
}

// OFFSET: 0x00597D20
bool CGDressUpModelFrame::IsA(int32_t type) {
    return type == CGDressUpModelFrame::s_objectType || type == CGCharacterModelBase::s_objectType || CSimpleModel::IsA(type);
}

// OFFSET: 0x00597D70
bool CGDressUpModelFrame::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CGDressUpModelFrame::s_objectTypeName, STORM_MAX_STR) || CGCharacterModelBase::IsA(typeName);
}

// VERIFY: 79d529ac manual
// OFFSET: 0x00597F40
void CGDressUpModelFrame::UpdateModel() {
    CGCharacterModelBase::UpdateModel();

    if (!this->m_component) {
        return;
    }

    uint32_t ready = this->m_component->RenderPrep(0) & 1;
    CM2Model* model = this->m_component->m_data.model2;

    if (model->m_attachParent) {
        model->m_runtimeFlags = (model->m_runtimeFlags & ~M2_FLAGS::M2_ATTACHED_DRAW_ENABLED) | (ready << M2_BITS::M2_BIT_ATTACHED_DRAW_ENABLED);
        model->m_runtimeFlags = (model->m_runtimeFlags & ~M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED) | (ready << M2_BITS::M2_BIT_ATTACHED_PARTICLES_ENABLED);
    } else {
        model->m_runtimeFlags = (model->m_runtimeFlags & ~M2_FLAGS::M2_DRAW_ENABLED) | (ready << M2_BITS::M2_BIT_DRAW_ENABLED);
        model->m_runtimeFlags = (model->m_runtimeFlags & ~M2_FLAGS::M2_PARTICLES_ENABLED) | (ready << M2_BITS::M2_BIT_PARTICLES_ENABLED);
    }
}

// STATIC: 0x00C0E4F8
static int32_t s_mainHandItemId;

// STATIC: 0x00C0E4FC
static int32_t s_offHandItemId;

// STATIC: 0x00ACF548
static int32_t s_nextHand = INVSLOT_MAINHAND;

// VERIFY: 67467efb auto
// OFFSET: 0x00597BA0
void CGDressUpModelFrame::Undress() {
    if (!this->m_model) {
        return;
    }

    if (this->m_component) {
        for (uint32_t i = 0; i < 12; i++) {
            this->m_component->RemoveItem(static_cast<ITEM_SLOT>(i));
        }
    }

    if (this->m_mainHand.m_classID) {
        CCharacterComponent::RemoveHandItem(this->m_model, INVSLOT_MAINHAND, static_cast<SHEATHE_TYPE>(this->m_mainHand.m_sheatheType), this->m_mainHand.m_inventoryType == INVTYPE_SHIELD);
        this->m_mainHand.m_classID = 0;
        this->m_mainHand.m_inventoryType = INVTYPE_NON_EQUIP;
    }

    if (this->m_offHand.m_classID) {
        CCharacterComponent::RemoveHandItem(this->m_model, INVSLOT_OFFHAND, static_cast<SHEATHE_TYPE>(this->m_offHand.m_sheatheType), this->m_offHand.m_inventoryType == INVTYPE_SHIELD);
        this->m_offHand.m_classID = 0;
        this->m_offHand.m_inventoryType = INVTYPE_NON_EQUIP;
    }
}

// VERIFY: d67e4d73 auto
// OFFSET: 0x00597C50
static bool HandItemsCompatible(uint32_t mainHandType, uint32_t offHandType, bool dualWield) {
    if (mainHandType != INVTYPE_WEAPON && mainHandType != INVTYPE_WEAPONMAINHAND) {
        return mainHandType == INVTYPE_2HWEAPON && offHandType != INVTYPE_RANGED && CGItem_C::CanGoInSlot(s_mainHandItemId, INVSLOT_OFFHAND, 0);
    }

    if (offHandType == INVTYPE_SHIELD || offHandType == INVTYPE_HOLDABLE) {
        return true;
    }

    if (offHandType != INVTYPE_WEAPON && offHandType != INVTYPE_WEAPONOFFHAND) {
        return (offHandType == INVTYPE_WEAPONMAINHAND || offHandType == INVTYPE_2HWEAPON) && CGItem_C::CanGoInSlot(s_offHandItemId, INVSLOT_OFFHAND, 0);
    }

    return dualWield;
}

// VERIFY: 1bee737b auto
// OFFSET: 0x00597E10
CM2Model* CGDressUpModelFrame::GetDuplicateUnitCharacterModel(CGUnit_C* unit) {
    if (!unit) {
        return nullptr;
    }

    CreatureDisplayInfoRec* display = g_creatureDisplayInfoDB.GetRecord(unit->m_unit->unitFieldNativedisplayid);

    if (!display) {
        return nullptr;
    }

    CreatureModelDataRec* modelData = g_creatureModelDataDB.GetRecord(display->m_modelID);

    if (!modelData) {
        return nullptr;
    }

    const char* modelName = modelData->m_ModelName;

    if (!modelName || !*modelName) {
        return nullptr;
    }

    return this->GetScene()->CreateModel(modelName, 0);
}

// VERIFY: d215162c manual
// OFFSET: 0x00597FC0
void CGDressUpModelFrame::TryOn(int32_t itemId, const uint32_t* enchants, int32_t hand) {
    ItemVisualsRec* visuals = nullptr;
    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, nullptr, nullptr, false);

    if (stats) {
        ItemDisplayInfoRec display;

        if (g_itemDisplayInfoDB.GetRecord(stats->m_displayId, &display)) {
            visuals = g_itemVisualsDB.GetRecord(display.m_itemVisual);
        }
    }

    int32_t visual = 0;

    if (enchants && !visuals) {
        for (uint32_t i = 0; i < 12; i++) {
            SpellItemEnchantmentRec* enchant = g_spellItemEnchantmentDB.GetRecord(enchants[i]);

            if (enchant && enchant->m_itemVisual) {
                visual = enchant->m_itemVisual;
                break;
            }
        }
    }

    this->TryOnWithVisual(itemId, visual, hand);
}

// VERIFY: 67beb92f auto
// OFFSET: 0x005980B0
static void DressUpItemCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        static_cast<CGDressUpModelFrame*>(param)->TryOn(id, nullptr, -1);
    }
}

// VERIFY: a2d24597 manual
// OFFSET: 0x005980D0
void CGDressUpModelFrame::TryOnWithVisual(int32_t itemId, int32_t visual, int32_t suggestedWeaponSlot) {
    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(itemId, none, DressUpItemCallback, this, false);

    if (!stats || !stats->m_displayId || !this->m_model) {
        return;
    }

    if (visual < 0) {
        visual = 0;
    }

    if ((stats->m_inventoryType == INVTYPE_NON_EQUIP)) {
        for (uint32_t i = 0; i < NUM_ITEM_SPELLS; i++) {
            if (!stats->m_spellId[i]) {
                continue;
            }

            SpellRec spell;

            if (!g_spellDB.GetRecord(stats->m_spellId[i], &spell)) {
                continue;
            }

            SpellRec learned;

            if (spell.m_effect[0] != SPELL_EFFECT_LEARN_SPELL) {
                continue;
            }

            int32_t learnedId = spell.m_effectTriggerSpell[0];

            if (!learnedId) {
                for (uint32_t j = 0; j < NUM_ITEM_SPELLS; j++) {
                    if (stats->m_spellTrigger[j] == ITEM_SPELL_TRIGGER::ITEM_SPELL_TRIGGER_LEARN_SPELL) {
                        learnedId = stats->m_spellId[j];
                        break;
                    }
                }
            }

            if (g_spellDB.GetRecord(learnedId, &learned) && learned.m_effect[0] == SPELL_EFFECT_CREATE_ITEM) {
                this->TryOn(learned.m_effectItemType[0], nullptr, -1);
                return;
            }
        }
    }

    ITEM_SLOT slot;

    switch (stats->m_inventoryType) {
        case INVTYPE_HEAD:
            slot = ITEMSLOT_HEAD;
            break;

        case INVTYPE_NECK:
        case INVTYPE_FINGER:
        case INVTYPE_TRINKET:
        case INVTYPE_RELIC:
            return;

        case INVTYPE_SHOULDERS:
            slot = ITEMSLOT_SHOULDER;
            break;

        case INVTYPE_BODY:
            slot = ITEMSLOT_SHIRT;
            break;

        case INVTYPE_CHEST:
        case INVTYPE_ROBE:
            slot = ITEMSLOT_CHEST;
            break;

        case INVTYPE_WAIST:
            slot = ITEMSLOT_BELT;
            break;

        case INVTYPE_LEGS:
            slot = ITEMSLOT_PANTS;
            break;

        case INVTYPE_FEET:
            slot = ITEMSLOT_BOOTS;
            break;

        case INVTYPE_WRISTS:
            slot = ITEMSLOT_BRACERS;
            break;

        case INVTYPE_HANDS:
            slot = ITEMSLOT_GLOVES;
            break;

        case INVTYPE_CLOAK:
            slot = ITEMSLOT_CAPE;
            break;

        case INVTYPE_TABARD: {
            if (!this->m_component) {
                return;
            }

            this->m_component->RemoveItem(ITEMSLOT_TABARD);
            this->m_component->AddItem(ITEMSLOT_TABARD, stats->m_displayId, visual);
            ItemDisplayInfoRec display;

            if (g_itemDisplayInfoDB.GetRecord(stats->m_displayId, &display) && (display.m_flags & ItemDisplayInfoRec::DISPLAY_FLAGS::GUILD_TABARD)) {
                CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(this->m_unitGuid, TYPE_PLAYER, __FILE__, __LINE__));

                if (player) {
                    int32_t emblemStyle;
                    int32_t emblemColor;
                    int32_t borderStyle;
                    int32_t borderColor;
                    int32_t background;

                    if (GuildGetGuildTabard(player->m_obj->m_guid, player->m_player->playerGuildid, nullptr, nullptr, emblemStyle, emblemColor, borderStyle, borderColor, background)) {
                        this->m_component->ApplyGuildColor(emblemStyle, emblemColor, borderStyle, borderColor, background);
                    }
                }
            }

            return;
        }

        case INVTYPE_WEAPON:
        case INVTYPE_SHIELD:
        case INVTYPE_RANGED:
        case INVTYPE_2HWEAPON:
        case INVTYPE_WEAPONMAINHAND:
        case INVTYPE_WEAPONOFFHAND:
        case INVTYPE_HOLDABLE:
        case INVTYPE_THROWN:
        case INVTYPE_RANGEDRIGHT: {
            CGPlayer_C* player = nullptr;

            if (this->m_unitGuid == ClntObjMgrGetActivePlayer()) {
                player = ClntObjMgrGetActivePlayerObj();
            }

            CGUnitVirtualItem* handItem;

#if defined(WOWDECOMP_ASSERTIONS)
            if (suggestedWeaponSlot != -1) {
                STORM_ASSERT(suggestedWeaponSlot == INVSLOT_MAINHAND || suggestedWeaponSlot == INVSLOT_OFFHAND);
            }
#endif

            if (suggestedWeaponSlot == -1) {
                switch (stats->m_inventoryType) {
                    case INVTYPE_WEAPON: {
                        uint8_t mainType = this->m_mainHand.m_inventoryType;

                        if (!this->m_mainHand.m_classID || (mainType != INVTYPE_WEAPON && mainType != INVTYPE_WEAPONMAINHAND && mainType != INVTYPE_2HWEAPON) || !player || !CGPlayer_C::CanDualWield()) {
                            suggestedWeaponSlot = INVSLOT_MAINHAND;
                            break;
                        }

                        suggestedWeaponSlot = s_nextHand;
                        s_nextHand = (s_nextHand == INVSLOT_MAINHAND) + INVSLOT_MAINHAND;
                        break;
                    }

                    case INVTYPE_2HWEAPON:
                    case INVTYPE_WEAPONMAINHAND: {
                        if (!CGItem_C::CanGoInSlot(itemId, INVSLOT_OFFHAND, 0)) {
                            suggestedWeaponSlot = INVSLOT_MAINHAND;
                            s_nextHand = INVSLOT_MAINHAND;
                            break;
                        }

                        suggestedWeaponSlot = s_nextHand;
                        s_nextHand = (s_nextHand == INVSLOT_MAINHAND) + INVSLOT_MAINHAND;
                        break;
                    }

                    case INVTYPE_THROWN:
                    case INVTYPE_RANGEDRIGHT: {
                        suggestedWeaponSlot = INVSLOT_MAINHAND;
                        s_nextHand = INVSLOT_MAINHAND;
                        break;
                    }

                    case INVTYPE_SHIELD:
                    case INVTYPE_RANGED:
                    case INVTYPE_WEAPONOFFHAND:
                    case INVTYPE_HOLDABLE: {
                        suggestedWeaponSlot = INVSLOT_OFFHAND;
                        s_nextHand = INVSLOT_MAINHAND;
                        break;
                    }

                    default:
                        STORM_ASSERT(!"Unhandled holdable type!");
                        return;
                }
            }

            if (suggestedWeaponSlot == INVSLOT_MAINHAND) {
                s_mainHandItemId = itemId;

                if (this->m_offHand.m_classID && !HandItemsCompatible(stats->m_inventoryType, this->m_offHand.m_inventoryType, player && CGPlayer_C::CanDualWield())) {
                    CCharacterComponent::RemoveHandItem(this->m_model, INVSLOT_OFFHAND, static_cast<SHEATHE_TYPE>(this->m_offHand.m_sheatheType), this->m_offHand.m_inventoryType == INVTYPE_SHIELD);
                    s_offHandItemId = 0;
                }

                handItem = &this->m_mainHand;
            } else {
                s_offHandItemId = itemId;

                if (this->m_mainHand.m_classID && !HandItemsCompatible(this->m_mainHand.m_inventoryType, stats->m_inventoryType, player && CGPlayer_C::CanDualWield())) {
                    CCharacterComponent::RemoveHandItem(this->m_model, INVSLOT_MAINHAND, static_cast<SHEATHE_TYPE>(this->m_mainHand.m_sheatheType), this->m_mainHand.m_inventoryType == INVTYPE_SHIELD);
                    s_mainHandItemId = 0;
                }

                handItem = &this->m_offHand;
            }

            if (handItem->m_classID) {
                CCharacterComponent::RemoveHandItem(this->m_model, static_cast<INVENTORY_SLOTS>(suggestedWeaponSlot), static_cast<SHEATHE_TYPE>(handItem->m_sheatheType), handItem->m_inventoryType == INVTYPE_SHIELD);
            }

            handItem->m_classID = static_cast<uint8_t>(stats->m_class);
            handItem->m_subclassID = static_cast<uint8_t>(stats->m_subClass);
            handItem->m_inventoryType = static_cast<uint8_t>(stats->m_inventoryType);
            handItem->m_sheatheType = static_cast<uint8_t>(stats->m_sheatheType);
            ItemDisplayInfoRec display;

            if (g_itemDisplayInfoDB.GetRecord(stats->m_displayId, &display)) {
                CCharacterComponent::AddHandItem(this->m_model, &display, static_cast<INVENTORY_SLOTS>(suggestedWeaponSlot), static_cast<SHEATHE_TYPE>(stats->m_sheatheType), false, stats->m_inventoryType == INVTYPE_SHIELD, stats->m_inventoryType == INVTYPE_RANGEDRIGHT, visual);
            }

            return;
        }

        default:
            CGGameUI::DisplayError(ERR_NOT_EQUIPPABLE);
            return;
    }

    if (this->m_component) {
        this->m_component->RemoveItem(slot);
        this->m_component->AddItem(slot, stats->m_displayId, visual);
    }
}

// VERIFY: e534bcd9 auto
// OFFSET: 0x00598800
void CGDressUpModelFrame::TryOnItem(CGItem_C* item, int32_t hand) {
    if (item) {
        int32_t itemId = item->m_obj->m_entryID;
        this->TryOnWithVisual(itemId, item->GetItemEnchantmentVisualID(), hand);
    }
}

// VERIFY: 8eaa7ea4 auto
// OFFSET: 0x005989E0
void CGDressUpModelFrame::SetModel(CM2Model* model) {
    CSimpleModel::SetModel(model);

    if (this->m_component) {
        CCharacterComponent::FreeComponent(this->m_component);
        this->m_component = nullptr;
    }

    if (!model) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(this->m_unitGuid, TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        this->m_component = CCharacterComponent::AllocComponent();
        model->m_refCount++;
        ComponentData data;
        data.preferences.m_raceID = player->m_unit->raceID;
        data.preferences.m_sexID = player->m_player->sex;
        data.preferences.m_classId = player->m_unit->classId;
        data.preferences.m_skinID = player->m_player->skinID;
        data.preferences.m_faceId = player->m_player->faceID;
        data.preferences.m_hairStyleId = player->m_player->hairStyleID;
        data.preferences.m_hairColorId = player->m_player->hairColorID;
        data.preferences.m_facialHairId = player->m_player->facialHairStyleID;
        data.model2 = model;
        data.flags ^= (data.flags ^ (static_cast<uint32_t>(player->IsActivePlayer()) << ComponentData::DATA_BITS::HIGH_RESOLUTION_BIT_INDEX)) & ComponentData::DATA_FLAGS::HIGH_RESOLUTION;
        CCharacterComponent::ValidateComponentData(&data, COMPONENT_CONTEXT_2);
        this->m_component->Init(&data, nullptr);
        s_mainHandItemId = 0;
        s_offHandItemId = 0;
        s_nextHand = INVSLOT_MAINHAND;

        if (player->GetBag()) {
            for (uint32_t slot = 0; slot <= EQUIPPED_LAST; slot++) {
                const VisibleItem_C* item;
                int32_t hand;

                if (slot == INVSLOT_MAINHAND) {
                    item = player->GetVisibleItem(15);

                    if (!item) {
                        continue;
                    }

                    hand = 15;
                } else if (slot == INVSLOT_OFFHAND) {
                    item = player->GetVisibleItem(16);

                    if (!item) {
                        continue;
                    }

                    hand = 16;
                } else {
                    if (slot == INVSLOT_HEAD ? (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_HIDE_HELM) != 0 : slot == INVSLOT_BACK ? (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_HIDE_CLOAK) != 0 : slot == INVSLOT_RANGED) {
                        continue;
                    }

                    item = player->GetVisibleItem(slot);

                    if (!item) {
                        continue;
                    }

                    hand = -1;
                }

                int32_t itemId = std::abs(item->m_itemId);
                this->TryOnWithVisual(itemId, const_cast<VisibleItem_C*>(item)->GetItemEnchantmentVisualID(), hand);
            }
        }

        const CGUnitVirtualItem* mainHand = player->GetVirtualItem(VIRTUAL_MONSTER_SLOT_MAINHAND, true);

        if (mainHand) {
            this->m_mainHand = *mainHand;
        } else {
            memset(&this->m_mainHand, 0, sizeof(this->m_mainHand));
        }

        const CGUnitVirtualItem* offHand = player->GetVirtualItem(VIRTUAL_MONSTER_SLOT_OFFHAND, true);

        if (offHand) {
            this->m_offHand = *offHand;
        } else {
            memset(&this->m_offHand, 0, sizeof(this->m_offHand));
        }

        this->m_isNativeDisplay = player->m_unit->unitFieldNativedisplayid == player->m_unit->unitFieldDisplayid;
        return;
    }

    if (!this->m_creatureStats) {
        return;
    }

    CreatureDisplayInfoRec* display = g_creatureDisplayInfoDB.GetRecord(this->m_creatureStats->m_displayId[0]);

    if (!display) {
        return;
    }

    CreatureDisplayInfoExtraRec* extra = g_creatureDisplayInfoExtraDB.GetRecord(display->m_extendedDisplayInfoID);

    if (!extra) {
        return;
    }

    const char* bakeName = extra->m_BakeName;

    if (!bakeName || !*bakeName) {
        return;
    }

    this->m_component = CCharacterComponent::AllocComponent();
    ComponentData data;
    data.preferences.m_sexID = extra->m_DisplaySexID;
    data.preferences.m_faceId = extra->m_FaceID;
    data.preferences.m_hairColorId = extra->m_HairColorID;
    data.preferences.m_raceID = extra->m_DisplayRaceID;
    data.flags |= ComponentData::DATA_FLAGS::NPC_SKIN;
    data.preferences.m_skinID = extra->m_SkinID;
    data.preferences.m_classId = CLASS_WARRIOR;
    data.preferences.m_hairStyleId = extra->m_HairStyleID;
    data.preferences.m_facialHairId = extra->m_FacialHairID;
    data.model2 = model;
    SStrPrintf(data.npcSkinTexture, sizeof(data.npcSkinTexture), "%s%s", "Textures\\BakedNpcTextures\\", bakeName);
    STORM_ASSERT(data.model2);
    data.model2->m_refCount++;
    this->m_component->Init(&data, nullptr);

    for (uint32_t i = 0; i < NUM_CREATURE_DISPLAY_EXTRA_ITEMS; i++) {
        if (extra->m_NPCItemDisplay[i]) {
            this->m_component->AddItem(static_cast<ITEM_SLOT>(i), extra->m_NPCItemDisplay[i], 0);
        }
    }
}

// VERIFY: d9ce6dd3 auto
// OFFSET: 0x00597CE0
void CGDressUpModelFrame::DestroyScriptMetaTable() {
    luaL_unref(FrameScript_GetContext(), LUA_REGISTRYINDEX, CGDressUpModelFrame::s_metatable);
    CGDressUpModelFrame::s_metatable = LUA_NOREF;
}

// VERIFY: 067c0bb2 auto
// OFFSET: 0x00597F20
void CGDressUpModelFrame::CreateScriptMetaTable() {
    CGDressUpModelFrame::s_metatable = FrameScript_Object::CreateScriptMetaTable(FrameScript_GetContext(), &CGDressUpModelFrame::RegisterScriptMethods);
}

// VERIFY: 4167113a manual
// OFFSET: 0x00597E90
static int32_t Script_Undress(lua_State* L) {
    CGDressUpModelFrame* frame = static_cast<CGDressUpModelFrame*>(FrameScript_GetObjectThis(L, CGDressUpModelFrame::GetObjectType()));
    frame->Undress();
    return 0;
}

// VERIFY: de21a638 manual
// OFFSET: 0x00597ED0
static int32_t Script_Dress(lua_State* L) {
    CGDressUpModelFrame* frame = static_cast<CGDressUpModelFrame*>(FrameScript_GetObjectThis(L, CGDressUpModelFrame::GetObjectType()));
    frame->RefreshUnit(frame->m_unitGuid);
    return 0;
}

// VERIFY: 9c209306 auto
// OFFSET: 0x00598830
static int32_t Script_TryOn(lua_State* L) {
    CGDressUpModelFrame* frame = static_cast<CGDressUpModelFrame*>(FrameScript_GetObjectThis(L, CGDressUpModelFrame::GetObjectType()));

    if (lua_isnumber(L, 2)) {
        frame->TryOn(static_cast<int32_t>(lua_tonumber(L, 2)), nullptr, -1);
        return 0;
    }

    if (lua_isstring(L, 2)) {
        const char* link = lua_tolstring(L, 2, nullptr);

        if (SStrStr(link, "item:")) {
            ItemLinkInfo info;
            info.Clear();
            info.GetItemIdFromLink(link);
            frame->TryOn(info.m_itemId, info.m_enchants, -1);
            return 0;
        }

        if (SStrStr(link, "enchant:")) {
            const char* enchant = SStrStr(link, "enchant:");

            if (enchant) {
                int32_t spellId = SStrToInt(enchant + 8);

                if (spellId > 0) {
                    SpellRec spell;

                    if (g_spellDB.GetRecord(spellId, &spell) && (spell.m_attributes & SPELL_ATTR0::SPELL_ATTR0_IS_TRADESKILL) && spell.m_effectItemType[0]) {
                        frame->TryOn(spell.m_effectItemType[0], nullptr, -1);
                        return 0;
                    }
                }
            }
        } else {
            CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
            CGItem_C* item = player->m_bag.FindItemByFullName(lua_tolstring(L, 2, nullptr), BAG_SEARCH_NONE);

            if (item) {
                frame->TryOnItem(item, -1);
                return 0;
            }
        }
    }

    CGGameUI::DisplayError(ERR_NOT_EQUIPPABLE);
    return 0;
}

// STATIC: 0x00ACF550
static FrameScript_Method s_ScriptMethods[] = {
    { "Undress", &Script_Undress },
    { "Dress", &Script_Dress },
    { "TryOn", &Script_TryOn },
};

// VERIFY: 9ed91f35 auto
// OFFSET: 0x00597CC0
void CGDressUpModelFrame::RegisterScriptMethods(lua_State* L) {
    CGCharacterModelBase::RegisterScriptMethods(L);
    FrameScript_Object::FillScriptMethodTable(L, s_ScriptMethods, sizeof(s_ScriptMethods) / sizeof(s_ScriptMethods[0]));
}
