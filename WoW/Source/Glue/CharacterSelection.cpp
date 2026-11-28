#include "CharacterSelection.h"
#include "WoW/Source/Glue/Types.h"
#include "WoW/Common/Types.h"
#include <cstring>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Event/Event.h"
#include "Engine/Source/FFX/FFX.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Frame/CSimpleModel.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/CreatureDisplayInfoRec.h"
#include "WoW/Source/DB/Rec/CreatureFamilyRec.h"
#include "WoW/Source/DB/Rec/CreatureModelDataRec.h"
#include "WoW/Source/DB/Rec/ItemDisplayInfoRec.h"
#include "WoW/Source/DB/Rec/SpellVisualEffectNameRec.h"
#include "WoW/Source/DB/Rec/SpellVisualKitRec.h"
#include "WoW/Source/Game/GameClient/CDrawBowString.h"
#include "WoW/Source/Glue/CGlueLoading.h"
#include "WoW/Source/Glue/CGlueMgr.h"
#include "WoW/Source/Glue/CSimpleModelFFX.h"
#include "WoW/Source/Glue/CharacterSelectionDisplay.h"
#include "WoW/Source/Glue/ComponentData.h"
#include "WoW/Source/Glue/RealmList.h"
#include "WoW/Source/LoadingScreen.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Ui/AddOns.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cstdint>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Frame/CScriptObject.h"
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "WoW/Source/DB/Rec/ChrRacesRec.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "Engine/Source/Tempest/CMath.h"

// STATIC: 0x009F3CD0
const int32_t g_scriptSexIndex[3] = { GENDER_MALE, GENDER_FEMALE, GENDER_NONE };

// STATIC: 0x00AC441C
static float s_characterGlow = 0.4f;

// STATIC: 0x00AC4420
static float s_ghostGlow = 0.15f;

// STATIC: 0x00AC436C
int32_t CCharacterSelection::s_selectionIndex = -1;

// STATIC: 0x00B6B1FC
CSimpleModelFFX* CCharacterSelection::m_modelFrame;

// STATIC: 0x00B6B200
int32_t CCharacterSelection::s_characterCount;

// STATIC: 0x00B6B204
float CCharacterSelection::s_charFacing;

// STATIC: 0x00B6B208
uint32_t CCharacterSelection::s_raceRestrictions[NUM_RACE_RESTRICTIONS];

// STATIC: 0x00B6B238
TSGrowableArray<CharacterSelectionDisplay> CCharacterSelection::s_characterList;

// VERIFY: ef583a6e manual
// OFFSET: 0x005EEB70
void CCharacterSelection::Initialize() {
}

// VERIFY: cead22db auto
// OFFSET: 0x004E38F0
void CCharacterSelection::Shutdown() {
    LoadingScreenMiniDisable();

    if (CCharacterComponent::m_activePlayerComponent) {
        CCharacterComponent::FreeComponent(CCharacterComponent::m_activePlayerComponent);
        CCharacterComponent::m_activePlayerComponent = nullptr;
    }

    for (uint32_t i = 0; i < CCharacterSelection::s_characterList.Count(); i++) {
        if (!CCharacterSelection::s_characterList[i].m_component) {
            continue;
        }

        CM2Model* model = CCharacterSelection::s_characterList[i].m_component->m_data.model2;

        if (!model || i != static_cast<uint32_t>(CGlueMgr::s_displayedCharacterIndex)) {
            continue;
        }

        if (CCharacterSelection::s_characterList[i].m_characterInfo.classID == CLASS_HUNTER) {
            CCharacterComponent::RemoveHandItem(model, INVSLOT_RANGED, SHEATHE_NONE, false);
            CCharacterSelection::s_characterList[i].m_component->RemoveItem(ITEMSLOT_11);
        }

        CCharacterComponent::RemoveVisuals(model);
        model->AttachToSceneRecursive(World::s_m2Scene);
        CCharacterComponent::m_activePlayerComponent = CCharacterSelection::s_characterList[i].m_component;
        CGPlayer_C::s_displayId = GetDisplayIdFromRaceAndGender(CCharacterSelection::s_characterList[i].m_characterInfo.raceID, CCharacterSelection::s_characterList[i].m_characterInfo.sexID);
        CCharacterSelection::s_characterList[i].m_component = nullptr;
    }

    CCharacterSelection::s_characterList.Clear();
    CharacterSelectionDisplay::SetSelectedCharacterInfo(nullptr);
}

// VERIFY: d8b19604 auto
// OFFSET: 0x004E2C30
void CGlueMgr::ProcessAttachment(CM2Model* model, int32_t effectID, uint32_t attachID) {
    if (!model->HasAttachment(attachID)) {
        return;
    }

    SpellVisualEffectNameRec* effectRec = g_spellVisualEffectNameDB.GetRecord(effectID);

    if (!effectRec) {
        return;
    }

    CM2Model* effect = CCharacterSelection::m_modelFrame->GetScene()->CreateModel(effectRec->m_fileName, 0);

    if (!effect) {
        return;
    }

    C44Matrix matrix;
    matrix.Scale(effectRec->m_scale);
    effect->SetWorldTransform(matrix);
    effect->AttachToParent(model, attachID, nullptr, 0);
    effect->Release();
}

