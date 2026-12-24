#include "WowEdit/Source/App/WowEditLowDetail.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdio>
#include <windows.h>
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WowEdit/Source/App/WowEditAdtFile.h"
#include "WowEdit/Source/App/WowEditAssets.h"
#include "WowEdit/Source/App/WowEditLowDetailFile.h"
#include "WowEdit/Source/App/WowEditSettings.h"

// See WowEditLowDetail.h.

bool WowEditLowDetailRebuild(uint32_t& tiles, uint32_t& failed) {
    tiles = 0;
    failed = 0;
    WowEditAssetsUpdate();
    char project[MAX_PATH];
    WowEditGetProjectPath(project, sizeof(project));

    if (!project[0] || !CMap::mapName[0]) {
        ConsolePrintf("WowEdit: no project folder or no open map to rebuild the low detail terrain of");
        return false;
    }

    char path[260];
    char target[MAX_PATH];
    WowEditLowDetailPath(path);

    if (snprintf(target, sizeof(target), "%s%s", project, path) >= static_cast<int>(sizeof(target))) {
        ConsolePrintf("WowEdit: the project path is too long for %s", path);
        return false;
    }

    CWowEditLowDetail lowDetail;
    lowDetail.Load();
    failed = lowDetail.Build();
    tiles = lowDetail.GetTileCount();

    TSGrowableArray<uint8_t> data;
    lowDetail.Write(data);
    CWowEditTileWriter writer;
    WowEditAssetsOwnWrite(path);

    if (!writer.Stage(target, &data[0], data.Count()) || !writer.Publish()) {
        ConsolePrintf("WowEdit: could not write %s", target);
        return false;
    }

    WowEditLowDetailReload();
    ConsolePrintf("WowEdit: rebuilt %s: %u tiles, %u WMOs, %u tiles could not be read", target, tiles, lowDetail.GetMapObjCount(), failed);
    return true;
}

static int32_t CommandRebuildLowDetail(const char* command, const char* arguments) {
    uint32_t tiles;
    uint32_t failed;
    WowEditLowDetailRebuild(tiles, failed);
    return 1;
}

void WowEditLowDetailInitialize() {
    ConsoleCommandRegister("rebuildLowDetail", CommandRebuildLowDetail, CATEGORY_DEBUG, "WowEdit: rebuildLowDetail: make the open map's horizon terrain (.wdl) again from its tiles");
}

#endif
