#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/Console/ConsoleCommand.h"
#include "Engine/Source/Storm/H/storm.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

// 0.5.3 CGCamera::s_clipCamera: whether the camera collides with the world.
static int32_t s_clipCamera = 1;

bool DebugCameraClipEnabled() {
    return s_clipCamera != 0;
}

// Debug feature: console command "cameraClip". Sets the camera's world collision, or toggles it without an argument.
// See CGCamera::CollideCameraWithWorld.
// 0.5.3 reference: CGCamera::CCommand_CameraClip (0x0053D0F0); 0.9.1 the same.
static int32_t CCommand_CameraClip(const char* command, const char* arguments) {
    if (arguments && *arguments) {
        s_clipCamera = SStrToInt(arguments);
    } else {
        s_clipCamera = s_clipCamera == 0;
    }

    return 1;
}

// 0.5.3 and 0.9.1 registered cameraClip from CGCamera's constructor.
void CameraDebugInstall() {
    ConsoleCommandRegister("cameraClip", CCommand_CameraClip, CATEGORY_DEBUG, nullptr);
}

void CameraDebugUninstall() {
    ConsoleCommandUnregister("cameraClip");
}

#endif