// VERIFY: 01cf543c manual
// OFFSET: 0x004E2CE0
void CGlueMgr::AttachCharacterSelectVisuals(CM2Model* model) {
    SpellVisualKitRec* kitRec = g_spellVisualKitDB.GetRecord(SPELL_VISUAL_KIT_ID_GHOST);

    if (!kitRec) {
        return;
    }

    CGlueMgr::ProcessAttachment(model, kitRec->m_headEffect, MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_HEAD);
    CGlueMgr::ProcessAttachment(model, kitRec->m_chestEffect, MODEL_ATTACHMENT_ID::ATTACH_TORSOSPELL);
    CGlueMgr::ProcessAttachment(model, kitRec->m_baseEffect, MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_BASE);
    CGlueMgr::ProcessAttachment(model, kitRec->m_leftHandEffect, MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPELLLEFTHAND);
    CGlueMgr::ProcessAttachment(model, kitRec->m_rightHandEffect, MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPELLRIGHTHAND);
    CGlueMgr::ProcessAttachment(model, kitRec->m_breathEffect, MODEL_ATTACHMENT_ID::ATTACH_BREATH);
    CGlueMgr::ProcessAttachment(model, kitRec->m_specialEffect[0], MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPECIAL1);
    CGlueMgr::ProcessAttachment(model, kitRec->m_specialEffect[1], MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPECIAL2);
    CGlueMgr::ProcessAttachment(model, kitRec->m_specialEffect[2], MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPECIAL3);

    for (uint32_t i = 0; i < NUM_SPELL_VISUAL_CHAR_PROCS; i++) {
        switch (kitRec->m_charProc[i]) {
            case SPELL_VISUAL_CHAR_PROC_COLOR_TINT: {
                CImVector color;
                *reinterpret_cast<uint32_t*>(&color) = static_cast<uint32_t>(kitRec->m_charParamZero[i]) | 0xFF000000;
                model->m_diffuseTintR = color.r * (1.0f / 255.0f);
                model->m_diffuseTintG = color.g * (1.0f / 255.0f);
                model->m_diffuseTintB = color.b * (1.0f / 255.0f);
                break;
            }

            case SPELL_VISUAL_CHAR_PROC_ALPHA: {
                float alpha = kitRec->m_charParamZero[i];

                if (alpha < 0.0f) {
                    model->m_fadeAlpha = 0.0f;
                } else {
                    model->m_fadeAlpha = alpha > 1.0f ? 1.0f : alpha;
                }

                break;
            }

            default: {
                break;
            }
        }
    }
}

// VERIFY: 61c6f157 auto
// OFFSET: 0x004E0110
void CCharacterSelection::ModelLoadedCallback(CM2Model* model, void* arg) {
    if (model->HasEvent(M2_EVENT_ID::WeaponTop_WTT) && model->HasEvent(M2_EVENT_ID::WeaponBottom_WTB)) {
        model->m_runtimeFlags |= M2_FLAGS::M2_UNKNOWN_20;
        model->m_drawCallback = &CDrawBowString::GlueDrawBowStringCB;
        model->m_drawArg = arg;
    }
}

// VERIFY: 91e60469 auto
// OFFSET: 0x004E27C0
void CCharacterSelection::GuildCallback(int32_t guildID, const WOWGUID& guid, void* param, bool success) {
    if (!guildID || !success) {
        return;
    }

    STORM_ASSERT(g_guildInfoCache.GetRecord(guildID, WOWGUID(), nullptr, nullptr, false)); // 12213: "g_guildInfoCache.GetRecord(guildID)"

    for (int32_t i = 0; i < static_cast<int32_t>(CCharacterSelection::s_characterList.Count()); i++) {
        if (CCharacterSelection::s_characterList[i].m_characterInfo.guildID != static_cast<uint32_t>(guildID)) {
            continue;
        }

        int32_t emblemStyle;
        int32_t emblemColor;
        int32_t borderStyle;
        int32_t borderColor;
        int32_t background;

        if (GuildGetGuildTabard(WOWGUID(), guildID, nullptr, nullptr, emblemStyle, emblemColor, borderStyle, borderColor, background)) {
            CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->ApplyGuildColor(emblemStyle, emblemColor, borderStyle, borderColor, background);
        }
    }
}

// VERIFY: 9fe08e4d auto
// OFFSET: 0x004E2870
void CCharacterSelection::UpdateCharacterName(WOWGUID guid, const char* name) {
    uint32_t index;

    for (index = 0; index < CCharacterSelection::s_characterList.Count(); index++) {
        if (CCharacterSelection::s_characterList[index].m_characterInfo.guid == guid) {
            break;
        }
    }

    if (index >= CCharacterSelection::s_characterList.Count()) {
        return;
    }

    char oldPath[260];
    char newPath[260];
    SStrPrintf(oldPath, sizeof(oldPath), "WTF\\Account\\%s\\%s\\%s", CGlueMgr::m_accountName, ClientServices::GetSelectedRealmName(), CCharacterSelection::s_characterList[index].m_characterInfo.name);
    SStrPrintf(newPath, sizeof(newPath), "WTF\\Account\\%s\\%s\\%s", CGlueMgr::m_accountName, ClientServices::GetSelectedRealmName(), name);
    OsMoveFile(oldPath, newPath);
    SStrPrintf(oldPath, sizeof(oldPath), "WTF\\Account\\%s\\%s", CGlueMgr::m_accountName, CCharacterSelection::s_characterList[index].m_characterInfo.name);
    SStrPrintf(newPath, sizeof(newPath), "WTF\\Account\\%s\\%s", CGlueMgr::m_accountName, name);
    OsMoveFile(oldPath, newPath);
    ClearAddOnEnableState(CCharacterSelection::s_characterList[index].m_characterInfo.name);
    LoadAddOnEnableState(name);
    SStrCopy(CCharacterSelection::s_characterList[index].m_characterInfo.name, name, sizeof(CCharacterSelection::s_characterList[index].m_characterInfo.name));
    CCharacterSelection::s_characterList[index].m_characterInfo.flags &= ~CharEnumFlags::CHARACTER_FLAG_RENAME;
    CCharacterSelection::s_characterList[index].m_characterInfo.flags &= ~CharEnumFlags::CHARACTER_FLAG_DECLINED;
    FrameScript_SignalEvent(GLUE_EVENT_CHARACTER_LIST_UPDATE, nullptr);
}

