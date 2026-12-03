#include "WowEdit/Source/App/WowEditModels.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Common/Types.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Glue/ComponentData.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/World.h"

// See WowEditModels.h.

// As a placed exterior doodad lights (CMapStaticEntity::ModelLightingCallback, CMapDoodadDef::SelectLights): the
// map's sun and ambient, and the day's fog. The scene has added the point lights around it already.
static void ExteriorLighting(CM2Model* model, CM2Lighting* lighting, void* userArg) {
    lighting->m_flags |= CM2Lighting::SHADOW_MAP_ALLOWED;

    if (CMap::s_mapLight) {
        const CM2Light& light = CMap::s_mapLight->light;
        lighting->AddAmbient(light.m_ambColor);
        lighting->AddDiffuse(light.m_dirColor, light.m_dir);
    }

    const DayNight::DNInfo* dayNight = DayNight::GetInfo();
    lighting->SetFog(C3Vector(dayNight->fog.color), dayNight->fog.start, dayNight->fog.end, dayNight->fog.density);
}

// The .m2 a model name stands for, when the file is there.
static bool ModelPath(const char* fileName, char* path, size_t size) {
    if (!fileName || strlen(fileName) >= size) {
        return false;
    }

    SStrCopy(path, fileName, static_cast<uint32_t>(size));
    for (char* c = path; *c; c++) {
        if (*c == '/') {
            *c = '\\';
        }
    }

    // MDDF and the display tables can name .mdx files. Model2 opens the corresponding .m2.
    char* extension = strrchr(path, '.');
    if (!extension) {
        return false;
    }
    if (!SStrCmpI(extension, ".mdx", STORM_MAX_STR) || !SStrCmpI(extension, ".mdl", STORM_MAX_STR)) {
        SStrCopy(extension, ".m2", static_cast<uint32_t>(size - (extension - path)));
    } else if (SStrCmpI(extension, ".m2", STORM_MAX_STR)) {
        return false;
    }
    return SFile::FileExists(path) != 0;
}

static CM2Model* CreateModel(const char* fileName) {
    char path[260];
    if (!World::s_m2Scene || !ModelPath(fileName, path, sizeof(path))) {
        return nullptr;
    }

    CM2Model* model = World::s_m2Scene->CreateModel(path, M2_MODEL_CREATE_FLAG_HASH_FULL_PATH);
    // The game substitutes an error cube when the asset cannot be opened as an M2.
    if (model && SStrCmpI(model->m_shared->m_fileName, path, sizeof(path))) {
        model->Release();
        return nullptr;
    }
    if (!model) {
        return nullptr;
    }

    model->SetBoneSequence(M2_KEY_BONE_NONE, ANIM_STAND, M2_RANDOM_VARIATION, 0, 1.0f, 1, 1);
    model->m_lightingCallback = ExteriorLighting;
    model->m_lightingArg = nullptr;
    return model;
}

bool WowEditCreateModel(const char* fileName, WowEditModel& model) {
    model.model = CreateModel(fileName);
    model.component = nullptr;
    return model.model != nullptr;
}

// As CGDressUpModelFrame dresses a creature: the extra display's race, sex, skin, face and hair, its baked NPC skin
// texture and its items.
static CCharacterComponent* DressNpc(CM2Model* model, const CreatureDisplayInfoExtraRec& extra) {
    CCharacterComponent* component = CCharacterComponent::AllocComponent();
    ComponentData data;
    data.preferences.m_sexID = extra.m_DisplaySexID;
    data.preferences.m_faceId = extra.m_FaceID;
    data.preferences.m_hairColorId = extra.m_HairColorID;
    data.preferences.m_raceID = extra.m_DisplayRaceID;
    data.flags |= ComponentData::DATA_FLAGS::NPC_SKIN;
    data.preferences.m_skinID = extra.m_SkinID;
    data.preferences.m_classId = CLASS_WARRIOR;
    data.preferences.m_hairStyleId = extra.m_HairStyleID;
    data.preferences.m_facialHairId = extra.m_FacialHairID;
    data.model2 = model;
    SStrPrintf(data.npcSkinTexture, sizeof(data.npcSkinTexture), "%s%s", "Textures\\BakedNpcTextures\\", extra.m_BakeName);
    // The component's reference, released with it.
    data.model2->m_refCount++;
    component->Init(&data, nullptr);

    for (uint32_t i = 0; i < NUM_CREATURE_DISPLAY_EXTRA_ITEMS; i++) {
        if (extra.m_NPCItemDisplay[i]) {
            component->AddItem(static_cast<ITEM_SLOT>(i), extra.m_NPCItemDisplay[i], 0);
        }
    }

    return component;
}

