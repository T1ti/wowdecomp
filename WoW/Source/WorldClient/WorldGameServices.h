#ifndef WOW_SOURCE_WORLDCLIENT_WORLDGAMESERVICES_H
#define WOW_SOURCE_WORLDCLIENT_WORLDGAMESERVICES_H

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Tempest/CAaBox.h"
#include "WoW/Source/Object/Types.h"
#include "WoW/Source/Object/WGUID.h"

// The game services the world calls (port). The release client calls the game layer (ObjectMgrClient, Object, Ui,
// UIUtil, SoundInterface, the loading screen) directly from WorldClient; with tool features those calls go through this
// table instead, so that a tool can run the world without the game. The client fills it at start-up
// (ClientRegisterWorldGameServices, WoW/Source/ClientWorldGameServices.cpp). WowEdit leaves it empty: an empty entry
// takes the result the game gives with no player, no game object and no sound (WorldGameServices.cpp). The sound kit
// objects the map holds (SE2SoundKitObject, SE2SoundKitProperties) are SoundInterface types: a tool without the sound
// interface defines their members itself (WowEdit/Source/App/WowEditSound.cpp).
//
// Each entry stands for the game function named in its comment, with the same arguments.

class C3Spline_CatmullRom;
class C3Vector;
class C44Matrix;
class CGCamera;
class CGObject_C;
class CGUnit_C;
class CObjectEffectManager;
class SE2SoundKitObject;
class SE2SoundKitProperties;
struct CVar;
enum OBJECT_EFFECT_STATE : int32_t;
enum SI2_RESULT : int32_t;

struct WorldGameServices {
    // ObjectMgrClient: ClntObjMgrObjectPtr, ClntObjMgrGetActivePlayer.
    CGObject_C* (*objectPtr)(WOWGUID guid, OBJECT_TYPE mask, const char* fileName, int32_t lineNumber);
    WOWGUID (*getActivePlayer)();

    // Object: MovementGetTransportMtxX, CObjectEffectManager::EnterState and ExitState, CGUnit_C.
    int32_t (*getTransportMtx)(WOWGUID transport, C44Matrix* matrix, WOWGUID owner, const char* file, int32_t line);
    void (*effectEnterState)(CObjectEffectManager* manager, OBJECT_EFFECT_STATE state, int32_t playEnterEffects, int32_t refresh);
    void (*effectExitState)(CObjectEffectManager* manager, OBJECT_EFFECT_STATE state, int32_t playExitEffects);
    C3Spline_CatmullRom* (*unitGetSpline)(CGUnit_C* unit);
    float (*unitGetSplineElapsedTime)(CGUnit_C* unit);
    float (*unitGetSplineDuration)(CGUnit_C* unit);
    CAaBox (*unitGetStandBox)(const CGUnit_C* unit);
    void (*updateMissileTrajectoryTargeting)();

    // Ui: CGWorldFrame::GetActiveCamera, GetCameraPosition and GetActive()->HitTestModelList, CGGameUI::m_areaID,
    // g_minimapPortalMaxCVar, OnGxRestartClearWorld.
    CGCamera* (*getActiveCamera)();
    void (*getCameraPosition)(C3Vector* position);
    bool (*hitTestModelList)(const C3Vector& start, const C3Vector& end);
    int32_t (*getPlayerAreaId)();
    CVar* (*getMinimapPortalMaxCVar)();
    void (*clearWorldOnGxRestart)();

    // UIUtil: UpdateAllPortraits, CursorReleaseItemMips.
    void (*updateAllPortraits)();
    void (*cursorReleaseItemMips)();

    // Client: the loading screen (LoadingScreenEnable, LoadingScreenDisable and the two progress callbacks),
    // CheckAndSendBotDetected.
    void (*loadingScreenEnable)(int32_t mapId, bool loadingWorld);
    void (*loadingScreenDisable)();
    void (*loadingScreenWorldCallback)(float progress, void* param);
    void (*loadingScreenAsyncCallback)(float progress, void* param);
    void (*checkAndSendBotDetected)();

    // SoundInterface: SI2.
    SI2_RESULT (*playSoundKit)(int32_t soundKitId, const C3Vector* position, SE2SoundKitObject* object, SE2SoundKitProperties* properties, uint32_t advancedId, uint32_t* soundId, int32_t checkDistance, int32_t keepPlaying);
    int32_t (*stopSound)(SE2SoundKitObject* object, int32_t immediate, float fadeOutTime, int32_t stopAdvanced);
    void (*stopAdvancedSound)(uint32_t id);
    bool (*isPlaying)(SE2SoundKitObject* object);
    int32_t (*isTooCloseToExistingSoundKit)(int32_t soundKitId, const C3Vector* position);
    int32_t (*set3DPosition)(SE2SoundKitObject* object, const C3Vector* position);
};

// Replaces the table (the client, once at start-up).
void WorldSetGameServices(const WorldGameServices& services);

// The calls, each with its no-game result when the table has no entry.
namespace WorldGame {
    CGObject_C* ObjectPtr(WOWGUID guid, OBJECT_TYPE mask, const char* fileName, int32_t lineNumber);
    WOWGUID GetActivePlayer();
    int32_t GetTransportMtx(WOWGUID transport, C44Matrix* matrix, WOWGUID owner, const char* file, int32_t line);
    void EffectEnterState(CObjectEffectManager* manager, OBJECT_EFFECT_STATE state, int32_t playEnterEffects, int32_t refresh);
    void EffectExitState(CObjectEffectManager* manager, OBJECT_EFFECT_STATE state, int32_t playExitEffects);
    C3Spline_CatmullRom* UnitGetSpline(CGUnit_C* unit);
    float UnitGetSplineElapsedTime(CGUnit_C* unit);
    float UnitGetSplineDuration(CGUnit_C* unit);
    CAaBox UnitGetStandBox(const CGUnit_C* unit);
    void UpdateMissileTrajectoryTargeting();

    CGCamera* GetActiveCamera();
    bool GetCameraPosition(C3Vector* position);
    bool HitTestModelList(const C3Vector& start, const C3Vector& end);
    int32_t GetPlayerAreaId();
    CVar* GetMinimapPortalMaxCVar();
    void ClearWorldOnGxRestart();

    void UpdateAllPortraits();
    void CursorReleaseItemMips();

    // As the world shows the loading screen: routes the world's load progress (and the file reads', with asyncProgress)
    // to it, then shows it. Nothing without a loading screen.
    void LoadingScreenEnable(int32_t mapId, bool loadingWorld, bool asyncProgress);
    void LoadingScreenDisable();
    void CheckAndSendBotDetected();

    SI2_RESULT PlaySoundKit(int32_t soundKitId, const C3Vector* position, SE2SoundKitObject* object, SE2SoundKitProperties* properties, uint32_t advancedId, uint32_t* soundId, int32_t checkDistance, int32_t keepPlaying);
    int32_t StopSound(SE2SoundKitObject* object, int32_t immediate, float fadeOutTime, int32_t stopAdvanced);
    void StopAdvancedSound(uint32_t id);
    bool IsPlaying(SE2SoundKitObject* object);
    int32_t IsTooCloseToExistingSoundKit(int32_t soundKitId, const C3Vector* position);
    int32_t Set3DPosition(SE2SoundKitObject* object, const C3Vector* position);
}

#endif

#endif