// VERIFY: 945f4dbd auto
// OFFSET: 0x004E29E0
void CCharacterSelection::UpdateCharacterInfo(WOWGUID guid, const char* name, uint8_t sexID, uint8_t skinColorID, uint8_t faceID, uint8_t hairStyleID, uint8_t hairColorID, uint8_t facialHairStyleID, uint8_t raceID) {
    uint32_t index;

    for (index = 0; index < CCharacterSelection::s_characterList.Count(); index++) {
        if (CCharacterSelection::s_characterList[index].m_characterInfo.guid == guid) {
            break;
        }
    }

    if (index >= CCharacterSelection::s_characterList.Count()) {
        return;
    }

    if (SStrCmpI(name, CCharacterSelection::s_characterList[index].m_characterInfo.name, STORM_MAX_STR)) {
        char oldPath[260];
        char newPath[260];
        SStrPrintf(oldPath, sizeof(oldPath), "WTF\\Account\\%s\\%s\\%s", CGlueMgr::m_accountName, ClientServices::GetSelectedRealmName(), CCharacterSelection::s_characterList[index].m_characterInfo.name);
        SStrPrintf(newPath, sizeof(newPath), "WTF\\Account\\%s\\%s\\%s", CGlueMgr::m_accountName, ClientServices::GetSelectedRealmName(), name);
        OsMoveFile(oldPath, newPath);
        SStrPrintf(oldPath, sizeof(oldPath), "WTF\\Account\\%s\\%s", CGlueMgr::m_accountName, CCharacterSelection::s_characterList[index].m_characterInfo.name);
        SStrPrintf(newPath, sizeof(newPath), "WTF\\Account\\%s\\%s", CGlueMgr::m_accountName, name);
        OsMoveFile(oldPath, newPath);
        ClearAddOnEnableState(CCharacterSelection::s_characterList[index].m_characterInfo.name);
        LoadAddOnEnableState(name);
        SStrCopy(CCharacterSelection::s_characterList[index].m_characterInfo.name, name, sizeof(CCharacterSelection::s_characterList[index].m_characterInfo.name));
    }

    CHARACTER_INFO& info = CCharacterSelection::s_characterList[index].m_characterInfo;
    info.sexID = sexID;
    info.skinColorID = skinColorID;
    info.faceID = faceID;
    info.hairStyleID = hairStyleID;
    info.hairColorID = hairColorID;
    info.facialHairStyleID = facialHairStyleID;

    if (raceID) {
        info.raceID = raceID;
    }

    info.customizeFlags &= CHARACTER_INFO::CUSTOMIZE_RETAIN_MASK;
    FrameScript_SignalEvent(GLUE_EVENT_CHARACTER_LIST_UPDATE, nullptr);
}

// VERIFY: db6735fe manual
// OFFSET: 0x004E2BD0
void CCharacterSelection::UpdateCharacterNameDeclension(WOWGUID guid) {
    for (uint32_t index = 0; index < CCharacterSelection::s_characterList.Count(); index++) {
        if (CCharacterSelection::s_characterList[index].m_characterInfo.guid == guid) {
            CCharacterSelection::s_characterList[index].m_characterInfo.flags |= CharEnumFlags::CHARACTER_FLAG_DECLINED;
            return;
        }
    }
}

// VERIFY: 805a43b3 auto
// OFFSET: 0x004E2EF0
CharacterSelectionDisplay* CCharacterSelection::GetCharacterDisplay(uint32_t index) {
    if (index < CCharacterSelection::s_characterList.Count()) {
        return &CCharacterSelection::s_characterList[index];
    }

    return nullptr;
}

// VERIFY: 68f0d05a auto
// OFFSET: 0x004E2F10
int32_t CCharacterSelection::Idle(const void* data, void* param) {
    if (CCharacterSelection::s_selectionIndex < 0 || CCharacterSelection::s_selectionIndex >= static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
        CGlueLoading::Idle(nullptr);
        return 1;
    }

    CGlueLoading::Idle(CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component);
    return 1;
}

// VERIFY: f62a960c auto
// OFFSET: 0x004E3120
void CCharacterSelection::OnHide() {
    EventUnregister(EVENT_ID_IDLE, &CCharacterSelection::Idle);
    LoadingScreenMiniDisable();
}

