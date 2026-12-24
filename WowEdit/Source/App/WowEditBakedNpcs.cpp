#include "WowEdit/Source/App/WowEditBakedNpcs.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/BLPFile/blp.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Common/Types.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Glue/ComponentData.h"
#include "WowEdit/Source/App/WowEditModels.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See WowEditBakedNpcs.h.

static const char BAKED_PATH[] = "Textures\\BakedNpcTextures\\";
static const uint32_t BAKED_SIZE = 256;

// A name that stays in the folder.
static bool IsBakeName(const char* name) {
    const char* extension = name ? strrchr(name, '.') : nullptr;
    return extension && extension != name && !SStrCmpI(extension, ".blp", STORM_MAX_STR) && !strpbrk(name, "\\/:*?\"<>|");
}

static bool ProjectFile(const char* bakeName, char* path, size_t size) {
    char project[260];
    WowEditGetProjectPath(project, sizeof(project));
    return project[0] && snprintf(path, size, "%s%s%s", project, BAKED_PATH, bakeName) < static_cast<int>(size);
}

// By ID
static void FindBakedNpcs(TSGrowableArray<int32_t>& missing, TSGrowableArray<int32_t>& inProject) {
    for (int32_t id = 1; id <= g_creatureDisplayInfoExtraDB.GetMaxID(); id++) {
        const CreatureDisplayInfoExtraRec* extra = g_creatureDisplayInfoExtraDB.GetRecord(id);
        char path[520];

        if (!extra || !IsBakeName(extra->m_BakeName) || !ProjectFile(extra->m_BakeName, path, sizeof(path))) {
            continue;
        }

        if (OsFileExists(path)) {
            inProject.Add(1, &id);
            continue;
        }

        snprintf(path, sizeof(path), "%s%s", BAKED_PATH, extra->m_BakeName);

        if (!SFile::FileExists(path)) {
            missing.Add(1, &id);
        }
    }
}

void WowEditCountBakedNpcs(uint32_t& missing, uint32_t& inProject) {
    TSGrowableArray<int32_t> missingIds;
    TSGrowableArray<int32_t> projectIds;
    FindBakedNpcs(missingIds, projectIds);
    missing = missingIds.Count();
    inProject = projectIds.Count();
}

uint32_t WowEditBakeNpcs(bool again, uint32_t& failed) {
    TSGrowableArray<int32_t> missing;
    TSGrowableArray<int32_t> inProject;
    FindBakedNpcs(missing, inProject);
    uint32_t baked = 0;
    failed = 0;

    for (uint32_t i = 0; i < missing.Count() + (again ? inProject.Count() : 0); i++) {
        WowEditBakeNpc(i < missing.Count() ? missing[i] : inProject[i - missing.Count()], nullptr) ? baked++ : failed++;
    }

    return baked;
}

// Composes the record's texture in CCharacterComponent::s_textureBuffer: as WowEditCreateCreatureModel dresses it, but
// without NPC_SKIN, which has the component take the baked texture.
static bool ComposeSkin(const CreatureDisplayInfoExtraRec& extra) {
    const ChrRacesRec* race = g_chrRacesDB.GetRecord(extra.m_DisplayRaceID);
    const CreatureDisplayInfoRec* display = race ? g_creatureDisplayInfoDB.GetRecord(extra.m_DisplaySexID ? race->m_FemaleDisplayId : race->m_MaleDisplayId) : nullptr;
    const CreatureModelDataRec* modelData = display ? g_creatureModelDataDB.GetRecord(display->m_modelID) : nullptr;
    WowEditModel model;

    if (!modelData || !WowEditCreateModel(modelData->m_ModelName, model) || !model.model->IsLoaded(1)) {
        ConsolePrintf("WowEdit: no model for race %d, sex %d", extra.m_DisplayRaceID, extra.m_DisplaySexID);
        WowEditReleaseModel(model);
        return false;
    }

    model.component = CCharacterComponent::AllocComponent();
    ComponentData data;
    data.preferences.m_raceID = extra.m_DisplayRaceID;
    data.preferences.m_sexID = extra.m_DisplaySexID;
    data.preferences.m_classId = CLASS_WARRIOR;
    data.preferences.m_skinID = extra.m_SkinID;
    data.preferences.m_faceId = extra.m_FaceID;
    data.preferences.m_hairStyleId = extra.m_HairStyleID;
    data.preferences.m_hairColorId = extra.m_HairColorID;
    data.preferences.m_facialHairId = extra.m_FacialHairID;
    data.model2 = model.model;
    // The component's reference, released with it.
    data.model2->m_refCount++;
    const bool composed = model.component->Init(&data, nullptr);

    if (composed) {
        for (int32_t slot = 0; slot < NUM_CREATURE_DISPLAY_EXTRA_ITEMS; slot++) {
            // These are models, or the cape's own texture.
            if (slot != ITEMSLOT_HEAD && slot != ITEMSLOT_SHOULDER && slot != ITEMSLOT_CAPE) {
                model.component->AddItem(static_cast<ITEM_SLOT>(slot), extra.m_NPCItemDisplay[slot], 0);
            }
        }

        model.component->RenderPrep(1);
    } else {
        ConsolePrintf("WowEdit: CharSections has no skin %d for race %d, sex %d", extra.m_SkinID, extra.m_DisplayRaceID, extra.m_DisplaySexID);
    }

    WowEditReleaseModel(model);
    return composed;
}

