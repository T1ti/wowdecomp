#include "WowEdit/Source/App/WowEditPlacement.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WowEdit/Source/App/WowEditModels.h"

// See WowEditPlacement.h. TEST.

static WowEditModel s_preview;
static float s_scale;
static int32_t s_displayId;
static char s_modelPath[260];

static void SetPreview(const WowEditModel& model, float scale) {
    WowEditPlacementClear();
    s_preview = model;
    SStrCopy(s_modelPath, model.model->m_shared->m_fileName, sizeof(s_modelPath));
    s_scale = scale > 0.0f ? scale : 1.0f;
    ConsolePrintf("WowEdit (TEST): move the cursor over terrain to preview the model. Press Esc to clear it.");
}

bool WowEditPlacementPreviewCreature(int32_t displayId) {
    float scale = 1.0f;
    WowEditModel model;
    if (!WowEditCreateCreatureModel(displayId, model, &scale)) {
        return false;
    }

    SetPreview(model, scale);
    s_displayId = displayId;
    return true;
}

bool WowEditPlacementPreviewDoodad(const char* fileName) {
    WowEditModel model;
    if (!WowEditCreateModel(fileName, model)) {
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
    WowEditReleaseModel(s_preview);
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
    if (!refreshed) {
        WowEditReleaseModel(s_preview);
    }
}

const char* WowEditPlacementModelPath() {
    return s_modelPath;
}

const CM2Shared* WowEditPlacementSharedModel() {
    return s_preview.model ? s_preview.model->m_shared : nullptr;
}

void WowEditPlacementUpdate(const C3Vector* position) {
    if (!s_preview.model) {
        return;
    }

    if (!position) {
        s_preview.model->SetAnimating(0);
        return;
    }

    s_preview.model->SetWorldTransform(*position, 0.0f, s_scale);
    WowEditShowModel(s_preview);
}

#endif