// VERIFY: 61faf5ca auto
// OFFSET: 0x004E3A20
void CCharacterSelection::GenericLightingCallback(CM2Model* model, CM2Lighting* lighting, void* arg) {
    CM2LightArray* lights = static_cast<CM2LightArray*>(arg);
    CharacterSelectionDisplay* display = CCharacterSelection::s_selectionIndex < 0 || CCharacterSelection::s_selectionIndex >= static_cast<int32_t>(CCharacterSelection::s_characterList.Count()) ? nullptr : &CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex];

    if (!lights->m_ignoreGhostLighting && display && (display->m_characterInfo.flags & CharEnumFlags::CHARACTER_FLAG_GHOST)) {
        lights = &lights[1];

        if (!lights->m_hasCustomLight) {
            CAaSphere sphere;
            sphere.c = model->GetWorldPosition();
            sphere.r = 0.0f;
            lighting->Initialize(model->m_scene, sphere);

            LightParamsRec* paramsRec = g_lightParamsDB.GetRecord(LIGHT_PARAMS_ID_GHOST);
            CImVector direct = DayNight::LoadLightIntBand(0, paramsRec, 0);
            CImVector ambient = DayNight::LoadLightIntBand(0, paramsRec, 1);

            CM2Light light;
            light.SetLightType(M2LIGHT_DIRECT);
            light.m_ambColor = C3Vector(ambient);
            light.m_dirColor = C3Vector(direct);
            light.SetDirection(C3Vector(0.0f, 0.0f, -1.0f));
            light.SetVisible(1);
            lighting->AddLight(&light);

            return;
        }
    }

    if (lights->m_hasCustomLight) {
        lighting->Reset();

        for (uint32_t i = 0; i < lights->m_lightCount; i++) {
            lighting->AddLight(&lights->m_lights[i]);
        }
    }

    if (lights->m_useFrameFog) {
        CSimpleModelFFX* frame = lights->m_modelFrame;

        if (frame->m_flags & CSimpleModel::MODEL_FOGGED) {
            lighting->SetFog(C3Vector(frame->m_fogColor), frame->m_fogNear, frame->m_fogFar);
        }
    }
}

// VERIFY: ca485bb6 auto
// OFFSET: 0x004E3C10
void CCharacterSelection::SetBackgroundModel(const char* modelName) {
    if (!CCharacterSelection::m_modelFrame || !modelName || !*modelName) {
        return;
    }

    if (CCharacterSelection::m_modelFrame->m_model && !SStrCmpI(modelName, CCharacterSelection::m_modelFrame->m_model->m_shared->m_fileName, STORM_MAX_STR)) {
        return;
    }

    CCharacterSelection::m_modelFrame->SetModel(modelName);
    CCharacterSelection::m_modelFrame->m_lightArray1[0].m_useFrameFog = 1;

    CM2Model* model = CCharacterSelection::m_modelFrame->m_model;

    if (model) {
        model->m_lightingCallback = &CCharacterSelection::GenericLightingCallback;
        model->m_lightingArg = CCharacterSelection::m_modelFrame->m_lightArray1;
        model->IsDrawable(1, 1);
    }
}

// VERIFY: fcc3bd5f auto
// OFFSET: 0x004E3CA0
void CCharacterSelection::EnumerateCharactersCallback(CHARACTER_INFO& info, void* param) {
    STORM_ASSERT(CCharacterSelection::s_characterList.Count() < MAX_CHARACTERS_PER_REALM); // 12213: "m_characterList.Count() < MAX_CHARACTERS_PER_REALM"
    memcpy(&CCharacterSelection::s_characterList.New()->m_characterInfo, &info, sizeof(info));
    LoadAddOnEnableState(info.name);
}