bool WowEditBakeNpc(int32_t extraId, const char* fileName) {
    const CreatureDisplayInfoExtraRec* extra = g_creatureDisplayInfoExtraDB.GetRecord(extraId);
    char path[520];

    if (!extra) {
        ConsolePrintf("WowEdit: no CreatureDisplayInfoExtra record %d", extraId);
        return false;
    }

    if (fileName) {
        snprintf(path, sizeof(path), "%s", fileName);
    } else if (!IsBakeName(extra->m_BakeName) || !ProjectFile(extra->m_BakeName, path, sizeof(path))) {
        ConsolePrintf("WowEdit: CreatureDisplayInfoExtra record %d needs a BakeName, such as CreatureDisplayExtra-%05d.blp", extraId, extraId);
        return false;
    }

    // componentTextureLevel: the full size is 1 << s_mipLevels.
    const uint32_t size = 1 << CCharacterComponent::s_mipLevels;

    if (size < BAKED_SIZE) {
        ConsolePrintf("WowEdit: baking needs componentTextureLevel 8 or more (it is %u)", CCharacterComponent::s_mipLevels);
        return false;
    }

    if (!ComposeSkin(*extra)) {
        return false;
    }

    uint32_t level = 0;

    while ((size >> level) > BAKED_SIZE) {
        level++;
    }

    CBLPFile blp;
    blp.SetHasMips(true);

    if (!blp.SetImage(CCharacterComponent::s_textureBuffer->mip[level], BAKED_SIZE, BAKED_SIZE, ALPHA_0, 0) || !blp.GenerateMipLevels()) {
        return false;
    }

    char folder[520];
    snprintf(folder, sizeof(folder), "%s", path);

    if (char* separator = strrchr(folder, '\\')) {
        *separator = '\0';
        OsCreateDirectory(folder, 1);
    }

    if (!blp.Write(path, COLOR_DXT, PIXEL_DXT1)) {
        ConsolePrintf("WowEdit: could not write %s", path);
        return false;
    }

    return true;
}

static int32_t CommandBakeNpc(const char* command, const char* arguments) {
    char* end = nullptr;
    const int32_t id = arguments ? strtol(arguments, &end, 10) : 0;

    if (id <= 0) {
        ConsolePrintf("usage: bakeNpc <CreatureDisplayInfoExtra ID> [file]");
        return 1;
    }

    while (*end == ' ') {
        end++;
    }

    if (WowEditBakeNpc(id, *end ? end : nullptr)) {
        ConsolePrintf("Baked the texture of CreatureDisplayInfoExtra record %d", id);
    }

    return 1;
}

void WowEditBakedNpcsInitialize() {
    ConsoleCommandRegister("bakeNpc", CommandBakeNpc, CATEGORY_DEBUG, "WowEdit: bakeNpc <CreatureDisplayInfoExtra ID> [file]: make its baked texture");
}

#endif
