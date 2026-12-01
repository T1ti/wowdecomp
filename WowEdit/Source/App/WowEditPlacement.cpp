#include "WowEdit/Source/App/WowEditPlacement.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/World.h"

// See WowEditPlacement.h. TEST.

static CM2Model* s_preview;
static float s_scale;
static int32_t s_displayId;
static char s_modelPath[260];

static CM2Model* CreatePreview(const char* fileName) {
    char path[260];
    if (!World::s_m2Scene || !fileName || strlen(fileName) >= sizeof(path)) {
        return nullptr;
    }

    SStrCopy(path, fileName, sizeof(path));
    for (char* c = path; *c; c++) {
        if (*c == '/') {
            *c = '\\';
        }
    }

    // MDDF and the display tables can name .mdx files. Model2 opens the corresponding .m2.
    char* extension = strrchr(path, '.');
    if (!extension) {
        return nullptr;
    }
    if (!SStrCmpI(extension, ".mdx", STORM_MAX_STR) || !SStrCmpI(extension, ".mdl", STORM_MAX_STR)) {
        SStrCopy(extension, ".m2", sizeof(path) - (extension - path));
    } else if (SStrCmpI(extension, ".m2", STORM_MAX_STR)) {
        return nullptr;
    }
    if (!SFile::FileExists(path)) {
        return nullptr;
    }

    CM2Model* model = World::s_m2Scene->CreateModel(path, M2_MODEL_CREATE_FLAG_HASH_FULL_PATH);
    // The game substitutes an error cube when the asset cannot be opened as an M2.
    if (model && SStrCmpI(model->m_shared->m_fileName, path, sizeof(path))) {
        model->Release();
        return nullptr;
    }
    return model;
}

// As a placed exterior doodad lights (CMapStaticEntity::ModelLightingCallback, CMapDoodadDef::SelectLights): the
// map's sun and ambient, and the day's fog. The scene has added the point lights around it already.
static void PreviewLighting(CM2Model* model, CM2Lighting* lighting, void* userArg) {
    lighting->m_flags |= CM2Lighting::SHADOW_MAP_ALLOWED;

    if (CMap::s_mapLight) {
        const CM2Light& light = CMap::s_mapLight->light;
        lighting->AddAmbient(light.m_ambColor);
        lighting->AddDiffuse(light.m_dirColor, light.m_dir);
    }

    const DayNight::DNInfo* dayNight = DayNight::GetInfo();
    lighting->SetFog(C3Vector(dayNight->fog.color), dayNight->fog.start, dayNight->fog.end, dayNight->fog.density);
}

static void SetPreview(CM2Model* model, float scale) {
    WowEditPlacementClear();
    s_preview = model;
    SStrCopy(s_modelPath, model->m_shared->m_fileName, sizeof(s_modelPath));
    s_scale = scale > 0.0f ? scale : 1.0f;
    model->SetBoneSequence(M2_KEY_BONE_NONE, ANIM_STAND, M2_RANDOM_VARIATION, 0, 1.0f, 1, 1);
    model->m_lightingCallback = PreviewLighting;
    model->m_lightingArg = nullptr;
    ConsolePrintf("WowEdit (TEST): move the cursor over terrain to preview the model. Press Esc to clear it.");
}

bool WowEditPlacementPreviewCreature(int32_t displayId) {
    const CreatureDisplayInfoRec* display = g_creatureDisplayInfoDB.GetRecord(displayId);
    const CreatureModelDataRec* modelData = display ? g_creatureModelDataDB.GetRecord(display->m_modelID) : nullptr;
    CM2Model* model = modelData ? CreatePreview(modelData->m_ModelName) : nullptr;
    if (!model) {
        return false;
    }

    CCharacterComponent::ApplyMonsterGeosets(model, display);
    CCharacterComponent::ReplaceMonsterSkin(model, display, modelData);
    if (modelData->m_flags & CreatureModelDataRec::FORCE_PROJECTED_TEXTURES) {
        model->m_runtimeFlags |= M2_FLAGS::M2_FORCE_PROJECTED_TEXTURES;
    }
    SetPreview(model, display->m_creatureModelScale * modelData->m_modelScale);
    s_displayId = displayId;
    return true;
}

bool WowEditPlacementPreviewDoodad(const char* fileName) {
    CM2Model* model = CreatePreview(fileName);
    if (!model) {
        return false;
    }

    SetPreview(model, 1.0f);
    return true;
}

bool WowEditPlacementIsActive() {
    return s_modelPath[0] != '\0';
}

void WowEditPlacementClear() {
    s_displayId = 0;
    s_modelPath[0] = '\0';
    if (s_preview) {
        s_preview->Release();
        s_preview = nullptr;
    }
}

void WowEditPlacementRefresh() {
    bool refreshed = false;
    if (s_displayId) {
        refreshed = WowEditPlacementPreviewCreature(s_displayId);
    } else if (s_modelPath[0]) {
        char path[sizeof(s_modelPath)];
        SStrCopy(path, s_modelPath, sizeof(path));
        refreshed = WowEditPlacementPreviewDoodad(path);
    }
    if (!refreshed && s_preview) {
        s_preview->Release();
        s_preview = nullptr;
    }
}

const char* WowEditPlacementModelPath() {
    return s_modelPath;
}

const CM2Shared* WowEditPlacementSharedModel() {
    return s_preview ? s_preview->m_shared : nullptr;
}

void WowEditPlacementUpdate(const C3Vector* position) {
    if (!s_preview) {
        return;
    }

    if (!position) {
        s_preview->SetAnimating(0);
        return;
    }

    s_preview->SetWorldTransform(*position, 0.0f, s_scale);
    // Every frame, as the world does for its doodads (CWorldScene::AddDoodadDefModelToModelScene): the scene takes
    // each model off its animate list and clears its draw flags once it has drawn it (CM2Scene::Animate).
    s_preview->SetAnimating(1);
    s_preview->m_runtimeFlags |= M2_FLAGS::M2_DRAW_ENABLED | M2_FLAGS::M2_PARTICLES_ENABLED;
}

#endif