bool WowEditCreateCreatureModel(int32_t displayId, WowEditModel& model, float* scale) {
    model.model = nullptr;
    model.component = nullptr;

    const CreatureDisplayInfoRec* display = displayId > 0 ? g_creatureDisplayInfoDB.GetRecord(displayId) : nullptr;
    const CreatureModelDataRec* modelData = display ? g_creatureModelDataDB.GetRecord(display->m_modelID) : nullptr;
    CM2Model* m2 = modelData ? CreateModel(modelData->m_ModelName) : nullptr;
    if (!m2) {
        return false;
    }

    const CreatureDisplayInfoExtraRec* extra = g_creatureDisplayInfoExtraDB.GetRecord(display->m_extendedDisplayInfoID);

    if (extra && extra->m_BakeName && extra->m_BakeName[0]) {
        model.component = DressNpc(m2, *extra);
    } else {
        CCharacterComponent::ApplyMonsterGeosets(m2, display);
        CCharacterComponent::ReplaceMonsterSkin(m2, display, modelData);
    }

    if (modelData->m_flags & CreatureModelDataRec::FORCE_PROJECTED_TEXTURES) {
        m2->m_runtimeFlags |= M2_FLAGS::M2_FORCE_PROJECTED_TEXTURES;
    }

    // As CGUnit_C::GetModelScale, without the extra scale of a player's or a pet's display.
    const float displayScale = display->m_creatureModelScale * modelData->m_modelScale;
    *scale = displayScale > 0.0f ? displayScale : 1.0f;
    model.model = m2;
    return true;
}

bool WowEditCreateGameObjectModel(int32_t displayId, WowEditModel& model) {
    const GameObjectDisplayInfoRec* display = displayId > 0 ? g_gameObjectDisplayInfoDB.GetRecord(displayId) : nullptr;
    model.model = display ? CreateModel(display->m_modelName) : nullptr;
    model.component = nullptr;
    return model.model != nullptr;
}

bool WowEditCreatureModelExists(int32_t displayId) {
    const CreatureDisplayInfoRec* display = displayId > 0 ? g_creatureDisplayInfoDB.GetRecord(displayId) : nullptr;
    const CreatureModelDataRec* modelData = display ? g_creatureModelDataDB.GetRecord(display->m_modelID) : nullptr;
    char path[260];
    return modelData && ModelPath(modelData->m_ModelName, path, sizeof(path));
}

bool WowEditGameObjectModelExists(int32_t displayId) {
    const GameObjectDisplayInfoRec* display = displayId > 0 ? g_gameObjectDisplayInfoDB.GetRecord(displayId) : nullptr;
    char path[260];
    return display && ModelPath(display->m_modelName, path, sizeof(path));
}

void WowEditReleaseModel(WowEditModel& model) {
    if (model.component) {
        CCharacterComponent::FreeComponent(model.component);
        model.component = nullptr;
    }

    if (model.model) {
        model.model->Release();
        model.model = nullptr;
    }
}

// A dressed model is drawn once its component's textures are ready (CGDressUpModelFrame::UpdateModel).
void WowEditShowModel(WowEditModel& model) {
    if (model.component && !(model.component->RenderPrep(0) & 1)) {
        return;
    }

    model.model->SetAnimating(1);
    model.model->m_runtimeFlags |= M2_FLAGS::M2_DRAW_ENABLED | M2_FLAGS::M2_PARTICLES_ENABLED;
}

#endif
