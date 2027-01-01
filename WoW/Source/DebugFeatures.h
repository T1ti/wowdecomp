#ifndef WOW_SOURCE_DEBUGFEATURES_H
#define WOW_SOURCE_DEBUGFEATURES_H

// Debug features: the debug commands, CVars and render modes of the older clients that have no counterpart in the
// 3.3.5 release build. Built only with the WOWDECOMP_DEBUG_FEATURES CMake option; the release build stays unchanged.
// Each one names its reference in the older client. What is still a stub says what 3.3.5 lacks for it.

#ifdef WOWDECOMP_DEBUG_FEATURES

#include <cstdint>
#include <windows.h>
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/SoundInterface/Types.h"

class C3Vector;
class CDataStore;
class CGTooltip;
class CM2Lighting;
class SpellRec;
struct CFacet;
struct WOWGUID;

template <class T>
class TSGrowableArray;

// Client_Debug.cpp
void ClientDebugRegisterConsoleCommands();
void GameClientCommandsDebugInstall();
void GameClientCommandsDebugUninstall();

// Object/CollisionInfo_Debug.cpp
enum FACET_COLOR {
    FACET_UNTESTED = 0,
    FACET_TESTED_UNTOUCHED = 1,
    FACET_TESTED_TOUCHED = 2,
    FACET_BLOCKING = 3,
    NUM_FACET_COLORS = 4,
};

void CollisionInfoSetWatchGUID(const WOWGUID& guid);
void CollisionInfoReset();
void CollisionInfoSetFaces(const WOWGUID& guid, const TSGrowableArray<CFacet>& facets);
void CollisionInfoColorFace(uint32_t face, FACET_COLOR color);
void CollisionInfoColorSweep(uint32_t hitFace);
void CollisionInfoSetFallBox(const C3Vector& position, float radius, float height);
void CollisionInfoAddBox(const C3Vector& minimum, const C3Vector& maximum);
void CollisionInfoAddVector(const C3Vector& start, const C3Vector& end);
int32_t ToggleCollisionInfo();
void RenderCollisionInfo();

// Object/ObjectClient/Unit_C_Debug.cpp: the DebugTargetPath ground circles queued this frame (from
// CGWorldFrame::OnWorldRender, after the selection circles).
void RenderDebugPathingCircles();

// Object/ObjectClient/Unit_C_Debug.cpp
void UnitDebugRegisterConsoleCommands();
void UnitCombatDebugLogEnable(BOOL enable);
void UnitDebugCombatLogOnEnable(BOOL enable);
void UnitCombatDebugLogProcResist(const SpellRec* spell, const WOWGUID& caster, const WOWGUID& target, float rolled, float needed);
void UnitCombatDebugLogSpellMiss(const SpellRec* spell, const WOWGUID& caster, const WOWGUID& target, uint32_t missType, float roll, float needed);
void UnitCombatDebugLogSpellDamage(CDataStore* msg, uint32_t debugData, const WOWGUID& caster, const WOWGUID& target, const SpellRec* spell, uint32_t damage, uint32_t schoolMask, uint32_t hitInfo);

// WorldClient/WorldRender_Debug.cpp
void WorldDebugRenderLate();

// WorldClient/World_Debug.cpp
bool ZoneDebugIsInCurrentZone(float x, float y);

// WorldClient/DayNight_Debug.cpp
void DayNightDebugRegisterConsoleCommands();

// UIUtil/Camera_Debug.cpp
void CameraDebugInstall();
void CameraDebugUninstall();
bool DebugCameraClipEnabled();

// UIUtil/Tooltip_Debug.cpp
void TooltipDebugInitialize();
int32_t DebugAIStateHandler(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg);
void TooltipDebugAddGUID(CGTooltip* tooltip, const WOWGUID& guid);
void TooltipDebugAddUnitInfo(CGTooltip* tooltip, const WOWGUID& guid);
void TooltipDebugAddObjectInfo(CGTooltip* tooltip, const WOWGUID& guid);

// UIUtil/PortraitButton_Debug.cpp
void PortraitDebugRegisterConsoleCommands();
bool PortraitDebugSetupLighting(CM2Lighting* lighting);

// UIUtil/SmartScreenRect_Debug.cpp
void SmartScreenRectInitialize();
void SmartScreenRectDebugRender();

// Ui/WorldFrame_Debug.cpp
void WorldFrameDebugInitialize();

// SoundInterface/SndDebug.cpp
void SndDebugInitialize();
void SndDebugShutdown();
void SndDebugDungeonTransition(int32_t indoors, uint32_t id);
void SndDebugRegisterContinent(uint32_t continentId);
void SndSetRoomType(SNDROOMTYPE type);

#endif

#endif
