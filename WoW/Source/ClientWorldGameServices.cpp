#include "WoW/Source/Client.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "WoW/Source/LoadingScreen.h"
#include "WoW/Source/Object/ObjectClient/Movement_C.h"
#include "WoW/Source/Object/ObjectClient/ObjectEffect.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/UIUtil/Cursor.h"
#include "WoW/Source/UIUtil/PortraitButton.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/WorldGameServices.h"

// The game's side of the world's game services (port; WoW/Source/WorldClient/WorldGameServices.h): the calls the
// release world makes directly, registered at start-up by InitializeGlobal.

void ClientRegisterWorldGameServices() {
    WorldGameServices services = {};

    services.objectPtr = [](WOWGUID guid, OBJECT_TYPE mask, const char* fileName, int32_t lineNumber) {
        return ClntObjMgrObjectPtr(guid, mask, fileName, lineNumber);
    };
    services.getActivePlayer = []() { return ClntObjMgrGetActivePlayer(); };

    services.getTransportMtx = [](WOWGUID transport, C44Matrix* matrix, WOWGUID owner, const char* file, int32_t line) {
        return MovementGetTransportMtxX(transport, matrix, owner, file, line);
    };
    services.effectEnterState = [](CObjectEffectManager* manager, OBJECT_EFFECT_STATE state, int32_t playEnterEffects, int32_t refresh) {
        manager->EnterState(state, playEnterEffects, refresh);
    };
    services.effectExitState = [](CObjectEffectManager* manager, OBJECT_EFFECT_STATE state, int32_t playExitEffects) {
        manager->ExitState(state, playExitEffects);
    };
    services.unitGetSpline = [](CGUnit_C* unit) { return unit->GetSpline(); };
    services.unitGetSplineElapsedTime = [](CGUnit_C* unit) { return unit->GetSplineElapsedTime(); };
    services.unitGetSplineDuration = [](CGUnit_C* unit) { return unit->GetSplineDuration(); };
    services.unitGetStandBox = [](const CGUnit_C* unit) { return unit->GetStandBox(); };
    services.updateMissileTrajectoryTargeting = []() { CGUnit_C::UpdateMissileTrajectoryTargeting(); };

    services.getActiveCamera = []() { return CGWorldFrame::GetActiveCamera(); };
    services.getCameraPosition = [](C3Vector* position) { CGWorldFrame::GetCameraPosition(position); };
    services.hitTestModelList = [](const C3Vector& start, const C3Vector& end) {
        return CGWorldFrame::GetActive()->HitTestModelList(start, end);
    };
    services.getPlayerAreaId = []() { return CGGameUI::m_areaID; };
    services.getMinimapPortalMaxCVar = []() { return g_minimapPortalMaxCVar; };
    services.clearWorldOnGxRestart = []() { OnGxRestartClearWorld(); };

    services.updateAllPortraits = []() { UpdateAllPortraits(); };
    services.cursorReleaseItemMips = []() { CursorReleaseItemMips(); };

    services.loadingScreenEnable = [](int32_t mapId, bool loadingWorld) { LoadingScreenEnable(mapId, loadingWorld); };
    services.loadingScreenDisable = []() { LoadingScreenDisable(); };
    services.loadingScreenWorldCallback = LoadingScreenWorldCallback;
    services.loadingScreenAsyncCallback = LoadingScreenAsyncCallback;
    services.checkAndSendBotDetected = []() { CheckAndSendBotDetected(); };

    services.playSoundKit = [](int32_t soundKitId, const C3Vector* position, SE2SoundKitObject* object, SE2SoundKitProperties* properties, uint32_t advancedId, uint32_t* soundId, int32_t checkDistance, int32_t keepPlaying) {
        return SI2::PlaySoundKit(soundKitId, position, object, properties, advancedId, soundId, checkDistance, keepPlaying);
    };
    services.stopSound = [](SE2SoundKitObject* object, int32_t immediate, float fadeOutTime, int32_t stopAdvanced) {
        return SI2::StopSound(object, immediate, fadeOutTime, stopAdvanced);
    };
    services.stopAdvancedSound = [](uint32_t id) { SI2::StopAdvancedSound(id); };
    services.isPlaying = [](SE2SoundKitObject* object) { return SI2::IsPlaying(object); };
    services.isTooCloseToExistingSoundKit = [](int32_t soundKitId, const C3Vector* position) {
        return static_cast<int32_t>(SI2::IsTooCloseToExistingSoundKit(soundKitId, position));
    };
    services.set3DPosition = [](SE2SoundKitObject* object, const C3Vector* position) { return SI2::Set3DPosition(object, position); };

    WorldSetGameServices(services);
}

#endif