// VERIFY: 3fe94d69 manual
// OFFSET: 0x004E3CD0
void CCharacterSelection::ShowCharacter() {
    if (CCharacterSelection::s_selectionIndex < 0 || CCharacterSelection::s_selectionIndex >= static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
        return;
    }

    CreatureDisplayInfoRec* displayRec = nullptr;
    CreatureModelDataRec* modelRec = nullptr;
    ComponentData data;

    if (CCharacterSelection::m_modelFrame && CCharacterSelection::m_modelFrame->m_model) {
        CCharacterSelection::m_modelFrame->m_model->DetachAllChildrenById(MODEL_ATTACHMENT_ID::ATTACH_SHIELD);
    }

    if (CCharacterSelection::m_modelFrame && CCharacterSelection::m_modelFrame->m_model) {
        CCharacterSelection::m_modelFrame->m_model->DetachAllChildrenById(MODEL_ATTACHMENT_ID::ATTACH_HANDR);
    }

    CCharacterSelection::s_charFacing = 0.0f;

    int32_t newComponent = 0;

    if (!CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component) {
        newComponent = 1;

        CreatureModelDataRec* playerRec = GetModelDataRec(CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.raceID, CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.sexID);

        if (!playerRec || !playerRec->m_modelName) {
            return;
        }

        CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component = CCharacterComponent::AllocComponent();

        CHARACTER_INFO& info = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo;
        data.preferences.m_raceID = info.raceID;
        data.preferences.m_sexID = info.sexID;
        data.preferences.m_classId = info.classID;
        data.preferences.m_skinID = info.skinColorID;
        data.preferences.m_faceId = info.faceID;
        data.preferences.m_hairStyleId = info.hairStyleID;
        data.preferences.m_hairColorId = info.hairColorID;
        data.preferences.m_facialHairId = info.facialHairStyleID;
        data.model2 = CCharacterSelection::m_modelFrame->GetScene()->CreateModel(playerRec->m_modelName, 0);
        data.flags |= ComponentData::DATA_FLAGS::HIGH_RESOLUTION;

        CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->Init(&data, nullptr);

        CM2Model* characterModel = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->m_data.model2;
        characterModel->m_lightingCallback = &CCharacterSelection::GenericLightingCallback;
        characterModel->m_lightingArg = CCharacterSelection::m_modelFrame->m_lightArray2;

        CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->m_data.model2->SetBoneSequence(M2_KEY_BONE_NONE, ANIM_STAND, M2_RANDOM_VARIATION, 0, 1.0f, 1, 1);

        for (uint32_t slot = 0; slot < NUM_INVENTORY_SLOTS; slot++) {
            int32_t displayID = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.inventoryItemDisplayID[slot];
            int32_t itemVisual = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.inventoryItemVisualID[slot];

            if (!displayID) {
                continue;
            }

            bool hunter = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.classID == CLASS_HUNTER;

            if (hunter) {
                if (slot == INVSLOT_MAINHAND || slot == INVSLOT_OFFHAND) {
                    continue;
                }
            } else if (slot == INVSLOT_RANGED) {
                continue;
            }

            uint32_t flags = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.flags;

            if ((flags & CharEnumFlags::CHARACTER_FLAG_HIDE_HELM) && slot == INVSLOT_HEAD) {
                continue;
            }

            if ((flags & CharEnumFlags::CHARACTER_FLAG_HIDE_CLOAK) && slot == INVSLOT_BACK) {
                continue;
            }

            ItemDisplayInfoRec itemRec;
            int32_t found = g_itemDisplayInfoDB.GetRecord(displayID, &itemRec);
            int32_t visual = found && g_itemVisualsDB.GetRecord(itemRec.m_itemVisual) ? 0 : itemVisual;

            if (slot == INVSLOT_MAINHAND || slot == INVSLOT_OFFHAND || (slot == INVSLOT_RANGED && hunter)) {
                if (found) {
                    MODEL_ATTACHMENT_ID link = CCharacterComponent::AddHandItem(CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->m_data.model2, &itemRec, static_cast<INVENTORY_SLOTS>(slot), SHEATHE_NONE, false, CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.inventoryItemType[slot] == INVTYPE_SHIELD, false, visual);

                    if (slot == INVSLOT_RANGED) {
                        if (CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.inventoryItemType[INVSLOT_RANGED] == INVTYPE_RANGED) {
                            for (CM2Model* attached = data.model2->m_attachList; attached; attached = attached->m_attachNext) {
                                if (attached->m_attachmentId == static_cast<uint32_t>(link)) {
                                    attached->SetLoadedCallback(&CCharacterSelection::ModelLoadedCallback, nullptr);
                                    break;
                                }
                            }
                        }

                        continue;
                    }
                }
            } else if (static_cast<int32_t>(slot) >= 19 && static_cast<int32_t>(slot) <= 22) {
                if (*itemRec.m_modelName[0]) {
                    CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->AddItem(ITEMSLOT_11, &itemRec, 0);
                }
            } else {
                CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->AddItemBySlot(static_cast<INVENTORY_SLOTS>(slot), displayID, visual);
            }

            if (slot == INVSLOT_TABARD && found && (itemRec.m_flags & ItemDisplayInfoRec::DISPLAY_FLAGS::GUILD_TABARD)) {
                int32_t emblemStyle;
                int32_t emblemColor;
                int32_t borderStyle;
                int32_t borderColor;
                int32_t background;
                CHARACTER_INFO& tabardInfo = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo;

                if (GuildGetGuildTabard(tabardInfo.guid, tabardInfo.guildID, &CCharacterSelection::GuildCallback, nullptr, emblemStyle, emblemColor, borderStyle, borderColor, background)) {
                    CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->ApplyGuildColor(emblemStyle, emblemColor, borderStyle, borderColor, background);
                }
            }
        }

        if (CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.flags & CharEnumFlags::CHARACTER_FLAG_GHOST) {
            CGlueMgr::AttachCharacterSelectVisuals(CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->m_data.model2);
        }

        CharacterSelectionDisplay* display = &CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex];

        if (display->m_characterInfo.petDisplayInfoID) {
            displayRec = g_creatureDisplayInfoDB.GetRecord(display->m_characterInfo.petDisplayInfoID);

            if (displayRec) {
                modelRec = g_creatureModelDataDB.GetRecord(displayRec->m_modelID);

                if (modelRec) {
                    if (display->m_petModel) {
                        display->m_petModel->Release();
                    }

                    CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_petModel = CCharacterSelection::m_modelFrame->GetScene()->CreateModel(modelRec->m_modelName, 0);
                }
            }
        }

        CharacterSelectionDisplay* current = &CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex];
        CM2Model* petModel = current->m_petModel;

        if (petModel) {
            float scale = modelRec->m_modelScale * displayRec->m_creatureModelScale;
            CreatureFamilyRec* familyRec = g_creatureFamilyDB.GetRecord(current->m_characterInfo.petCreatureFamilyID);

            if (familyRec) {
                int32_t petLevel = static_cast<int32_t>(current->m_characterInfo.petExperienceLevel);
                int32_t level = petLevel < familyRec->m_minScaleLevel ? 0 : petLevel - familyRec->m_minScaleLevel;
                int32_t range = familyRec->m_maxScaleLevel - familyRec->m_minScaleLevel;

                if (level > range) {
                    level = range;
                }

                scale = static_cast<float>(level) / range * (familyRec->m_maxScale - familyRec->m_minScale) + familyRec->m_minScale;
            }

            petModel->m_lightingCallback = &CCharacterSelection::GenericLightingCallback;
            petModel->m_lightingArg = CCharacterSelection::m_modelFrame->m_lightArray3;

            CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_petModel->SetBoneSequence(M2_KEY_BONE_NONE, ANIM_STAND, M2_RANDOM_VARIATION, 0, 1.0f, 1, 1);
            CCharacterComponent::ReplaceMonsterSkin(CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_petModel, displayRec, modelRec);
            C44Matrix matrix(scale);
            CM2Model* scaledModel = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_petModel;
            scaledModel->SetWorldTransform(matrix);
            CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_petAlpha = displayRec->m_creatureModelAlpha * (1.0f / 255.0f);
            CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_petModel->m_fadeAlpha = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_petAlpha;
        }

        CCharacterSelection::s_characterCount++;
    }

    DayNight::DNInfo* info = DayNight::GetInfo();

    if (CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_characterInfo.flags & CharEnumFlags::CHARACTER_FLAG_GHOST) {
        FFX::SetEffect(CGlueMgr::m_deathEffect);
        info->bands.glow = s_ghostGlow;
    } else {
        FFX::SetEffect(CGlueMgr::m_glowEffect);
        info->bands.glow = s_characterGlow;
    }

    if (CCharacterSelection::m_modelFrame->m_model) {
        CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component->m_data.model2->AttachToParent(CCharacterSelection::m_modelFrame->m_model, MODEL_ATTACHMENT_ID::ATTACH_SHIELD, nullptr, 0);
        CharacterSelectionDisplay::SetCharacterFacing(0.0f);

        if (CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_petModel) {
            CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_petModel->AttachToParent(CCharacterSelection::m_modelFrame->m_model, MODEL_ATTACHMENT_ID::ATTACH_HANDR, nullptr, 0);
        }
    }

    CGlueLoading::StartLoad(CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component, newComponent);
}

