#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/Console/ConsoleCommand.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

#include "WoW/Source/Console/IConsole.h"
#include "WoW/Source/WorldClient/World.h"
#include "Engine/Source/Os/TimeManager.h"

// Debug feature: console command "SeeIfWorldFrameSucks".
// 0.5.3 reference: CheckFadeOutModels (0x004F1D30).
// Registered by the 0.5.3 CGWorldFrame constructor. Lists the models still fading out and destroys them; the 0.5.3
// fade-out model table is 3.3.5's s_fadeoutList.
static int32_t CheckFadeOutModels(const char* command, const char* arguments) {
    uint32_t now = OsGetAsyncTimeMs();
    uint32_t count = 0;

    for (SWModelFadeout* fadeout = s_fadeoutList.Head(); fadeout; fadeout = s_fadeoutList.Next(fadeout)) {
        ConsolePrintf("Model %02d: %d ms elapsed\n", ++count, now - fadeout->m_startTime);
    }

    ConsolePrintf("Found %d models, nuking. If this improves Anim let Jeff know", count);
    CWorldScene::ClearObjectFadeoutList();
    return 1;
}

// Debug feature: player render toggle.
// 0.5.3 reference: CGWorldFrame::TogglePlayerRender (0x004F3D90).
// TODO: not implemented; the 0.5.3 code is not compatible with the 3.3.5 codebase.
int32_t CGWorldFrame::TogglePlayerRender() {
    return 0;
}

// Debug feature: registers the 0.5.3 CGWorldFrame constructor debug command and the smart rect CVar.
void WorldFrameDebugInitialize() {
    ConsoleCommandRegister("SeeIfWorldFrameSucks", CheckFadeOutModels, CATEGORY_DEBUG, nullptr);
    SmartScreenRectInitialize();
}

#endif
