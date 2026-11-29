#include "WoW/Source/WorldClient/WorldGameServices.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "WoW/Source/SoundInterface/Types.h"
#include "WoW/Source/WorldClient/World.h"

// See WorldGameServices.h. Everything here is a port addition.

static WorldGameServices s_services;

void WorldSetGameServices(const WorldGameServices& services) {
    s_services = services;
}

namespace WorldGame {

CGObject_C* ObjectPtr(WOWGUID guid, OBJECT_TYPE mask, const char* fileName, int32_t lineNumber) {
    return s_services.objectPtr ? s_services.objectPtr(guid, mask, fileName, lineNumber) : nullptr;
}

WOWGUID GetActivePlayer() {
    return s_services.getActivePlayer ? s_services.getActivePlayer() : WOWGUID();
}

int32_t GetTransportMtx(WOWGUID transport, C44Matrix* matrix, WOWGUID owner, const char* file, int32_t line) {
    if (s_services.getTransportMtx) {
        return s_services.getTransportMtx(transport, matrix, owner, file, line);
    }

    // As the game for a transport it does not know: the identity.
    *matrix = C44Matrix();
    return 0;
}

void EffectEnterState(CObjectEffectManager* manager, OBJECT_EFFECT_STATE state, int32_t playEnterEffects, int32_t refresh) {
    if (s_services.effectEnterState) {
        s_services.effectEnterState(manager, state, playEnterEffects, refresh);
    }
}

void EffectExitState(CObjectEffectManager* manager, OBJECT_EFFECT_STATE state, int32_t playExitEffects) {
    if (s_services.effectExitState) {
        s_services.effectExitState(manager, state, playExitEffects);
    }
}

C3Spline_CatmullRom* UnitGetSpline(CGUnit_C* unit) {
    return s_services.unitGetSpline ? s_services.unitGetSpline(unit) : nullptr;
}

float UnitGetSplineElapsedTime(CGUnit_C* unit) {
    return s_services.unitGetSplineElapsedTime ? s_services.unitGetSplineElapsedTime(unit) : 0.0f;
}

float UnitGetSplineDuration(CGUnit_C* unit) {
    return s_services.unitGetSplineDuration ? s_services.unitGetSplineDuration(unit) : 0.0f;
}

CAaBox UnitGetStandBox(const CGUnit_C* unit) {
    return s_services.unitGetStandBox ? s_services.unitGetStandBox(unit) : CAaBox();
}

void UpdateMissileTrajectoryTargeting() {
    if (s_services.updateMissileTrajectoryTargeting) {
        s_services.updateMissileTrajectoryTargeting();
    }
}

CGCamera* GetActiveCamera() {
    return s_services.getActiveCamera ? s_services.getActiveCamera() : nullptr;
}

bool GetCameraPosition(C3Vector* position) {
    if (!s_services.getCameraPosition) {
        return false;
    }

    s_services.getCameraPosition(position);
    return true;
}

bool HitTestModelList(const C3Vector& start, const C3Vector& end) {
    return s_services.hitTestModelList && s_services.hitTestModelList(start, end);
}

int32_t GetPlayerAreaId() {
    return s_services.getPlayerAreaId ? s_services.getPlayerAreaId() : 0;
}

CVar* GetMinimapPortalMaxCVar() {
    return s_services.getMinimapPortalMaxCVar ? s_services.getMinimapPortalMaxCVar() : nullptr;
}

void ClearWorldOnGxRestart() {
    if (s_services.clearWorldOnGxRestart) {
        s_services.clearWorldOnGxRestart();
    }
}

void UpdateAllPortraits() {
    if (s_services.updateAllPortraits) {
        s_services.updateAllPortraits();
    }
}

void CursorReleaseItemMips() {
    if (s_services.cursorReleaseItemMips) {
        s_services.cursorReleaseItemMips();
    }
}

void LoadingScreenEnable(int32_t mapId, bool loadingWorld, bool asyncProgress) {
    if (!s_services.loadingScreenEnable) {
        return;
    }

    World::s_loadProgressCallback = s_services.loadingScreenWorldCallback;
    World::s_loadProgressParam = nullptr;

    if (asyncProgress) {
        AsyncFileReadSetProgressCallback(s_services.loadingScreenAsyncCallback, nullptr);
    }

    s_services.loadingScreenEnable(mapId, loadingWorld);
}

void LoadingScreenDisable() {
    if (s_services.loadingScreenDisable) {
        s_services.loadingScreenDisable();
    }
}

void CheckAndSendBotDetected() {
    if (s_services.checkAndSendBotDetected) {
        s_services.checkAndSendBotDetected();
    }
}

SI2_RESULT PlaySoundKit(int32_t soundKitId, const C3Vector* position, SE2SoundKitObject* object, SE2SoundKitProperties* properties, uint32_t advancedId, uint32_t* soundId, int32_t checkDistance, int32_t keepPlaying) {
    if (!s_services.playSoundKit) {
        return SI2_ERR_SOUND_DISABLED;
    }

    return s_services.playSoundKit(soundKitId, position, object, properties, advancedId, soundId, checkDistance, keepPlaying);
}

int32_t StopSound(SE2SoundKitObject* object, int32_t immediate, float fadeOutTime, int32_t stopAdvanced) {
    return s_services.stopSound ? s_services.stopSound(object, immediate, fadeOutTime, stopAdvanced) : 0;
}

void StopAdvancedSound(uint32_t id) {
    if (s_services.stopAdvancedSound) {
        s_services.stopAdvancedSound(id);
    }
}

bool IsPlaying(SE2SoundKitObject* object) {
    return s_services.isPlaying && s_services.isPlaying(object);
}

int32_t IsTooCloseToExistingSoundKit(int32_t soundKitId, const C3Vector* position) {
    return s_services.isTooCloseToExistingSoundKit ? s_services.isTooCloseToExistingSoundKit(soundKitId, position) : 0;
}

int32_t Set3DPosition(SE2SoundKitObject* object, const C3Vector* position) {
    return s_services.set3DPosition ? s_services.set3DPosition(object, position) : 0;
}

}

#endif