// VERIFY: eafa3254 manual
// OFFSET: 0x004E4610
void CCharacterSelection::UpdateCharacterList() {
    ClearAddOnEnableState(nullptr);
    CCharacterSelection::s_characterList.SetCount(0);

    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_HUMAN] = 0;
    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_DWARF] = 0;
    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_GNOME] = 0;
    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_NIGHT_ELF] = 0;
    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_DRAENEI] = 0;
    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_ORC] = 0;
    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_TROLL] = 0;
    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_TAUREN] = 0;
    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_UNDEAD] = 0;
    CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_BLOOD_ELF] = 0;

    ClientServices::Connection()->EnumerateCharacters(&CCharacterSelection::EnumerateCharactersCallback, nullptr);

    if (!CCharacterSelection::s_characterList.Count()) {
        CCharacterSelection::s_selectionIndex = 0;
        CCharacterSelection::ShowCharacter();
        FrameScript_SignalEvent(GLUE_EVENT_UPDATE_SELECTED_CHARACTER, "%d", CCharacterSelection::s_selectionIndex + 1);

        if (CCharacterSelection::m_modelFrame && CCharacterSelection::m_modelFrame->m_model) {
            CCharacterSelection::m_modelFrame->m_model->DetachAllChildrenById(MODEL_ATTACHMENT_ID::ATTACH_SHIELD);
        }

        if (CCharacterSelection::m_modelFrame && CCharacterSelection::m_modelFrame->m_model) {
            CCharacterSelection::m_modelFrame->m_model->DetachAllChildrenById(MODEL_ATTACHMENT_ID::ATTACH_HANDR);
        }
    } else {
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_HUMAN] = ClientServices::Connection()->m_restrictHuman;
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_DWARF] = ClientServices::Connection()->m_restrictDwarf;
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_GNOME] = ClientServices::Connection()->m_restrictGnome;
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_NIGHT_ELF] = ClientServices::Connection()->m_restrictNightElf;
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_DRAENEI] = ClientServices::Connection()->m_restrictDraenei;
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_ORC] = ClientServices::Connection()->m_restrictOrc;
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_TROLL] = ClientServices::Connection()->m_restrictTroll;
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_TAUREN] = ClientServices::Connection()->m_restrictTauren;
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_UNDEAD] = ClientServices::Connection()->m_restrictUndead;
        CCharacterSelection::s_raceRestrictions[CCharacterSelection::RACE_RESTRICTION_BLOOD_ELF] = ClientServices::Connection()->m_restrictBloodElf;

        CRealmList::m_preferredCategory = 0;

        int32_t index = g_lastCharacterIndexVar->m_intValue < 0 ? 0 : g_lastCharacterIndexVar->m_intValue;

        if (index >= static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
            index = 0;
        }

        CCharacterSelection::s_selectionIndex = index;
        CCharacterSelection::ShowCharacter();
        FrameScript_SignalEvent(GLUE_EVENT_UPDATE_SELECTED_CHARACTER, "%d", CCharacterSelection::s_selectionIndex + 1);
    }

    FrameScript_SignalEvent(GLUE_EVENT_CHARACTER_LIST_UPDATE, nullptr);
}

// VERIFY: 83731d6e auto
// OFFSET: 0x004E47F0
void CCharacterSelection::ClearCharacterList() {
    CCharacterSelection::s_characterList.SetCount(0);

    if (CCharacterSelection::m_modelFrame && CCharacterSelection::m_modelFrame->m_model) {
        CCharacterSelection::m_modelFrame->m_model->DetachAllChildrenById(MODEL_ATTACHMENT_ID::ATTACH_SHIELD);
    }

    if (CCharacterSelection::m_modelFrame && CCharacterSelection::m_modelFrame->m_model) {
        CCharacterSelection::m_modelFrame->m_model->DetachAllChildrenById(MODEL_ATTACHMENT_ID::ATTACH_HANDR);
    }

    CCharacterSelection::s_selectionIndex = 0;
    CCharacterSelection::ShowCharacter();
    FrameScript_SignalEvent(GLUE_EVENT_UPDATE_SELECTED_CHARACTER, "%d", CCharacterSelection::s_selectionIndex + 1);

    if (CCharacterSelection::m_modelFrame) {
        CCharacterSelection::m_modelFrame->SetCameraByIndex(0);
    }

    FrameScript_SignalEvent(GLUE_EVENT_CHARACTER_LIST_UPDATE, nullptr);
}

// VERIFY: 769d9898 auto
// OFFSET: 0x004E2F60
static int32_t Script_SetCharSelectModelFrame(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SetCharSelectModelFrame(\"frameName\")");
        return 0;
    }

    CSimpleModelFFX* frame = static_cast<CSimpleModelFFX*>(CScriptObject::GetScriptObjectByName(lua_tolstring(L, 1, nullptr), CSimpleModel::GetObjectType()));

    if (frame) {
        CCharacterSelection::m_modelFrame = frame;
    }

    return 0;
}

// VERIFY: 68a2a930 manual
// OFFSET: 0x004E3140
static int32_t Script_GetNumCharacters(lua_State* L) {
    lua_pushnumber(L, CCharacterSelection::s_characterList.Count());
    return 1;
}

// VERIFY: c24567ba auto
// OFFSET: 0x004E2FD0
static int32_t Script_UpdateSelectionCustomizationScene(lua_State* L) {
    if (static_cast<uint32_t>(CCharacterSelection::s_selectionIndex) < CCharacterSelection::s_characterList.Count()) {
        CCharacterComponent* component = CCharacterSelection::s_characterList[CCharacterSelection::s_selectionIndex].m_component;

        if (component) {
            component->RenderPrep(0);
        }
    }

    return 0;
}

// VERIFY: cc0ab9ef auto
// OFFSET: 0x004E3000
static int32_t Script_GetCharacterSelectFacing(lua_State* L) {
    lua_pushnumber(L, CCharacterSelection::s_charFacing * RAD_TO_DEG);
    return 1;
}

// VERIFY: 2d87106c auto
// OFFSET: 0x004E3030
static int32_t Script_SetCharacterSelectFacing(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetCharacterSelectFacing(degrees)");
        return 0;
    }

    CharacterSelectionDisplay::SetCharacterFacing(lua_tonumber(L, 1) * DEG_TO_RAD);
    return 1;
}

// VERIFY: 19fca637 auto
// OFFSET: 0x004E3170
static int32_t Script_GetCharacterInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetCharacterInfo(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0 || index >= static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 10;
    }

    CharacterSelectionDisplay* display = &CCharacterSelection::s_characterList[index];

    lua_pushstring(L, display->m_characterInfo.name);

    const char* raceName = CGUnit_C::GetDisplayRaceNameFromRecord(g_chrRacesDB.GetRecord(display->m_characterInfo.raceID), display->m_characterInfo.sexID, nullptr);
    lua_pushstring(L, raceName ? raceName : "");

    const char* className = CGUnit_C::GetDisplayClassNameFromRecord(g_chrClassesDB.GetRecord(display->m_characterInfo.classID), display->m_characterInfo.sexID, nullptr);
    lua_pushstring(L, className ? className : "");

    lua_pushnumber(L, display->m_characterInfo.experienceLevel);

    AreaTableRec* areaRec = g_areaTableDB.GetRecord(display->m_characterInfo.zoneID);

    if (areaRec) {
        lua_pushstring(L, areaRec->m_areaName);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, g_scriptSexIndex[display->m_characterInfo.sexID]);
    lua_pushboolean(L, display->m_characterInfo.flags & CharEnumFlags::CHARACTER_FLAG_GHOST);
    lua_pushboolean(L, display->m_characterInfo.customizeFlags & CHARACTER_INFO::CUSTOMIZE_FLAG_APPEARANCE);
    lua_pushboolean(L, display->m_characterInfo.customizeFlags & CHARACTER_INFO::CUSTOMIZE_FLAG_RACE_CHANGE);
    lua_pushboolean(L, display->m_characterInfo.customizeFlags & CHARACTER_INFO::CUSTOMIZE_FLAG_FACTION_CHANGE);
    return 10;
}

// VERIFY: 927337c9 auto
// OFFSET: 0x004E33A0
static int32_t Script_DeleteCharacter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: DeleteCharacter(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= 0 && index < static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
        CGlueMgr::DeleteCharacter(CCharacterSelection::s_characterList[index].m_characterInfo.guid);
    }

    return 0;
}

// VERIFY: a99b6877 auto
// OFFSET: 0x004E3410
static int32_t Script_RenameCharacter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: RenameCharacter(index, name)");
        return 0;
    }

    if (!lua_isstring(L, 2)) {
        return 0;
    }

    const char* name = lua_tolstring(L, 2, nullptr);

    if (!name || !*name) {
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0 || index >= static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
        return 0;
    }

    CharacterSelectionDisplay* display = GetCharacterInfo(index);

    if (!display || !(display->m_characterInfo.flags & CharEnumFlags::CHARACTER_FLAG_RENAME)) {
        return 0;
    }

    if (!SStrCmpUTF8I(name, display->m_characterInfo.name, STORM_MAX_STR)) {
        FrameScript_SignalEvent(GLUE_EVENT_FORCE_RENAME_CHARACTER, "%s", "CHAR_CREATE_NAME_IN_USE");
        return 0;
    }

    if (CGlueMgr::RenameCharacter(GetCharacterInfo(index)->m_characterInfo.guid, name)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: f6ef29a9 auto
// OFFSET: 0x004E3530
static int32_t Script_DeclineCharacter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: DeclineCharacter(index, name1, name2, name3, name4, name5)");
        return 0;
    }

    const char* names[5];

    for (int32_t i = 0; i < 5; i++) {
        names[i] = lua_tolstring(L, i + 2, nullptr);

        if (!names[i] || !*names[i]) {
            return 0;
        }
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < 0 || index >= static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
        return 0;
    }

    CharacterSelectionDisplay* display = &CCharacterSelection::s_characterList[index];

    if (!display || (display->m_characterInfo.flags & CharEnumFlags::CHARACTER_FLAG_DECLINED)) {
        return 0;
    }

    if (CGlueMgr::DeclineCharacter(display->m_characterInfo.guid, names)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 433a84a4 manual
// OFFSET: 0x004E3620
static int32_t Script_GetSelectBackgroundModel(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetSelectBackgroundModel(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (SFile::IsTrial()) {
        lua_pushstring(L, "CharacterSelect");
        return 1;
    }

    ChrRacesRec* raceRec;

    if (index >= 0 && index < static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
        CharacterSelectionDisplay* display = CCharacterSelection::GetCharacterDisplay(index);

        if (display->m_characterInfo.classID == CLASS_DEATH_KNIGHT) {
            ChrClassesRec* classRec = g_chrClassesDB.GetRecord(CLASS_DEATH_KNIGHT);

            if (classRec) {
                lua_pushstring(L, classRec->m_filename);
                return 1;
            }

            lua_pushstring(L, "");
            return 1;
        }

        uint32_t raceID = display->m_characterInfo.raceID;

        if (raceID == RACE_GNOME) {
            raceID = RACE_DWARF;
        } else if (raceID == RACE_TROLL) {
            raceID = RACE_ORC;
        }

        raceRec = g_chrRacesDB.GetRecord(raceID);
    } else {
        raceRec = g_chrRacesDB.GetRecord(RACE_ORC);
    }

    if (raceRec) {
        lua_pushstring(L, raceRec->m_clientFileString);
        return 1;
    }

    lua_pushstring(L, "");
    return 1;
}

// VERIFY: bd068651 auto
// OFFSET: 0x004E44E0
static int32_t Script_SetCharSelectBackground(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SetCharSelectBackground(\"filename\")");
        return 0;
    }

    CCharacterSelection::SetBackgroundModel(lua_tolstring(L, 1, nullptr));
    return 0;
}

// VERIFY: e07b5113 auto
// OFFSET: 0x004E4530
static int32_t Script_GetCharacterListUpdate(lua_State* L) {
    CCharacterSelection::s_characterList.SetCount(0);

    if (CCharacterSelection::m_modelFrame && CCharacterSelection::m_modelFrame->m_model) {
        CCharacterSelection::m_modelFrame->m_model->DetachAllChildrenById(MODEL_ATTACHMENT_ID::ATTACH_SHIELD);
    }

    if (CCharacterSelection::m_modelFrame && CCharacterSelection::m_modelFrame->m_model) {
        CCharacterSelection::m_modelFrame->m_model->DetachAllChildrenById(MODEL_ATTACHMENT_ID::ATTACH_HANDR);
    }

    CGlueMgr::GetCharacterList();
    return 0;
}

// VERIFY: 4842f40a auto
// OFFSET: 0x004E4580
static int32_t Script_SelectCharacter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SelectCharacter(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index < -1 || index >= static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
        index = -1;
    }

    index = index < 0 ? 0 : index;

    if (index >= static_cast<int32_t>(CCharacterSelection::s_characterList.Count())) {
        index = 0;
    }

    CCharacterSelection::s_selectionIndex = index;
    CCharacterSelection::ShowCharacter();
    FrameScript_SignalEvent(GLUE_EVENT_UPDATE_SELECTED_CHARACTER, "%d", CCharacterSelection::s_selectionIndex + 1);
    return 0;
}

// STATIC: 0x00AC4378
static FrameScript_Method s_scriptFunctions[] = {
    { "SetCharSelectModelFrame", &Script_SetCharSelectModelFrame },
    { "SetCharSelectBackground", &Script_SetCharSelectBackground },
    { "GetCharacterListUpdate", &Script_GetCharacterListUpdate },
    { "GetNumCharacters", &Script_GetNumCharacters },
    { "GetCharacterInfo", &Script_GetCharacterInfo },
    { "SelectCharacter", &Script_SelectCharacter },
    { "DeleteCharacter", &Script_DeleteCharacter },
    { "RenameCharacter", &Script_RenameCharacter },
    { "DeclineCharacter", &Script_DeclineCharacter },
    { "UpdateSelectionCustomizationScene", &Script_UpdateSelectionCustomizationScene },
    { "GetCharacterSelectFacing", &Script_GetCharacterSelectFacing },
    { "SetCharacterSelectFacing", &Script_SetCharacterSelectFacing },
    { "GetSelectBackgroundModel", &Script_GetSelectBackgroundModel },
};

// VERIFY: 55f0de4b auto
// OFFSET: 0x004E2570
void CharSelectRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_scriptFunctions) / sizeof(s_scriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_scriptFunctions[i].name, s_scriptFunctions[i].method);
    }
}

// VERIFY: 96271309 auto
// OFFSET: 0x004E25A0
void CharSelectUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_scriptFunctions) / sizeof(s_scriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_scriptFunctions[i].name);
    }
}
